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
//   8. Un cero de más espera un sí; se deshace por partes, con su nombre y sin tocar los turnos.
//   9. La planilla compartida: qué cambia, qué queda distinto y qué se sacó.
//  10. Las teles que contestan, y las que no volvieron.
//  11. Días y horas como los escribe la gente.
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
    CHECK(c.hacer("precio", {{"id", "CAFE  con LECHE"}, {"precio", "$ 3.200"}}, m), "ni tildes, ni espacios de más");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.100"}, {"dia", "2026-12-24"}, {"hora", "08:00"}}, m), "programado");
    CHECK(c.precio("Medialuna", a(24, 7, 59)) == "$ 1.000" && c.precio("Medialuna", a(24, 8, 0)) == "$ 1.100", "cambia a su hora");
    CHECK(!c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1"}, {"hora", "08:00"}}, m), "una hora que ya pasó se rechaza");
    CHECK(!c.hacer("precio", {{"id", "nada"}, {"precio", "$ 1"}}, m), "un producto que no está");
    CHECK(c.hacer("importar", {{"texto", "# Desayuno\nMedialuna $ 1.300\nBudín $ 2.600"}}, m) && c.datos["listas"][0]["items"].size() == 5 &&
              c.precio("Medialuna", m) == "$ 1.300",
          "pegarla de nuevo cambia el precio y no duplica");
    CHECK(c.precio("Medialuna", a(25, 9, 0)) == "$ 1.100", "un cambio para ya no borra el programado: mañana a las 8 cambia igual");
    CHECK(c.hacer("precio_cancelar", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", a(25, 9, 0)) == "$ 1.300", "se cancela solo si se pide");
    // Lo que se escribe apurado en el teléfono: solo el número.
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "1400"}}, m) && c.precio("Medialuna", m) == "$ 1.400", "el número solo toma la forma del que tenía");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "2x1"}}, m) && c.precio("Medialuna", m) == "2x1", "lo que no es un precio queda como se escribió");
    CHECK(c.hacer("precio", {{"id", "Agua"}, {"precio", "US$ 2"}, {"seguro", true}}, m) && c.precio("Agua", m) == "US$ 2", "con su signo, manda lo escrito");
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
    for (const json& h : {json{{"desde", "tarde"}, {"hasta", "12:00"}}, json{{"desde", "08:00"}}, json{{"dias", {8}}}, json{{"desde", "08:00"}, {"hasta", "08:00"}}, json("x")})
        CHECK(!c.hacer("lista", {{"id", "Desayuno"}, {"horario", h}}, m), "un horario mal escrito");
    CHECK(c.hacer("lista", {{"id", "Desayuno"}, {"horario", nullptr}}, m) && va(a(27, 21, 0)), "se puede sacar");
}

