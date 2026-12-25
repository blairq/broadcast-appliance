// ============================================================================
// src/motor/Piezas.cpp — ver Piezas.hpp
// ============================================================================
#include "Piezas.hpp"
#include "Permisos.hpp"
#include "APedido.hpp"
#include "ModosVideo.hpp"
#include "Capturas.hpp" // indiceCamaraMac
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"
#include "platform/IdiomaSistema.hpp"

#include <set>
#include <thread>
#include "Reloj.hpp"
#include "platform/Hilo.hpp"

#include <gst/pbutils/pbutils.h>
#include <gst/audio/audio.h>
#include <gst/base/gstbasesink.h>
#include <gst/video/video.h>

#include <algorithm>
#include <cstdlib>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>

namespace ba::motor {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

std::string colorimetriaDelLienzo(const Lienzo& l) {
    GstVideoColorimetry c = {};
    gst_video_colorimetry_from_string(&c, l.color.c_str());
    c.range = l.rangoCompleto ? GST_VIDEO_COLOR_RANGE_0_255 : GST_VIDEO_COLOR_RANGE_16_235;
    gchar* col = gst_video_colorimetry_to_string(&c);
    std::string out = col != nullptr ? col : l.color;
    g_free(col);
    return out;
}

namespace {
std::string cpsLegibles(double cps) {
    char b[16];
    if (std::fabs(cps - std::round(cps)) < 0.005) std::snprintf(b, sizeof b, "%d", static_cast<int>(std::lround(cps)));
    else std::snprintf(b, sizeof b, "%.2f", cps);
    std::string s = b;
    for (char& c : s)
        if (c == '.') c = ',';
    return s;
}
} // namespace

int redElectricaHz(const std::string& pais) {
    if (pais.size() != 2) return 0;
    std::string p = pais;
    for (char& c : p) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    // Los de 60 Hz (el resto del mundo es de 50). Japón tiene las dos (50 al este, 60 al oeste).
    static const std::set<std::string> k60 = {"US", "CA", "MX", "GT", "BZ", "SV", "HN", "NI", "CR", "PA", "CO", "VE",
                                              "EC", "PE", "BR", "SR", "GY", "CU", "DO", "HT", "PR", "BS", "BM", "KY",
                                              "VI", "AG", "KN", "LC", "AW", "TW", "KR", "PH", "SA", "LR", "GU", "AS",
                                              "MP", "FM", "MH", "PW"};
    if (p == "JP") return 0;
    return k60.count(p) != 0 ? 60 : 50;
}

int redElectricaDelSistema() {
    static const int hz = [] {
        for (const std::string& etiqueta : ba::platform::idiomasDelSistema()) {
            // La región es la parte de dos letras después del idioma (y del alfabeto): es-AR, zh-Hans-CN.
            std::size_t desde = etiqueta.find('-');
            while (desde != std::string::npos) {
                const std::size_t hasta = etiqueta.find('-', desde + 1);
                const std::string parte = etiqueta.substr(desde + 1, hasta == std::string::npos ? std::string::npos : hasta - desde - 1);
                if (parte.size() == 2 && std::isalpha(static_cast<unsigned char>(parte[0])) != 0 &&
                    std::isalpha(static_cast<unsigned char>(parte[1])) != 0)
                    return redElectricaHz(parte);
                desde = hasta;
            }
        }
        return 0;
    }();
    return hz;
}

bool cadenciaSinParpadeo(double cps, int redHz) {
    if (cps <= 0 || redHz <= 0) return true;
    const double ciclos = 2.0 * redHz / cps; // ciclos de luz por cuadro
    return std::fabs(ciclos - std::round(ciclos)) <= 0.01 * ciclos;
}

std::vector<std::pair<int, int>> cadenciasDeLaRed(int redHz) {
    if (redHz == 50) return {{25, 1}, {50, 1}};
    if (redHz == 60) return {{30, 1}, {60, 1}, {30000, 1001}, {60000, 1001}, {24, 1}};
    return {};
}

std::vector<std::string> avisosDeLaRed(const Lienzo& l, int redHz) {
    const double cps = l.fpsD > 0 ? static_cast<double>(l.fpsN) / l.fpsD : 0;
    if (redHz <= 0 || cadenciaSinParpadeo(cps, redHz)) return {};
    std::string sugeridas;
    for (const auto& [n, d] : cadenciasDeLaRed(redHz)) {
        if (!sugeridas.empty()) sugeridas += ", ";
        sugeridas += cpsLegibles(static_cast<double>(n) / d);
    }
    return {ba::i18n::llenar(traducir("motor", "lienzo de %1 cps con una red eléctrica de %2 Hz: las luces LED y fluorescentes "
                                               "pueden parpadear o hacer franjas en cámara. Para esta red: %3 cps (Ajustes → "
                                               "Video → Cuadros por segundo; no se cambia solo)"),
                             {cpsLegibles(cps), std::to_string(redHz), sugeridas})};
}

std::string avisoDeCadenciaDeCamara(double cpsCamara, const Lienzo& l) {
    const double cps = l.fpsD > 0 ? static_cast<double>(l.fpsN) / l.fpsD : 0;
    if (cpsCamara <= 0 || cps <= 0) return {};
    const double dif = std::fabs(cpsCamara - cps);
    // Iguales (la del modo viene redondeada) o lejos (60 en 30: tira uno de cada dos, a propósito).
    if (dif < 0.0005 * cps || dif > 0.02 * cps) return {};
    const double cadaS = 1.0 / dif;
    return ba::i18n::llenar(traducir("motor", "la cámara da %1 cps y el lienzo es de %2: %3 un cuadro cada %4 s (un salto en "
                                              "los paneos). Un lienzo de %1 o un modo de la cámara de %2 lo evitan"),
                            {cpsLegibles(cpsCamara), cpsLegibles(cps),
                             cpsCamara < cps ? traducir("motor", "se repite") : traducir("motor", "se tira"),
                             std::to_string(static_cast<int>(std::lround(cadaS)))});
}

std::string capsColorDelLienzo(const Lienzo& l) {
    const bool diez = l.diezBits || l.color == "bt2100-pq" || l.color == "bt2100-hlg";
    return std::string("video/x-raw,format=") + (diez ? "P010_10LE" : "NV12") + ",colorimetry=" + colorimetriaDelLienzo(l);
}

namespace {
std::string& colorSalida() {
    static std::string c = "bt709";
    return c;
}
} // namespace

void fijarColorSalida(const Lienzo& l) { colorSalida() = colorimetriaDelLienzo(l); }

std::string comoTexto(const json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
    if (v.is_number_integer()) return std::to_string(v.get<long long>());
    if (v.is_number()) {
        char b[64];
        std::snprintf(b, sizeof b, "%.6g", v.get<double>());
        for (char* c = b; *c; ++c)
            if (*c == ',') *c = '.'; // sin locale
        return b;
    }
    return {};
}

std::vector<Filtro> leerFiltros(const json& lista) {
    std::vector<Filtro> out;
    if (!lista.is_array()) return out;
    for (std::size_t i = 0; i < lista.size(); ++i) {
        const json& x = lista[i];
        if (!x.is_object()) continue;
        Filtro f;
        f.id = x.value("id", std::string());
        f.elemento = x.value("elemento", std::string());
        f.memoria = x.value("memoria", std::string());
        f.saleEnSistema = x.contains("memoria_salida") && x.value("memoria_salida", std::string("x")).empty();
        if (f.id.empty()) f.id = std::to_string(i);
        f.nombre = f.id;
        for (char& c : f.nombre)
            if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
        const json pr = x.value("propiedades", json::object());
        for (auto it = pr.begin(); pr.is_object() && it != pr.end(); ++it) {
            const std::string v = comoTexto(it.value());
            if (!it.value().is_string() || !v.empty()) f.props.emplace_back(it.key(), v);
        }
        if (!f.elemento.empty()) out.push_back(std::move(f));
    }
    nombresUnicos(out);
    return out;
}

void nombresUnicos(std::vector<Filtro>& v) {
    // Limpio, «eq-1» y «eq.1» quedan iguales (y dos sin id, en dos listas, «0»): el
    // segundo elemento no entraba al pipeline. «_antes» es de la derivación (cadenaDe).
    std::set<std::string> usados;
    for (Filtro& f : v) {
        std::string n = f.nombre;
        if (n.size() >= 6 && n.compare(n.size() - 6, 6, "_antes") == 0) n += "_f";
        const std::string base = n;
        for (int i = 2; usados.count(n) > 0; ++i) n = base + "_" + std::to_string(i);
        f.nombre = n;
        usados.insert(n);
    }
}

namespace {
/// La especificación de una propiedad del elemento (sin instanciarlo).
GParamSpec* especDe(const std::string& elemento, const std::string& prop) {
    asegurarElemento(elemento);
    GstElementFactory* fac = gst_element_factory_find(elemento.c_str());
    if (fac == nullptr) return nullptr;
    GType t = gst_element_factory_get_element_type(fac);
    if (t == 0) {
        auto* cargada = GST_ELEMENT_FACTORY(gst_plugin_feature_load(GST_PLUGIN_FEATURE(fac)));
        if (cargada != nullptr) {
            t = gst_element_factory_get_element_type(cargada);
            gst_object_unref(cargada);
        }
    }
    gst_object_unref(fac);
    if (t == 0) return nullptr;
    auto* k = static_cast<GObjectClass*>(g_type_class_ref(t));
    GParamSpec* ps = g_object_class_find_property(k, prop.c_str());
    g_type_class_unref(k);
    return ps;
}
} // namespace

bool tienePropiedad(const std::string& fabrica, const std::string& prop) { return especDe(fabrica, prop) != nullptr; }

std::string firmaDe(const std::vector<Filtro>& v, const std::vector<Filtro>& a, bool alfa) {
    std::string r = alfa ? "A|" : "|";
    for (const auto* l : {&v, &a}) {
        for (const auto& f : *l) {
            r += f.id + "=" + f.elemento + "@" + f.memoria + "{";
            for (const auto& [k, val] : f.props) {
                GParamSpec* ps = especDe(f.elemento, k);
                if (ps != nullptr && (ps->flags & GST_PARAM_MUTABLE_PLAYING) != 0) continue;
                r += k + ":" + val + ";";
            }
            r += "}";
        }
        r += "#";
    }
    return r;
}

void ponerPropiedades(GstElement* e, const Filtro& f, std::vector<std::string>* avisos) {
    for (const auto& [k, v] : f.props) {
        GParamSpec* ps = g_object_class_find_property(G_OBJECT_GET_CLASS(e), k.c_str());
        if (ps == nullptr || (ps->flags & G_PARAM_WRITABLE) == 0) {
            if (avisos != nullptr) avisos->push_back(llenar(traducir("motor", "%1: no tiene la propiedad «%2»"), {f.elemento, k}));
            continue;
        }
        gst_util_set_object_arg(G_OBJECT(e), k.c_str(), v.c_str());
    }
}

bool ponerEnVivo(GstElement* pipeline, const std::vector<Filtro>& v, const char* prefijo) {
    bool todas = true;
    for (const auto& f : v) {
        const std::string n = prefijo + f.nombre;
        GstElement* e = gst_bin_get_by_name(GST_BIN(pipeline), n.c_str());
        if (e == nullptr) {
            todas = false;
            continue;
        }
        ponerPropiedades(e, f, nullptr);
        gst_object_unref(e);
    }
    return todas;
}

bool hayFabrica(const std::string& elemento) { return asegurarElemento(elemento); }

namespace {
/// ¿La fábrica tiene todas esas propiedades? (para cambiar un filtro por su par de GL)
bool tieneLasPropiedades(const std::string& fabrica, const std::vector<std::pair<std::string, std::string>>& props) {
    GstElementFactory* f = gst_element_factory_find(fabrica.c_str());
    if (f == nullptr) return false;
    GstPluginFeature* cargada = gst_plugin_feature_load(GST_PLUGIN_FEATURE(f));
    gst_object_unref(f);
    if (cargada == nullptr) return false;
    const GType t = gst_element_factory_get_element_type(GST_ELEMENT_FACTORY(cargada));
    gst_object_unref(cargada);
    if (t == 0) return false;
    auto* k = static_cast<GObjectClass*>(g_type_class_ref(t));
    bool todas = true;
    for (const auto& [n, v] : props)
        if (g_object_class_find_property(k, n.c_str()) == nullptr) todas = false;
    g_type_class_unref(k);
    return todas;
}
/// Cómo se sube a cada memoria de placa y cómo se baja de ella (lo usan cadenaDe y llevarA).
const std::map<std::string, std::pair<const char*, const char*>>& puentesDeMemoria() {
    static const std::map<std::string, std::pair<const char*, const char*>> kMemorias{
        {"CUDAMemory", {"cudaupload ! cudaconvertscale", "cudadownload"}},
        {"GLMemory", {"glupload ! glcolorconvert", "gldownload"}},
        {"D3D11Memory", {"d3d11upload ! d3d11convert", "d3d11download"}},
        {"D3D12Memory", {"d3d12upload ! d3d12convert", "d3d12download"}}};
    return kMemorias;
}
} // namespace

/// La memoria de placa que pide un elemento que no acepta la de sistema (glshader:
/// GLMemory; d3d12…: D3D12Memory). "" si acepta la de sistema (o no se sabe).
std::string memoriaPropia(const std::string& fabrica, GstPadDirection dir) {
    GstElementFactory* f = gst_element_factory_find(fabrica.c_str());
    if (f == nullptr) return {};
    bool sistema = false;
    std::string placa;
    for (const GList* l = gst_element_factory_get_static_pad_templates(f); l != nullptr; l = l->next) {
        auto* t = static_cast<GstStaticPadTemplate*>(l->data);
        if (t->direction != dir) continue;
        GstCaps* c = gst_static_caps_get(&t->static_caps);
        if (gst_caps_is_any(c)) sistema = true;
        for (guint i = 0; i < gst_caps_get_size(c); ++i) {
            GstCapsFeatures* ft = gst_caps_get_features(c, i);
            bool esPlaca = false;
            for (const char* m : {"GLMemory", "D3D12Memory", "D3D11Memory", "CUDAMemory"})
                if (ft != nullptr && gst_caps_features_contains(ft, (std::string("memory:") + m).c_str())) {
                    esPlaca = true;
                    if (placa.empty()) placa = m;
                }
            if (!esPlaca) sistema = true;
        }
        gst_caps_unref(c);
    }
    gst_object_unref(f);
    return sistema ? std::string() : placa;
}

std::string cadenaDe(const std::vector<Filtro>& v, const char* conv, const char* prefijo,
                     std::vector<std::string>& avisos, bool desdeGpu, Derivacion* derivar) {
    std::string r;
    if (derivar != nullptr) derivar->ramas.clear();
    // La memoria del motor (GLMemory o D3D12Memory) y dónde está el video en este punto.
    const std::string memMotor = !desdeGpu ? "" : gpu() == Gpu::D3D12 ? "D3D12Memory" : "GLMemory";
    bool enGpu = desdeGpu;
    for (const auto& f0 : v) {
        if (!hayFabrica(f0.elemento)) {
            avisos.push_back(llenar(traducir("motor", "no está el elemento «%1» (filtro %2): pasa sin él"), {f0.elemento, f0.id}));
            continue;
        }
        // En la GPU, el par del elemento para esa memoria si lo tiene (baptz → baptzgl,
        // y los de GStreamer que tienen el suyo) y si entiende todas sus propiedades.
        Filtro f = f0;
        if (desdeGpu && f.memoria.empty()) {
            static const std::map<std::string, std::string> kParesGl{{"videobalance", "glcolorbalance"},
                                                                     {"videoflip", "glvideoflip"}};
            std::string par;
            if (memMotor == "GLMemory") {
                const auto i = kParesGl.find(f.elemento);
                par = i != kParesGl.end() ? i->second : f.elemento + "gl";
            } else {
                // (d3d12convert tiene brillo/contraste/saturación, pero en la PC con AMD dio
                // otro color: videobalance y bacolor siguen en la CPU.)
                par = f.elemento + "d3d12";
            }
            if (hayFabrica(par) && tieneLasPropiedades(par, f.props)) {
                f.elemento = par;
                f.memoria = memMotor;
            }
        }
        // Uno que solo trabaja en la placa (una tarjeta «gst» con glshader): con su memoria.
        if (f.memoria.empty()) f.memoria = memoriaPropia(f.elemento);
        // Un elemento que trabaja en la placa: subir antes y bajar después (si ya
        // viene en esa memoria, la subida pasa de largo: sin copias).
        const auto& kMemorias = puentesDeMemoria();
        const auto m = kMemorias.find(f.memoria);
        bool hayPuente = m != kMemorias.end();
        if (hayPuente) {
            const std::string sube = m->second.first;
            const std::string primero = sube.substr(0, sube.find(' '));
            hayPuente = hayFabrica(primero) && hayFabrica(m->second.second);
            if (!hayPuente)
                avisos.push_back(llenar(traducir("motor", "no hay %1 para darle %2 a «%3»: va en memoria de sistema"),
                                        {primero, f.memoria, f.elemento}));
        }
        const std::string elem = f.elemento + " name=" + prefijo + f.nombre + " ! ";
        // La toma tal como llega a este filtro, para otro productor (ver Derivacion).
        if (derivar != nullptr && derivar->ramas.empty() && f.nombre == derivar->antesDe && !derivar->productor.empty()) {
            const std::string tee = std::string(prefijo) + f.nombre + "_antes";
            // Una cola (la del último cuadro, sin demora) también en la rama de siempre: sin ella el
            // tee le pasaba arriba el pool de esta rama y la otra se quedaba con su último cuadro;
            // con una fuente de pocos cuadros (el canal de un invitado vacío: la placa a 5 cps) la
            // rama principal esperaba un búfer libre para siempre (pasaba UN cuadro por rearme).
            const std::string cola = "queue leaky=downstream max-size-buffers=" + std::to_string(std::max(1, derivar->cuadros)) +
                                     " max-size-time=0 max-size-bytes=0 ! ";
            r += "tee name=" + tee + " allow-not-linked=true ! " + cola;
            derivar->ramas = " " + tee + ". ! " + cola + "intersink name=" + tee + "_sale producer-name=" +
                             entreComillas(derivar->productor) + " sync=false event-types=\"<>\"";
        }
        if (desdeGpu) {
            if (hayPuente && f.memoria == memMotor) {
                // En la memoria del motor: si ya está ahí, sin puente.
                r += (enGpu ? std::string() : std::string(m->second.first) + " ! video/x-raw(memory:" + memMotor + "),format=RGBA ! ") + elem;
                enGpu = !f.saleEnSistema;
            } else {
                if (enGpu) r += std::string(memMotor == "D3D12Memory" ? "d3d12download" : "gldownload") + " ! ";
                r += hayPuente ? std::string(m->second.first) + " ! " + elem +
                                     (f.saleEnSistema ? std::string() : std::string(m->second.second) + " ! ")
                               : std::string(conv) + " ! " + elem;
                enGpu = false;
            }
        } else if (hayPuente) {
            r += std::string(m->second.first) + " ! " + elem +
                 (f.saleEnSistema ? std::string() : std::string(m->second.second) + " ! ");
        } else {
            r += std::string(conv) + " ! " + elem;
        }
    }
    return r;
}

std::string entreComillas(const std::string& v) {
    std::string r = "\"";
    for (char c : v) {
        if (c == '\\' || c == '"') r += '\\';
        r += c;
    }
    return r + "\"";
}

#if defined(__linux__)
namespace {
/// /dev/videoN cambia al reenchufar: el enlace estable de /dev/v4l/by-id.
std::string idEstableV4l2(const std::string& dev) {
    std::error_code ec;
    const std::filesystem::path dir("/dev/v4l/by-id");
    if (dev.rfind("/dev/video", 0) != 0 || !std::filesystem::is_directory(dir, ec)) return dev;
    const auto real = std::filesystem::canonical(dev, ec);
    if (ec) return dev;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (std::filesystem::canonical(e.path(), ec) == real && e.path().string().find("index0") != std::string::npos)
            return e.path().string();
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (std::filesystem::canonical(e.path(), ec) == real) return e.path().string();
    return dev;
}
} // namespace
#endif

std::string idDeCamara(GstDevice* dev, GstElement* e) {
    std::string id;
#if defined(__APPLE__)
    (void)e;
    if (GstStructure* p = gst_device_get_properties(dev)) {
        if (const gchar* u = gst_structure_get_string(p, "avf.unique_id")) id = u;
        gst_structure_free(p);
    }
#else
    (void)dev;
#if defined(_WIN32)
    const char* prop = "device-path";
#else
    const char* prop = "device";
#endif
    if (e != nullptr && g_object_class_find_property(G_OBJECT_GET_CLASS(e), prop) != nullptr) {
        gchar* v = nullptr;
        g_object_get(e, prop, &v, nullptr);
        if (v != nullptr) id = v;
        g_free(v);
    }
#if defined(__linux__)
    id = idEstableV4l2(id);
#endif
#endif
    return id;
}

bool camaraUsable(GstElement* e) {
    if (e == nullptr) return false;
#if defined(_WIN32)
    GstElementFactory* f = gst_element_get_factory(e);
    return f != nullptr && std::string(GST_OBJECT_NAME(f)) == "mfvideosrc";
#else
    return true;
#endif
}

bool mismaCamara(const std::string& a, const std::string& b) {
    if (a == b) return true;
#if defined(_WIN32)
    // Hasta el último «#{» (la categoría), sin distinguir mayúsculas.
    const auto instancia = [](const std::string& s) {
        const auto p = s.rfind("#{");
        std::string r = p == std::string::npos ? s : s.substr(0, p);
        for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    };
    return a.rfind("#{") != std::string::npos && instancia(a) == instancia(b);
#else
    return false;
#endif
}

const char* propiedadDeDispositivo() {
#if defined(__APPLE__)
    return "unique-id";
#else
    return "device";
#endif
}

std::string idDeMicrofono(GstElement* e) {
    if (e == nullptr) return {};
    const char* prop = propiedadDeDispositivo();
    if (g_object_class_find_property(G_OBJECT_GET_CLASS(e), prop) == nullptr) return {};
    gchar* v = nullptr;
    g_object_get(e, prop, &v, nullptr);
    std::string id = v != nullptr ? v : "";
    g_free(v);
    return id;
}


std::string origenDeCamara(const std::string& id, const std::string& modo, const Lienzo& lienzo, nlohmann::json* elegido) {
    std::string o;
    ModoVideo m;
    std::string porque;
    GstDeviceMonitor* mon = gst_device_monitor_new();
    gst_device_monitor_add_filter(mon, "Video/Source", nullptr);
    if (gst_device_monitor_start(mon)) {
        resondearSinAviso(); // lo enchufado con la app abierta
        GList* lista = gst_device_monitor_get_devices(mon);
        for (GList* l = lista; l != nullptr && o.empty(); l = l->next) {
            auto* dev = GST_DEVICE(l->data);
            GstElement* e = gst_device_create_element(dev, nullptr);
            const bool es = camaraUsable(e) && ((id.empty() || id == "default") || mismaCamara(idDeCamara(dev, e), id));
            if (es && e != nullptr) {
#if defined(__APPLE__)
                // El índice, contado como lo cuenta avfvideosrc (por su uniqueID): el del
                // dispositivo de GStreamer a veces viene en otro orden y abría OTRA cámara
                // (con la Kandao enchufada, «Kandao» mostraba la FaceTime y al revés).
                gint indice = -1;
                if (GstStructure* pr = gst_device_get_properties(dev)) {
                    if (const gchar* uid = gst_structure_get_string(pr, "avf.unique_id")) indice = indiceCamaraMac(uid);
                    gst_structure_free(pr);
                }
                if (indice < 0) g_object_get(e, "device-index", &indice, nullptr);
                if (indice >= 0) o = "avfvideosrc device-index=" + std::to_string(indice);
#elif defined(_WIN32)
                o = "mfvideosrc device-path=" + entreComillas(idDeCamara(dev, e));
#else
                o = "v4l2src device=" + entreComillas(idDeCamara(dev, e));
#endif
                if (!o.empty()) {
                    // El modo: el guardado (si la cámara lo sigue dando) o el que conviene para el lienzo.
                    GstCaps* caps = gst_device_get_caps(dev);
                    const auto modos = modosDe(caps);
                    if (caps != nullptr) gst_caps_unref(caps);
                    if (!modo.empty()) {
                        m = modoGuardado(modos, modo);
                        porque = m.ancho > 0 ? traducir("motor", "el elegido a mano")
                                             : llenar(traducir("motor", "el elegido a mano (%1) ya no está: el que conviene"), {modo});
                    }
                    if (m.ancho <= 0) {
                        std::string p;
                        m = elegirModo(modos, {lienzo.ancho, lienzo.alto,
                                               lienzo.fpsD > 0 ? static_cast<double>(lienzo.fpsN) / lienzo.fpsD : 30.0},
                                       &p);
                        porque = porque.empty() ? p : porque + ": " + p;
                    }
                }
            }
            if (e != nullptr) gst_object_unref(e);
        }
        g_list_free_full(lista, gst_object_unref);
        gst_device_monitor_stop(mon);
    }
    gst_object_unref(mon);
    if (o.empty()) return {};
    o += cadenaDeModo(m); // sin modo (la cámara no dijo nada): que negocie GStreamer
    if (elegido != nullptr) {
        *elegido = m.ancho > 0 ? m.json() : nlohmann::json::object();
        (*elegido)["porque"] = m.ancho > 0 ? porque : traducir("motor", "la cámara no anuncia sus modos: negocia GStreamer");
        (*elegido)["automatico"] = modo.empty();
    }
    return o;
}

// --- Vigía de dispositivos ----------------------------------------------------------

namespace {
std::string claveDeDispositivo(GstDevice* d) {
    std::string k;
    if (gchar* c = gst_device_get_device_class(d)) {
        k += c;
        g_free(c);
    }
    k += '|';
    if (gchar* n = gst_device_get_display_name(d)) {
        k += n;
        g_free(n);
    }
    k += '|';
    if (GstStructure* p = gst_device_get_properties(d)) {
        gchar* t = gst_structure_to_string(p);
        k += t;
        g_free(t);
        gst_structure_free(p);
    }
    return k;
}
} // namespace

void resondearSinAviso() {
    // Nunca se destruye: al salir del proceso, un mutex estático destruido mientras el hilo
    // del Vigía lo usa es «mutex lock failed» y SIGSEGV (pasó al cerrar, 2026-10-20).
    static auto* mu = new std::mutex;
    std::lock_guard<std::mutex> l(*mu);
    GList* fabricas = gst_device_provider_factory_list_get_device_providers(GST_RANK_NONE);
    for (GList* f = fabricas; f != nullptr; f = f->next) {
        GstDeviceProvider* p = gst_device_provider_factory_get(GST_DEVICE_PROVIDER_FACTORY(f->data));
        if (p == nullptr) continue;
        GstDeviceProviderClass* k = GST_DEVICE_PROVIDER_GET_CLASS(p);
        // Solo los que no vigilan solos y están prendidos (si no, ya sondean al listar).
        if (gst_device_provider_can_monitor(p) || k->probe == nullptr || !gst_device_provider_is_started(p)) {
            gst_object_unref(p);
            continue;
        }
        GList* viejos = gst_device_provider_get_devices(p); // la lista guardada
        GList* nuevos = k->probe(p);
        std::set<std::string> kv, kn;
        for (GList* d = viejos; d != nullptr; d = d->next) kv.insert(claveDeDispositivo(GST_DEVICE(d->data)));
        for (GList* d = nuevos; d != nullptr; d = d->next) kn.insert(claveDeDispositivo(GST_DEVICE(d->data)));
        if (kv != kn) {
            // Se reemplaza entera: el índice (device-index) de las que siguen puede haber corrido.
            for (GList* d = viejos; d != nullptr; d = d->next) gst_device_provider_device_remove(p, GST_DEVICE(d->data));
            for (GList* d = nuevos; d != nullptr; d = d->next) gst_device_provider_device_add(p, GST_DEVICE(d->data));
            g_list_free(nuevos); // device_add se quedó con la referencia (flotante)
        } else {
            for (GList* d = nuevos; d != nullptr; d = d->next) gst_object_ref_sink(d->data);
            g_list_free_full(nuevos, gst_object_unref);
        }
        g_list_free_full(viejos, gst_object_unref);
        gst_object_unref(p);
    }
    gst_plugin_feature_list_free(fabricas);
}

Vigia& Vigia::el() {
    static Vigia* v = new Vigia(); // vive lo que el proceso
    return *v;
}

void Vigia::anotar(GstDevice* dev, bool esta) {
    GstElement* e = gst_device_create_element(dev, nullptr);
    const bool esVideo = gst_device_has_classes(dev, "Video/Source");
    const bool esSalida = gst_device_has_classes(dev, "Audio/Sink");
    const std::string id = esVideo ? (camaraUsable(e) ? idDeCamara(dev, e) : std::string()) : idDeMicrofono(e);
    if (e != nullptr) gst_object_unref(e);
    if (id.empty()) return;
    std::string nombre;
    if (esSalida && esta) {
        gchar* n = gst_device_get_display_name(dev);
        nombre = n != nullptr ? n : id;
        g_free(n);
    }
    std::lock_guard<std::mutex> l(mu_);
    auto& conjunto = esVideo ? video_ : esSalida ? salidas_ : audio_;
    if (esta)
        conjunto.insert(id);
    else
        conjunto.erase(id);
    if (esSalida) {
        if (esta)
            nombresSalida_[id] = nombre;
        else
            nombresSalida_.erase(id);
    }
}

std::vector<std::pair<std::string, std::string>> Vigia::salidasDeAudio() {
    revisar();
    std::lock_guard<std::mutex> l(mu_);
    return {nombresSalida_.begin(), nombresSalida_.end()};
}

void Vigia::revisar() {
    std::call_once(hilo_, [this]() {
        hiloVigia_ = std::thread([this]() {
            ba::platform::nombrarHilo("motor-vigia");
            vigilar();
            std::lock_guard<std::mutex> l(mu_);
            termino_ = true;
            arranco_.notify_all();
        });
        // Al salir, que pare y se lo espere: suelto, seguía usando GStreamer y lo estático
        // mientras el proceso se desarmaba.
        std::atexit([]() { Vigia::el().parar(); });
    });
}

void Vigia::parar() {
    salir_ = true;
    if (!hiloVigia_.joinable()) return;
    bool termino = false;
    {
        // Menos que lo que espera el lanzador un latido (8 s) antes de darlo por colgado.
        std::unique_lock<std::mutex> l(mu_);
        termino = arranco_.wait_for(l, std::chrono::seconds(4), [this]() { return termino_; });
    }
    if (termino)
        hiloVigia_.join();
    else
        hiloVigia_.detach();
}

void Vigia::vigilar() {
    // macOS: enumerar el audio abre las placas, y sin el permiso contestado eso no vuelve.
    const bool espero = !permisoContestado(Permiso::Microfono);
    while (!salir_.load() && !permisoContestado(Permiso::Microfono)) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (salir_.load()) return;
    GstDeviceMonitor* mon = gst_device_monitor_new();
    gst_device_monitor_add_filter(mon, "Audio/Source", nullptr);
    gst_device_monitor_add_filter(mon, "Video/Source", nullptr);
    gst_device_monitor_add_filter(mon, "Audio/Sink", nullptr); // la escucha (vuelve a su placa)
    const bool anda = gst_device_monitor_start(mon);
    if (anda) {
        GList* lista = gst_device_monitor_get_devices(mon);
        for (GList* l = lista; l != nullptr; l = l->next) anotar(GST_DEVICE(l->data), true);
        g_list_free_full(lista, gst_object_unref);
    }
    {
        std::lock_guard<std::mutex> l(mu_);
        listo_ = true;
        sinMonitor_ = !anda;
    }
    if (espero) ++generacion_; // lo que esperaba su dispositivo se arma ahora
    arranco_.notify_all();
    if (!anda) {
        gst_object_unref(mon);
        return; // sin monitor: hay() dice que sí a todo
    }
    // Hasta que el proceso sale (parar). Los avisos, apenas llegan; lo que se enchufó en los
    // proveedores que no avisan, cada 3 s.
    GstBus* bus = gst_device_monitor_get_bus(mon);
    std::int64_t ultimoSondeo = g_get_monotonic_time();
    while (!salir_.load()) {
        if (g_get_monotonic_time() - ultimoSondeo > 3'000'000) {
            ultimoSondeo = g_get_monotonic_time();
            resondearSinAviso();
        }
        bool cambio = false;
        for (GstMessage* m = gst_bus_timed_pop(bus, 200 * GST_MSECOND); m != nullptr; m = gst_bus_pop(bus)) {
            GstDevice* dev = nullptr;
            if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_DEVICE_ADDED) {
                gst_message_parse_device_added(m, &dev);
                anotar(dev, true);
                cambio = true;
            } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_DEVICE_REMOVED) {
                gst_message_parse_device_removed(m, &dev);
                anotar(dev, false);
                cambio = true;
            }
            if (dev != nullptr) gst_object_unref(dev);
            gst_message_unref(m);
        }
        if (cambio) ++generacion_;
    }
    gst_object_unref(bus);
    gst_device_monitor_stop(mon);
    gst_object_unref(mon);
}

