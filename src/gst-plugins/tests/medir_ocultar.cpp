// ============================================================================
// medir_ocultar.cpp — cuántas caras deja sin tapar «Ocultar rostros» en un video
//
//   medir_ocultar video.mp4 [--quienes todos|chicos] [--detalle 1|2] [--marcar SEG,X,Y] [--zona X0,X1] [--donde si]
//
// Pasa el video por `baocultar` como lo pasa el programa, tapando con un color que no existe en la imagen,
// y mira en el video de verdad, uno de cada tres cuadros, qué caras hay y si salieron tapadas. Solo CUENTA:
// no guarda ni una imagen ni un vector.
//
//   --marcar   deja a la vista a quien está en ese punto (fracciones del cuadro) en ese segundo.
//   --zona     la franja (fracciones a lo ancho) donde está siempre esa persona: las caras de ahí se cuentan
//              aparte de las otras. Para «chicos» hacen falta videos donde todas las caras sean de chicos.
//
//   --donde    anota cuándo y en qué lugar quedó una sin tapar (para ir a mirarla en el video).
//
// LO QUE NO VE: las caras se buscan con el mismo detector, más a fondo (en nueve partes). Una que no encuentra
// ni así no se cuenta. El número es un piso, no la verdad.
// ============================================================================
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "rostros/Rostros.hpp"

namespace {

using ba::rostros::Cara;

struct Imagen {
    int w = 0, h = 0;
    std::vector<std::uint8_t> bgra;
};

Imagen leer(GstSample* s) {
    Imagen out;
    GstVideoInfo vi;
    GstVideoFrame f;
    if (!gst_video_info_from_caps(&vi, gst_sample_get_caps(s)) || !gst_video_frame_map(&f, &vi, gst_sample_get_buffer(s), GST_MAP_READ)) return out;
    out.w = GST_VIDEO_FRAME_WIDTH(&f), out.h = GST_VIDEO_FRAME_HEIGHT(&f);
    out.bgra.resize(static_cast<std::size_t>(out.w) * out.h * 4);
    for (int y = 0; y < out.h; ++y)
        std::memcpy(out.bgra.data() + static_cast<std::size_t>(y) * out.w * 4,
                    static_cast<const std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&f, 0)) + static_cast<std::ptrdiff_t>(y) * GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0),
                    static_cast<std::size_t>(out.w) * 4);
    gst_video_frame_unmap(&f);
    return out;
}

/// Todas las caras, mirando el cuadro entero y en nueve partes que se pisan.
std::vector<Cara> todas(const ba::rostros::Motor& m, const Imagen& im) {
    std::vector<Cara> out;
    const auto mirar = [&](int x0, int y0, int w, int h) {
        std::vector<std::uint8_t> p(static_cast<std::size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y)
            std::memcpy(p.data() + static_cast<std::size_t>(y) * w * 4, im.bgra.data() + (static_cast<std::size_t>(y0 + y) * im.w + x0) * 4, static_cast<std::size_t>(w) * 4);
        for (Cara c : m.detectar(p.data(), w, h, 0.7f)) {
            c.x += x0, c.y += y0;
            for (int k = 0; k < 5; ++k) c.puntos[k * 2] += static_cast<float>(x0), c.puntos[k * 2 + 1] += static_cast<float>(y0);
            const bool ya = std::any_of(out.begin(), out.end(), [&](const Cara& o) {
                return std::abs(o.x + o.ancho / 2 - c.x - c.ancho / 2) < std::max(o.ancho, c.ancho) / 2 && std::abs(o.y + o.alto / 2 - c.y - c.alto / 2) < std::max(o.alto, c.alto) / 2;
            });
            if (!ya) out.push_back(c);
        }
    };
    mirar(0, 0, im.w, im.h);
    const int w = im.w * 2 / 5, h = im.h * 2 / 5;
    for (int k = 0; k < 9; ++k) mirar((k % 3) * (im.w - w) / 2, (k / 3) * (im.h - h) / 2, w, h);
    return out;
}

/// Cuánto del medio de la cara (de los ojos a la boca) salió del color con el que se tapa.
double tapada(const Imagen& im, const Cara& c) {
    int si = 0, n = 0;
    for (int y = std::max(0, c.y + c.alto / 4); y < std::min(im.h, c.y + c.alto * 9 / 10); y += 2)
        for (int x = std::max(0, c.x + c.ancho / 5); x < std::min(im.w, c.x + c.ancho * 4 / 5); x += 2, ++n) {
            const std::uint8_t* p = im.bgra.data() + (static_cast<std::size_t>(y) * im.w + x) * 4;
            si += p[0] > 170 && p[2] > 170 && p[1] < 90 ? 1 : 0;
        }
    return n > 0 ? static_cast<double>(si) / n : 1;
}

