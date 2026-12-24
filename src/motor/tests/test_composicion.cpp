// test_composicion.cpp — el bus de video del motor (compositor) con escenas y transiciones
//
// Entradas de color sólido (rojo, verde, azul) y lo que sale del PROGRAMA leído
// píxel por píxel (como lo leería un consumidor: intersrc video:programa):
//   - una escena con dos capas en su lugar y con su tamaño; el resto, negro;
//   - corte a otra escena: la nueva enseguida y la vieja se va;
//   - un take no se ve armándose: lo nuevo se arma invisible y sale entero (capas
//     tic por tic), con tope si una no llega;
//   - corte a una escena vacía (y de vuelta): el programa sigue saliendo, sin ráfaga;
//   - la misma escena con una capa movida: se mueve andando (sin rearmar);
//   - mezcla de 1 s: a mitad de camino los colores se mezclan; al final, la nueva;
//   - recorte y alfa de una capa;
//   - sombra y borde difuso de una capa (basombra): la caja crece, la imagen no se mueve.
//   - una capa animada por claves (el video dentro de un gráfico): queda en la primera
//     clave hasta que arranca; arrancada, termina en la última. Y capaEn (la cuenta) sola.
//   - la Mezcla de GStreamer: otro módulo de varias entradas (el compositor con las
//     propiedades de cada pad; smpte con sus dos pads fijos).
//   - un ARCHIVO de video (medio, H.264 rojo): sus cuadros llegan al programa (en la Mac,
//     vtdec los entrega en GL), también en bucle.

#include "Composicion.hpp"
#include "Piezas.hpp"
#include "Entrada.hpp"
#include "Reloj.hpp"
#include "ajustes/Ajustes.hpp"
#include "tests/Puntualidad.hpp"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <thread>
#include <tuple>
#include <vector>

using namespace ba::motor;
using json = nlohmann::json;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                             \
    do {                                                                             \
        if (!(cond)) {                                                               \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);         \
            ++fallos;                                                                \
        }                                                                            \
    } while (0)

struct Rgb {
    int r = -1, g = -1, b = -1;
};

/// Un consumidor del programa: guarda el último cuadro en RGB.
struct Visor {
    GstElement* p = nullptr;
    GstElement* sink = nullptr;
    int w = 0, h = 0;
    Visor(Reloj& reloj, const std::string& productor, std::int64_t latNs, int ancho, int alto) : w(ancho), h(alto) {
        const std::string d = "intersrc producer-name=\"" + productor +
                              "\" ! queue ! " + aSistemaEscalado("RGBA", ancho, alto) +
                              " ! appsink name=s max-buffers=1 drop=true sync=true"; // GL o CPU, lo que use el motor
        p = gst_parse_launch(d.c_str(), nullptr);
        sink = gst_bin_get_by_name(GST_BIN(p), "s");
        reloj.adoptar(p);
        gst_pipeline_set_latency(GST_PIPELINE(p), static_cast<GstClockTime>(latNs + 60 * GST_MSECOND));
        gst_element_set_state(p, GST_STATE_PLAYING);
    }
    ~Visor() {
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(sink);
        gst_object_unref(p);
    }
    Rgb en(int x, int y) {
        Rgb c;
        GstSample* s = gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 2 * GST_SECOND);
        if (s == nullptr) return c;
        GstBuffer* b = gst_sample_get_buffer(s);
        GstMapInfo m;
        if (gst_buffer_map(b, &m, GST_MAP_READ)) {
            const int stride = w * 4;
            const std::size_t i = static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(x) * 4;
            if (i + 2 < m.size) c = {m.data[i], m.data[i + 1], m.data[i + 2]};
            gst_buffer_unmap(b, &m);
        }
        gst_sample_unref(s);
        return c;
    }
};

bool igual(const Rgb& c, int r, int g, int b, int tol = 40) {
    return std::abs(c.r - r) <= tol && std::abs(c.g - g) <= tol && std::abs(c.b - b) <= tol;
}
std::string txt(const Rgb& c) { return "(" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + ")"; }

json color(const char* argb) {
    return {{"pipeline", std::string("videotestsrc is-live=true do-timestamp=true pattern=solid-color foreground-color=") + argb +
                             " ! video/x-raw,width=320,height=180,framerate=30/1"}};
}

/// Un H.264 rojo liso de `seg` segundos en `ruta`, con el codificador que haya. El nombre del
/// codificador, o "" si no hay con qué hacerlo.
std::string hacerMp4Rojo(const std::string& ruta, double seg) {
    const char* enc = hayFabrica("x264enc") ? "x264enc" : hayFabrica("openh264enc") ? "openh264enc"
                    : hayFabrica("vtenc_h264")                                       ? "vtenc_h264"
                                                                                     : nullptr;
    if (enc == nullptr || !hayFabrica("mp4mux") || !hayFabrica("h264parse")) return {};
    const std::string d = "videotestsrc num-buffers=" + std::to_string(static_cast<int>(seg * 30)) +
                          " pattern=solid-color foreground-color=0xffff0000 ! video/x-raw,width=320,height=180,framerate=30/1 ! "
                          "videoconvert ! " + enc + " ! h264parse ! mp4mux ! filesink location=" + entreComillas(ruta);
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        g_error_free(e);
        return {};
    }
    gst_element_set_state(p, GST_STATE_PLAYING);
    GstBus* bus = gst_element_get_bus(p);
    GstMessage* m = gst_bus_timed_pop_filtered(bus, 20 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
    const bool ok = m != nullptr && GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS;
    if (m != nullptr) gst_message_unref(m);
    gst_object_unref(bus);
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(p);
    return ok ? enc : "";
}

void esperar(std::vector<Entrada*>& es, Composicion& c, int ms) {
    const auto fin = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < fin) {
        for (Entrada* e : es) e->tic();
        c.tic();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}
} // namespace