bool Vigia::haySalida(const std::string& id) {
    revisar();
    std::lock_guard<std::mutex> l(mu_);
    return !listo_ || sinMonitor_ || salidas_.count(id) > 0;
}

bool Vigia::hay(bool esVideo, const std::string& id, bool esperar) {
    revisar();
    std::unique_lock<std::mutex> l(mu_);
    const auto espera = esperar ? std::chrono::seconds(3) : std::chrono::seconds(0);
    if (!arranco_.wait_for(l, espera, [this]() { return listo_; }) || sinMonitor_) return true;
    if (!esVideo) return audio_.count(id) > 0;
    for (const auto& v : video_)
        if (mismaCamara(v, id)) return true;
    return false;
}

// --- Archivos ------------------------------------------------------------------------

bool queTieneElArchivo(const std::string& uri, bool& video, bool& audio, std::string& error) {
    video = audio = false;
    GError* e = nullptr;
    GstDiscoverer* d = gst_discoverer_new(5 * GST_SECOND, &e);
    if (d == nullptr) {
        error = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "no se pudo mirar el archivo");
        if (e != nullptr) g_error_free(e);
        return false;
    }
    GstDiscovererInfo* info = gst_discoverer_discover_uri(d, uri.c_str(), &e);
    bool ok = info != nullptr && gst_discoverer_info_get_result(info) == GST_DISCOVERER_OK;
    if (ok) {
        GList* v = gst_discoverer_info_get_video_streams(info);
        GList* a = gst_discoverer_info_get_audio_streams(info);
        video = v != nullptr; // una imagen sola cuenta como video (un cuadro)
        audio = a != nullptr;
        gst_discoverer_stream_info_list_free(v);
        gst_discoverer_stream_info_list_free(a);
        ok = video || audio;
        if (!ok) error = traducir("motor", "el archivo no tiene video ni audio");
    } else {
        error = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "no se pudo leer el archivo");
    }
    if (e != nullptr) g_error_free(e);
    if (info != nullptr) gst_discoverer_info_unref(info);
    g_object_unref(d);
    return ok;
}