void agotadosYAvisos() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.hacer("agotado", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", a(24, 4, 59)) == "agotado" && c.precio("Medialuna", a(24, 5, 0)) == "$ 900", "sigue agotado mientras el local está abierto de madrugada, y vuelve solo");
    CHECK(c.hacer("agotado", {{"id", "Medialuna"}}, a(24, 0, 10)) && c.precio("Medialuna", a(24, 5, 0)) == "$ 900", "marcado a las 0:10, es de la noche anterior");
    CHECK(c.hacer("ajustes", {{"diaEmpieza", "7"}}, m) && c.hacer("agotado", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", a(24, 6, 59)) == "agotado" && c.precio("Medialuna", a(24, 7, 0)) == "$ 900", "cada local dice cuándo empieza su día");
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
    CHECK(c.hacer("turno_repetir", {{"puesto", "Consultorio 1"}}, a(23, 9, 5)) && c.datos["turno"]["llamadoMs"].get<int64_t>() > antes && c.turno(m) == "A 2@Consultorio 1", "repetir vuelve a sonar");
    CHECK(!c.hacer("turno_repetir", json::object(), a(23, 9, 5)), "con dos lugares que llamaron hay que decir cuál");
    CHECK(c.vista(m)["turno"]["ultimos"].size() == 2, "«otra vez» no repite el número en la lista de antes");
    CHECK(c.hacer("turno_anterior", {{"puesto", "Consultorio 1"}}, a(23, 9, 6)) && c.turno(m) == "B 1@Laboratorio", "anterior");
    CHECK(c.datos["turno"]["llamadoMs"] == a(23, 9, 0, 400).ahoraMs, "deshacer no vuelve a anunciar al que queda");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 7)) && c.turno(m) == "A 2@Consultorio 1", "y el que se deshizo se vuelve a llamar");
    CHECK(c.hacer("turno_poner", {{"numero", "A 45"}, {"puesto", "Consultorio 1"}, {"seguir", true}}, a(23, 9, 8)) && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 9)) &&
              c.turno(m) == "A 46@Consultorio 1",
          "sigue desde el que se puso, si se pide");
    CHECK(c.hacer("turno_poner", {{"numero", "A 41"}, {"puesto", "Consultorio 1"}}, a(23, 9, 10)) && c.turno(m) == "A 41@Consultorio 1" && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 11)) &&
              c.turno(m) == "A 47@Consultorio 1",
          "llamar a uno que se había salteado no atrasa la cola");
    c.hacer("turno_poner", {{"numero", "A 40"}, {"puesto", "Consultorio 1"}}, a(23, 9, 12));
    CHECK(c.hacer("turno_anterior", {{"puesto", "Consultorio 1"}}, a(23, 9, 13)) && c.datos["turno"]["cuentas"]["A"] == 47, "y sacarlo tampoco");
    CHECK(c.hacer("turno_poner", {{"numero", "A 470"}, {"puesto", "Consultorio 1"}}, a(23, 9, 14)) && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 15)) &&
              c.turno(m) == "A 48@Consultorio 1",
          "un número mal escrito (470 por 47) no corre la cola");
    for (const char* n : {"Juan Pérez", "Juan 3", "", "12345"}) CHECK(!c.hacer("turno_poner", {{"numero", n}}, m), "un nombre no va a la pantalla");
    CHECK(c.hacer("turno_poner", {{"numero", 50}, {"puesto", "Laboratorio"}}, m) && c.turno(m) == "50@Laboratorio", "dicho como número");
    CHECK(c.turno(a(24, 8, 0)).empty() && c.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(24, 8, 0)) && c.turno(a(24, 8, 0)) == "A 1@Consultorio 1" &&
              c.vista(a(24, 8, 0))["turno"]["ultimos"].empty(),
          "al otro día empieza de cero");
    CHECK(c.hacer("turno_siguiente", {{"puesto", "Laboratorio"}}, a(25, 23, 58)) && c.hacer("turno_siguiente", {{"puesto", "Laboratorio"}}, a(26, 0, 5)) && c.turno(a(26, 0, 5)) == "B 2@Laboratorio", "la medianoche no corta la cola");
    Local r;
    CHECK(r.hacer("ajustes", {{"turnosHasta", 99}}, m) && r.hacer("turno_poner", {{"numero", "7"}}, m) && r.turno(m) == "07@", "un rollo de papel, con dos cifras");
    CHECK(r.hacer("turno_poner", {{"numero", "98"}, {"seguir", true}}, m) && r.hacer("turno_siguiente", json::object(), a(23, 9, 1)) && r.turno(m) == "99@" && r.hacer("turno_siguiente", json::object(), a(23, 9, 2)) && r.turno(m) == "00@" &&
              r.hacer("turno_siguiente", json::object(), a(23, 9, 3)) && r.turno(m) == "01@",
          "después del 99 vienen el 00 y el 01");
    CHECK(r.hacer("turno_poner", {{"numero", "98"}}, a(23, 9, 4)) && r.hacer("turno_siguiente", json::object(), a(23, 9, 5)) && r.turno(m) == "02@", "el 98 que vuelve después del 01 no salta la cola");
    CHECK(!r.hacer("turno_poner", {{"numero", "450"}}, a(23, 9, 6)), "con el rollo de 99 no se llama el 450");
    CHECK(r.hacer("turnos_reiniciar", json::object(), m) && r.hacer("turno_poner", {{"numero", "99"}}, a(23, 9, 7)) && r.hacer("turno_siguiente", json::object(), a(23, 9, 8)) && r.turno(m) == "00@" &&
              r.hacer("turno_anterior", json::object(), a(23, 9, 9)) && r.hacer("turno_siguiente", json::object(), a(23, 9, 10)) && r.turno(m) == "00@",
          "deshacer el 00 deja la cuenta como estaba: el próximo es el 00");
    // Dos consultorios intercalados: cada uno repite y deshace lo suyo.
    Local s;
    s.hacer("puesto", {{"nombre", "Consultorio 1"}, {"serie", "A"}}, m);
    s.hacer("puesto", {{"nombre", "Consultorio 2"}, {"serie", "B"}}, m);
    for (int n = 0; n < 5; ++n) s.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, n));
    s.hacer("turno_siguiente", {{"puesto", "Consultorio 2"}}, a(23, 9, 10));
    s.hacer("turno_siguiente", {{"puesto", "Consultorio 2"}}, a(23, 9, 11));
    s.hacer("turno_siguiente", {{"puesto", "Consultorio 2"}}, a(23, 9, 12));
    CHECK(s.turno(m) == "B 3@Consultorio 2" && s.vista(m)["turno"]["porPuesto"]["Consultorio 1"] == "A 5", "el último de cada puesto");
    CHECK(s.hacer("turno_repetir", {{"puesto", "Consultorio 1"}}, a(23, 9, 13)) && s.turno(m) == "A 5@Consultorio 1", "Consultorio 1 repite el suyo, no el del otro");
    CHECK(s.hacer("turno_anterior", {{"puesto", "Consultorio 1"}}, a(23, 9, 14)) && s.turno(m) == "B 3@Consultorio 2" && s.datos["turno"]["cuentas"]["A"] == 4 &&
              s.datos["turno"]["cuentas"]["B"] == 3,
          "y deshace el suyo: la cuenta de B no se toca");
    CHECK(s.hacer("turno_siguiente", {{"puesto", "Consultorio 2"}}, a(23, 9, 15)) && s.turno(m) == "B 4@Consultorio 2", "el próximo de Consultorio 2 no repite el 3");
    CHECK(s.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 16)) && s.turno(m) == "A 5@Consultorio 1", "y Consultorio 1 vuelve a llamar al que deshizo");
    CHECK(s.hacer("turno_siguiente", {{"puesto", "Consultorio 1"}}, a(23, 9, 17, 0)) && s.hacer("turno_siguiente", {{"puesto", "Consultorio 2"}}, a(23, 9, 17, 0)) &&
              s.vista(m)["turno"]["ultimos"][0]["llamadoMs"].get<int64_t>() < s.vista(m)["turno"]["llamadoMs"].get<int64_t>(),
          "dos llamados en el mismo instante quedan uno detrás del otro, con su instante");
}