/// La cuenta de una capa animada por claves (sin GStreamer).
void probarCapaEn() {
    Capa c{"cam", 5, 5, 100, 100};
    CHECK(capaEn(c, 123).x == 5, "sin claves: la misma capa");
    ClaveCapa a, b, d;
    a.ms = 100;
    a.x = 0;
    a.ancho = 100;
    a.alto = 50;
    a.alfa = 0;
    b.ms = 300;
    b.x = 200;
    b.ancho = 300;
    b.alto = 150;
    b.alfa = 1;
    b.recIzq = 40;
    b.suave = false;
    d = b;
    d.ms = 500;
    d.x = 400;
    d.suave = true;
    c.claves = {a, b, d};
    CHECK(capaEn(c, 0).x == 0 && capaEn(c, 0).alfa == 0.0, "antes de la primera clave, la primera");
    const Capa m = capaEn(c, 200);
    CHECK(m.x == 100 && m.ancho == 200 && m.alto == 100 && std::abs(m.alfa - 0.5) < 1e-9 && m.recIzq == 20,
          "a mitad de un tramo lineal, a mitad de camino (lugar, tamaño, alfa y recorte)");
    CHECK(capaEn(c, 300).x == 200, "en una clave, justo ahí");
    // Suave: a un cuarto del tramo avanzó menos de un cuarto (arranca despacio); a la mitad, la mitad.
    CHECK(capaEn(c, 350).x > 200 && capaEn(c, 350).x < 250, "suave: arranca despacio");
    CHECK(capaEn(c, 400).x == 300, "suave: a la mitad, la mitad");
    CHECK(capaEn(c, 9000).x == 400 && capaEn(c, 9000).alfa == 1.0, "pasada la última, queda en la última");
    // Ida y vuelta por JSON (la app las manda así).
    Escena e;
    e.nombre = "x";
    c.clavesDesdeNs = 1234;
    e.capas.push_back(c);
    const Escena v = Escena::desdeJson(e.aJson());
    CHECK(v.capas.size() == 1 && v.capas[0].claves == c.claves && v.capas[0].clavesDesdeNs == 1234,
          "las claves van y vuelven por JSON");
}

namespace {
/// La generación de la escena que entra (la más alta de las capas) y cuántas capas suyas
/// se ven (alfa > 0) de cuántas tiene.
struct Nuevas {
    int gen = 0, visibles = 0, total = 0, viejasVisibles = 0;
};
Nuevas nuevasDe(const json& st) {
    Nuevas n;
    for (const auto& c : st["capas"]) n.gen = std::max(n.gen, c.value("generacion", 0));
    for (const auto& c : st["capas"]) {
        const bool ve = c.value("alfa", 0.0) > 0.001;
        if (c.value("generacion", 0) == n.gen) {
            ++n.total;
            if (ve) ++n.visibles;
        } else if (ve) {
            ++n.viejasVisibles;
        }
    }
    return n;
}
} // namespace

