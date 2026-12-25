// ============================================================================
// src/motor/Entrada.cpp — ver Entrada.hpp
// ============================================================================
#include "Entrada.hpp"
#include "APedido.hpp"
#include "GpuPerdida.hpp"
#include "BuffersAudio.hpp"
#include "Candado.hpp" // Tramo
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include "Capturas.hpp"
#include "OrigenRed.hpp"
#include "Permisos.hpp"
#include "Reloj.hpp"
#include "platform/Paths.hpp"

#include <algorithm>

#include "ajustes/Ajustes.hpp"
#include "platform/Hilo.hpp"
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace ba::motor {

namespace {
// Configuración → Cámaras y entradas (ponerAjustesEntradas).
std::atomic<std::uint64_t> g_sinSenalNs{3'000'000'000ULL};
std::atomic<std::uint64_t> g_rearmarSinDatosNs{10'000'000'000ULL};
std::atomic<std::uint64_t> g_reintentoMaxNs{2'000'000'000ULL};
} // namespace

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {

// --- La placa «sin señal», dibujada una vez ------------------------------------------
// Cada entrada tenía su textoverlay solo para rotular UN cuadro, y textoverlay
// arma su propio mapa de fuentes de pango en cada instancia: recorre todas las
// tipografías del sistema (~30-60 ms en la Mac, más con fontconfig). Con veinte
// entradas era más de la mitad de lo que tardaba en armar las escenas al
// arrancar. Acá hay UN textoverlay para todo el motor y cada texto se dibuja una
// sola vez; la entrada recibe el cuadro hecho por un appsrc.
constexpr int kPlacaAncho = 640, kPlacaAlto = 360;

} // namespace

/// Un texto para dibujar (la placa «sin señal» y los rótulos de texto).
struct Rotulo {
    std::string texto, fuente = "Sans Bold 22", color = "0xffffffff", colorContorno = "0xff000000";
    std::string ha = "center", va = "center";
    bool contorno = false;
    int ancho = kPlacaAncho, alto = kPlacaAlto;
    std::uint32_t fondo = 0xff1c1c22; ///< ARGB
    std::string clave() const {
        return texto + '\x1f' + fuente + '\x1f' + color + '\x1f' + colorContorno + '\x1f' + ha + '\x1f' + va + '\x1f' +
               (contorno ? "1" : "0") + '\x1f' + std::to_string(ancho) + 'x' + std::to_string(alto) + '\x1f' + std::to_string(fondo);
    }
};

namespace {

GstBuffer* textoDibujado(const Rotulo& r) {
    // Nunca se destruyen: un std::mutex estático que se destruye al salir
    // mientras otro hilo lo usa es «mutex lock failed» y el proceso muere.
    static auto* mu = new std::mutex;
    static auto* hechas = new std::map<std::string, GstBuffer*>;
    static auto* orden = new std::deque<std::string>; // los más viejos adelante
    static GstElement* dibujante = nullptr;
    static GstClockTime pts = 0;
    std::lock_guard<std::mutex> l(*mu);
    const std::string clave = r.clave();
    if (auto it = hechas->find(clave); it != hechas->end()) return gst_buffer_ref(it->second);

    // El fondo, en BGRA (B, G, R, A).
    const gsize bytes = static_cast<gsize>(r.ancho) * r.alto * 4;
    GstBuffer* fondo = gst_buffer_new_allocate(nullptr, bytes, nullptr);
    if (GstMapInfo m; gst_buffer_map(fondo, &m, GST_MAP_WRITE)) {
        const std::uint8_t b = r.fondo & 0xff, g = (r.fondo >> 8) & 0xff, rr = (r.fondo >> 16) & 0xff, a = r.fondo >> 24;
        for (gsize i = 0; i + 3 < m.size; i += 4) {
            m.data[i] = b;
            m.data[i + 1] = g;
            m.data[i + 2] = rr;
            m.data[i + 3] = a;
        }
        gst_buffer_unmap(fondo, &m);
    }
    GstBuffer* hecha = fondo;
    if (dibujante == nullptr && hayFabrica("textoverlay")) {
        GError* e = nullptr;
        // auto-resize=false: el tamaño ya viene en puntos de la letra pedida.
        // Prendido (lo de fábrica), textoverlay la agranda según el ancho (toma
        // 640 de referencia): un rótulo de 1152 de ancho salía casi al doble,
        // partido en dos renglones y cortado arriba.
        dibujante = gst_parse_launch("appsrc name=entra format=time ! textoverlay name=rotulo draw-shadow=false wrap-mode=word"
                                     " auto-resize=false"
                                     " ! appsink name=sale sync=false",
                                     &e);
        if (e != nullptr) {
            g_error_free(e);
            if (dibujante != nullptr) gst_object_unref(dibujante);
            dibujante = nullptr;
        } else {
            gst_element_set_state(dibujante, GST_STATE_PLAYING);
        }
    }
    if (dibujante != nullptr) {
        GstElement* entra = gst_bin_get_by_name(GST_BIN(dibujante), "entra");
        GstElement* rotulo = gst_bin_get_by_name(GST_BIN(dibujante), "rotulo");
        GstElement* sale = gst_bin_get_by_name(GST_BIN(dibujante), "sale");
        GstCaps* caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "BGRA", "width", G_TYPE_INT, r.ancho,
                                            "height", G_TYPE_INT, r.alto, "framerate", GST_TYPE_FRACTION, 1, 1,
                                            "pixel-aspect-ratio", GST_TYPE_FRACTION, 1, 1, nullptr);
        g_object_set(entra, "caps", caps, nullptr);
        gst_caps_unref(caps);
        g_object_set(rotulo, "text", r.texto.c_str(), "font-desc", r.fuente.c_str(), "draw-outline", r.contorno, nullptr);
        gst_util_set_object_arg(G_OBJECT(rotulo), "color", r.color.c_str());
        gst_util_set_object_arg(G_OBJECT(rotulo), "outline-color", r.colorContorno.c_str());
        gst_util_set_object_arg(G_OBJECT(rotulo), "halignment", r.ha.c_str());
        gst_util_set_object_arg(G_OBJECT(rotulo), "valignment", r.va.c_str());
        GstBuffer* in = gst_buffer_ref(fondo);
        GST_BUFFER_PTS(in) = pts;
        GST_BUFFER_DURATION(in) = GST_SECOND;
        pts += GST_SECOND;
        GstFlowReturn res = GST_FLOW_OK;
        g_signal_emit_by_name(entra, "push-buffer", in, &res);
        gst_buffer_unref(in);
        GstSample* muestra = nullptr;
        if (res == GST_FLOW_OK) g_signal_emit_by_name(sale, "try-pull-sample", static_cast<GstClockTime>(2 * GST_SECOND), &muestra);
        if (muestra != nullptr) {
            if (GstBuffer* b = gst_sample_get_buffer(muestra)) {
                hecha = gst_buffer_ref(b);
                gst_buffer_unref(fondo);
            }
            gst_sample_unref(muestra);
        }
        gst_object_unref(entra);
        gst_object_unref(rotulo);
        gst_object_unref(sale);
    }
    // Los últimos 64 (un rótulo que el operador va escribiendo deja uno por versión).
    (*hechas)[clave] = hecha;
    orden->push_back(clave);
    while (orden->size() > 64) {
        auto it = hechas->find(orden->front());
        if (it != hechas->end()) {
            gst_buffer_unref(it->second);
            hechas->erase(it);
        }
        orden->pop_front();
    }
    return gst_buffer_ref(hecha);
}

GstBuffer* placaDibujada(const std::string& texto) {
    Rotulo r;
    r.texto = texto;
    return textoDibujado(r);
}

std::uint64_t ahoraNs() { return static_cast<std::uint64_t>(g_get_monotonic_time()) * 1000ULL; }

/// Un valor que puede venir como objeto/arreglo JSON o como texto JSON.
json comoJson(const json& v) {
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        return s.empty() ? json() : json::parse(s, nullptr, false);
    }
    return v;
}

/// Lo que se pasa a la cadena de una propiedad numérica que puede venir como texto.
std::int64_t entero(const json& a, const char* k, std::int64_t def) {
    if (!a.contains(k)) return def;
    const json& v = a[k];
    if (v.is_number()) return v.get<std::int64_t>();
    if (v.is_string()) {
        try {
            return std::stoll(v.get<std::string>());
        } catch (...) {
        }
    }
    return def;
}

constexpr const char* kAudio = "audio/x-raw,format=F32LE,layout=interleaved,rate=48000,channels=2";

/// "#RRGGBB" / "#AARRGGBB" / número ARGB → 0xAARRGGBB (texto para gst).
std::string argb(const json& v, const char* def) {
    std::uint32_t c = 0;
    if (v.is_number_integer()) {
        c = static_cast<std::uint32_t>(v.get<std::int64_t>());
    } else if (v.is_string() && !v.get<std::string>().empty()) {
        std::string t = v.get<std::string>();
        if (t[0] == '#') t = t.substr(1);
        if (t.rfind("0x", 0) == 0) t = t.substr(2);
        try {
            c = static_cast<std::uint32_t>(std::stoul(t, nullptr, 16));
            if (t.size() <= 6) c |= 0xFF000000u;
        } catch (...) {
            return def;
        }
    } else {
        return def;
    }
    char b[16];
    std::snprintf(b, sizeof b, "0x%08x", c);
    return b;
}

/// El canal de `desc` si es SOLO `elemento canal=<canal>` (un anillo leído tal cual); si no, "".
std::string anilloSolo(const std::string& desc, const std::string& elemento) {
    const std::string pre = elemento + " canal=";
    if (desc.rfind(pre, 0) != 0) return {};
    const std::string c = desc.substr(pre.size());
    return c.empty() || c.find_first_of(" \t!\"'") != std::string::npos ? std::string() : c;
}

std::string conComillas(const std::string& v) {
    std::string r = "\"";
    for (char c : v) {
        if (c == '\\' || c == '"') r += '\\';
        r += c;
    }
    return r + "\"";
}

} // namespace

Entrada::Entrada(Reloj& reloj, const Lienzo& lienzo, std::string id, const json& ajustes, const Inicio& inicio)
    : reloj_(reloj), lienzo_(lienzo), id_(std::move(id)) {
    {
        std::lock_guard<std::timed_mutex> l(mu_);
        leer(ajustes);
        // Desde que nace: sin esto el primer cambio de ajustes, fuera el que fuera, rearmaba la
        // entrada (una cámara se cortaba un momento y un gráfico quieto desaparecía).
        firma_ = firmaDeArmado();
        // Cómo nace (Inicio): sin uso, la placa no se arma; un lugar vacío, en READY.
        enUso_ = inicio.enUso;
        if (!inicio.enUso) sinUsoDesdeUs_ = g_get_monotonic_time();
        if (inicio.sinGente) {
            const std::string canal = canalAnillo();
            if (!canal.empty()) sinGente_ = inicio.sinGente(canal);
        }
    }
    // Armarla (cientos de ms; segundos con una cámara de red) va al trabajador:
    // quien la crea (el hilo del motor) no espera.
    trabajar(
        [this]() {
            armarSalida();
            armar();
        },
        // La placa se rotula si se va a armar ya: la de una que nace sin uso, cuando la usen
        // (ponerEnUsoYa). Con 200 lugares eran 200 placas dibujadas (el caché guarda 64).
        [this]() {
            if (enUso_.load()) rotularPlaca();
        });
}

void Entrada::trabajar(std::function<void()> f, std::function<void()> sinCandado) {
    ++ocupadas_;
    // En orden y de a uno por entrada, en los hilos compartidos (Trabajos.hpp).
    fila_.encargar([this, f = std::move(f), sinCandado = std::move(sinCandado)]() {
        if (sinCandado) sinCandado();
        {
            std::lock_guard<std::timed_mutex> lm(mu_);
            f();
        }
        --ocupadas_;
    });
}

void Entrada::esperarTrabajos() { fila_.esperar(); }

Entrada::~Entrada() {
    esperarTrabajos();
    std::lock_guard<std::timed_mutex> l(mu_);
    desarmar();
    desarmarSalida();
    reloj_.olvidar(id_);
}

void Entrada::desarmarSalida() {
    if (salidaV_ == nullptr) return;
    sondasSalida_.reset(); // las sondas se sacan antes de soltar el pipeline
    gst_element_set_state(salidaV_, GST_STATE_NULL);
    gst_object_unref(salidaV_);
    salidaV_ = nullptr;
    salidaArmada_ = false;
}

void Entrada::armarSalida() {
    // Sin placa: los archivos (parados no se ven) y lo que pinta la app (manda solo cuando cambia).
    const bool quiere = daVideo() && !medio_ && !estatica_ && hayFabrica("input-selector");
    conPlaca_ = quiere;
    llevaPlaca_ = quiere;
    if (!quiere) {
        desarmarSalida();
        return;
    }
    // Sin nadie que la use, no se arma (ponerEnUso la arma cuando hace falta).
    if (salidaV_ != nullptr || !enUso_) return;
    // Rearmada a pedido con la señal llegando: que espere el primer cuadro (si
    // salta a la placa enseguida, el preview mostraba «sin señal» un instante).
    bool inmediata = true;
    {
        std::lock_guard<std::mutex> lm(medMu_);
        inmediata = ultimoDatoNs_ == 0 || ahoraNs() - ultimoDatoNs_ > 1'000'000'000ULL;
    }
    // La placa: chica (la composición la escala), con el nombre, a los cuadros del lienzo.
    const std::string fps = std::to_string(lienzo_.fpsN) + "/" + std::to_string(lienzo_.fpsD);
    // Un cuadro (ya rotulado: placaDibujada) que se congela: antes rotulaba 30
    // cuadros por segundo por entrada aunque nadie la mirara (docs/desarrollo/MAPA-GPU-CPU.md).
    const std::string placa = "appsrc name=placa format=time caps=video/x-raw,format=BGRA,width=" + std::to_string(kPlacaAncho) +
                              ",height=" + std::to_string(kPlacaAlto) + ",framerate=" + fps +
                              // CON el píxel cuadrado: sin él, d3d12upload fijaba 1/2147483647
                              // y d3d12convert no negociaba (en Windows la placa nunca anduvo).
                              ",pixel-aspect-ratio=1/1 ! " +
                              (gpuVideo() ? subirGpu() + " ! " + texturaGpu(",pixel-aspect-ratio=1/1")
                                          : "videoconvert ! " + capsColorDelLienzo(lienzo_) + ",pixel-aspect-ratio=1/1") +
                              // A un cuadro por segundo (ver «LA PLACA DESCANSA»).
                              " ! imagefreeze name=congela is-live=true ! video/x-raw(ANY),framerate=1/1 ! fs.sink_1";
    // EL CONMUTADOR NO ESPERA: un input-selector deja pasar cada cuadro apenas llega; el
    // vigilante de tic pasa a la placa si no llega nada por el tiempo de «sin señal», y la
    // sonda de su entrada vuelve a la señal con el primer cuadro. Era un fallbackswitch
    // (un agregador en vivo) con min-upstream-latency = la del estudio + 100 ms: retenía
    // cada cuadro hasta su hora + ~100 ms aunque llegara en 5 (el «colchón» de cada entrada
    // antes de la composición, que ya espera sola a la más lenta).
    const std::string d = "input-selector name=fs sync-streams=false cache-buffers=false ! intersink name=sale producer-name=" +
                          entreComillas(productorVideo()) + " sync=false event-types=\"<>\" intersrc producer-name=" +
                          entreComillas(id_ + ":crudo:video") + " max-time=" + std::to_string(ajustes::msANs("entradas.congelarMs", 2500)) + " ! fs.sink_0 " +
                          placa;
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "%1: la placa no se pudo armar (%2): sin placa"),
                                       {id_, ba::diag::utf8Valido(e->message)}));
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return;
    }
    if (GstElement* fuente = gst_bin_get_by_name(GST_BIN(p), "placa")) {
        GstBuffer* hecha = placaDibujada(textoPlaca()); // ya rotulada (rotularPlaca): del caché
        GstBuffer* b = gst_buffer_copy(hecha); // comparte la memoria; las horas son de esta
        gst_buffer_unref(hecha);
        GST_BUFFER_PTS(b) = 0;
        GST_BUFFER_DURATION(b) = GST_CLOCK_TIME_NONE;
        GstFlowReturn r = GST_FLOW_OK;
        g_signal_emit_by_name(fuente, "push-buffer", b, &r);
        gst_buffer_unref(b);
        g_signal_emit_by_name(fuente, "end-of-stream", &r);
        gst_object_unref(fuente);
    }
    // LA PLACA DESCANSA: es siempre la misma imagen, y sale de imagefreeze a UN cuadro por
    // segundo (su caps). Repetida a 30 en la GPU, cada repetición eran dos idas y vueltas con
    // la cola de GL (copiar el buffer copia su GLSyncMeta, soltarlo también) aunque el
    // conmutador la tirara: once lugares vacíos, ~660 por segundo para nada. El compositor
    // repite el último cuadro de la capa (test_composicion: la placa se ve en las 8 miradas).
    if (GstElement* fs = gst_bin_get_by_name(GST_BIN(p), "fs")) {
        g_signal_connect(fs, "notify::active-pad",
                         G_CALLBACK(+[](GObject* o, GParamSpec*, gpointer d) {
                             GstPad* activo = nullptr;
                             g_object_get(o, "active-pad", &activo, nullptr);
                             static_cast<Entrada*>(d)->placaActiva_ =
                                 activo != nullptr && std::string(GST_PAD_NAME(activo)) == "sink_1";
                             if (activo != nullptr) gst_object_unref(activo);
                         }),
                         this);
        gst_object_unref(fs);
    }
    // Con qué arranca: rearmada con la señal llegando, la señal; si no, la placa hasta el
    // primer cuadro. La sonda de la entrada de la señal anota cada cuadro (el vigilante de
    // tic) y, si estaba en la placa, vuelve a la señal en ese mismo cuadro.
    if (GstElement* fs = gst_bin_get_by_name(GST_BIN(p), "fs")) {
        GstPad* senal = gst_element_get_static_pad(fs, "sink_0");
        GstPad* placaPad = gst_element_get_static_pad(fs, "sink_1");
        if (senal != nullptr && placaPad != nullptr) {
            g_object_set(fs, "active-pad", inmediata ? placaPad : senal, nullptr);
            placaActiva_ = inmediata;
        }
        // Para el TAKE (esperandoSenal): arrancó en la placa y su señal todavía no llegó.
        senalTrasArmar_ = !inmediata;
        salidaArmadaUs_ = g_get_monotonic_time();
        ultimoPrimarioUs_ = g_get_monotonic_time(); // el plazo de «sin señal» corre desde ahora
        if (senal != nullptr) {
            gst_pad_add_probe(
                senal, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad* pad, GstPadProbeInfo*, gpointer d) -> GstPadProbeReturn {
                    auto* e = static_cast<Entrada*>(d);
                    e->ultimoPrimarioUs_.store(g_get_monotonic_time(), std::memory_order_relaxed);
                    e->senalTrasArmar_.store(true, std::memory_order_relaxed);
                    if (e->placaActiva_.load(std::memory_order_relaxed))
                        if (GstElement* sel = gst_pad_get_parent_element(pad)) {
                            g_object_set(sel, "active-pad", pad, nullptr); // volvió la señal
                            gst_object_unref(sel);
                        }
                    return GST_PAD_PROBE_OK;
                },
                this, nullptr);
            gst_object_unref(senal);
        }
        if (placaPad != nullptr) {
            // Cada cuadro de la placa que pasa al aire (la placa activa): el compositor lo
            // sostiene su duración entera (un segundo: sale a 1 cps), aunque la señal ya haya
            // vuelto. esperandoSenal lo espera, así el TAKE no corta con la placa a la vista.
            ultimaPlacaUs_ = 0;
            gst_pad_add_probe(
                placaPad, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad*, GstPadProbeInfo*, gpointer d) -> GstPadProbeReturn {
                    auto* e = static_cast<Entrada*>(d);
                    if (e->placaActiva_.load(std::memory_order_relaxed))
                        e->ultimaPlacaUs_.store(g_get_monotonic_time(), std::memory_order_relaxed);
                    return GST_PAD_PROBE_OK;
                },
                this, nullptr);
            gst_object_unref(placaPad);
        }
        gst_object_unref(fs);
    }
    reloj_.adoptar(p);
    fuentesDePruebaEnHora(p, reloj_.ahora());
    gst_element_set_state(p, GST_STATE_PLAYING);
    salidaV_ = p;
    salidaArmada_ = true;
    revisarTareas_ = 150; // el appsrc de la placa manda un cuadro y termina
}

