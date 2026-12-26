// test_sondas.cpp — Sondas: cuánto agrega cada elemento y dónde cruza GPU ↔ memoria
//
// - un `identity sleep-time=20000` (20 ms por cuadro) mide lo que dura esa pausa en su fila
//   (docs/planes/PLAN-TIEMPOS.md, T3);
// - un elemento que retiene cuadros (`queue` lleno a propósito con min-threshold-time
//   de 300 ms) mide lo que RETIENE, aunque no procese nada;
// - con GL: glupload «sube» y gldownload «baja» (los cruces de memoria);
// - al terminar no quedan sondas: lo que pase después no se anota;
// - videorate: lo que repite y tira mientras se mide (F2-17), y los avisos de la red
//   eléctrica y de una cámara a 29,97 en un lienzo de 30.

#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Sondas.hpp"
#include "tests/Puntualidad.hpp"

#include <gst/gst.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>

using namespace ba::motor;
using json = nlohmann::json;

namespace {
int fallos = 0;
void check(bool ok, const std::string& que) {
    std::printf("%s: %s\n", ok ? "ok" : "FALLA", que.c_str());
    if (!ok) ++fallos;
}
json fila(const json& r, const std::string& nombre) {
    for (const auto& f : r.value("elementos", json::array()))
        if (f.value("nombre", std::string()) == nombre) return f;
    return json::object();
}
json correr(const std::string& cadena, int ms) {
    GError* e = nullptr;
    GstElement* pl = gst_parse_launch(cadena.c_str(), &e);
    if (e != nullptr) {
        std::printf("cadena: %s\n", e->message);
        g_error_free(e);
        return nullptr;
    }
    gst_element_set_state(pl, GST_STATE_PLAYING);
    gst_element_get_state(pl, nullptr, nullptr, 5 * GST_SECOND);
    std::this_thread::sleep_for(std::chrono::milliseconds(500)); // que arranque
    json r;
    {
        Sondas s(pl);
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
        r = s.terminar();
    }
    gst_element_set_state(pl, GST_STATE_NULL);
    gst_object_unref(pl);
    return r;
}

/// Lo que de verdad duerme acá una pausa de 20 ms (la misma llamada que hace identity), al
/// ritmo de la cadena: con la máquina quieta, macOS junta los despertares y la estira a ~30 ms.
double pausaReal() {
    double suma = 0;
    constexpr int kVueltas = 25;
    std::thread([&]() {
        for (int i = 0; i < kVueltas; ++i) {
            const gint64 t0 = g_get_monotonic_time();
            g_usleep(20000);
            suma += static_cast<double>(g_get_monotonic_time() - t0) / 1000.0;
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }
    }).join();
    return suma / kVueltas;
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
    // 1) Lo que tarda en procesar: 20 ms por cuadro, a 25 fps (entra en el período).
    {
        const json r = correr("videotestsrc is-live=true ! video/x-raw,width=320,height=180,framerate=25/1 ! "
                              "identity name=lento sleep-time=20000 ! fakesink sync=true",
                              2500);
        std::printf("%s\n", r.dump(1).c_str());
        const json f = fila(r, "lento");
        const double ms = f.value("agrega_ms", -1.0);
        const double real = pausaReal();
        // Contra lo que dura la pausa en esta máquina, y siempre menos que el período (40 ms).
        check(ms > 15 && ms < std::min(real + 10.0, 38.0),
              "identity sleep-time=20 ms mide lo que dura esa pausa (midió " + std::to_string(ms) + ", la pausa dura " +
                  std::to_string(real) + ")");
        check(f.value("cuadros", 0) > 30, "anotó cuadros");
        double suma = 0;
        bool hayFuente = false;
        for (const auto& x : r["elementos"]) {
            suma += x.value("agrega_ms", 0.0);
            hayFuente = hayFuente || x.value("fuente", false);
        }
        const double edadFin = fila(r, "lento").value("edad_salida_ms", 0.0);
        check(hayFuente, "la fuente tiene su fila (la edad con que ya sale el cuadro)");
        check(std::abs(suma - edadFin) < 3, "la suma de lo que agrega cada uno cierra con la edad al final (" + std::to_string(suma) +
                                                " contra " + std::to_string(edadFin) + ")");
        check(f.value("memoria_entrada", std::string()) == "sistema", "memoria del sistema");
        check(f.value("caps_salida", std::string()).find("25 fps") != std::string::npos, "los cuadros por segundo en las caps");
        // identity no le declara al pipeline lo que duerme: declara 0 y mide 20 (lo que ve el diagnóstico).
        check(f.contains("declara_ms") && f.value("declara_ms", -1.0) < 1, "identity declara 0 ms (midió " + f.value("declara_ms", json()).dump() + ")");
        check(f.value("puede_entrada", json::array()).dump().find("cualquiera") != std::string::npos, "identity acepta cualquier memoria (caps ANY)");
    }
    // 2) Lo que RETIENE: una cola que no suelta nada hasta tener 300 ms adentro.
    {
        const json r = correr("videotestsrc is-live=true ! video/x-raw,width=160,height=90,framerate=30/1 ! "
                              "queue name=retiene min-threshold-time=300000000 max-size-time=0 max-size-buffers=0 "
                              "max-size-bytes=0 ! fakesink sync=false",
                              2500);
        const double ms = fila(r, "retiene").value("agrega_ms", -1.0);
        check(ms > 250 && ms < 400, "una cola que retiene 300 ms mide ≈300 ms (midió " + std::to_string(ms) + ")");
    }
    // 2b) Un mezclador con una entrada rápida y otra que llega 200 ms tarde (como un fondo y una
    // cámara): lo que agrega se cuenta desde la que llega última, no desde la primera.
    {
        const json r = correr("compositor name=mx ! video/x-raw,width=160,height=90 ! fakesink sync=true "
                              "videotestsrc is-live=true ! video/x-raw,width=160,height=90,framerate=30/1 ! mx. "
                              "videotestsrc is-live=true ! video/x-raw,width=160,height=90,framerate=30/1 ! "
                              "queue min-threshold-time=200000000 max-size-time=0 max-size-buffers=0 max-size-bytes=0 ! mx.",
                              3000);
        const json mx = fila(r, "mx");
        std::printf("mezclador: %s\n", mx.dump().c_str());
        check(mx.value("entradas", 0) == 2, "el mezclador: dos entradas medidas");
        check(mx.value("edad_entrada_ms", 0.0) > 150, "la edad de entrada es la de la que llega última (~200 ms)");
        check(mx.value("agrega_ms", 999.0) < 150, "lo que agrega no cuenta la espera de la entrada lenta (midió " +
                                                     std::to_string(mx.value("agrega_ms", -1.0)) + ")");
    }
    // 3) GL: los cruces de memoria (si hay GL en esta máquina; bajo Wine, GL aborta: sinGlPorWine).
    if (GstElementFactory* f = ba::pruebas::sinGlPorWine("GL (los cruces de memoria)") ? nullptr : gst_element_factory_find("glupload")) {
        gst_object_unref(f);
        const json r = correr("videotestsrc is-live=true ! video/x-raw,width=320,height=180,framerate=25/1 ! "
                              // gldownload deja pasar la memoria GL si lo que sigue la acepta: se pide la del sistema.
                              "glupload name=sube ! glcolorconvert ! gldownload name=baja ! video/x-raw,format=RGBA ! "
                              "fakesink sync=true",
                              1500);
        const json sube = fila(r, "sube"), baja = fila(r, "baja");
        std::printf("GL: %s\n    %s\n", sube.dump().c_str(), baja.dump().c_str());
        if (sube.value("memoria_salida", std::string()).empty()) {
            std::printf("SKIP GL: no negoció (sin contexto GL en esta sesión)\n");
        } else {
            check(sube.value("cruce", std::string()) == "sube" && sube.value("memoria_salida", std::string()) == "gl",
                  "glupload: sube a la GPU (memory:GLMemory)");
            check(baja.value("cruce", std::string()) == "baja" && baja.value("memoria_salida", std::string()) == "sistema",
                  "gldownload: baja a la memoria del sistema");
            check(r.value("cruces", json::array()).size() == 2, "dos cruces en la cadena");
            check(sube.value("puede_salida", json::array()).dump().find("cualquiera") != std::string::npos,
                  "glupload saca cualquier memoria (video/x-raw(ANY))");
        }
    }
    // 4) videorate (F2-17): lo que repite y tira mientras se mide. Una fuente a 25 en un lienzo de
    // 30 repite 5 por segundo; una a 60, tira 30. (Una cámara a 29,97 en 30 repite uno cada ~33 s:
    // en 3 s no se ve; el aviso lo da la cuenta de abajo.)
    {
        const json r = correr("videotestsrc is-live=true ! video/x-raw,width=160,height=90,framerate=25/1 ! "
                              "videorate name=rate ! video/x-raw,framerate=30/1 ! fakesink sync=true",
                              3000);
        const json v = fila(r, "rate").value("videorate", json::object());
        std::printf("videorate 25→30: %s\n", v.dump().c_str());
        const double porMin = v.value("duplicados_por_minuto", 0.0);
        check(porMin > 240 && porMin < 360, "25 en 30: repite ~300 por minuto (midió " + std::to_string(porMin) + ")");
        check(v.value("tirados", 1) == 0, "y no tira ninguno");
        const json r2 = correr("videotestsrc is-live=true ! video/x-raw,width=160,height=90,framerate=60/1 ! "
                               "videorate name=rate ! video/x-raw,framerate=30/1 ! fakesink sync=true",
                               2000);
        const json v2 = fila(r2, "rate").value("videorate", json::object());
        check(v2.value("tirados_por_minuto", 0.0) > 1500, "60 en 30: tira la mitad");
    }
    // 5) La red eléctrica y las cadencias (F2-17): avisa, no cambia nada.
    {
        Lienzo l;
        l.fpsN = 30;
        l.fpsD = 1;
        check(redElectricaHz("AR") == 50 && redElectricaHz("ar") == 50 && redElectricaHz("US") == 60 &&
                  redElectricaHz("BR") == 60 && redElectricaHz("JP") == 0 && redElectricaHz("") == 0,
              "la red de cada país (Japón tiene las dos: no se sabe)");
        check(!cadenciaSinParpadeo(30, 50) && cadenciaSinParpadeo(25, 50) && cadenciaSinParpadeo(50, 50),
              "con 50 Hz: 30 parpadea, 25 y 50 no");
        check(cadenciaSinParpadeo(30, 60) && cadenciaSinParpadeo(30000.0 / 1001, 60) && cadenciaSinParpadeo(24, 60) &&
                  !cadenciaSinParpadeo(25, 60),
              "con 60 Hz: 30, 29,97 y 24 no; 25 sí");
        const auto avisos = avisosDeLaRed(l, 50);
        std::printf("aviso de la red: %s\n", avisos.empty() ? "(ninguno)" : avisos.front().c_str());
        check(avisos.size() == 1 && avisos.front().find("25, 50") != std::string::npos, "30 cps con 50 Hz: avisa y dice 25, 50");
        check(avisosDeLaRed(l, 60).empty() && avisosDeLaRed(l, 0).empty(), "con 60 Hz o sin saber la red: nada");
        check(cadenciasDeLaRed(50).size() == 2 && cadenciasDeLaRed(50)[0] == std::make_pair(25, 1), "las cadencias de 50 Hz: 25 y 50");
        const std::string cam = avisoDeCadenciaDeCamara(30000.0 / 1001, l);
        std::printf("aviso de la cámara: %s\n", cam.c_str());
        check(cam.find("33 s") != std::string::npos, "cámara a 29,97 en 30: repite uno cada ~33 s");
        check(avisoDeCadenciaDeCamara(30, l).empty() && avisoDeCadenciaDeCamara(60, l).empty() &&
                  avisoDeCadenciaDeCamara(25, l).empty(),
              "iguales o lejos (60 en 30, 25 en 30): no es esto");
        std::printf("la red de este sistema: %d Hz\n", redElectricaDelSistema());
    }
    std::printf("test_sondas: %s\n", fallos == 0 ? "OK" : "FALLAS");
    return fallos == 0 ? 0 : 1;
}