struct Cuenta {
    long caras = 0, vistas = 0, racha = 0, peor = 0;
    std::map<std::string, std::pair<long, long>> porAlto;
    nlohmann::json json(double segPorMirada) const {
        nlohmann::json a = nlohmann::json::object();
        for (const auto& [k, v] : porAlto) a[k] = {{"caras", v.first}, {"sin_tapar", v.second}};
        return {{"caras", caras}, {"sin_tapar", vistas}, {"por_ciento", caras > 0 ? std::round(1e4 * static_cast<double>(vistas) / static_cast<double>(caras)) / 100 : 0.0},
                {"lo_mas_largo_s", std::round(10 * static_cast<double>(peor) * segPorMirada) / 10}, {"por_alto_en_px", a}};
    }
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("uso: medir_ocultar video.mp4 [--quienes todos|chicos] [--detalle 1|2] [--marcar SEG,X,Y] [--zona X0,X1]\n");
        return 2;
    }
    std::string quienes = "todos", detalle = "1", modelos = BA_TEST_MODELOS;
    bool donde = false;
    double marcaS = -1, marcaX = 0, marcaY = 0, zona0 = 2, zona1 = 2;
    for (int i = 2; i + 1 < argc; i += 2) {
        const std::string k = argv[i];
        if (k == "--quienes") quienes = argv[i + 1];
        else if (k == "--detalle") detalle = argv[i + 1];
        else if (k == "--donde") donde = true;
        else if (k == "--modelos") modelos = argv[i + 1];
        else if (k == "--marcar") std::sscanf(argv[i + 1], "%lf,%lf,%lf", &marcaS, &marcaX, &marcaY);
        else if (k == "--zona") std::sscanf(argv[i + 1], "%lf,%lf", &zona0, &zona1);
    }
#if defined(BA_TEST_GST_PLUGINS)
    if (g_getenv("GST_PLUGIN_PATH") == nullptr) g_setenv("GST_PLUGIN_PATH", BA_TEST_GST_PLUGINS, TRUE);
