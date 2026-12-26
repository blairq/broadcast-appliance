// ============================================================================
// src/motor/Composicion.cpp — ver Composicion.hpp
// ============================================================================
#include "Composicion.hpp"
#include "APedido.hpp"
#include "Fallas.hpp"
#include "GpuPerdida.hpp"
#include "Claves.hpp"
#include "diag/RitmoCuadros.hpp"
#include "diag/SondasCuadros.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include "Mezcla.hpp" // margenMezclaNs
#include "Reloj.hpp"
#include "TrazaPad.hpp"

#include <gst/base/gstaggregator.h>
#include <gst/base/gstbasesink.h>
#include <gst/video/video.h>

#include <algorithm>
#include <set>

#include "ajustes/Ajustes.hpp"
#include <cstdlib>
#include <atomic>
#include <cmath>
#include <memory>

namespace ba::motor {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
// SONDA: lo que muestra el compositor de cada capa (ver «lo que MUESTRA», más abajo).
void mostradoEnMezclador(GstElement* mx);
void mostradoEnPad(GstPad* pad, std::int64_t periodoUs);
json mostradoJson(GstPad* pad);
} // namespace

namespace {
std::int64_t ahoraNs() { return g_get_monotonic_time() * 1000; }

std::string nombreSeguro(const std::string& s) {
    std::string n = s;
    for (char& c : n)
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    return n;
}

} // namespace

// --- Sombra -----------------------------------------------------------------------------

int SombraCapa::margen() const {
    if (alfa <= 0) return 0;
    const double m = std::max(0.0, difuminado) + std::max(0.0, distancia) + std::max(0.0, tamano) + 2;
    return (static_cast<int>(std::ceil(m)) + 7) / 8 * 8;
}

SombraCapa SombraCapa::desdeJson(const nlohmann::json& j) {
    SombraCapa s;
    if (!j.is_object()) return s;
    s.alfa = std::clamp(j.value("alfa", 0.0), 0.0, 1.0);
    if (j.contains("color") && j["color"].is_number_unsigned()) {
        s.color = j["color"].get<std::uint32_t>();
    } else if (j.contains("color") && j["color"].is_string()) {
        // "#RRGGBB" o "#AARRGGBB"
        std::string h = j["color"].get<std::string>();
        if (!h.empty() && h[0] == '#') h.erase(0, 1);
        char* fin = nullptr;
        const unsigned long v = std::strtoul(h.c_str(), &fin, 16);
        if (fin != nullptr && *fin == '\0' && (h.size() == 6 || h.size() == 8))
            s.color = static_cast<std::uint32_t>(h.size() == 6 ? (0xFF000000UL | v) : v);
    }
    s.difuminado = std::clamp(j.value("difuminado", 20.0), 0.0, 500.0);
    s.distancia = std::clamp(j.value("distancia", 10.0), 0.0, 1000.0);
    s.angulo = j.value("angulo", 45.0);
    s.tamano = std::clamp(j.value("tamano", 0.0), -500.0, 500.0);
    s.borde = std::clamp(j.value("borde", 0.0), 0.0, 1000.0);
    s.radio = std::clamp(j.value("radio", 0.0), 0.0, 2000.0);
    return s;
}

nlohmann::json SombraCapa::aJson() const {
    return {{"alfa", alfa}, {"color", color}, {"difuminado", difuminado}, {"distancia", distancia},
            {"angulo", angulo}, {"tamano", tamano}, {"borde", borde}, {"radio", radio}};
}

// --- Escena ---------------------------------------------------------------------------

void Escena::asignarClaves() {
    // La rama de cada capa se guarda por su clave: dos iguales y una pisaba a la otra.
    std::set<std::string> usadas;
    for (auto& k : capas) {
        k.clave.clear();
        std::string cl = k.entrada;
        for (int n = 2; usadas.count(cl) > 0; ++n) cl = k.entrada + "#" + std::to_string(n);
        if (cl != k.entrada) k.clave = cl;
        usadas.insert(cl);
    }
}

Escena Escena::desdeJson(const nlohmann::json& j) {
    Escena e;
    e.nombre = j.value("nombre", std::string());
    for (const auto& c : j.value("capas", json::array())) {
        if (!c.is_object()) continue;
        Capa k;
        k.entrada = c.value("entrada", std::string());
        k.productor = c.value("productor", std::string());
        k.x = c.value("x", 0);
        k.y = c.value("y", 0);
        k.ancho = c.value("ancho", 0);
        k.alto = c.value("alto", 0);
        k.alfa = c.value("alfa", 1.0);
        k.orden = c.value("orden", 0);
        const json r = c.value("recorte", json::object());
        k.recIzq = r.value("izq", 0);
        k.recArr = r.value("arr", 0);
        k.recDer = r.value("der", 0);
        k.recAba = r.value("aba", 0);
        k.visible = c.value("visible", true);
        k.contener = c.value("contener", false);
        k.sombra = SombraCapa::desdeJson(c.value("sombra", json::object()));
        k.pad = c.value("pad", std::string());
        if (c.contains("propiedades_pad") && c["propiedades_pad"].is_object()) k.propiedadesPad = c["propiedades_pad"];
        // Animada por claves: {ms, x, y, ancho, alto, alfa, recorte, suave}, en orden de ms.
        if (c.contains("claves") && c["claves"].is_array()) {
            for (const auto& q : c["claves"]) {
                if (!q.is_object()) continue;
                ClaveCapa cl;
                cl.ms = q.value("ms", 0);
                cl.x = q.value("x", 0.0);
                cl.y = q.value("y", 0.0);
                cl.ancho = q.value("ancho", 0.0);
                cl.alto = q.value("alto", 0.0);
                cl.alfa = std::clamp(q.value("alfa", 1.0), 0.0, 1.0);
                const json rq = q.value("recorte", json::object());
                cl.recIzq = rq.value("izq", 0.0);
                cl.recArr = rq.value("arr", 0.0);
                cl.recDer = rq.value("der", 0.0);
                cl.recAba = rq.value("aba", 0.0);
                cl.suave = q.value("suave", true);
                k.claves.push_back(cl);
            }
            std::stable_sort(k.claves.begin(), k.claves.end(), [](const ClaveCapa& a, const ClaveCapa& b) { return a.ms < b.ms; });
            k.clavesDesdeNs = c.value("claves_desde_ns", std::int64_t{0});
        }
        if (!k.entrada.empty()) e.capas.push_back(k);
    }
    e.asignarClaves();
    const json l = j.value("lienzo", json::object());
    if (l.is_object()) {
        e.lienzoAncho = l.value("ancho", 0);
        e.lienzoAlto = l.value("alto", 0);
    }
    if (j.contains("filtros") && j["filtros"].is_array()) e.filtros = j["filtros"];
    if (j.contains("mezclador") && j["mezclador"].is_object()) e.mezclador = j["mezclador"];
    return e;
}

nlohmann::json Escena::aJson() const {
    nlohmann::json capas = nlohmann::json::array();
    for (const auto& c : this->capas) {
        capas.push_back({{"entrada", c.entrada},
                         {"x", c.x},
                         {"y", c.y},
                         {"ancho", c.ancho},
                         {"alto", c.alto},
                         {"alfa", c.alfa},
                         {"orden", c.orden},
                         {"recorte", {{"izq", c.recIzq}, {"arr", c.recArr}, {"der", c.recDer}, {"aba", c.recAba}}},
                         {"visible", c.visible},
                         {"contener", c.contener}});
        if (c.sombra.hace()) capas.back()["sombra"] = c.sombra.aJson();
        if (!c.productor.empty()) capas.back()["productor"] = c.productor; // desdeJson lo lee: ida y vuelta igual
        if (!c.pad.empty()) capas.back()["pad"] = c.pad;
        if (!c.propiedadesPad.empty()) capas.back()["propiedades_pad"] = c.propiedadesPad;
        if (!c.claves.empty()) {
            json cl = json::array();
            for (const ClaveCapa& q : c.claves)
                cl.push_back({{"ms", q.ms}, {"x", q.x}, {"y", q.y}, {"ancho", q.ancho}, {"alto", q.alto}, {"alfa", q.alfa},
                              {"recorte", {{"izq", q.recIzq}, {"arr", q.recArr}, {"der", q.recDer}, {"aba", q.recAba}}},
                              {"suave", q.suave}});
            capas.back()["claves"] = cl;
            capas.back()["claves_desde_ns"] = c.clavesDesdeNs;
        }
    }
    nlohmann::json out{{"nombre", nombre}, {"capas", capas}};
    if (lienzoAncho > 0 && lienzoAlto > 0) out["lienzo"] = {{"ancho", lienzoAncho}, {"alto", lienzoAlto}};
    if (!filtros.empty()) out["filtros"] = filtros;
    if (!mezclador.empty()) out["mezclador"] = mezclador;
    return out;
}

// --- Capas animadas por claves -------------------------------------------------------

Capa capaEn(const Capa& c, double ms) {
    if (c.claves.empty()) return c;
    // La misma cuenta que el recuadro de la vista previa del editor (Claves.hpp).
    const Tramo tr = tramoEn(c.claves, ms);
    const ClaveCapa& a = c.claves[tr.desde];
    const ClaveCapa& b = c.claves[tr.hasta];
    const auto px = [](double v) { return static_cast<int>(std::lround(v)); };
    Capa out = c;
    out.x = px(tr.en(a.x, b.x));
    out.y = px(tr.en(a.y, b.y));
    out.ancho = px(tr.en(a.ancho, b.ancho));
    out.alto = px(tr.en(a.alto, b.alto));
    // Un tamaño que se achica hasta nada no es «el del lienzo» (ancho 0): queda en 2.
    if ((a.ancho > 0 || b.ancho > 0) && out.ancho < 2) out.ancho = 2;
    if ((a.alto > 0 || b.alto > 0) && out.alto < 2) out.alto = 2;
    out.alfa = std::clamp(tr.en(a.alfa, b.alfa), 0.0, 1.0);
    out.recIzq = std::max(0, px(tr.en(a.recIzq, b.recIzq)));
    out.recArr = std::max(0, px(tr.en(a.recArr, b.recArr)));
    out.recDer = std::max(0, px(tr.en(a.recDer, b.recDer)));
    out.recAba = std::max(0, px(tr.en(a.recAba, b.recAba)));
    return out;
}

// --- Composición ---------------------------------------------------------------------

namespace {
// Lo que sale de una composición se entrega A SU HORA (sync=true en el intersink), no cuando el
// mezclador termina de armarlo. Un agregador en vivo espera al plazo de cada cuadro (su hora +
// la latencia del estudio) solo mientras le falta algo de alguna capa; apenas todas tienen
// datos, saca lo que pueda de una. Con una capa lenta (una imagen, un título o la grilla que
// publica 1-2 cuadros por segundo) eso pasaba una vez por segundo: al llegar su cuadro nuevo,
// salían 6 cuadros del programa juntos (los ~175 ms que las demás capas ya tenían) y después
// nada por 200 ms. Medido el 2026-11-06 (docs/local/vista-programa.md, agente VP): las vistas
// de la interfaz y el retorno al gateway (sync=false: muestran lo que llega cuando llega)
// saltaban así cada segundo. Con la espera en el intersink cada cuadro sale a su plazo, el
// mismo al que ya salía cuando el mezclador esperaba: no suma latencia.
// La espera es al PLAZO DEL MEZCLADOR que lo alimenta, no a la latencia del pipeline: esa suma
// lo que reserva el sink para sí (processing-deadline, 20 ms) y el cuadro de salida que un
// videoaggregator en vivo declara de más (su sub-latencia: informa su plazo + 1 cuadro). Medido:
// el mezclador saca cada cuadro a su hora + (latencia informada − 1 cuadro); con la del pipeline
// todo salía ~53 ms más tarde. Se corre el sink (ts-offset, negativo) para que espere justo
// hasta ahí; se rehace con cada recálculo de la latencia.
constexpr const char* kSaleASuHora = " sync=true";

/// El agregador de `mx` (él mismo, o el «mixer» de un bin como glvideomixer), con referencia.
GstElement* agregadorDe(GstElement* mx) {
    if (mx == nullptr) return nullptr;
    if (GST_IS_AGGREGATOR(mx)) return GST_ELEMENT(gst_object_ref(mx));
    GstElement* agg = nullptr;
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(mx), "mixer") != nullptr) g_object_get(mx, "mixer", &agg, nullptr);
    if (agg != nullptr && !GST_IS_AGGREGATOR(agg)) {
        gst_object_unref(agg);
        agg = nullptr;
    }
    return agg;
}