/// UN TAKE NO SE VE ARMÁNDOSE (la regresión de la .177: al cortar a una escena compleja,
/// al aire iban apareciendo los invitados y el fondo de a uno). La escena que entra tiene
/// dos capas que ya dan cuadros y dos de entradas que todavía no existen (como invitados
/// que tardan en dar el primero). Tic por tic, mirando las capas del programa: lo nuevo
/// se ve entero o no se ve; mientras se arma, al aire sigue la escena anterior entera.
/// Una entrada recién creada arranca en la placa «sin señal» hasta su primer cuadro: el
/// programa (como el del motor, con Opciones::esperarEntrada) no la toma por lista.
void probarTakeAtomico(Reloj& reloj, const Lienzo& lz, std::vector<Entrada*>& es) {
    Composicion::Opciones op;
    using Espera = Composicion::Espera;
    op.esperarEntrada = [&es](const std::string& id, const std::string&) -> Espera {
        for (const Entrada* e : es)
            if (e->id() == id) {
                if (e->sinVideo() || e->sinEstrenar()) return Espera::NoEsperar;
                return e->esperandoSenal() ? Espera::Esperar : Espera::Normal;
            }
        return Espera::Normal;
    };
    Composicion prog(reloj, lz, "take", op);
    CHECK(prog.anda(), "take: el compositor arranca");
    prog.mostrar(Escena{"vacia", {}});
    esperar(es, prog, 500);
    Visor v(reloj, prog.productor(), prog.latenciaSalidaNs(), lz.ancho, lz.alto);
    // Un tope holgado: las tardías llegan a ~1 s (en una máquina lenta, más).
    ba::ajustes::poner("video.esperaCorteMs", 6000);
    Escena antes;
    antes.nombre = "Antes";
    antes.capas.push_back({"rojo", 0, 0, 0, 0});
    prog.mostrar(antes, "corte");
    esperar(es, prog, 800);
    CHECK(igual(v.en(320, 180), 255, 0, 0), "take: antes, el rojo entero al aire");

    Escena nueva;
    nueva.nombre = "Nueva";
    nueva.capas.push_back({"azul", 0, 0, 320, 360});
    nueva.capas.push_back({"verde", 320, 0, 320, 360});
    Capa k1{"tarde1", 0, 0, 160, 90};
    k1.orden = 1;
    Capa k2{"tarde2", 480, 270, 160, 90};
    k2.orden = 1;
    nueva.capas.push_back(k1);
    nueva.capas.push_back(k2);
    prog.mostrar(nueva, "corte");

    int ticsAMedias = 0, ticsSinNada = 0, miradasMal = 0, ticsArmando = 0;
    // Un tic: el invariante sobre las capas (y, cada tanto, lo que sale de verdad).
    const auto unTic = [&](bool mirar) {
        for (Entrada* e : es) e->tic();
        prog.tic();
        const json st = prog.estado();
        const Nuevas n = nuevasDe(st);
        if (n.visibles != 0 && n.visibles != n.total) ++ticsAMedias;
        if (n.visibles == 0 && n.viejasVisibles == 0) ++ticsSinNada;
        if (st.value("armando", false)) {
            ++ticsArmando;
            if (n.visibles != 0) ++ticsAMedias;
            // Al aire, la anterior entera: ni el azul ni el verde de la nueva.
            if (mirar && !(igual(v.en(100, 200), 255, 0, 0) && igual(v.en(500, 200), 255, 0, 0))) ++miradasMal;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    };
    for (int i = 0; i < 25; ++i) unTic(i % 5 == 0);
    std::printf("take: sin las tardías, armando %d de 25 tics\n", ticsArmando);
    CHECK(ticsArmando == 25, "take: sin todas sus capas con imagen, la nueva no sale");
    // Llegan de a una, con 300 ms entre ellas.
    Entrada t1(reloj, lz, "tarde1", color("0xffffffff"));
    es.push_back(&t1);
    for (int i = 0; i < 15; ++i) unTic(i % 5 == 0);
    CHECK(prog.estado().value("armando", false), "take: con una sola de las tardías, sigue armándose");
    Entrada t2(reloj, lz, "tarde2", color("0xffffff00"));
    es.push_back(&t2);
    for (int i = 0; i < 100 && prog.enTransicion(); ++i) unTic(false);
    std::printf("take: tics a medias %d, sin nada %d, miradas con la nueva a medio armar %d\n", ticsAMedias, ticsSinNada,
                miradasMal);
    CHECK(ticsAMedias == 0, "take: ningún tic con la escena nueva a medio armar");
    CHECK(ticsSinNada == 0, "take: ningún tic sin escena (ni la vieja ni la nueva)");
    CHECK(miradasMal == 0, "take: mientras se arma, al aire la anterior entera");
    CHECK(!prog.enTransicion(), "take: con todas las capas con imagen, cortó");
    esperar(es, prog, 300);
    const Rgb az = v.en(200, 200), ve = v.en(400, 200), bl = v.en(80, 45), am = v.en(560, 315);
    std::printf("take: al aire azul %s verde %s blanco %s amarillo %s\n", txt(az).c_str(), txt(ve).c_str(), txt(bl).c_str(),
                txt(am).c_str());
    CHECK(igual(az, 0, 0, 255) && igual(ve, 0, 255, 0) && igual(bl, 255, 255, 255) && igual(am, 255, 255, 0),
          "take: la nueva entera al aire");

    // Un micrófono en la escena (una entrada sin video) no frena el corte: no va a tener cuadro.
    {
        Entrada mic(reloj, lz, "mic", json{{"pipeline_audio", "audiotestsrc is-live=true volume=0"}});
        es.push_back(&mic);
        Escena conMic;
        conMic.nombre = "ConMic";
        conMic.capas.push_back({"verde", 0, 0, 0, 0});
        conMic.capas.push_back({"mic", 0, 0, 0, 0});
        prog.mostrar(conMic, "corte");
        esperar(es, prog, 700); // el tope es de 6 s
        std::printf("take con un micrófono: en transición %d\n", prog.enTransicion());
        CHECK(mic.sinVideo(), "el micrófono no da video");
        CHECK(!prog.enTransicion(), "con un micrófono en la escena, corta sin esperar el tope");
        CHECK(igual(v.en(320, 180), 0, 255, 0), "y sale la nueva");
        prog.mostrar(nueva, "corte"); // que el micrófono se vaya antes de soltarlo
        esperar(es, prog, 700);
        es.pop_back();
    }

    // Una capa OCULTA que nunca da cuadro (como un lugar vacío que nadie mira, sin placa) no
    // frena el corte: no se ve (en la app, «Principal» esperaba el tope por los remotos ocultos).
    {
        Escena conOculta;
        conOculta.nombre = "ConOculta";
        conOculta.capas.push_back({"verde", 0, 0, 0, 0});
        Capa oculta{"nuncallega", 0, 0, 160, 90};
        oculta.orden = 1;
        oculta.visible = false;
        conOculta.capas.push_back(oculta);
        prog.mostrar(conOculta, "corte");
        esperar(es, prog, 700); // el tope es de 6 s
        std::printf("take con una capa oculta sin cuadros: en transición %d\n", prog.enTransicion());
        CHECK(!prog.enTransicion(), "con una capa oculta que no da cuadros, corta sin esperar el tope");
        CHECK(igual(v.en(320, 180), 0, 255, 0), "y sale la nueva");
    }

    // Un gráfico que nadie lanzó (tipo=app con «espera»: false) no frena el corte; uno que se
    // espera, sí; y el que ya se lanzó, también: sale con la escena.
    {
        Entrada zocalo(reloj, lz, "zocalo", json{{"tipo", "app"}, {"espera", false}});
        Entrada fijo(reloj, lz, "fijo", json{{"tipo", "app"}});
        es.push_back(&zocalo);
        es.push_back(&fijo);
        CHECK(zocalo.sinEstrenar() && !fijo.sinEstrenar(), "solo el que se lanza a mano no se espera");
        Escena conZocalo;
        conZocalo.nombre = "ConZocalo";
        conZocalo.capas.push_back({"rojo", 0, 0, 0, 0});
        Capa kz{"zocalo", 0, 270, 160, 90};
        kz.orden = 1;
        conZocalo.capas.push_back(kz);
        prog.mostrar(conZocalo, "corte");
        esperar(es, prog, 700); // el tope es de 6 s
        std::printf("take con un gráfico sin lanzar: en transición %d\n", prog.enTransicion());
        CHECK(!prog.enTransicion(), "con un gráfico que nadie lanzó, corta sin esperar el tope");
        CHECK(igual(v.en(320, 180), 255, 0, 0) && igual(v.en(80, 315), 255, 0, 0), "y sale la nueva");
        CHECK(Entrada(reloj, lz, "escudo", json{{"tipo", "imagen"}, {"archivo", ""}}).sinEstrenar(), "una imagen sin archivo elegido tampoco se espera");
        const std::vector<std::uint8_t> blanco(160 * 90 * 4, 255);
        CHECK(zocalo.empujar(blanco.data(), 160, 90, 160 * 4) && !zocalo.sinEstrenar(), "lanzado, cuenta como los demás");
        esperar(es, prog, 700);
        CHECK(igual(v.en(80, 315), 255, 255, 255), "y se ve en la escena que ya está al aire");
        Escena conFijo;
        conFijo.nombre = "ConFijo";
        conFijo.capas.push_back({"verde", 0, 0, 0, 0});
        conFijo.capas.push_back({"fijo", 0, 270, 160, 90});
        prog.mostrar(conFijo, "corte");
        esperar(es, prog, 700);
        CHECK(prog.estado().value("armando", false), "el que se espera sí frena el corte");
        prog.mostrar(nueva, "corte"); // que se vayan antes de soltarlas
        esperar(es, prog, 700);
        es.pop_back();
        es.pop_back();
    }

    // Una que no llega nunca: al tope (video.esperaCorteMs) corta igual con lo que hay.
    ba::ajustes::poner("video.esperaCorteMs", 1000);
    Escena sinUna;
    sinUna.nombre = "SinUna";
    sinUna.capas.push_back({"rojo", 0, 0, 0, 0});
    Capa kn{"nunca", 0, 0, 160, 90};
    kn.orden = 1;
    sinUna.capas.push_back(kn);
    prog.mostrar(sinUna, "corte");
    esperar(es, prog, 300);
    CHECK(prog.estado().value("armando", false), "tope: antes del tope, sigue armándose");
    esperar(es, prog, 1100);
    CHECK(!prog.enTransicion(), "tope: pasado el tope, cortó con lo que había");
    CHECK(igual(v.en(320, 180), 255, 0, 0), "tope: al aire la nueva (sin la que no llegó)");
    ba::ajustes::poner("video.esperaCorteMs", nullptr);
    es.pop_back();
    es.pop_back();
    prog.mostrar(Escena{"vacia2", {}}, "corte");
    esperar(es, prog, 300);
}

int main() {
    ba::pruebas::SondaPuntualidad sonda; // ¿la máquina deja correr a tiempo? (tests/Puntualidad.hpp)
    probarCapaEn();
#if defined(BA_TEST_GST_RAIZ)
    g_setenv("BA_GST_RAIZ", BA_TEST_GST_RAIZ, FALSE);
#endif
#if defined(BA_TEST_GST_PLUGINS)
    g_setenv("BA_GST_PLUGINS_EXTRA", BA_TEST_GST_PLUGINS, FALSE); // los nuestros (basombra), sin instalar
#endif
    std::string err;
    if (!iniciarGStreamer(&err)) {
        std::printf("SKIP: sin GStreamer (%s)\n", err.c_str());
        return 77;
    }
    for (const char* e : {"intersink", "intersrc", "compositor", "videocrop"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    Reloj reloj;
    Lienzo lz;
    lz.ancho = 640;
    lz.alto = 360;
    Entrada rojo(reloj, lz, "rojo", color("0xffff0000"));
    Entrada verde(reloj, lz, "verde", color("0xff00ff00"));
    Entrada azul(reloj, lz, "azul", color("0xff0000ff"));
    std::vector<Entrada*> es{&rojo, &verde, &azul};
    Composicion prog(reloj, lz, "programa");
    CHECK(prog.anda(), "el compositor arranca");

    Escena a;
    a.nombre = "A";
    a.capas.push_back({"rojo", 0, 0, 320, 180});
    a.capas.push_back({"verde", 320, 180, 320, 180});
    prog.mostrar(a);
    esperar(es, prog, 1500);
    Visor v(reloj, prog.productor(), prog.latenciaSalidaNs(), lz.ancho, lz.alto);
    esperar(es, prog, 800);
    Rgb p1 = v.en(100, 100), p2 = v.en(500, 300), p3 = v.en(500, 100);
    std::printf("escena A: arriba izq %s, abajo der %s, arriba der %s\n", txt(p1).c_str(), txt(p2).c_str(), txt(p3).c_str());
    CHECK(igual(p1, 255, 0, 0), "rojo arriba a la izquierda");
    CHECK(igual(p2, 0, 255, 0), "verde abajo a la derecha");
    CHECK(igual(p3, 0, 0, 0), "el resto, negro");

    Escena b;
    b.nombre = "B";
    b.capas.push_back({"azul", 0, 0, 0, 0}); // todo el lienzo
    prog.mostrar(b, "corte");
    esperar(es, prog, 600);
    p1 = v.en(100, 100);
    std::printf("corte a B: %s (en transición: %d)\n", txt(p1).c_str(), prog.enTransicion());
    CHECK(igual(p1, 0, 0, 255), "corte: la nueva entera");
    CHECK(!prog.enTransicion(), "el corte terminó (la vieja se fue)");
    CHECK(prog.estado()["capas"].size() == 1, "queda una capa");

    // La misma escena, con la capa achicada: se actualiza en el lugar.
    b.capas[0] = {"azul", 320, 0, 320, 180};
    prog.mostrar(b);
    esperar(es, prog, 400);
    p1 = v.en(100, 100);
    p2 = v.en(500, 100);
    std::printf("B achicada: izq %s, der %s\n", txt(p1).c_str(), txt(p2).c_str());
    CHECK(igual(p1, 0, 0, 0), "donde estaba, negro");
    CHECK(igual(p2, 0, 0, 255), "se movió andando");
    CHECK(prog.estado()["capas"][0].value("generacion", 0) == 2, "sin rearmar (misma generación)");

    // Una capa animada por claves: arriba a la izquierda hasta que arranca; arrancada, abajo a
    // la derecha (como la cámara que entra con un zócalo).
    {
        Escena an;
        an.nombre = "Animada";
        Capa cv{"verde", 0, 0, 160, 90};
        ClaveCapa k0, k1;
        k0.ancho = k1.ancho = 160;
        k0.alto = k1.alto = 90;
        k1.ms = 600;
        k1.x = 480;
        k1.y = 270;
        cv.claves = {k0, k1};
        an.capas.push_back(cv);
        prog.mostrar(an, "corte");
        esperar(es, prog, 900);
        p1 = v.en(80, 45);
        p2 = v.en(560, 315);
        std::printf("animada sin arrancar: arriba izq %s, abajo der %s\n", txt(p1).c_str(), txt(p2).c_str());
        CHECK(igual(p1, 0, 255, 0) && igual(p2, 0, 0, 0), "sin arrancar: queda en la primera clave");
        an.capas[0].clavesDesdeNs = g_get_monotonic_time() * 1000;
        prog.mostrar(an); // la misma escena: en el lugar, ahora con su ms 0
        esperar(es, prog, 1500);
        p1 = v.en(80, 45);
        p2 = v.en(560, 315);
        std::printf("animada terminada: arriba izq %s, abajo der %s\n", txt(p1).c_str(), txt(p2).c_str());
        CHECK(igual(p1, 0, 0, 0) && igual(p2, 0, 255, 0), "arrancada: termina en la última clave");
    }

    // Mezcla de 1 s del rojo entero (sobre el negro de la izquierda).
    Escena c;
    c.nombre = "C";
    c.capas.push_back({"rojo", 0, 0, 0, 0});
    prog.mostrar(c, "mezcla", 1000);
    esperar(es, prog, 450);
    p1 = v.en(100, 100);
    std::printf("mezcla a mitad: %s\n", txt(p1).c_str());
    CHECK(p1.r > 50 && p1.r < 220, "a mitad de la mezcla, el rojo va subiendo");
    esperar(es, prog, 1000);
    p1 = v.en(100, 100);
    p2 = v.en(500, 100);
    std::printf("mezcla terminada: %s, %s\n", txt(p1).c_str(), txt(p2).c_str());
    CHECK(igual(p1, 255, 0, 0) && igual(p2, 255, 0, 0), "terminada: la nueva entera");
    CHECK(!prog.enTransicion(), "la mezcla terminó");

    // Empuje: a mitad de camino, la vieja (rojo) a la izquierda y la nueva (azul) entrando por la derecha.
    {
        Escena azul;
        azul.nombre = "Azul";
        azul.capas.push_back({"azul", 0, 0, 0, 0});
        prog.mostrar(azul, "empuje", 1600);
        esperar(es, prog, 750);
        const Rgb izq = v.en(60, 180), der = v.en(600, 180);
        std::printf("empuje a mitad: izq %s, der %s\n", txt(izq).c_str(), txt(der).c_str());
        CHECK(igual(izq, 255, 0, 0), "empuje: la vieja todavía a la izquierda");
        CHECK(igual(der, 0, 0, 255), "empuje: la nueva entrando por la derecha");
        esperar(es, prog, 1200);
        CHECK(igual(v.en(60, 180), 0, 0, 255) && !prog.enTransicion(), "empuje terminado: la nueva entera");
        // Cortina: a mitad, la nueva (verde) a la izquierda y lo de antes (azul) a la derecha.
        Escena verdeE;
        verdeE.nombre = "Verde";
        verdeE.capas.push_back({"verde", 0, 0, 0, 0});
        prog.mostrar(verdeE, "cortina", 1600);
        esperar(es, prog, 750);
        const Rgb ci = v.en(60, 180), cd = v.en(600, 180);
        std::printf("cortina a mitad: izq %s, der %s\n", txt(ci).c_str(), txt(cd).c_str());
        CHECK(igual(ci, 0, 255, 0), "cortina: la nueva descubierta a la izquierda");
        CHECK(igual(cd, 0, 0, 255), "cortina: lo de antes todavía a la derecha");
        esperar(es, prog, 1200);
        CHECK(igual(v.en(600, 180), 0, 255, 0) && !prog.enTransicion(), "cortina terminada: la nueva entera");
    }

    // Recorte y alfa.
    Escena d;
    d.nombre = "D";
    Capa k{"verde", 0, 0, 0, 0};
    k.alfa = 0.5;
    d.capas.push_back({"rojo", 0, 0, 0, 0});
    k.orden = 1;
    d.capas.push_back(k);
    prog.mostrar(d, "corte");
    esperar(es, prog, 600);
    p1 = v.en(320, 180);
    std::printf("verde al 50 %% sobre rojo: %s\n", txt(p1).c_str());
    CHECK(igual(p1, 128, 128, 0, 45), "alfa 0,5: mitad y mitad");
    // La placa: una entrada en vivo cuya cadena se cae muestra «sin señal» y vuelve sola.
    if (hayFabrica("input-selector")) {
        Escena f;
        f.nombre = "F";
        f.capas.push_back({"verde", 0, 0, 0, 0});
        prog.mostrar(f, "corte");
        esperar(es, prog, 800);
        CHECK(igual(v.en(320, 180), 0, 255, 0), "la verde al aire");
        CHECK(!verde.enPlaca(), "sin placa mientras manda");
        // Se le cambia el origen por uno que no existe: la cadena se cae y se reintenta.
        verde.actualizar(json{{"pipeline", "elementoquenoexiste"}, {"nombre", "Cámara verde"}});
        esperar(es, prog, 4500);
        p1 = v.en(20, 20);
        std::printf("caída: %s, en placa: %d\n", txt(p1).c_str(), verde.enPlaca());
        CHECK(verde.enPlaca(), "a los 3 s, la placa");
        CHECK(igual(p1, 0x1c, 0x1c, 0x22, 25), "se ve la placa (gris oscuro), ni verde congelado ni negro");
        // La placa pasa un cuadro por segundo (es siempre la misma imagen): el compositor
        // tiene que seguir mostrándola entre uno y otro, sin dejar ver el fondo.
        int sinPlaca = 0;
        for (int i = 0; i < 8; ++i) {
            esperar(es, prog, 500);
            if (!igual(v.en(20, 20), 0x1c, 0x1c, 0x22, 25)) ++sinPlaca;
        }
        std::printf("placa sostenida: %d de 8 miradas sin ella\n", sinPlaca);
        CHECK(sinPlaca == 0, "la placa se ve todo el tiempo (con un cuadro por segundo)");
        verde.actualizar(color("0xff00ff00"));
        std::unique_ptr<Visor> vv;
        if (std::getenv("BA_TRAZA")) vv = std::make_unique<Visor>(reloj, "verde:video", reloj.latencia(), 64, 36);
        for (int i = 0; i < 8 && std::getenv("BA_TRAZA"); ++i) {
            esperar(es, prog, 500);
            const json ev = verde.estado();
            std::printf("  directo verde:video %s edad p50 %.0f p95 %.0f lat %.0f cuadros %d\n", txt(vv->en(32, 18)).c_str(),
                        ev.value("edad_p50_ms", 0.0), ev.value("edad_p95_ms", 0.0), ev.value("latencia_ms", 0.0), ev.value("cuadros", 0));
            std::printf("  vuelta %d: %s placa %d %s\n", i, txt(v.en(320, 180)).c_str(), verde.enPlaca(), verde.estado()["sale"].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
        }
        esperar(es, prog, 2500);
        p1 = v.en(320, 180);
        std::printf("vuelve: %s, en placa: %d\n", txt(p1).c_str(), verde.enPlaca());
        CHECK(igual(p1, 0, 255, 0), "vuelve sola");
        CHECK(!verde.enPlaca(), "y deja la placa");
    }
    // Fuentes con transparencia (lo que daba OBS): un texto y un color con alfa sobre el rojo.
    {
        Entrada texto(reloj, lz, "texto", json{{"tipo", "texto"}, {"texto", "HOLA"}, {"tamano", 60}, {"color", "#FFFFFF"},
                                                {"ancho", 640}, {"alto", 360}});
        Entrada velo(reloj, lz, "velo", json{{"tipo", "color"}, {"color", "#8000FF00"}, {"ancho", 320}, {"alto", 180}});
        es.push_back(&texto);
        es.push_back(&velo);
        Escena t;
        t.nombre = "T";
        t.capas.push_back({"rojo", 0, 0, 0, 0});
        Capa kt{"texto", 0, 0, 0, 0};
        kt.orden = 2;
        t.capas.push_back(kt);
        Capa kv{"velo", 320, 180, 320, 180};
        kv.orden = 1;
        t.capas.push_back(kv);
        prog.mostrar(t, "corte");
        esperar(es, prog, 1500);
        const Rgb fondo = v.en(20, 20), letra = v.en(320, 180), velado = v.en(600, 340);
        std::printf("texto y velo: fondo %s, centro %s, velado %s\n", txt(fondo).c_str(), txt(letra).c_str(), txt(velado).c_str());
        CHECK(igual(fondo, 255, 0, 0), "donde no hay letras se ve lo de abajo (fondo transparente)");
        CHECK(igual(velado, 128, 128, 0, 45), "un color con alfa 0x80 se mezcla");
        int blancos = 0;
        for (int x = 200; x < 440; x += 4) {
            const Rgb c = v.en(x, 180);
            if (c.r > 200 && c.g > 200 && c.b > 200) ++blancos;
            if (blancos > 0) break;
        }
        CHECK(blancos > 0, "las letras blancas se ven");
        es.pop_back();
        es.pop_back();
        prog.mostrar(Escena{"vacia", {}}, "corte");
        esperar(es, prog, 300);
    }
    probarTakeAtomico(reloj, lz, es);
    // Sombra: el verde en el medio sobre el rojo; primero sin sombra, después la MISMA
    // escena con sombra a la derecha (la rama se rearma una vez), y el borde difuso.
    if (hayFabrica("basombra") || hayFabrica("basombragl")) {
        Escena s;
        s.nombre = "S";
        s.capas.push_back({"rojo", 0, 0, 0, 0});
        Capa kv{"verde", 200, 100, 240, 160};
        kv.orden = 1;
        s.capas.push_back(kv);
        prog.mostrar(s, "corte");
        esperar(es, prog, 800);
        CHECK(igual(v.en(450, 180), 255, 0, 0), "sin sombra: a la derecha del verde, rojo");
        s.capas[1].sombra.alfa = 1;
        s.capas[1].sombra.difuminado = 4;
        s.capas[1].sombra.distancia = 20;
        s.capas[1].sombra.angulo = 0;
        prog.mostrar(s);
        esperar(es, prog, 1200);
        const Rgb centro = v.en(320, 180), der = v.en(450, 180), izq = v.en(190, 180), borde = v.en(205, 180);
        std::printf("sombra: centro %s, a la derecha %s, a la izquierda %s, borde izq %s\n", txt(centro).c_str(), txt(der).c_str(),
                    txt(izq).c_str(), txt(borde).c_str());
        CHECK(igual(centro, 0, 255, 0), "la imagen sigue en su lugar");
        CHECK(igual(borde, 0, 255, 0), "y del mismo tamaño (su borde izquierdo no se movió)");
        CHECK(igual(der, 0, 0, 0, 60), "la sombra cae a la derecha (negra)");
        CHECK(igual(izq, 255, 0, 0), "a la izquierda no hay sombra");
        // Borde difuso de 40 sin sombra: el borde del verde deja ver el rojo; el centro, verde.
        s.capas[1].sombra.alfa = 0;
        s.capas[1].sombra.borde = 40;
        prog.mostrar(s);
        esperar(es, prog, 800);
        const Rgb fundido = v.en(204, 180), medio = v.en(320, 180);
        std::printf("borde difuso: en el borde %s, en el medio %s\n", txt(fundido).c_str(), txt(medio).c_str());
        CHECK(fundido.r > 150 && fundido.g < 110, "en el borde se ve casi el rojo de abajo");
        CHECK(igual(medio, 0, 255, 0), "el medio, verde");
        CHECK(igual(v.en(450, 180), 255, 0, 0), "sin sombra otra vez, a la derecha rojo");
    } else {
        std::printf("sin basombra: no se prueba la sombra\n");
    }
    // DSK y clean feed: un programa con DSK; la capa del DSK (un recuadro azul) se ve en
    // el programa pero no en el limpio, y sigue arriba aunque cambie la escena.
    {
        Composicion::Opciones op;
        op.dsk = true;
        Composicion pd(reloj, lz, "pd", op);
        Escena r1;
        r1.nombre = "R";
        r1.capas.push_back({"rojo", 0, 0, 0, 0});
        pd.mostrar(r1);
        Capa logo{"azul", 520, 20, 100, 60};
        CHECK(pd.ponerDsk({logo}, 0), "poner el DSK");
        esperar(es, pd, 1500);
        Visor vp(reloj, pd.productor(), pd.latenciaSalidaNs(), lz.ancho, lz.alto);
        Visor vl(reloj, pd.productorLimpio(), pd.latenciaSalidaNs(), lz.ancho, lz.alto);
        esperar(es, pd, 900);
        Rgb conDsk = vp.en(570, 50), limpio = vl.en(570, 50), resto = vp.en(100, 100);
        std::printf("DSK: programa %s, limpio %s, resto %s\n", txt(conDsk).c_str(), txt(limpio).c_str(), txt(resto).c_str());
        CHECK(igual(conDsk, 0, 0, 255), "el DSK se ve en el programa");
        CHECK(igual(limpio, 255, 0, 0), "y no en el limpio");
        CHECK(igual(resto, 255, 0, 0), "la escena abajo");
        Escena g;
        g.nombre = "G";
        g.capas.push_back({"verde", 0, 0, 0, 0});
        pd.mostrar(g, "corte");
        esperar(es, pd, 700);
        conDsk = vp.en(570, 50);
        resto = vp.en(100, 100);
        std::printf("DSK tras cambiar de escena: %s, resto %s\n", txt(conDsk).c_str(), txt(resto).c_str());
        CHECK(igual(conDsk, 0, 0, 255) && igual(resto, 0, 255, 0), "el DSK sigue arriba con la escena nueva");
        CHECK(pd.ponerDsk({}, 400), "sacar el DSK con fundido");
        esperar(es, pd, 900);
        CHECK(igual(vp.en(570, 50), 0, 255, 0), "sin DSK, la escena");
        CHECK(pd.estado()["dsk"].empty(), "y se soltó la capa");
    }
    // Corte a una escena VACÍA (y de vuelta): el mezclador se quedaba sin pads, el agregador
    // se reiniciaba y volvía a sacar cuadros desde la hora en que arrancó (una ráfaga para
    // ponerse al día) y el DSK de abajo no daba más nada: el programa, congelado.
    {
        Composicion::Opciones op;
        op.dsk = true;
        Composicion pv(reloj, lz, "pv", op);
        Escena r1;
        r1.nombre = "R";
        r1.capas.push_back({"rojo", 0, 0, 0, 0});
        pv.mostrar(r1);
        esperar(es, pv, 2500); // que la hora de lo que sale se aleje del arranque
        // Lo que sale del mezclador de la escena: su hora nunca vuelve atrás.
        struct Horas {
            std::atomic<std::int64_t> ultima{-1};
            std::atomic<int> atras{0}, cuadros{0};
        } horas;
        GstElement* pipe = pv.pipelineRef();
        GstElement* mx = pipe != nullptr ? gst_bin_get_by_name(GST_BIN(pipe), "mx") : nullptr;
        GstPad* sale = mx != nullptr ? gst_element_get_static_pad(mx, "src") : nullptr;
        if (sale != nullptr)
            gst_pad_add_probe(
                sale, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad*, GstPadProbeInfo* info, gpointer d) -> GstPadProbeReturn {
                    auto* h = static_cast<Horas*>(d);
                    GstBuffer* b = GST_PAD_PROBE_INFO_BUFFER(info);
                    if (b == nullptr || !GST_BUFFER_PTS_IS_VALID(b)) return GST_PAD_PROBE_OK;
                    const auto pts = static_cast<std::int64_t>(GST_BUFFER_PTS(b));
                    if (pts < h->ultima.load()) ++h->atras;
                    h->ultima = pts;
                    ++h->cuadros;
                    return GST_PAD_PROBE_OK;
                },
                &horas, nullptr);
        Visor vv(reloj, pv.productor(), pv.latenciaSalidaNs(), lz.ancho, lz.alto);
        esperar(es, pv, 600);
        CHECK(igual(vv.en(100, 100), 255, 0, 0), "vacía: antes, la escena con el rojo");
        Escena vacia;
        vacia.nombre = "Vacia";
        pv.mostrar(vacia, "corte");
        esperar(es, pv, 1500);
        const int antes = horas.cuadros.load();
        Rgb negro[3];
        for (Rgb& n : negro) {
            esperar(es, pv, 300);
            n = vv.en(100, 100);
        }
        std::printf("corte a una vacía: %s %s %s; cuadros del mezclador en 0,9 s: %d; horas para atrás: %d\n",
                    txt(negro[0]).c_str(), txt(negro[1]).c_str(), txt(negro[2]).c_str(), horas.cuadros.load() - antes,
                    horas.atras.load());
        CHECK(igual(negro[0], 0, 0, 0) && igual(negro[1], 0, 0, 0) && igual(negro[2], 0, 0, 0),
              "vacía: el programa sigue saliendo (negro), no se congela");
        CHECK(horas.atras.load() == 0, "vacía: la hora de lo que sale del mezclador no vuelve atrás (sin ráfaga)");
        CHECK(horas.cuadros.load() - antes < 60, "vacía: el mezclador sigue a su ritmo (sin ráfaga para ponerse al día)");
        pv.mostrar(r1, "corte");
        esperar(es, pv, 900);
        const Rgb vuelta = vv.en(100, 100);
        std::printf("de la vacía al rojo: %s\n", txt(vuelta).c_str());
        CHECK(igual(vuelta, 255, 0, 0), "vacía: de vuelta a una con capas, se ve");
        CHECK(horas.atras.load() == 0, "vacía: tampoco al volver");
        if (sale != nullptr) gst_object_unref(sale);
        if (mx != nullptr) gst_object_unref(mx);
        if (pipe != nullptr) gst_object_unref(pipe);
    }
    // LA MEZCLA DE GSTREAMER (otro mezclador): un compositor como un módulo cualquiera, con
    // las propiedades de cada pad tal cual (el de la CPU y el de la placa de este sistema:
    // la imagen va en su memoria), y smpte con sus dos entradas fijas.
    for (const char* modulo : {"compositor", "glvideomixer", "d3d12compositor"}) {
        if (!hayFabrica(modulo) || (std::string(modulo) != "compositor" && memoriaDeTrabajo(modulo) != memoriaDelMotor())) continue;
        if (std::string(modulo).rfind("gl", 0) == 0 && ba::pruebas::sinGlPorWine((std::string("la mezcla con ") + modulo).c_str())) continue;
        // d3d12compositor también toma memoria del sistema, pero sin una placa D3D12 que ande
        // (la autoprueba del motor no pasó: Wine en Docker) no saca imagen.
        if (std::string(modulo) == "d3d12compositor" && gpu() != Gpu::D3D12) {
            std::printf("se saltea la mezcla con d3d12compositor: D3D12 no pasa la autoprueba en esta máquina (el motor compone en %s)\n",
                        nombreGpu());
            continue;
        }
        const std::string mod = modulo;
        Composicion::Opciones op;
        op.mezclador = {{"elemento", mod}};
        Composicion mx(reloj, lz, "mezcla_" + mod, op);
        CHECK(mx.anda(), ("la mezcla con " + mod + " arranca").c_str());
        Escena m;
        m.nombre = "__compositor:mezcla";
        Capa a{"rojo"};
        a.pad = "sink_0";
        a.propiedadesPad = {{"width", 640}, {"height", 360}};
        Capa b{"verde"};
        b.pad = "sink_1";
        b.propiedadesPad = {{"xpos", 320}, {"ypos", 180}, {"width", 320}, {"height", 180}, {"zorder", 1}};
        m.capas = {a, b};
        mx.mostrar(m);
        esperar(es, mx, 1500);
        Visor vm(reloj, mx.productor(), mx.latenciaSalidaNs(), lz.ancho, lz.alto);
        esperar(es, mx, 800);
        Rgb izq = vm.en(100, 100), der = vm.en(500, 300);
        std::printf("mezcla (%s): arriba izq %s, abajo der %s\n", modulo, txt(izq).c_str(), txt(der).c_str());
        CHECK(igual(izq, 255, 0, 0), ("mezcla " + mod + ": el rojo de fondo (sink_0)").c_str());
        CHECK(igual(der, 0, 255, 0), ("mezcla " + mod + ": el verde donde dicen sus xpos/ypos (sink_1)").c_str());
        // Las propiedades del pad cambian andando (misma rama).
        m.capas[1].propiedadesPad["xpos"] = 0;
        m.capas[1].propiedadesPad["ypos"] = 0;
        mx.mostrar(m);
        esperar(es, mx, 500);
        izq = vm.en(100, 100);
        der = vm.en(500, 300);
        std::printf("mezcla (%s) movida: arriba izq %s, abajo der %s\n", modulo, txt(izq).c_str(), txt(der).c_str());
        CHECK(igual(izq, 0, 255, 0) && igual(der, 255, 0, 0), ("mezcla " + mod + ": el verde se movió arriba a la izquierda").c_str());
        CHECK(mx.estado()["capas"].size() == 2 && mx.estado().value("mezclador", "") == mod, "mezcla: dos ramas, con su módulo");
        CHECK(mx.ponerMezclador(json{{"elemento", mod}}), "el mismo módulo: andando");
        CHECK(!mx.ponerMezclador(json{{"elemento", "smpte"}}), "otro módulo: hay que rearmarla");
    }
    if (hayFabrica("smpte")) {
        Composicion::Opciones op;
        op.mezclador = {{"elemento", "smpte"}, {"propiedades", {{"type", "bar-wipe-lr"}}}};
        Composicion sm(reloj, lz, "smpte", op);
        CHECK(sm.anda(), "la mezcla con smpte arranca");
        Escena m;
        m.nombre = "__compositor:smpte";
        Capa a{"rojo"};
        a.pad = "sink1";
        Capa b{"azul"};
        b.pad = "sink2";
        m.capas = {a, b};
        sm.mostrar(m);
        esperar(es, sm, 1500);
        Visor vs(reloj, sm.productor(), sm.latenciaSalidaNs(), lz.ancho, lz.alto);
        esperar(es, sm, 800);
        const Rgb c = vs.en(320, 180);
        std::printf("mezcla (smpte): %s; %s\n", txt(c).c_str(), sm.estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
        CHECK(igual(c, 255, 0, 0) || igual(c, 0, 0, 255), "smpte: junta sus dos entradas fijas (sink1 rojo, sink2 azul)");
        CHECK(sm.estado()["capas"].size() == 2, "smpte: una rama por pad fijo");
        // smpte cuenta su tiempo desde 0: lo que sale tiene que llevar la hora de lo que entra.
        const json edad = sm.estado().value("edad_salida", json::object());
        CHECK(edad.is_object() && edad.value("p50_ms", 1e9) < 1000, "smpte: lo que sale va en hora (no 30 s tarde)");
    } else {
        std::printf("sin smpte: no se prueba la mezcla de dos entradas fijas\n");
    }
    // Los otros de varias entradas que haya en este sistema: arrancan y dan imagen.
    for (const auto& [modulo, p1, p2] : std::initializer_list<std::tuple<const char*, const char*, const char*>>{
             {"glmosaic", "sink_0", "sink_1"}, {"glstereomix", "sink_0", "sink_1"}, {"shapewipe", "video_sink", "mask_sink"}}) {
        if (!hayFabrica(modulo)) continue;
        if (std::string(modulo).rfind("gl", 0) == 0 && ba::pruebas::sinGlPorWine((std::string("la mezcla con ") + modulo).c_str())) continue;
        Composicion::Opciones op;
        op.mezclador = {{"elemento", modulo}};
        Composicion otro(reloj, lz, std::string("otro_") + modulo, op);
        Escena m;
        m.nombre = std::string("__compositor:") + modulo;
        Capa a{"rojo"};
        a.pad = p1;
        Capa b{"azul"};
        b.pad = p2;
        m.capas = {a, b};
        otro.mostrar(m);
        esperar(es, otro, 1500);
        Visor vo(reloj, otro.productor(), otro.latenciaSalidaNs(), lz.ancho, lz.alto);
        esperar(es, otro, 800);
        const Rgb c = vo.en(320, 180);
        std::printf("mezcla (%s): %s; error «%s»\n", modulo, txt(c).c_str(), otro.estado().value("error", "").c_str());
        CHECK(c.r >= 0 && otro.estado()["capas"].size() == 2, (std::string(modulo) + ": da imagen con sus dos entradas").c_str());
    }
    // Un ARCHIVO de video (un medio) en el programa. 2026-11-10: el pipeline del medio no
    // recibía el contexto GL del motor (Reloj::adoptarConSuBase): sus texturas eran de otro
    // contexto y el programa salía negro o con las de otras entradas.
    {
        const std::string mp4 = (std::filesystem::temp_directory_path() / "ba_test_composicion_rojo.mp4").string();
        const std::string enc = hacerMp4Rojo(mp4, 2.0);
        if (enc.empty()) {
            std::printf("sin codificador H.264 (o mp4mux): no se prueba el medio de video\n");
        } else {
            auto medio = std::make_unique<Entrada>(reloj, lz, "archivo", json{{"medio", true}, {"local_file", mp4}, {"looping", true}});
            Composicion pm(reloj, lz, "programa_medio");
            // Como el motor: el tic y el estado de la entrada (el hilo «motor-entradas»).
            const auto correr = [&](int ms) {
                const auto fin = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
                while (std::chrono::steady_clock::now() < fin) {
                    medio->tic();
                    medio->refrescarEstado();
                    pm.tic();
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
            };
            Escena e;
            e.nombre = "con archivo";
            e.capas.push_back({"archivo", 0, 0, 0, 0}); // todo el lienzo
            pm.mostrar(e);
            correr(1500);
            Visor vm(reloj, pm.productor(), pm.latenciaSalidaNs(), lz.ancho, lz.alto);
            correr(800);
            Rgb c = vm.en(320, 180);
            std::printf("medio de video (%s): %s; entrada %s\n", enc.c_str(), txt(c).c_str(),
                        medio->estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).substr(0, 400).c_str());
            CHECK(igual(c, 255, 0, 0), "medio de video: sus cuadros llegan al programa (rojo)");
            // Pasada una vuelta del archivo (2 s): en bucle sigue llegando.
            correr(2500);
            c = vm.en(320, 180);
            std::printf("medio de video, después de una vuelta: %s\n", txt(c).c_str());
            CHECK(igual(c, 255, 0, 0), "medio de video: en bucle sigue llegando");
        }
        std::error_code ec;
        std::filesystem::remove(mp4, ec);
    }
    std::printf("composición: %s\n", prog.estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
    std::printf("== test_composicion: %s ==\n", fallos == 0 ? "OK" : "FALLOS");
    return ba::pruebas::resultadoTiempoReal("test_composicion", fallos, &sonda);
}
