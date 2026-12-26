// ============================================================================
// src/motor/OrigenRed.cpp — ver OrigenRed.hpp
// ============================================================================
#include "OrigenRed.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include "Piezas.hpp"
#include "Reloj.hpp"

#include <gst/gst.h>

#include <gio/gio.h>
#include "platform/Hilo.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace ba::motor::origen_red {

using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {

/// Lo más que se espera la hora de un cuadro. Lo adelantado por la multiplexación no llega a 1 s; más
/// que esto es que la hora del que manda saltó (se reinició, o el reloj de captura está mal).
constexpr GstClockTimeDiff kAdelantoMax = 2 * GST_SECOND;

/// El corrimiento de las horas de un origen, el mismo para el video y el audio (siguen juntos).
struct Corrimiento {
    std::mutex mu;
    gint64 ns = 0;
};

struct Origen {
    std::string uri;
    Opciones op;
    const Reloj* reloj = nullptr;
    std::string prefijo;
    GstElement* pipeline = nullptr;
    int usuarios = 0;
    gint64 sinUsoDesde = 0;   ///< µs (monotónico) desde que nadie lo usa
    gint64 reintentoEn = 0;   ///< µs: cuándo volver a conectar (0 = no hace falta)
    gint64 esperaMs = 1000;   ///< arranca en op.reconectarMs y crece con cada caída seguida (hasta 10 s)
    /// El pipeline anterior se está desarmando aparte (ver desarmar): hasta que
    /// termine no se arma otro (los productores inter llevan el mismo nombre).
    std::shared_ptr<std::atomic<bool>> desarmando;
};

// Nunca se destruyen: un estático que se destruye al salir con otro hilo usándolo mata el proceso.
std::mutex& mu() {
    static auto* m = new std::mutex;
    return *m;
}
std::map<std::string, Origen>& origenes() { // clave: la uri y las Opciones
    static auto* m = new std::map<std::string, Origen>;
    return *m;
}
int& contador() {
    static int n = 0;
    return n;
}

std::string conComillasGst(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

/// La espera de la primera reconexión, en su rango.
gint64 esperaInicial(const Opciones& op) { return std::clamp<gint64>(op.reconectarMs, 200, 10000); }

/// Las raíces de un archivo PEM para verificar TLS: una base por archivo y para
/// siempre (como los orígenes, nunca se destruye). nullptr si no se pudo leer.
GTlsDatabase* raices(const std::string& ca) {
    static auto* m = new std::mutex;
    static auto* bases = new std::map<std::string, GTlsDatabase*>;
    std::lock_guard<std::mutex> l(*m);
    if (const auto it = bases->find(ca); it != bases->end()) return it->second;
    GError* e = nullptr;
    GTlsDatabase* db = g_tls_file_database_new(ca.c_str(), &e);
    if (e != nullptr) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "raíces de TLS %1: %2"), {ca, ba::diag::utf8Valido(e->message)}));
        g_error_free(e);
    }
    (*bases)[ca] = db;
    return db;
}

// SE DESARMA APARTE. Pasar a NULL un RTSP que no contesta tarda lo que tarde la
// conexión en rendirse (decenas de segundos): con el candado de los orígenes
// tomado, y en el bucle del motor, trababa el motor entero. Un hilo suelto (no
// std::async: su futuro espera al destruirse) y una bandera de «terminó».
void desarmar(Origen& o) {
    if (o.pipeline == nullptr) return;
    GstElement* p = o.pipeline;
    o.pipeline = nullptr;
    auto listo = std::make_shared<std::atomic<bool>>(false);
    o.desarmando = listo;
    std::thread([p, listo]() {
        ba::platform::nombrarHilo("red-desarmar");
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(p);
        listo->store(true);
    }).detach();
}