/// Los sinks de `sale` (el intersink: un bin con su appsink) esperan hasta el plazo de `mx`
/// (`cuadroNs`: la duración de un cuadro del lienzo). Devuelve {plazo, latencia del sink} en
/// ns (-1 si no se supo).
std::pair<std::int64_t, std::int64_t> alinearASuHora(GstElement* sale, GstElement* mx, std::int64_t cuadroNs) {
    std::pair<std::int64_t, std::int64_t> out{-1, -1};
    if (sale == nullptr || !GST_IS_BIN(sale)) return out;
    GstElement* agg = agregadorDe(mx);
    if (agg == nullptr) return out;
    const GstClockTime plazo = gst_aggregator_get_latency(GST_AGGREGATOR(agg));
    gst_object_unref(agg);
    if (!GST_CLOCK_TIME_IS_VALID(plazo)) return out;
    out.first = std::max<std::int64_t>(0, static_cast<std::int64_t>(plazo) - cuadroNs);
    GstIterator* it = gst_bin_iterate_sinks(GST_BIN(sale));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        if (auto* el = GST_ELEMENT(g_value_get_object(&v)); GST_IS_BASE_SINK(el)) {
            const GstClockTime lat = gst_base_sink_get_latency(GST_BASE_SINK(el));
            if (GST_CLOCK_TIME_IS_VALID(lat)) {
                out.second = static_cast<std::int64_t>(lat);
                gst_base_sink_set_ts_offset(GST_BASE_SINK(el), std::min<std::int64_t>(0, out.first - out.second));
            }
        }
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
    return out;
}
} // namespace

Composicion::Composicion(Reloj& reloj, const Lienzo& lienzo, std::string nombre, Opciones op)
    : reloj_(reloj), lienzo_(lienzo), nombre_(std::move(nombre)), gpu_((op.gpu && hayFabrica("glvideomixer")) || gpuVideo()),
      gl_(gpu_ && gpu() != Gpu::D3D12), esperarEntrada_(std::move(op.esperarEntrada)) {
    const std::string tam = "width=" + std::to_string(lienzo_.ancho) + ",height=" + std::to_string(lienzo_.alto) +
                            ",framerate=" + std::to_string(lienzo_.fpsN) + "/" + std::to_string(lienzo_.fpsD) +
                            ",pixel-aspect-ratio=1/1";
    // La grilla de cuadros de los mezcladores, alineada a la duración de un cuadro sobre la hora
    // del estudio (la misma para el de la escena y el del DSK). Con «first» cada uno la armaba
    // desde su primer buffer: la del DSK quedaba corrida un poco y, para cada cuadro, seguía
    // usando el anterior (que «todavía no terminó»): todo lo que salía llevaba la hora del
    // cuadro siguiente (33 ms) y el video quedaba un cuadro atrás del audio en las salidas.
    const GstClockTime cuadro = gst_util_uint64_scale(GST_SECOND, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                      static_cast<guint64>(std::max(1, lienzo_.fpsN)));
    // Un poco ADELANTE (100 ms, al próximo cuadro de la grilla): la hora de ahora ya quedó atrás
    // cuando el pipeline termina de arrancar (con la máquina cargada, bastante), y un mezclador
    // que empieza atrasado saca cuadros vencidos para ponerse al día que lo de después tira. La
    // grilla sigue en múltiplos del cuadro desde el cero del estudio: todas quedan alineadas.
    const GstClockTime ahora = reloj_.ahora();
    const GstClockTime inicio = GST_CLOCK_TIME_IS_VALID(ahora) && cuadro > 0 ? ((ahora + 100 * GST_MSECOND) / cuadro + 1) * cuadro : 0;
    const std::string comun = "force-live=true start-time-selection=set start-time=" + std::to_string(inicio) + " background=black ";
    // En GPU todo queda en la GPU (GLMemory o D3D12Memory): lo que sale es una
    // textura (el que consume la baja si hace falta, chica o en NV12: docs/desarrollo/MAPA-GPU-CPU.md).
    const std::string salida = gl_    ? "video/x-raw(memory:GLMemory),format=RGBA," + tam
                               : gpu_ ? "video/x-raw(memory:D3D12Memory),format=RGBA," + tam
                                      : capsColorDelLienzo(lienzo_) + "," + tam;
    const std::string mezclador = gl_ ? "glvideomixer" : gpu_ ? "d3d12compositor" : "compositor";
    const std::string desc = gpu_ ? mezclador + " name=mx " + comun + "! " + salida
                                  : "compositor name=mx " + comun + "! video/x-raw," + tam + " ! videoconvert ! " + salida;
    std::string completo;
    const std::vector<Filtro> filtros = op.dsk ? std::vector<Filtro>{} : leerFiltros(op.filtros);
    // Otro mezclador (la «Mezcla de GStreamer»): un módulo cualquiera de varias entradas.
    const std::vector<Filtro> otro =
        op.dsk || !op.mezclador.is_object() ? std::vector<Filtro>{}
                                            : leerFiltros(json::array({json{{"id", "mx"},
                                                                            {"elemento", op.mezclador.value("elemento", std::string())},
                                                                            {"propiedades", op.mezclador.value("propiedades", json::object())}}}));
    libre_ = !otro.empty();
    if (libre_) {
        const std::string el = otro[0].elemento;
        firmaMezclador_ = firmaDe(otro, {}, false);
        // Lo de los agregadores (compositor, glvideomixer, glmosaic…), si lo tiene: en vivo
        // sin entradas y en la grilla de cuadros del estudio. smpte o shapewipe no.
        std::string props;
        if (tienePropiedad(el, "force-live")) props += " force-live=true";
        if (tienePropiedad(el, "start-time-selection") && tienePropiedad(el, "start-time"))
            props += " start-time-selection=set start-time=" + std::to_string(inicio);
        if (tienePropiedad(el, "background")) props += " background=black";
        propLatencia_ = tienePropiedad(el, "min-upstream-latency") ? "min-upstream-latency" : tienePropiedad(el, "latency") ? "latency" : "";
        agregador_ = !propLatencia_.empty() || tienePropiedad(el, "start-time");
        // Lo que sale, de vuelta a la memoria del motor y al tamaño del lienzo (sin
        // cadencia: la da el módulo, que sigue a sus entradas).
        const std::string tamLibre = "width=" + std::to_string(lienzo_.ancho) + ",height=" + std::to_string(lienzo_.alto) +
                                     ",pixel-aspect-ratio=1/1";
        const bool enPlaca = !memoriaDelMotor().empty();
        const std::string vuelta = bajarDe(memoriaDeTrabajo(el, GST_PAD_SRC)) +
                                   (enPlaca ? llevarA(memoriaDelMotor(), lienzo_.ancho, lienzo_.alto)
                                            : "videoconvert ! videoscale ! " + capsColorDelLienzo(lienzo_) + "," + tamLibre);
        firmaFiltros_ = firmaDe(filtros, {}, false);
        const std::string cadena = cadenaDe(filtros, "videoconvert", "ba_c_", avisosFiltros_, enPlaca);
        for (const auto& a : avisosFiltros_) registrar(Nivel::Aviso, llenar(traducir("motor", "composición %1: %2"), {nombre_, a}));
        // Un agregador saca cuadros a su ritmo: sin cadencia pedida, en vivo salía a las
        // apuradas (horas cada vez más atrás). La del lienzo, en la memoria que sea.
        const std::string ritmo = agregador_ ? "capsfilter caps=" + entreComillas("video/x-raw(ANY),framerate=" + std::to_string(lienzo_.fpsN) +
                                                                               "/" + std::to_string(lienzo_.fpsD)) + " ! "
                                             : std::string();
        completo = el + " name=mx" + props + " ! " + ritmo + vuelta + " ! " + cadena + "intersink name=sale producer-name=" +
                   entreComillas(productor()) + (agregador_ ? kSaleASuHora : " sync=false");
        registrar(Nivel::Info, llenar(traducir("motor", "composición %1: con el módulo «%2»: %3"), {nombre_, el, completo}));
    } else if (op.dsk) {
        // Dos etapas: la escena (limpia) por un tee, y el DSK encima en otro mezclador.
        completo = desc + " ! tee name=t t. ! queue ! intersink name=limpio producer-name=" + entreComillas(productorLimpio()) +
                   kSaleASuHora + " t. ! queue ! dsk.sink_0 " + mezclador + " name=dsk " + comun + "! " +
                   (gpu_ ? salida : "video/x-raw," + tam + " ! videoconvert ! " + salida) +
                   " ! intersink name=sale producer-name=" + entreComillas(productor()) + kSaleASuHora;
    } else {
        // Los filtros de después del mezclador (la Vista 360 de la Cámara 360): en la
        // GPU, su par (ba360gl, ba360d3d12) sobre lo que sale del mezclador, sin bajarlo.
        firmaFiltros_ = firmaDe(filtros, {}, false);
        const std::string cadena = cadenaDe(filtros, "videoconvert", "ba_c_", avisosFiltros_, gpu_);
        for (const auto& a : avisosFiltros_) registrar(Nivel::Aviso, llenar(traducir("motor", "composición %1: %2"), {nombre_, a}));
        completo = desc + " ! " + cadena + "intersink name=sale producer-name=" + entreComillas(productor()) + kSaleASuHora;
    }
    GError* e = nullptr;
    asegurarCadena(completo);
    pipeline_ = gst_parse_launch(completo.c_str(), &e);
    if (e != nullptr) {
        error_ = ba::diag::utf8Valido(e->message);
        g_error_free(e);
        if (pipeline_ != nullptr) gst_object_unref(pipeline_);
        pipeline_ = nullptr;
        registrar(Nivel::Error, llenar(traducir("motor", "composición %1: %2"), {nombre_, error_}));
        return;
    }
    // Las propiedades de los filtros de después del mezclador (la cadena solo los nombra).
    if (!filtros.empty()) ponerEnVivo(pipeline_, filtros, "ba_c_");
    // Las del otro mezclador (el elemento se llama «mx»).
    if (libre_) ponerEnVivo(pipeline_, otro, "");
    mezclador_ = gst_bin_get_by_name(GST_BIN(pipeline_), "mx");
    dskMx_ = gst_bin_get_by_name(GST_BIN(pipeline_), "dsk");
    cuadroNs_ = static_cast<std::int64_t>(cuadro);
    if (!libre_ && mezclador_ != nullptr) // con otro mezclador no hay transiciones
        if (GstPad* p = gst_element_get_static_pad(mezclador_, "src")) {
            gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_BUFFER, &Composicion::alSalirCuadro, this, nullptr);
            gst_object_unref(p);
        }
    if (agregador_) mostradoEnMezclador(mezclador_); // SONDA: lo que muestra de cada capa
    // SONDA: cuándo sale cada cuadro del mezclador y cuándo llega al intersink (tramos con su hora).
    BA_SONDA(if (mezclador_ != nullptr) if (GstPad* p = gst_element_get_static_pad(mezclador_, "src")) {
        trazarPad(p, "comp:" + nombre_ + ":mx");
        gst_object_unref(p);
    } if (GstElement* sale = gst_bin_get_by_name(GST_BIN(pipeline_), "sale")) {
        if (GstPad* p = gst_element_get_static_pad(sale, "sink")) {
            trazarPad(p, "comp:" + nombre_ + ":sale");
            gst_object_unref(p);
        }
        gst_object_unref(sale);
    })
    // smpte numera sus cuadros desde 0 (no mira la hora de lo que entra): para los que lo
    // consumen, todo llegaba tarde (33 s después de arrancar el estudio). Lo que sale lleva
    // la hora de lo que entró (ver crearRamaLibre). Los agregadores ya la respetan.
    if (libre_ && !agregador_ && mezclador_ != nullptr)
        if (GstPad* p = gst_element_get_static_pad(mezclador_, "src")) {
            gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_BUFFER, &Composicion::ponerHora, this, nullptr);
            gst_object_unref(p);
        }
    // BA_MEDIR_VISTAS=1: cuántos cuadros salen del mezclador (y del DSK) y su
    // hueco más largo, en horas del pipeline y del reloj de pared, cada 2 s.
    if (const char* m = std::getenv("BA_MEDIR_VISTAS"); m != nullptr && std::string(m) == "1")
        for (GstElement* el : {mezclador_, dskMx_}) {
            if (el == nullptr) continue;
            struct Medida {
                std::string nombre;
                std::int64_t desde = 0, ultimo = 0, hueco = 0, ultimoPts = -1, huecoPts = 0;
                int n = 0;
            };
            auto* md = new Medida{nombre_ + (el == dskMx_ ? ":dsk" : ":mx")};
            GstPad* pad = gst_element_get_static_pad(el, "src");
            gst_pad_add_probe(
                pad, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad*, GstPadProbeInfo* info, gpointer d) -> GstPadProbeReturn {
                    auto* md = static_cast<Medida*>(d);
                    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
                    const std::int64_t ahora = g_get_monotonic_time();
                    if (md->desde == 0) md->desde = ahora;
                    if (md->ultimo) md->hueco = std::max(md->hueco, ahora - md->ultimo);
                    md->ultimo = ahora;
                    if (GST_BUFFER_PTS_IS_VALID(b)) {
                        const auto pts = static_cast<std::int64_t>(GST_BUFFER_PTS(b));
                        if (md->ultimoPts >= 0) md->huecoPts = std::max(md->huecoPts, pts - md->ultimoPts);
                        md->ultimoPts = pts;
                    }
                    ++md->n;
                    if (ahora - md->desde >= 2'000'000) {
                        registrar(Nivel::Info,
                                  llenar(traducir("motor", "mezcla %1: %2 cuadros/s, hueco %3 ms (pts %4 ms)"),
                                         {md->nombre, std::to_string(static_cast<int>(md->n * 1e6 / (ahora - md->desde) + 0.5)),
                                          std::to_string(md->hueco / 1000), std::to_string(md->huecoPts / 1000000)}));
                        md->desde = ahora;
                        md->n = 0;
                        md->hueco = md->huecoPts = 0;
                    }
                    return GST_PAD_PROBE_OK;
                },
                md, [](gpointer d) { delete static_cast<Medida*>(d); });
            gst_object_unref(pad);
        }
    reloj_.adoptar(pipeline_);
    aplicarLatencia();
    // La edad de lo que sale (lo que pasa de verdad, no la latencia fijada).
    if (GstElement* sale = gst_bin_get_by_name(GST_BIN(pipeline_), "sale")) {
        edadSalida_.ponerEnEntrada(sale, reloj_);
        gst_object_unref(sale);
    }
    if (gst_element_set_state(pipeline_, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        error_ = traducir("motor", "el compositor no arrancó");
        registrar(Nivel::Error, llenar(traducir("motor", "composición %1: %2"), {nombre_, error_}));
    }
}

