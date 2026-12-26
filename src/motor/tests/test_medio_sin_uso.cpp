// test_medio_sin_uso.cpp — un archivo con sonido, cargado en una escena que no está al aire
//
// Una entrada que nadie mira pasa a 2 cuadros por segundo. En un archivo se contaban por el
// reloj: el primero pasaba, los que seguían se tiraban, y videorate (que suelta un cuadro al ver
// el siguiente) no daba ninguno. Con el audio ya lleno, el decodificador se quedaba esperando:
// el archivo no arrancaba nunca, y al salir al aire se veía en negro y sin sonido hasta el final
// (2026-12-23, OurCouncil en Windows: cargado 8 s antes de salir). Sin audio no se trababa: por
// eso el archivo de esta prueba lo lleva.
//
// Con GStreamer y nuestros plugins (sin ellos, o sin con qué hacer el archivo: SKIP).

#include "Entrada.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"

#include <gst/gst.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
#if defined(_WIN32)
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

using namespace ba::motor;
using json = nlohmann::json;

namespace {
int fallos = 0;
void revisar(bool ok, const char* que) {
    std::printf("%s: %s\n", ok ? "ok" : "FALLO", que);
    if (!ok) ++fallos;
}

/// Diez segundos de video H.264 con audio AAC. false si no hay con qué hacerlo.
bool hacerArchivo(const std::string& ruta) {
    const char* enc = hayFabrica("x264enc") ? "x264enc" : hayFabrica("openh264enc") ? "openh264enc"
                    : hayFabrica("vtenc_h264")                                       ? "vtenc_h264"
                                                                                     : nullptr;
    if (enc == nullptr) return false;
    for (const char* e : {"mp4mux", "h264parse", "avenc_aac", "aacparse"})
        if (!hayFabrica(e)) return false;
    const std::string d = std::string("mp4mux name=m ! filesink location=") + entreComillas(ruta) +
                          " videotestsrc num-buffers=300 ! video/x-raw,width=320,height=180,framerate=30/1 ! videoconvert ! " + enc +
                          " ! h264parse ! queue ! m. audiotestsrc num-buffers=469 samplesperbuffer=1024 ! "
                          "audio/x-raw,rate=48000,channels=2 ! audioconvert ! avenc_aac ! aacparse ! queue ! m.";
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return false;
    }
    gst_element_set_state(p, GST_STATE_PLAYING);
    GstBus* bus = gst_element_get_bus(p);
    GstMessage* m = gst_bus_timed_pop_filtered(bus, 30 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    const bool ok = m != nullptr && GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS;
    if (m != nullptr) gst_message_unref(m);
    gst_object_unref(bus);
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(p);
    return ok;
}
} // namespace

int main() {
#if defined(BA_TEST_GST_RAIZ)
    g_setenv("BA_GST_RAIZ", BA_TEST_GST_RAIZ, FALSE);
#endif
#if defined(BA_TEST_GST_PLUGINS)
    g_setenv("BA_GST_PLUGINS_EXTRA", BA_TEST_GST_PLUGINS, FALSE);
#endif
    std::string err;
    if (!iniciarGStreamer(&err)) {
        std::printf("SKIP: sin GStreamer (%s)\n", err.c_str());
        return 77;
    }
    for (const char* e : {"intersink", "uridecodebin3", "videorate"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    const std::filesystem::path mp4 =
        std::filesystem::temp_directory_path() / ("ba_test_medio_sin_uso_" + std::to_string(getpid()) + ".mp4");
    std::error_code ec;
    if (!hacerArchivo(mp4.string())) {
        std::filesystem::remove(mp4, ec);
        std::printf("SKIP: no hay con qué hacer un MP4 con sonido\n");
        return 77;
    }
    {
        Reloj reloj;
        Lienzo lz;
        lz.ancho = 640;
        lz.alto = 360;
        for (const bool bucle : {false, true}) {
            Entrada::Inicio inicio;
            inicio.enUso = false; // en una escena que no está al aire
            Entrada medio(reloj, lz, bucle ? "bucle" : "archivo",
                          json{{"medio", true}, {"local_file", mp4.string()}, {"looping", bucle}}, inicio);
            const auto correr = [&](int ms) {
                const auto fin = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
                while (std::chrono::steady_clock::now() < fin) {
                    medio.tic();
                    medio.refrescarEstado();
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
                return medio.estado();
            };
            // Lo que tarda en abrirse no es lo que se prueba: el primero carga los plugins, y bajo Wine en
            // el CI eso solo pasa los 4 s. El que no arranca nunca (la falla de arriba) agota la espera.
            for (int i = 0; i < 30; ++i) {
                const json e = correr(500);
                if (e.value("cuadros", 0) > 0 && e.value("bloques_audio", 0) > 0) break;
            }
            const json antes = correr(3500);
            std::printf("%s, 3,5 s sin uso: %d cuadros, %d bloques, %s\n", bucle ? "con repetición" : "sin repetición",
                        antes.value("cuadros", 0), antes.value("bloques_audio", 0), antes.value("medio", "").c_str());
            revisar(antes.value("cuadros", 0) > 0 && antes.value("bloques_audio", 0) > 0, "sin uso, el archivo arranca");
            revisar(antes.value("medio", "") == "playing", "y va a su ritmo: no terminó antes de hora");
            medio.ponerEnUso(true);
            const json ya = correr(2000);
            std::printf("  2 s en uso: %d cuadros, %d bloques\n", ya.value("cuadros", 0), ya.value("bloques_audio", 0));
            revisar(ya.value("cuadros", 0) >= antes.value("cuadros", 0) + 30, "al salir al aire hay imagen");
            revisar(ya.value("bloques_audio", 0) > antes.value("bloques_audio", 0) + 20, "y sonido");
        }
    }
    std::filesystem::remove(mp4, ec);
    std::printf(fallos == 0 ? "test_medio_sin_uso: OK\n" : "test_medio_sin_uso: %d fallos\n", fallos);
    return fallos == 0 ? 0 : 1;
}
