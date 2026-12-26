// ============================================================================
// src/motor/tests/test_motor_cortes.cpp — ni un cuadro negro al pasar de escena
//
// Dos escenas de un color entero (roja y verde), así cualquier cuadro del PROGRAMA que no sea
// roja, verde o la mezcla de las dos es un error. Con una y con dos salidas, con corte y con
// mezcla, mira TODOS los cuadros en dos lados: la vista del programa y una grabación, que
// después se decodifica entera.
//
// Lo que lo hacía fallar (2026-12-22, ver Composicion::Corte): el corte se hacía cuando el
// primer cuadro de la escena nueva LLEGABA al mezclador, que compone atrasado (la latencia del
// estudio). Por eso hace falta una fuente en vivo (el tono): sin latencia no se veía. De paso
// dice cuánto tarda cada pase, desde el pedido hasta el primer cuadro que muestra la nueva.
//
// BA_CORTES=<n>: los pases de cada caso (de fábrica 16; 200 para revisar a fondo).
// ============================================================================
#include "Motor.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Salidas.hpp"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace ba::motor;
using json = nlohmann::json;
using reloj_t = std::chrono::steady_clock;

namespace {
int g_fallos = 0;
#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++g_fallos;                                                   \
        }                                                                 \
    } while (0)

void esperar(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

/// Lo que se vio: cuántos cuadros, cuántos sin ninguna de las dos escenas, cuántos cambios.
struct Cuenta {
    int cuadros = 0, negros = 0, otros = 0, cambios = 0;
    char ultima = 0;
    void cuadro(int r, int g, int b) {
        ++cuadros;
        if (r + g + b < 130) ++negros; // la mezcla de las dos suma siempre ~255
        else if (b > 90) ++otros;
        const char c = r > 170 && g < 85 ? 'R' : g > 170 && r < 85 ? 'V' : 0;
        if (c != 0 && c != ultima) {
            if (ultima != 0) ++cambios;
            ultima = c;
        }
    }
};

/// Todos los cuadros de un archivo, decodificados (el píxel del medio).
Cuenta contarArchivo(const std::string& archivo) {
    Cuenta c;
    const std::string d = "filesrc name=f ! matroskademux ! decodebin ! videoconvert ! videoscale ! "
                          "video/x-raw,format=BGRA,width=64,height=36 ! appsink name=s sync=false";
    GstElement* p = gst_parse_launch(d.c_str(), nullptr);
    if (p == nullptr) return c;
    GstElement* f = gst_bin_get_by_name(GST_BIN(p), "f");
    g_object_set(f, "location", archivo.c_str(), nullptr);
    gst_object_unref(f);
    GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s");
    gst_element_set_state(p, GST_STATE_PLAYING);
    while (GstSample* m = gst_app_sink_try_pull_sample(GST_APP_SINK(s), 10 * GST_SECOND)) {
        GstMapInfo i;
        if (GstBuffer* b = gst_sample_get_buffer(m); b != nullptr && gst_buffer_map(b, &i, GST_MAP_READ)) {
            const guint8* q = i.data + (18 * 64 + 32) * 4;
            c.cuadro(q[2], q[1], q[0]);
            gst_buffer_unmap(b, &i);
        }
        gst_sample_unref(m);
    }
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(s);
    gst_object_unref(p);
    return c;
}

json color(const char* c) { return {{"tipo", "color"}, {"color", c}, {"ancho", 320}, {"alto", 180}}; }

void caso(Motor& m, const std::filesystem::path& dir, const char* transicion, int ms, int salidas, int pases) {
    Grabacion::Config gc;
    gc.carpeta = dir.string();
    gc.nombre = std::string(transicion) + std::to_string(salidas);
    gc.tramoSeg = 0;
    gc.kbps = 3000;
    Grabacion g(m.reloj(), gc);
    Fuentes f;
    f.video = m.productorDeVideo("programa", &f.latVideoNs);
    f.audios.push_back(m.productorDeBus("programa", &f.latAudioNs));
    CHECK(g.iniciar(f).empty(), "grabar");
    esperar(1000);

    CHECK(m.verPedir("programa", 320, 180).empty(), "la vista del programa");
    std::mutex mu;
    Cuenta vista;
    char espero = 0;
    reloj_t::time_point pedido;
    std::vector<int> tardan;
    m.verAvisar("programa", [&](const Cuadro& c) {
        if (c.bgra.empty()) return;
        const std::uint8_t* q = c.bgra.data() + static_cast<std::size_t>(c.alto / 2) * c.stride + static_cast<std::size_t>(c.ancho / 2) * 4;
        const std::lock_guard<std::mutex> l(mu);
        vista.cuadro(q[2], q[1], q[0]);
        if (espero != 0 && (espero == 'R' ? q[2] > 30 && q[1] < 240 : q[1] > 30 && q[2] < 240)) {
            tardan.push_back(static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(reloj_t::now() - pedido).count()));
            espero = 0;
        }
    });
    esperar(500);
    for (int n = 0; n < pases; ++n) {
        const bool roja = n % 2 == 0; // al aire está la verde
        m.armar(roja ? "Roja" : "Verde");
        m.esperarCola();
        esperar(120 + (n * 7) % 33); // en cualquier punto del cuadro
        {
            const std::lock_guard<std::mutex> l(mu);
            espero = roja ? 'R' : 'V';
            pedido = reloj_t::now();
        }
        m.take(transicion, ms);
        for (int i = 0; i < 3000; i += 5) {
            esperar(5);
            const std::lock_guard<std::mutex> l(mu);
            if (espero == 0) break;
        }
        esperar(ms + 150);
    }
    m.verAvisar("programa", nullptr);
    m.verSoltar("programa");
    g.parar();
    Cuenta grabada;
    const auto archivos = g.archivos();
    CHECK(archivos.size() == 1, "un archivo");
    if (!archivos.empty()) grabada = contarArchivo(archivos.front());
    std::sort(tardan.begin(), tardan.end());
    const auto p = [&](double q) { return tardan.empty() ? -1 : tardan[static_cast<std::size_t>(q * static_cast<double>(tardan.size() - 1))]; };
    std::printf("%s, %d salida(s), latencia del estudio %lld ms: %d pases; vista: %d cuadros, %d negros; grabación: %d cuadros, %d negros; "
                "tarda (ms) p50 %d, p95 %d, max %d\n",
                transicion, salidas, static_cast<long long>(m.reloj().latencia() / 1000000), pases, vista.cuadros, vista.negros,
                grabada.cuadros, grabada.negros, p(0.5), p(0.95), p(1.0));
    std::fflush(stdout);
    CHECK(vista.negros == 0 && vista.otros == 0, "la vista: ni un cuadro que no sea de las dos escenas");
    CHECK(grabada.negros == 0 && grabada.otros == 0, "la grabación: ni un cuadro que no sea de las dos escenas");
    CHECK(grabada.cambios == pases, "la grabación tiene todos los pases");
    CHECK(static_cast<int>(tardan.size()) == pases, "todos los pases salieron");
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
    for (const char* e : {"intersink", "compositor", "imagefreeze", "audiomixer", "level", "matroskademux"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    const char* n = std::getenv("BA_CORTES");
    const int pases = std::max(2, (n != nullptr ? std::atoi(n) : 16) / 2 * 2); // par: termina en la verde
    const auto dir = std::filesystem::temp_directory_path() / ("ba_test_cortes_" + std::to_string(g_get_real_time()));
    Motor::Config cfg;
    cfg.lienzo.ancho = 320;
    cfg.lienzo.alto = 180;
    cfg.prefijoAnillos = "";
    cfg.sinkEscucha = "fakesink";
    {
        Motor m(cfg);
        CHECK(m.iniciar().empty(), "el motor arranca");
        CHECK(m.agregarEntrada("rojo", color("#FF0000")).empty(), "rojo");
        CHECK(m.agregarEntrada("verde", color("#00FF00")).empty(), "verde");
        CHECK(m.agregarEntrada("tono", json{{"pipeline_audio", "audiotestsrc is-live=true wave=sine volume=0.25 freq=440"}}).empty(), "tono");
        m.definirEscena({{"nombre", "Roja"}, {"capas", {{{"entrada", "rojo"}}}}});
        m.definirEscena({{"nombre", "Verde"}, {"capas", {{{"entrada", "verde"}}, {{"entrada", "tono"}}}}});
        m.alAire("Verde");
        esperar(3000);
        caso(m, dir, "corte", 0, 1, pases);
        caso(m, dir, "mezcla", 200, 1, pases);
        CHECK(m.crearSalida("b", "Salida B").empty(), "la segunda salida");
        m.esperarCola();
        m.alAire("Roja", "b");
        esperar(2000);
        caso(m, dir, "corte", 0, 2, pases);
        caso(m, dir, "mezcla", 200, 2, pases);
        m.detener();
    }
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    if (g_fallos == 0) std::printf("test_motor_cortes: OK\n");
    return g_fallos == 0 ? 0 : 1;
}