// La placa puede salir al aire: en el idioma del evento. Se dibuja al armar la salida
// (armarSalida/rotularPlaca); una ya armada sigue como estaba y la próxima vez que se
// arme (se rearma al volver a usarse tras el reposo, o con la entrada) sale en el nuevo.
// Los nombres que pone el programa también: adentro siguen en español, que es como se los busca.
std::string Entrada::textoPlaca() const {
    std::string visible = nombre_.empty() ? id_ : nombre_;
    for (const auto& [original, traducido] :
         {std::pair<std::string, std::string>{"Remoto con la palabra", ba::i18n::traducirEvento("motor", "Remoto con la palabra")},
          std::pair<std::string, std::string>{"Invitado ", ba::i18n::traducirEvento("motor", "Invitado ")}}) {
        if (visible.starts_with(original)) {
            visible.replace(0, original.size(), traducido);
            break;
        }
    }
    for (const auto& [original, traducido] :
         {std::pair<std::string, std::string>{" — contenido", ba::i18n::traducirEvento("motor", " — contenido")},
          std::pair<std::string, std::string>{" — pantalla", ba::i18n::traducirEvento("motor", " — pantalla")}}) {
        if (visible.ends_with(original)) {
            visible.replace(visible.size() - original.size(), original.size(), traducido);
            break;
        }
    }
    return llenar(ba::i18n::traducirEvento("motor", "%1 — sin señal"), {visible});
}

void Entrada::rotularPlaca() {
    // La primera placa del proceso arranca el dibujante de texto (textoverlay, Pango, las
    // letras): ~300 ms, y las demás esperan en su candado. Con el de la entrada tomado,
    // cualquiera que la mirara esperaba con ella (el motor, al poner una escena al aire).
    std::string texto;
    {
        std::lock_guard<std::timed_mutex> l(mu_);
        if (!daVideo() || medio_ || estatica_) return;
        texto = textoPlaca();
    }
    gst_buffer_unref(placaDibujada(texto));
}

void Entrada::ponerEnUso(bool si) {
    enUso_ = si;
    // Lo llama el bucle del motor: con la entrada ocupada no se espera, lo hace tic.
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) {
        usoPendiente_ = true;
        return;
    }
    ponerEnUsoYa();
}

void Entrada::ponerEnUsoYa() {
    const bool si = enUso_.load();
    ponerCpsDelAnillo();
    aplicarReposoYa(); // una de un lugar vacío que se empieza (o deja) de mostrar
    if (!si) {
        if (sinUsoDesdeUs_ == 0) sinUsoDesdeUs_ = g_get_monotonic_time();
        return;
    }
    sinUsoDesdeUs_ = 0;
    // Armarla tarda (rotularla, el pipeline en la GPU): al trabajador, como al crearla.
    // Esto corre en el bucle del motor, con su candado (al poner una escena al aire): la
    // esperaba entera (~300 ms la primera). Mientras tanto la entrada no da cuadros.
    if (conPlaca_ && salidaV_ == nullptr && !rearmando_.exchange(true)) {
        const std::int64_t t0 = g_get_monotonic_time();
        trabajar(
            [this, t0]() {
                rearmando_ = false;
                if (salidaV_ != nullptr || !enUso_) return;
                armarSalida();
                if (salidaV_ != nullptr)
                    registrar(Nivel::Info, llenar(traducir("motor", "%1: placa rearmada en %2 ms"),
                                                  {id_, std::to_string((g_get_monotonic_time() - t0) / 1000)}));
            },
            [this]() { rotularPlaca(); });
    }
}

std::string Entrada::canalAnillo() const {
    std::lock_guard<std::mutex> l(canalesM_);
    return !canalVideo_.empty() ? canalVideo_ : canalAudio_;
}

int Entrada::cuadrosDeVentana() const {
    // Lo de un anillo del gateway (un invitado, el remoto) llega con la hora de su contenido:
    // tras un cuadro clave atrasado, 3-4 juntos con sus horas parejas. La cola de antes de los
    // filtros guarda lo que entra en la ventana de latencia del estudio (lo que el compositor
    // todavía puede mostrar) en vez del último: con uno, la ráfaga se pisaba ahí. Más que la
    // ventana no: si un filtro no da abasto, lo que se acumula llega tarde igual (y se cuenta,
    // alSalir). Lo demás (una cámara, un archivo), el último: lo que tarda de más se tira.
    if (!videoDeAnillo()) return 1;
    const double periodoNs = lienzo_.fpsN > 0 ? 1e9 * lienzo_.fpsD / lienzo_.fpsN : 1e9 / 30;
    const auto n = static_cast<int>(static_cast<double>(reloj_.latencia()) / periodoNs);
    return std::clamp(n, 2, 16);
}

bool Entrada::videoDeAnillo() const {
    std::lock_guard<std::mutex> l(canalesM_);
    return !canalVideo_.empty();
}

bool Entrada::audioDeAnillo() const {
    std::lock_guard<std::mutex> l(canalesM_);
    return !canalAudio_.empty();
}

void Entrada::ponerSinGente(bool si) {
    if (sinGente_.exchange(si) == si) return;
    // Lo llama el bucle del motor: con la entrada ocupada no se espera, lo hace tic.
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) {
        reposoPendiente_ = true;
        return;
    }
    aplicarReposoYa();
}

void Entrada::aplicarReposoYa() {
    if (pipeline_ == nullptr || quiereDormir() == dormida_.load() || reposoEncargado_.exchange(true)) return;
    // Cambiar de estado espera a GStreamer: al trabajador, como armar.
    trabajar([this]() {
        reposoEncargado_ = false;
        cambiarReposo();
    });
}

void Entrada::cambiarReposo() {
    const bool dormir = quiereDormir();
    if (pipeline_ == nullptr || dormir == dormida_.load()) return;
    const std::int64_t t0 = g_get_monotonic_time();
    // READY: sin hilos de streaming ni trabajo (el lector común la suelta); el pipeline,
    // las negociaciones de la GPU y los ajustes quedan armados. PLAYING: con el reloj y el
    // base_time del estudio de siempre (Reloj::adoptar), la hora vale tal cual.
    gst_element_set_state(pipeline_, dormir ? GST_STATE_READY : GST_STATE_PLAYING);
    dormida_ = dormir;
    const std::string ms = std::to_string((g_get_monotonic_time() - t0) / 1000);
    if (dormir) {
        despiertaNs_ = 0;
        registrar(Nivel::Info, llenar(traducir("motor", "%1: en reposo (no hay nadie en su lugar) en %2 ms"), {id_, ms}));
        return;
    }
    {
        std::lock_guard<std::mutex> lm(medMu_);
        datosAlDespertar_ = cuadros_ + bloques_;
    }
    despiertaNs_ = ahoraNs();
    vigiaDatos_.empezar(datosAlDespertar_, despiertaNs_); // el vigía de «no llegan datos» cuenta desde ahora
    registrar(Nivel::Info, llenar(traducir("motor", "%1: llegó alguien a su lugar: anda en %2 ms"), {id_, ms}));
}

void Entrada::ponerCpsDelAnillo() {
    if (pipeline_ == nullptr || !anilloComunV_) return;
    if (GstElement* a = gst_bin_get_by_name(GST_BIN(pipeline_), "ba_anillo")) {
        // Sin usar pasa 2 por segundo (la sonda de ba_origen): los demás ni se copian.
        g_object_set(a, "cps-max", enUso_.load() ? 0 : 2, nullptr);
        gst_object_unref(a);
    }
}

bool Entrada::esperandoSenal() const {
    // Un lugar vacío muestra la placa a propósito: no se espera.
    if (sinGente_.load()) return false;
    // En uso pero con la salida desarmada (descansó sin uso y se está rearmando): no da
    // cuadros todavía. Una capa nueva no tendría cuadro igual; esto es para la de una
    // escena interna, que pasó cuadros hace rato y quedó «lista».
    if (enUso_.load() && llevaPlaca_.load() && !salidaArmada_.load()) return true;
    // Volvió la señal, pero el último cuadro de la placa sigue al aire en la composición
    // hasta que vence (dura kPlacaCuadroUs): sin esto el TAKE cortaba y se veía la placa
    // ~300-400 ms en el lugar del invitado (test_composicion, «la nueva entera al aire»).
    if (!placaActiva_.load()) {
        const std::int64_t placa = ultimaPlacaUs_.load();
        if (placa != 0 && g_get_monotonic_time() - placa < kPlacaCuadroUs) return true;
    }
    // Una que ya estaba sin señal de antes (armada hace rato) tampoco se espera.
    if (!placaActiva_.load() || senalTrasArmar_.load()) return false;
    const std::int64_t armada = salidaArmadaUs_.load();
    return armada != 0 && g_get_monotonic_time() - armada < kEsperaSenalUs;
}

bool Entrada::enPlaca() const {
    std::lock_guard<std::timed_mutex> l(mu_);
    return enPlacaSinLock();
}

bool Entrada::enPlacaSinLock() const {
    if (salidaV_ == nullptr) return false;
    GstElement* fs = gst_bin_get_by_name(GST_BIN(salidaV_), "fs");
    if (fs == nullptr) return false;
    GstPad* activo = nullptr;
    g_object_get(fs, "active-pad", &activo, nullptr);
    const bool placa = activo != nullptr && std::string(GST_PAD_NAME(activo)) == "sink_1";
    if (activo != nullptr) gst_object_unref(activo);
    gst_object_unref(fs);
    return placa;
}

void Entrada::leer(const json& a) {
    uri_ = a.value("uri", std::string());
    descripcion_ = a.value("pipeline", std::string());
    descripcionAudio_ = a.value("pipeline_audio", std::string());
    camara_ = a.value("camara", std::string());
    ventanaApp_.clear();
    ventanaTitulo_.clear();
    camaraModo_ = a.value("camara_modo", std::string());
    microfono_ = a.value("microfono", std::string());
    rack_ = a.value("rack", std::string());
    normalizar_ = a.value("normalizar", true);
    colorReal_ = a.value("color_real", std::string());
    desentrelazar_ = a.value("desentrelazar", std::string("auto"));
    campo_ = a.value("campo", std::string("auto"));
    // Lo que va a una descripción de gst-launch: solo lo que se espera.
    if (colorReal_.find_first_not_of("0123456789:") != std::string::npos) colorReal_.clear();
    static const char* kMetodos[] = {"auto", "no", "tomsmocomp", "greedyh", "greedyl", "vfir", "linear", "scalerbob", "yadif"};
    if (std::find(std::begin(kMetodos), std::end(kMetodos), desentrelazar_) == std::end(kMetodos)) desentrelazar_ = "auto";
    if (campo_ != "tff" && campo_ != "bff") campo_ = "auto";
    conAudio_ = a.value("audio", true);
    // «auto» (la de su tipo) se guarda como null: value() con un null tira; se mira el tipo.
    estudio_ = a.contains("estudio") && a["estudio"].is_boolean() ? a["estudio"].get<bool>() : true;
    ntpSync_ = a.value("ntp_sync", true);
    transporteRtsp_ = a.value("rtsp_transporte", std::string());
    if (transporteRtsp_ != "tcp" && transporteRtsp_ != "udp") transporteRtsp_.clear();
    tlsCa_ = a.value("tls_ca", std::string());
    reconectarMs_ = static_cast<int>(std::clamp<std::int64_t>(entero(a, "reconectar_s", 1), 0, 60)) * 1000;
    latenciaMs_ = entero(a, "latencia", 0);
    desfaseMs_ = entero(a, "desfase", 0);
    desfaseAudioMs_ = entero(a, "desfase_audio", 0);
    desfaseVideoMs_ = std::max<std::int64_t>(0, entero(a, "desfase_video", 0));
    superres_ = a.value("superres", false);
    superresMotor_ = a.value("superres_motor", std::string());
    // Relativa a los datos (o una ruta de antes de mover la carpeta): la de ahora.
    superresModelo_ = a.value("superres_modelo", std::string()).empty()
                          ? std::string()
                          : ba::platform::rutaDeDatos(a.value("superres_modelo", std::string())).string();
    medio_ = a.value("medio", false);
    nombre_ = a.value("nombre", std::string());
    bucle_ = a.value("looping", false);
    limpiarAlTerminar_ = a.value("clear_on_media_end", true);
    if (medio_) {
        const std::string f = a.value("local_file", std::string());
        if (!f.empty()) {
            if (gchar* u = gst_filename_to_uri(f.c_str(), nullptr)) {
                uri_ = u;
                g_free(u);
            }
        }
    }
    // Los tipos: arman su propia cadena (lo que antes daba OBS).
    const std::string tipo = a.value("tipo", std::string());
    deApp_ = tipo == "app";
    opcional_ = (deApp_ && !a.value("espera", true)) || (tipo == "imagen" && a.value("archivo", std::string()).empty());
    estatica_ = tipo == "color" || tipo == "imagen" || tipo == "texto" || tipo == "app";
    fija_ = tipo == "color" || tipo == "imagen" || tipo == "texto";
    // La clase de sincronía de fábrica: lo que viene de afuera (un invitado por WebRTC, la
    // sesión remota: llegan por un anillo) y lo que se comparte (ventanas, pantallas, la app)
    // va con su propia demora; las cámaras, capturadoras y micrófonos de la sala, sincronizados.
    claseExplicita_ = a.contains("estudio") && a["estudio"].is_boolean();
    if (!claseExplicita_)
        estudio_ = !(descripcion_.find("anillo") != std::string::npos || tipo == "ventana" || tipo == "pantalla" || tipo == "app");
    const int w = a.value("ancho", lienzo_.ancho), h = a.value("alto", lienzo_.alto);
    const std::string tam = ",width=" + std::to_string(std::max(2, w)) + ",height=" + std::to_string(std::max(2, h));
    bool alfaTipo = false;
    if (tipo == "color") {
        // Un cuadro, congelado: no cambia (antes, 30 cuadros por segundo del lienzo).
        descripcion_ = "videotestsrc num-buffers=1 pattern=solid-color foreground-color=" + argb(a.value("color", json()), "0xff000000") +
                       " ! video/x-raw,format=BGRA" + tam + ",framerate=" + std::to_string(lienzo_.fpsN) + "/" +
                       std::to_string(lienzo_.fpsD) + " ! imagefreeze is-live=true";
        alfaTipo = true;
        conAudio_ = false;
    } else if (tipo == "imagen") {
        descripcion_ = "filesrc location=" + conComillas(a.value("archivo", std::string())) +
                       " ! decodebin ! videoconvert ! video/x-raw,format=BGRA ! imagefreeze is-live=true";
        alfaTipo = true;
        conAudio_ = false;
    } else if (tipo == "texto") {
        // Dibujado UNA vez con el dibujante compartido (textoDibujado): cada
        // textoverlay propio armaba su mapa de tipografías (~50 ms por rótulo).
        rotulo_ = std::make_shared<Rotulo>();
        rotulo_->texto = a.value("texto", std::string());
        rotulo_->fuente = a.value("fuente", std::string("Sans")) + (a.value("negrita", true) ? " Bold " : " ") +
                          std::to_string(a.value("tamano", 48));
        const std::string ha = a.value("alineacion", std::string("centro"));
        const std::string va = a.value("vertical", std::string("centro"));
        rotulo_->ha = ha == "izquierda" ? "left" : ha == "derecha" ? "right" : "center";
        rotulo_->va = va == "arriba" ? "top" : va == "abajo" ? "bottom" : "center";
        rotulo_->color = argb(a.value("color", json()), "0xffffffff");
        rotulo_->contorno = a.value("contorno", false);
        rotulo_->colorContorno = argb(a.value("color_contorno", json()), "0xff000000");
        rotulo_->ancho = std::max(2, w);
        rotulo_->alto = std::max(2, h);
        rotulo_->fondo = 0x00000000;
        // Las caps del appsrc van tal cual (no se fijan contra lo de abajo): sin el píxel
        // cuadrado, d3d12 no negocia; sin interlace-mode, en la CPU tampoco: la normalización
        // pide progressive y el imagefreeze rechaza unas caps que no lo dicen (not-negotiated:
        // el rótulo no salía nunca y el corte a su escena no llegaba).
        descripcion_ = "appsrc name=ba_texto format=time caps=video/x-raw,format=BGRA" + tam + ",framerate=" +
                       std::to_string(lienzo_.fpsN) + "/" + std::to_string(lienzo_.fpsD) +
                       ",pixel-aspect-ratio=1/1,interlace-mode=progressive ! imagefreeze is-live=true";
        alfaTipo = true;
        conAudio_ = false;
    } else if (tipo == "app") {
        descripcion_ = "appsrc name=ba_app is-live=true format=time do-timestamp=true max-bytes=0 block=false ! "
                       "imagefreeze is-live=true allow-replace=true";
        alfaTipo = true;
        conAudio_ = false;
    }
    // En la GPU, lo estático se sube UNA vez (antes del imagefreeze, que repite la textura).
    if (estatica_ && gpuVideo()) {
        const auto i = descripcion_.rfind("imagefreeze");
        if (i != std::string::npos)
            descripcion_.insert(i, subirGpu() + " ! " + texturaGpu() + " ! ");
    }
    // LO FIJO (color, imagen, texto) A UN CUADRO POR SEGUNDO: imagefreeze repetía 30 por
    // segundo algo que no cambia, y en la GPU cada repetición son DOS idas y vueltas con la
    // cola de GL (copiar el buffer copia su GLSyncMeta, y soltarlo también la toca): ~60 por
    // segundo por fuente, para nada. El compositor repite el último cuadro de la capa. Un
    // texto nuevo rearma la entrada (sale enseguida). Lo de la app (tipo app) no: anima.
    if (fija_ && descripcion_.find("imagefreeze") != std::string::npos) descripcion_ += " ! video/x-raw(ANY),framerate=1/1";
    if (tipo == "pantalla") {
        // La pantalla elegida (por su nombre y su recuadro): Capturas.
        descripcion_ = origenPantalla(a);
        conAudio_ = false;
    } else if (tipo == "ventana") {
        // La ventana de una aplicación: se busca viva en cada armado (armar).
        ventanaApp_ = a.value("app", std::string());
        ventanaTitulo_ = a.value("titulo", std::string());
        ventanaCursor_ = a.value("cursor", true);
        descripcion_.clear();
        conAudio_ = false;
    }
    const json fl = comoJson(a.value("filtros", json()));
    filtrosV_ = leerFiltros(fl.is_object() ? fl.value("video", json::array()) : json::array());
    filtrosA_ = leerFiltros(fl.is_object() ? fl.value("audio", json::array()) : json::array());
    alfa_ = alfaTipo || (fl.is_object() && fl.value("alfa", false));
    for (auto& f : leerFiltros(comoJson(a.value("filtros_audio", json()))))
        filtrosA_.push_back(std::move(f));
    nombresUnicos(filtrosA_); // las dos listas de audio, juntas
    // LOS ANILLOS, SIN UN HILO CADA UNO: un canal leído tal cual (la cámara, la pantalla y
    // el audio de cada lugar, el remoto, la grilla) lo lee el lector común de su medio
    // (baipc: bavideoanillocomun, baanillocomun; un hilo para todo el video y uno para todo
    // el audio, en vez de un hilo y una cola por canal). Ver armar: sin la cola de atrás.
    std::string canalV = anilloSolo(descripcion_, "bavideoanillo"), canalA = anilloSolo(descripcionAudio_, "baanillo");
    anilloComunV_ = !canalV.empty() && hayFabrica("bavideoanillocomun");
    anilloComunA_ = !canalA.empty() && hayFabrica("baanillocomun");
    if (anilloComunV_) descripcion_ = "bavideoanillocomun name=ba_anillo canal=" + canalV;
    if (anilloComunA_) descripcionAudio_ = "baanillocomun canal=" + canalA;
    daVideoSinCandado_ = daVideo();
    daAudioSinCandado_ = daAudio();
    std::lock_guard<std::mutex> lc(canalesM_);
    canalVideo_ = std::move(canalV);
    canalAudio_ = std::move(canalA);
}