// NADA QUEDA ESPERANDO UNA HORA LEJANA. Con cada cuadro publicado a su hora, un salto de varios
// segundos hacia adelante dejaría la cámara congelada ese tiempo: acá se corre para que salga ya.
// Si después la hora vuelve atrás, el corrimiento se deshace.
GstPadProbeReturn alSalirDelDecodificador(GstPad* pad, GstPadProbeInfo* info, gpointer d) {
    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
    if (b == nullptr || !GST_BUFFER_PTS_IS_VALID(b)) return GST_PAD_PROBE_OK;
    GstEvent* ev = gst_pad_get_sticky_event(pad, GST_EVENT_SEGMENT, 0);
    if (ev == nullptr) return GST_PAD_PROBE_OK;
    const GstSegment* seg = nullptr;
    gst_event_parse_segment(ev, &seg);
    const guint64 hora = seg->format == GST_FORMAT_TIME ? gst_segment_to_running_time(seg, GST_FORMAT_TIME, GST_BUFFER_PTS(b))
                                                        : GST_CLOCK_TIME_NONE;
    gst_event_unref(ev);
    GstElement* e = gst_pad_get_parent_element(pad);
    if (e == nullptr) return GST_PAD_PROBE_OK;
    const GstClockTime ahora = gst_element_get_current_running_time(e);
    gst_object_unref(e);
    if (!GST_CLOCK_TIME_IS_VALID(hora) || !GST_CLOCK_TIME_IS_VALID(ahora)) return GST_PAD_PROBE_OK;
    auto& c = **static_cast<std::shared_ptr<Corrimiento>*>(d);
    std::lock_guard<std::mutex> l(c.mu);
    const gint64 adelanto = static_cast<gint64>(hora) - static_cast<gint64>(ahora);
    if (c.ns != 0 && adelanto + c.ns < -kAdelantoMax) c.ns = 0; // la hora volvió atrás
    if (adelanto + c.ns > kAdelantoMax) c.ns = -adelanto;
    if (gst_pad_get_offset(pad) != c.ns) gst_pad_set_offset(pad, c.ns); // el segmento corrido sale antes que este cuadro
    return GST_PAD_PROBE_OK;
}