void pantallas() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    CHECK(c.vista(m)["privado"]["faltan"].size() == 1, "un producto sin precio");
    CHECK(c.hacer("pantalla", {{"nombre", "Mostrador"}, {"listas", {"Desayuno"}}}, m), "una tele");
    CHECK(c.vista(m)["privado"]["faltan"].size() == 2, "Bebidas no está en ninguna tele");
    CHECK(!c.hacer("pantalla", {{"nombre", "mostradór"}}, m), "dos teles no se llaman igual");
    CHECK(c.hacer("pantalla", {{"id", "Mostrador"}, {"nombre", "Mostrador"}, {"letra", "columnas"}, {"turno", true}}, m) && !c.hacer("pantalla", {{"id", "Mostrador"}, {"letra", "enorme"}}, m), "ella misma sí, y su letra");
    CHECK(c.hacer("pantalla", {{"id", "Mostrador"}, {"muestra", "vivo"}, {"vivo", "https://youtu.be/abcdefghijk"}, {"vivoHastaHora", "20"}}, m) && c.datos["pantallas"][0]["vivoHastaMs"] == a(23, 20, 0).ahoraMs, "un partido hasta las 20");
    CHECK(c.hacer("sonido_probar", {{"id", "Mostrador"}}, m) && c.datos["pantallas"][0]["pruebaMs"] == m.ahoraMs && c.turno(m).empty(), "probar el sonido no llama a nadie");
    CHECK(c.hacer("pantalla", {{"id", "Mostrador"}, {"muestra", "listas"}}, m), "de vuelta los precios");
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
    CHECK(r.size() == 2 && r[0]["grafico"] == "menu" && r[0]["valores"]["titulo"] == "Desayuno", "el gráfico del menú, con la lista de ahora");
    CHECK(!r[0]["valores"].contains("bajada") && r[0]["deEjemplo"]["bajada"] == "", "el «‹Horario›» de la plantilla se va, lo escrito a mano queda");
    CHECK(r[1]["grafico"] == "avisos" && r[1]["valores"].empty() && r[1]["deEjemplo"]["renglones"] == "" && r[1]["deEjemplo"]["bajada"] == "", "sin avisos, los de ejemplo no quedan a la vista");
    CHECK(v.hacer("aviso", {{"texto", "Hoy cerramos a las 18"}}, m), "un aviso");
    CHECK(buscar("cartelera")->rotulos(v.vista(m))[1]["valores"]["renglones"] == "Hoy cerramos a las 18", "y sale en su gráfico");
    Local n;
    CHECK(buscar("cartelera")->rotulos(n.vista(m)).empty(), "sin nada cargado, la plantilla queda como vino");
    CHECK(n.hacer("lista", {{"titulo", "Almuerzo"}, {"horario", {{"desde", "12:00"}, {"hasta", "16:00"}}}}, m) &&
              n.hacer("item", {{"lista", n.datos["listas"][0]["id"]}, {"nombre", "Milanesa"}, {"precio", "8000"}}, m),
          "una lista con horario");
    const json fuera = buscar("cartelera")->rotulos(n.vista(a(23, 21, 15)))[0], dentro = buscar("cartelera")->rotulos(n.vista(a(23, 13, 0)))[0];
    CHECK(fuera["grafico"] == "menu" && fuera["valores"].empty() && fuera["deEjemplo"]["renglones"] == "Cerrado" &&
              fuera["deEjemplo"]["bajada"] == "",
          "fuera de hora no quedan los textos de ejemplo ni los precios de antes");
    CHECK(dentro["valores"]["titulo"] == "Almuerzo" && dentro["deEjemplo"]["bajada"] == "12:00 – 16:00", "y a su hora vuelve la lista");
    CHECK(v.hacer("horario", {{"escena", "Menú"}, {"desde", "08:00"}, {"hasta", "12:00"}}, m) && v.hacer("horario", {{"escena", "Cierre"}, {"desde", "22:00"}, {"hasta", "07:00"}}, m), "escenas por horario");
    CHECK(escenaProgramada(v.datos, a(23, 9, 0)) == "Menú" && escenaProgramada(v.datos, a(24, 6, 59)) == "Cierre" && escenaProgramada(v.datos, a(23, 13, 0)).empty(), "la escena que toca");
    CHECK(!v.hacer("horario", {{"escena", "Menú"}, {"desde", "25:00"}, {"hasta", "12:00"}}, m), "una hora que no existe");
}

void cuidado() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    const auto privado = [&] { return c.vista(m)["privado"]; };
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "9000"}}, m) && c.precio("Medialuna", m) == "$ 900", "un cero de más no sale");
    CHECK(privado()["dudas"].size() == 1 && privado()["dudas"][0]["antes"] == "$ 900" && privado()["dudas"][0]["ahora"] == "$ 9.000", "se pregunta, con el antes y el después");
    CHECK(c.hacer("duda_no", {{"id", "Medialuna"}}, m) && privado()["dudas"].empty() && c.precio("Medialuna", m) == "$ 900", "no");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "90"}}, m) && c.hacer("duda_si", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", m) == "$ 90", "sí");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "900"}, {"dia", "24/12"}, {"hora", "8"}}, m) && privado()["proximos"].empty() && c.hacer("duda_si", {{"id", "Medialuna"}}, m) &&
              c.precio("Medialuna", a(24, 8, 0)) == "$ 900" && c.precio("Medialuna", m) == "$ 90",
          "uno programado se pregunta igual, y sale a su hora");
    CHECK(c.hacer("precio_cancelar", {{"id", "Medialuna"}}, m) && c.precio("Medialuna", a(24, 8, 0)) == "$ 90" && !c.hacer("precio_cancelar", {{"id", "Medialuna"}}, m), "y se puede sacar");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "900"}, {"seguro", true}}, m) && c.precio("Medialuna", m) == "$ 900", "ya confirmado");
    c.hacer("precio", {{"id", "Agua"}, {"precio", "$1"}}, m);
    CHECK(c.hacer("quitar", {{"id", c.datos["listas"][1]["items"][0]["id"]}}, m) && privado()["dudas"].empty(), "si el producto se va, la pregunta también");
    CHECK(c.hacer("ajustar", {{"monto", 100}}, m) && c.precio("Medialuna", m) == "$ 1.000" && c.precio("Tostado", m) == "$ 6.050" && !c.hacer("ajustar", {{"monto", -2000}}, m), "cien pesos más a todo");
}