Composicion::~Composicion() {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr) return;
    edadSalida_.sacar();
    gst_element_set_state(pipeline_, GST_STATE_NULL);
    {
        const std::lock_guard<std::mutex> lc(corte_.mu);
        corte_.olvidar();
    }
    for (auto* m : {&ramas_, &dsk_}) {
        for (auto& [k, r] : *m) {
            if (r->pad != nullptr) {
                if (r->padPedido) gst_element_release_request_pad(r->mx, r->pad);
                gst_object_unref(r->pad);
            }
            delete r;
        }
        m->clear();
    }
    soltarAncla();
    if (dskMx_ != nullptr) gst_object_unref(dskMx_);
    gst_object_unref(mezclador_);
    gst_object_unref(pipeline_);
}

void Composicion::aplicarLatencia() {
    // La latencia del estudio + el margen del VIDEO (5 ms de fábrica, video.margenComposicionMs):
    // el temblor de cada entrada ya va en lo que pide (Entrada: p90 + lo que tiembla), así que no
    // hace falta el colchón de 30 ms del audio. La estabilidad la da el Reloj (cambia poco y a
    // propósito): acá se la sigue siempre (antes, una baja de menos de 60 ms no se aplicaba).
    const std::int64_t l = reloj_.latencia() + ajustes::msANs("video.margenComposicionMs", 5);
    if (l == latenciaNs_) return;
    latenciaNs_ = l;
    // El plazo de cada capa: lo que espera el mezclador + un cuadro (lo que llega más viejo, tarde).
    const std::int64_t plazo = l + static_cast<std::int64_t>(gst_util_uint64_scale(GST_SECOND, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                                                       static_cast<guint64>(std::max(1, lienzo_.fpsN))));
    for (auto& [k, r] : ramas_) r->llega.ponerPlazo(plazo);
    // Todo en otro hilo (ver recalcularLatenciaAparte): esto corre en el bucle del motor.
    // (Otro mezclador que no es un agregador, como smpte, no tiene dónde ponerla.)
    recalcularLatenciaAparte(
        pipeline_,
        [mx = refCompartida(mezclador_), dsk = refCompartida(dskMx_), l, prop = propLatencia_]() {
            if (!prop.empty()) g_object_set(mx.get(), prop.c_str(), static_cast<guint64>(l), nullptr);
            if (dsk) g_object_set(dsk.get(), "min-upstream-latency", static_cast<guint64>(l), nullptr);
        },
        alinearSalidas());
}

std::function<void()> Composicion::alinearSalidas() const {
    GstElement* sale = pipeline_ != nullptr ? gst_bin_get_by_name(GST_BIN(pipeline_), "sale") : nullptr;
    GstElement* limpio = pipeline_ != nullptr ? gst_bin_get_by_name(GST_BIN(pipeline_), "limpio") : nullptr;
    auto r = [sale = refCompartida(sale), limpio = refCompartida(limpio), mx = refCompartida(mezclador_), dsk = refCompartida(dskMx_),
              nombre = nombre_, antes = std::make_shared<std::int64_t>(-1),
              cuadro = static_cast<std::int64_t>(gst_util_uint64_scale(GST_SECOND, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                                       static_cast<guint64>(std::max(1, lienzo_.fpsN))))]() {
        // Con DSK, lo de afuera sale del segundo mezclador y lo limpio del primero.
        const auto [plazo, lat] = alinearASuHora(GST_ELEMENT(sale.get()), GST_ELEMENT(dsk ? dsk.get() : mx.get()), cuadro);
        if (limpio) alinearASuHora(GST_ELEMENT(limpio.get()), GST_ELEMENT(mx.get()), cuadro);
        if (plazo >= 0 && lat >= 0 && plazo != *antes) {
            *antes = plazo;
            registrar(Nivel::Info, llenar(traducir("motor", "composición %1: sale a su hora (plazo del mezclador %2 ms, latencia del pipeline %3 ms)"),
                                          {nombre, std::to_string(plazo / 1'000'000), std::to_string(lat / 1'000'000)}));
        }
    };
    if (sale != nullptr) gst_object_unref(sale);
    if (limpio != nullptr) gst_object_unref(limpio);
    return r;
}

// --- SONDA: lo que MUESTRA el compositor de cada capa ---------------------------------
//
// Solo con BA_SONDAS_CUADROS (diag/SondasCuadros.hpp). En cada cuadro que sale, el agregador
// avisa qué muestra de cada pad eligió (samples-selected, con emit-signals): si es la misma
// del cuadro anterior, la capa se repitió; si es otra, es un cuadro nuevo en pantalla y su
// intervalo (en la hora de lo que sale) es lo que ve el público. Lo que llegó al pad y nunca se
// mostró es lo que tiró el compositor (llegó tarde o lo pisó uno más nuevo en el mismo tic).
namespace {

struct Mostrado {
    explicit Mostrado(std::int64_t p) : periodoUs(p) {}
    const std::int64_t periodoUs;                              ///< el de los cuadros del lienzo
    std::atomic<GstClockTime> ultimoPts{GST_CLOCK_TIME_NONE}; ///< la hora del cuadro que mostró por última vez
    ba::diag::RitmoCuadros nuevos;                             ///< en µs de la hora de salida (los últimos 128)
    std::atomic<std::uint64_t> nNuevos{0}, nRepetidos{0}, nLlegan{0};
    /// Desde que se armó (para restar dos lecturas): huecos (> 1,5 cuadros sin uno nuevo),
    /// congelados (≥ 100 ms) y el más largo.
    std::atomic<std::int64_t> ultimoNuevoUs{0}, maxUs{0};
    std::atomic<std::uint64_t> nHuecos{0}, nCongelados{0};
};

GQuark quarkMostrado() {
    static const GQuark q = g_quark_from_static_string("ba-mostrado");
    return q;
}

Mostrado* mostradoDe(GstPad* pad) {
    auto* p = pad != nullptr ? static_cast<std::shared_ptr<Mostrado>*>(g_object_get_qdata(G_OBJECT(pad), quarkMostrado())) : nullptr;
    return p != nullptr ? p->get() : nullptr;
}

GstPadProbeReturn contarLlegada(GstPad* pad, GstPadProbeInfo*, gpointer) {
    if (Mostrado* m = mostradoDe(pad)) m->nLlegan.fetch_add(1, std::memory_order_relaxed);
    return GST_PAD_PROBE_OK;
}

/// El pad del agregador al que lleva `pad`: él mismo, o (glvideomixer es un bin: su pad es un
/// fantasma que pasa por la subida y la conversión de GL) el que se encuentra siguiendo la cadena.
GstPad* padDelAgregador(GstPad* pad) {
    if (pad == nullptr) return nullptr;
    if (GST_IS_AGGREGATOR_PAD(pad)) return GST_PAD(gst_object_ref(pad));
    if (!GST_IS_GHOST_PAD(pad)) return nullptr;
    GstPad* p = gst_ghost_pad_get_target(GST_GHOST_PAD(pad));
    for (int salto = 0; p != nullptr && salto < 8; ++salto) {
        if (GST_IS_AGGREGATOR_PAD(p)) return p;
        GstElement* el = gst_pad_get_parent_element(p);
        gst_object_unref(p);
        p = nullptr;
        if (el == nullptr) break;
        if (GstPad* sale = gst_element_get_static_pad(el, "src")) {
            p = gst_pad_get_peer(sale);
            gst_object_unref(sale);
        }
        gst_object_unref(el);
    }
    if (p != nullptr) gst_object_unref(p);
    return nullptr;
}

void mostradoEnPad(GstPad* fuera, std::int64_t periodoUs) {
    if constexpr (!ba::diag::kSondasCuadros) return;
    GstPad* pad = padDelAgregador(fuera);
    if (pad == nullptr) return;
    // La misma medida en los dos pads (el del agregador, donde se mide, y el de afuera, donde
    // la lee estado()): cada uno con su referencia, se va con el último.
    const auto m = std::make_shared<Mostrado>(periodoUs);
    const auto poner = [&m](GstPad* p) {
        g_object_set_qdata_full(G_OBJECT(p), quarkMostrado(), new std::shared_ptr<Mostrado>(m),
                                [](gpointer x) { delete static_cast<std::shared_ptr<Mostrado>*>(x); });
    };
    poner(pad);
    if (fuera != pad) poner(fuera);
    gst_pad_add_probe(pad, GST_PAD_PROBE_TYPE_BUFFER, &contarLlegada, nullptr, nullptr);
    gst_object_unref(pad);
}

void muestrasElegidas(GstAggregator* agg, GstSegment*, GstClockTime pts, GstClockTime, GstClockTime, GstStructure*, gpointer) {
    if (!GST_CLOCK_TIME_IS_VALID(pts)) return;
    GstIterator* it = gst_element_iterate_sink_pads(GST_ELEMENT(agg));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* pad = GST_AGGREGATOR_PAD(g_value_get_object(&v));
        if (Mostrado* m = mostradoDe(GST_PAD(pad)))
            if (GstSample* s = gst_aggregator_peek_next_sample(agg, pad)) {
                GstBuffer* b = gst_sample_get_buffer(s);
                const GstClockTime t = b != nullptr ? GST_BUFFER_PTS(b) : GST_CLOCK_TIME_NONE;
                if (GST_CLOCK_TIME_IS_VALID(t)) {
                    if (m->ultimoPts.exchange(t, std::memory_order_relaxed) == t) {
                        m->nRepetidos.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        m->nNuevos.fetch_add(1, std::memory_order_relaxed);
                        const std::int64_t us = static_cast<std::int64_t>(pts / 1000);
                        m->nuevos.cuadro(us);
                        const std::int64_t antes = m->ultimoNuevoUs.exchange(us, std::memory_order_relaxed);
                        if (antes > 0 && us > antes) {
                            const std::int64_t d = us - antes;
                            if (d > m->periodoUs * 3 / 2) m->nHuecos.fetch_add(1, std::memory_order_relaxed);
                            if (d >= 100'000) m->nCongelados.fetch_add(1, std::memory_order_relaxed);
                            if (d < 5'000'000 && d > m->maxUs.load(std::memory_order_relaxed)) m->maxUs.store(d, std::memory_order_relaxed);
                        }
                    }
                }
                gst_sample_unref(s);
            }
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
}

void mostradoEnMezclador(GstElement* mx) {
    if constexpr (!ba::diag::kSondasCuadros) return;
    if (mx == nullptr) return;
    // glvideomixer es un bin: el agregador es su «mixer».
    GstElement* agg = agregadorDe(mx);
    if (agg == nullptr) return;
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(agg), "emit-signals") != nullptr) {
        g_object_set(agg, "emit-signals", TRUE, nullptr);
        g_signal_connect(agg, "samples-selected", G_CALLBACK(&muestrasElegidas), nullptr);
    }
    gst_object_unref(agg);
}