void armar(Origen& o) {
    desarmar(o);
    if (o.desarmando && !o.desarmando->load()) {
        // El anterior todavía se está desarmando: se arma en un rato (sin esperar acá).
        o.reintentoEn = g_get_monotonic_time() + 300'000;
        return;
    }
    o.desarmando.reset();
    // Con la GPU del motor, lo decodificado se sube UNA vez y se publica la
    // textura: el decodificador se la da a la subida sin copiar (en la Mac,
    // vtdec → GL) y cada entrada la toma tal cual (su cadena arranca con la
    // subida, que la deja pasar). Todos los pipelines del motor comparten el
    // contexto (Reloj::adoptar). Publicarlo en memoria de sistema obligaba a
    // cada entrada a subir el cuadro de nuevo: medido con 8 entradas de una
    // cámara, 270 % de CPU y el programa a 10 cuadros/s, contra 170 % y 30.
    // Sin GPU, memoria de sistema. El EOS no pasa (event-types vacío).
    // CADA CUADRO A SU HORA (sync=true, con la latencia del pipeline en 0: ver abajo). MPEG-TS
    // (SRT, UDP, HTTP) manda lo suyo adelantado (ffmpeg, ~0,4-0,7 s entre el PCR y la hora del
    // cuadro). Publicado apenas llegaba, la composición, que guarda los últimos 3 de cada capa,
    // tiraba los demás antes de que les tocara: 7 de cada 10 cuadros (medido el 2026-12-22, tres
    // cámaras SRT 1080p30). Lo que se espera acá espera comprimido, antes del decodificador.
    // El audio NO espera: la mezcla acomoda lo adelantado, y lo que sale justo sobre su hora le llega
    // tarde y lo tira (medido el mismo día: 159 bloques en un minuto y medio, contra 4).
    const std::string video = gpuVideo() ? subirGpu() + " ! " + texturaGpu() : std::string("video/x-raw");
    const std::string d =
        "uridecodebin3 name=ba_dec uri=" + conComillasGst(o.uri) +
        " ba_dec.video_0 ! queue max-size-buffers=4 max-size-time=0 max-size-bytes=0 ! " + video + " ! intersink producer-name=" +
        conComillasGst(o.prefijo + ":video") + " sync=true event-types=\"<>\"" +
        " ba_dec.audio_0 ! queue ! audioconvert ! intersink producer-name=" + conComillasGst(o.prefijo + ":audio") +
        " sync=false event-types=\"<>\"";
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "origen %1: %2"), {o.uri, ba::diag::utf8Valido(e->message)}));
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        o.reintentoEn = g_get_monotonic_time() + o.esperaMs * 1000;
        return;
    }
    if (GstElement* dec = gst_bin_get_by_name(GST_BIN(p), "ba_dec")) {
        // RTSP y SRT: la latencia de su colchón y, en RTSP, la hora de captura del que manda
        // y el transporte elegido; con TLS, las raíces con las que se verifica al servidor.
        g_signal_connect(dec, "source-setup",
                         G_CALLBACK(+[](GstElement*, GstElement* fuente, gpointer d) {
                             const Opciones& op = static_cast<const Origen*>(d)->op;
                             GObjectClass* k = G_OBJECT_GET_CLASS(fuente);
                             const std::string lat = std::to_string(std::max(op.latenciaMs, 20));
                             if (g_object_class_find_property(k, "latency") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(fuente), "latency", lat.c_str());
                             if (g_object_class_find_property(k, "ntp-sync") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(fuente), "ntp-sync", op.ntp ? "true" : "false");
                             if (g_object_class_find_property(k, "buffer-mode") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(fuente), "buffer-mode", op.ntp ? "synced" : "slave");
                             if (!op.transporteRtsp.empty() && g_object_class_find_property(k, "protocols") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(fuente), "protocols", op.transporteRtsp.c_str());
                             if (!op.ca.empty()) {
                                 if (g_object_class_find_property(k, "tls-database") != nullptr) {
                                     if (GTlsDatabase* db = raices(op.ca)) g_object_set(fuente, "tls-database", db, nullptr);
                                 } else if (g_object_class_find_property(k, "ssl-ca-file") != nullptr) {
                                     g_object_set(fuente, "ssl-ca-file", op.ca.c_str(), nullptr);
                                 }
                             }
                         }),
                         &o);
        // Un corrimiento por conexión: al reconectar se empieza de cero.
        g_signal_connect_data(dec, "pad-added",
                              G_CALLBACK(+[](GstElement*, GstPad* pad, gpointer d) {
                                  gst_pad_add_probe(pad, GST_PAD_PROBE_TYPE_BUFFER, &alSalirDelDecodificador,
                                                    new std::shared_ptr<Corrimiento>(*static_cast<std::shared_ptr<Corrimiento>*>(d)),
                                                    [](gpointer x) { delete static_cast<std::shared_ptr<Corrimiento>*>(x); });
                              }),
                              new std::shared_ptr<Corrimiento>(std::make_shared<Corrimiento>()),
                              [](gpointer x, GClosure*) { delete static_cast<std::shared_ptr<Corrimiento>*>(x); },
                              static_cast<GConnectFlags>(0));
        gst_object_unref(dec);
    }
    sinRelojPropio(p);
    o.reloj->adoptar(p);
    // La espera es hasta la hora del cuadro, sin sumarle la latencia de esta parte: esa ya la
    // pone el estudio. Lo que llega con su hora pasada (RTSP, RTMP) sale enseguida, como antes.
    gst_pipeline_set_latency(GST_PIPELINE(p), 0);
    o.pipeline = p;
    o.reintentoEn = 0;
    if (gst_element_set_state(p, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "origen %1: no arrancó; se reintenta"), {o.uri}));
        desarmar(o);
        o.reintentoEn = g_get_monotonic_time() + o.esperaMs * 1000;
        o.esperaMs = std::min<gint64>(o.esperaMs * 2, 10000);
    }
}

} // namespace