void volver() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    const auto que = [&] { return c.vista(m)["privado"]["volver"].get<std::string>(); };
    c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.100"}}, m);
    CHECK(que() == "Medialuna, $ 1.100", "dice qué se deshace");
    c.hacer("agotado", {{"id", "Tostado"}}, m);
    c.hacer("turno_siguiente", json::object(), m);
    c.hacer("quitar", {{"id", c.datos["listas"][1]["items"][0]["id"]}}, m);
    CHECK(que() == "quitar «Agua»" && c.hacer("volver", json::object(), m) && c.precio("Agua", m) == "$1.800" && c.turno(m) == "1@", "vuelve el producto y el turno sigue");
    CHECK(c.hacer("volver", json::object(), m) && c.precio("Tostado", m) == "$ 5.950" && c.hacer("volver", json::object(), m) && c.precio("Medialuna", m) == "$ 900", "uno por uno");
    CHECK(c.hacer("volver", json::object(), m) && c.datos["listas"].empty() && que().empty() && !c.hacer("volver", json::object(), m), "hasta el principio");
    CHECK(c.turno(m) == "1@", "los turnos nunca");
}

json fila(const char* lista, const char* producto, const char* precio, bool agotado = false) {
    return {{"lista", lista}, {"producto", producto}, {"detalle", ""}, {"precio", precio}, {"agotado", agotado}};
}

void lugar() {
    Local c = cafe();
    const Momento m = a(23, 9, 0);
    const auto id = [&] { return c.vista(m)["lugar"].get<std::string>(); };
    CHECK(id().empty() && c.hacer("lugar", {{"nombre", "Café"}}, m) && !id().empty(), "cada lugar tiene el suyo");
    const std::string era = id();
    CHECK(c.hacer("lugar", {{"nombre", "Café Centro"}, {"otros", {"Clínica"}}}, a(23, 9, 1)) && id() == era, "con otro nombre es el mismo");
    CHECK(c.hacer("lugar", {{"nombre", "Café Norte"}, {"otros", {"Café Centro"}}}, a(23, 9, 2)) && id() != era, "una copia es otro");
    // «volver» con la marca: deshace ese cambio o ninguno.
    const auto ms = [&] { return c.vista(m)["privado"]["volverMs"].get<std::int64_t>(); };
    CHECK(c.hacer("aviso", {{"texto", "Uno"}}, m), "un cambio");
    const std::int64_t uno = ms();
    CHECK(c.hacer("aviso", {{"texto", "Dos"}}, m) && ms() > uno && !c.hacer("volver", {{"ms", uno}, {"que", "Uno"}}, m), "no se lleva el de otra persona");
    CHECK(c.hacer("volver", {{"ms", ms()}}, m) && ms() == uno, "y el propio sí");
}

void planilla() {
    Local c = cafe();
    const auto m = a(23, 9, 0);
    const auto p = [&](const Momento& x) { return c.vista(x)["privado"]["planilla"]; };
    const auto leer = [&](const json& filas, const Momento& x) { return c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", filas}, {"sinTomar", {"Promo rara"}}}, x); };
    CHECK(leer({fila("", "Medialuna", "1000"), fila("Desayuno", "Budín", "2600"), fila("Bebidas", "Agua", "1800")}, m), "la primera lectura");
    CHECK(c.precio("Medialuna", m) == "$ 900" && c.precio("Budín", m) == "no está" && p(m)["porTomar"] == true && p(m)["distintos"].size() == 1 && p(m)["nuevos"] == 1 && p(m)["sinTomar"].size() == 1, "dice qué cambiaría y espera un sí");
    CHECK(p(m)["distintos"][0]["aca"] == "$ 900" && p(m)["distintos"][0]["planilla"] == "$ 1.000", "con la forma de los precios de acá");
    CHECK(c.hacer("planilla_tomar", json::object(), m) && c.precio("Medialuna", m) == "$ 1.000" && c.precio("Budín", m) == "$ 2.600" && p(m)["distintos"].empty() && p(m)["porTomar"] == false, "el sí");
    CHECK(c.vista(m)["listas"].size() == 2 && c.datos["listas"][0]["items"].size() == 5, "una sola Medialuna, aunque la planilla no diga la lista");
    CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.050"}}, m) && leer({fila("", "Medialuna", "1000"), fila("Desayuno", "Budín", "2800"), fila("Bebidas", "Agua", "1800")}, a(23, 9, 5)), "la segunda");
    CHECK(c.precio("Medialuna", m) == "$ 1.050" && c.precio("Budín", m) == "$ 2.800" && p(m)["distintos"].size() == 1, "solo cambia lo que se tocó allá, y se dice lo que quedó distinto");
    CHECK(c.vista(m)["privado"]["volver"] == "Medialuna, $ 1.050", "lo que llega de la planilla no se deshace por accidente");
    CHECK(leer({fila("", "Medialuna", "1000"), fila("Desayuno", "Budín", "28000"), fila("Bebidas", "Agua", "", true)}, a(23, 9, 10)) && c.precio("Budín", m) == "$ 2.800" && c.vista(m)["privado"]["dudas"][0]["de"] == "planilla" &&
              c.precio("Agua", a(28, 9, 0)) == "agotado",
          "un cero de más espera un sí; un agotado queda");
    CHECK(leer({fila("", "Medialuna", "1000"), fila("Bebidas", "Agua", "1900")}, a(23, 9, 15)) && c.precio("Agua", m) == "$1.900" && p(m)["sacados"][0] == "Budín" && c.precio("Budín", m) == "$ 2.800", "lo que se sacó allá se avisa");
    CHECK(c.hacer("planilla", {{"de", "h1"}, {"estado", "error"}, {"detalle", "sin internet"}, {"avisar", true}}, a(23, 10, 0)) && p(m)["avisar"] == true && p(m)["desdeMs"] == a(23, 10, 0).ahoraMs && p(m)["leidaMs"] == a(23, 9, 15).ahoraMs,
          "si no se lee, se sabe desde cuándo");
    CHECK(c.hacer("planilla_tomar", json::object(), m) && c.precio("Budín", m) == "no está" && c.precio("Medialuna", m) == "$ 1.000", "todo como en la planilla");
    CHECK(c.hacer("volver", json::object(), m) && c.precio("Budín", m) == "$ 2.800" && c.precio("Medialuna", m) == "$ 1.050", "y eso sí se deshace");
    CHECK(c.hacer("planilla", {{"estado", "apagado"}}, m) && p(m).is_null(), "sin planilla");
    Local n;
    CHECK(n.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("Kiosco", "Alfajor", "$ 900")}}}, m) && n.precio("Alfajor", m) == "no está" &&
              n.vista(m)["privado"]["planilla"]["porTomar"] == true && n.hacer("planilla_tomar", json::object(), m) && n.precio("Alfajor", m) == "$ 900",
          "un lugar vacío tampoco la toma sin un sí: puede ser la planilla de otro lugar");
    Local g = cafe();
    CHECK(g.hacer("importar", {{"texto", "MEDIALUNA 1.000"}}, m) && g.datos["listas"].size() == 2 && g.precio("Medialuna", m) == "$ 1.000", "pegado sin título, es la misma Medialuna");
}

