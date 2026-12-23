// ============================================================================
// src/app/tests/test_oficio_cartelera.cpp — precios, avisos, turnos y pantallas (oficio/Cartelera.cpp)
//
//   1. Un precio: ahora, programado, y el que ya llegó a su hora.
//   2. Un aumento por porcentaje respeta cómo está escrito cada precio; probar no cambia nada.
//   3. Pegar una planilla, y pegarla de nuevo con otros precios.
//   4. Horarios: por día, y el que cruza la medianoche.
//   5. Lo agotado vuelve solo al otro día; un aviso se vence.
//   6. Turnos: siguiente por lugar y serie, doble toque, repetir, anterior y el día siguiente.
//   7. Lo que falta, y lo que se rechaza.
//
// Puro: el reloj es un número. El 23 de diciembre de 2026 es miércoles.
// ============================================================================
#include <cstdio>
#include <string>

#include "oficio/Oficio.hpp"

using namespace ba::app::oficio;

namespace {

int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)

constexpr int64_t M = 60 * 1000;
constexpr int64_t DIA = 24 * 60 * M;

Momento a(int dia, int hora, int minuto, int64_t ms = 0) {
    Momento m;
    m.ahoraMs = (100 + dia) * DIA + (hora * 60 + minuto) * M + ms;
    m.dia = "2026-12-" + std::to_string(dia);
    char h[8];
    std::snprintf(h, sizeof h, "%02d:%02d", hora % 24, minuto % 60);
    m.hora = h;
    m.diaSemana = (dia - 23 + 2 + 7) % 7 + 1;
    return m;
}

struct Local {
    json datos = buscar("cartelera")->vacio();
    std::string error;
    bool hacer(const std::string& accion, const json& args, const Momento& m) {
        error = ba::app::oficio::hacer(*buscar("cartelera"), datos, accion, args, m);
        return error.empty();
    }
    json vista(const Momento& m) const { return buscar("cartelera")->vista(datos, m); }
    std::string precio(const std::string& nombre, const Momento& m) const {
        const json p = vista(m);
        for (const json& l : p["listas"])
            for (const json& i : l["items"])
                if (i["nombre"] == nombre) return i["agotado"].get<bool>() ? "agotado" : i["precio"].get<std::string>();
        return "no está";
    }
    std::string turno(const Momento& m) const {
        const json t = vista(m)["turno"];
        return t.is_null() ? "" : t["numero"].get<std::string>() + "@" + t["puesto"].get<std::string>();
    }
};

Local cafe() {
    Local c;
    const bool ok = c.hacer("importar", {{"texto", "# Desayuno\nCafé con leche .... $ 3.200\nMedialuna\t$ 900\nCombo 2\nTostado; $ 5.950\n\n# Bebidas\nAgua $1.800\n"}},
                            a(23, 9, 0));
    CHECK(ok && c.datos["listas"].size() == 2 && c.datos["listas"][0]["items"].size() == 4, "se carga la planilla pegada");
    return c;
}