bool Entrada::daVideo() const {
    return !camara_.empty() || !descripcion_.empty() || !uri_.empty() || !ventanaApp_.empty() || !ventanaTitulo_.empty();
}
void Entrada::nivelAudio(float pico[2], float rms[2]) const {
    std::lock_guard<std::mutex> l(medMu_);
    const bool fresco = picoAudioNs_ != 0 && ahoraNs() - picoAudioNs_ < 1'000'000'000ULL;
    for (int c = 0; c < 2; ++c) {
        const double p = picoCanal_[c], r = std::sqrt(cuadradoCanal_[c]);
        pico[c] = fresco && p > 1e-5 ? static_cast<float>(20.0 * std::log10(p)) : -100.0f;
        rms[c] = fresco && r > 1e-5 ? static_cast<float>(20.0 * std::log10(r)) : -100.0f;
    }
}

bool Entrada::daAudio() const { return conAudio_ && (!descripcionAudio_.empty() || !uri_.empty()); }

void Entrada::actualizar(const json& ajustes, std::function<void()> despues) {
    trabajar([this, ajustes, despues = std::move(despues)]() {
        actualizarYa(ajustes);
        if (despues) despues();
    });
}

std::string Entrada::firmaDeArmado() const {
    return uri_ + "|" + descripcion_ + "|" + descripcionAudio_ + "|" + camara_ + "|" + ventanaApp_ + "/" +
           ventanaTitulo_ + (ventanaCursor_ ? "+c" : "") + "|" +
           camaraModo_ + "|" + microfono_ + "|" + rack_ + "|" + (normalizar_ ? "n" : "") +
           colorReal_ + "/" + desentrelazar_ + "/" + campo_ + "|" +
           (conAudio_ ? "a" : "") + (medio_ ? "m" : "") + "|" + std::to_string(latenciaMs_) + "|" +
           transporteRtsp_ + "/" + tlsCa_ + "/" + std::to_string(reconectarMs_) + "|" +
           superresMotor_ + superresModelo_ + (superres_ ? "s" : "") + "|" +
           firmaDe(filtrosV_, filtrosA_, alfa_) + "|" +
           // Lo que dice un rótulo no está en su descripción (se dibuja aparte, ver armar).
           (rotulo_ ? rotulo_->clave() : std::string());
}

void Entrada::actualizarYa(const json& ajustes) {
    const std::string firmaAntes = firma_;
    const auto vAntes = filtrosV_;
    const auto aAntes = filtrosA_;
    leer(ajustes);
    const std::string firma = firmaDeArmado();
    if (firma == firmaAntes && pipeline_ != nullptr) {
        // Lo mismo: solo las propiedades que se cambian andando, el desfase y el bucle.
        ponerEnVivo(pipeline_, filtrosV_, "ba_f_");
        ponerEnVivo(pipeline_, filtrosA_, "ba_fa_");
        corregirOffset();
        return;
    }
    firma_ = firma;
    entrelazada_ = false; // otra señal: se vuelve a mirar
    // Un rearme pedido (cambió la configuración): unos segundos sin cuadros son
    // esperables y no son una caída (ver «rearmada_hace_s»).
    if (pipeline_ != nullptr) rearmePedidoNs_ = ahoraNs();
    desarmar();
    armarSalida(); // pudo pasar a tener (o dejar de tener) video, o ser un archivo
    armar();
}

void Entrada::analizarEmpezar() {
    std::lock_guard<std::timed_mutex> l(mu_);
    sondas_.reset();
    sondasSalida_.reset();
    analisisCortado_ = nullptr;
    if (pipeline_ != nullptr) sondas_ = std::make_unique<Sondas>(pipeline_);
    // La salida (la placa «sin señal»): otro pipeline, entre la entrada y quien la consume.
    if (salidaV_ != nullptr) sondasSalida_ = std::make_unique<Sondas>(salidaV_);
}

nlohmann::json Entrada::analizarTerminar() {
    std::lock_guard<std::timed_mutex> l(mu_);
    if (sondas_) {
        nlohmann::json r = sondas_->terminar();
        sondas_.reset();
        // Lo de su salida va a continuación, con «salida/» adelante: es lo último que pasa
        // antes de la composición.
        if (sondasSalida_) {
            nlohmann::json s = sondasSalida_->terminar();
            sondasSalida_.reset();
            // La edad con que la entrada entrega a su salida (lo que entra a su intersink de video).
            double entrega = -1;
            for (const auto& el : r.value("elementos", nlohmann::json::array()))
                if (el.value("nombre", std::string()) == "ba_iv" && el.contains("edad_entrada_ms"))
                    entrega = el["edad_entrada_ms"].get<double>();
            for (auto& el : s.value("elementos", nlohmann::json::array())) {
                el["nombre"] = "salida/" + el.value("nombre", std::string());
                // Su intersrc no es una fuente: recibe lo de la entrada. Lo suyo es lo que esperó en
                // el traspaso (si el conmutador de la placa frena, el cuadro espera acá), no la edad entera.
                if (el.value("fabrica", std::string()) == "intersrc" && el.value("fuente", false)) {
                    el.erase("fuente");
                    el["traspaso"] = true;
                    if (entrega >= 0 && el.contains("edad_salida_ms")) {
                        el["edad_entrada_ms"] = entrega;
                        el["agrega_ms"] = std::max(0.0, el["edad_salida_ms"].get<double>() - entrega);
                        el["agrega_ms"] = std::round(el["agrega_ms"].get<double>() * 100) / 100;
                    } else {
                        el.erase("agrega_ms");
                    }
                }
                r["elementos"].push_back(el);
            }
            for (auto& c : s.value("cruces", nlohmann::json::array())) {
                c["elemento"] = "salida/" + c.value("elemento", std::string());
                r["cruces"].push_back(c);
            }
        }
        return r;
    }
    if (!analisisCortado_.is_null()) {
        nlohmann::json r = analisisCortado_;
        analisisCortado_ = nullptr;
        return r;
    }
    return {{"error", traducir("motor", "no hay un análisis en curso en esta entrada")}};
}

void Entrada::desarmar() {
    dormida_ = false; // sin pipeline no hay reposo (armar lo vuelve a decidir)
    // Un análisis en curso: las sondas se sacan ANTES de destruir el pipeline.
    if (sondas_) {
        analisisCortado_ = sondas_->terminar();
        analisisCortado_["rearmada"] = true;
        sondas_.reset();
    }
    if (pipeline_ != nullptr) {
        guardarEstados();
        gst_element_set_state(pipeline_, GST_STATE_NULL);
        gst_object_unref(pipeline_);
        pipeline_ = nullptr;
    }
    if (!origenRed_.empty()) {
        origen_red::soltar(origenRed_);
        origenRed_.clear();
    }
    baseAplicada_ = GST_CLOCK_TIME_NONE;
    appAncho_ = appAlto_ = 0;
    realineadoV_ = realineadoA_ = 0;
    medVAntes_ = medAAntes_ = 0;
}

void Entrada::guardarEstados() {
    // Convención: un elemento de la cadena con propiedad `estado` (texto, de
    // lectura y escritura) la conserva cuando la cadena se rearma.
    GstIterator* it = gst_bin_iterate_elements(GST_BIN(pipeline_));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* e = GST_ELEMENT(g_value_get_object(&v));
        GParamSpec* ps = g_object_class_find_property(G_OBJECT_GET_CLASS(e), "estado");
        if (ps != nullptr && ps->value_type == G_TYPE_STRING && (ps->flags & G_PARAM_READWRITE) == G_PARAM_READWRITE) {
            gchar* t = nullptr;
            g_object_get(e, "estado", &t, nullptr);
            gchar* nombre = gst_object_get_name(GST_OBJECT(e));
            if (t != nullptr && nombre != nullptr) estados_[nombre] = t;
            g_free(t);
            g_free(nombre);
        }
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
}

void Entrada::programarReintento() {
    // 0,2 / 0,5 / 1 / 2 s y después el doble, hasta el tope (Configuración: «reintentos de una entrada»).
    static const std::uint64_t kEsperas[] = {200'000'000ULL, 500'000'000ULL, 1'000'000'000ULL, 2'000'000'000ULL};
    std::uint64_t espera = kEsperas[std::min(reintentos_, 3)];
    for (int i = 3; i < reintentos_ && espera < g_reintentoMaxNs.load(); ++i) espera *= 2;
    reintentoNs_ = ahoraNs() + std::min(espera, g_reintentoMaxNs.load());
    ++reintentos_;
}