void teles() {
    Local c = cafe();
    c.hacer("pantalla", {{"nombre", "Mostrador"}}, a(23, 9, 0));
    const std::string t = c.datos["pantallas"][0]["id"];
    const auto estado = [&](const Momento& x) { return c.vista(x)["privado"]["teles"][t]; };
    const auto ven = [&](const json& s, const Momento& x, const Momento& abrio) { c.hacer("teles", {{"superficies", s}, {"abrioMs", abrio.ahoraMs}}, x); };
    const json una{{{"que", "Mostrador · " + t + " · ok"}, {"ip", "10.0.0.8"}}};
    const auto ayer = a(23, 8, 0);
    CHECK(estado(a(23, 9, 0))["estado"] == "falta", "nunca se puso");
    ven({{{"que", "Mostrador · " + t + " · prueba"}, {"ip", "10.0.0.2"}}}, a(23, 9, 0), ayer);
    CHECK(estado(a(23, 9, 0))["estado"] == "falta", "mirarla en la computadora no cuenta");
    ven({{{"que", "Mostrador · " + t + " · ok"}, {"ip", "10.0.0.66"}, {"conocida", false}}}, a(23, 9, 0), ayer);
    CHECK(estado(a(23, 9, 0))["estado"] == "falta", "una que no dijo la clave del evento no se hace pasar por la tele");
    ven(una, a(23, 9, 1), ayer);
    CHECK(estado(a(23, 9, 1))["estado"] == "anda" && estado(a(23, 9, 1))["desde"][0] == "10.0.0.8" && estado(a(23, 9, 1))["sonido"] == "ok", "anda, y desde dónde");
    ven({{{"que", "Mostrador · " + t + " · sin voz, suelta"}, {"ip", "10.0.0.8"}}}, a(23, 9, 2), ayer);
    CHECK(estado(a(23, 9, 2))["suelta"] == true && estado(a(23, 9, 2))["sonido"] == "sin voz", "con la dirección de antes: no dice de qué lugar es");
    ven(una, a(23, 9, 3), ayer);
    CHECK(estado(a(23, 9, 3))["suelta"] == false, "y con la nueva, sí");
    ven(json::array(), a(23, 20, 14), ayer);
    CHECK(estado(a(23, 20, 14))["estado"] == "espera", "unos segundos de más no son un corte");
    ven(json::array(), a(23, 20, 15), ayer);
    CHECK(estado(a(23, 20, 15))["estado"] == "caida" && estado(a(23, 20, 15))["vistaMs"] == a(23, 20, 14).ahoraMs, "se cortó a las 20:14");
    ven(una, a(23, 20, 20), ayer);
    // Se corta la luz: el programa no llega a contar nada, y abre al otro día.
    ven(json::array(), a(24, 8, 0, 1000), a(24, 8, 0));
    ven(json::array(), a(24, 8, 1), a(24, 8, 0));
    CHECK(estado(a(24, 8, 1))["estado"] == "espera", "recién abierto, se la espera");
    ven(json::array(), a(24, 8, 4), a(24, 8, 0));
    CHECK(estado(a(24, 8, 4))["estado"] == "caida" && estado(a(24, 8, 4))["vistaMs"] == a(23, 20, 20).ahoraMs, "no volvió desde ayer a las 20:20");
    CHECK(c.vista(a(24, 8, 4))["local"]["teles"][0]["estado"] == "caida", "y lo sabe quien mira este local desde otro");
    CHECK(c.hacer("locales", {{"lista", {{{"nombre", "Centro"}, {"contesta", true}, {"local", {{"dudas", 1}}}}, "roto"}}}, a(24, 8, 4)) && c.vista(a(24, 8, 4))["privado"]["locales"].size() == 1, "los otros locales");
    c.hacer("quitar", {{"id", t}}, a(24, 9, 0));
    ven(json::array(), a(24, 9, 0), ayer);
    CHECK(c.datos["teles"].empty(), "una tele quitada no se espera");
}

