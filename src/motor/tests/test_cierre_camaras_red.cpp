// ============================================================================
// src/motor/tests/test_cierre_camaras_red.cpp — cerrar el programa con cámaras de red
//
// El motor se apagaba sin cerrar los orígenes de red (OrigenRed): el proceso salía
// con los hilos de SRT andando y se caía en los destructores de salida (en una Mac,
// 2026-12-22: CRcvQueue::worker, CEPoll::wait). Cada caso corre en un PROCESO aparte
// (este mismo programa, con argumentos), que arma el motor, lo apaga y vuelve de
// main, como la app: tiene que salir con 0, sin orígenes vivos y sin tardar.
// ============================================================================
#include "Motor.hpp"
#include "OrigenRed.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"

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
using json = nlohmann::json;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++fallos;                                                                                        \
        }                                                                                                    \
    } while (0)

void esperar(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
std::int64_t ahoraMs() { return g_get_monotonic_time() / 1000; }

/// Lo que tarda como mucho en apagarse el motor, con cámaras que contestan o que no.
constexpr std::int64_t kTopeApagarMs = 8000;

/// El proceso de un caso: el motor con esas cámaras `ms` milisegundos, y a salir.
int hijo(int ms, const std::vector<std::string>& uris) {
    {
        Motor::Config cfg;
        cfg.lienzo.ancho = 320;
        cfg.lienzo.alto = 180;
        cfg.prefijoAnillos = "";
        cfg.sinkEscucha = "fakesink";
        Motor m(cfg);
        CHECK(m.iniciar().empty(), "el motor arranca");
        json capas = json::array();
        for (std::size_t i = 0; i < uris.size(); ++i) {
            const std::string id = "cam" + std::to_string(i);
            m.agregarEntrada(id, json{{"uri", uris[i]}});
            capas.push_back({{"entrada", id}});
        }
        m.definirEscena({{"nombre", "A"}, {"capas", capas}});
        m.alAire("A");
        esperar(ms);
        CHECK(origen_red::vivos() > 0, "hay cámaras de red andando antes de apagar");
        const std::int64_t t0 = ahoraMs();
        m.detener();
        const std::int64_t tardo = ahoraMs() - t0;
        std::printf("apagar el motor: %d ms\n", static_cast<int>(tardo));
        CHECK(tardo < kTopeApagarMs, "el motor se apaga sin quedarse esperando a una cámara");
    }
    CHECK(origen_red::vivos() == 0, "apagado el motor, no queda ninguna cámara de red andando");
    std::fflush(stdout);
    return fallos == 0 ? 0 : 1;
}

/// Una cámara SRT de esta máquina (H.264 y AAC en MPEG-TS), que escucha en `puerto`.
GstElement* camara(int puerto) {
    const std::string d = "videotestsrc is-live=true ! video/x-raw,width=320,height=180,framerate=30/1 ! "
                          "x264enc tune=zerolatency speed-preset=ultrafast key-int-max=15 ! h264parse "
                          "config-interval=-1 ! mpegtsmux name=m ! "
                          "srtsink uri=srt://127.0.0.1:" +
                          std::to_string(puerto) +
                          "?mode=listener wait-for-connection=false latency=60 "
                          "audiotestsrc is-live=true ! audioconvert ! avenc_aac ! aacparse ! m.";
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        std::printf("la cámara de prueba: %s\n", e->message);
        g_error_free(e);
    }
    if (p != nullptr) gst_element_set_state(p, GST_STATE_PLAYING);
    return p;
}

/// El proceso de las cámaras de prueba: emiten hasta que se cierra su entrada (o se va quien lo abrió).
int procesoCamaras(int base) {
    GstElement* camaras[] = {camara(base), camara(base + 1)};
    std::printf("listo\n");
    std::fflush(stdout);
    while (std::getchar() != EOF) {
    }
    for (GstElement* p : camaras)
        if (p != nullptr) {
            gst_element_set_state(p, GST_STATE_NULL);
            gst_object_unref(p);
        }
    return 0;
}

/// Las cámaras, en OTRO proceso y antes que nada: con SRT andando en este, fork() (el de
/// g_subprocess_newv) corre en el hijo la limpieza de libsrt (cleanupAtFork), que a veces espera
/// un candado que tenía un hilo que ahí no existe, y el test quedaba colgado sin llegar a probar.
GSubprocess* abrirCamaras(const char* yo, int base) {
    const std::string sBase = std::to_string(base);
    GError* e = nullptr;
    GSubprocess* p = g_subprocess_new(
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE), &e, yo, "camaras",
        sBase.c_str(), nullptr);
    if (p == nullptr) {
        std::printf("las cámaras de prueba: %s\n", e != nullptr ? e->message : "?");
        if (e != nullptr) g_error_free(e);
        return nullptr;
    }
    // Hasta que las dos emiten (lo que diga antes, de la carga de GStreamer, se saltea).
    GDataInputStream* sale = g_data_input_stream_new(g_subprocess_get_stdout_pipe(p));
    g_filter_input_stream_set_close_base_stream(G_FILTER_INPUT_STREAM(sale), FALSE); // si no, un aviso suyo la mata (SIGPIPE)
    bool listas = false;
    while (char* linea = g_data_input_stream_read_line(sale, nullptr, nullptr, nullptr)) {
        // En Windows el fin de línea es \r\n: sin sacar el \r nunca era «listo» y esto esperaba para siempre.
        listas = std::string(g_strchomp(linea)) == "listo";
        g_free(linea);
        if (listas) break;
    }
    g_object_unref(sale);
    CHECK(listas, "las cámaras de prueba arrancan");
    return p;
}

