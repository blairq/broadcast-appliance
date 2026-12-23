// test_entrada_renegocia.cpp — una entrada cuya señal se renegocia apenas arranca
//
// Con el PTZ digital, la entrada tiene dos ramas de video desde un tee: la de siempre y la de
// la «toma entera». Si la señal se renegocia después del primer cuadro (en Windows, cualquier
// cámara de red: d3d12convert vuelve a pedir memoria), el pedido (ALLOCATION) recorre las dos
// ramas y espera a cada una. La de la toma entera estaba parada en su precarga hasta que la
// entrada pasara a PLAYING, y para eso la otra rama necesitaba el segundo cuadro: no pasaba
// ninguno más, para siempre (2026-12-22, tres cámaras por red en Windows: 0 cuadros).
//
// Acá la renegociación se fuerza en cualquier sistema: el primer cuadro sale de un tamaño y los
// demás de otro. Con GStreamer y nuestros plugins (sin ellos: SKIP).

#include "Motor.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"

#include <gst/gst.h>

#include <chrono>
#include <cstdio>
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
    for (const char* e : {"intersink", "intersrc", "concat", "videotestsrc", "videorate", "baptz"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    Motor::Config cfg;
    cfg.prefijoAnillos = "BA.Audio.PruebaRn" + std::to_string(getpid()) + ".";
    cfg.sinkEscucha = "fakesink sync=true"; // nada por los parlantes
    Motor motor(cfg);
    int fallos = 0;
    if (const std::string e = motor.iniciar(); !e.empty()) {
        std::printf("FALLO: el motor no arranca: %s\n", e.c_str());
        return 1;
    }
    const std::string senal =
        "videotestsrc is-live=true num-buffers=1 ! video/x-raw,width=320,height=240,framerate=30/1 ! concat name=c "
        "videotestsrc is-live=true ! video/x-raw,width=640,height=360,framerate=30/1 ! c. c.";
    const std::string ptz = R"({"alfa":false,"video":[{"elemento":"baptz","id":"ptz"}]})";
    const std::string e = motor.agregarEntrada("camara", {{"pipeline", senal}, {"audio", false}, {"filtros", ptz}}, {{"global", true}});
    if (!e.empty()) {
        std::printf("FALLO: la entrada: %s\n", e.c_str());
        ++fallos;
    }
    // Sin nadie que la mire pasa a 2 cuadros por segundo: en 6 s, varios.
    int cuadros = 0;
    for (int k = 0; k < 60 && cuadros < 3; ++k) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        cuadros = motor.estado()["entradas"]["camara"].value("cuadros", 0);
    }
    std::printf("cuadros después de renegociar: %d\n", cuadros);
    if (cuadros < 3) {
        std::printf("FALLO: la entrada se quedó sin video al renegociar en el arranque\n");
        ++fallos;
    }
    motor.detener();
    std::printf(fallos == 0 ? "OK\n" : "%d fallos\n", fallos);
    return fallos == 0 ? 0 : 1;
}