void precios() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.precio("Café con leche", m) == "$ 3.200" && c.precio("Medialuna", m) == "$ 900" && c.precio("Agua", m) == "$1.800", "cada precio con su producto");
    CHECK(c.precio("Combo 2", m).empty(), "un número corto sin signo es parte del nombre");
    CHECK(c.hacer("precio", {{"id", "medialuna"}, {"precio", "$ 1.000"}}, m) && c.precio("Medialuna", m) == "$ 1.000", "por nombre, sin mayúsculas");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.100"}, {"dia", "2026-12-24"}, {"hora", "08:00"}}, m), "programado");
    CHECK(c.precio("Medialuna", a(24, 7, 59)) == "$ 1.000" && c.precio("Medialuna", a(24, 8, 0)) == "$ 1.100", "cambia a su hora");
    CHECK(!c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1"}, {"hora", "08:00"}}, m), "una hora que ya pasó se rechaza");
    CHECK(!c.hacer("precio", {{"id", "nada"}, {"precio", "$ 1"}}, m), "un producto que no está");
    CHECK(c.hacer("importar", {{"texto", "# Desayuno\nMedialuna $ 1.300\nBudín $ 2.600"}}, m) && c.datos["listas"][0]["items"].size() == 5 &&
              c.precio("Medialuna", a(25, 9, 0)) == "$ 1.300",
          "pegarla de nuevo cambia el precio y no duplica");
    // Lo que se escribe apurado en el teléfono: solo el número.
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "1400"}}, m) && c.precio("Medialuna", m) == "$ 1.400", "el número solo toma la forma del que tenía");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "2x1"}}, m) && c.precio("Medialuna", m) == "2x1", "lo que no es un precio queda como se escribió");
    CHECK(c.hacer("precio", {{"id", "Agua"}, {"precio", "US$ 2"}}, m) && c.precio("Agua", m) == "US$ 2", "con su signo, manda lo escrito");
    CHECK(c.hacer("item", {{"lista", "Bebidas"}, {"nombre", "Soda"}, {"precio", "1500"}}, m) && c.precio("Soda", m) == "$ 1.500", "uno nuevo sale como sus vecinos");
    Local e;
    CHECK(c.hacer("importar", {{"texto", "# Desayuno\nMedialuna\t1350\nAlfajor\t1500"}}, m) && c.precio("Medialuna", m) == "$ 1.350" && c.precio("Alfajor", m) == "$ 1.500",
          "un número solo, como sale de una planilla, toma la forma de los demás");
    CHECK(c.hacer("quitar", {{"id", c.datos["listas"][0]["items"].back()["id"]}}, m) && c.hacer("importar", {{"texto", "# Desayuno\nMedialuna $ 1.300"}}, m), "y como estaba");
    CHECK(e.hacer("importar", {{"texto", "# Menu\nLatte | €3.50\nCake | €4.00"}}, m) && e.hacer("precio", {{"id", "Latte"}, {"precio", "4"}}, m) && e.precio("Latte", m) == "€4.00" &&
              e.hacer("precio", {{"id", "Latte"}, {"precio", "3,8"}}, m) && e.precio("Latte", m) == "€3.80",
          "con centavos, y con la coma o el punto del teclado");
}

void pegado() {
    Local c;
    const auto m = a(23, 9, 0);
    CHECK(c.hacer("importar", {{"texto", "Desayuno:\n- Medialuna $ 900\n• Tostado $ 5.900\n# Kiosco\nProducto\tDetalle\tPrecio\nAgua\t500 ml\t$ 1.900\n# Agenda\nYoga 18:00\nBiblioteca\nTorneo\tsábado 9 h"}}, m), "de un mensaje y de una planilla");
    const json& l = c.datos["listas"];
    CHECK(l.size() == 3 && l[0]["titulo"] == "Desayuno" && l[0]["items"].size() == 2 && l[0]["items"][1]["nombre"] == "Tostado", "títulos con dos puntos y viñetas");
    CHECK(l[1]["items"].size() == 1 && l[1]["items"][0]["detalle"] == "500 ml" && l[1]["items"][0]["precio"] == "$ 1.900", "tres columnas, sin el encabezado");
    CHECK(l[2]["items"][0]["nombre"] == "Yoga" && l[2]["items"][0]["precio"] == "18:00", "una agenda, con su hora");
    CHECK(c.hacer("lista", {{"id", "Kiosco"}, {"guardada", true}}, m), "una lista se guarda sin mostrarla");
    const json v = buscar("cartelera")->vista(c.datos, m);
    CHECK(v["listas"].size() == 2 && v["privado"]["guardadas"][0]["titulo"] == "Kiosco" && v.dump().find("«Kiosco»") == std::string::npos, "guardada, solo la ve la ventana");
    CHECK(c.hacer("precio", {{"id", "Agua"}, {"precio", "2000"}}, m) && c.hacer("lista", {{"id", "Kiosco"}, {"guardada", false}}, m) && buscar("cartelera")->vista(c.datos, m)["listas"].size() == 3, "se corrige guardada y después se muestra");
    CHECK(c.hacer("ajustar", {{"porcentaje", 10}}, m) && c.precio("Torneo", m) == "sábado 9 h" && c.precio("Yoga", m) == "18:00", "un aumento no toca las horas");
}