void Entrada::armar() {
    desarmar();
    controlEnviado_ = false; // la cadena nueva lo recibe apenas pasen cuadros
    segmentoListo_ = false;
    medioQuietoNs_ = 0;
    avisos_.clear();
    error_.clear();
    if (uri_.empty() && descripcion_.empty() && descripcionAudio_.empty() && camara_.empty() && ventanaApp_.empty() &&
        ventanaTitulo_.empty())
        return;
    // Un dispositivo del equipo que no está: a esperar que aparezca (el vigía avisa).
    // aviso: «el micrófono X: se espera a que se conecte» (al registro); error: «… esperando que …».
    const auto esperar = [this](const std::string& aviso, const std::string& error) {
        if (!esperaDispositivo_) registrar(Nivel::Aviso, llenar(traducir("motor", "%1: %2"), {id_, aviso}));
        error_ = error;
        esperaDispositivo_ = true;
        genVista_ = Vigia::el().generacion();
        esperaDesdeNs_ = ahoraNs();
    };
    // macOS: con el aviso del permiso sin contestar, abrir el dispositivo deja trabado este hilo (y
    // después, el cierre del programa).
    const auto usa = [this](const char* elemento) {
        return descripcion_.find(elemento) != std::string::npos || descripcionAudio_.find(elemento) != std::string::npos;
    };
    esperaPermiso_ = ((!microfono_.empty() || usa("osxaudiosrc")) && !permisoContestado(Permiso::Microfono)) ||
                     ((!camara_.empty() || (usa("avfvideosrc") && !usa("capture-screen=true"))) && !permisoContestado(Permiso::Camara));
    if (esperaPermiso_) {
        esperar(traducir("motor", "macOS pide permiso para el micrófono o la cámara: se espera a que lo contestes"),
                traducir("motor", "Contestá el permiso de macOS para el micrófono o la cámara"));
        return;
    }
    if (!microfono_.empty() && microfono_ != "default" && !Vigia::el().hay(false, microfono_)) {
        esperar(llenar(traducir("motor", "el micrófono %1: se espera a que se conecte"), {microfono_}),
                llenar(traducir("motor", "el micrófono %1: esperando que se conecte"), {microfono_}));
        return;
    }
    std::string origenV = descripcion_;
    if (!camara_.empty()) {
        origenV = origenDeCamara(camara_, camaraModo_, lienzo_, &modoCamara_);
        if (origenV.empty()) {
            esperar(llenar(traducir("motor", "la cámara %1: se espera a que se conecte"), {camara_}),
                    llenar(traducir("motor", "la cámara %1: esperando que se conecte"), {camara_}));
            return;
        }
    }
    if (!ventanaApp_.empty() || !ventanaTitulo_.empty()) {
        origenV = origenVentana(ventanaApp_, ventanaTitulo_, ventanaCursor_);
        if (origenV.empty()) {
            const std::string cual = ventanaApp_.empty() ? ventanaTitulo_ : ventanaApp_;
            esperar(llenar(traducir("motor", "la ventana de «%1»: se espera a que se abra"), {cual}),
                    llenar(traducir("motor", "la ventana de «%1»: esperando que se abra"), {cual}));
            return;
        }
    }
    if (esperaDispositivo_)
        registrar(Nivel::Info, llenar(ventanaApp_.empty() && ventanaTitulo_.empty()
                                          ? traducir("motor", "%1: apareció el dispositivo, se conecta")
                                          : traducir("motor", "%1: se abrió la ventana, se captura"),
                                      {id_}));
    esperaDispositivo_ = false;

    // NORMALIZAR (de fábrica): desentrelaza si hace falta, lleva a los cuadros
    // del lienzo, al color del estudio y a píxel cuadrado. Una cámara rara entra
    // como las demás. El tamaño queda: lo escala la composición.
    const std::string fps = std::to_string(lienzo_.fpsN) + "/" + std::to_string(lienzo_.fpsD);
    std::string capsVideo = "video/x-raw";
    std::string antes = "videoconvert ! ";
    // El desentrelazador de CPU: lo que diga la señal, o el de la tarjeta Normalizar
    // (fuerza: la fuente dice progresiva y no lo es).
    const std::string desentrelazar =
        desentrelazar_ == "no" ? std::string()
        : desentrelazar_ == "auto"
            ? std::string("deinterlace mode=auto ! ")
            : "deinterlace mode=interlaced method=" + desentrelazar_ + (campo_ != "auto" ? " fields=all tff=" + campo_ : "") + " ! ";
    // EL RITMO: lo en vivo solo TIRA lo que sobra (una cámara a 60 en un lienzo de 30); no repite.
    // El compositor ya repite el último cuadro de una entrada a la que le falta uno, y un
    // videorate que repite se queda con cada cuadro hasta ver el siguiente cuando las horas de
    // la cámara no caen justo en la grilla (Media Foundation estampa al entregar): retenía ~2
    // cuadros (70 ms medidos con la C910). Un archivo sí necesita el videorate completo.
    // Solo TIRAR sirve si la fuente da al menos los cuadros del lienzo (con menos no negocia:
    // no puede llegar a 30 sin repetir): una cámara cuyo modo elegido los da. El resto (red,
    // invitados, menos cuadros, archivos), el videorate completo.
    const double cpsLienzo = lienzo_.fpsD > 0 ? static_cast<double>(lienzo_.fpsN) / lienzo_.fpsD : 30.0;
    const bool soloTira = !medio_ && !camara_.empty() && modoCamara_.is_object() && modoCamara_.value("cps", 0.0) >= cpsLienzo - 0.5;
    // Lo FIJO (color, imagen, texto) sale a UN cuadro por segundo (ver «LO FIJO … A UN CUADRO
    // POR SEGUNDO»): sin videorate y con 1/1 en las caps de la normalización. En la CPU, el
    // videorate y las caps a los cuadros del lienzo lo volvían a llevar a 30 (en la GPU la
    // normalización ya lo saltea: lo estático no lleva ritmo ni cuadros). El compositor
    // repite el último cuadro de la capa.
    const std::string ritmoV = fija_      ? std::string()
                               : soloTira ? "videorate skip-to-first=true drop-only=true ! "
                                          : "videorate skip-to-first=true ! ";
    const std::string fpsNormal = fija_ ? std::string("1/1") : fps;
    // Una cámara a 29,97 en un lienzo de 30 (F2-17): el videorate repite un cuadro cada ~33 s.
    // Se avisa (lo que repite y tira de verdad lo cuenta tiempos_pipeline); no se cambia nada.
    if (!camara_.empty() && modoCamara_.is_object())
        if (std::string a = avisoDeCadenciaDeCamara(modoCamara_.value("cps", 0.0), lienzo_); !a.empty())
            avisos_.push_back(std::move(a));
    if (normalizar_) {
        antes = desentrelazar + ritmoV + "videoconvertscale ! ";
        capsVideo = capsColorDelLienzo(lienzo_) + ",interlace-mode=progressive,pixel-aspect-ratio=1/1,framerate=" + fpsNormal;
    }
    // LOS FILTROS (las tarjetas del grafo). La superresolución vieja es uno más.
    std::vector<Filtro> filtrosV = filtrosV_;
    if (filtrosV.empty()) {
        const std::string motor = !superresMotor_.empty() ? superresMotor_ : (superres_ ? "apple" : "");
        Filtro sr{"superres", "", "superres", "", false, {}};
        if (motor == "apple")
            sr.elemento = "bavtsuperres";
        else if (motor == "fsr")
            sr.elemento = "bafsr";
        else if (motor == "onnx" && !superresModelo_.empty()) {
            sr.elemento = "baonnxsr";
            sr.props.emplace_back("modelo", superresModelo_);
        }
        if (!sr.elemento.empty()) filtrosV.push_back(std::move(sr));
    }
    const bool usaGpu = gpuVideo();
    // La toma entera, antes del recorte del PTZ digital (productorEntera).
    Derivacion entera{"ptz", id_ + ":entera:video", ""};
    entera.cuadros = cuadrosDeVentana();
    const std::string cadenaV = cadenaDe(filtrosV, "videoconvert", "ba_f_", avisos_, usaGpu, &entera);
    // La cola que descarta lo viejo antes de los filtros (un hilo por entrada que anda). Si la
    // cadena EMPIEZA con la derivación de la toma entera (el PTZ primero: el video de cada
    // invitado), el tee ya trae esa misma cola en cada rama: otra delante era un hilo más por
    // invitado sin cambiar nada (con 200, 3 colas por invitado: ~600 hilos). Lo que guarda:
    // ver cuadrosDeVentana.
    const bool empiezaConTee = cadenaV.rfind("tee name=", 0) == 0;
    const std::string cola = empiezaConTee ? std::string()
                                           : "queue leaky=downstream max-size-buffers=" + std::to_string(entera.cuadros) +
                                                 " max-size-time=0 max-size-bytes=0 ! ";
    if (!cadenaV.empty() && !usaGpu) {
        // ANTES de `videorate` (no se procesa cada cuadro repetido), con una cola que
        // descarta lo viejo (si un filtro tarda, no se acumula demora). Si el primer
        // filtro trabaja en la placa, va pegado al decodificador.
        const bool placaPrimero = !filtrosV.front().memoria.empty();
        if (placaPrimero) {
            antes = cola + cadenaV + "videoconvert ! " +
                    (normalizar_ ? desentrelazar + ritmoV + "videoconvertscale ! " : "");
        } else {
            const std::string cadena =
                std::string(normalizar_ ? "videoconvertscale ! video/x-raw,pixel-aspect-ratio=1/1 ! " : "") + cola +
                cadenaV + "videoconvert ! ";
            antes = normalizar_ ? desentrelazar + cadena + ritmoV + "videoconvertscale ! " : cadena;
        }
    }
    if (alfa_) {
        // Con transparencia (croma, recorte): BGRA.
        capsVideo = "video/x-raw,format=BGRA";
        if (normalizar_) capsVideo += ",interlace-mode=progressive,pixel-aspect-ratio=1/1,framerate=" + fpsNormal;
    }
    if (usaGpu) {
        // EN LA GPU (docs/desarrollo/MAPA-GPU-CPU.md): la cámara y el decodificador entregan
        // memoria de GPU directo a la subida (que la deja pasar: glupload, d3d12upload)
        // y la entrada publica una textura RGBA. La normalización la hace la composición (escala cada capa);
        // acá solo los cuadros del lienzo (videorate no toca píxeles). Los filtros
        // de GL (y baptz → baptzgl) trabajan en la textura; para uno de CPU se baja
        // ahí y se sube de nuevo al final. Lo estático ya viene subido (leer).
        // Una señal entrelazada (la sonda del origen la descubre y rearma) se
        // desentrelaza en GL; a una progresiva no se le pone nada.
        const std::string textura = texturaGpu();
        const std::string gl = texturaGpu(normalizar_ && !estatica_ ? ",framerate=" + fps : std::string());
        // La tarjeta Normalizar puede forzarlo (una que dice progresiva y no es):
        // en GL, greedyh para los adaptativos y vfir para los simples.
        const bool simple = desentrelazar_ == "linear" || desentrelazar_ == "vfir" || desentrelazar_ == "scalerbob";
        const std::string desentrelazador =
            gpu() == Gpu::D3D12 ? "d3d12deinterlace" : std::string("gldeinterlace method=") + (simple ? "vfir" : "greedyh");
        const bool forzado = desentrelazar_ != "auto" && desentrelazar_ != "no";
        const bool desentrelazar = normalizar_ && (entrelazada_ || forzado) && desentrelazar_ != "no" && !estatica_ &&
                                   hayFabrica(gpu() == Gpu::D3D12 ? "d3d12deinterlace" : "gldeinterlace");
        antes = (estatica_ ? std::string() : subirGpu() + " ! " + textura + " ! ") +
                (desentrelazar ? desentrelazador + " ! " : "") + (cadenaV.empty() ? "" : cola + cadenaV) +
                (normalizar_ && !estatica_ ? ritmoV : "");
        capsVideo = (cadenaV.empty() && estatica_ ? std::string() : subirGpu() + " ! ") + gl;
    }
    // NORMALIZAR (la tarjeta): la colorimetría de verdad se impone en las caps
    // ANTES de todo (convertir, subir a la GPU): el que convierte YUV→RGB lee de
    // ahí qué matriz y qué rango usar. Sin copiar ni tocar píxeles.
    if (!colorReal_.empty() && !estatica_)
        antes = "capssetter join=true replace=false caps=\"video/x-raw,colorimetry=(string)" + colorReal_ + "\" ! " + antes;
    std::string cadenaA = cadenaDe(filtrosA_, "audioconvert", "ba_fa_", avisos_);
    rackFaltaDesde_ = 0;
    if (!rack_.empty()) {
        if (hayFabrica("barack")) {
            cadenaA = std::string("audioconvert ! audioresample ! ") + kAudio + " ! barack name=ba_rack fuente=" +
                      entreComillas(rack_) + " ! " + cadenaA;
        } else {
            avisos_.push_back(traducir("motor", "el rack de audio todavía no está (la app no registró barack): se agrega cuando esté"));
            rackFaltaDesde_ = ahoraNs();
        }
    }
    // Un archivo marca su ritmo (no es en vivo); lo en vivo entrega apenas tiene.
    // El EOS no pasa a los consumidores (event-types vacío): un pad del mezclador
    // que recibe EOS queda terminado para siempre, y un archivo que terminó vuelve
    // a sonar con reiniciar (o la entrada se rearma).
    const std::string ritmo = medio_ ? "identity name=ba_ritmo_%s sync=true ! " : "";
    const auto salida = [&](const char* tipo) {
        std::string r = ritmo;
        if (!r.empty()) r.replace(r.find("%s"), 2, tipo);
        const bool audio = std::string(tipo) == "a";
        // El audio, además, a los mezcladores por baentrega (sin un hilo por rama: ver
        // Mezcla::agregar); el intersink queda para lo demás (la escucha, las tomas, el ISO).
        if (const std::string mezcla = productorMezcla(id_); audio && !mezcla.empty())
            r += "tee name=ba_ta allow-not-linked=true ba_ta. ! baentrega name=ba_ea producer-name=" + entreComillas(mezcla) +
                 " ba_ta. ! ";
        return r + "intersink name=ba_i" + std::string(tipo) + " producer-name=" +
               entreComillas(audio ? productorAudio() : productorCrudoVideo()) + " sync=false event-types=\"<>\"";
    };
    std::string completo;
    if (!uri_.empty() && !medio_ && origen_red::esDeRed(uri_)) {
        // Una cámara de red: la conexión es compartida con las otras entradas de la
        // misma dirección (ver OrigenRed.hpp); acá se toma lo ya decodificado.
        origen_red::Opciones op;
        op.latenciaMs = static_cast<int>(latenciaMs_);
        op.ntp = ntpSync_ && !ntpApagadoSolo_;
        op.transporteRtsp = transporteRtsp_;
        op.ca = tlsCa_;
        op.reconectarMs = reconectarMs_;
        origenRed_ = origen_red::usar(reloj_, uri_, op);
        completo = "intersrc producer-name=" + entreComillas(origenRed_ + ":video") + " ! identity name=ba_origen ! " + antes +
                   capsVideo + " ! " + salida("v");
        if (conAudio_)
            completo += " intersrc producer-name=" + entreComillas(origenRed_ + ":audio") + " ! " + cadenaA +
                        "audioconvert ! audioresample ! " + kAudio + " ! " + salida("a");
    } else if (!uri_.empty()) {
        // Un archivo: solo las ramas de lo que tiene (una rama sin datos nunca termina),
        // con los pads por nombre (si no, el audio de un mp3 se engancha en la del video).
        bool hayV = true, hayA = conAudio_;
        std::string padV = "ba_dec.", padA = "ba_dec.";
        if (medio_) {
            if (!queTieneElArchivo(uri_, hayV, hayA, error_)) {
                estadoMedio_ = "error";
                registrar(Nivel::Aviso, llenar(traducir("motor", "%1: %2"), {id_, error_}));
                return;
            }
            hayA = hayA && conAudio_;
            padV = "ba_dec.video_0";
            padA = "ba_dec.audio_0";
        }
        completo = "uridecodebin3 name=ba_dec uri=" + entreComillas(uri_);
        if (hayV) completo += " " + padV + " ! identity name=ba_origen ! " + antes + capsVideo + " ! " + salida("v");
        if (hayA)
            completo += " " + padA + " ! " + cadenaA + "audioconvert ! audioresample ! " + kAudio + " ! " +
                        salida("a");
    } else {
        // Lo estático termina en un imagefreeze, que ya tiene su hilo: sin cola.
        if (!origenV.empty())
            // El anillo común tampoco lleva cola: su cadena corre en el hilo del lector
            // (los filtros de video, detrás de su propia cola: ver arriba).
            completo = origenV + (estatica_ || anilloComunV_ ? " ! identity name=ba_origen ! " : " ! queue name=ba_origen ! ") + antes +
                       capsVideo + " ! " + salida("v");
        if (!descripcionAudio_.empty() && conAudio_)
            completo += std::string(completo.empty() ? "" : " ") + descripcionAudio_ + (anilloComunA_ ? " ! " : " ! queue ! ") + cadenaA +
                        "audioconvert ! audioresample ! " + kAudio + " ! " + salida("a");
    }
    // La rama de la toma entera, si la rama de video quedó armada con su tee.
    hayEntera_ = !entera.ramas.empty() && completo.find("name=ba_f_ptz_antes ") != std::string::npos;
    if (hayEntera_) completo += entera.ramas;
    // La cadena entera al registro, una vez por cambio (con los reintentos no se repite):
    // es lo primero que hace falta cuando una entrada no anda.
    if (completo != cadenaRegistrada_) {
        cadenaRegistrada_ = completo;
        registrar(Nivel::Info, llenar(traducir("motor", "%1: cadena: %2"), {id_, completo}));
    }
    GError* err = nullptr;
    asegurarCadena(completo); // un pipeline escrito a mano puede nombrar cualquiera
    GstElement* p = gst_parse_launch(completo.c_str(), &err);
    if (err != nullptr) {
        error_ = ba::diag::utf8Valido(err->message);
        g_error_free(err);
        if (p != nullptr) gst_object_unref(p);
        registrar(Nivel::Aviso, llenar(traducir("motor", "%1: %2"), {id_, error_}));
        programarReintento();
        return;
    }
    // La toma entera es una rama de más: no frena el arranque. Parada en su precarga trababa el
    // tee si la señal se renegociaba tras el primer cuadro (el pedido de ALLOCATION espera a las
    // dos ramas) y la de siempre nunca recibía el segundo, el que la entrada necesita para pasar
    // a PLAYING: 0 cuadros para siempre (las cámaras de red en Windows; test_entrada_renegocia).
    if (hayEntera_)
        if (GstElement* e = gst_bin_get_by_name(GST_BIN(p), "ba_f_ptz_antes_sale")) {
            sinPrecarga(e);
            gst_object_unref(e);
        }
    // El micrófono o la línea del sistema con su buffer explícito e informado (F2-04): la
    // descripción guardada no lo trae, y el de fábrica es de 200 ms.
    {
        json disp = fijarBuffersDeAudio(p, descripcionAudio_);
        std::lock_guard<std::mutex> l(medMu_);
        dispositivoAudio_ = std::move(disp);
    }
    if (GstElement* dec = gst_bin_get_by_name(GST_BIN(p), "ba_dec")) {
        // RTSP y SRT: la latencia de SU jitter buffer, y en RTSP la hora de captura del que manda.
        g_signal_connect(dec, "source-setup",
                         G_CALLBACK(+[](GstElement*, GstElement* origen, gpointer d) {
                             auto* e = static_cast<Entrada*>(d);
                             GObjectClass* k = G_OBJECT_GET_CLASS(origen);
                             const std::string lat = std::to_string(std::max<std::int64_t>(e->latenciaMs_, ajustes::entero("entradas.latenciaMinimaMs", 20)));
                             const bool ntp = e->ntpSync_ && !e->ntpApagadoSolo_;
                             if (g_object_class_find_property(k, "latency") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(origen), "latency", lat.c_str());
                             if (g_object_class_find_property(k, "ntp-sync") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(origen), "ntp-sync", ntp ? "true" : "false");
                             if (g_object_class_find_property(k, "buffer-mode") != nullptr)
                                 gst_util_set_object_arg(G_OBJECT(origen), "buffer-mode", ntp ? "synced" : "slave");
                         }),
                         this);
        gst_object_unref(dec);
    }
    // Cómo llega la señal (antes de normalizar): para el diagnóstico.
    if (GstElement* q = gst_bin_get_by_name(GST_BIN(p), "ba_origen")) {
        if (GstPad* pad = gst_element_get_static_pad(q, "sink")) {
            gst_pad_add_probe(
                pad, GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM,
                [](GstPad*, GstPadProbeInfo* info, gpointer d) -> GstPadProbeReturn {
                    GstEvent* ev = GST_PAD_PROBE_INFO_EVENT(info);
                    // Tras un salto (o al empezar) la cadena vuelve a precargar: que no le falten cuadros.
                    if (GST_EVENT_TYPE(ev) == GST_EVENT_SEGMENT) static_cast<Entrada*>(d)->libresMedio_ = kLibresMedio;
                    if (GST_EVENT_TYPE(ev) == GST_EVENT_CAPS) {
                        GstCaps* c = nullptr;
                        gst_event_parse_caps(ev, &c);
                        auto* e = static_cast<Entrada*>(d);
                        const json desc = describirCaps(c);
                        // En la GPU no hay `deinterlace mode=auto`: si llega entrelazada, rearmar con gldeinterlace/d3d12deinterlace.
                        if (gpuVideo() && !e->entrelazada_ && c != nullptr && gst_caps_get_size(c) > 0) {
                            const char* im = gst_structure_get_string(gst_caps_get_structure(c, 0), "interlace-mode");
                            if (im != nullptr && std::string(im) != "progressive") {
                                e->entrelazada_ = true;
                                e->rearmarEntrelazada_ = true;
                            }
                        }
                        std::lock_guard<std::mutex> l(e->medMu_);
                        e->origen_ = desc;
                    }
                    return GST_PAD_PROBE_OK;
                },
                this, nullptr);
            gst_object_unref(pad);
        }
        gst_object_unref(q);
    }
    // SIN USAR, A 2 CUADROS POR SEGUNDO: una entrada que no está en ninguna
    // composición ni vista no procesa sus filtros (PTZ, color, superresolución…)
    // a 30 cuadros por segundo. Todo lo de GL va por un hilo: ocho cámaras
    // trabajando para nadie atrasaban el programa (bajaba a 15-20 cuadros/s).
    // Como libobs, que solo dibuja lo que se ve. Dos por segundo alcanzan para la
    // miniatura y para saber que hay señal; en uso, todos.
    // UN ARCHIVO, POR LA HORA DE SUS CUADROS y no por el reloj: su ritmo lo pone más abajo
    // `ba_ritmo`, así que tirar acá por reloj lo dejaba correr. Y para precargar, videorate
    // necesita dos cuadros: tirados los de la primera media con el audio ya lleno, el
    // decodificador se quedaba esperando para siempre, y un video cargado en una escena que
    // no estaba al aire salía en negro y sin sonido (test_medio_sin_uso).
    if (GstElement* q = gst_bin_get_by_name(GST_BIN(p), "ba_origen")) {
        if (GstPad* pad = gst_element_get_static_pad(q, "src")) {
            gst_pad_add_probe(
                pad, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad*, GstPadProbeInfo* info, gpointer d) -> GstPadProbeReturn {
                    auto* e = static_cast<Entrada*>(d);
                    if (e->medio_) {
                        const GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
                        if (b == nullptr || !GST_BUFFER_PTS_IS_VALID(b)) return GST_PAD_PROBE_OK;
                        const std::uint64_t pts = GST_BUFFER_PTS(b), antes = e->ultimoPtsMedio_.load(std::memory_order_relaxed);
                        const bool libre = e->libresMedio_.load(std::memory_order_relaxed) > 0;
                        if (libre) e->libresMedio_.fetch_sub(1, std::memory_order_relaxed);
                        if (!libre && !e->enUso_.load(std::memory_order_relaxed) &&
                            (pts > antes ? pts - antes : antes - pts) < 500 * GST_MSECOND)
                            return GST_PAD_PROBE_DROP;
                        e->ultimoPtsMedio_.store(pts, std::memory_order_relaxed);
                        return GST_PAD_PROBE_OK;
                    }
                    if (e->enUso_.load(std::memory_order_relaxed)) return GST_PAD_PROBE_OK;
                    const std::int64_t ahora = g_get_monotonic_time();
                    if (ahora - e->ultimoPasoUs_.load(std::memory_order_relaxed) < 500'000) return GST_PAD_PROBE_DROP;
                    e->ultimoPasoUs_.store(ahora, std::memory_order_relaxed);
                    return GST_PAD_PROBE_OK;
                },
                this, nullptr);
            gst_object_unref(pad);
        }
        gst_object_unref(q);
    }
    // El rótulo de texto, ya dibujado: un cuadro y fin (lo repite imagefreeze).
    if (rotulo_)
        if (GstElement* t = gst_bin_get_by_name(GST_BIN(p), "ba_texto")) {
            GstBuffer* hecho = textoDibujado(*rotulo_);
            GstBuffer* b = gst_buffer_copy(hecho);
            gst_buffer_unref(hecho);
            GST_BUFFER_PTS(b) = 0;
            GST_BUFFER_DURATION(b) = GST_CLOCK_TIME_NONE;
            GstFlowReturn r = GST_FLOW_OK;
            g_signal_emit_by_name(t, "push-buffer", b, &r);
            gst_buffer_unref(b);
            g_signal_emit_by_name(t, "end-of-stream", &r);
            gst_object_unref(t);
        }
    // Las propiedades de cada filtro (las que no tiene, se avisan).
    for (const auto* lista : {&filtrosV, &filtrosA_})
        for (const auto& x : *lista) {
            const std::string n = (lista == &filtrosV ? "ba_f_" : "ba_fa_") + x.nombre;
            if (GstElement* e = gst_bin_get_by_name(GST_BIN(p), n.c_str())) {
                sondearEventos(e, x.id);
                ponerPropiedades(e, x, &avisos_);
                // Lo que tenía antes de rearmar (el encuadre del PTZ digital…).
                if (auto it = estados_.find(n);
                    it != estados_.end() && g_object_class_find_property(G_OBJECT_GET_CLASS(e), "estado") != nullptr)
                    g_object_set(e, "estado", it->second.c_str(), nullptr);
                gst_object_unref(e);
            }
        }
    for (const auto& a : avisos_) registrar(Nivel::Aviso, llenar(traducir("motor", "%1: %2"), {id_, a}));
    // Lo que sale: cuán viejo (la latencia de la cadena), si llegan datos y cómo.
    for (const char* n : {"ba_iv", "ba_ia"})
        if (GstElement* e = gst_bin_get_by_name(GST_BIN(p), n)) {
            if (GstPad* pad = gst_element_get_static_pad(e, "sink")) {
                gst_pad_add_probe(pad, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
                                  &Entrada::alSalir, this, nullptr);
                gst_object_unref(pad);
            }
            gst_object_unref(e);
        }
    sinRelojPropio(p);
    if (!medio_) {
        fuentesDePruebaEnHora(p, reloj_.ahora());
        horaDeCapturaEnAudio(p); // micrófonos y placas: con su hora de captura (sin su reloj no la ponen)
    }
    if (medio_) {
        // Un archivo: el reloj del estudio pero su propio base_time (los saltos lo cambian).
        // Con el GL del motor como los demás (antes solo el reloj: el video no se veía).
        reloj_.adoptarConSuBase(p);
    } else {
        reloj_.adoptar(p);
    }
    {
        std::lock_guard<std::mutex> l(medMu_);
        edades_.clear();
        edadesA_.clear();
        cuadros_ = bloques_ = 0;
        ultimoDatoNs_ = 0;
        vigiaDatos_.empezar(0, ahoraNs());
        edadP50_ = edadP95_ = 0;
        edadVP50_ = edadVP95_ = edadAP50_ = edadAP95_ = std::numeric_limits<double>::quiet_NaN();
        sale_ = json::object();
    }
    pipeline_ = p;
    latencia_.olvidar(); // lo que respondía la cadena anterior ya no vale
    corregirOffset();
    ponerCpsDelAnillo();
    // Un lugar vacío queda armado y en reposo (READY) hasta que llega alguien (cambiarReposo).
    dormida_ = quiereDormir();
    despiertaNs_ = 0;
    if (gst_element_set_state(p, dormida_ ? GST_STATE_READY : GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        error_ = traducir("motor", "el pipeline no arrancó");
        desarmar();
        if (medio_) estadoMedio_ = "error";
        programarReintento();
        return;
    }
    if (medio_) estadoMedio_ = "playing";
    revisarTareas_ = 150; // un rótulo, un color, una imagen: un cuadro y su fuente termina
}

GstPadProbeReturn Entrada::alSalir(GstPad* pad, GstPadProbeInfo* info, gpointer d) {
    auto* e = static_cast<Entrada*>(d);
    const bool esVideo = std::string(GST_OBJECT_NAME(GST_OBJECT_PARENT(pad))) == "ba_iv";
    if ((info->type & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) != 0) {
        GstEvent* ev = GST_PAD_PROBE_INFO_EVENT(info);
        if (esVideo && GST_EVENT_TYPE(ev) == GST_EVENT_CAPS) {
            GstCaps* c = nullptr;
            gst_event_parse_caps(ev, &c);
            const json desc = describirCaps(c);
            std::lock_guard<std::mutex> l(e->medMu_);
            e->sale_ = desc;
        }
        return GST_PAD_PROBE_OK;
    }
    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
    if (b == nullptr) return GST_PAD_PROBE_OK;
    // Lo en vivo usa el reloj y el base_time del estudio: la edad es ahora − hora del cuadro.
    double edad = -1e9;
    if (!e->medio_ && GST_BUFFER_PTS_IS_VALID(b)) {
        if (GstEvent* ev = gst_pad_get_sticky_event(pad, GST_EVENT_SEGMENT, 0)) {
            const GstSegment* seg = nullptr;
            gst_event_parse_segment(ev, &seg);
            const GstClockTime rt = gst_segment_to_running_time(seg, GST_FORMAT_TIME, GST_BUFFER_PTS(b));
            gst_event_unref(ev);
            if (GST_CLOCK_TIME_IS_VALID(rt))
                edad = (static_cast<double>(e->reloj_.ahora()) - static_cast<double>(rt)) / 1e6;
        }
    }
    // Ya pasada de su hora para el compositor (su latencia + un cuadro): no se va a ver, lo tira
    // él. Se cuenta acá, por entrada (no se tira acá: lo de la entrada va también a lo que no
    // tiene apuro, las tomas y el ISO).
    if (esVideo && edad > -1e8) {
        const std::int64_t plazo = e->plazoTardeNs_.load(std::memory_order_relaxed);
        if (plazo > 0 && edad * 1e6 > static_cast<double>(plazo)) e->tardeV_.fetch_add(1, std::memory_order_relaxed);
        BA_SONDA(if (GstEvent* ev = gst_pad_get_sticky_event(pad, GST_EVENT_SEGMENT, 0)) {
            const GstSegment* seg = nullptr;
            gst_event_parse_segment(ev, &seg);
            const GstClockTime rt = gst_segment_to_running_time(seg, GST_FORMAT_TIME, GST_BUFFER_PTS(b));
            gst_event_unref(ev);
            if (GST_CLOCK_TIME_IS_VALID(rt)) e->ritmoHora_.cuadro(static_cast<std::int64_t>(rt / 1000));
        } e->ritmoSale_.cuadro(static_cast<std::int64_t>(e->reloj_.ahora() / 1000));)
    }
    std::lock_guard<std::mutex> l(e->medMu_);
    e->ultimoDatoNs_ = ahoraNs();
    if (esVideo) {
        ++e->cuadros_;
        if (edad > -1e8) {
            e->edades_.push_back(edad);
            while (e->edades_.size() > 300) e->edades_.pop_front();
        }
    } else {
        ++e->bloques_;
        // El nivel de lo que entrega (F32 intercalado: así lo deja la cadena antes del intersink),
        // sin importar a qué salida vaya: el vúmetro de la fila en la matriz.
        GstMapInfo mi;
        if (gst_buffer_map(b, &mi, GST_MAP_READ)) {
            const auto* s = reinterpret_cast<const float*>(mi.data);
            // Estéreo intercalado (L R L R…): pico y suma de cuadrados por canal.
            const gsize n = mi.size / sizeof(float);
            float picoC[2] = {0, 0};
            double sumaC[2] = {0, 0};
            for (gsize i = 0; i + 1 < n; i += 2)
                for (int c = 0; c < 2; ++c) {
                    const float v = std::fabs(s[i + static_cast<gsize>(c)]);
                    picoC[c] = std::max(picoC[c], v);
                    sumaC[c] += static_cast<double>(v) * v;
                }
            gst_buffer_unmap(b, &mi);
            const float pico = std::max(picoC[0], picoC[1]);
            const std::uint64_t ahora = ahoraNs();
            if (pico >= e->picoAudio_ || ahora - e->picoAudioNs_ > 300'000'000ULL) {
                e->picoAudio_ = pico;
                e->picoAudioNs_ = ahora;
            }
            // RMS integrado a 300 ms (exponencial con la duración del bloque, a 48 kHz).
            const double cuadros = static_cast<double>(n / 2);
            const double k = cuadros > 0 ? 1.0 - std::exp(-(cuadros / 48000.0) / 0.3) : 0.0;
            for (int c = 0; c < 2; ++c) {
                if (picoC[c] >= e->picoCanal_[c] || ahora - e->picoCanalNs_[c] > 300'000'000ULL) {
                    e->picoCanal_[c] = picoC[c];
                    e->picoCanalNs_[c] = ahora;
                }
                if (cuadros > 0) e->cuadradoCanal_[c] += (sumaC[c] / cuadros - e->cuadradoCanal_[c]) * k;
            }
        }
        if (edad > -1e8) {
            e->edadesA_.push_back(edad);
            while (e->edadesA_.size() > 300) e->edadesA_.pop_front();
        }
        if (e->cuadros_ == 0 && edad > -1e8) { // solo audio: cuenta sus bloques
            e->edades_.push_back(edad);
            while (e->edades_.size() > 300) e->edades_.pop_front();
        }
    }
    return GST_PAD_PROBE_OK;
}

void Entrada::corregirOffset() {
    if (pipeline_ == nullptr) return;
    const gint64 desf = desfaseMs_ * static_cast<gint64>(GST_MSECOND);
    const GstClockTime base = gst_element_get_base_time(pipeline_);
    for (const char* n : {"ba_iv", "ba_ia"}) {
        // El audio con su derivación a los mezcladores (ba_ta → baentrega): antes del tee,
        // así las dos salidas llevan el mismo offset.
        GstElement* e = std::string(n) == "ba_ia" ? gst_bin_get_by_name(GST_BIN(pipeline_), "ba_ta") : nullptr;
        if (e == nullptr) e = gst_bin_get_by_name(GST_BIN(pipeline_), n);
        if (e != nullptr) {
            // En el pad de SALIDA del elemento anterior: ahí GStreamer reenvía los
            // eventos fijos (el segmento) con el offset nuevo enseguida; en el de
            // entrada de intersink recién valía con el próximo segmento (y tras una
            // pausa no viene ninguno: todo llegaba tarde y el mezclador lo tiraba).
            if (GstPad* pad = gst_element_get_static_pad(e, "sink")) {
                if (GstPad* antes = gst_pad_get_peer(pad)) {
                        const gint64 dif = medio_ ? static_cast<gint64>(base) - static_cast<gint64>(reloj_.base())
                                                  : (std::string(n) == "ba_iv" ? realineadoV_ : realineadoA_);
                    const gint64 propio = (std::string(n) == "ba_ia" ? desfaseAudioMs_ : desfaseVideoMs_) *
                                          static_cast<gint64>(GST_MSECOND);
                    // + el retraso propio (con su propia demora): audio y video juntos.
                    gst_pad_set_offset(antes, dif + desf + propio + retrasoPropioNs_);
                    gst_object_unref(antes);
                }
                gst_object_unref(pad);
            }
            gst_object_unref(e);
        }
    }
    baseAplicada_ = base;
}

void Entrada::medirLatencia() {
    if (medio_ || pipeline_ == nullptr) return;
    const std::uint64_t ahora = ahoraNs();
    if (ahora - consultaNs_ < 1'000'000'000ULL) return;
    consultaNs_ = ahora;
    // La consulta de latencia, EN OTRO HILO: esto corre en el bucle del motor
    // con su candado tomado, y una fuente que se está conectando (una cámara de
    // red al arrancar o al volver) la tenía segundos sin responder. Mientras
    // tanto todo lo que pasa por el motor esperaba, la interfaz incluida.
    // Acá se lee lo último que respondió; la próxima pregunta sale cuando
    // contestó la anterior.
    if (const std::int64_t ns = latencia_.consultar(pipeline_); ns >= 0) declaradoMs_ = static_cast<double>(ns) / 1e6;
    // Lo medido: el percentil 95 de lo viejo que salen los últimos ~10 s (no todos
    // los elementos declaran lo que demoran: vtdec guarda cuadros y no lo dice).
    std::uint64_t datos = 0;
    {
        std::lock_guard<std::mutex> l(medMu_);
        datos = cuadros_ > 0 ? cuadros_ : bloques_ / 2;
        if (edades_.size() >= 30) {
            std::vector<double> v(edades_.begin(), edades_.end());
            std::sort(v.begin(), v.end());
            edadP50_ = v[v.size() / 2];
            edadP95_ = std::clamp(v[v.size() * 95 / 100], 0.0, 5000.0);
            edadP90_ = std::clamp(v[v.size() * 90 / 100], 0.0, 5000.0);
            edadP98_ = std::clamp(v[v.size() * 98 / 100], 0.0, 5000.0);
            edadesConRetraso_ = true; // una ventana entera medida con el retraso de ahora
            retrasoMedidoNs_ = retrasoPropioNs_;
        }
        // Por rama: `edades_` es el video (o el audio, si la entrada no tiene video).
        const auto percentiles = [](const std::deque<double>& d, double& p50, double& p95) {
            if (d.size() < 30) {
                p50 = p95 = std::numeric_limits<double>::quiet_NaN();
                return;
            }
            std::vector<double> v(d.begin(), d.end());
            std::sort(v.begin(), v.end());
            p50 = v[v.size() / 2];
            p95 = v[v.size() * 95 / 100];
        };
        if (cuadros_ > 0) percentiles(edades_, edadVP50_, edadVP95_);
        else edadVP50_ = edadVP95_ = std::numeric_limits<double>::quiet_NaN();
        percentiles(edadesA_, edadAP50_, edadAP95_);
    }
    // Una fuente en vivo con SUS horas (empieza en 0, como videotestsrc, o un
    // emisor sin hora de captura): lo que entrega está corrido segundos del
    // estudio. Se corrige con el offset del pad, como un archivo; cada rama por
    // su lado (el video y el audio de una entrada pueden venir de lados distintos).
    {
        double medV = 0, medA = 0;
        bool hayV = false, hayA = false;
        {
            std::lock_guard<std::mutex> l(medMu_);
            const auto mediana = [](const std::deque<double>& d, double& m) {
                if (d.size() < 10) return false;
                std::vector<double> v(d.begin(), d.end());
                std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2), v.end());
                m = v[v.size() / 2];
                return true;
            };
            hayV = cuadros_ > 0 && mediana(edades_, medV);
            hayA = mediana(edadesA_, medA);
        }
        // Solo si es estable: una fuente que arrancó atrasada y se está poniendo al
        // día (videotestsrc en vivo sale a las apuradas hasta alcanzar la hora) no se toca.
        const bool estableV = hayV && std::fabs(medV - medVAntes_) < 150.0;
        const bool estableA = hayA && std::fabs(medA - medAAntes_) < 150.0;
        if (hayV) medVAntes_ = medV;
        if (hayA) medAAntes_ = medA;
        bool corrigio = false;
        // EL FRENO: una cámara de red cuyas horas saltan entre dos referencias (la
        // del RTP y la del RTCP cuando llega) hacía ir y venir el realineo cada
        // pocos segundos (+1030 ms, −1009 ms…), y cada vuelta corta el audio y el
        // video de esa entrada. Entre una corrección y la siguiente, 10 s; si una
        // deshace a la anterior (signo contrario dentro de 20 s), esa rama queda
        // quieta un minuto.
        const std::int64_t ahoraUs = g_get_monotonic_time();
        const auto puede = [&](Realineo& r, double med, const char* que) {
            const std::int64_t entre = ajustes::entero64("entradas.realineoEntreS", 10) * 1'000'000;
            if (ahoraUs < r.quietoHastaUs || ahoraUs - r.ultimoUs < entre) return false;
            if (r.ultimoUs != 0 && ahoraUs - r.ultimoUs < 2 * entre && (med > 0) != (r.ultimo > 0)) {
                r.quietoHastaUs = ahoraUs + ajustes::entero64("entradas.realineoQuietoS", 60) * 1'000'000;
                registrar(Nivel::Aviso,
                          llenar(std::string(que) == "video"
                                     ? traducir("motor", "%1: las horas de su video van y vienen (%2 ms, %3 ms): no se realinea por un minuto")
                                     : traducir("motor", "%1: las horas de su audio van y vienen (%2 ms, %3 ms): no se realinea por un minuto"),
                                 {id_, std::to_string(static_cast<int>(r.ultimo)), std::to_string(static_cast<int>(med))}));
                return false;
            }
            r.ultimoUs = ahoraUs;
            r.ultimo = med;
            return true;
        };
        // Un anillo del gateway trae la hora del estudio: si llega vieja se leyó tarde, y
        // correrla la adelantaba al mezclador (ReglasEntrada.hpp). Esa rama, nunca.
        if (realinearHoras(videoDeAnillo(), estableV, medV) && puede(realineoV_, medV, "video")) {
            realineadoV_ += static_cast<std::int64_t>((medV - 10.0) * 1e6);
            registrar(Nivel::Info, llenar(traducir("motor", "%1: su video trae sus propias horas (corridas %2 ms del estudio): se realinea"),
                                          {id_, std::to_string(static_cast<int>(medV))}));
            corrigio = true;
        }
        if (realinearHoras(audioDeAnillo(), estableA, medA) && puede(realineoA_, medA, "audio")) {
            realineadoA_ += static_cast<std::int64_t>((medA - 10.0) * 1e6);
            registrar(Nivel::Info, llenar(traducir("motor", "%1: su audio trae sus propias horas (corridas %2 ms del estudio): se realinea"),
                                          {id_, std::to_string(static_cast<int>(medA))}));
            corrigio = true;
        }
        if (corrigio) {
            corregirOffset();
            std::lock_guard<std::mutex> l(medMu_);
            edades_.clear();
            edadesA_.clear();
            edadP50_ = edadP95_ = 0;
        edadVP50_ = edadVP95_ = edadAP50_ = edadAP95_ = std::numeric_limits<double>::quiet_NaN();
            medVAntes_ = medAAntes_ = 0;
            return;
        }
    }
    // El plazo para contar los que salen tarde (alSalir): el del compositor, su latencia + un cuadro.
    plazoTardeNs_.store(reloj_.latencia() + ajustes::msANs("video.margenComposicionMs", 5) +
                            static_cast<std::int64_t>(lienzo_.fpsN > 0 ? 1e9 * lienzo_.fpsD / lienzo_.fpsN : 1e9 / 30),
                        std::memory_order_relaxed);
    const std::int64_t piso = latenciaMs_ * static_cast<std::int64_t>(GST_MSECOND);
    // Lo que necesita, sobre la edad SIN correr (el retraso propio la achica al medir) y con el
    // p90: un par de cuadros trabados no arrastran la latencia de todos.
    // + el retraso con que se MIDIÓ ese p90 (no el de ahora: recién cambiado, el p90 es el viejo).
    const double edadReal = edadP90_ + static_cast<double>(retrasoMedidoNs_) / 1e6;
    // + lo que tiembla (p98 − p90, de 3 a 40 ms) + 5: el colchón de cada entrada es el suyo (una
    // cámara pareja pide poco, una que tiembla pide más). Reemplaza al margen fijo de 30 ms que
    // sumaba la composición para todas.
    const double tiembla = std::clamp(edadP98_ - edadP90_, 3.0, 40.0);
    const double necesitaMs = std::max(declaradoMs_ + 15.0, edadReal + tiembla + 5.0);
    const std::int64_t propia = std::max<std::int64_t>(piso, static_cast<std::int64_t>(necesitaMs * 1e6));
    const std::int64_t pide = datos > 30 ? propia : piso;
    pide_ = pide;
    const bool tarde = estudio_ && reloj_.llegaTarde(pide);
    if (tarde && !llegaTarde_)
        registrar(Nivel::Aviso,
                  llenar(traducir("motor", "%1 llega tarde (%2 ms, el tope del estudio es %3 ms): va con su propia demora"),
                         {id_, std::to_string(pide / 1000000), std::to_string(reloj_.topeMs())}));
    llegaTarde_ = tarde;
    if (estudio_)
        reloj_.anotar(id_, pide);
    else
        reloj_.olvidar(id_);
    // Con su propia demora (o sincronizada que pasa el tope): se le corre la hora lo que se pasa
    // del plazo del compositor (la latencia del estudio + su margen), redondeado a 10 ms. Con
    // histéresis: cambia si la diferencia pasa 20 ms y se sostiene 3 s.
    if (datos > 30 && edadesConRetraso_) {
        std::int64_t deseado = 0;
        if (!estudio_ || tarde) {
            const std::int64_t plazo = reloj_.latencia() + ajustes::msANs("audio.margenMezclaMs", 30);
            const std::int64_t exceso = pide - plazo;
            if (exceso > 0) deseado = ((exceso + 10 * static_cast<std::int64_t>(GST_MSECOND) - 1) / (10 * static_cast<std::int64_t>(GST_MSECOND))) * 10 * static_cast<std::int64_t>(GST_MSECOND);
            // Con tope: más que esto no sirve de nada (se ve tarde igual) y un corrimiento enorme
            // traba el pipeline (pasó: 500 ms y la app y el gateway colgados).
            deseado = std::min(deseado, ajustes::msANs("entradas.retrasoPropioMaxMs", 300));
        }
        const std::int64_t dif = deseado > retrasoPropioNs_ ? deseado - retrasoPropioNs_ : retrasoPropioNs_ - deseado;
        if (dif > 20 * static_cast<std::int64_t>(GST_MSECOND) || (deseado == 0 && retrasoPropioNs_ != 0)) {
            const std::int64_t ahoraN = static_cast<std::int64_t>(ahoraNs());
            if (propioCandidatoNs_ < 0 || std::llabs(propioCandidatoNs_ - deseado) > 10 * static_cast<std::int64_t>(GST_MSECOND)) {
                propioCandidatoNs_ = deseado;
                propioDesdeNs_ = ahoraN;
            } else if (ahoraN - propioDesdeNs_ > 3 * static_cast<std::int64_t>(GST_SECOND)) {
                registrar(Nivel::Info, llenar(traducir("motor", "%1: va con su propia demora: %2 ms (antes %3)"),
                                              {id_, std::to_string(deseado / 1000000), std::to_string(retrasoPropioNs_ / 1000000)}));
                retrasoPropioNs_ = deseado;
                propioCandidatoNs_ = -1;
                corregirOffset();
                // Lo medido hasta acá venía con el retraso anterior: se vuelve a juntar, y hasta
                // tener una ventana nueva no se recalcula (con el p90 viejo + el retraso nuevo,
                // cada vuelta pedía 30 ms más: los invitados llegaban a 500 ms y se colgaba todo).
                std::lock_guard<std::mutex> lm(medMu_);
                edades_.clear();
                edadesA_.clear();
                edadesConRetraso_ = false;
            }
        } else {
            propioCandidatoNs_ = -1;
        }
    }
    // RTSP: la hora de la cámara (RTCP) muy corrida hace que los cuadros salgan «del
    // futuro» (edad negativa). Sostenido: se deja de usar su hora y se rearma.
    if (ntpSync_ && !ntpApagadoSolo_ && uri_.rfind("rtsp", 0) == 0 && datos > 60 && edadP50_ < -ajustes::entero("entradas.avisoHoraMs", 400)) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "%1: la hora de la cámara está corrida %2 ms; se deja de usar (ntp-sync)"),
                                       {id_, std::to_string(static_cast<int>(-edadP50_))}));
        ntpApagadoSolo_ = true;
        desarmar();
        reintentoNs_ = ahora;
    }
}