/// Corre un caso en su proceso. No tiene que caerse ni quedar vivo.
void caso(const char* yo, const char* nombre, int ms, const std::vector<std::string>& uris) {
    const std::string sMs = std::to_string(ms);
    std::vector<const char*> args{yo, "hijo", sMs.c_str()};
    for (const auto& u : uris)
        args.push_back(u.c_str());
    args.push_back(nullptr);
    GError* e = nullptr;
    GSubprocess* p = g_subprocess_newv(args.data(), G_SUBPROCESS_FLAGS_NONE, &e);
    if (p == nullptr) {
        std::printf("FALLO: %s: no se pudo abrir el proceso (%s)\n", nombre, e != nullptr ? e->message : "?");
        if (e != nullptr) g_error_free(e);
        ++fallos;
        return;
    }
    // Un proceso que no termina de salir se corta: es una de las dos formas de la falla.
    GCancellable* corte = g_cancellable_new();
    std::atomic<bool> listo{false};
    std::thread vigia([&]() {
        const std::int64_t hasta = ahoraMs() + ms + kTopeApagarMs + 10000;
        while (!listo && ahoraMs() < hasta)
            esperar(20);
        if (!listo) g_cancellable_cancel(corte);
    });
    const bool termino = g_subprocess_wait(p, corte, nullptr);
    listo = true;
    vigia.join();
    if (!termino) {
        std::printf("FALLO: %s: el proceso no terminó de cerrar\n", nombre);
        ++fallos;
        g_subprocess_force_exit(p);
        g_subprocess_wait(p, nullptr, nullptr);
    } else if (!g_subprocess_get_if_exited(p)) {
        std::printf("FALLO: %s: el proceso se cayó al cerrar (señal %d)\n", nombre,
                    g_subprocess_get_term_sig(p));
        ++fallos;
    } else if (const int r = g_subprocess_get_exit_status(p); r != 0) {
        std::printf("FALLO: %s: el proceso salió con %d\n", nombre, r);
        ++fallos;
    } else {
        std::printf("%s: bien\n", nombre);
    }
    g_object_unref(corte);
    g_object_unref(p);
}
} // namespace

int main(int argc, char** argv) {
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
    for (const char* f : {"intersink", "compositor", "srtsrc", "srtsink", "tsdemux", "mpegtsmux", "x264enc",
                          "h264parse", "avenc_aac"})
        if (!hayFabrica(f)) {
            std::printf("SKIP: falta %s\n", f);
            return 77;
        }
    if (argc > 3 && std::string(argv[1]) == "hijo")
        return hijo(std::atoi(argv[2]), std::vector<std::string>(argv + 3, argv + argc));
    if (argc > 2 && std::string(argv[1]) == "camaras") return procesoCamaras(std::atoi(argv[2]));

    const int base = 21000 + static_cast<int>(g_get_real_time() / 1000 % 15000);
    const auto srt = [&](int n) { return "srt://127.0.0.1:" + std::to_string(base + n) + "?mode=caller"; };
    GSubprocess* camaras = abrirCamaras(argv[0], base);
    CHECK(camaras != nullptr, "el proceso de las cámaras");
    caso(argv[0], "dos cámaras SRT andando", 4000, {srt(0), srt(1)});
    // Nadie escucha en esos puertos: el origen vuelve a llamar una y otra vez.
    caso(argv[0], "dos cámaras SRT que no contestan", 4000, {srt(2), srt(3)});
    // Recién agregadas: se apaga mientras se están conectando.
    caso(argv[0], "cerrar mientras conectan", 300, {srt(0), srt(2)});
    // Una cámara RTSP muda: acepta la conexión y no contesta nada (con una dirección que no
    // existe, según la red, falla enseguida y no prueba la espera).
    GSocketListener* muda = g_socket_listener_new();
    const guint16 puertoMuda = g_socket_listener_add_any_inet_port(muda, nullptr, nullptr);
    CHECK(puertoMuda != 0, "la cámara muda escucha");
    if (hayFabrica("rtspsrc") && puertoMuda != 0)
        caso(argv[0], "una cámara RTSP que no contesta", 1500,
             {"rtsp://127.0.0.1:" + std::to_string(puertoMuda) + "/nada"});
    g_object_unref(muda);
    if (camaras != nullptr) {
        g_subprocess_force_exit(camaras);
        g_subprocess_wait(camaras, nullptr, nullptr);
        g_object_unref(camaras);
    }
    if (fallos == 0) std::printf("test_cierre_camaras_red: OK\n");
    return fallos == 0 ? 0 : 1;
}