void aumento() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.hacer("ajustar", {{"porcentaje", 5}, {"redondeo", 50}, {"probar", true}}, m) && c.datos["prueba"]["cambios"].size() == 4 && c.datos["prueba"]["sinCambiar"].size() == 1,
          "probar dice qué cambia y qué no se entiende");
    CHECK(c.precio("Café con leche", m) == "$ 3.200", "probar no cambia nada");
    CHECK(c.hacer("ajustar_confirmar", json::object(), m) && c.datos["prueba"].is_null() && !c.hacer("ajustar_confirmar", json::object(), m), "confirmar, una sola vez");
    CHECK(c.precio("Café con leche", m) == "$ 3.350" && c.precio("Medialuna", m) == "$ 950" && c.precio("Tostado", m) == "$ 6.250" && c.precio("Agua", m) == "$1.900",
          "redondea y respeta cada forma");
    CHECK(!c.hacer("ajustar", {{"porcentaje", 5}, {"redondeo", 5000}}, m) && c.precio("Medialuna", m) == "$ 950", "un redondeo más grande que un precio no pasa");
    CHECK(c.hacer("ajustar", {{"porcentaje", 10}, {"listas", json::array({"Bebidas"})}, {"dia", "2026-12-28"}}, m), "una sola lista, desde el lunes");
    CHECK(c.precio("Agua", a(27, 23, 59)) == "$1.900" && c.precio("Agua", a(28, 0, 0)) == "$2.100" && c.precio("Medialuna", a(28, 0, 0)) == "$ 950", "solo esa lista, a su día");
    Local e;
    e.hacer("importar", {{"texto", "Latte €2.50\nBig menu | $1,250.00\nPromo | 2x1 $ 300\nTe | €2,5\nRaro | 1.2.3"}}, m);
    CHECK(e.hacer("ajustar", {{"porcentaje", 10}, {"redondeo", 0}}, m), "otras monedas, sin redondear");
    CHECK(e.precio("Latte", m) == "€2.75" && e.precio("Big menu", m) == "$1,375.00" && e.precio("Promo", m) == "2x1 $ 300" && e.precio("Te", m) == "€2,75" && e.precio("Raro", m) == "1.2.3",
          "centavos, miles con coma, y lo que no se entiende queda igual");
    for (const json& p : {json(0), json(-95), json(900), json("5"), json(nullptr)}) CHECK(!e.hacer("ajustar", {{"porcentaje", p}}, m), "porcentajes sin sentido");
}

void horarios() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    const auto va = [&](const Momento& x) { return !c.vista(x)["privado"]["ahora"].empty() && c.vista(x)["privado"]["ahora"][0] == "l1"; };
    CHECK(va(m), "sin horario, siempre");
    CHECK(c.hacer("lista", {{"id", "Desayuno"}, {"horario", {{"dias", {1, 2, 3, 4, 5}}, {"desde", "08:00"}, {"hasta", "12:00"}}}}, m), "horario");
    CHECK(!va(a(23, 7, 59)) && va(a(23, 8, 0)) && !va(a(23, 12, 0)) && !va(a(26, 9, 0)) && va(a(28, 9, 0)), "de lunes a viernes, de 8 a 12");
    CHECK(c.hacer("lista", {{"id", "Desayuno"}, {"horario", {{"dias", {6}}, {"desde", "20:00"}, {"hasta", "02:00"}}}}, m), "cruza la medianoche");
    CHECK(va(a(26, 23, 0)) && va(a(27, 1, 59)) && !va(a(27, 2, 0)) && !va(a(26, 1, 0)) && !va(a(27, 21, 0)), "la noche del sábado sigue el domingo");
    for (const json& h : {json{{"desde", "8"}, {"hasta", "12:00"}}, json{{"desde", "08:00"}}, json{{"dias", {8}}}, json{{"desde", "08:00"}, {"hasta", "08:00"}}, json("x")})
        CHECK(!c.hacer("lista", {{"id", "Desayuno"}, {"horario", h}}, m), "un horario mal escrito");
    CHECK(c.hacer("lista", {{"id", "Desayuno"}, {"horario", nullptr}}, m) && va(a(27, 21, 0)), "se puede sacar");
}