/// De los últimos 128: {cps, p50_ms, p95_ms, max_ms, huecos (> 1,5 cuadros del lienzo), n};
/// desde que se armó: nuevos, repetidos, llegan, no_mostrados, huecos_total, congelados_total
/// (≥ 100 ms sin un cuadro nuevo), max_total_ms. null sin la sonda.
json mostradoJson(GstPad* pad) {
    if constexpr (!ba::diag::kSondasCuadros) return json();
    Mostrado* m = mostradoDe(pad);
    if (m == nullptr) return json();
    const auto z = m->nuevos.resumen(m->periodoUs);
    const auto r1 = [](double x) { return std::round(x * 10) / 10; };
    const std::uint64_t nuevos = m->nNuevos.load(), llegan = m->nLlegan.load();
    return json{{"cps", r1(z.cps)},          {"p50_ms", r1(z.p50Ms)}, {"p95_ms", r1(z.p95Ms)},
                {"max_ms", r1(z.maxMs)},     {"huecos", z.huecos},    {"n", z.n},
                {"nuevos", nuevos},          {"repetidos", m->nRepetidos.load()}, {"llegan", llegan},
                {"no_mostrados", llegan > nuevos ? llegan - nuevos : 0},
                {"huecos_total", m->nHuecos.load()}, {"congelados_total", m->nCongelados.load()},
                {"max_total_ms", r1(static_cast<double>(m->maxUs.load()) / 1000.0)}};
}

} // namespace

GstPadProbeReturn Composicion::alPrimerCuadro(GstPad*, GstPadProbeInfo* info, gpointer d) {
    auto* r = static_cast<Rama*>(d);
    if (GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info); b != nullptr && GST_BUFFER_PTS_IS_VALID(b))
        r->primeroNs = static_cast<std::int64_t>(GST_BUFFER_PTS(b));
    r->listo = true;
    return GST_PAD_PROBE_REMOVE;
}

void Composicion::ponerPropiedadesPad(GstPad* pad, const json& props) {
    if (pad == nullptr || !props.is_object()) return;
    for (auto it = props.begin(); it != props.end(); ++it) {
        GParamSpec* ps = g_object_class_find_property(G_OBJECT_GET_CLASS(pad), it.key().c_str());
        if (ps == nullptr || (ps->flags & G_PARAM_WRITABLE) == 0) continue;
        const std::string v = comoTexto(it.value());
        if (!v.empty() || it.value().is_string()) gst_util_set_object_arg(G_OBJECT(pad), it.key().c_str(), v.c_str());
    }
}

GstPadProbeReturn Composicion::anotarHora(GstPad*, GstPadProbeInfo* info, gpointer d) {
    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
    if (b != nullptr && GST_BUFFER_PTS_IS_VALID(b)) static_cast<Composicion*>(d)->ptsEntrada_ = static_cast<std::int64_t>(GST_BUFFER_PTS(b));
    return GST_PAD_PROBE_OK;
}

GstPadProbeReturn Composicion::ponerHora(GstPad*, GstPadProbeInfo* info, gpointer d) {
    const std::int64_t pts = static_cast<Composicion*>(d)->ptsEntrada_.load();
    if (pts < 0) return GST_PAD_PROBE_OK;
    // Sin copiar la imagen: el buffer escribible comparte la memoria (solo cambia la hora).
    GstBuffer* b = gst_buffer_make_writable(GST_PAD_PROBE_INFO_BUFFER(info));
    GST_PAD_PROBE_INFO_DATA(info) = b;
    GST_BUFFER_PTS(b) = static_cast<GstClockTime>(pts);
    GST_BUFFER_DTS(b) = GST_CLOCK_TIME_NONE;
    return GST_PAD_PROBE_OK;
}

Composicion::Rama* Composicion::crearRamaLibre(const Capa& c, int gen) {
    const std::string n = nombreSeguro(std::to_string(gen) + "_" + c.claveCapa()) + "_" + std::to_string(++serieRamas_);
    // EL PAD primero: de él depende el puente (si ubica la imagen o hay que llevarla al
    // tamaño del lienzo). Fijo («sink1», «video_sink») o a pedido («sink_2», o uno nuevo).
    GstPad* pad = c.pad.empty() ? nullptr : gst_element_get_static_pad(mezclador_, c.pad.c_str());
    bool pedido = false;
    if (pad == nullptr) {
        pad = gst_element_request_pad_simple(mezclador_, c.pad.empty() ? "sink_%u" : c.pad.c_str());
        pedido = pad != nullptr;
    }
    if (pad != nullptr && pad == ancla_) {
        // La capa pide justo el pad del ancla (por su nombre): pasa a ser suyo, a pedido.
        gst_object_unref(ancla_);
        ancla_ = nullptr;
        pedido = true;
    }
    const auto fallar = [&](const std::string& e) -> Rama* {
        error_ = e;
        registrar(Nivel::Error, llenar(traducir("motor", "composición %1: %2"), {nombre_, error_}));
        if (pad != nullptr) {
            if (pedido) gst_element_release_request_pad(mezclador_, pad);
            gst_object_unref(pad);
        }
        return nullptr;
    };
    if (pad == nullptr)
        return fallar(llenar(traducir("motor", "el mezclador no tiene el puerto «%1»"),
                             {c.pad.empty() ? std::string("sink_%u") : c.pad}));
    if (gst_pad_is_linked(pad)) return fallar(llenar(traducir("motor", "el puerto «%1» ya tiene una entrada"), {c.pad}));
    // Un pad que no ubica la imagen (smpte, shapewipe: las dos del mismo tamaño): al del lienzo.
    const bool ubica = g_object_class_find_property(G_OBJECT_GET_CLASS(pad), "width") != nullptr;
    GstElementFactory* fab = gst_element_get_factory(mezclador_);
    const std::string memoria = fab != nullptr ? memoriaDeTrabajo(GST_OBJECT_NAME(fab)) : std::string();
    // Uno que toma las dos (la del motor y la de sistema: glvideomixer, d3d12compositor)
    // sube solo lo que haga falta en cada pad: nada en el medio. Si no, a su memoria.
    const bool tomaTodo = fab != nullptr && !memoria.empty() && memoria == memoriaDelMotor() &&
                          aceptaMemoria(GST_OBJECT_NAME(fab), "SystemMemory");
    std::string desc = tomaTodo && ubica ? std::string("identity") : llevarA(memoria, ubica ? 0 : lienzo_.ancho, ubica ? 0 : lienzo_.alto);
    // Un pad que pide una IMAGEN FIJA (framerate=0/1: la máscara de shapewipe) recibe la
    // entrada igual, cuadro a cuadro, dicha como imagen fija: cada cuadro nuevo la reemplaza.
    // Antes, el formato que pide (GRAY8…): capssetter deja pasar cualquier cosa hacia arriba.
    if (GstCaps* t = gst_pad_get_pad_template_caps(pad)) {
        gint n = -1, d = -1;
        if (gst_caps_get_size(t) > 0 && gst_structure_get_fraction(gst_caps_get_structure(t, 0), "framerate", &n, &d) && n == 0 &&
            hayFabrica("capssetter")) {
            GstCaps* sin = gst_caps_copy(t);
            for (guint i = 0; i < gst_caps_get_size(sin); ++i) gst_structure_remove_field(gst_caps_get_structure(sin, i), "framerate");
            gchar* txt = gst_caps_to_string(sin);
            desc += " ! capsfilter caps=" + entreComillas(txt != nullptr ? txt : "video/x-raw") + " ! capssetter caps=" +
                    entreComillas("video/x-raw,framerate=0/1");
            g_free(txt);
            gst_caps_unref(sin);
        }
        gst_caps_unref(t);
    }
    GError* e = nullptr;
    GstElement* puente = gst_parse_bin_from_description(desc.c_str(), TRUE, &e);
    if (e != nullptr) {
        const std::string m = ba::diag::utf8Valido(e->message);
        g_error_free(e);
        if (puente != nullptr) gst_object_unref(puente);
        return fallar(llenar(traducir("motor", "no se pudo armar «%1»: %2"), {desc, m}));
    }
    GstElement* src = gst_element_factory_make("intersrc", ("src_" + n).c_str());
    if (src == nullptr || puente == nullptr) {
        if (src != nullptr) gst_object_unref(src);
        if (puente != nullptr) gst_object_unref(puente);
        return fallar(llenar(traducir("motor", "falta %1"), {"intersrc"}));
    }
    gst_object_set_name(GST_OBJECT(puente), ("puente_" + n).c_str());
    auto* r = new Rama();
    r->entrada = c.entrada;
    r->clave = c.claveCapa();
    r->productor = c.productor.empty() ? c.entrada + ":video" : c.productor;
    r->generacion = gen;
    r->src = src;
    r->puente = puente;
    r->mx = mezclador_;
    r->pad = pad;
    r->padPedido = pedido;
    // Como las ramas de siempre: sin demora propia, lo viejo se tira (ver crearRama).
    g_object_set(r->src, "producer-name", r->productor.c_str(), "max-buffers", static_cast<guint64>(3), "max-time",
                 static_cast<guint64>(0), nullptr);
    if (GstPad* p = gst_element_get_static_pad(r->src, "src")) {
        r->llega.ponerPlazo(latenciaNs_ > 0 ? latenciaNs_ + static_cast<std::int64_t>(gst_util_uint64_scale(
                                                                      GST_SECOND, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                                      static_cast<guint64>(std::max(1, lienzo_.fpsN))))
                                              : 0);
        r->llega.poner(p, reloj_);
        gst_object_unref(p);
    }
    gst_bin_add_many(GST_BIN(pipeline_), r->src, r->puente, nullptr);
    enlazarSinConsultar({r->src, r->puente});
    if (!agregador_) gst_pad_add_probe(r->pad, GST_PAD_PROBE_TYPE_BUFFER, &Composicion::anotarHora, this, nullptr);
    if (GstPad* sale = gst_element_get_static_pad(r->puente, "src")) {
        gst_pad_link_full(sale, r->pad, GST_PAD_LINK_CHECK_NOTHING); // sin consultar caps (ver enlazarSinConsultar)
        gst_pad_add_probe(sale, GST_PAD_PROBE_TYPE_BUFFER, &Composicion::alPrimerCuadro, r, nullptr);
        gst_object_unref(sale);
    }
    gst_element_sync_state_with_parent(r->puente);
    gst_element_sync_state_with_parent(r->src);
    ramas_[std::to_string(gen) + "/" + c.claveCapa()] = r;
    soltarAncla(); // ya tiene otro pad
    return r;
}