bool Entrada::vigilarDatos() {
    if (medio_ || pipeline_ == nullptr || esperaDispositivo_) return false;
    const std::uint64_t ahora = ahoraNs();
    std::uint64_t datos = 0;
    {
        std::lock_guard<std::mutex> l(medMu_);
        datos = cuadros_ + bloques_;
    }
    // Un lugar de la conferencia (lo lee de un anillo del gateway) no se rearma: si la
    // persona se fue lo dice el gateway (ReglasEntrada.hpp).
    const std::uint64_t plazoNs = g_rearmarSinDatosNs.load();
    const auto plazo = [plazoNs]() { return std::to_string(plazoNs / 1'000'000'000ULL); };
    switch (vigiaDatos_.mirar(datos, ahora, plazoNs, videoDeAnillo() || audioDeAnillo())) {
        case VigiaDatos::Que::Nada: return false;
        case VigiaDatos::Que::Llegan: reintentos_ = 0; return false; // llegan datos: la espera vuelve a empezar
        case VigiaDatos::Que::Vuelven:
            reintentos_ = 0;
            registrar(Nivel::Info, llenar(traducir("motor", "%1: vuelve a llegar lo de su anillo"), {id_}));
            return false;
        case VigiaDatos::Que::Avisar:
            registrar(Nivel::Aviso,
                      llenar(traducir("motor", "%1: no llega nada de su anillo hace %2 s (si la persona se fue, lo dice el gateway): no se rearma"),
                             {id_, plazo()}));
            return false;
        case VigiaDatos::Que::Rearmar: break;
    }
    registrar(Nivel::Aviso, llenar(traducir("motor", "%1: no llegan datos hace %2 s sin error: se rearma"), {id_, plazo()}));
    error_ = traducir("motor", "no llegaban datos (se rearma)");
    // Desarmar una cámara de red que no contesta puede tardar decenas de segundos:
    // al trabajador, no en el bucle del motor.
    trabajar([this]() {
        desarmar();
        programarReintento();
    });
    return true;
}

namespace {
std::atomic<std::int64_t> g_reposoPlacaUs{120'000'000};
/// La placa de un lugar vacío que nadie mira: a los 5 s (no a los 2 minutos de las demás).
constexpr std::int64_t kReposoPlacaLugarUs = 5'000'000;
} // namespace

void ponerReposoPlaca(int segundos) { g_reposoPlacaUs = static_cast<std::int64_t>(std::clamp(segundos, 5, 3600)) * 1'000'000; }
void ponerAjustesEntradas(int sinSenalMs, int rearmarSinDatosS, int reintentoMaxMs) {
    g_sinSenalNs = static_cast<std::uint64_t>(std::clamp(sinSenalMs, 200, 60000)) * 1'000'000ULL;
    g_rearmarSinDatosNs = static_cast<std::uint64_t>(std::clamp(rearmarSinDatosS, 3, 600)) * 1'000'000'000ULL;
    g_reintentoMaxNs = static_cast<std::uint64_t>(std::clamp(reintentoMaxMs, 200, 120000)) * 1'000'000ULL;
}

void Entrada::tic() {
    // EL BUCLE DEL MOTOR NO ESPERA A UNA ENTRADA OCUPADA (rearmándose, con un
    // ajuste nuevo): la saltea esta vuelta. Lo que tarda, acá se encarga al
    // trabajador (trabajar) y no se hace.
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock() || ocupadas_.load() > 0) return;
    // Los tramos del tic: si una vuelta tarda, el registro dice cuál parte (Candado.hpp).
    if (usoPendiente_.exchange(false)) {
        Tramo t("tic: poner en uso");
        ponerEnUsoYa();
    }
    if (!controlEnviado_ && !control_.empty() && pipeline_ != nullptr) {
        std::uint64_t c = 0;
        {
            std::lock_guard<std::mutex> lm(medMu_);
            c = cuadros_;
        }
        if (c > 0) controlEnviado_ = enviarControl();
    }

    // LA PLACA SE DESARMA si hace un rato que nadie usa la entrada (ponerReposoPlaca,
    // 2 minutos de fábrica, «Placa de entradas sin uso» en Configuración): sus hilos
    // (intersrc, imagefreeze, el conmutador) y su trabajo, por entrada que nadie
    // mira. La cadena sigue andando (a 2 cuadros/s): la alarma de «sin señal» la
    // mira a ella. Rearmarla tarda ~2 ms (ponerEnUso).
    // Eran 15 s: cada ida y vuelta entre dos escenas la desarmaba y rearmaba (con
    // su negociación D3D12), y justo ahí se rompía el heap el 2026-10-10 21:14 en
    // la PC de pruebas. Con 2 minutos, cambiar de escena no la toca.
    // UN LUGAR VACÍO no espera los 2 minutos: nadie la mira y no hay nadie (su cadena ya está
    // en READY); sus dos hilos, de vuelta a los pocos segundos (kReposoPlacaLugarUs). Con cupo
    // 200 eran ~530 hilos los primeros 2 minutos después de cada cambio de cupo.
    const std::int64_t reposoPlaca =
        sinGente_.load() ? std::min(g_reposoPlacaUs.load(), kReposoPlacaLugarUs) : g_reposoPlacaUs.load();
    if (salidaV_ != nullptr && !enUso_ && sinUsoDesdeUs_ != 0 && g_get_monotonic_time() - sinUsoDesdeUs_ > reposoPlaca) {
        trabajar([this]() {
            const std::int64_t t0 = g_get_monotonic_time();
            desarmarSalida();
            registrar(Nivel::Info, llenar(traducir("motor", "%1: placa en reposo (nadie la usa) en %2 ms"),
                                          {id_, std::to_string((g_get_monotonic_time() - t0) / 1000)}));
        });
        return;
    }
    if (salidaV_ != nullptr) {
        GstBus* bus = gst_element_get_bus(salidaV_);
        while (GstMessage* m = gst_bus_pop(bus)) {
            if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
                GError* e = nullptr;
                gst_message_parse_error(m, &e, nullptr);
                registrar(Nivel::Aviso, llenar(traducir("motor", "%1 (placa): %2"),
                                               {id_, e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error")}));
                if (e != nullptr) g_error_free(e);
            }
            gst_message_unref(m);
        }
        gst_object_unref(bus);
    }
    // Las fuentes de un cuadro ya terminaron: sus hilos, de vuelta (unos 3 s
    // después de armar, revisando cada 200 ms; un archivo no: se rebobina).
    static const bool soltar = g_getenv("BA_SIN_SOLTAR_TAREAS") == nullptr;
    if (soltar && revisarTareas_ > 0 && --revisarTareas_ % 10 == 0) {
        Tramo t("tic: soltar tareas terminadas");
        if (!medio_) soltarTareasTerminadas(pipeline_);
        soltarTareasTerminadas(salidaV_);
    }
    // El vigilante de «sin señal»: si la señal no manda nada por ese tiempo, la salida pasa a la
    // placa (vuelve sola con el primer cuadro: la sonda de armarSalida).
    if (salidaV_ != nullptr && !placaActiva_.load()) {
        const std::int64_t ult = ultimoPrimarioUs_.load();
        if (ult != 0 && g_get_monotonic_time() - ult > static_cast<std::int64_t>(g_sinSenalNs.load() / 1000))
            if (GstElement* fs = gst_bin_get_by_name(GST_BIN(salidaV_), "fs")) {
                if (GstPad* placaPad = gst_element_get_static_pad(fs, "sink_1")) {
                    g_object_set(fs, "active-pad", placaPad, nullptr);
                    gst_object_unref(placaPad);
                }
                gst_object_unref(fs);
            }
    }
    const bool deDispositivo = !camara_.empty() || (!microfono_.empty() && microfono_ != "default");
    if (deDispositivo) {
        Tramo t("tic: vigía");
        Vigia::el().revisar();
    }
    if (pipeline_ == nullptr && esperaDispositivo_) {
        // Esperando su dispositivo: se arma cuando el vigía avisa (o cada 15 s, de respaldo). Una
        // ventana que no está abierta no la avisa nadie: se mira cada 2 s.
        const std::uint64_t cada = esperaPermiso_ ? 1'000'000'000ull : (!ventanaApp_.empty() || !ventanaTitulo_.empty()) ? static_cast<std::uint64_t>(ajustes::msANs("entradas.buscarVentanaMs", 2000))
                                                                                              : static_cast<std::uint64_t>(ajustes::sANs("entradas.buscarDispositivoS", 15));
        if (Vigia::el().generacion() != genVista_ || ahoraNs() - esperaDesdeNs_ > cada)
            trabajar([this]() { armar(); });
        return;
    }
    // Lo está usando y se fue: a esperar que vuelva.
    if (pipeline_ != nullptr && deDispositivo && Vigia::el().generacion() != genVista_) {
        genVista_ = Vigia::el().generacion();
        Tramo t("tic: ¿está el dispositivo?");
        // Sin esperar al Vigía: esto es el bucle del motor (ver Vigia::hay).
        const bool esta = !camara_.empty() ? Vigia::el().hay(true, camara_, false) : Vigia::el().hay(false, microfono_, false);
        if (!esta) {
            trabajar([this]() { armar(); }); // queda esperando
            return;
        }
    }
    if (pipeline_ == nullptr) {
        if (reintentoNs_ != 0 && ahoraNs() >= reintentoNs_) {
            reintentoNs_ = 0;
            trabajar([this]() { armar(); });
        }
        return;
    }
    if (reposoPendiente_.exchange(false)) aplicarReposoYa();
    if (dormida_.load()) {
        // En reposo: nada que vigilar (no llegan datos a propósito); los mensajes, afuera.
        GstBus* bus = gst_element_get_bus(pipeline_);
        while (GstMessage* m = gst_bus_pop(bus)) gst_message_unref(m);
        gst_object_unref(bus);
        return;
    }
    if (despiertaNs_ != 0) {
        // Lo que tarda en llegar el primer dato desde que despertó (el costo del reposo al conectar).
        std::uint64_t datos = 0;
        {
            std::lock_guard<std::mutex> lm(medMu_);
            datos = cuadros_ + bloques_;
        }
        if (datos != datosAlDespertar_) {
            registrar(Nivel::Info, llenar(traducir("motor", "%1: primer dato a los %2 ms de despertar"),
                                          {id_, std::to_string((ahoraNs() - despiertaNs_) / 1'000'000)}));
            despiertaNs_ = 0;
        }
    }
    {
        Tramo t("tic: vigilar datos");
        if (vigilarDatos()) return; // se rearma (en el trabajador)
    }
    {
        Tramo t("tic: medir latencia");
        medirLatencia();
    }
    if (pipeline_ == nullptr) return;
    if (rearmarEntrelazada_.exchange(false)) {
        registrar(Nivel::Info, llenar(traducir("motor", "%1: la señal llega entrelazada: se desentrelaza en la GPU"), {id_}));
        trabajar([this]() { armar(); });
        return;
    }
    // Se armó sin el rack: cada segundo se mira si ya está.
    if (rackFaltaDesde_ != 0 && ahoraNs() - rackFaltaDesde_ > 1'000'000'000ULL) {
        if (hayFabrica("barack")) {
            trabajar([this]() { armar(); });
            return;
        }
        rackFaltaDesde_ = ahoraNs();
    }
    if (medio_) {
        std::uint64_t datos = 0;
        {
            std::lock_guard<std::mutex> lm(medMu_);
            datos = cuadros_ + bloques_;
        }
        vigilarMedio(datos);
        // Un salto pedido con la cadena quieta: apenas la rearmada pasa datos.
        if (buscarNs_ >= 0 && datos > 0) {
            irANs(buscarNs_);
            buscarNs_ = -1;
        }
        // `looping`: vueltas sin cortes con saltos por segmentos.
        if (bucle_ && !segmentoListo_ && datos > 0) {
            gint64 pos = 0;
            gst_element_query_position(pipeline_, GST_FORMAT_TIME, &pos);
            segmentoListo_ = gst_element_seek(
                pipeline_, 1.0, GST_FORMAT_TIME,
                static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_SEGMENT | GST_SEEK_FLAG_ACCURATE),
                GST_SEEK_TYPE_SET, pos, GST_SEEK_TYPE_SET, GST_CLOCK_TIME_NONE);
        }
        // Cada play después de una pausa o un salto cambia el base_time: el offset lo sigue.
        if (gst_element_get_base_time(pipeline_) != baseAplicada_) corregirOffset();
    }
    // EL BUS: todos los mensajes que juntó.
    Tramo tb("tic: mensajes del bus");
    GstBus* bus = gst_element_get_bus(pipeline_);
    if (bus == nullptr) return;
    GstElement* esta = pipeline_;
    while (pipeline_ == esta && ocupadas_.load() == 0) { // si un mensaje encargó algo, el resto después
        GstMessage* m = gst_bus_pop(bus);
        if (m == nullptr) break;
        procesarMensaje(m);
        gst_message_unref(m);
    }
    gst_object_unref(bus);
}

namespace {
std::mutex gAvisosMu;
std::map<int, AvisoElemento> gAvisos;
int gProximoAviso = 1;
} // namespace

int escucharElementos(AvisoElemento aviso) {
    std::lock_guard<std::mutex> l(gAvisosMu);
    gAvisos[gProximoAviso] = std::move(aviso);
    return gProximoAviso++;
}

void dejarDeEscuchar(int id) {
    std::lock_guard<std::mutex> l(gAvisosMu);
    gAvisos.erase(id);
}

void Entrada::procesarMensaje(GstMessage* m) {
    switch (GST_MESSAGE_TYPE(m)) {
        case GST_MESSAGE_ELEMENT: {
            // Lo que dicen nuestros elementos («ba-rostros», «ba-seguir»…): a quien escuche.
            const GstStructure* s = gst_message_get_structure(m);
            if (s == nullptr || std::strncmp(gst_structure_get_name(s), "ba-", 3) != 0) return;
            const gchar* js = gst_structure_get_string(s, "json");
            if (js == nullptr) return;
            GstSample* cuadro = nullptr;
            if (gst_structure_has_field_typed(s, "cuadro", GST_TYPE_SAMPLE))
                gst_structure_get(s, "cuadro", GST_TYPE_SAMPLE, &cuadro, nullptr);
            {
                std::lock_guard<std::mutex> l(gAvisosMu);
                for (const auto& [i, a] : gAvisos) a(id_, gst_structure_get_name(s), js, cuadro);
            }
            if (cuadro != nullptr) gst_sample_unref(cuadro);
            return;
        }
        case GST_MESSAGE_LATENCY: recalcularLatenciaAparte(pipeline_); return;
        case GST_MESSAGE_CLOCK_LOST:
            trabajar([this]() { // cambios de estado: al trabajador
                if (pipeline_ == nullptr) return;
                gst_element_set_state(pipeline_, GST_STATE_PAUSED);
                gst_element_set_state(pipeline_, GST_STATE_PLAYING);
            });
            return;
        case GST_MESSAGE_ASYNC_DONE:
            if (medio_) corregirOffset();
            return;
        case GST_MESSAGE_WARNING: {
            GError* e = nullptr;
            gst_message_parse_warning(m, &e, nullptr);
            if (e != nullptr) {
                registrar(Nivel::Info, llenar(traducir("motor", "%1 (aviso de %2): %3"),
                                              {id_, GST_OBJECT_NAME(GST_MESSAGE_SRC(m)), ba::diag::utf8Valido(e->message)}));
                g_error_free(e);
            }
            return;
        }
        case GST_MESSAGE_SEGMENT_DONE:
            // `looping`: otra vuelta, sin flush: sigue de corrido.
            if (medio_ && bucle_)
                gst_element_seek(pipeline_, 1.0, GST_FORMAT_TIME, GST_SEEK_FLAG_SEGMENT, GST_SEEK_TYPE_SET, 0,
                                 GST_SEEK_TYPE_SET, GST_CLOCK_TIME_NONE);
            return;
        case GST_MESSAGE_EOS:
            if (medio_) {
                if (bucle_) { // no anduvo el salto por segmentos: al principio con flush
                    irANs(0);
                    segmentoListo_ = false;
                    return;
                }
                estadoMedio_ = "ended";
                trabajar([this]() {
                    if (pipeline_ != nullptr) gst_element_set_state(pipeline_, GST_STATE_PAUSED);
                });
                return;
            }
            error_ = traducir("motor", "terminó (EOS)");
            trabajar([this]() {
                desarmar();
                programarReintento();
            });
            return;
        case GST_MESSAGE_ERROR: {
            revisarErrorDeGpu(m); // ¿se perdió la GPU? (F3-09)
            GError* e = nullptr;
            gchar* dbg = nullptr;
            gst_message_parse_error(m, &e, &dbg);
            error_ = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error");
            // Quién y por qué («Internal data stream error» solo no dice nada):
            // el elemento y el motivo del detalle («reason not-negotiated (-4)»).
            {
                std::string quien = GST_OBJECT_NAME(GST_MESSAGE_SRC(m)) != nullptr ? GST_OBJECT_NAME(GST_MESSAGE_SRC(m)) : "";
                const std::string d = dbg != nullptr ? dbg : "";
                const auto r = d.find("reason ");
                if (r != std::string::npos) quien += (quien.empty() ? "" : ", ") + d.substr(r, d.find_first_of("\n)", r) - r + 1);
                if (!quien.empty()) error_ += " [" + ba::diag::utf8Valido(quien) + "]";
            }
            if (e != nullptr) g_error_free(e);
            g_free(dbg);
            // Al registro: el error nuevo enseguida; el mismo, a lo sumo una vez por minuto.
            const std::uint64_t ahora = ahoraNs();
            if (error_ != errorAnotado_ || ahora - errorAnotadoNs_ > 60'000'000'000ULL) {
                registrar(Nivel::Aviso, llenar(error_ == errorAnotado_ ? traducir("motor", "%1: %2 (se reintenta; sigue igual)")
                                                                       : traducir("motor", "%1: %2 (se reintenta)"),
                                               {id_, error_}));
                errorAnotado_ = error_;
                errorAnotadoNs_ = ahora;
            }
            if (medio_) estadoMedio_ = "error";
            // Desarmar puede tardar (una cámara de red que no contesta): al trabajador.
            trabajar([this]() {
                desarmar();
                programarReintento();
            });
            return;
        }
        default: return;
    }
}

bool Entrada::empujar(const std::uint8_t* bgra, int ancho, int alto, int stride) {
    std::lock_guard<std::timed_mutex> l(mu_);
    if (!deApp_ || pipeline_ == nullptr || bgra == nullptr || ancho <= 0 || alto <= 0) return false;
    GstElement* src = gst_bin_get_by_name(GST_BIN(pipeline_), "ba_app");
    if (src == nullptr) return false;
    if (ancho != appAncho_ || alto != appAlto_) {
        GstCaps* c = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "BGRA", "width", G_TYPE_INT, ancho, "height",
                                         G_TYPE_INT, alto, "framerate", GST_TYPE_FRACTION, 0, 1, "pixel-aspect-ratio",
                                         GST_TYPE_FRACTION, 1, 1, "interlace-mode", G_TYPE_STRING, "progressive", nullptr);
        // (sin pixel-aspect-ratio ni interlace-mode, imagefreeze no negociaba con la normalización)
        g_object_set(src, "caps", c, nullptr);
        gst_caps_unref(c);
        appAncho_ = ancho;
        appAlto_ = alto;
    }
    const std::size_t fila = static_cast<std::size_t>(ancho) * 4;
    GstBuffer* b = gst_buffer_new_allocate(nullptr, fila * static_cast<std::size_t>(alto), nullptr);
    GstMapInfo m;
    if (gst_buffer_map(b, &m, GST_MAP_WRITE)) {
        for (int y = 0; y < alto; ++y)
            std::memcpy(m.data + fila * static_cast<std::size_t>(y), bgra + static_cast<std::size_t>(stride) * static_cast<std::size_t>(y), fila);
        gst_buffer_unmap(b, &m);
    }
    GstFlowReturn r = GST_FLOW_OK;
    estrenada_ = true; // antes de entregarlo: desde acá el TAKE la espera como a cualquiera
    g_signal_emit_by_name(src, "push-buffer", b, &r);
    gst_buffer_unref(b);
    gst_object_unref(src);
    return r == GST_FLOW_OK;
}

// --- Medios ---------------------------------------------------------------------------

void Entrada::vigilarMedio(std::uint64_t datos) {
    if (estadoMedio_ != "playing") {
        medioQuietoNs_ = 0;
        return;
    }
    const std::uint64_t ahora = ahoraNs();
    if (medioQuietoNs_ == 0 || datos != medioDatos_) {
        if (medioAvisado_ && datos != medioDatos_)
            registrar(Nivel::Info, llenar(traducir("motor", "%1: el archivo volvió a entregar"), {id_}));
        medioDatos_ = datos;
        medioQuietoNs_ = ahora;
        medioAvisado_ = false;
        return;
    }
    if (medioAvisado_ || ahora - medioQuietoNs_ < 3'000'000'000ULL) return;
    medioAvisado_ = true;
    GstState esta = GST_STATE_NULL, falta = GST_STATE_VOID_PENDING;
    gst_element_get_state(pipeline_, &esta, &falta, 0);
    gint64 pos = -1;
    gst_element_query_position(pipeline_, GST_FORMAT_TIME, &pos);
    registrar(Nivel::Aviso,
              llenar(traducir("motor", "%1: el archivo dice que anda y no entrega hace 3 s (entregó %2, estado %3, posición %4 ms, salto de repetición: %5)"),
                     {id_, std::to_string(datos),
                      std::string(gst_element_state_get_name(esta)) + (falta == GST_STATE_VOID_PENDING ? "" : std::string("→") + gst_element_state_get_name(falta)),
                      std::to_string(pos < 0 ? pos : pos / 1'000'000), !bucle_ ? "no" : segmentoListo_ ? "hecho" : "pendiente"}));
}

void Entrada::irANs(std::int64_t ns) {
    if (pipeline_ == nullptr) return;
    gst_element_seek_simple(pipeline_, GST_FORMAT_TIME, static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
                            std::max<std::int64_t>(0, ns));
}

std::string Entrada::controlMedio(const std::string& accion) {
    if (!medio_) return traducir("motor", "no es un medio");
    if (accion != "play" && accion != "pausa" && accion != "reiniciar" && accion != "parar")
        return traducir("motor", "acción: play, pausa, reiniciar o parar");
    // Pausar, seguir y saltar son cambios de estado: al trabajador.
    trabajar([this, accion]() { controlMedioYa(accion); });
    return {};
}

std::string Entrada::controlMedioYa(const std::string& accion) {
    if (accion == "play" || accion == "pausa") {
        const bool pausar = accion == "pausa";
        if (pipeline_ == nullptr) {
            if (!pausar) armar();
            return error_;
        }
        if (!pausar && estadoMedio_ == "ended") irANs(0);
        gst_element_set_state(pipeline_, pausar ? GST_STATE_PAUSED : GST_STATE_PLAYING);
        estadoMedio_ = pausar ? "paused" : "playing";
        return {};
    }
    if (accion == "reiniciar") {
        if (pipeline_ == nullptr) {
            armar();
            return error_;
        }
        irANs(0);
        segmentoListo_ = false; // el salto con flush deshizo el segmento de `looping`
        gst_element_set_state(pipeline_, GST_STATE_PLAYING);
        estadoMedio_ = "playing";
        return {};
    }
    if (accion == "parar") {
        if (pipeline_ != nullptr) {
            gst_element_set_state(pipeline_, GST_STATE_PAUSED);
            irANs(0);
        }
        estadoMedio_ = "stopped";
        return {};
    }
    return traducir("motor", "acción: play, pausa, reiniciar o parar");
}

void Entrada::irA(std::int64_t ms) {
    trabajar([this, ms]() { irAYa(ms); });
}

void Entrada::irAYa(std::int64_t ms) {
    const std::int64_t ns = std::max<std::int64_t>(0, ms) * static_cast<std::int64_t>(GST_MSECOND);
    if (pipeline_ == nullptr) {
        armar();
        buscarNs_ = ns;
        return;
    }
    irANs(ns);
    segmentoListo_ = false;
    if (estadoMedio_ == "ended" || estadoMedio_ == "stopped") {
        gst_element_set_state(pipeline_, GST_STATE_PLAYING);
        estadoMedio_ = "playing";
    }
}

std::string Entrada::estadoMedio() const {
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) {
        std::lock_guard<std::mutex> la(anteriorM_);
        return medioAnterior_; // ocupada: lo último que se supo
    }
    const std::string e = pipeline_ == nullptr && !error_.empty()                ? std::string("error")
                          : pipeline_ == nullptr && estadoMedio_ != "stopped" ? std::string("none")
                                                                              : estadoMedio_;
    std::lock_guard<std::mutex> la(anteriorM_);
    medioAnterior_ = e;
    return e;
}

std::int64_t Entrada::tiempoMs() const {
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) return tiempoAnteriorMs_.load(); // ocupada: lo último que se supo
    if (buscarNs_ >= 0) return buscarNs_ / static_cast<std::int64_t>(GST_MSECOND);
    gint64 pos = 0;
    if (pipeline_ == nullptr || !gst_element_query_position(pipeline_, GST_FORMAT_TIME, &pos)) return 0;
    tiempoAnteriorMs_ = pos / static_cast<gint64>(GST_MSECOND);
    return tiempoAnteriorMs_.load();
}

