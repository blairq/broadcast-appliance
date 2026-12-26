// ============================================================================
// src/motor/Mezcla.cpp — ver Mezcla.hpp
// ============================================================================
#include "Mezcla.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include "Piezas.hpp"
#include "Reloj.hpp"

#include <numbers>
#include <algorithm>
#include <cmath>
#include "ajustes/Ajustes.hpp"

namespace ba::motor {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {

std::int64_t ahoraNs() { return g_get_monotonic_time() * 1000; }

/// El canal `i` de un mensaje de `level` (dBFS; el último si hay menos).
double deCanal(const GstStructure* s, const char* campo, guint i) {
    const GValue* v = gst_structure_get_value(s, campo);
    if (v == nullptr) return -120;
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    if (G_VALUE_HOLDS(v, G_TYPE_VALUE_ARRAY)) {
        auto* a = static_cast<GValueArray*>(g_value_get_boxed(v));
        if (a == nullptr || a->n_values == 0) return -120;
        return g_value_get_double(g_value_array_get_nth(a, std::min(i, a->n_values - 1)));
    }
    G_GNUC_END_IGNORE_DEPRECATIONS
    if (GST_VALUE_HOLDS_ARRAY(v)) {
        const guint n = gst_value_array_get_size(v);
        return n == 0 ? -120 : g_value_get_double(gst_value_array_get_value(v, std::min(i, n - 1)));
    }
    return -120;
}

/// El mayor de los canales de un mensaje de `level` (dBFS).
double mayor(const GstStructure* s, const char* campo) {
    const GValue* v = gst_structure_get_value(s, campo);
    if (v == nullptr) return -120;
    double m = -120;
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    if (G_VALUE_HOLDS(v, G_TYPE_VALUE_ARRAY)) {
        auto* a = static_cast<GValueArray*>(g_value_get_boxed(v));
        for (guint i = 0; a != nullptr && i < a->n_values; ++i)
            m = std::max(m, g_value_get_double(g_value_array_get_nth(a, i)));
    } else if (GST_VALUE_HOLDS_ARRAY(v)) {
        for (guint i = 0; i < gst_value_array_get_size(v); ++i)
            m = std::max(m, g_value_get_double(gst_value_array_get_value(v, i)));
    }
    G_GNUC_END_IGNORE_DEPRECATIONS
    return std::isfinite(m) ? std::max(m, -120.0) : -120.0;
}

std::string nombreSeguro(const std::string& id) {
    std::string n = id;
    for (char& c : n)
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    return n;
}

} // namespace

Mezcla::Mezcla(Reloj& reloj, std::string nombre, Opciones op)
    : reloj_(reloj), nombre_(std::move(nombre)), medidores_(op.medidores), latenciaFijaNs_(op.latenciaFijaNs), panorama_(op.panorama) {
    std::string salida;
    if (op.retornos) {
        // Los retornos: el mezclador escribe cada anillo; lo que sale (la suma) se tira.
        const std::string desc =
            "baretornos name=mx force-live=true start-time-selection=first output-buffer-duration=10000000" +
            (op.anticipoLimitadorMs > 0 ? " lookahead-ms=" + std::to_string(std::lround(op.anticipoLimitadorMs)) : std::string()) +
            " ! audio/x-raw,format=F32LE,layout=interleaved,rate=48000,channels=2 ! fakesink name=sale sync=false async=false";
        armar(desc);
        return;
    }
    if (op.limitador) {
        if (hayFabrica("balimitador"))
            salida += "balimitador name=lim" +
                      (op.anticipoLimitadorMs > 0 ? " lookahead-ms=" + std::to_string(std::lround(op.anticipoLimitadorMs)) /* entero: sin coma decimal del locale */ : std::string()) + " ! ";
        else
            registrar(Nivel::Aviso,
                      llenar(traducir("motor", "mezcla %1: no está balimitador (plugin baaudio): sale sin limitador"), {nombre_}));
    }
    if (op.loudness && hayFabrica("ebur128level"))
        salida += "ebur128level name=loud interval=100000000 post-messages=true ! ";
    // bamezcla (baipc): suma como audiomixer, pero con las batomas de muchas entradas no se
    // despierta con cada bloque de cada una (src/gst-plugins/ipc/comun.hpp: esperarEntradas).
    const char* mezclador = hayFabrica("bamezcla") ? "bamezcla" : "audiomixer";
    armar(std::string(mezclador) + " name=mx force-live=true start-time-selection=first output-buffer-duration=10000000 ! "
          "audio/x-raw,format=F32LE,layout=interleaved,rate=48000,channels=2 ! volume name=master ! " + salida +
          "level name=nivel interval=50000000 post-messages=true peak-ttl=300000000 ! " +
          (op.anillo.empty() ? "intersink name=sale producer-name=" + entreComillas(productor()) + " sync=false"
                             : "baanillosink name=sale canal=" + entreComillas(op.anillo)));
}

void Mezcla::armar(const std::string& desc) {
    GError* e = nullptr;
    pipeline_ = gst_parse_launch(desc.c_str(), &e);
    if (e != nullptr) {
        error_ = ba::diag::utf8Valido(e->message);
        g_error_free(e);
        if (pipeline_ != nullptr) gst_object_unref(pipeline_);
        pipeline_ = nullptr;
        registrar(Nivel::Error, llenar(traducir("motor", "mezcla %1: %2"), {nombre_, error_}));
        return;
    }
    mezclador_ = gst_bin_get_by_name(GST_BIN(pipeline_), "mx");
    limitador_ = gst_bin_get_by_name(GST_BIN(pipeline_), "lim");
    master_ = gst_bin_get_by_name(GST_BIN(pipeline_), "master");
    reloj_.adoptar(pipeline_);
    aplicarLatencia();
    // La edad de lo que sale (lo que pasa de verdad, no la latencia fijada).
    if (GstElement* sale = gst_bin_get_by_name(GST_BIN(pipeline_), "sale")) {
        edadSalida_.ponerEnEntrada(sale, reloj_);
        // Un bus de oído que sale a tiempo real (a un anillo, a la escucha): sin los 20 ms
        // que el sink suma de fábrica «por si lo de atrás tarda» (processing-deadline). Lo
        // de atrás es sumar, el limitador y el medidor: no llega a 1 ms.
        if (latenciaFijaNs_ >= 0 && g_object_class_find_property(G_OBJECT_GET_CLASS(sale), "processing-deadline") != nullptr)
            g_object_set(sale, "processing-deadline", static_cast<guint64>(ajustes::msANs("audio.oidoProcesoMs", 2)), nullptr);
        gst_object_unref(sale);
    }
    if (gst_element_set_state(pipeline_, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        error_ = traducir("motor", "el mezclador no arrancó");
        registrar(Nivel::Error, llenar(traducir("motor", "mezcla %1: %2"), {nombre_, error_}));
    }
}

Mezcla::~Mezcla() {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ != nullptr) {
        edadSalida_.sacar();
        gst_element_set_state(pipeline_, GST_STATE_NULL);
        for (auto& [id, r] : ramas_)
            if (r.pad != nullptr) {
                gst_element_release_request_pad(mezclador_, r.pad);
                gst_object_unref(r.pad);
            }
        ramas_.clear();
        if (limitador_ != nullptr) gst_object_unref(limitador_);
        if (master_ != nullptr) gst_object_unref(master_);
        gst_object_unref(mezclador_);
        gst_object_unref(pipeline_);
    }
}

void Mezcla::aplicarLatencia() {
    // La del estudio más el margen; sube enseguida, baja solo de a mucho (cada
    // cambio corre el audio).
    const std::int64_t l = latenciaFijaNs_ >= 0 ? latenciaFijaNs_ : reloj_.latencia() + margenMezclaNs();
    if (latenciaNs_ >= 0 && l <= latenciaNs_ && l > latenciaNs_ - 60 * static_cast<std::int64_t>(GST_MSECOND)) return;
    latenciaNs_ = l;
    // Solo el piso del mezclador: el pipeline suma lo demás que declaran sus
    // elementos (el bloque de salida, el limitador) y espera eso. Forzarla con
    // gst_pipeline_set_latency quedaba por debajo de lo que declaran.
    // En otro hilo, con el recálculo (ver recalcularLatenciaAparte): corre en el bucle del motor.
    recalcularLatenciaAparte(pipeline_, [mx = refCompartida(mezclador_), l]() {
        g_object_set(mx.get(), "min-upstream-latency", static_cast<guint64>(l), nullptr);
    });
}

void Mezcla::agregar(const std::string& id) {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr || ramas_.count(id) > 0) return;
    // Único en el pipeline: limpio, «Mic 1» y «Mic-1» quedaban iguales (y el segundo no entraba).
    const std::string n = nombreSeguro(id) + "_" + std::to_string(++serieRamas_);
    Rama r;
    // SIN UN HILO POR RAMA: la entrada deja su audio en la cola de cada batoma (baentrega, al
    // final de su cadena) y el repartidor de este bus (uno por pipeline) lo empuja al pad del
    // mezclador. Un intersrc era un hilo (su cola) y una despertada más por bloque y por rama:
    // con 40 invitados en el programa y en los retornos, 80 hilos. Sin baipc, el intersrc de
    // siempre.
    const std::string deMezcla = productorMezcla(id);
    r.src = gst_element_factory_make(deMezcla.empty() ? "intersrc" : "batoma", ("src_" + n).c_str());
    r.vol = gst_element_factory_make("volume", ("vol_" + n).c_str());
    r.nivel = gst_element_factory_make(medidores_ ? "level" : "identity", ("nivel_" + n).c_str());
    // El balance: «simple» baja un canal y deja el otro (con el volumen, cualquier par).
    r.pan = panorama_ ? gst_element_factory_make("audiopanorama", ("pan_" + n).c_str()) : nullptr;
    if (r.src == nullptr || r.vol == nullptr || r.nivel == nullptr || (panorama_ && r.pan == nullptr)) {
        for (GstElement* e : {r.src, r.vol, r.pan, r.nivel})
            if (e != nullptr) gst_object_unref(e);
        error_ = traducir("motor", "falta intersrc, queue, volume, audiopanorama o level");
        registrar(Nivel::Error, llenar(traducir("motor", "mezcla %1: %2"), {nombre_, error_}));
        return;
    }
    if (!deMezcla.empty()) {
        g_object_set(r.src, "producer-name", deMezcla.c_str(), nullptr);
        r.deToma = g_object_class_find_property(G_OBJECT_GET_CLASS(r.src), "adelantados") != nullptr;
    } else {
        g_object_set(r.src, "producer-name", (id + ":audio").c_str(), nullptr);
        // La cola no agrega demora: lo que no entra se tira (una entrada trabada no
        // traba el bus). Es la del intersrc (tira lo viejo): una queue atrás era un
        // hilo más por rama. 1,5 s: lo que sumaban las dos.
        g_object_set(r.src, "max-time", static_cast<guint64>(ajustes::msANs("audio.colaFuenteMs", 1500)), "max-buffers", static_cast<guint64>(0), nullptr);
    }
    if (medidores_)
        g_object_set(r.nivel, "interval", static_cast<guint64>(ajustes::msANs("audio.medidorMs", 50)), "post-messages", TRUE, "peak-ttl",
                     static_cast<guint64>(ajustes::msANs("audio.picoMs", 300)), nullptr);
    if (r.pan != nullptr) {
        gst_util_set_object_arg(G_OBJECT(r.pan), "method", "simple");
        gst_bin_add_many(GST_BIN(pipeline_), r.src, r.vol, r.pan, r.nivel, nullptr);
        enlazarSinConsultar({r.src, r.vol, r.pan, r.nivel});
    } else {
        gst_bin_add_many(GST_BIN(pipeline_), r.src, r.vol, r.nivel, nullptr);
        enlazarSinConsultar({r.src, r.vol, r.nivel}); // sin consultar caps al productor que se está armando
    }
    r.pad = gst_element_request_pad_simple(mezclador_, "sink_%u");
    GstPad* sale = gst_element_get_static_pad(r.nivel, "src");
    gst_pad_link_full(sale, r.pad, GST_PAD_LINK_CHECK_NOTHING);
    // UN BUS DE OÍDO NO ESPERA A LA ENTRADA MÁS LENTA. El intersrc le pasa al mezclador la
    // latencia que declara su entrada (una cámara IP, 120-250 ms), y el mezclador espera la
    // mayor de sus ramas: con una sola entrada lenta, el retorno de todos los invitados
    // esperaba lo que ella (medido: 167 ms en vez de 25). En un bus de oído la rama le dice
    // al mezclador que no demora nada: espera lo fijo (min-upstream-latency) y lo de esa
    // entrada que llega más tarde no entra (el mezclador lo descarta por viejo). El motor
    // informa cuáles no llegan (Motor::entraAlOido).
    if (latenciaFijaNs_ >= 0)
        gst_pad_add_probe(sale, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_QUERY_UPSTREAM | GST_PAD_PROBE_TYPE_PULL),
                          [](GstPad*, GstPadProbeInfo* info, gpointer) -> GstPadProbeReturn {
                              GstQuery* q = GST_PAD_PROBE_INFO_QUERY(info);
                              if (q != nullptr && GST_QUERY_TYPE(q) == GST_QUERY_LATENCY) {
                                  gboolean vivo = FALSE;
                                  GstClockTime min = 0, max = 0;
                                  gst_query_parse_latency(q, &vivo, &min, &max);
                                  gst_query_set_latency(q, vivo, 0, max);
                              }
                              return GST_PAD_PROBE_OK;
                          },
                          nullptr, nullptr);
    gst_object_unref(sale);
    for (GstElement* e : {r.nivel, r.pan, r.vol, r.src})
        if (e != nullptr) gst_element_sync_state_with_parent(e);
    ramas_[id] = r;
}