json describirCaps(GstCaps* c) {
    GstVideoInfo info;
    if (c == nullptr || !gst_video_info_from_caps(&info, c)) return json::object();
    const int fn = GST_VIDEO_INFO_FPS_N(&info), fd = GST_VIDEO_INFO_FPS_D(&info);
    const int pn = GST_VIDEO_INFO_PAR_N(&info), pd = GST_VIDEO_INFO_PAR_D(&info);
    const GstVideoColorimetry& k = GST_VIDEO_INFO_COLORIMETRY(&info);
    const char* matriz = k.matrix == GST_VIDEO_COLOR_MATRIX_BT601    ? "BT.601"
                         : k.matrix == GST_VIDEO_COLOR_MATRIX_BT709  ? "BT.709"
                         : k.matrix == GST_VIDEO_COLOR_MATRIX_BT2020 ? "BT.2020"
                         : k.matrix == GST_VIDEO_COLOR_MATRIX_RGB    ? "RGB"
                                                                     : "sin declarar";
    return {{"formato", gst_video_format_to_string(GST_VIDEO_INFO_FORMAT(&info))},
            {"ancho", GST_VIDEO_INFO_WIDTH(&info)},
            {"alto", GST_VIDEO_INFO_HEIGHT(&info)},
            {"fps", fn > 0 && fd > 0 ? static_cast<double>(fn) / fd : 0.0},
            {"fps_variable", fn == 0},
            {"entrelazado", static_cast<bool>(GST_VIDEO_INFO_IS_INTERLACED(&info))},
            {"pixel", pn == pd ? std::string("cuadrado") : std::to_string(pn) + "/" + std::to_string(pd) + " (no cuadrado)"},
            {"matriz", matriz},
            {"rango", k.range == GST_VIDEO_COLOR_RANGE_0_255    ? "completo"
                      : k.range == GST_VIDEO_COLOR_RANGE_16_235 ? "limitado"
                                                                : "sin declarar"},
            {"hdr", k.transfer == GST_VIDEO_TRANSFER_SMPTE2084 || k.transfer == GST_VIDEO_TRANSFER_ARIB_STD_B67}};
}

