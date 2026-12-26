// ============================================================================
// src/motor/tests/test_abrir_con_srt.cpp — abrir procesos con SRT andando
//
// Con SRT emitiendo en el mismo proceso, uno de cada diez hijos quedaba colgado antes de
// arrancar, y quien lo abría con él (platform/SrtYFork.hpp). Solo en una Mac: en Linux no
// está medido y en Windows no hay fork().
// ============================================================================
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "platform/SrtYFork.hpp"

#include <gio/gio.h>
#include <gst/gst.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

using namespace ba::motor;

int main() {
#if !defined(__APPLE__)
    std::printf("SKIP: es de macOS\n");
    return 77;
#else
#if defined(BA_TEST_GST_RAIZ)
    g_setenv("BA_GST_RAIZ", BA_TEST_GST_RAIZ, FALSE);
#endif
    std::string err;
    if (!iniciarGStreamer(&err)) {
        std::printf("SKIP: sin GStreamer (%s)\n", err.c_str());
        return 77;
    }
    if (!hayFabrica("srtsink") || !hayFabrica("srtsrc")) {
        std::printf("SKIP: falta SRT\n");
        return 77;
    }
    // Dos que emiten y dos que reciben: los hilos de SRT, con los candados ocupados.
    const int base = 21000 + static_cast<int>(g_get_real_time() / 1000 % 15000);
    std::vector<GstElement*> tubos;
    for (int i = 0; i < 2; ++i) {
        const std::string uri = "srt://127.0.0.1:" + std::to_string(base + i);
        for (const std::string& d : {"audiotestsrc is-live=true samplesperbuffer=64 ! srtsink uri=" + uri +
                                         "?mode=listener wait-for-connection=false",
                                     "srtsrc uri=" + uri + "?mode=caller ! fakesink"}) {
            GstElement* p = gst_parse_launch(d.c_str(), nullptr);
            if (p == nullptr) continue;
            gst_element_set_state(p, GST_STATE_PLAYING);
            tubos.push_back(p);
        }
    }
    std::this_thread::sleep_for(std::chrono::seconds(2));
    if (!ba::platform::srtSinLimpieza()) {
        std::printf("FALLO: libsrt se cargó y no se le anuló la limpieza\n");
        return 1;
    }
    // Si un hijo se cuelga, quien lo abre queda esperándolo: lo corta otro hilo.
    static constexpr int kProcesos = 200, kTopeSeg = 60;
    std::atomic<int> abiertos{0};
    std::thread([&abiertos]() {
        std::this_thread::sleep_for(std::chrono::seconds(kTopeSeg));
        std::printf("FALLO: se colgó al abrir el proceso %d de %d\n", abiertos.load() + 1, kProcesos);
        std::fflush(stdout);
        std::_Exit(1);
    }).detach();
    int fallos = 0;
    for (; abiertos < kProcesos; ++abiertos) {
        GSubprocess* p = g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, nullptr, "/usr/bin/true", nullptr);
        if (p == nullptr || !g_subprocess_wait_check(p, nullptr, nullptr)) ++fallos;
        if (p != nullptr) g_object_unref(p);
    }
    for (GstElement* p : tubos) {
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(p);
    }
    std::printf("%d procesos con SRT andando, %d fallaron\n", kProcesos, fallos);
    std::fflush(stdout);
    std::_Exit(fallos == 0 ? 0 : 1); // el hilo que corta sigue: sin pasar por los destructores
#endif
}