Composicion::Rama* Composicion::crearRama(const Capa& c, int gen, GstElement* mx) {
    if (libre_ && mx == nullptr) return crearRamaLibre(c, gen);
    if (mx == nullptr) mx = mezclador_;
    const std::int64_t t0 = g_get_monotonic_time(); // si tarda, cuánto en crear y cuánto en arrancar
    // Único en el pipeline: limpio, «Cam 1» y «Cam-1» (o «Cámara» y «Cámera») quedaban iguales.
    const std::string n = nombreSeguro(std::to_string(gen) + "_" + c.claveCapa()) + "_" + std::to_string(++serieRamas_);
    auto* r = new Rama();
    r->entrada = c.entrada;
    r->clave = c.claveCapa();
    r->productor = c.productor.empty() ? c.entrada + ":video" : c.productor;
    r->generacion = gen;
    r->src = gst_element_factory_make("intersrc", ("src_" + n).c_str());
    r->recorte = gst_element_factory_make(gl_ ? "gltransformation" : gpu_ ? "d3d12convert" : "videocrop", ("rec_" + n).c_str());
    if (gpu_ && !gl_) {
        // D3D12: una sonda marca la ventana en cada cuadro (meta de recorte, sin cambiar
        // el tamaño: nada se renegocia, ni en la cortina) y d3d12convert la aplica en la GPU.
        r->subir = gst_element_factory_make("d3d12upload", ("d3d_" + n).c_str());
    } else if (gpu_) {
        r->subir = gst_element_factory_make("glupload", ("gl_" + n).c_str());
        r->conv = gst_element_factory_make("glcolorconvert", ("glc_" + n).c_str());
        // Sin un elemento que dibuje detrás, gltransformation no dibuja: le pasa
        // al mezclador una transformación afín que glvideomixer aplica SIN
        // recortar a la caja de la capa (lo ampliado se sale). glshader, con su
        // shader de fábrica, copia la textura: una pasada barata en la GPU.
        r->fijar = gst_element_factory_make("glshader", ("gls_" + n).c_str());
    }
    if (r->src == nullptr || r->recorte == nullptr || (gpu_ && (r->subir == nullptr || (gl_ && (r->conv == nullptr || r->fijar == nullptr))))) {
        for (GstElement* e : {r->src, r->recorte, r->subir, r->conv, r->fijar})
            if (e != nullptr) gst_object_unref(e);
        delete r;
        error_ = gl_    ? traducir("motor", "falta intersrc, queue, glupload, glcolorconvert o gltransformation")
                 : gpu_ ? traducir("motor", "falta intersrc, queue, d3d12upload o d3d12convert")
                        : traducir("motor", "falta intersrc, queue o videocrop");
        registrar(Nivel::Error, llenar(traducir("motor", "composición %1: %2"), {nombre_, error_}));
        return nullptr;
    }
    if (c.sombra.hace()) {
        // La sombra (y el borde difuso): después del recorte, con su par de la GPU. En GL
        // dibuja, así que también obliga a gltransformation a dibujar: el glshader sobra.
        const char* fab = gl_ ? "basombragl" : gpu_ ? "basombrad3d12" : "basombra";
        r->sombra = gst_element_factory_make(fab, ("som_" + n).c_str());
        if (r->sombra != nullptr && !gpu_) r->aRgba = gst_element_factory_make("videoconvert", ("rgba_" + n).c_str());
        if (r->sombra == nullptr || (!gpu_ && r->aRgba == nullptr)) {
            registrar(Nivel::Aviso,
                      llenar(traducir("motor", "composición %1: falta %2 (la capa %3 va sin sombra)"), {nombre_, fab, c.entrada}));
            for (GstElement** e : {&r->sombra, &r->aRgba})
                if (*e != nullptr) gst_object_unref(*e), *e = nullptr;
        } else if (r->fijar != nullptr) {
            gst_object_unref(r->fijar);
            r->fijar = nullptr;
        }
    }
    const std::int64_t tCreados = g_get_monotonic_time();
    if (gl_) g_object_set(r->recorte, "ortho", TRUE, nullptr);
    g_object_set(r->src, "producer-name", r->productor.c_str(), nullptr);
    // Sin demora propia: si se atrasa, se tira lo viejo (el compositor espera la
    // latencia). Lo hace la cola del intersrc (descarta lo viejo, como una queue
    // leaky): una queue más atrás era un hilo más por capa y no cambiaba nada.
    g_object_set(r->src, "max-buffers", static_cast<guint64>(3), "max-time", static_cast<guint64>(0), nullptr);
    if (GstPad* p = gst_element_get_static_pad(r->src, "src")) {
        r->llega.ponerPlazo(latenciaNs_ > 0 ? latenciaNs_ + static_cast<std::int64_t>(gst_util_uint64_scale(
                                                                      GST_SECOND, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                                      static_cast<guint64>(std::max(1, lienzo_.fpsN))))
                                              : 0);
        r->llega.poner(p, reloj_);
        gst_object_unref(p);
    }
    const std::int64_t tPropiedades = g_get_monotonic_time();
    gst_bin_add_many(GST_BIN(pipeline_), r->src, r->recorte, nullptr);
    if (gpu_ && !gl_) {
        // intersrc → subir a D3D12 (si ya está, pasa) → (marca) → d3d12convert aplica el recorte.
        gst_bin_add(GST_BIN(pipeline_), r->subir);
        enlazarSinConsultar({r->src, r->subir, r->recorte});
        if (r->sombra != nullptr) {
            gst_bin_add(GST_BIN(pipeline_), r->sombra);
            enlazarSinConsultar({r->recorte, r->sombra});
        }
        if (GstPad* p = gst_element_get_static_pad(r->recorte, "sink")) {
            gst_pad_add_probe(p, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),
                              &Composicion::marcarRecorte, r, nullptr);
            gst_object_unref(p);
        }
    } else if (gpu_) {
        // intersrc → subir a GL (si ya es GL, pasa) → RGBA → recorte en GL.
        GstElement* ultimo = r->sombra != nullptr ? r->sombra : r->fijar;
        gst_bin_add_many(GST_BIN(pipeline_), r->subir, r->conv, ultimo, nullptr);
        enlazarSinConsultar({r->src, r->subir, r->conv, r->recorte, ultimo});
        if (GstPad* p = gst_element_get_static_pad(r->recorte, "sink")) {
            gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM, &Composicion::avisarTamano, r, nullptr);
            gst_object_unref(p);
        }
    } else if (r->sombra != nullptr) {
        // CPU: la sombra necesita alfa (RGBA o BGRA); el mezclador lo toma así.
        gst_bin_add_many(GST_BIN(pipeline_), r->aRgba, r->sombra, nullptr);
        enlazarSinConsultar({r->src, r->recorte, r->aRgba, r->sombra});
    } else {
        enlazarSinConsultar({r->src, r->recorte});
    }
    const std::int64_t tEnlazados = g_get_monotonic_time();
    r->mx = mx;
    r->pad = gst_element_request_pad_simple(mx, "sink_%u");
    mostradoEnPad(r->pad, static_cast<std::int64_t>(gst_util_uint64_scale(1'000'000, static_cast<guint64>(std::max(1, lienzo_.fpsD)),
                                                                          static_cast<guint64>(std::max(1, lienzo_.fpsN)))));
    GstPad* sale = gst_element_get_static_pad(r->sombra != nullptr ? r->sombra : r->fijar != nullptr ? r->fijar : r->recorte, "src");
    gst_pad_link_full(sale, r->pad, GST_PAD_LINK_CHECK_NOTHING); // sin consultar caps (ver enlazarSinConsultar)
    gst_pad_add_probe(sale, GST_PAD_PROBE_TYPE_BUFFER, &Composicion::alPrimerCuadro, r, nullptr);
    gst_object_unref(sale);
    const std::int64_t t1 = g_get_monotonic_time();
    for (GstElement* e : {r->sombra, r->aRgba, r->fijar, r->recorte, r->conv, r->subir, r->src})
        if (e != nullptr) gst_element_sync_state_with_parent(e);
    const std::int64_t t2 = g_get_monotonic_time();
    // Arma con el candado del motor (mostrar lo llama el bucle): si una capa tarda, el registro
    // dice si fue crear y enganchar los elementos o ponerlos en marcha (en D3D12, la primera
    // de cada clase compila sus shaders).
    if (t2 - t0 > 20'000)
        registrar(Nivel::Info,
                  llenar(traducir("motor", "composición %1: la capa «%2» se armó en %3 ms (crear %4, propiedades (el "
                                           "productor) %5, agregar y enlazar %6, el pad del mezclador %7, arrancar %8)"),
                         {nombre_, c.entrada, std::to_string((t2 - t0) / 1000), std::to_string((tCreados - t0) / 1000),
                          std::to_string((tPropiedades - tCreados) / 1000), std::to_string((tEnlazados - tPropiedades) / 1000),
                          std::to_string((t1 - tEnlazados) / 1000), std::to_string((t2 - t1) / 1000)}));
    if (mx == mezclador_) {
        ramas_[std::to_string(gen) + "/" + c.claveCapa()] = r;
        soltarAncla(); // ya tiene otro pad
    }
    return r;
}

void Composicion::ponerSombra(Rama& r, const SombraCapa& s, int margen, int cajaAncho, int cajaAlto, bool contener) {
    if (r.sombra == nullptr) return;
    g_object_set(r.sombra, "caja-ancho", cajaAncho, "caja-alto", cajaAlto, "contener", contener ? TRUE : FALSE, "margen", margen,
                 "alfa", s.alfa, "color", static_cast<guint>(s.color), "difuminado", s.difuminado, "distancia", s.distancia,
                 "angulo", s.angulo, "tamano", s.tamano, "borde", s.borde, "radio", s.radio, nullptr);
}

void Composicion::ponerCapa(Rama& r, const Capa& c, double alfa) {
    if (libre_ && r.puente != nullptr) {
        // Con otro mezclador, lo de la capa son las propiedades de su pad, tal cual.
        ponerPropiedadesPad(r.pad, c.propiedadesPad);
        r.alfaHacia = alfa;
        r.orden = c.orden;
        r.capa = c;
        return;
    }
    const int w = c.ancho > 0 ? c.ancho : lienzo_.ancho;
    const int h = c.alto > 0 ? c.alto : lienzo_.alto;
    // Con sombra, la caja crece `m` de cada lado: la imagen queda donde estaba y la sombra, afuera.
    const int m = r.sombra != nullptr ? c.sombra.margen() : 0;
    r.margen = m;
    ponerSombra(r, c.sombra, m, w, h, c.contener);
    // Las de la escena que entra van arriba de las de la que sale (así la mezcla pasa
    // por encima): 5000 + orden; al cambiar de escena las viejas bajan a su orden (ver
    // bajarViejas). glvideomixer no acepta un zorder de más de 10000.
    const guint zorder = static_cast<guint>((r.generacion == generacion_ && r.generacion > 0 ? 5000 : 0) + std::clamp(c.orden, 0, 999));
    g_object_set(r.pad, "xpos", c.x - m, "ypos", c.y - m, "width", w + 2 * m, "height", h + 2 * m, "alpha",
                 c.visible ? alfa : 0.0, "zorder", zorder, nullptr);
    gst_util_set_object_arg(G_OBJECT(r.pad), "sizing-policy", c.contener ? "keep-aspect-ratio" : "none");
    if (gpu_)
        recorteGl(r, c, 0, w, h); // sin tamaño todavía: se pone cuando llegue (avisarTamano)
    else
        g_object_set(r.recorte, "left", std::max(0, c.recIzq), "top", std::max(0, c.recArr), "right", std::max(0, c.recDer),
                     "bottom", std::max(0, c.recAba), nullptr);
    r.alfaHacia = c.visible ? c.alfa : 0.0;
    r.orden = c.orden;
    r.capa = c;
}