void sinPrecarga(GstElement* sale) {
    if (!GST_IS_BIN(sale)) return;
    GstIterator* it = gst_bin_iterate_sinks(GST_BIN(sale));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        if (auto* el = GST_ELEMENT(g_value_get_object(&v)); GST_IS_BASE_SINK(el)) gst_base_sink_set_async_enabled(GST_BASE_SINK(el), FALSE);
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
}

void sinRelojPropio(GstElement* pipeline) {
    GstIterator* it = gst_bin_iterate_recurse(GST_BIN(pipeline));
    if (it == nullptr) return;
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* e = GST_ELEMENT(g_value_get_object(&v));
        if (g_object_class_find_property(G_OBJECT_GET_CLASS(e), "provide-clock") != nullptr)
            g_object_set(e, "provide-clock", FALSE, nullptr);
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
}

namespace {
// LA DERIVA DE CADA PLACA (docs/arquitectura/04-plan-unificado.md, F2-10). Lo que mide
// el sondeo de abajo (cuántas ppm se aparta la placa del reloj del estudio y cuántas
// veces hubo que reanclar su hora) y, si está, el `baderiva` que la corrige. Se publica
// en `sistema_recursos` (derivaDePlacas): una placa que deriva mucho, o dos que
// deberían estar enganchadas (word clock, PTP) y no lo están, se ven antes del evento.
struct EstadoPlaca {
    std::string entrada, dispositivo;
    std::atomic<double> ppm{0};         ///< de la placa cruda (lo que contó contra el reloj)
    std::atomic<guint64> reanclajes{0}; ///< los del sondeo: los saltos que habría sin corregir
    std::atomic<double> medidoS{0};     ///< sobre cuántos segundos se midió la ppm
    std::atomic<int> hz{0};             ///< la frecuencia que da la placa (F4-07: ¿está a 48 kHz?)
    GWeakRef deriva;                    ///< el baderiva de esta placa (si hay)
    EstadoPlaca() { g_weak_ref_init(&deriva, nullptr); }
    ~EstadoPlaca() { g_weak_ref_clear(&deriva); }
};
std::mutex& placasMu() {
    static auto* m = new std::mutex;
    return *m;
}
std::vector<std::weak_ptr<EstadoPlaca>>& placas() {
    static auto* v = new std::vector<std::weak_ptr<EstadoPlaca>>;
    return *v;
}

// La hora de captura de una fuente de audio, contada por muestras desde el primer bloque
// (no tiembla) y anclada al reloj del pipeline (el del estudio); si se aleja más de
// kReanclarNs de lo que da el reloj, se reancla (la placa y el reloj derivan un poco).
// Con `baderiva` detrás, este sello ya no llega al programa (baderiva pone el suyo, sin
// saltos): queda como medición de la placa cruda.
struct HoraAudio {
    GstClockTime ancla = GST_CLOCK_TIME_NONE; ///< la hora del primer bloque desde el último anclaje
    guint64 muestras = 0;                     ///< las que pasaron desde el anclaje
    GstClockTime desde = GST_CLOCK_TIME_NONE; ///< para la ppm: la hora del primer bloque de todos
    guint64 total = 0;                        ///< y las muestras desde ahí
    std::shared_ptr<EstadoPlaca> placa;
    static constexpr GstClockTime kReanclarNs = 50 * GST_MSECOND;
};

GstPadProbeReturn ponerHoraAudio(GstPad* pad, GstPadProbeInfo* info, gpointer d) {
    auto* h = static_cast<HoraAudio*>(d);
    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
    GstElement* e = gst_pad_get_parent_element(pad);
    if (b == nullptr || e == nullptr) {
        if (e != nullptr) gst_object_unref(e);
        return GST_PAD_PROBE_OK;
    }
    GstClock* reloj = gst_element_get_clock(e);
    const GstClockTime base = gst_element_get_base_time(e);
    gst_object_unref(e);
    if (reloj == nullptr) return GST_PAD_PROBE_OK;
    const GstClockTime ahora = gst_clock_get_time(reloj);
    gst_object_unref(reloj);
    gint rate = 0, bytesPorMuestra = 0;
    if (GstCaps* c = gst_pad_get_current_caps(pad)) {
        GstAudioInfo ai;
        if (gst_audio_info_from_caps(&ai, c)) {
            rate = GST_AUDIO_INFO_RATE(&ai);
            bytesPorMuestra = GST_AUDIO_INFO_BPF(&ai);
        }
        gst_caps_unref(c);
    }
    if (rate <= 0 || bytesPorMuestra <= 0 || ahora < base) return GST_PAD_PROBE_OK;
    const guint64 n = gst_buffer_get_size(b) / static_cast<guint64>(bytesPorMuestra);
    const GstClockTime dur = gst_util_uint64_scale(n, GST_SECOND, static_cast<guint64>(rate));
    const GstClockTime real = ahora - base > dur ? ahora - base - dur : 0; // cuándo empezó a capturarse
    GstClockTime pts = GST_CLOCK_TIME_IS_VALID(h->ancla)
                           ? h->ancla + gst_util_uint64_scale(h->muestras, GST_SECOND, static_cast<guint64>(rate))
                           : GST_CLOCK_TIME_NONE;
    if (!GST_CLOCK_TIME_IS_VALID(pts) || (pts > real ? pts - real : real - pts) > HoraAudio::kReanclarNs) {
        if (GST_CLOCK_TIME_IS_VALID(pts) && h->placa) h->placa->reanclajes.fetch_add(1);
        h->ancla = real;
        h->muestras = 0;
        pts = real;
    }
    h->muestras += n;
    if (h->placa) h->placa->hz.store(rate, std::memory_order_relaxed);
    // La ppm de la placa cruda: lo que contó contra lo que pasó en el reloj desde el
    // primer bloque (el temblor de la llegada pesa cada vez menos). Desde un minuto.
    if (!GST_CLOCK_TIME_IS_VALID(h->desde)) h->desde = real;
    h->total += n;
    const double transcurrido = static_cast<double>(real + dur - h->desde) / GST_SECOND;
    if (h->placa && transcurrido >= 60) {
        h->placa->ppm = (static_cast<double>(h->total) / rate / transcurrido - 1.0) * 1e6;
        h->placa->medidoS = transcurrido;
    }
    b = gst_buffer_make_writable(b);
    GST_PAD_PROBE_INFO_DATA(info) = b;
    GST_BUFFER_PTS(b) = pts;
    GST_BUFFER_DTS(b) = GST_CLOCK_TIME_NONE;
    GST_BUFFER_DURATION(b) = dur;
    return GST_PAD_PROBE_OK;
}

/// El texto de una propiedad cualquiera (el `device` es un número en osxaudiosrc y un
/// texto en wasapi2src o pulsesrc), o "".
std::string propiedadComoTexto(GstElement* e, const char* nombre) {
    GParamSpec* ps = g_object_class_find_property(G_OBJECT_GET_CLASS(e), nombre);
    if (ps == nullptr || !g_value_type_transformable(ps->value_type, G_TYPE_STRING)) return {};
    GValue v = G_VALUE_INIT, t = G_VALUE_INIT;
    g_value_init(&v, ps->value_type);
    g_object_get_property(G_OBJECT(e), nombre, &v);
    g_value_init(&t, G_TYPE_STRING);
    std::string out;
    if (g_value_transform(&v, &t) && g_value_get_string(&t) != nullptr) out = g_value_get_string(&t);
    g_value_unset(&v);
    g_value_unset(&t);
    return out;
}

/// `baderiva` entre la fuente y lo que la seguía. nullptr si no se pudo (sin el
/// plugin, o la fuente no estaba enlazada): queda como estaba, con el reanclaje.
GstElement* meterDeriva(GstElement* fuente) {
    if (!hayFabrica("baderiva")) return nullptr;
    GstObject* bin = gst_object_get_parent(GST_OBJECT(fuente));
    GstPad* src = gst_element_get_static_pad(fuente, "src");
    GstPad* par = src != nullptr ? gst_pad_get_peer(src) : nullptr;
    GstElement* d = nullptr;
    if (bin != nullptr && GST_IS_BIN(bin) && par != nullptr && gst_pad_unlink(src, par)) {
        d = gst_element_factory_make("baderiva", nullptr);
        const bool adentro = d != nullptr && gst_bin_add(GST_BIN(bin), d);
        GstPad* dSink = adentro ? gst_element_get_static_pad(d, "sink") : nullptr;
        GstPad* dSrc = adentro ? gst_element_get_static_pad(d, "src") : nullptr;
        const bool ok = adentro && gst_pad_link(src, dSink) == GST_PAD_LINK_OK && gst_pad_link(dSrc, par) == GST_PAD_LINK_OK;
        if (dSink != nullptr) gst_object_unref(dSink);
        if (dSrc != nullptr) gst_object_unref(dSrc);
        if (!ok) {
            if (adentro)
                gst_bin_remove(GST_BIN(bin), d); // lo suelta el bin (y con él los enlaces a medias)
            else if (d != nullptr)
                gst_object_unref(d);
            if (!gst_pad_is_linked(src)) gst_pad_link(src, par);
            d = nullptr;
        }
    }
    if (par != nullptr) gst_object_unref(par);
    if (src != nullptr) gst_object_unref(src);
    if (bin != nullptr) gst_object_unref(bin);
    return d;
}
} // namespace