void Mezcla::soltar(Rama& r) {
    // Se para la rama de atrás para adelante y se suelta el pad del mezclador.
    for (GstElement* e : {r.src, r.vol, r.pan, r.nivel})
        if (e != nullptr) gst_element_set_state(e, GST_STATE_NULL);
    if (r.pad != nullptr) {
        gst_element_release_request_pad(mezclador_, r.pad);
        gst_object_unref(r.pad);
        r.pad = nullptr;
    }
    for (GstElement* e : {r.src, r.vol, r.pan, r.nivel})
        if (e != nullptr) gst_bin_remove(GST_BIN(pipeline_), e);
}

void Mezcla::quitar(const std::string& id) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end()) return;
    soltar(it->second);
    ramas_.erase(it);
}

bool Mezcla::tiene(const std::string& id) const {
    std::lock_guard<std::mutex> l(mu_);
    return ramas_.count(id) > 0;
}

void Mezcla::ponerNivel(const std::string& id, double lineal) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end()) return;
    it->second.fader = std::clamp(lineal, 0.0, 4.0);
    g_object_set(it->second.vol, "volume", it->second.fader, nullptr);
}

void Mezcla::ponerCanales(const std::string& id, double izq, double der) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end() || it->second.pan == nullptr) return;
    izq = std::clamp(izq, 0.0, 8.0);
    der = std::clamp(der, 0.0, 8.0);
    const double mayor = std::max(izq, der);
    // «simple»: con el balance a la derecha (p > 0) la izquierda sale por (1 − p), y al revés.
    const double p = mayor <= 0.0 ? 0.0 : izq >= der ? -(1.0 - der / mayor) : 1.0 - izq / mayor;
    it->second.fader = mayor;
    g_object_set(it->second.vol, "volume", mayor, nullptr);
    g_object_set(it->second.pan, "panorama", static_cast<gfloat>(p), nullptr);
}

