// ============================================================================
// src/app/tests/test_pedidos_salida.cpp — lo pedido de cada salida (emision/PedidosSalida)
//
// El caso del hallazgo: startRecording encolaba y devolvía true; si el hilo de salidas no
// podía arrancar la grabación, el motor la bajaba y el runtime no se enteraba: al-aire.json
// seguía diciendo «grabando» y tras un corte se retomaba algo que nunca grabó. Ahora lo
// pedido queda Pendiente hasta el resultado de ESA orden; si falló, deja de estar pedido.
//
// Y los de la tanda siguiente: pedir dos veces mientras está pendiente es la MISMA orden
// (antes la segunda quedaba en «Si» y la falla de la primera se tiraba: al-aire.json decía
// que grababa algo que nunca arrancó); el corte de luz marca «cerrada pero pedida» en un
// solo paso (antes había un momento en que el documento decía «no graba»); y el rearme por
// la GPU no retoma lo que cerró el corte de luz.
// ============================================================================
#include "emision/PedidosSalida.hpp"
#include "emision/ReglasAire.hpp"

#include <nlohmann/json.hpp>

#include <cstdio>

using ba::app::salidas::Pedidos;

namespace {
int fallas = 0;
#define CHECK(c, msg)                                                                     \
    do {                                                                                  \
        if (!(c)) {                                                                       \
            std::printf("FALLA: %s (%s, linea %d)\n", msg, #c, __LINE__);               \
            ++fallas;                                                                     \
        } else {                                                                          \
            std::printf("ok: %s\n", msg);                                                 \
        }                                                                                 \
    } while (0)
} // namespace

/// Lo que un oficio pone como condición (emision/ReglasAire).
static void reglas() {
    using ba::app::salidas::ReglasAire;
    ReglasAire r;
    CHECK(r.placaTomada("principal", "").empty(), "sin dueño, la placa la toca cualquiera");
    r.tomarPlaca("principal", {"sesion", "La sesión está reservada"});
    CHECK(r.placaTomada("principal", "") == "La sesión está reservada" && !r.placaTomada("principal", "oficio").empty(),
          "con dueño, a los demás se les dice por qué no");
    CHECK(r.placaTomada("principal", "sesion").empty() && r.placaTomada("sala-2", "").empty(), "el dueño sí, y es de esa salida");
    r.tomarPlaca("principal", {});
    CHECK(r.placaTomada("principal", "").empty() && r.duenoDePlaca("principal").quien.empty(), "soltada, vuelve a ser de cualquiera");

    CHECK(r.faltaParaSalir().empty(), "de fábrica no falta nada");
    r.exigirParaSalir("Falta confirmar");
    CHECK(r.faltaParaSalir() == "Falta confirmar", "lo que falta frena la salida");
    {
        const ReglasAire::Retoma retoma(r);
        CHECK(r.faltaParaSalir().empty(), "volver a lo que salía antes del corte no pregunta");
    }
    CHECK(!r.faltaParaSalir().empty(), "y después vuelve a preguntar");

    // La señal limpia a un servidor es transmitir: se niega con lo mismo que la transmisión.
    CHECK(r.noTransmite(false) == "Falta confirmar" && r.noLimpia(true, false, false) == "Falta confirmar",
          "la señal limpia a un destino pide lo mismo que transmitir");
    CHECK(r.noLimpia(true, true, false).empty(), "con algo ya saliendo, tampoco vuelve a preguntar");
    CHECK(r.noLimpia(false, false, false).empty() && r.noGraba(false).empty(), "lo que falta para transmitir no frena grabar");

    // La condición para grabar es aparte.
    r.exigirParaSalir({});
    r.exigirParaGrabar("Falta avisar");
    CHECK(r.noGraba(false) == "Falta avisar" && r.noGrabaAparte(false) == "Falta avisar" && r.noLimpia(false, false, false) == "Falta avisar",
          "lo que falta para grabar frena el programa, cada cámara aparte y la señal limpia a disco");
    CHECK(r.noTransmite(false).empty() && r.noLimpia(true, false, false).empty(), "y no frena transmitir");
    CHECK(r.noGraba(true).empty() && r.noGrabaAparte(true).empty(), "con algo ya grabándose no vuelve a preguntar");
    {
        const ReglasAire::Retoma retoma(r);
        CHECK(r.noGraba(false).empty(), "la grabación que se retoma tras el corte no pregunta");
    }
    r.exigirParaGrabar({});

    // Con una placa que calla no empieza nada que salga sin ella.
    r.tomarPlaca("principal", {"sesion", "Cuarto intermedio", true, false});
    CHECK(r.noLimpia(true, true, true) == "Cuarto intermedio" && r.noLimpia(false, true, true) == "Cuarto intermedio" &&
              r.noGrabaAparte(true) == "Cuarto intermedio",
          "con la placa que calla, ni señal limpia ni una cámara aparte, con el mismo cartel");
    CHECK(r.noGraba(false).empty(), "la grabación del programa lleva la placa: en el cuarto intermedio se puede");
    r.tomarPlaca("principal", {"sesion", "Reservada", true, true});
    {
        const ReglasAire::Retoma retoma(r);
        CHECK(r.noGraba(true) == "Reservada", "reservada no se graba nada, tampoco lo que se retoma");
    }
    r.soltarGuardado("oficio");
    CHECK(!r.noGraba(false).empty(), "otro no la suelta");
    r.soltarGuardado("sesion");
    CHECK(r.noGraba(false).empty() && r.noGrabaAparte(false).empty() && !r.placaTomada("principal", "").empty(),
          "al volver, se graba de nuevo con la placa todavía puesta y con dueño");
    r.tomarPlaca("principal", {"oficio", "Tapado", false, false});
    CHECK(r.noLimpia(true, false, false).empty() && r.noGrabaAparte(false).empty(), "una placa que deja oír no frena nada");

    // Una salida nueva copia la placa del oficio, con su dueño; al borrarla, no queda frenando.
    r.tomarPlaca("principal", {});
    CHECK(r.salidaTapada().empty(), "sin placa de un oficio, la salida nueva nace destapada");
    r.tomarPlaca("principal", {"sesion", "Reservada", true, true});
    CHECK(r.salidaTapada() == "principal", "con ella puesta, hay de dónde copiarla");
    r.tomarPlaca("nueva", r.duenoDePlaca(r.salidaTapada()));
    CHECK(r.placaTomada("nueva", "") == "Reservada" && r.placaTomada("nueva", "sesion").empty(), "la nueva es del mismo dueño");
    r.tomarPlaca("principal", {});
    CHECK(!r.noGraba(true).empty(), "mientras la nueva siga tapada, no se graba");
    r.tomarPlaca("nueva", {});
    CHECK(r.noGraba(true).empty(), "borrada la nueva, su placa no frena a nadie");
    r.tomarPlaca("principal", {"sesion", "Reservada", true, true});
    CHECK(r.noGraba(true) == "Reservada", "la repetición, al arrancar o desde Ajustes, pregunta lo mismo");
}

/// La placa de espera («Ya empezamos», de nadie) tapada por un oficio y destapada: vuelve la
/// espera con su texto y su sonido, no se apaga (antes salían la cámara y los micrófonos).
static void loDeAbajo() {
    using ba::app::salidas::ReglasAire;
    struct MotorDePrueba {
        bool puesta = false, calla = false;
        std::string texto;
        bool placa(bool a, const std::string& t, const std::string&, int, const std::string&, bool c) {
            puesta = a;
            texto = a ? t : "";
            calla = a && c;
            return true;
        }
        nlohmann::json estadoPlaca(const std::string&) const {
            return {{"placa", puesta}, {"placa_texto", texto}, {"placa_imagen", ""}, {"placa_audio", calla}};
        }
        std::string lastError() const { return {}; }
    } m;
    ReglasAire r;
    const ReglasAire::Dueno oficio{"oficio", "Lo tapó el oficio"};
    using ba::app::salidas::ponerPlaca;
    CHECK(ponerPlaca(m, r, "p", true, "Ya empezamos", "", 0, "", false, {}).empty() && m.puesta, "la espera, de nadie");
    CHECK(ponerPlaca(m, r, "p", true, "Tapado", "", 0, "", true, oficio).empty() && m.texto == "Tapado" && m.calla,
          "el oficio tapa encima");
    CHECK(!ponerPlaca(m, r, "p", false, "", "", 0, "", false, {}).empty() && m.puesta, "mientras, nadie más la saca");
    CHECK(ponerPlaca(m, r, "p", false, "", "", 0, "", true, oficio).empty(), "el oficio destapa");
    CHECK(m.puesta && m.texto == "Ya empezamos" && !m.calla, "vuelve la espera, con su sonido");
    CHECK(r.placaTomada("p", "").empty(), "y es de nadie otra vez: «Empezar de verdad» la saca");
    CHECK(ponerPlaca(m, r, "p", false, "", "", 0, "", false, {}).empty() && !m.puesta, "empezar de verdad");
    // Sin nada debajo, destapar saca la placa como siempre.
    CHECK(ponerPlaca(m, r, "p", true, "Tapado", "", 0, "", true, oficio).empty() &&
              ponerPlaca(m, r, "p", false, "", "", 0, "", true, oficio).empty() && !m.puesta,
          "sin espera debajo, destapar la saca");
    // Cambiar el texto de la propia no apila nada.
    ponerPlaca(m, r, "p", true, "Uno", "", 0, "", true, oficio);
    ponerPlaca(m, r, "p", true, "Dos", "", 0, "", true, oficio);
    CHECK(ponerPlaca(m, r, "p", false, "", "", 0, "", true, oficio).empty() && !m.puesta, "cambiarle el texto no deja nada abajo");
}

int main() {
    reglas();
    loDeAbajo();
    {
        Pedidos t;
        CHECK(!t.transmiteAlgo(), "nada pedido");
        const auto o = t.pedir("principal", false);
        CHECK(t.transmiteAlgo(), "la principal pedida ya cuenta, aunque el motor no haya dicho");
        t.resultado("principal", false, o, false);
        t.pedir("principal", true);
        CHECK(!t.transmiteAlgo() && t.grabaAlgo(), "si no arrancó, no; y grabar no es transmitir");
        t.ponerDestino("principal", "youtube-1");
        CHECK(t.transmiteAlgo(), "un destino adicional también cuenta");
        t.sacarDestino("todos");
        CHECK(!t.transmiteAlgo(), "cortados todos, no sale nada");
    }
    Pedidos p;
    // 1. Pedida: pendiente (cuenta como pedida: un corte ahora la retoma).
    const auto o1 = p.pedir("principal", true);
    CHECK(p.de("principal").graba == Pedidos::Estado::Pendiente && p.de("principal").grabaPedida(),
          "grabar queda pendiente y pedida hasta que el motor diga");
    // 2. El motor dice que falló: ya no está pedida (el documento de aire deja de decirlo).
    CHECK(p.resultado("principal", true, o1, false), "el resultado de la orden cambia lo pedido");
    CHECK(!p.de("principal").grabaPedida(), "una grabación que no arrancó deja de estar pedida");
    // 3. Un resultado viejo no pisa lo de ahora: se paró y se pidió de nuevo, llega el de la anterior.
    const auto o2 = p.pedir("principal", true);
    p.dejarDePedir("principal", true);
    const auto o3 = p.pedir("principal", true);
    CHECK(!p.resultado("principal", true, o2, false), "el resultado de una orden vieja no cuenta");
    CHECK(p.de("principal").graba == Pedidos::Estado::Pendiente, "sigue pendiente la última");
    CHECK(p.resultado("principal", true, o3, true) && p.de("principal").graba == Pedidos::Estado::Si,
          "la última orden que arrancó: grabando");
    // 4. Parada mientras estaba pendiente: el resultado que llega después no la revive.
    const auto o4 = p.pedir("sala-2", false);
    p.dejarDePedir("sala-2", false);
    CHECK(!p.resultado("sala-2", false, o4, true) && !p.de("sala-2").transmitePedida(),
          "parada antes del resultado: no vuelve a estar pedida");
    // 5. La por omisión es una salida más: grabar y transmitir de cada una, aparte.
    p.pedir("sala-2", true);
    CHECK(p.de("sala-2").grabaPedida() && !p.de("sala-2").transmitePedida() && p.de("principal").grabaPedida(),
          "cada salida con lo suyo");
    // 6. El corte de luz: cerrada pero pedida; al volver la energía se toma una vez.
    p.dejarDePedir("principal", true);
    p.cerrarPorEnergia("principal");
    CHECK(p.de("principal").grabaPedida(), "cerrada por el corte de luz: sigue pedida (vuelve)");
    const auto volver = p.tomarCerradasPorEnergia();
    CHECK(volver.size() == 1 && volver.front() == "principal" && p.tomarCerradasPorEnergia().empty(),
          "al volver la energía se retoma una sola vez");
    // 8. Doble pedido con la orden en camino (doble clic, el operador y el MCP a la vez): es
    //    la misma orden; si falla, deja de estar pedida aunque se haya pedido dos veces.
    {
        Pedidos q;
        const auto a = q.pedir("principal", true);
        const auto b = q.pedir("principal", true);
        CHECK(a == b, "pedir otra vez lo pendiente devuelve la misma orden");
        CHECK(q.resultado("principal", true, a, false) && !q.de("principal").grabaPedida(),
              "la falla de esa orden deja de estar pedida (no queda «Si» por el segundo pedido)");
        CHECK(!q.resultado("principal", true, b, true), "el segundo resultado de la misma orden no cambia nada");
        // Ya grabando (Si) y se pide otra vez: es otra orden, que contesta el motor.
        const auto c = q.pedir("principal", true);
        q.resultado("principal", true, c, true);
        const auto antes = q.de("principal");
        const auto d = q.pedir("principal", true);
        CHECK(d != c && q.de("principal").graba == Pedidos::Estado::Pendiente, "pedir lo que ya graba es una orden nueva");
        // Esa orden ni se pudo encolar: vuelve lo de antes (sigue grabando, no queda pendiente).
        q.devolver("principal", true, d, antes);
        CHECK(q.de("principal").graba == Pedidos::Estado::Si && q.de("principal").ordenGraba == c,
              "una orden que ni se encoló devuelve lo de antes");
    }
    // 9. El corte de luz: en UN paso deja de grabar y sigue pedida (el documento nunca dice
    //    «no graba» en el medio).
    {
        Pedidos q;
        q.resultado("principal", true, q.pedir("principal", true), true);
        q.cerrarPorEnergia("principal");
        const auto x = q.de("principal");
        CHECK(x.graba == Pedidos::Estado::No && x.cerradaPorEnergia && x.grabaPedida(),
              "cerrada por el corte de luz: no graba y sigue pedida, en un solo paso");
    }
    // 10. El rearme por la GPU durante el corte: lo demás se vuelve a pedir, lo que cerró el
    //     corte de luz sigue esperando la energía (no se retoma con la batería baja).
    {
        Pedidos q;
        q.resultado("principal", true, q.pedir("principal", true), true);
        q.resultado("sala-2", false, q.pedir("sala-2", false), true);
        q.cerrarPorEnergia("principal");
        const auto porEnergia = q.rearmar();
        CHECK(porEnergia.size() == 1 && porEnergia.front() == "principal", "el rearme dice cuáles cerró el corte de luz");
        CHECK(q.de("principal").cerradaPorEnergia && q.de("principal").graba == Pedidos::Estado::No,
              "lo cerrado por el corte de luz sigue esperando la energía (no se retoma)");
        CHECK(!q.de("sala-2").transmitePedida(), "lo demás se olvida (el rearme lo vuelve a pedir)");
        const auto volver = q.tomarCerradasPorEnergia();
        CHECK(volver.size() == 1 && volver.front() == "principal", "al volver la luz se retoma");
    }
    // 7. Los destinos: en una sola salida; sacarlos y olvidar la salida.
    p.ponerDestino("principal", "destino-1");
    p.ponerDestino("sala-2", "destino-1");
    CHECK(p.de("principal").destinos.empty() && p.de("sala-2").destinos.count("destino-1") == 1,
          "un destino sale con una sola salida");
    p.sacarDestino("todos");
    CHECK(p.de("sala-2").destinos.empty(), "«todos» los saca a todos");
    CHECK(p.cortado("destino-1") && !p.cortado("destino-2"), "lo cortó alguien; el que nunca salió, no");
    p.ponerDestino("sala-2", "destino-1");
    CHECK(!p.cortado("destino-1"), "volvió a salir: ya no está cortado");
    p.rearmar();
    CHECK(!p.cortado("destino-1"), "el rearme del motor no lo corta");
    p.olvidar("sala-2");
    CHECK(!p.de("sala-2").grabaPedida(), "una salida borrada no vuelve");
    std::printf(fallas == 0 ? "test_pedidos_salida: OK\n" : "test_pedidos_salida: %d fallas\n", fallas);
    return fallas == 0 ? 0 : 1;
}
