// test_retardo_salida.cpp — el retardo de una transmisión con GStreamer de verdad (RetardoSalida)
//
// Un codificador (x264 y AAC) publica con intersink, RetardoSalida lo demora 5 s y un lector hace
// de red: anota cuándo le llega cada cuadro. En tiempo real, unos 35 s.
//   - desde el principio hay datos, y en régimen no hay huecos;
//   - al tapar, lo tapado llega enseguida y no 5 s después;
//   - tapar y destapar lo antes que se deja (Retardo::kTapadoMinimoNs) no corta los datos: aguas
//     abajo, un envío que pasa 4 s sin datos se da por caído (stream.rearmarSinDatosS).

#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Retardo.hpp"
#include "RetardoSalida.hpp"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace ba::motor;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++fallos;                                                        \
        }                                                                    \
    } while (0)

constexpr std::int64_t kS = 1'000'000'000;
void esperar(std::int64_t ns) { std::this_thread::sleep_for(std::chrono::nanoseconds(ns)); }

/// Lo que llegó a la red de un carril: a qué hora del estudio, y con qué hora venía.
struct Lector {
    Reloj& reloj;
    std::mutex mu;
    std::vector<std::int64_t> llego, pts;
    static GstFlowReturn alLlegar(GstAppSink* s, gpointer d) {
        auto* yo = static_cast<Lector*>(d);
        GstSample* m = gst_app_sink_pull_sample(s);
        if (m == nullptr) return GST_FLOW_OK;
        const std::lock_guard<std::mutex> l(yo->mu);
        yo->llego.push_back(static_cast<std::int64_t>(yo->reloj.ahora()));
        yo->pts.push_back(static_cast<std::int64_t>(GST_BUFFER_PTS(gst_sample_get_buffer(m))));
        gst_sample_unref(m);
        return GST_FLOW_OK;
    }
    /// Lo más que se estuvo sin datos entre esas dos horas.
    std::int64_t hueco(std::int64_t desde, std::int64_t hasta) {
        const std::lock_guard<std::mutex> l(mu);
        std::int64_t antes = desde, peor = 0;
        for (const std::int64_t t : llego) {
            if (t < desde || t > hasta) continue;
            peor = std::max(peor, t - antes);
            antes = t;
        }
        return std::max(peor, hasta - antes);
    }
    std::size_t cuantos() {
        const std::lock_guard<std::mutex> l(mu);
        return llego.size();
    }
};

GstElement* arrancar(Reloj& reloj, const std::string& d) {
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        std::printf("no se armó: %s\n", e->message);
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return nullptr;
    }
    sinRelojPropio(p);
    reloj.adoptar(p);
    return p;
}
void parar(GstElement* p) {
    if (p == nullptr) return;
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(p);
}
} // namespace

int main() {
#if defined(BA_TEST_GST_RAIZ)
    g_setenv("BA_GST_RAIZ", BA_TEST_GST_RAIZ, FALSE);
#endif
    std::string err;
    if (!iniciarGStreamer(&err)) {
        std::printf("SKIP: sin GStreamer (%s)\n", err.c_str());
        return 77;
    }
    for (const char* e : {"intersink", "intersrc", "appsink", "x264enc", "h264parse", "avenc_aac", "aacparse"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    Reloj reloj;
    GstElement* cod = arrancar(reloj,
        "videotestsrc is-live=true pattern=ball ! video/x-raw,width=320,height=180,framerate=30/1 ! "
        "x264enc name=cod tune=zerolatency speed-preset=ultrafast bitrate=300 key-int-max=60 ! h264parse ! "
        "intersink producer-name=prueba.v sync=false "
        "audiotestsrc is-live=true samplesperbuffer=1024 ! audio/x-raw,rate=48000,channels=2 ! avenc_aac ! aacparse ! "
        "intersink producer-name=prueba.a sync=false");
    if (cod == nullptr) return 1;
    CHECK(gst_element_set_state(cod, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE, "el codificador arranca");

    Lector video{reloj, {}, {}, {}}, audio{reloj, {}, {}, {}};
    {
        RetardoSalida::Config c;
        c.video = "prueba.v", c.audio = "prueba.a", c.nombre = "prueba.retardo", c.retardoNs = 5 * kS;
        c.pedirClave = [cod]() {
            GstElement* x = gst_bin_get_by_name(GST_BIN(cod), "cod");
            gst_element_send_event(x, gst_video_event_new_upstream_force_key_unit(GST_CLOCK_TIME_NONE, TRUE, 0));
            gst_object_unref(x);
        };
        RetardoSalida r(reloj, std::move(c));
        CHECK(r.iniciar().empty(), "el retardo arranca");
        GstElement* red = arrancar(reloj, "intersrc producer-name=" + r.productorVideo() + " ! queue ! appsink name=v sync=false async=false " +
                                              "intersrc producer-name=" + r.productorAudio() + " ! queue ! appsink name=a sync=false async=false");
        if (red == nullptr) return 1;
        for (auto [nombre, lector] : {std::pair<const char*, Lector*>{"v", &video}, {"a", &audio}}) {
            GstElement* s = gst_bin_get_by_name(GST_BIN(red), nombre);
            GstAppSinkCallbacks cb{};
            cb.new_sample = &Lector::alLlegar;
            gst_app_sink_set_callbacks(GST_APP_SINK(s), &cb, lector, nullptr);
            gst_object_unref(s);
        }
        gst_element_set_state(red, GST_STATE_PLAYING);
        const auto ahora = [&]() { return static_cast<std::int64_t>(reloj.ahora()); };
        const auto largo = [&](std::int64_t desde) { return std::max(video.hueco(desde, ahora()), audio.hueco(desde, ahora())); };

        esperar(3 * kS);
        CHECK(video.cuantos() > 30 && audio.cuantos() > 30, "hay datos desde el principio, sin esperar el retardo");
        esperar(9 * kS);
        const std::int64_t normal = largo(ahora() - 5 * kS);
        std::printf("en régimen: retardo %.2f s, hueco %.0f ms\n", static_cast<double>(r.retardoNs()) / 1e9, static_cast<double>(normal) / 1e6);
        CHECK(r.retardoNs() >= 5 * kS && r.retardoNs() < 8 * kS, "el retardo pedido, o un tramo más");
        CHECK(normal < 500'000'000, "en régimen no hay huecos");

        // Tapar y destapar lo antes que se deja.
        const std::int64_t t = ahora();
        r.tapar(0);
        CHECK(r.retardoNs() == 0, "tapado no hay retardo");
        esperar(Retardo<int>::kTapadoMinimoNs - (ahora() - t));
        r.destapar();
        esperar(10 * kS);
        const std::int64_t corte = largo(t);
        std::printf("tapar y destapar a los %.1f s: hueco %.0f ms, retardo %.2f s\n", static_cast<double>(Retardo<int>::kTapadoMinimoNs) / 1e9,
                    static_cast<double>(corte) / 1e6, static_cast<double>(r.retardoNs()) / 1e9);
        CHECK(corte < 2 * kS, "destapar apenas se puede no deja la conexión sin datos");
        CHECK(r.retardoNs() >= 5 * kS, "y el retardo vuelve entero");
        {
            const std::lock_guard<std::mutex> l(video.mu);
            CHECK(std::is_sorted(video.pts.begin(), video.pts.end()), "la hora de los cuadros nunca va para atrás");
        }
        parar(red);
    }
    parar(cod);
    std::printf("== test_retardo_salida: %s ==\n", fallos == 0 ? "OK" : "FALLOS");
    return fallos == 0 ? 0 : 1;
}
