// test_motor_cuidado.cpp — ocultar rostros en una salida (Cuidado.hpp, baocultar)
//
//   - el programa queda limpio y el cuidado es otro productor;
//   - la cara sale tapada y el resto del cuadro se ve;
//   - armado sin tapar pasa todo, y al tapar no sale ni un cuadro más con la cara limpia;
//   - una entrada de «ver» no se tapa, y con otra encima sí;
//   - sin detector, el cuadro entero tapado: nunca la imagen limpia.
#include "Motor.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"

#include <gst/gst.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

using namespace ba::motor;
using json = nlohmann::json;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++fallos;                                                        \
        }                                                                    \
    } while (0)

void esperar(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

/// Lo distintos que son dos cuadros en una zona (promedio por canal).
double distinto(const Cuadro& a, const std::vector<std::uint8_t>& b, int strideB, int x0, int y0, int x1, int y1) {
    double s = 0;
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            for (int k = 0; k < 3; ++k, ++n)
                s += std::abs(a.bgra.data()[y * a.stride + x * 4 + k] - b[static_cast<std::size_t>(y * strideB + x * 4 + k)]);
    return n > 0 ? s / n : 0;
}

// La cara de tests/datos/cara.jpg (una ilustración del proyecto), en 640x360.
constexpr int kX0 = 210, kY0 = 60, kX1 = 260, kY1 = 130;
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
    for (const char* e : {"intersink", "compositor", "imagefreeze", "jpegdec", "baocultar"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    Motor::Config cfg;
    cfg.lienzo.ancho = 640;
    cfg.lienzo.alto = 360;
    cfg.prefijoAnillos = "";
    cfg.sinkEscucha = "fakesink";
    Motor m(cfg);
    CHECK(m.iniciar().empty(), "el motor arranca");
    CHECK(m.agregarEntrada("clase", json{{"tipo", "imagen"}, {"archivo", BA_TEST_CARA}}).empty(), "la imagen con la cara");
    CHECK(m.agregarEntrada("encima", json{{"tipo", "color"}, {"color", "#00000000"}, {"ancho", 640}, {"alto", 360}}).empty(), "algo encima");
    m.definirEscena({{"nombre", "Clase"}, {"capas", {{{"entrada", "clase"}}}}});
    m.definirEscena({{"nombre", "Con algo"}, {"capas", {{{"entrada", "clase"}, {"orden", 0}}, {{"entrada", "encima"}, {"orden", 1}}}}});
    m.alAire("Clase");
    CHECK(m.productorDeVideo("cuidado").empty(), "sin pedirlo no hay otro productor");
    CHECK(m.productorDeVideo("publico") == "video:programa", "y lo público es el programa");
    m.verPedir("programa", 640, 360);
    std::vector<std::uint8_t> limpio;
    int stride = 0;
    {
        Cuadro c;
        std::uint64_t serie = 0;
        for (int i = 0; i < 60 && !(m.verUltimo("programa", c, serie) && c.bgra.data()[180 * c.stride + 4 * 200 + 1] > 20); ++i) esperar(100);
        CHECK(!c.bgra.empty(), "se ve el programa");
        if (c.bgra.empty()) return 1;
        stride = c.stride;
        limpio.assign(c.bgra.data(), c.bgra.data() + static_cast<std::size_t>(stride) * 360);
    }
    // Lo que se ve en lo cuidado: cuánto cambia la cara y cuánto una esquina sin caras.
    std::mutex mu;
    double cara = -1, resto = -1;
    int cuadros = 0, limpios = 0;
    m.verPedir("publico@prueba", 640, 360);
    m.verAvisar("publico@prueba", [&](const Cuadro& c) {
        std::lock_guard<std::mutex> l(mu);
        cara = distinto(c, limpio, stride, kX0, kY0, kX1, kY1);
        resto = distinto(c, limpio, stride, 440, 10, 620, 60);
        ++cuadros;
        limpios += cara < 4 ? 1 : 0;
    });
    const auto ver = [&](int ms) {
        esperar(ms);
        std::lock_guard<std::mutex> l(mu);
        std::printf("   cara %.1f, resto %.1f, %d cuadros, %d limpios; %s\n", cara, resto, cuadros, limpios,
                    m.estado()["salidas"]["principal"]["cuidado"].dump().c_str());
        const auto r = std::tuple(cara, resto, cuadros, limpios);
        cuadros = limpios = 0;
        return r;
    };
    const json aj{{"modelos", BA_TEST_MODELOS}, {"detector", "yunet"}};
    const auto con = [&](std::initializer_list<std::pair<const char*, json>> mas) {
        json j = aj;
        for (const auto& [k, v] : mas) j[k] = v;
        CHECK(m.cuidar("", j).empty(), "cuidar");
        m.esperarCola();
    };
    con({{"tapar", true}});
    std::int64_t lat = 0, latP = 0;
    CHECK(m.productorDeVideo("cuidado", &lat) == "video:programa:cuidado", "el productor cuidado");
    CHECK(m.productorDeVideo("publico") == "video:programa:cuidado", "lo público, el cuidado");
    m.productorDeVideo("programa", &latP);
    CHECK(lat - latP >= 300'000'000, "dice su demora");
    {
        const auto [c, r, n, l] = ver(3000);
        CHECK(n > 20 && c > 8, "la cara, tapada");
        CHECK(r < 4, "el resto se ve");
        CHECK(l == 0 || l < 10, "limpios, solo los que quedaban de antes de pedirlo");
    }
    con({{"tapar", false}});
    {
        const auto [c, r, n, l] = ver(2000);
        CHECK(n > 20 && c < 4, "armado sin tapar: pasa");
    }
    con({{"tapar", true}});
    esperar(150); // lo que ya estaba entregado
    ver(0);
    {
        const auto [c, r, n, l] = ver(1500);
        CHECK(n > 10 && l == 0 && r < 4, "al tapar, ni un cuadro más con la cara limpia, y sin tapar todo");
    }
    con({{"ver", json::array({"clase"})}});
    {
        const auto [c, r, n, l] = ver(2500);
        CHECK(c < 4, "la que se eligió no tapar, se ve");
    }
    m.alAire("Con algo");
    {
        ver(1500);
        const auto [c, r, n, l] = ver(1500);
        CHECK(n > 10 && l == 0, "con otra cosa encima, se tapa");
    }
    con({{"ver", json::array({"clase"})}, {"sin_caras", json::array({"encima"})}});
    {
        ver(1500);
        const auto [c, r, n, l] = ver(1500);
        CHECK(c < 4, "si lo de encima nunca lleva gente, se ve");
    }
    // Sin detector: nunca limpio.
    m.cuidar("", nullptr);
    m.esperarCola();
    esperar(300);
    CHECK(m.productorDeVideo("cuidado").empty(), "al sacarlo no queda el productor");
    CHECK(m.cuidar("", json{{"modelos", "/no/esta"}, {"detector", "yunet"}}).empty(), "cuidar sin modelo");
    m.esperarCola();
    esperar(800);
    ver(0);
    {
        const auto [c, r, n, l] = ver(2500);
        CHECK(n > 10 && l == 0 && r > 20, "sin detector, el cuadro entero tapado");
        const json e = m.estado()["salidas"]["principal"]["cuidado"];
        CHECK(e.value("estado", "") == "entero" && !e.value("motivo", "").empty(), "y dice por qué");
    }
    m.verAvisar("publico@prueba", nullptr);
    m.verSoltar("publico@prueba");
    m.verSoltar("programa");
    m.detener();
    std::printf("%s (%d fallos)\n", fallos == 0 ? "OK" : "FALLÓ", fallos);
    return fallos == 0 ? 0 : 1;
}