std::int64_t Entrada::duracionMs() const {
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) return duracionAnteriorMs_.load();
    gint64 dur = 0;
    if (pipeline_ == nullptr || !gst_element_query_duration(pipeline_, GST_FORMAT_TIME, &dur)) return 0;
    duracionAnteriorMs_ = dur / static_cast<gint64>(GST_MSECOND);
    return duracionAnteriorMs_.load();
}

double Entrada::edadAudioP95Ms() const {
    std::lock_guard<std::mutex> l(medMu_);
    return edadAP95_;
}

json Entrada::estado() const {
    // Lo arma el bucle del motor para la foto, con su candado: va lo último que se supo
    // (refrescarEstado). Antes lo armaba acá, buscando cada filtro por nombre y leyendo sus
    // propiedades: con GStreamer en fila (1600 hilos de los retornos), el motor quedaba
    // esperando con su candado tomado 16 s y la app se clavaba.
    json e;
    {
        std::lock_guard<std::mutex> la(anteriorM_);
        e = estadoAnterior_.is_object() ? estadoAnterior_ : json{{"id", id_}, {"anda", false}};
    }
    if (ocupadas_.load() > 0) e["ocupada"] = true;
    // Si da audio es de sus ajustes, no de cómo anda: va siempre al día. Lo demás es lo
    // último que se supo, y mientras se arma (el trabajador tiene el candado: cientos de ms,
    // segundos con un micrófono de WASAPI que tarda en abrir) no se refresca. Con «audio»
    // en lo de antes, una entrada recién agregada no tenía audio para la app (su canal en
    // el mezclador, su rack: «no tiene audio») hasta que terminaba de armarse.
    e["audio"] = daAudioSinCandado_.load();
    return e;
}