void Mezcla::ponerMute(const std::string& id, bool mute) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end()) return;
    it->second.mute = mute;
    g_object_set(it->second.vol, "mute", mute ? TRUE : FALSE, nullptr);
}

void Mezcla::ponerEscena(const std::string& id, double ganancia, int ms) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end()) return;
    Rama& r = it->second;
    r.escenaDesde = r.escena;
    r.escenaHacia = std::clamp(ganancia, 0.0, 1.0);
    r.fundidoDesdeNs = ahoraNs();
    r.fundidoNs = std::max(0, ms) * static_cast<std::int64_t>(1000000);
    if (r.fundidoNs == 0) {
        r.escena = r.escenaHacia;
        g_object_set(r.pad, "volume", r.escena, nullptr);
    }
}

void Mezcla::ponerOyente(const std::string& id, int n) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = ramas_.find(id);
    if (it == ramas_.end() || it->second.oyente == n) return;
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(it->second.pad), "oyente") == nullptr) return; // no es de retornos
    it->second.oyente = n;
    g_object_set(it->second.pad, "oyente", n, nullptr);
}

void Mezcla::ponerAnillos(const std::map<int, std::string>& anillos) {
    std::lock_guard<std::mutex> l(mu_);
    if (mezclador_ == nullptr || g_object_class_find_property(G_OBJECT_GET_CLASS(mezclador_), "anillos") == nullptr) return;
    std::string s;
    for (const auto& [n, canal] : anillos) s += (s.empty() ? "" : ";") + std::to_string(n) + "=" + canal;
    gchar* antes = nullptr;
    g_object_get(mezclador_, "anillos", &antes, nullptr);
    if (antes == nullptr || s != antes) g_object_set(mezclador_, "anillos", s.c_str(), nullptr);
    g_free(antes);
}