void fechas() {
    Local c = cafe();
    const auto m = a(23, 9, 0); // miércoles
    const auto desde = [&](const char* dia, const char* hora) {
        json q{{"id", "Medialuna"}, {"precio", "$ 1.000"}};
        if (*dia != 0) q["dia"] = dia;
        if (*hora != 0) q["hora"] = hora;
        return c.hacer("precio", q, m) ? c.datos["listas"][0]["items"][1]["proximo"]["desdeMs"].get<int64_t>() : -1;
    };
    CHECK(desde("24/12", "") == a(24, 0, 0).ahoraMs && desde("mañana", "8") == a(24, 8, 0).ahoraMs && desde("Mañana", "8.30") == a(24, 8, 30).ahoraMs, "24/12, mañana, 8 y 8.30");
    CHECK(desde("viernes", "20 hs") == a(25, 20, 0).ahoraMs && desde("hoy", "8 p.m.") == a(23, 20, 0).ahoraMs && desde("28-12-26", "12h15") == a(28, 12, 15).ahoraMs && desde("", "21:00") == a(23, 21, 0).ahoraMs, "un día de la semana, y la noche");
    CHECK(desde("miércoles", "") == a(30, 0, 0).ahoraMs && desde("1/1", "") == a(32, 0, 0).ahoraMs, "el miércoles que viene, y el primero de enero que viene");
    CHECK(desde("31/2", "") == -1 && c.error.find("31/2") != std::string::npos, "un día que no existe, dicho");
    CHECK(desde("mañana", "25") == -1 && c.error.find("hora") != std::string::npos && desde("hoy", "8") == -1 && c.error.find("pasaron") != std::string::npos, "cuál de los dos está mal");
    CHECK(c.hacer("lista", {{"titulo", "Verano"}, {"desdeDia", "26/12"}, {"hastaDia", "28/12"}}, m) && c.hacer("item", {{"lista", "Verano"}, {"nombre", "Licuado"}, {"precio", "$ 2.000"}}, m), "una carta de temporada");
    const auto va = [&](const Momento& x) { return c.vista(x)["privado"]["ahora"].dump().find(c.datos["listas"][2]["id"].get<std::string>()) != std::string::npos; };
    CHECK(!va(a(25, 23, 59)) && va(a(26, 0, 0)) && va(a(28, 23, 59)) && !va(a(29, 0, 0)), "desde el 26 y hasta el 28 inclusive");
    CHECK(c.vista(m)["listas"].size() == 2 && c.vista(m)["privado"]["guardadas"].size() == 1, "lo que todavía no empezó no se publica");
    CHECK(c.hacer("aviso", {{"texto", "Año nuevo cerrado"}, {"desdeDia", "31/12"}}, m) && c.vista(m)["avisos"].empty() && c.vista(m)["privado"]["avisos"].size() == 1, "un aviso tampoco");
    CHECK(!c.hacer("lista", {{"id", "Verano"}, {"hastaDia", "24/12"}}, m) && c.hacer("lista", {{"id", "Verano"}, {"desdeDia", ""}, {"hastaDia", ""}}, m) && va(m), "termina después de empezar; sin fechas, siempre");
}

} // namespace