GstElement* Entrada::pipelineRef() const {
    std::lock_guard<std::timed_mutex> l(mu_);
    return pipeline_ != nullptr ? GST_ELEMENT(gst_object_ref(pipeline_)) : nullptr;
}

void Entrada::refrescarEstado() const {
    std::unique_lock<std::timed_mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) return; // ocupada (armando): queda lo último que se supo
    json e = estadoYa();
    std::lock_guard<std::mutex> la(anteriorM_);
    estadoAnterior_ = std::move(e);
}

json Entrada::estadoYa() const {
    json j{{"id", id_},
           {"modo_camara", modoCamara_.is_null() ? json() : modoCamara_},
           {"gpu", gpuVideo()},
           {"clase", estudio_ ? "sala" : "propia"},
           {"clase_de_fabrica", !claseExplicita_},
           {"pide_ms", static_cast<double>(pide_.load()) / 1e6},
           {"tiembla_ms", std::clamp(edadP98_ - edadP90_, 0.0, 999.0)},
           {"retraso_propio_ms", static_cast<double>(retrasoPropioNs_) / 1e6},
           {"fija", fija_},
           {"nombre", nombre_.empty() ? id_ : nombre_},
           {"anda", pipeline_ != nullptr},
           {"error", error_},
           {"avisos", avisos_},
           {"esperando_dispositivo", esperaDispositivo_},
           {"video", daVideo()},
           {"audio", daAudio()},
           {"estudio", estudio_},
           {"llega_tarde", llegaTarde_.load()},
           {"latencia_ms", static_cast<double>(pide_.load()) / 1e6},
           {"declarada_ms", declaradoMs_},
           {"desfase_ms", desfaseMs_},
           {"desfase_audio_ms", desfaseAudioMs_},
           {"desfase_video_ms", desfaseVideoMs_},
           {"placa", conPlaca_},
           {"placa_armada", salidaV_ != nullptr},
           {"en_placa", enPlacaSinLock()},
           // Lugar vacío: armada y en READY hasta que llegue alguien (ponerSinGente).
           {"sin_gente", sinGente_.load()},
           {"en_reposo", dormida_.load()}};
    {
        std::lock_guard<std::mutex> lm(medMu_);
        j["cuadros"] = cuadros_;
        j["bloques_audio"] = bloques_;
        // El pico de lo que entrega (dB; −100 sin audio o si hace más de 1 s que no llega nada).
        const bool fresco = picoAudioNs_ != 0 && ahoraNs() - picoAudioNs_ < 1'000'000'000ULL;
        j["pico_audio_db"] = fresco && picoAudio_ > 1e-5f ? 20.0 * std::log10(picoAudio_) : -100.0;
        {
            // Por canal: pico (lo más alto de 300 ms) y RMS (300 ms), en dB; -100 sin audio.
            const auto db = [](double lineal) { return lineal > 1e-5 ? 20.0 * std::log10(lineal) : -100.0; };
            j["audio_db"] = {{"pico", {fresco ? db(picoCanal_[0]) : -100.0, fresco ? db(picoCanal_[1]) : -100.0}},
                             {"rms", {fresco ? db(std::sqrt(cuadradoCanal_[0])) : -100.0,
                                      fresco ? db(std::sqrt(cuadradoCanal_[1])) : -100.0}}};
        }
        j["edad_p50_ms"] = edadP50_;
        j["edad_p95_ms"] = edadP95_;
        // Cuánto tardó desde la captura hasta salir de la entrada, el video y el audio por separado.
        const auto edad = [](double p50, double p95) { return std::isnan(p50) ? json() : json{{"p50_ms", p50}, {"p95_ms", p95}}; };
        j["edad_video"] = edad(edadVP50_, edadVP95_);
        j["edad_audio"] = edad(edadAP50_, edadAP95_);
        // Los cuadros que salieron pasados de la hora del compositor (no se ven), desde que se creó.
        j["video_tarde"] = tardeV_.load();
        // SONDAS: el ritmo de las horas que salen (parejo = la hora del contenido) y el de cuándo salen.
        BA_SONDA(const auto ritmo = [](const ba::diag::RitmoCuadros& r) {
            const auto z = r.resumen(33'333);
            const auto r1 = [](double x) { return std::round(x * 10) / 10; };
            return json{{"cps", r1(z.cps)}, {"p50_ms", r1(z.p50Ms)}, {"p95_ms", r1(z.p95Ms)}, {"max_ms", r1(z.maxMs)},
                        {"huecos", z.huecos}, {"n", z.n}};
        };
        j["video_ritmo"] = {{"hora", ritmo(ritmoHora_)}, {"sale", ritmo(ritmoSale_)}};)
        if (!dispositivoAudio_.empty()) j["dispositivo_audio"] = dispositivoAudio_;
        j["origen"] = origen_;
        j["sale"] = sale_;
        j["sin_datos_s"] = ultimoDatoNs_ == 0 ? -1.0 : static_cast<double>(ahoraNs() - ultimoDatoNs_) / 1e9;
        // Hace cuánto se rearmó a pedido (cambio de configuración: una tarjeta, el PTZ…);
        // -1 si nunca. La alarma de «sin señal» le da unos segundos de gracia.
        j["rearmada_hace_s"] = rearmePedidoNs_ == 0 ? -1.0 : static_cast<double>(ahoraNs() - rearmePedidoNs_) / 1e9;
    }
    if (medio_) {
        j["medio"] = estadoMedio_;
        j["bucle"] = bucle_;
        j["limpiar_al_terminar"] = limpiarAlTerminar_;
    }
    j["normalizado"] = normalizar_;
    j["alfa"] = alfa_;
    j["ntp_sync"] = ntpSync_ && !ntpApagadoSolo_;
    j["ntp_apagado_solo"] = ntpApagadoSolo_; // la hora que mandaba estaba muy corrida: se dejó de usar sola
    j["filtros"] = estadoFiltros();
    return j;
}

void Entrada::control(const json& campos) {
    if (!campos.is_object()) return;
    trabajar([this, campos]() { controlYa(campos); });
}

void Entrada::controlYa(const json& campos) {
    for (auto it = campos.begin(); it != campos.end(); ++it) control_[it.key()] = *it;
    controlEnviado_ = enviarControl();
}

bool Entrada::enviarControl() {
    if (pipeline_ == nullptr || control_.empty()) return false;
    GstStructure* st = gst_structure_new_empty("ba/control");
    for (auto it = control_.begin(); it != control_.end(); ++it) {
        const json& v = *it;
        if (v.is_string())
            gst_structure_set(st, it.key().c_str(), G_TYPE_STRING, v.get<std::string>().c_str(), nullptr);
        else if (v.is_boolean())
            gst_structure_set(st, it.key().c_str(), G_TYPE_BOOLEAN, static_cast<gboolean>(v.get<bool>()), nullptr);
        else if (v.is_number_integer())
            gst_structure_set(st, it.key().c_str(), G_TYPE_INT, v.get<int>(), nullptr);
        else if (v.is_number())
            gst_structure_set(st, it.key().c_str(), G_TYPE_DOUBLE, v.get<double>(), nullptr);
    }
    bool ok = false;
    // Entra por la cola del origen y recorre toda la cadena.
    if (GstElement* q = gst_bin_get_by_name(GST_BIN(pipeline_), "ba_origen")) {
        if (GstPad* pad = gst_element_get_static_pad(q, "sink")) {
            ok = gst_pad_send_event(pad, gst_event_new_custom(GST_EVENT_CUSTOM_DOWNSTREAM_OOB, gst_structure_copy(st)));
            gst_object_unref(pad);
        }
        gst_object_unref(q);
    }
    gst_structure_free(st);
    return ok;
}

namespace {
struct SondaEventos {
    std::shared_ptr<Entrada::Eventos> ev;
    std::string filtro;
    const char* dir; ///< "abajo" | "arriba"
};
} // namespace

void Entrada::sondearEventos(GstElement* e, const std::string& filtro) {
    // Sondas (lo estándar de GStreamer): lo que SALE de la tarjeta, hacia abajo
    // por su salida y hacia arriba por su entrada. Solo los eventos «ba/*».
    const auto poner = [&](const char* pad, GstPadProbeType tipo, const char* dir) {
        GstPad* p = gst_element_get_static_pad(e, pad);
        if (p == nullptr) return;
        auto* d = new SondaEventos{eventos_, filtro, dir};
        gst_pad_add_probe(
            p, tipo,
            [](GstPad*, GstPadProbeInfo* info, gpointer u) -> GstPadProbeReturn {
                const GstStructure* s = gst_event_get_structure(GST_PAD_PROBE_INFO_EVENT(info));
                if (s == nullptr || std::strncmp(gst_structure_get_name(s), "ba/", 3) != 0) return GST_PAD_PROBE_OK;
                auto* d = static_cast<SondaEventos*>(u);
                std::lock_guard<std::mutex> l(d->ev->mu);
                auto& c = d->ev->c[d->filtro][std::string(d->dir) + ":" + gst_structure_get_name(s)];
                ++c.first;
                c.second = g_get_monotonic_time();
                return GST_PAD_PROBE_OK;
            },
            d, [](gpointer u) { delete static_cast<SondaEventos*>(u); });
        gst_object_unref(p);
    };
    poner("src", GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM, "abajo");
    poner("sink", GST_PAD_PROBE_TYPE_EVENT_UPSTREAM, "arriba");
}

json Entrada::estadoFiltros() const {
    // Cada filtro: su elemento y lo que informe (lo que tarda, el motor, por qué no anda).
    json fs = json::array();
    for (const auto* l : {&filtrosV_, &filtrosA_})
        for (const auto& fl : *l) {
            json e{{"id", fl.id}, {"elemento", fl.elemento}, {"audio", l == &filtrosA_}};
            const std::string n = (l == &filtrosV_ ? "ba_f_" : "ba_fa_") + fl.nombre;
            e["instancia"] = n; // el nombre en el pipeline (para cruzarlo con las Sondas)
            GstElement* el = pipeline_ != nullptr ? gst_bin_get_by_name(GST_BIN(pipeline_), n.c_str()) : nullptr;
            e["andando"] = el != nullptr;
            if (el == nullptr) {
                fs.push_back(e);
                continue;
            }
            // Lo que informa (sus propiedades de solo lectura), sea el elemento que sea.
            GObjectClass* k = G_OBJECT_GET_CLASS(el);
            guint np = 0;
            GParamSpec** pss = g_object_class_list_properties(k, &np);
            json info = json::object();
            for (guint i = 0; i < np; ++i) {
                GParamSpec* ps = pss[i];
                if ((ps->flags & G_PARAM_READABLE) == 0) continue;
                if (ps->owner_type == GST_TYPE_ELEMENT || ps->owner_type == GST_TYPE_OBJECT || ps->owner_type == G_TYPE_OBJECT)
                    continue;
                const bool soloLectura = (ps->flags & G_PARAM_WRITABLE) == 0;
                if (!soloLectura && std::string(ps->name) != "ms-por-cuadro") continue;
                GValue v = G_VALUE_INIT;
                g_value_init(&v, ps->value_type);
                g_object_get_property(G_OBJECT(el), ps->name, &v);
                if (G_VALUE_HOLDS_STRING(&v)) {
                    const char* t = g_value_get_string(&v);
                    // UTF-8 válido: el error de una red (ONNX Runtime en Windows) viene en
                    // cp1252 y metido así en el JSON tiraba una excepción que colgaba la app.
                    if (t != nullptr && *t != '\0') info[ps->name] = ba::diag::utf8Valido(t);
                } else if (G_VALUE_HOLDS_DOUBLE(&v)) {
                    info[ps->name] = g_value_get_double(&v);
                } else if (G_VALUE_HOLDS_INT(&v)) {
                    info[ps->name] = g_value_get_int(&v);
                } else if (G_VALUE_HOLDS_BOOLEAN(&v)) {
                    info[ps->name] = static_cast<bool>(g_value_get_boolean(&v));
                }
                g_value_unset(&v);
            }
            g_free(pss);
            if (info.contains("ms-por-cuadro")) e["ms"] = info["ms-por-cuadro"];
            for (const char* prop : {"error", "motor-usado", "proveedor-usado", "unidades-usadas"})
                if (info.contains(prop)) e[prop] = info[prop];
            e["info"] = info;
            // Los eventos «ba/*» que salieron de esta tarjeta: cuántos y hace cuánto el último.
            {
                std::lock_guard<std::mutex> le(eventos_->mu);
                const auto it = eventos_->c.find(fl.id);
                if (it != eventos_->c.end()) {
                    json ev = json::object();
                    const std::int64_t ahora = g_get_monotonic_time();
                    for (const auto& [k, v] : it->second)
                        ev[k] = {{"n", v.first}, {"hace_ms", (ahora - v.second) / 1000}};
                    e["eventos"] = ev;
                }
            }
            // Y lo que negoció: el formato que sale.
            if (GstPad* pad = gst_element_get_static_pad(el, "src")) {
                if (GstCaps* c = gst_pad_get_current_caps(pad)) {
                    gchar* t = gst_caps_to_string(c);
                    e["caps"] = t;
                    g_free(t);
                    gst_caps_unref(c);
                }
                gst_object_unref(pad);
            }
            gst_object_unref(el);
            fs.push_back(e);
        }
    return fs;
}

std::string Entrada::propiedad(const std::string& elemento, const std::string& prop, const std::string& valor) {
    // Al trabajador (con la entrada ocupada no se espera); si falla, queda en el registro.
    trabajar([this, elemento, prop, valor]() {
        const std::string e = propiedadYa(elemento, prop, valor);
        if (!e.empty()) registrar(Nivel::Aviso, llenar(traducir("motor", "%1: %2"), {id_, e}));
    });
    return {};
}

std::string Entrada::propiedadYa(const std::string& elemento, const std::string& prop, const std::string& valor) {
    if (pipeline_ == nullptr) return traducir("motor", "la entrada no está andando");
    GstElement* el = gst_bin_get_by_name(GST_BIN(pipeline_), elemento.c_str());
    if (el == nullptr) return llenar(traducir("motor", "no hay un elemento «%1» en la entrada"), {elemento});
    std::string err;
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(el), prop.c_str()) == nullptr)
        err = llenar(traducir("motor", "«%1» no tiene la propiedad «%2»"), {elemento, prop});
    else
        gst_util_set_object_arg(G_OBJECT(el), prop.c_str(), valor.c_str());
    gst_object_unref(el);
    return err;
}