void Mezcla::ponerCallados(const std::set<int>& callados) {
    std::lock_guard<std::mutex> l(mu_);
    if (mezclador_ == nullptr || g_object_class_find_property(G_OBJECT_GET_CLASS(mezclador_), "callados") == nullptr) return;
    std::string s;
    for (int n : callados) s += (s.empty() ? "" : ";") + std::to_string(n);
    gchar* antes = nullptr;
    g_object_get(mezclador_, "callados", &antes, nullptr);
    if (antes == nullptr || s != antes) g_object_set(mezclador_, "callados", s.c_str(), nullptr);
    g_free(antes);
}

void Mezcla::ponerMaster(double lineal, int ms) {
    std::lock_guard<std::mutex> l(mu_);
    if (master_ == nullptr) return;
    masterDesde_ = master_v_;
    masterHacia_ = std::clamp(lineal, 0.0, 1.0);
    masterDesdeNs_ = ahoraNs();
    masterNs_ = std::max(0, ms) * static_cast<std::int64_t>(1000000);
    if (masterNs_ == 0) {
        master_v_ = masterHacia_;
        g_object_set(master_, "volume", master_v_, nullptr);
    }
}

bool Mezcla::ponerLimitador(bool activo, double techoDb) {
    std::lock_guard<std::mutex> l(mu_);
    if (limitador_ == nullptr) return false;
    g_object_set(limitador_, "activo", activo ? TRUE : FALSE, "techo-db", std::clamp(techoDb, -20.0, 0.0), nullptr);
    return true;
}