int horaDeCapturaEnAudio(GstElement* pipeline) {
    // osxaudiosrc (y otras) con el reloj del pipeline que no es el de su placa no le ponen
    // hora a lo que capturan (todo con PTS 0: la «edad» crecía un segundo por segundo y la
    // mezcla lo veía cada vez más atrasado). Ni slave-method ni do-timestamp lo arreglan.
    const GType fuenteDeAudio = g_type_from_name("GstAudioBaseSrc");
    if (fuenteDeAudio == 0) return 0;
    // Las fuentes primero; después se toca el pipeline (meter baderiva cambia el bin que
    // se está recorriendo).
    std::vector<GstElement*> fuentes;
    GstIterator* it = gst_bin_iterate_recurse(GST_BIN(pipeline));
    if (it == nullptr) return 0;
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* e = GST_ELEMENT(g_value_get_object(&v));
        if (g_type_is_a(G_OBJECT_TYPE(e), fuenteDeAudio)) fuentes.push_back(GST_ELEMENT(gst_object_ref(e)));
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
    // De qué entrada es (Entrada pone `ba_ia` con producer-name «<id>:audio»).
    std::string entrada;
    if (GstElement* ia = gst_bin_get_by_name(GST_BIN(pipeline), "ba_ia")) {
        entrada = propiedadComoTexto(ia, "producer-name");
        if (const auto k = entrada.rfind(":audio"); k != std::string::npos) entrada.resize(k);
        gst_object_unref(ia);
    }
    int n = 0;
    for (GstElement* e : fuentes) {
        if (GstPad* p = gst_element_get_static_pad(e, "src")) {
            auto placa = std::make_shared<EstadoPlaca>();
            placa->entrada = entrada;
            placa->dispositivo = propiedadComoTexto(e, "device");
            // La corrección de la deriva, justo después de la fuente; el sondeo sigue en
            // la fuente (mide la placa cruda).
            if (GstElement* d = meterDeriva(e)) g_weak_ref_set(&placa->deriva, d);
            {
                std::lock_guard<std::mutex> l(placasMu());
                auto& todas = placas();
                todas.erase(std::remove_if(todas.begin(), todas.end(), [](const auto& w) { return w.expired(); }),
                            todas.end());
                todas.push_back(placa);
            }
            auto* h = new HoraAudio();
            h->placa = std::move(placa);
            gst_pad_add_probe(p, GST_PAD_PROBE_TYPE_BUFFER, &ponerHoraAudio, h,
                              [](gpointer d) { delete static_cast<HoraAudio*>(d); });
            gst_object_unref(p);
            ++n;
        }
        gst_object_unref(e);
    }
    return n;
}