bool Composicion::recorteGl(Rama& r, const Capa& c, int extraDer, int ancho, int alto) {
    // El tamaño de la fuente (lo que llega al recorte).
    int sw = 0, sh = 0;
    if (GstPad* p = gst_element_get_static_pad(r.recorte, "sink")) {
        if (GstCaps* k = gst_pad_get_current_caps(p)) {
            gst_structure_get_int(gst_caps_get_structure(k, 0), "width", &sw);
            gst_structure_get_int(gst_caps_get_structure(k, 0), "height", &sh);
            gst_caps_unref(k);
        }
        gst_object_unref(p);
    }
    const int izq = std::max(0, c.recIzq), arr = std::max(0, c.recArr), der = std::max(0, c.recDer) + std::max(0, extraDer),
              aba = std::max(0, c.recAba);
    if (!gl_) {
        // D3D12: la sonda lo marca en el próximo cuadro (en píxeles de la fuente).
        r.recIzq = izq;
        r.recArr = arr;
        r.recDer = der;
        r.recAba = aba;
    }
    if (sw <= 0 || sh <= 0 || izq + der + arr + aba == 0) {
        if (gl_) g_object_set(r.recorte, "scale-x", 1.0f, "scale-y", 1.0f, "translation-x", 0.0f, "translation-y", 0.0f, nullptr);
        // Con recorte y sin tamaño todavía: no se pudo (en D3D12 la sonda lo marca igual).
        return !gl_ || izq + der + arr + aba == 0;
    }
    // La región visible, en fracciones de la fuente; gltransformation la estira a todo el cuadro.
    const double u0 = std::clamp(static_cast<double>(izq) / sw, 0.0, 0.95), u1 = std::clamp(1.0 - static_cast<double>(der) / sw, u0 + 0.01, 1.0);
    const double v0 = std::clamp(static_cast<double>(arr) / sh, 0.0, 0.95), v1 = std::clamp(1.0 - static_cast<double>(aba) / sh, v0 + 0.01, 1.0);
    const double sx = 1.0 / (u1 - u0), sy = 1.0 / (v1 - v0);
    if (gl_)
        g_object_set(r.recorte, "scale-x", static_cast<gfloat>(sx), "scale-y", static_cast<gfloat>(sy), "translation-x",
                 static_cast<gfloat>((0.5 - (u0 + u1) / 2.0) * sx), "translation-y",
                 static_cast<gfloat>((0.5 - (v0 + v1) / 2.0) * sy), nullptr);
    // Con «contener»: la caja con la forma de lo recortado (el mezclador vería la de la fuente entera).
    if (c.contener) {
        const double aspecto = ((u1 - u0) * sw) / ((v1 - v0) * sh);
        int w = ancho, h = static_cast<int>(std::lround(ancho / aspecto));
        if (h > alto) {
            h = alto;
            w = static_cast<int>(std::lround(alto * aspecto));
        }
        gst_util_set_object_arg(G_OBJECT(r.pad), "sizing-policy", "none");
        // La sombra, en la caja que queda (la imagen llega estirada a todo el cuadro).
        const int m = r.margen;
        ponerSombra(r, c.sombra, m, w, h, false);
        g_object_set(r.pad, "xpos", c.x + (ancho - w) / 2 - m, "ypos", c.y + (alto - h) / 2 - m, "width", w + 2 * m, "height",
                     h + 2 * m, nullptr);
    }
    return true;
}

GstPadProbeReturn Composicion::avisarTamano(GstPad*, GstPadProbeInfo* info, gpointer d) {
    if (GST_EVENT_TYPE(GST_PAD_PROBE_INFO_EVENT(info)) == GST_EVENT_CAPS) static_cast<Rama*>(d)->tamanoNuevo = true;
    return GST_PAD_PROBE_OK;
}

GstPadProbeReturn Composicion::marcarRecorte(GstPad*, GstPadProbeInfo* info, gpointer d) {
    auto* r = static_cast<Rama*>(d);
    if ((info->type & GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM) != 0) {
        GstEvent* e = GST_PAD_PROBE_INFO_EVENT(info);
        if (GST_EVENT_TYPE(e) == GST_EVENT_CAPS) {
            GstCaps* c = nullptr;
            gst_event_parse_caps(e, &c);
            gint w = 0, h = 0;
            if (c != nullptr && gst_caps_get_size(c) > 0) {
                gst_structure_get_int(gst_caps_get_structure(c, 0), "width", &w);
                gst_structure_get_int(gst_caps_get_structure(c, 0), "height", &h);
            }
            r->fuenteW = w;
            r->fuenteH = h;
        }
        return GST_PAD_PROBE_OK;
    }
    const int izq = r->recIzq, arr = r->recArr, der = r->recDer, aba = r->recAba, W = r->fuenteW, H = r->fuenteH;
    if (izq + arr + der + aba == 0 || W <= 0 || H <= 0) return GST_PAD_PROBE_OK;
    // Sin copiar la imagen: el buffer escribible comparte la memoria (solo cambia la meta).
    GstBuffer* b = gst_buffer_make_writable(GST_PAD_PROBE_INFO_BUFFER(info));
    GST_PAD_PROBE_INFO_DATA(info) = b;
    GstVideoCropMeta* m = gst_buffer_get_video_crop_meta(b);
    if (m == nullptr) m = gst_buffer_add_video_crop_meta(b);
    m->x = static_cast<guint>(std::clamp(izq, 0, W - 2));
    m->y = static_cast<guint>(std::clamp(arr, 0, H - 2));
    m->width = static_cast<guint>(std::max(2, W - izq - der));
    m->height = static_cast<guint>(std::max(2, H - arr - aba));
    return GST_PAD_PROBE_OK;
}

int Composicion::anchoDeOrigen(const Rama& r) {
    int w = 0;
    if (GstPad* p = gst_element_get_static_pad(r.recorte, "sink")) {
        if (GstCaps* c = gst_pad_get_current_caps(p)) {
            gst_structure_get_int(gst_caps_get_structure(c, 0), "width", &w);
            gst_caps_unref(c);
        }
        gst_object_unref(p);
    }
    return w;
}

void Composicion::animar(double t) {
    const int W = lienzo_.ancho;
    for (auto& [k, r] : ramas_) {
        const bool nueva = r->generacion == generacion_;
        const Capa& c = r->capa;
        const int w = c.ancho > 0 ? c.ancho : lienzo_.ancho;
        if (transicion_ == "mezcla") {
            if (nueva) g_object_set(r->pad, "alpha", r->alfaHacia * t, nullptr);
        } else if (transicion_ == "empuje") {
            const int dx = static_cast<int>(std::lround((nueva ? (1.0 - t) : -t) * W));
            g_object_set(r->pad, "xpos", c.x - r->margen + dx, nullptr);
            // La nueva se armó invisible (mostrar): entra con su alfa, ya corrida afuera.
            if (nueva) g_object_set(r->pad, "alpha", r->alfaHacia, nullptr);
        } else if (transicion_ == "cortina" && nueva && (c.contener || r->sombra != nullptr)) {
            // Una capa que entra sin deformarse (o con sombra) no se puede recortar a medida: se funde.
            g_object_set(r->pad, "alpha", r->alfaHacia * t, nullptr);
        } else if (transicion_ == "cortina" && nueva) {
            const double borde = t * W;
            const int vis = static_cast<int>(std::clamp(borde - c.x, 0.0, static_cast<double>(w)));
            const int origen = anchoDeOrigen(*r);
            if (vis <= 1 || origen <= 0) {
                g_object_set(r->pad, "alpha", 0.0, nullptr);
                continue;
            }
            const int util = std::max(1, origen - c.recIzq - c.recDer);
            const int sacar = static_cast<int>(std::lround(util * (1.0 - static_cast<double>(vis) / w)));
            if (gpu_)
                recorteGl(*r, c, sacar, w, c.alto > 0 ? c.alto : lienzo_.alto);
            else
                g_object_set(r->recorte, "right", std::max(0, c.recDer) + sacar, nullptr);
            g_object_set(r->pad, "width", vis, "alpha", r->alfaHacia, nullptr);
        }
    }
}

Capa Composicion::capaAhora(const Capa& c) const {
    if (c.claves.empty()) return c;
    // El reloj de la capa, corrido lo que tarda en salir lo que se compone: lo que se le pone
    // al pad ahora sale en el cuadro de hace `retrasoClavesNs_`, y el ms 0 es la hora del
    // primer cuadro del gráfico (que sale en ese mismo cuadro).
    const double ms = c.clavesDesdeNs <= 0 ? static_cast<double>(c.claves.front().ms)
                                           : static_cast<double>(ahoraNs() - retrasoClavesNs_ - c.clavesDesdeNs) / 1e6;
    return capaEn(c, ms);
}

void Composicion::animarRama(Rama& r) {
    const Capa& c = r.capa;
    if (c.claves.empty() || r.pad == nullptr) return;
    const Capa k = capaAhora(c);
    // Quieta (antes de arrancar, o pasada la última clave): nada que tocar.
    if (k.x == c.x && k.y == c.y && k.ancho == c.ancho && k.alto == c.alto && k.alfa == c.alfa && k.recIzq == c.recIzq &&
        k.recArr == c.recArr && k.recDer == c.recDer && k.recAba == c.recAba)
        return;
    ponerCapa(r, k, k.alfa); // la capa queda con lo de ahora (y sus claves, para la próxima vuelta)
}

void Composicion::soltar(Rama& r) {
    for (GstElement* e : {r.src, r.recorte, r.subir, r.conv, r.fijar, r.aRgba, r.sombra, r.puente})
        if (e != nullptr) gst_element_set_state(e, GST_STATE_NULL);
    if (r.pad != nullptr) {
        GstElement* mx = r.mx != nullptr ? r.mx : mezclador_;
        // El último pad del mezclador de la escena: antes, el ancla (ver ancla_).
        if (r.padPedido && mx == mezclador_) anclar();
        // Un pad fijo (smpte, shapewipe) queda en el mezclador: sacar la rama lo desenlaza.
        if (r.padPedido) gst_element_release_request_pad(mx, r.pad);
        gst_object_unref(r.pad);
        r.pad = nullptr;
    }
    gst_bin_remove(GST_BIN(pipeline_), r.src);
    if (r.recorte != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.recorte);
    if (r.puente != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.puente);
    if (r.subir != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.subir);
    if (r.conv != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.conv);
    if (r.fijar != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.fijar);
    if (r.aRgba != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.aRgba);
    if (r.sombra != nullptr) gst_bin_remove(GST_BIN(pipeline_), r.sombra);
}

void Composicion::anclar() {
    if (ancla_ != nullptr || mezclador_ == nullptr) return;
    GST_OBJECT_LOCK(mezclador_);
    const guint pads = GST_ELEMENT(mezclador_)->numsinkpads;
    GST_OBJECT_UNLOCK(mezclador_);
    if (pads > 1) return; // le quedan otros
    // Uno de su plantilla de siempre (un módulo sin ella tiene solo pads fijos: nunca se queda sin).
    ancla_ = gst_element_request_pad_simple(mezclador_, "sink_%u");
}

void Composicion::soltarAncla() {
    if (ancla_ == nullptr) return;
    gst_element_release_request_pad(mezclador_, ancla_);
    gst_object_unref(ancla_);
    ancla_ = nullptr;
}

void Composicion::bajarViejas() {
    if (libre_) return; // el orden lo dicen las propiedades de cada pad
    for (auto& [k, r] : ramas_)
        if (r->pad != nullptr) g_object_set(r->pad, "zorder", static_cast<guint>(std::clamp(r->orden, 0, 999)), nullptr);
}

void Composicion::sacarGeneracion(int gen) {
    for (auto it = ramas_.begin(); it != ramas_.end();) {
        if (it->second->generacion == gen) {
            soltar(*it->second);
            delete it->second;
            it = ramas_.erase(it);
        } else {
            ++it;
        }
    }
}

std::set<std::string> Composicion::entradasEnUso() const {
    std::lock_guard<std::mutex> l(mu_);
    std::set<std::string> out;
    for (const auto& [k, r] : ramas_) out.insert(r->entrada);
    for (const auto& [k, r] : dsk_) out.insert(r->entrada);
    return out;
}