bool Mezcla::ponerAgc(bool activo, double objetivoLufs) {
    std::lock_guard<std::mutex> l(mu_);
    if (limitador_ == nullptr) return false;
    g_object_set(limitador_, "agc", activo ? TRUE : FALSE, "objetivo-lufs", std::clamp(objetivoLufs, -40.0, -5.0), nullptr);
    return true;
}

void Mezcla::tic() {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr) return;
    aplicarLatencia();
    // La latencia con que sale (la del mezclador y lo que declaran los de atrás).
    if (ahoraNs() - consultaNs_ > 1'000'000'000LL) {
        consultaNs_ = ahoraNs();
        // En otro hilo: ver LatenciaAparte (Piezas.hpp).
        if (const std::int64_t ns = latencia_.consultar(pipeline_); ns >= 0) salidaNs_ = ns;
    }
    // Los fundidos de escena (curva de igual potencia: sin bache en el medio).
    const std::int64_t ahora = ahoraNs();
    if (master_ != nullptr && master_v_ != masterHacia_ && masterNs_ > 0) {
        const double t = std::clamp(static_cast<double>(ahora - masterDesdeNs_) / static_cast<double>(masterNs_), 0.0, 1.0);
        master_v_ = masterDesde_ + (masterHacia_ - masterDesde_) * t;
        g_object_set(master_, "volume", master_v_, nullptr);
    }
    for (auto& [id, r] : ramas_) {
        if (r.fundidoNs <= 0 || r.escena == r.escenaHacia) continue;
        const double t = std::clamp(static_cast<double>(ahora - r.fundidoDesdeNs) / static_cast<double>(r.fundidoNs), 0.0, 1.0);
        const double sube = std::sin(t * std::numbers::pi / 2), baja = std::cos(t * std::numbers::pi / 2);
        r.escena = r.escenaHacia > r.escenaDesde ? r.escenaDesde + (r.escenaHacia - r.escenaDesde) * sube
                                                 : r.escenaHacia + (r.escenaDesde - r.escenaHacia) * baja;
        if (t >= 1.0) r.escena = r.escenaHacia;
        g_object_set(r.pad, "volume", r.escena, nullptr);
    }
    // Lo que batoma tira (ver src/gst-plugins/ipc/entrega.cpp): lo que llega más adelantado
    // que lo que espera su cola y lo que llega cuando el mezclador ya pasó su hora. Se avisa,
    // a lo sumo cada 30 s por rama y por motivo.
    const auto toca = [ahora](std::uint64_t n, std::uint64_t avisados, std::int64_t cuando) {
        return n > avisados && (cuando == 0 || ahora - cuando > 30'000'000'000LL);
    };
    for (auto& [id, r] : ramas_) {
        if (!r.deToma) continue;
        guint64 adelantados = 0, tarde = 0;
        g_object_get(r.src, "adelantados", &adelantados, "tarde", &tarde, nullptr);
        r.adelantados = adelantados;
        r.tarde = tarde;
        if (toca(adelantados, r.adelantadosAvisados, r.avisoAdelantadoNs)) {
            registrar(Nivel::Aviso,
                      llenar(traducir("motor", "mezcla %1: lo de %2 llega más adelantado que lo que puede esperar (%3 bloques); no entra"),
                             {nombre_, id, std::to_string(adelantados - r.adelantadosAvisados)}));
            r.avisoAdelantadoNs = ahora;
            r.adelantadosAvisados = adelantados;
        }
        if (toca(tarde, r.tardeAvisados, r.avisoTardeNs)) {
            registrar(Nivel::Aviso, llenar(traducir("motor", "mezcla %1: lo de %2 llega tarde (%3 bloques); no entra"),
                                           {nombre_, id, std::to_string(tarde - r.tardeAvisados)}));
            r.avisoTardeNs = ahora;
            r.tardeAvisados = tarde;
        }
    }
    // Los medidores y los avisos del bus.
    GstBus* bus = gst_element_get_bus(pipeline_);
    while (GstMessage* m = gst_bus_pop(bus)) {
        switch (GST_MESSAGE_TYPE(m)) {
            case GST_MESSAGE_ELEMENT: {
                const GstStructure* s = gst_message_get_structure(m);
                if (s != nullptr && gst_structure_has_name(s, "ebur128-level")) {
                    double v = 0;
                    const auto lufs = [](double x) { return std::isfinite(x) ? std::max(x, -120.0) : -120.0; };
                    if (gst_structure_get_double(s, "momentary-loudness", &v)) loudness_["momentaneo"] = lufs(v);
                    if (gst_structure_get_double(s, "shortterm-loudness", &v)) loudness_["corto"] = lufs(v);
                    if (gst_structure_get_double(s, "global-loudness", &v)) loudness_["integrado"] = lufs(v);
                    if (gst_structure_get_double(s, "loudness-range", &v)) loudness_["lra"] = std::isfinite(v) ? v : 0.0;
                    const double tp = mayor(s, "true-peak"); // lineal
                    loudness_["true_peak_db"] = tp > 1e-6 ? 20.0 * std::log10(tp) : -120.0;
                } else if (s != nullptr && gst_structure_has_name(s, "level")) {
                    const std::string src = GST_OBJECT_NAME(GST_MESSAGE_SRC(m));
                    const double pico = mayor(s, "peak"), rms = mayor(s, "rms");
                    if (src == "nivel") {
                        picoDb_ = pico;
                        rmsDb_ = rms;
                        for (guint c = 0; c < 2; ++c) {
                            picoCanal_[c] = deCanal(s, "peak", c);
                            rmsCanal_[c] = deCanal(s, "rms", c);
                        }
                    } else {
                        for (auto& [id, r] : ramas_)
                            if (r.nivel != nullptr && GST_OBJECT_NAME(r.nivel) == src) {
                                r.picoDb = pico;
                                r.rmsDb = rms;
                            }
                    }
                }
                break;
            }
            case GST_MESSAGE_LATENCY: recalcularLatenciaAparte(pipeline_); break;
            case GST_MESSAGE_ERROR: {
                GError* e = nullptr;
                gst_message_parse_error(m, &e, nullptr);
                error_ = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error");
                registrar(Nivel::Error, llenar(traducir("motor", "mezcla %1 (%2): %3"),
                                               {nombre_, GST_OBJECT_NAME(GST_MESSAGE_SRC(m)), error_}));
                if (e != nullptr) g_error_free(e);
                break;
            }
            case GST_MESSAGE_WARNING: {
                GError* e = nullptr;
                gst_message_parse_warning(m, &e, nullptr);
                if (e != nullptr) {
                    registrar(Nivel::Info, llenar(traducir("motor", "mezcla %1 (aviso de %2): %3"),
                                                  {nombre_, GST_OBJECT_NAME(GST_MESSAGE_SRC(m)), ba::diag::utf8Valido(e->message)}));
                    g_error_free(e);
                }
                break;
            }
            default: break;
        }
        gst_message_unref(m);
    }
    gst_object_unref(bus);
}