json derivaDePlacas() {
    std::vector<std::shared_ptr<EstadoPlaca>> vivas;
    {
        std::lock_guard<std::mutex> l(placasMu());
        for (const auto& w : placas())
            if (auto p = w.lock()) vivas.push_back(std::move(p));
    }
    json out = json::array();
    for (const auto& p : vivas) {
        json j{{"entrada", p->entrada},
               {"dispositivo", p->dispositivo},
               {"ppm", std::round(p->ppm.load() * 10) / 10},
               {"medido_s", std::round(p->medidoS.load())},
               {"hz", p->hz.load()},
               {"reanclajes_sin_corregir", p->reanclajes.load()}};
        if (auto* d = static_cast<GstElement*>(g_weak_ref_get(&p->deriva))) {
            double ppm = 0, desfase = 0;
            guint64 reanclajes = 0;
            gboolean enganchado = FALSE, activo = FALSE;
            g_object_get(d, "ppm", &ppm, "desfase-ms", &desfase, "reanclajes", &reanclajes, "enganchado", &enganchado,
                         "activo", &activo, nullptr);
            gst_object_unref(d);
            j["corregida"] = activo == TRUE;
            j["ppm_lazo"] = std::round(ppm * 10) / 10;
            j["desfase_ms"] = std::round(desfase * 100) / 100;
            j["reanclajes"] = reanclajes; // los que llegan al programa: tiene que ser 0
            j["enganchada"] = enganchado == TRUE;
        } else {
            j["corregida"] = false;
            j["reanclajes"] = p->reanclajes.load(); // sin baderiva, los del sondeo llegan al programa
        }
        out.push_back(std::move(j));
    }
    return out;
}

void recalcularLatenciaAparte(GstElement* pipeline, std::function<void()> antes, std::function<void()> despues) {
    if (pipeline == nullptr) return;
    struct Pedido {
        bool otraVez = false;
        std::function<void()> antes, despues;
    };
    // Nunca se destruyen (un estático que se destruye al salir con un hilo usándolo mata el proceso).
    static auto* mu = new std::mutex;
    static auto* pedidos = new std::map<GstElement*, Pedido>; // los que tienen un hilo en curso
    {
        std::lock_guard<std::mutex> l(*mu);
        auto it = pedidos->find(pipeline);
        if (it != pedidos->end()) {
            it->second.otraVez = true;
            if (antes) it->second.antes = std::move(antes);
            if (despues) it->second.despues = std::move(despues);
            return;
        }
        (*pedidos)[pipeline] = Pedido{false, {}, {}};
    }
    // La referencia mientras está en el mapa: el puntero no se puede reusar.
    gst_object_ref(pipeline);
    std::thread([pipeline, antes = std::move(antes), despues = std::move(despues)]() mutable {
        ba::platform::nombrarHilo("latencia-recalc");
        for (;;) {
            if (antes) antes();
            gst_bin_recalculate_latency(GST_BIN(pipeline));
            if (despues) despues();
            std::lock_guard<std::mutex> l(*mu);
            auto it = pedidos->find(pipeline);
            if (it->second.otraVez) {
                it->second.otraVez = false;
                antes = std::move(it->second.antes);
                it->second.antes = {};
                if (it->second.despues) despues = std::move(it->second.despues);
                it->second.despues = {};
                continue;
            }
            pedidos->erase(it);
            break;
        }
        gst_object_unref(pipeline);
    }).detach();
}

int soltarTareasTerminadas(GstElement* bin) {
    if (bin == nullptr || !GST_IS_BIN(bin)) return 0;
    int n = 0;
    GstIterator* it = gst_bin_iterate_recurse(GST_BIN(bin));
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* e = GST_ELEMENT(g_value_get_object(&v));
        GST_OBJECT_LOCK(e);
        std::vector<GstPad*> pads;
        for (GList* l = e->srcpads; l != nullptr; l = l->next) pads.push_back(GST_PAD(gst_object_ref(l->data)));
        GST_OBJECT_UNLOCK(e);
        for (GstPad* pad : pads) {
            GST_OBJECT_LOCK(pad);
            GstTask* t = GST_PAD_TASK(pad);
            const bool terminada = t != nullptr && GST_PAD_IS_EOS(pad) && gst_task_get_state(t) == GST_TASK_PAUSED;
            GST_OBJECT_UNLOCK(pad);
            if (terminada && gst_pad_stop_task(pad)) ++n;
            gst_object_unref(pad);
        }
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
    return n;
}

std::shared_ptr<GstObject> refCompartida(gpointer o) {
    if (o == nullptr) return {};
    return std::shared_ptr<GstObject>(GST_OBJECT(gst_object_ref(o)), [](GstObject* x) { gst_object_unref(x); });
}

std::int64_t LatenciaAparte::consultar(GstElement* pipeline) {
    if (pipeline != nullptr && !e_->enCurso.exchange(true)) {
        auto* p = GST_ELEMENT(gst_object_ref(pipeline));
        std::thread([p, e = e_]() {
            ba::platform::nombrarHilo("latencia-consulta");
            GstQuery* q = gst_query_new_latency();
            if (gst_element_query(p, q)) {
                gboolean vivo = FALSE;
                GstClockTime min = 0, max = 0;
                gst_query_parse_latency(q, &vivo, &min, &max);
                e->ns = GST_CLOCK_TIME_IS_VALID(min) ? static_cast<std::int64_t>(min) : 0;
            }
            gst_query_unref(q);
            gst_object_unref(p);
            e->enCurso = false;
        }).detach();
    }
    return e_->ns.load();
}

void fuentesDePruebaEnHora(GstElement* pipeline, GstClockTime ahora) {
    GstIterator* it = gst_bin_iterate_recurse(GST_BIN(pipeline));
    if (it == nullptr) return;
    GValue v = G_VALUE_INIT;
    while (gst_iterator_next(it, &v) == GST_ITERATOR_OK) {
        auto* e = GST_ELEMENT(g_value_get_object(&v));
        GstElementFactory* f = gst_element_get_factory(e);
        const std::string n = f != nullptr ? GST_OBJECT_NAME(f) : "";
        if ((n == "videotestsrc" || n == "audiotestsrc") &&
            g_object_class_find_property(G_OBJECT_GET_CLASS(e), "timestamp-offset") != nullptr) {
            gboolean vivo = FALSE;
            g_object_get(e, "is-live", &vivo, nullptr);
            if (vivo) g_object_set(e, "timestamp-offset", static_cast<gint64>(ahora), nullptr);
        }
        g_value_reset(&v);
    }
    g_value_unset(&v);
    gst_iterator_free(it);
}

} // namespace ba::motor

// --- El video en la GPU ----------------------------------------------------------------

#include <gst/app/gstappsink.h>
#include <gst/gl/gl.h>

#include "GpuPerdida.hpp"

#include <atomic>
#include <cstdlib>
#include <mutex>

namespace ba::motor {

namespace {
std::atomic<int> gGpu{-1}; // -1 sin decidir; si no, un Gpu
std::mutex gGlMu;
GstGLDisplay* gDisplay = nullptr;
GstGLContext* gContexto = nullptr;
std::vector<GstContext*> gContextos; ///< D3D12: los que publicaron los elementos en la autoprueba

bool glListo() {
    std::lock_guard<std::mutex> l(gGlMu);
    if (gContexto != nullptr) return true;
    if (gDisplay == nullptr) gDisplay = gst_gl_display_new();
    if (gDisplay == nullptr) return false;
    GError* e = nullptr;
    if (!gst_gl_display_create_context(gDisplay, nullptr, &gContexto, &e)) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "sin contexto GL para el video: %1 (se compone en la CPU)"),
                                       {e != nullptr ? ba::diag::utf8Valido(e->message) : "?"}));
        if (e != nullptr) g_error_free(e);
        return false;
    }
    gst_gl_display_add_context(gDisplay, gContexto);
    return true;
}