std::set<std::string> Composicion::productoresEnUso() const {
    std::lock_guard<std::mutex> l(mu_);
    std::set<std::string> out;
    for (const auto& [k, r] : ramas_) out.insert(r->productor);
    for (const auto& [k, r] : dsk_) out.insert(r->productor);
    return out;
}

void Composicion::mostrar(const Escena& e, const std::string& transicion, int ms) {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr) return;
    resolverCorte();
    // La misma escena (y sin transición en curso): se actualiza en el lugar. Con otro
    // mezclador, siempre (no hay transiciones, y un pad fijo no se puede usar dos veces).
    if ((e.nombre == escena_.nombre || libre_) && genVieja_ < 0 && generacion_ > 0) {
        std::map<std::string, const Capa*> nuevas;
        for (const auto& c : e.capas) nuevas[c.claveCapa()] = &c;
        for (auto it = ramas_.begin(); it != ramas_.end();) {
            auto n = nuevas.find(it->second->clave);
            const std::string prodNuevo =
                n == nuevas.end() ? std::string() : (n->second->productor.empty() ? n->second->entrada + ":video" : n->second->productor);
            // Se fue, ahora lee otra cosa, o le hace falta la sombra y su rama no la tiene
            // (se rearma una vez; después la rama la lleva aunque se apague).
            const bool sinSombra = n != nuevas.end() && n->second->sombra.hace() && it->second->sombra == nullptr && !libre_;
            // Con otro mezclador, una capa que pasa a otro pad se rearma.
            const bool otroPad = n != nuevas.end() && libre_ && n->second->pad != it->second->capa.pad;
            if (n == nuevas.end() || prodNuevo != it->second->productor || sinSombra || otroPad) {
                soltar(*it->second);
                delete it->second;
                it = ramas_.erase(it);
                continue;
            }
            ponerCapa(*it->second, *n->second, n->second->alfa);
            // Animada: en el punto de ahora ya (sin esperar al tic, no salta a la primera clave).
            if (!libre_) animarRama(*it->second);
            nuevas.erase(n);
            ++it;
        }
        for (const auto& [ent, c] : nuevas)
            if (Rama* r = crearRama(*c, generacion_)) ponerCapa(*r, *c, c->alfa);
        escena_ = e;
        return;
    }
    // Una transición que no terminó: lo viejo se va ya. Si la nueva todavía se estaba
    // armando (invisible), la que se descarta es ESA: lo que se ve sigue siendo la vieja,
    // y es la que sale ahora.
    int vieja = generacion_;
    if (genVieja_ >= 0) {
        if (esperando_) {
            sacarGeneracion(generacion_);
            vieja = genVieja_;
        } else {
            sacarGeneracion(genVieja_);
        }
        genVieja_ = -1;
        esperando_ = false;
    }
    bajarViejas();
    ++generacion_;
    const bool animada = (transicion == "mezcla" || transicion == "empuje" || transicion == "cortina") && ms > 0 && vieja > 0;
    // Con algo al aire, lo nuevo entra INVISIBLE (alfa 0) y se arma fuera del aire: se
    // muestra entero cuando todas sus capas tienen cuadro (tic). Sin nada antes (la
    // primera escena), no hay qué sostener: entra como llega.
    for (const auto& c0 : e.capas) {
        // Una animada entra donde está ahora (no en su primera clave): la transición la funde ahí.
        const Capa c = capaAhora(c0);
        if (Rama* r = crearRama(c, generacion_)) ponerCapa(*r, c, vieja > 0 ? 0.0 : c.alfa);
    }
    escena_ = e;
    if (vieja > 0) {
        genVieja_ = vieja;
        transicion_ = animada ? transicion : "corte";
        esperando_ = true;
        esperaDesdeNs_ = transDesdeNs_ = ahoraNs();
        transNs_ = animada ? static_cast<std::int64_t>(ms) * 1000000 : 0;
    }
}

std::vector<std::string> Composicion::nuevasSinCuadro() const {
    std::vector<std::string> faltan;
    for (const auto& [k, r] : ramas_)
        if (r->generacion == generacion_) {
            // Una capa oculta (o con alfa 0) no se ve: no se espera. Además puede no dar
            // cuadros nunca: un lugar vacío que nadie mira no arma su placa (sin uso), y el
            // TAKE esperaba el tope entero (en «Principal», los «Remoto con la palabra» ocultos).
            if (!r->capa.visible || r->capa.alfa <= 0.0) continue;
            // Sin cuadro todavía, o pasando los de la placa mientras su señal está llegando;
            // una sin video (un micrófono en la escena) no se espera.
            const Espera e = esperarEntrada_ ? esperarEntrada_(r->entrada, r->productor) : Espera::Normal;
            if (e == Espera::Esperar || (e == Espera::Normal && !r->listo.load())) faltan.push_back(r->entrada);
        }
    return faltan;
}

// --- El corte, entre dos cuadros del mezclador (ver Corte) ----------------------------

void Composicion::Corte::olvidar() {
    for (auto& [p, a] : alfas) gst_object_unref(p);
    alfas.clear();
    armado = hecho = false;
}

std::int64_t Composicion::desdeCuandoHayNueva() const {
    std::int64_t desde = -1;
    for (const auto& [k, r] : ramas_)
        if (r->generacion == generacion_ && r->capa.visible && r->capa.alfa > 0.0) desde = std::max(desde, r->primeroNs.load());
    return desde;
}

bool Composicion::tocaYa(std::int64_t ultimoNs, std::int64_t desdeNs) const {
    // El próximo cuadro va de ultimo + 1 a ultimo + 2 cuadros, y muestra lo que empieza antes de
    // que termine. El décimo es por el redondeo de las horas (33,333… ms).
    return ultimoNs >= 0 && desdeNs < ultimoNs + 2 * cuadroNs_ - cuadroNs_ / 10;
}

void Composicion::armarCorte() {
    const std::lock_guard<std::mutex> l(corte_.mu);
    if (corte_.armado || corte_.hecho) return;
    for (auto& [k, r] : ramas_) {
        if (r->pad == nullptr) continue;
        corte_.alfas.emplace_back(GST_PAD(gst_object_ref(r->pad)), r->generacion == generacion_ && r->capa.visible ? r->capa.alfa : 0.0);
    }
    corte_.desdeNs = desdeCuandoHayNueva();
    corte_.armado = true;
}

void Composicion::resolverCorte() {
    bool hecho = false;
    {
        const std::lock_guard<std::mutex> l(corte_.mu);
        hecho = corte_.hecho;
        corte_.olvidar();
    }
    if (hecho) terminarTransicion();
}

GstPadProbeReturn Composicion::alSalirCuadro(GstPad*, GstPadProbeInfo* info, gpointer d) {
    auto* c = static_cast<Composicion*>(d);
    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
    if (b == nullptr || !GST_BUFFER_PTS_IS_VALID(b)) return GST_PAD_PROBE_OK;
    const auto ultimo = static_cast<std::int64_t>(GST_BUFFER_PTS(b));
    c->ultimoNs_ = ultimo;
    const std::lock_guard<std::mutex> l(c->corte_.mu);
    if (c->corte_.armado && c->tocaYa(ultimo, c->corte_.desdeNs)) {
        for (auto& [p, alfa] : c->corte_.alfas) g_object_set(p, "alpha", alfa, nullptr);
        c->corte_.armado = false;
        c->corte_.hecho = true; // lo demás (sacar la vieja) lo termina tic()
    }
    return GST_PAD_PROBE_OK;
}

void Composicion::terminarTransicion() {
    // Primero lo nuevo, entero; después se saca lo viejo (si un cuadro cae en el medio,
    // muestra la nueva completa encima: nunca la nueva a medias).
    for (auto& [k, r] : ramas_)
        if (r->generacion == generacion_) ponerCapa(*r, r->capa, r->alfaHacia);
    if (genVieja_ >= 0) sacarGeneracion(genVieja_);
    genVieja_ = -1;
    esperando_ = false;
}

bool Composicion::manual(const Escena& e, double t, bool soltar) {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr) return false;
    t = std::clamp(t, 0.0, 1.0);
    resolverCorte();
    if (!manual_ || escena_.nombre != e.nombre) {
        // Arranca: lo que esté en transición termina ya, y la nueva entra con alfa 0. (Una
        // que se estaba armando fuera del aire se muestra como haya quedado.)
        if (esperando_) {
            terminarTransicion();
        } else if (genVieja_ >= 0) {
            sacarGeneracion(genVieja_);
            genVieja_ = -1;
        }
        escenaAntes_ = escena_;
        const int vieja = generacion_;
        bajarViejas();
        ++generacion_;
        for (const auto& c0 : e.capas) {
            const Capa c = capaAhora(c0); // una animada, donde está ahora
            if (Rama* r = crearRama(c, generacion_)) ponerCapa(*r, c, 0.0);
        }
        escena_ = e;
        genVieja_ = vieja > 0 ? vieja : -1;
        transicion_ = "mezcla";
        manual_ = true;
    }
    manualT_ = t;
    animar(t);
    if (t < 1.0 && !soltar) return false;
    manual_ = false;
    if (t >= 0.5) {
        for (auto& [k, r] : ramas_)
            if (r->generacion == generacion_) ponerCapa(*r, r->capa, r->alfaHacia);
        if (genVieja_ >= 0) sacarGeneracion(genVieja_);
        genVieja_ = -1;
        return true;
    }
    // Antes de la mitad: vuelve lo de antes (se saca lo nuevo).
    sacarGeneracion(generacion_);
    if (genVieja_ >= 0) generacion_ = genVieja_;
    genVieja_ = -1;
    escena_ = escenaAntes_;
    return false;
}

std::string Composicion::manualHacia() const {
    std::lock_guard<std::mutex> l(mu_);
    return manual_ ? escena_.nombre : std::string();
}

bool Composicion::enTransicion() const {
    std::lock_guard<std::mutex> l(mu_);
    return genVieja_ >= 0;
}

bool Composicion::armando() const {
    std::lock_guard<std::mutex> l(mu_);
    if (!esperando_) return false;
    const std::lock_guard<std::mutex> lc(corte_.mu);
    return !corte_.hecho; // el mezclador ya cortó: tic() lo termina
}

bool Composicion::completa() const {
    // Se llama desde el tic de OTRA composición (con su candado): sin esperar el de esta.
    // Una cadena de escenas internas muy larga (o en ronda) corta acá.
    thread_local int hondura = 0;
    if (hondura > 8) return true;
    std::unique_lock<std::mutex> l(mu_, std::try_to_lock);
    if (!l.owns_lock()) return false;
    ++hondura;
    const bool si = !esperando_ && nuevasSinCuadro().empty();
    --hondura;
    return si;
}

bool Composicion::ponerDsk(const std::vector<Capa>& capas, int ms) {
    std::lock_guard<std::mutex> l(mu_);
    if (dskMx_ == nullptr) return false;
    const std::int64_t ahora = ahoraNs(), dur = static_cast<std::int64_t>(std::max(0, ms)) * 1000000;
    std::map<std::string, const Capa*> nuevas;
    for (const auto& c : capas) nuevas[c.claveCapa()] = &c;
    // Las que se van: salen con su fundido.
    for (auto& [k, r] : dsk_)
        if (nuevas.count(k) == 0 && !r->saliendo) {
            r->saliendo = true;
            r->alfaDesde = r->alfa;
            r->alfaHacia = 0;
            r->fundeDesdeNs = ahora;
            r->fundeNs = dur;
        }
    for (const auto& [k, c] : nuevas) {
        Rama* r = nullptr;
        if (auto it = dsk_.find(k); it != dsk_.end() && c->sombra.hace() && it->second->sombra == nullptr) {
            // Le hace falta la sombra: se rearma la rama (una vez).
            soltar(*it->second);
            delete it->second;
            dsk_.erase(it);
        }
        if (auto it = dsk_.find(k); it != dsk_.end()) {
            r = it->second;
        } else {
            r = crearRama(*c, 0, dskMx_);
            if (r == nullptr) continue;
            dsk_[k] = r;
            r->alfa = 0;
        }
        Capa arriba = *c;
        arriba.orden = 100 + std::clamp(c->orden, 0, 899); // siempre encima de la escena (sink_0)
        ponerCapa(*r, arriba, r->alfa);
        r->saliendo = false;
        r->alfaDesde = r->alfa;
        r->alfaHacia = c->visible ? c->alfa : 0.0;
        r->fundeDesdeNs = ahora;
        r->fundeNs = dur;
    }
    return true;
}