/// Lo que encontró la revisión adversarial (diciembre de 2026): cada caso, como se reprodujo.
void revision() {
    const auto m = a(23, 9, 0);
    {   // 5. Una celda vacía en la planilla no borra el producto.
        Local c = cafe();
        const auto leer = [&](const json& filas, const json& sin, const Momento& x) {
            return c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", filas}, {"sinTomar", sin}}, x);
        };
        const json todas = {fila("", "Café con leche", "3200"), fila("", "Medialuna", "900"), fila("", "Tostado", "5950"), fila("", "Agua", "1800"), fila("", "Tarta", "7900")};
        CHECK(leer(todas, json::array(), m) && c.hacer("planilla_tomar", json::object(), m) && c.precio("Tarta", m) == "$ 7.900", "planilla tomada, con Tarta");
        CHECK(leer({todas[0], todas[1], todas[2], todas[3]}, {"Tarta"}, a(23, 9, 2)) && c.vista(m)["privado"]["planilla"]["sacados"].empty(), "Tarta sin precio no figura como sacada");
        CHECK(c.hacer("planilla_tomar", json::object(), a(23, 9, 3)) && c.precio("Tarta", m) == "$ 7.900", "y tomar todo no la borra");
        // Una fórmula rota en toda la columna: casi todo sale de la planilla.
        CHECK(leer(json::array({todas[4]}), json::array(), a(23, 9, 4)), "la fórmula rota");
        CHECK(c.vista(m)["privado"]["planilla"]["sacados"].size() == 4, "cuatro se sacarían");
        CHECK(c.hacer("planilla_tomar", json::object(), a(23, 9, 5)) && c.precio("Medialuna", m) == "$ 900" && c.vista(m)["privado"]["planilla"]["sacados"].size() == 4,
              "con más de tres, tomar todo cambia los precios y no saca a nadie sin nombrarlos");
        CHECK(c.hacer("planilla_tomar", {{"sacar", true}}, a(23, 9, 6)) && c.precio("Medialuna", m) == "no está", "con el sí aparte, se van");
    }
    {   // 6. Un cambio de precio no borra el programado.
        Local c = cafe();
        CHECK(c.hacer("precio", {{"id", "Café con leche"}, {"precio", "$ 3.500"}, {"dia", "24/12"}, {"hora", "8"}}, m), "café a $ 3.500 mañana a las 8");
        CHECK(c.hacer("precio", {{"id", "Café con leche"}, {"precio", "$ 3.150"}}, m) && c.precio("Café con leche", m) == "$ 3.150", "hoy se corrige");
        CHECK(c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("", "Café con leche", "3100")}}}, m) && c.hacer("planilla_tomar", json::object(), m), "entra la planilla");
        CHECK(c.hacer("ajustar", {{"porcentaje", 5}, {"probar", true}}, m) && c.datos["prueba"]["programados"].size() == 1 && c.datos["prueba"]["programados"][0]["queda"] == true,
              "antes de cambiar todos, se nombra el que tiene uno programado");
        CHECK(c.hacer("ajustar_confirmar", json::object(), m) && c.precio("Café con leche", a(24, 8, 0)) == "$ 3.500", "y mañana a las 8 cambia igual");
        CHECK(c.hacer("ajustar", {{"porcentaje", 5}, {"probar", true}}, m) && c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("", "Café con leche", "3300")}}}, a(23, 9, 1)) &&
                  !c.hacer("ajustar_confirmar", json::object(), a(23, 9, 2)),
              "si entra la planilla entre probar y confirmar, se prueba de nuevo");
    }
    {   // 8. Deshacer busca por id y no escribe encima de otro cambio.
        Local c = cafe();
        CHECK(c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("", "Medialuna", "900")}}}, m) && c.hacer("planilla_tomar", json::object(), m), "con planilla");
        c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.100"}}, m);
        CHECK(c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("", "Medialuna", "1200")}}}, a(23, 9, 1)) && c.precio("Medialuna", m) == "$ 1.200", "la planilla la cambia");
        CHECK(!c.hacer("volver", json::object(), m) && c.error.find("después cambió otra cosa") != std::string::npos && c.precio("Medialuna", m) == "$ 1.200",
              "deshacer el de la persona no la vuelve a $ 900");
        Local e = cafe();
        e.hacer("precio", {{"id", "Tostado"}, {"precio", "$ 6.000"}}, m);
        e.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("Desayuno", "Budín", "2600")}}}, m);
        e.hacer("planilla_tomar", json::object(), m);
        e.hacer("volver", json::object(), m); // deshace la planilla: se va el budín
        e.hacer("quitar", {{"id", e.datos["listas"][0]["items"][0]["id"]}}, m); // el café: todos suben un lugar
        e.hacer("volver", json::object(), m);
        CHECK(e.hacer("volver", json::object(), m) && e.precio("Tostado", m) == "$ 5.950" && e.precio("Medialuna", m) == "$ 900" && e.precio("Café con leche", m) == "$ 3.200",
              "con los productos corridos de lugar, vuelve el que era");
        CHECK(e.datos["listas"][0]["items"][0]["nombre"] == "Café con leche", "y cada uno en su lugar");
    }
    {   // 9. Quitar la única lista de una tele no la pone a mostrar todas.
        Local c = cafe();
        c.hacer("pantalla", {{"nombre", "Barra"}, {"listas", {"Bebidas"}}}, m);
        c.hacer("pantalla", {{"nombre", "Mostrador"}, {"listas", {"Desayuno"}}}, m);
        CHECK(c.hacer("quitar", {{"id", "l2"}}, m) && c.datos["pantallas"][0]["ninguna"] == true && c.vista(m)["privado"]["faltan"].dump().find("Barra") != std::string::npos,
              "la barra queda sin lista, y se dice");
        CHECK(c.hacer("volver", json::object(), m) && c.datos["pantallas"][0]["listas"].size() == 1 && c.datos["pantallas"][0].value("ninguna", false) == false, "deshacer la devuelve");
        CHECK(c.hacer("quitar", {{"id", "l2"}}, m) && c.hacer("pantalla", {{"id", "Barra"}, {"listas", json::array()}}, m) && c.datos["pantallas"][0]["ninguna"] == false, "elegir «todas» es otra cosa");
    }
    {   // 16. Un producto en dos listas cambia en las dos.
        Local c;
        c.hacer("importar", {{"texto", "# Almuerzo\nAgua $ 1.800\nMilanesa $ 9.000\n# Bebidas\nAgua $ 1.800\nSoda $ 1.500"}}, m);
        CHECK(c.hacer("importar", {{"texto", "Agua 2000"}}, m) && c.datos["listas"].size() == 2, "no aparece una lista «Carta»");
        CHECK(c.datos["listas"][0]["items"][0]["precio"] == "$ 2.000" && c.datos["listas"][1]["items"][0]["precio"] == "$ 2.000", "cambia en las dos");
        CHECK(c.hacer("planilla", {{"de", "h1"}, {"estado", "bien"}, {"filas", {fila("", "Agua", "2100", false)}}}, m) && c.hacer("planilla_tomar", json::object(), m) &&
                  c.datos["listas"][0]["items"][0]["precio"] == "$ 2.100" && c.datos["listas"][1]["items"][0]["precio"] == "$ 2.100",
              "lo mismo desde la planilla");
    }
    {   // 17. Un id no se repite.
        Local c = cafe();
        c.hacer("pantalla", {{"nombre", "Mostrador"}}, m);
        c.hacer("pantalla", {{"nombre", "Vidriera"}}, m);
        CHECK(c.datos["pantallas"][1]["id"] == "p2" && c.hacer("quitar", {{"id", "p2"}}, m) && c.hacer("pantalla", {{"nombre", "Consultorio"}}, m) && c.datos["pantallas"][1]["id"] == "p3",
              "la tele nueva no toma el id de la quitada");
        const std::string ultimo = c.datos["listas"][1]["items"].back()["id"];
        CHECK(c.hacer("quitar", {{"id", ultimo}}, m) && c.hacer("item", {{"lista", "Bebidas"}, {"nombre", "Soda"}}, m) && c.datos["listas"][1]["items"].back()["id"] != ultimo, "ni un producto");
    }
    {   // 15. «Al terminar el día» es el día del local.
        Local c;
        c.hacer("ajustes", {{"diaEmpieza", "05:00"}}, m);
        CHECK(c.hacer("aviso", {{"texto", "Hoy sin tarjeta"}, {"finDelDia", true}}, a(23, 21, 0)) && c.datos["avisos"][0]["hastaMs"] == a(24, 5, 0).ahoraMs, "puesto a las 21, hasta las 5");
        CHECK(c.hacer("aviso", {{"texto", "Sin hielo"}, {"finDelDia", true}}, a(24, 0, 30)) && c.datos["avisos"][1]["hastaMs"] == a(24, 5, 0).ahoraMs, "puesto a las 0:30, también");
        CHECK(!c.hacer("aviso", {{"id", "a1"}, {"texto", "Hoy sin tarjeta, perdón"}}, a(24, 6, 0)) && c.error.find("ya terminó") != std::string::npos, "corregir uno vencido dice qué pasa");
    }
    {   // 22. Una fecha que no existe, escrita como sea.
        Local c = cafe();
        CHECK(!c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1"}, {"dia", "2027-02-31"}}, m) && !c.hacer("aviso", {{"texto", "x"}, {"hastaDia", "2027-02-29"}}, m) &&
                  c.hacer("aviso", {{"texto", "x"}, {"hastaDia", "2028-02-29"}}, m),
              "el 31 de febrero no; el 29 de febrero, solo en un año bisiesto");
    }
    {   // 18. Un precio con los miles a la inglesa, de una planilla, toma la forma de los de acá.
        Local c = cafe();
        CHECK(c.hacer("importar", {{"texto", "Tostado | 6,200.00"}}, m) && c.precio("Tostado", m) == "$ 6.200", "«6,200.00» en una lista de «$ 5.950» es «$ 6.200»");
    }
    {   // 22. El teléfono saca productos y avisos, lo que dice su permiso; una lista, una tele o un puesto, no.
        Local c = cafe();
        c.hacer("pantalla", {{"nombre", "Mostrador"}}, m);
        Momento tel = m;
        tel.porTelefono = true;
        CHECK(!c.hacer("quitar", {{"id", "l1"}}, tel) && !c.hacer("quitar", {{"id", "p1"}}, tel) && c.hacer("quitar", {{"id", "i2"}}, tel), "desde el teléfono");
    }
    {   // 1. Una tele que abrió la página pero no la puede dibujar (un navegador viejo) no cuenta como que anda.
        Local c = cafe();
        c.hacer("pantalla", {{"nombre", "Mostrador"}}, m);
        const json mal{{{"que", "Mostrador · p1 · no dibuja"}, {"ip", "10.0.0.8"}}};
        c.hacer("teles", {{"superficies", {{{"que", "Mostrador · p1 · ok"}}}}, {"abrioMs", a(23, 8, 0).ahoraMs}}, m);
        c.hacer("teles", {{"superficies", mal}, {"abrioMs", a(23, 8, 0).ahoraMs}}, a(23, 9, 1));
        c.hacer("teles", {{"superficies", mal}, {"abrioMs", a(23, 8, 0).ahoraMs}}, a(23, 9, 2));
        CHECK(c.vista(m)["privado"]["teles"]["p1"]["estado"] == "caida", "«no dibuja» es una tele caída");
    }
    {   // 22. La hora de la computadora: solo si todas las teles que andan la ven corrida lo mismo.
        Local c = cafe();
        c.hacer("pantalla", {{"nombre", "Mostrador"}}, m);
        c.hacer("pantalla", {{"nombre", "Vidriera"}}, m);
        const json dos{{{"que", "Mostrador · p1 · ok, reloj -4500"}}, {{"que", "Vidriera · p2 · sin sonido, reloj -4497, suelta"}}};
        c.hacer("teles", {{"superficies", dos}}, m);
        const json v = c.vista(m)["privado"];
        CHECK(v["relojMin"] == -4499 && v["teles"]["p2"]["sonido"] == "sin sonido" && v["teles"]["p2"]["suelta"] == true, "computadora atrasada");
        c.hacer("teles", {{"superficies", {{{"que", "Mostrador · p1 · ok, reloj -4500"}}, {{"que", "Vidriera · p2 · ok"}}}}}, m);
        CHECK(c.vista(m)["privado"]["relojMin"] == 0, "una tele sola corrida no culpa a la computadora");
    }
    {   // 21. El día que cambia la hora (Madrid, último domingo de marzo y de octubre).
        const auto madrid = [](const std::string& dia, int hora, int minuto, int64_t largoDelDia) {
            Momento x;
            static constexpr int64_t cero = 1'900'000'000'000LL;
            const std::string siguiente = dia == "2027-03-28" ? "2027-03-29" : "2027-11-01";
            x.medianoche = [dia, siguiente, largoDelDia](const std::string& d) {
                if (d == dia) return cero;
                if (d < dia) return cero - DIA;
                return cero + largoDelDia + (d == siguiente ? 0 : DIA);
            };
            x.dia = dia;
            char h[8];
            std::snprintf(h, sizeof h, "%02d:%02d", hora, minuto);
            x.hora = h;
            x.ahoraMs = cero + (hora * 60 + minuto) * M + (hora >= 3 ? largoDelDia - DIA : 0);
            x.diaSemana = 7;
            return x;
        };
        for (const auto& [dia, largo] : {std::pair{std::string("2027-03-28"), DIA - 60 * M}, std::pair{std::string("2027-10-31"), DIA + 60 * M}}) {
            Local c = cafe();
            const Momento x = madrid(dia, 1, 0, largo);
            CHECK(c.hacer("precio", {{"id", "Medialuna"}, {"precio", "$ 1.000"}, {"hora", "8"}}, x), "programado para las 8");
            const int64_t ocho = c.datos["listas"][0]["items"][1]["proximo"]["desdeMs"];
            CHECK(ocho == madrid(dia, 8, 0, largo).ahoraMs, "a las 8 del reloj de ese día, no a las 7 ni a las 9");
            CHECK(c.hacer("agotado", {{"id", "Tostado"}}, madrid(dia, 10, 0, largo)) && c.datos["listas"][0]["items"][3]["agotadoHastaMs"] == 1'900'000'000'000LL + largo + 5 * 60 * M,
                  "lo agotado vuelve a las 5 del día siguiente");
        }
    }
}

int main() {
    precios();
    pegado();
    aumento();
    horarios();
    agotadosYAvisos();
    turnos();
    pantallas();
    cuidado();
    volver();
    lugar();
    planilla();
    teles();
    fechas();
    revision();
    std::printf(g_fallos == 0 ? "OK\n" : "%d fallos\n", g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