/// La autoprueba de D3D12: subir, convertir, componer y bajar unos cuadros. Si
/// entrega, guarda el contexto del dispositivo que publicaron los elementos
/// (el mismo para todos los pipelines del motor).
bool d3d12Listo() {
    for (const char* f : {"d3d12upload", "d3d12download", "d3d12convert", "d3d12compositor"})
        if (!hayFabrica(f)) return false;
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(
        "videotestsrc num-buffers=4 ! video/x-raw,format=RGBA,width=64,height=36 ! d3d12upload ! d3d12convert ! "
        "d3d12compositor name=mx ! video/x-raw(memory:D3D12Memory),format=RGBA ! d3d12download ! appsink name=s sync=false",
        &e);
    if (e != nullptr) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "D3D12: la autoprueba no se arma: %1"), {ba::diag::utf8Valido(e->message)}));
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return false;
    }
    GstBus* bus = gst_element_get_bus(p);
    gst_element_set_state(p, GST_STATE_PLAYING);
    int cuadros = 0;
    std::string error;
    std::vector<GstContext*> contextos;
    GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s");
    const gint64 hasta = g_get_monotonic_time() + 5 * G_USEC_PER_SEC;
    while (g_get_monotonic_time() < hasta) {
        if (GstSample* m = gst_app_sink_try_pull_sample(GST_APP_SINK(s), 20 * GST_MSECOND)) {
            ++cuadros;
            gst_sample_unref(m);
        }
        while (GstMessage* m = gst_bus_pop(bus)) {
            if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_HAVE_CONTEXT) {
                GstContext* c = nullptr;
                gst_message_parse_have_context(m, &c);
                if (c != nullptr) contextos.push_back(c);
            } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR && error.empty()) {
                GError* ge = nullptr;
                gst_message_parse_error(m, &ge, nullptr);
                error = ge != nullptr ? ba::diag::utf8Valido(ge->message) : "error";
                if (ge != nullptr) g_error_free(ge);
            }
            gst_message_unref(m);
        }
        if (cuadros >= 4 || !error.empty() || gst_app_sink_is_eos(GST_APP_SINK(s))) break;
    }
    gst_object_unref(s);
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(p);
    if (cuadros < 4) {
        registrar(Nivel::Aviso,
                  error.empty()
                      ? llenar(traducir("motor", "D3D12: la autoprueba no entregó cuadros (%1) (se compone en la CPU)"),
                               {std::to_string(cuadros)})
                      : llenar(traducir("motor", "D3D12: la autoprueba no entregó cuadros (%1): %2 (se compone en la CPU)"),
                               {std::to_string(cuadros), error}));
        for (GstContext* c : contextos) gst_context_unref(c);
        return false;
    }
    std::string tipos;
    for (GstContext* c : contextos) tipos += std::string(tipos.empty() ? "" : ", ") + gst_context_get_context_type(c);
    registrar(Nivel::Info, llenar(traducir("motor", "D3D12: la autoprueba entregó %1 cuadros; contextos: %2"),
                                  {std::to_string(cuadros), tipos.empty() ? traducir("motor", "ninguno") : tipos}));
    std::lock_guard<std::mutex> l(gGlMu);
    for (GstContext* c : gContextos) gst_context_unref(c);
    gContextos = std::move(contextos);
    vigilarDispositivos(gContextos); // que el dispositivo avise si se pierde (GpuPerdida.hpp)
    return true;
}

Gpu pedida() {
    const char* cpu = std::getenv("BA_MOTOR_CPU");
    if (cpu != nullptr && *cpu != '\0' && *cpu != '0') return Gpu::Ninguna;
    const char* g = std::getenv("BA_MOTOR_GPU");
    const std::string v = g != nullptr ? g : "";
    if (v == "cpu") return Gpu::Ninguna;
    if (v == "gl") return Gpu::Gl;
    if (v == "d3d12") return Gpu::D3D12;
#if defined(__APPLE__)
    return Gpu::Gl;
#elif defined(_WIN32)
    return Gpu::D3D12;
#else
    return Gpu::Ninguna;
#endif
}
} // namespace

void ponerGpuVideo(bool quiere) {
    Gpu g = quiere ? pedida() : Gpu::Ninguna;
    if (g == Gpu::Gl && !(hayFabrica("glvideomixer") && hayFabrica("gltransformation") && hayFabrica("glcolorconvert") && glListo()))
        g = Gpu::Ninguna;
    if (g == Gpu::D3D12 && !d3d12Listo()) g = Gpu::Ninguna;
    gGpu = static_cast<int>(g);
    registrar(Nivel::Info, llenar(traducir("motor", "video del motor: %1"), {nombreGpu()}));
}

Gpu gpu() {
    if (gGpu.load() < 0) ponerGpuVideo(true);
    return static_cast<Gpu>(gGpu.load());
}

void soltarGpu() {
    std::lock_guard<std::mutex> l(gGlMu);
    if (gContexto != nullptr) {
        if (gDisplay != nullptr) gst_gl_display_remove_context(gDisplay, gContexto);
        gst_object_unref(gContexto);
        gContexto = nullptr;
    }
    if (gDisplay != nullptr) {
        gst_object_unref(gDisplay);
        gDisplay = nullptr;
    }
    for (GstContext* c : gContextos) gst_context_unref(c);
    gContextos.clear();
    vigilarDispositivos({});
    gGpu = -1; // la próxima pregunta (ponerGpuVideo) arma uno nuevo
}

bool gpuEntrega(int topeMs) {
    const Gpu g = gpu();
    if (g == Gpu::Ninguna) return true;
    // Lo mismo que hace el motor (subir, convertir, componer, bajar) con SU contexto: si
    // el contexto o el dispositivo se perdieron, esto no entrega.
    const std::string d = "videotestsrc num-buffers=3 ! video/x-raw,format=RGBA,width=64,height=36 ! " + subirGpu() + " ! " +
                          texturaGpu() + " ! " + (g == Gpu::D3D12 ? "d3d12compositor" : "glvideomixer") + " ! " + texturaGpu() +
                          " ! " + bajarGpu() + " ! appsink name=s sync=false";
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return false;
    }
    darContextoGpu(p);
    GstBus* bus = gst_element_get_bus(p);
    GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s");
    gst_element_set_state(p, GST_STATE_PLAYING);
    int cuadros = 0;
    bool error = false;
    const gint64 hasta = g_get_monotonic_time() + static_cast<gint64>(topeMs) * 1000;
    while (cuadros < 3 && !error && g_get_monotonic_time() < hasta) {
        if (GstSample* m = gst_app_sink_try_pull_sample(GST_APP_SINK(s), 20 * GST_MSECOND)) {
            ++cuadros;
            gst_sample_unref(m);
        }
        while (GstMessage* m = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR)) {
            error = true;
            gst_message_unref(m);
        }
        if (gst_app_sink_is_eos(GST_APP_SINK(s))) break;
    }
    gst_object_unref(s);
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(p);
    return cuadros >= 3;
}

bool gpuVideo() { return gpu() != Gpu::Ninguna; }

const char* nombreGpu() {
    switch (static_cast<Gpu>(gGpu.load())) {
        case Gpu::Gl: return "gl";
        case Gpu::D3D12: return "d3d12";
        default: return "cpu";
    }
}

std::string texturaGpu(const std::string& extra) {
    return std::string("video/x-raw(memory:") + (gpu() == Gpu::D3D12 ? "D3D12Memory" : "GLMemory") + "),format=RGBA" + extra;
}

std::string subirGpu() { return gpu() == Gpu::D3D12 ? "d3d12upload ! d3d12convert" : "glupload ! glcolorconvert"; }

std::string bajarGpu() { return gpu() == Gpu::D3D12 ? "d3d12download" : "gldownload"; }

bool enlazarSinConsultar(std::initializer_list<GstElement*> elementos) {
    GstElement* antes = nullptr;
    bool ok = true;
    for (GstElement* e : elementos) {
        if (e == nullptr) continue;
        if (antes != nullptr) ok = gst_element_link_pads_full(antes, "src", e, "sink", GST_PAD_LINK_CHECK_NOTHING) && ok;
        antes = e;
    }
    return ok;
}

void darContextoGpu(GstElement* pipeline) {
    const Gpu g = gpu();
    if (g == Gpu::D3D12) {
        std::lock_guard<std::mutex> l(gGlMu);
        for (GstContext* c : gContextos) gst_element_set_context(pipeline, c);
        return;
    }
    if (g != Gpu::Gl) return;
    GstGLDisplay* d = nullptr;
    GstGLContext* c = nullptr;
    {
        std::lock_guard<std::mutex> l(gGlMu);
        d = gDisplay;
        c = gContexto;
    }
    if (d == nullptr || c == nullptr) return;
    // En el bin: se los pasa a todos los elementos, también a los que se agreguen después.
    GstContext* cd = gst_context_new(GST_GL_DISPLAY_CONTEXT_TYPE, TRUE);
    gst_context_set_gl_display(cd, d);
    gst_element_set_context(pipeline, cd);
    gst_context_unref(cd);
    GstContext* ca = gst_context_new("gst.gl.app_context", TRUE);
    gst_structure_set(gst_context_writable_structure(ca), "context", GST_TYPE_GL_CONTEXT, c, nullptr);
    gst_element_set_context(pipeline, ca);
    gst_context_unref(ca);
    // EL MISMO CONTEXTO PARA TODOS: con el de la app solo como «compartido»,
    // cada pipeline armaba su contexto, y cada textura que pasaba de un pipeline
    // a otro pagaba una barrera de sincronización (glFenceSync: ~25 % del hilo
    // de GL). Con uno solo no hacen falta. Medido (8 cámaras, programa +
    // preview): 181 % → 163 % de CPU, las vistas parejas a 30 cuadros/s.
    // BA_GL_UN_CONTEXTO=0 vuelve a uno por pipeline.
    static const bool unContexto = [] {
        const char* v = std::getenv("BA_GL_UN_CONTEXTO");
        return v == nullptr || std::string(v) != "0";
    }();
    if (unContexto) {
        GstContext* cl = gst_context_new("gst.gl.local_context", TRUE);
        gst_structure_set(gst_context_writable_structure(cl), "context", GST_TYPE_GL_CONTEXT, c, nullptr);
        gst_element_set_context(pipeline, cl);
        gst_context_unref(cl);
    }
}