void agotadosYAvisos() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.hacer("agotado", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", a(23, 23, 59)) == "agotado" && c.precio("Medialuna", a(24, 0, 0)) == "$ 900", "vuelve solo mañana");
    CHECK(c.hacer("agotado", {{"id", "Medialuna"}, {"siempre", true}}, m) && c.precio("Medialuna", a(29, 0, 0)) == "agotado", "hasta que se saque");
    CHECK(c.hacer("agotado", {{"id", "Medialuna"}, {"agotado", false}}, m) && c.precio("Medialuna", m) == "$ 900", "volvió a haber");
    const auto avisos = [&](const Momento& x) { return c.vista(x)["avisos"].size(); };
    CHECK(c.hacer("aviso", {{"texto", "Hoy cerramos a las 14"}, {"hastaHora", "14:00"}}, m) && avisos(a(23, 13, 59)) == 1 && avisos(a(23, 14, 0)) == 0, "el aviso se vence");
    CHECK(c.hacer("aviso", {{"texto", "Feriado"}, {"hastaDia", "2026-12-25"}}, m) && avisos(a(25, 23, 59)) == 1 && avisos(a(26, 0, 0)) == 0, "un día entero");
    CHECK(!c.hacer("aviso", {{"texto", "Tarde"}, {"hastaHora", "08:00"}}, m), "un aviso ya vencido");
    CHECK(!c.hacer("aviso", {{"texto", "  "}}, m), "un aviso vacío");
}

void turnos() {
    Local c;
    const auto m = a(23, 9, 0);
    CHECK(c.turno(m).empty(), "sin llamar, nada");
    CHECK(c.hacer("turno_siguiente", json::object(), m) && c.turno(m) == "1@", "sin lugares cargados anda igual");
    CHECK(c.hacer("turnos_reiniciar", json::object(), m), "de cero");
    c.hacer("puesto", {{"nombre", "Consultorio 1"}, {"serie", "A"}}, m);
    c.hacer("puesto", {{"nombre", "Laboratorio"}, {"serie", "B"}}, m);
    CHECK(!c.hacer("turno_siguiente", json::object(), m), "con dos lugares hay que decir cuál");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, m) && c.turno(m) == "A 1@Consultorio 1", "el primero");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 0, 300)) && c.turno(m) == "A 1@Consultorio 1", "un doble toque no saltea a nadie");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "m2"}}, a(23, 9, 0, 400)) && c.turno(m) == "B 1@Laboratorio", "otro lugar, enseguida, sí");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 5)) && c.turno(m) == "A 2@Consultorio 1", "cada serie lleva su cuenta");
    const int64_t antes = c.datos["turno"]["llamadoMs"].get<int64_t>();
    CHECK(c.hacer("turno_repetir", json::object(), a(23, 9, 5)) && c.datos["turno"]["llamadoMs"].get<int64_t>() > antes && c.turno(m) == "A 2@Consultorio 1", "repetir vuelve a sonar");
    CHECK(c.hacer("turno_anterior", json::object(), a(23, 9, 6)) && c.turno(m) == "B 1@Laboratorio", "anterior");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 7)) && c.turno(m) == "A 2@Consultorio 1", "y el que se deshizo se vuelve a llamar");
    CHECK(c.hacer("turno_poner", {{"numero", "A 45"}, {"puesto", "Consultorio 1"}}, a(23, 9, 8)) && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 9)) &&
              c.turno(m) == "A 46@Consultorio 1",
          "sigue desde el que se puso");
    for (const char* n : {"Juan Pérez", "Juan 3", "", "12345"}) CHECK(!c.hacer("turno_poner", {{"numero", n}}, m), "un nombre no va a la pantalla");
    CHECK(c.hacer("turno_poner", {{"numero", 50}, {"puesto", "Laboratorio"}}, m) && c.turno(m) == "50@Laboratorio", "dicho como número");
    CHECK(c.turno(a(24, 8, 0)).empty() && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(24, 8, 0)) && c.turno(a(24, 8, 0)) == "A 1@Consultorio 1" &&
              c.vista(a(24, 8, 0))["turno"]["ultimos"].empty(),
          "al otro día empieza de cero");
}