#endif
    gst_init(nullptr, nullptr);
    ba::rostros::Motor m;
    if (!m.abrir(modelos)) {
        std::printf("no se pudo: %s\n", m.error().c_str());
        return 1;
    }
    gchar* uri = gst_filename_to_uri(argv[1], nullptr);
    const std::string entra = std::string("uridecodebin uri=\"") + (uri != nullptr ? uri : "") + "\" ! videoconvert ! video/x-raw,format=NV12 ! ";
    g_free(uri);
    // A quién se marca: lo que se ve en ese segundo y en los dos que siguen.
    nlohmann::json vectores = nlohmann::json::array();
    if (marcaS >= 0) {
        GstElement* p = gst_parse_launch((entra + "videorate ! video/x-raw,framerate=3/1 ! videoconvert ! video/x-raw,format=BGRA ! appsink name=a sync=false").c_str(), nullptr);
        GstElement* a = gst_bin_get_by_name(GST_BIN(p), "a");
        gst_element_set_state(p, GST_STATE_PLAYING);
        while (GstSample* s = gst_app_sink_pull_sample(GST_APP_SINK(a))) {
            const double t = static_cast<double>(GST_BUFFER_PTS(gst_sample_get_buffer(s))) / 1e9;
            if (t >= marcaS && t < marcaS + 2) {
                const Imagen im = leer(s);
                for (const Cara& c : m.detectar(im.bgra.data(), im.w, im.h))
                    if (std::abs((c.x + c.ancho / 2.0) / im.w - marcaX) < 0.05 && std::abs((c.y + c.alto / 2.0) / im.h - marcaY) < 0.09)
                        vectores.push_back(m.describir(im.bgra.data(), im.w, im.h, c));
            }
            gst_sample_unref(s);
            if (t > marcaS + 2) break;
        }
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(a);
        gst_object_unref(p);
        if (vectores.empty()) {
            std::printf("no hay una cara en ese punto\n");
            return 1;
        }
    }
    GError* e = nullptr;
    const std::string cola = "queue max-size-buffers=120 max-size-bytes=0 max-size-time=0 ! ";
    GstElement* p = gst_parse_launch((entra + "tee name=t  t. ! " + cola + "baocultar name=o esperar=true estilo=color color=0xFFFF00FF detector=yunet detalle=" + detalle +
                                      " ! videoconvert ! video/x-raw,format=BGRA ! appsink name=sale sync=false max-buffers=4  t. ! " + cola +
                                      "videoconvert ! video/x-raw,format=BGRA ! appsink name=entra sync=false max-buffers=4").c_str(), &e);
    if (e != nullptr) {
        std::printf("no se pudo armar: %s\n", e->message);
        return 1;
    }
    GstElement *o = gst_bin_get_by_name(GST_BIN(p), "o"), *sale = gst_bin_get_by_name(GST_BIN(p), "sale"), *entraS = gst_bin_get_by_name(GST_BIN(p), "entra");
    g_object_set(o, "modelos", modelos.c_str(), "quienes", quienes.c_str(), "caras", vectores.empty() ? "" : vectores.dump().c_str(), nullptr);
    gst_element_set_state(p, GST_STATE_PLAYING);
    Cuenta deLaZona, deLosOtros;
    long cuadros = 0, mirados = 0, sinPareja = 0;
    GstClockTime ultimo = 0;
    while (GstSample* b = gst_app_sink_pull_sample(GST_APP_SINK(sale))) {
        GstSample* a = gst_app_sink_pull_sample(GST_APP_SINK(entraS));
        if (a == nullptr) {
            gst_sample_unref(b);
            break;
        }
        ultimo = GST_BUFFER_PTS(gst_sample_get_buffer(b));
        if (GST_BUFFER_PTS(gst_sample_get_buffer(a)) != ultimo) ++sinPareja;
        else if (cuadros % 3 == 0) {
            const Imagen antes = leer(a), despues = leer(b);
            bool escapada[2] = {false, false};
            for (const Cara& c : todas(m, antes)) {
                const double cx = (c.x + c.ancho / 2.0) / antes.w;
                const bool suya = cx >= zona0 && cx <= zona1, seVe = tapada(despues, c) < 0.5;
                Cuenta& k = suya ? deLaZona : deLosOtros;
                if (seVe && donde) std::printf("sin tapar: %.2f s, x %d y %d, %dx%d, confianza %.2f\n", static_cast<double>(ultimo) / 1e9, c.x, c.y, c.ancho, c.alto, static_cast<double>(c.confianza));
                ++k.caras, k.vistas += seVe ? 1 : 0;
                auto& h = k.porAlto[c.alto < 40 ? "0-39" : c.alto < 60 ? "40-59" : c.alto < 100 ? "60-99" : "100+"];
                ++h.first, h.second += seVe ? 1 : 0;
                escapada[suya ? 0 : 1] |= seVe;
            }
            for (int i = 0; i < 2; ++i) {
                Cuenta& k = i == 0 ? deLaZona : deLosOtros;
                k.racha = escapada[i] ? k.racha + 1 : 0;
                k.peor = std::max(k.peor, k.racha);
            }
            ++mirados;
        }
        ++cuadros;
        gst_sample_unref(a);
        gst_sample_unref(b);
    }
    gchar* est = nullptr;
    g_object_get(o, "estado", &est, nullptr);
    const nlohmann::json estado = nlohmann::json::parse(est != nullptr ? est : "", nullptr, false);
    g_free(est);
    const double seg = mirados > 0 ? static_cast<double>(ultimo) / 1e9 / static_cast<double>(mirados) : 0;
    nlohmann::json out{{"quienes", quienes}, {"marcadas", vectores.size()}, {"cuadros", cuadros}, {"mirados", mirados}, {"caras", deLosOtros.json(seg)},
                       {"tapados_enteros", estado.value("enteros", 0)}, {"ms_por_mirada", estado.value("ms", 0.0)}};
    if (zona0 <= 1) out["la_de_la_zona"] = deLaZona.json(seg);
    if (sinPareja > 0) out["cuadros_sin_pareja"] = sinPareja;
    if (const std::string av = estado.value("aviso", std::string()); !av.empty()) out["aviso"] = av;
    std::printf("%s\n", out.dump(1).c_str());
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(o);
    gst_object_unref(sale);
    gst_object_unref(entraS);
    gst_object_unref(p);
    return cuadros > 0 ? 0 : 1;
}