std::string aSistema(const std::string& formato) {
    if (!gpuVideo()) return "videoconvert ! video/x-raw,format=" + formato;
    const std::string mem = gpu() == Gpu::D3D12 ? "D3D12Memory" : "GLMemory";
    return subirGpu() + " ! video/x-raw(memory:" + mem + "),format=" + formato + " ! " + bajarGpu() +
           " ! video/x-raw,format=" + formato;
}

namespace {
/// ¿Algún pad de esa dirección dice esa memoria? Con `conAny`, también los «(ANY)» (los
/// bins de GL, como glvideomixer, que suben ellos lo que les llegue).
bool dicenMemoria(const std::string& fabrica, const std::string& memoria, GstPadDirection dir, bool conAny) {
    GstElementFactory* f = gst_element_factory_find(fabrica.c_str());
    if (f == nullptr) return false;
    bool acepta = false;
    for (const GList* l = gst_element_factory_get_static_pad_templates(f); l != nullptr && !acepta; l = l->next) {
        auto* t = static_cast<GstStaticPadTemplate*>(l->data);
        if (t->direction != dir) continue;
        GstCaps* c = gst_static_caps_get(&t->static_caps);
        for (guint i = 0; i < gst_caps_get_size(c) && !acepta; ++i) {
            GstCapsFeatures* ft = gst_caps_get_features(c, i);
            acepta = ft != nullptr && (conAny || !gst_caps_features_is_any(ft)) && gst_caps_features_contains(ft, ("memory:" + memoria).c_str());
        }
        gst_caps_unref(c);
    }
    gst_object_unref(f);
    return acepta;
}
} // namespace

bool aceptaMemoria(const std::string& fabrica, const std::string& memoria, GstPadDirection dir) {
    return dicenMemoria(fabrica, memoria, dir, true);
}

namespace {
std::atomic<bool> gSubidaD3d12{false};
} // namespace

void ponerSubidaD3d12(bool si) { gSubidaD3d12 = si; }

bool subidaD3d12() {
    static const bool hay = hayFabrica("d3d12upload");
    return gSubidaD3d12.load() && hay;
}

std::string aCodificador(const std::string& codificador) {
    // Con la colorimetría del lienzo dicha: el que convierte de RGBA a NV12 usa
    // esa matriz y el codificador la escribe en el archivo (ver fijarColorSalida).
    const std::string col = ",colorimetry=" + colorSalida();
    if (gpu() == Gpu::D3D12 && aceptaMemoria(codificador, "D3D12Memory"))
        return "d3d12upload ! d3d12convert ! video/x-raw(memory:D3D12Memory),format=NV12" + col;
    // El emisor: ya llega en NV12 (videoconvert lo deja pasar) y se sube tal cual.
    if (!gpuVideo() && subidaD3d12() && aceptaMemoria(codificador, "D3D12Memory"))
        return "videoconvert ! video/x-raw,format=NV12" + col + " ! d3d12upload ! video/x-raw(memory:D3D12Memory),format=NV12" + col;
    if (!gpuVideo()) return "videoconvert ! video/x-raw,format=NV12" + col;
    const std::string mem = gpu() == Gpu::D3D12 ? "D3D12Memory" : "GLMemory";
    return subirGpu() + " ! video/x-raw(memory:" + mem + "),format=NV12" + col + " ! " + bajarGpu() +
           " ! video/x-raw,format=NV12" + col;
}

std::string aSistemaEscalado(const std::string& formato, int ancho, int alto, bool sinBandas) {
    const std::string tam = ",width=" + std::to_string(ancho) + ",height=" + std::to_string(alto);
    // Sin bandas, como en la placa: la vista se pide ya con su forma.
    if (!gpuVideo()) return "videoconvert ! videoscale add-borders=false ! video/x-raw,format=" + formato + tam + ",pixel-aspect-ratio=1/1";
    if (gpu() == Gpu::D3D12)
        // d3d12convert convierte y escala en una pasada; baja chico. De fábrica pone bandas negras.
        return std::string("d3d12upload ! d3d12convert") + (sinBandas ? " add-borders=false" : "") + " ! video/x-raw(memory:D3D12Memory),format=" + formato + tam +
               ",pixel-aspect-ratio=1/1 ! d3d12download ! video/x-raw,format=" + formato + tam + ",pixel-aspect-ratio=1/1";
    // En GL: achicar en la placa (glcolorscale solo trabaja en RGBA), llevar al formato
    // pedido también ahí (una pasada chica de glcolorconvert; con RGBA la deja pasar) y bajar
    // CHICO y ya en su formato: una sola copia a la CPU y ninguna pasada en la CPU (F2-13;
    // antes bajaba RGBA y lo daba vuelta un videoconvert, ~1 pasada de CPU por cuadro). Sin
    // colas entre etapas: cada cola es un hilo y no cambiaban nada medible.
    return "glupload ! glcolorconvert ! video/x-raw(memory:GLMemory),format=RGBA ! glcolorscale ! video/x-raw(memory:GLMemory),format=RGBA" +
           tam + " ! glcolorconvert ! video/x-raw(memory:GLMemory),format=" + formato + tam + " ! gldownload ! video/x-raw,format=" +
           formato + tam + ",pixel-aspect-ratio=1/1";
}

std::string memoriaDelMotor() {
    if (!gpuVideo()) return {};
    return gpu() == Gpu::D3D12 ? "D3D12Memory" : "GLMemory";
}

std::string memoriaDeTrabajo(const std::string& fabrica, GstPadDirection dir) {
    // Si acepta la del motor, en esa (lo que llega de las entradas ya está ahí: sin
    // copias); si no, la de placa que pida (d3d11compositor, glmosaic sin GPU en el
    // motor); si no, la de sistema.
    const std::string mm = memoriaDelMotor();
    if (!mm.empty() && dicenMemoria(fabrica, mm, dir, false)) return mm;
    // Un «(ANY)» es un bin de GL (glvideomixer): sube él a GL, así que solo le sirve la del
    // motor si es GL (en Windows, con D3D12, le llega por sistema).
    if (mm == "GLMemory" && aceptaMemoria(fabrica, mm, dir)) return mm;
    // glstereomix dice que acepta memoria de sistema, pero mezcla las texturas de lo que le llega
    // tal cual y con lo de sistema no saca nada («Internal data stream error»): siempre en GL.
    if (fabrica == "glstereomix") return "GLMemory";
    return memoriaPropia(fabrica, dir);
}

std::string llevarA(const std::string& memoria, int ancho, int alto) {
    const std::string tam = ancho > 0 && alto > 0
                                ? ",width=" + std::to_string(ancho) + ",height=" + std::to_string(alto) + ",pixel-aspect-ratio=1/1"
                                : std::string();
    // Las caps del final como capsfilter: así la cadena también sirve suelta (un bin con
    // gst_parse_bin_from_description, donde unas caps sin nada detrás no se aceptan).
    const auto caps = [](const std::string& c) { return "capsfilter caps=" + entreComillas(c); };
    const std::string mm = memoriaDelMotor();
    if (!memoria.empty() && memoria == mm) {
        // A la del motor: la subida deja pasar lo que ya está en la placa. d3d12convert
        // escala solo; en GL hace falta glcolorscale.
        if (mm == "D3D12Memory") return "d3d12upload ! d3d12convert ! " + caps("video/x-raw(memory:D3D12Memory),format=RGBA" + tam);
        return "glupload ! glcolorconvert ! " + std::string(tam.empty() ? "" : "glcolorscale ! ") +
               caps("video/x-raw(memory:GLMemory),format=RGBA" + tam);
    }
    // A sistema: lo que venga de la placa del motor baja (subir antes deja pasar lo que ya
    // está arriba y sube lo que no: después se baja igual, venga como venga).
    const std::string aSis = (mm.empty() ? std::string() : subirGpu() + " ! video/x-raw(memory:" + mm + "),format=RGBA ! " + bajarGpu() + " ! ") +
                             "videoconvert ! videoscale";
    if (memoria.empty()) return aSis + (tam.empty() ? std::string() : " ! " + caps("video/x-raw" + tam));
    // A otra memoria de placa (D3D11 en una PC que compone en D3D12, CUDA…): por sistema.
    const auto m = puentesDeMemoria().find(memoria);
    if (m == puentesDeMemoria().end()) return aSis + (tam.empty() ? std::string() : " ! " + caps("video/x-raw" + tam));
    return aSis + " ! " + m->second.first + (memoria == "GLMemory" && !tam.empty() ? " ! glcolorscale" : "") + " ! " +
           caps("video/x-raw(memory:" + memoria + ")" + tam);
}

std::string bajarDe(const std::string& memoria) {
    // La del motor no hace falta bajarla (la sube y la deja pasar llevarA); otra, sí.
    if (memoria.empty() || memoria == memoriaDelMotor()) return {};
    const auto m = puentesDeMemoria().find(memoria);
    return m == puentesDeMemoria().end() ? std::string() : std::string(m->second.second) + " ! ";
}

} // namespace ba::motor