namespace {
/// Los cuadros que la cola de una capa tiró sin mostrar (el intersrc es un bin con un appsrc adentro).
guint64 tiradosDe(GstElement* intersrc) {
    guint64 n = 0;
    if (intersrc == nullptr || !GST_IS_BIN(intersrc)) return n;
    GstIterator* it = gst_bin_iterate_sources(GST_BIN(intersrc));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        GObject* o = G_OBJECT(g_value_get_object(&v));
        if (g_object_class_find_property(G_OBJECT_GET_CLASS(o), "dropped") != nullptr) g_object_get(o, "dropped", &n, nullptr);
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
    return n;
}
} // namespace

void Composicion::anotarTirados() {
    const std::int64_t ahora = ahoraNs();
    if (ahora - tiradosNs_ < 500'000'000LL) return;
    tiradosNs_ = ahora;
    for (auto& [k, r] : ramas_) {
        const std::uint64_t van = tiradosDe(r->src);
        // Mientras se arma todavía no se ve: no se le perdió nada a nadie.
        if (r->listo.load() && van > r->tirados) tirados_[r->entrada].emplace_back(ahora, static_cast<int>(van - r->tirados));
        r->tirados = van;
    }
    for (auto it = tirados_.begin(); it != tirados_.end();) {
        auto& cuando = it->second;
        while (!cuando.empty() && ahora - cuando.front().first > 60'000'000'000LL) cuando.pop_front();
        it = cuando.empty() ? tirados_.erase(it) : std::next(it);
    }
}

int Composicion::tirados60s(const std::string& entrada) const {
    const auto it = tirados_.find(entrada);
    int n = 0;
    if (it != tirados_.end())
        for (const auto& [cuando, cuantos] : it->second) n += cuantos;
    return n;
}

void Composicion::tic() {
    std::lock_guard<std::mutex> l(mu_);
    if (pipeline_ == nullptr) return;
    if (gpu_) aplicarFallaDeGpu(mezclador_); // banco de caos (F3-09); sin nada programado, una carga atómica
    aplicarLatencia();
    anotarTirados();
    if (ahoraNs() - consultaNs_ > 1'000'000'000LL) {
        consultaNs_ = ahoraNs();
        // En otro hilo: ver LatenciaAparte (Piezas.hpp).
        if (const std::int64_t ns = latencia_.consultar(pipeline_); ns >= 0) salidaNs_ = ns;
        // Lo que tarda en salir un cuadro del mezclador (para las capas animadas): la edad
        // medida; sin medida todavía, lo que espera el mezclador.
        const json edad = edadSalida_.json();
        retrasoClavesNs_ = edad.is_object() && edad.contains("p50_ms") && edad["p50_ms"].is_number()
                               ? static_cast<std::int64_t>(edad["p50_ms"].get<double>() * 1e6)
                               : std::max<std::int64_t>(0, latenciaNs_);
    }
    // La escena que entra, armándose fuera del aire: sale cuando todas sus capas tienen
    // cuadro, o al tope (con lo que haya, y queda en el registro qué no llegó).
    if (genVieja_ >= 0 && esperando_ && !manual_) {
        const std::vector<std::string> faltan = nuevasSinCuadro();
        const std::int64_t tope = ajustes::msANs("video.esperaCorteMs", 1500);
        const bool vencio = ahoraNs() - esperaDesdeNs_ >= tope;
        // Con imagen de todas: el corte queda armado y lo hace el mezclador en el primer cuadro
        // que puede mostrar la nueva; las demás transiciones arrancan recién ahí.
        bool ya = vencio;
        if (!vencio && faltan.empty()) {
            if (transicion_ == "corte") {
                armarCorte();
                const std::lock_guard<std::mutex> lc(corte_.mu);
                ya = corte_.hecho;
            } else {
                ya = tocaYa(ultimoNs_.load(), desdeCuandoHayNueva());
            }
        }
        if (ya) {
            {
                const std::lock_guard<std::mutex> lc(corte_.mu);
                corte_.olvidar();
            }
            if (!faltan.empty()) {
                std::string cuales;
                for (const auto& f : faltan) cuales += (cuales.empty() ? "" : ", ") + f;
                registrar(Nivel::Aviso, llenar(traducir("motor", "composición %1: «%2» salió sin imagen de %3 (no llegó en %4 ms)"),
                                               {nombre_, escena_.nombre, cuales, std::to_string(tope / 1000000)}));
            }
            esperando_ = false;
            transDesdeNs_ = ahoraNs();
            if (transicion_ == "corte")
                terminarTransicion();
            else
                animar(0.0); // arranca recién ahora, con todo lo nuevo con imagen
        }
    }
    // La transición (mezcla, empuje, cortina o la T-bar; el corte ya terminó arriba).
    if (genVieja_ >= 0 && !esperando_) {
        const double t = manual_ ? manualT_
                                 : std::clamp(static_cast<double>(ahoraNs() - transDesdeNs_) /
                                                  static_cast<double>(std::max<std::int64_t>(1, transNs_)),
                                              0.0, 1.0);
        if (transicion_ != "corte") animar(t);
        // Lo nuevo, como tiene que quedar (posición, ancho, recorte y alfa), y lo viejo afuera.
        if (!manual_ && (transicion_ == "corte" || t >= 1.0)) terminarTransicion();
    }
    // GL: la fuente negoció (o cambió) su tamaño: el recorte, que va en fracciones de él, de nuevo.
    // No en medio de una transición (la cortina usa el recorte): al terminar, ponerCapa lo pone.
    if (genVieja_ < 0)
        for (auto* m : {&ramas_, &dsk_})
            for (auto& [k, r] : *m)
                if (r->tamanoNuevo.exchange(false)) {
                    const Capa& c = r->capa;
                    // La sonda avisa cuando PASA el evento de caps, antes de que el pad las tenga: si
                    // el tic llega justo ahí, todavía no hay tamaño y no se puede recortar. Se vuelve a
                    // intentar en la próxima vuelta; antes la marca se perdía y la capa quedaba sin
                    // recortar para siempre (una de dos capas de la misma cámara mostraba la toma entera).
                    if (!recorteGl(*r, c, 0, c.ancho > 0 ? c.ancho : lienzo_.ancho, c.alto > 0 ? c.alto : lienzo_.alto))
                        r->tamanoNuevo = true;
                }
    // Las capas animadas por claves (no en medio de una transición: la mezcla les lleva el alfa).
    if (genVieja_ < 0 && !libre_)
        for (auto& [k, r] : ramas_)
            if (!r->capa.claves.empty()) animarRama(*r);
    // Los fundidos del DSK.
    for (auto it = dsk_.begin(); it != dsk_.end();) {
        Rama* r = it->second;
        const double t = r->fundeNs <= 0 ? 1.0
                                         : std::clamp(static_cast<double>(ahoraNs() - r->fundeDesdeNs) / static_cast<double>(r->fundeNs), 0.0, 1.0);
        r->alfa = r->alfaDesde + (r->alfaHacia - r->alfaDesde) * t;
        g_object_set(r->pad, "alpha", r->alfa, nullptr);
        if (r->saliendo && t >= 1.0) {
            soltar(*r);
            delete r;
            it = dsk_.erase(it);
            continue;
        }
        ++it;
    }
    GstBus* bus = gst_element_get_bus(pipeline_);
    while (GstMessage* m = gst_bus_pop(bus)) {
        if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
            revisarErrorDeGpu(m); // ¿se perdió la GPU? (F3-09)
            GError* e = nullptr;
            gst_message_parse_error(m, &e, nullptr);
            error_ = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error");
            registrar(Nivel::Error, llenar(traducir("motor", "composición %1 (%2): %3"),
                                           {nombre_, GST_OBJECT_NAME(GST_MESSAGE_SRC(m)), error_}));
            if (e != nullptr) g_error_free(e);
        } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_LATENCY) {
            recalcularLatenciaAparte(pipeline_, {}, alinearSalidas());
        }
        gst_message_unref(m);
    }
    gst_object_unref(bus);
}

std::int64_t Composicion::latenciaSalidaNs() const {
    std::lock_guard<std::mutex> l(mu_);
    return std::max(salidaNs_, latenciaNs_);
}

json Composicion::estado() const {
    std::lock_guard<std::mutex> l(mu_);
    json capas = json::array();
    for (const auto& [k, r] : ramas_)
        capas.push_back({{"entrada", r->entrada},
                         {"generacion", r->generacion},
                         {"llega", r->listo.load()},
                         {"alfa", [&]() {
                              gdouble a = 0;
                              // (Un pad de otro mezclador puede no tenerla: smpte, shapewipe.)
                              if (r->pad != nullptr && g_object_class_find_property(G_OBJECT_GET_CLASS(r->pad), "alpha") != nullptr)
                                  g_object_get(r->pad, "alpha", &a, nullptr);
                              return a;
                          }()},
                         {"edad_llega", r->llega.json()},
                         {"tirados", tiradosDe(r->src)},
                         {"mostrado", mostradoJson(r->pad)}});
    return {{"bus", nombre_},
            {"anda", pipeline_ != nullptr},
            {"gpu", gpu_ ? (gl_ ? "gl" : "d3d12") : "cpu"},
            {"mezclador", mezclador_ != nullptr && gst_element_get_factory(mezclador_) != nullptr
                              ? std::string(GST_OBJECT_NAME(gst_element_get_factory(mezclador_)))
                              : std::string()},
            {"error", error_},
            {"escena", escena_.nombre},
            {"en_transicion", genVieja_ >= 0},
            {"armando", esperando_},
            {"dsk", [&]() {
                 json d = json::array();
                 for (const auto& [k, r] : dsk_) d.push_back({{"capa", k}, {"alfa", r->alfa}, {"saliendo", r->saliendo}});
                 return d;
             }()},
            {"latencia_ms", static_cast<double>(latenciaNs_) / 1e6},
            {"latencia_salida_ms", static_cast<double>(std::max(salidaNs_, latenciaNs_)) / 1e6},
            {"edad_salida", edadSalida_.json()},
            {"margen_ms", static_cast<double>(ajustes::msANs("video.margenComposicionMs", 5)) / 1e6},
            {"cuadros_tarde_60s", [&]() {
                 int n = 0;
                 for (const auto& [k, r] : ramas_) n += r->llega.tarde60s();
                 return n;
             }()},
            {"cuadros_perdidos_60s", [&]() {
                 json porEntrada = json::object();
                 for (const auto& [id, cuando] : tirados_)
                     if (const int n = tirados60s(id); n > 0) porEntrada[id] = n;
                 return porEntrada;
             }()},
            {"capas", capas}};
}

bool Composicion::ponerMezclador(const json& mezclador) {
    std::lock_guard<std::mutex> l(mu_);
    const bool quiere = mezclador.is_object() && !mezclador.value("elemento", std::string()).empty();
    if (quiere != libre_) return false;
    if (!quiere) return true;
    const std::vector<Filtro> fv = leerFiltros(json::array({json{{"id", "mx"},
                                                                 {"elemento", mezclador.value("elemento", std::string())},
                                                                 {"propiedades", mezclador.value("propiedades", json::object())}}}));
    if (firmaDe(fv, {}, false) != firmaMezclador_) return false;
    return pipeline_ == nullptr || ponerEnVivo(pipeline_, fv, "");
}

bool Composicion::ponerFiltros(const json& filtros) {
    const std::vector<Filtro> fv = leerFiltros(filtros);
    if (firmaDe(fv, {}, false) != firmaFiltros_) return false;
    return pipeline_ == nullptr || ponerEnVivo(pipeline_, fv, "ba_c_");
}

GstElement* Composicion::pipelineRef() const {
    std::lock_guard<std::mutex> l(mu_);
    return pipeline_ != nullptr ? GST_ELEMENT(gst_object_ref(pipeline_)) : nullptr;
}

} // namespace ba::motor