bool esDeRed(const std::string& uri) {
    // Para medir (BA_SIN_ORIGEN_RED=1): cada entrada con su propia conexión, como antes.
    if (const char* v = std::getenv("BA_SIN_ORIGEN_RED"); v != nullptr && std::string(v) == "1") return false;
    for (const char* p : {"rtsp://", "rtsps://", "rtmp://", "rtmps://", "srt://", "http://", "https://", "udp://", "rtp://"})
        if (uri.rfind(p, 0) == 0) return true;
    return false;
}

std::string usar(const Reloj& reloj, const std::string& uri, const Opciones& op) {
    std::lock_guard<std::mutex> l(mu());
    const std::string clave = uri + "|" + std::to_string(op.latenciaMs) + "|" + (op.ntp ? "1" : "0") + "|" +
                              op.transporteRtsp + "|" + op.ca + "|" + std::to_string(op.reconectarMs);
    Origen& o = origenes()[clave];
    if (o.prefijo.empty()) {
        o.uri = uri;
        o.op = op;
        o.esperaMs = esperaInicial(op);
        o.reloj = &reloj;
        o.prefijo = "origen:" + std::to_string(++contador());
    }
    ++o.usuarios;
    o.sinUsoDesde = 0;
    if (o.pipeline == nullptr && o.reintentoEn == 0) armar(o);
    return o.prefijo;
}

void soltar(const std::string& prefijo) {
    std::lock_guard<std::mutex> l(mu());
    for (auto& [k, o] : origenes())
        if (o.prefijo == prefijo && o.usuarios > 0) {
            if (--o.usuarios == 0) o.sinUsoDesde = g_get_monotonic_time();
            return;
        }
}

void tic() {
    std::lock_guard<std::mutex> l(mu());
    const gint64 ahora = g_get_monotonic_time();
    for (auto it = origenes().begin(); it != origenes().end();) {
        Origen& o = it->second;
        // Sin nadie hace 5 s: afuera (un rearmado de la entrada no llega a cortarlo).
        if (o.usuarios == 0 && o.sinUsoDesde != 0 && ahora - o.sinUsoDesde > 5'000'000) {
            desarmar(o);
            it = origenes().erase(it);
            continue;
        }
        if (o.pipeline != nullptr) {
            GstBus* bus = gst_element_get_bus(o.pipeline);
            bool caido = false;
            while (GstMessage* m = gst_bus_pop(bus)) {
                if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
                    GError* e = nullptr;
                    gst_message_parse_error(m, &e, nullptr);
                    registrar(Nivel::Aviso,
                              llenar(traducir("motor", "origen %1: %2 (se reconecta en %3 s)"),
                                     {o.uri, e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error"),
                                      std::to_string(o.esperaMs / 1000)}));
                    if (e != nullptr) g_error_free(e);
                    caido = true;
                } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS) {
                    caido = true;
                } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_LATENCY) {
                    recalcularLatenciaAparte(o.pipeline);
                } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_STATE_CHANGED &&
                           GST_MESSAGE_SRC(m) == GST_OBJECT(o.pipeline)) {
                    GstState viejo, nuevo;
                    gst_message_parse_state_changed(m, &viejo, &nuevo, nullptr);
                    if (nuevo == GST_STATE_PLAYING) o.esperaMs = esperaInicial(o.op); // anduvo: la próxima caída espera poco
                }
                gst_message_unref(m);
            }
            gst_object_unref(bus);
            if (caido) {
                desarmar(o);
                o.reintentoEn = ahora + o.esperaMs * 1000;
                o.esperaMs = std::min<gint64>(o.esperaMs * 2, 10000);
            }
        } else if (o.reintentoEn != 0 && ahora >= o.reintentoEn && o.usuarios > 0) {
            armar(o);
        }
        ++it;
    }
}

} // namespace ba::motor::origen_red
