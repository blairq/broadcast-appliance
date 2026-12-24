// test_ocultar.cpp — qué se tapa en cada cuadro (rostros/Ocultar.hpp), sin modelos ni video
//
// Lo que no puede pasar nunca: que salga un cuadro sin tapar porque el detector faltó.
#include "rostros/Ocultar.hpp"

#include <cstdio>

using namespace ba::rostros;

namespace {
int fallos = 0;
#define CHECK(cond, que) \
    do { \
        if (!(cond)) std::printf("  FALLO: %s (linea %d)\n", (que), __LINE__), ++fallos; \
    } while (0)

constexpr std::int64_t ms = 1'000'000;
Vista cara(double x, double y, double conf = 0.9, double lado = 0.1) { return {{x, y, lado, lado}, conf}; }
bool tapa(const Ocultador::Decision& d, double x, double y) {
    for (const CajaF& c : d.cajas)
        if (x >= c.x && x <= c.x + c.ancho && y >= c.y && y <= c.y + c.alto) return true;
    return d.entero;
}
} // namespace

int main() {
    {
        Ocultador o;
        CHECK(o.decidir(0).entero, "sin haber mirado nada: entero");
        o.visto(100 * ms, {});
        CHECK(o.decidir(50 * ms).entero, "antes de la primera mirada: entero");
        CHECK(!o.decidir(100 * ms).entero && o.decidir(100 * ms).cajas.empty(), "mirado y sin caras: limpio");
        CHECK(o.decidir(101 * ms).entero, "lo que todavía no se miró: entero");
        o.visto(200 * ms, {});
        CHECK(!o.decidir(150 * ms).entero, "entre dos miradas: vale");
        o.visto(1200 * ms, {});
        CHECK(o.decidir(700 * ms).entero, "el detector se trabó un segundo: entero");
        CHECK(!o.decidir(1200 * ms).entero, "y al volver a mirar, sigue");
    }
    {
        Ocultador o;
        o.visto(0, {});
        o.visto(100 * ms, {});
        o.visto(500 * ms, {cara(0.4, 0.4)});
        o.visto(600 * ms, {cara(0.46, 0.4)});
        CHECK(tapa(o.decidir(500 * ms), 0.45, 0.45), "se tapa donde está");
        CHECK(tapa(o.decidir(550 * ms), 0.41, 0.45) && tapa(o.decidir(550 * ms), 0.55, 0.45), "en movimiento, todo lo que ocupó");
        CHECK(tapa(o.decidir(300 * ms), 0.45, 0.45), "un rato antes de verla, también");
        CHECK(!tapa(o.decidir(550 * ms), 0.9, 0.9), "el resto se ve");
        CHECK(tapa(o.decidir(500 * ms), 0.38, 0.37), "con margen: el pelo y las orejas");
        for (int t = 700; t <= 3000; t += 100) o.visto(t * ms, {});
        CHECK(tapa(o.decidir(1500 * ms), 0.5, 0.45), "se perdió: se sigue tapando");
        CHECK(!tapa(o.decidir(2900 * ms), 0.5, 0.45), "y al rato se suelta");
        const auto antes = o.decidir(700 * ms).cajas, despues = o.decidir(1900 * ms).cajas;
        CHECK(antes.size() == 1 && despues.size() == 1 && despues[0].ancho > antes[0].ancho, "cada vez más grande");
    }
    {
        Ocultador o;
        o.visto(0, {cara(0.4, 0.4, 0.35)});
        CHECK(o.decidir(0).cajas.empty(), "una duda suelta no alcanza");
        o.visto(100 * ms, {cara(0.4, 0.4, 0.6)});
        o.visto(200 * ms, {cara(0.41, 0.4, 0.35)});
        CHECK(o.cantidad() == 1 && o.decidir(200 * ms).cajas.size() == 1, "a una que se venía siguiendo se le cree con menos");
        o.visto(300 * ms, {cara(0.41, 0.4), cara(0.7, 0.4), cara(0.55, 0.4)});
        CHECK(o.decidir(300 * ms).cajas.size() == 3, "tres caras, tres tapadas");
        o.visto(100 * ms, {});
        CHECK(o.decidir(100 * ms).cajas.empty() && !o.decidir(100 * ms).entero, "la hora volvió atrás: es otro video");
    }
    {
        Ocultador o;
        o.zonas(leerCajas("0,0,0.5,1"), leerCajas("0.3,0.6,0.2,0.4"), 200 * ms);
        for (int t = 0; t <= 400; t += 100) o.visto(t * ms, {cara(0.1, 0.2), cara(0.7, 0.2), cara(0.35, 0.7), cara(0.45, 0.2)});
        const auto d = o.decidir(300 * ms);
        CHECK(!tapa(d, 0.15, 0.25), "la cámara del docente se ve");
        CHECK(tapa(d, 0.75, 0.25), "lo demás se tapa");
        CHECK(tapa(d, 0.4, 0.75), "el recuadro del aula encima del docente se tapa");
        CHECK(tapa(d, 0.5, 0.25), "a caballo del borde: se tapa");
        CHECK(tapa(o.decidir(150 * ms), 0.15, 0.25), "antes de que valga la zona, se tapa todo");
        CHECK(leerCajas("").empty() && leerCajas("x;1,2;0.1,0.1,0.2,0").empty() && leerCajas("0.1,0.2,0.3,0.4;").size() == 1, "leer zonas");
    }
    std::printf(fallos == 0 ? "test_ocultar: todo bien\n" : "test_ocultar: %d fallas\n", fallos);
    return fallos == 0 ? 0 : 1;
}