void pantallas() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.vista(m)["privado"]["faltan"].size() == 1, "un producto sin precio");
    CHECK(c.hacer("pantalla", {{"nombre", "Mostrador"}, {"listas", {"Desayuno"}}}, m), "una tele");
    CHECK(c.vista(m)["privado"]["faltan"].size() == 2, "Bebidas no está en ninguna tele");
    CHECK(!c.hacer("pantalla", {{"nombre", "Fondo"}, {"muestra", "vivo"}, {"vivo", "youtube"}}, m), "un vivo sin enlace");
    CHECK(!c.hacer("pantalla", {{"nombre", "Fondo"}, {"listas", {"Cena"}}}, m), "una lista que no está");
    const std::string tele = c.datos["pantallas"][0]["id"];
    CHECK(c.hacer("pantalla", {{"id", tele}, {"fotos", {"logo-a1b2.webp", "logo-c3.png"}}, {"voz", true}}, m), "fotos del local y el turno hablado");
    CHECK(c.datos["pantallas"][0]["fotos"].size() == 2 && c.datos["pantallas"][0]["voz"] == true, "quedan en esa tele");
    for (const char* mala : {"../clave.png", "https://x.com/a.png", "a.html", "", "a/b.png"})
        CHECK(!c.hacer("pantalla", {{"id", tele}, {"fotos", {mala}}}, m), "una foto es un archivo de la página, nada más");
    CHECK(c.hacer("pantalla", {{"id", tele}, {"segundos", 20}}, m) && c.datos["pantallas"][0]["fotos"].size() == 2, "cambiar otra cosa no las saca");
    CHECK(c.hacer("quitar", {{"id", "l1"}}, m) && c.datos["pantallas"][0]["listas"].empty(), "quitar una lista la saca de las teles");
    CHECK(c.hacer("mover", {{"id", c.datos["listas"][0]["items"][0]["id"]}, {"lugar", 99}}, m), "mover más allá del final no rompe nada");
    CHECK(!c.hacer("quitar", {{"id", ""}}, m) && !c.hacer("volar", json::object(), m), "lo que no existe se dice");
    const json acciones = buscar("cartelera")->acciones();
    for (const auto& [accion, que] : acciones.items()) {
        c.hacer(accion, json::object(), m);
        CHECK(c.error.find("No conozco") == std::string::npos, "cada acción de la ayuda existe");
    }
    Local v = cafe();
    const json r = buscar("cartelera")->rotulos(v.vista(m));
    CHECK(r.size() == 1 && r[0]["grafico"] == "menu" && r[0]["valores"]["titulo"] == "Desayuno", "el gráfico del menú, con la lista de ahora");
    CHECK(v.hacer("horario", {{"escena", "Menú"}, {"desde", "08:00"}, {"hasta", "12:00"}}, m) && v.hacer("horario", {{"escena", "Cierre"}, {"desde", "22:00"}, {"hasta", "07:00"}}, m), "escenas por horario");
    CHECK(escenaProgramada(v.datos, a(23, 9, 0)) == "Menú" && escenaProgramada(v.datos, a(24, 6, 59)) == "Cierre" && escenaProgramada(v.datos, a(23, 13, 0)).empty(), "la escena que toca");
    CHECK(!v.hacer("horario", {{"escena", "Menú"}, {"desde", "25:00"}, {"hasta", "12:00"}}, m), "una hora que no existe");
}

} // namespace

int main() {
    precios();
    pegado();
    aumento();
    horarios();
    agotadosYAvisos();
    turnos();
    pantallas();
    std::printf(g_fallos == 0 ? "OK\n" : "%d fallos\n", g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