std::int64_t Mezcla::latenciaSalidaNs() const {
    std::lock_guard<std::mutex> l(mu_);
    return std::max(salidaNs_, latenciaNs_);
}

void Mezcla::nivelMaestro(double pico[2], double rms[2]) const {
    std::lock_guard<std::mutex> l(mu_);
    for (int c = 0; c < 2; ++c) {
        pico[c] = picoCanal_[c];
        rms[c] = rmsCanal_[c];
    }
}

double Mezcla::picoDb() const {
    std::lock_guard<std::mutex> l(mu_);
    return picoDb_;
}

json Mezcla::estado() const {
    std::lock_guard<std::mutex> l(mu_);
    json e = json::object();
    for (const auto& [id, r] : ramas_)
        e[id] = {{"nivel", r.fader}, {"mute", r.mute}, {"escena", r.escena}, {"pico_db", r.picoDb}, {"rms_db", r.rmsDb},
                 {"adelantados", r.adelantados}, {"tarde", r.tarde}};
    json lim = nullptr;
    if (limitador_ != nullptr) {
        gboolean activo = TRUE, agc = FALSE;
        double techo = -1, red = 0, agcDb = 0;
        g_object_get(limitador_, "activo", &activo, "techo-db", &techo, "reduccion-db", &red, "agc", &agc, "agc-db", &agcDb,
                     nullptr);
        lim = {{"activo", static_cast<bool>(activo)}, {"techo_db", techo}, {"reduccion_db", red},
               {"agc", static_cast<bool>(agc)}, {"agc_db", agcDb}};
    }
    return {{"bus", nombre_},
            {"limitador", lim},
            {"loudness", loudness_},
            {"anda", pipeline_ != nullptr},
            {"error", error_},
            {"master", master_v_},
            {"latencia_ms", static_cast<double>(latenciaNs_) / 1e6},
            {"latencia_salida_ms", static_cast<double>(std::max(salidaNs_, latenciaNs_)) / 1e6},
            {"edad_salida", edadSalida_.json()},
            {"pico_db", picoDb_},
            {"rms_db", rmsDb_},
            {"entradas", e}};
}

GstElement* Mezcla::pipelineRef() const {
    std::lock_guard<std::mutex> l(mu_);
    return pipeline_ != nullptr ? GST_ELEMENT(gst_object_ref(pipeline_)) : nullptr;
}

} // namespace ba::motor