json Entrada::leerPropiedades(const std::string& elemento) const {
    // Lo lee la interfaz (los paneles de propiedades). Si la entrada está ocupada
    // (rearmándose: cambios de estado con el candado tomado) no se espera: van
    // los últimos valores leídos.
    std::unique_lock<std::timed_mutex> l(mu_, std::chrono::milliseconds(10));
    if (!l.owns_lock()) {
        std::lock_guard<std::mutex> lp(propiedadesM_);
        auto it = propiedadesLeidas_.find(elemento);
        return it != propiedadesLeidas_.end() ? it->second : json::object();
    }
    json o = json::object();
    if (pipeline_ == nullptr) return o;
    GstElement* el = gst_bin_get_by_name(GST_BIN(pipeline_), elemento.c_str());
    if (el == nullptr) return o;
    guint np = 0;
    GParamSpec** pss = g_object_class_list_properties(G_OBJECT_GET_CLASS(el), &np);
    for (guint i = 0; i < np; ++i) {
        GParamSpec* ps = pss[i];
        if ((ps->flags & G_PARAM_READABLE) == 0) continue;
        if (ps->owner_type == GST_TYPE_ELEMENT || ps->owner_type == GST_TYPE_OBJECT || ps->owner_type == G_TYPE_OBJECT)
            continue;
        GValue v = G_VALUE_INIT;
        g_value_init(&v, ps->value_type);
        g_object_get_property(G_OBJECT(el), ps->name, &v);
        if (G_VALUE_HOLDS_STRING(&v)) {
            const char* t = g_value_get_string(&v);
            o[ps->name] = ba::diag::utf8Valido(t); // ver arriba: cp1252 de terceros
        } else if (G_VALUE_HOLDS_DOUBLE(&v)) {
            o[ps->name] = g_value_get_double(&v);
        } else if (G_VALUE_HOLDS_INT(&v)) {
            o[ps->name] = g_value_get_int(&v);
        } else if (G_VALUE_HOLDS_BOOLEAN(&v)) {
            o[ps->name] = static_cast<bool>(g_value_get_boolean(&v));
        }
        g_value_unset(&v);
    }
    g_free(pss);
    gst_object_unref(el);
    {
        std::lock_guard<std::mutex> lp(propiedadesM_);
        propiedadesLeidas_[elemento] = o;
    }
    return o;
}

} // namespace ba::motor
