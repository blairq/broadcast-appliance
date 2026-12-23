// SPDX-License-Identifier: GPL-2.0-or-later
// ============================================================================
// src/app/tests/test_oficio_nombres.cpp — los nombres de un acto
//
//   1. Leer una planilla: columnas, «Apellido, Nombre», «PÉREZ Juan», títulos de grupo.
//   2. Los avisos proponen y no tocan nada.
//   3. Volver a pegar conserva lo de quien ya estaba.
//   4. Llamar, faltar, llegar tarde, apretar de más.
//   5. El locutor lee lo mismo que se ve.
//   6. El minuto de cada uno, corregido contra el video publicado.
//   7. Lo público: nada sin permiso, y nunca que alguien faltó.
//   8. El ensayo no deja rastro.
// ============================================================================
#include <cstdio>
#include <string>

#include "oficio/Nombres.hpp"

using namespace ba::app::oficio::nombres;
using json = nlohmann::json;

namespace {

int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (false)

Resultado hacer(json& d, const std::string& accion, const json& a = json::object(), const Contexto& c = {}) {
    Resultado r = aplicar(d, accion, a, c);
    if (!r.error.empty()) std::printf("  (%s: %s)\n", accion.c_str(), r.error.c_str());
    return r;
}
std::string id(const json& d, const std::string& nombre) {
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (p["nombre"] == nombre) return p["id"];
    return {};
}
json quien(const json& d, const std::string& nombre) {
    const json v = vista(d);
    for (const json& g : v["grupos"])
        for (const json& p : g["personas"])
            if (p["nombre"] == nombre) return p;
    return nullptr;
}
bool avisa(const json& p, const std::string& tipo) {
    for (const json& a : p["avisos"])
        if (a["tipo"] == tipo) return true;
    return false;
}
std::string efecto(const Resultado& r, const std::string& que, const std::string& campo) {
    for (const json& e : r.efectos)
        if (e["que"] == que) return e[campo].get<std::string>();
    return {};
}
json tres() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "6.º A:\nAna Paz\nBruno Sosa\n6.º B:\nCarla Ruiz"}});
    return d;
}

void leer_planillas() {
    auto l = leer("Nº\tApellido\tNombre\tCurso\tDistinción\n1\tNúñez Paz\tJuan Martín\t6.º A\tAbanderado\n2\tO'Connor\tLucía\t6.º B\t");
    CHECK(l.size() == 2, "el encabezado no es una persona");
    CHECK(l[0].nombre == "Juan Martín Núñez Paz" && l[0].apellido == "Núñez Paz" && l[0].grupo == "6.º A" && l[0].mencion == "Abanderado", "cada columna en su lugar");
    CHECK(l[1].grupo == "6.º B" && l[1].mencion.empty(), "una celda vacía queda vacía");

    l = leer("1. Pérez, Ana\r\n2) DE LA FUENTE Juan\r\n\r\n- Luz MÁRQUEZ\r\n3 Eva Gil");
    CHECK(l.size() == 4, "un renglón vacío no es nadie");
    CHECK(l[0].nombre == "Ana Pérez" && l[0].apellido == "Pérez", "«Apellido, Nombre» se da vuelta");
    CHECK(l[1].nombre == "Juan DE LA FUENTE" && l[1].apellido == "DE LA FUENTE", "«APELLIDO Nombre» también");
    CHECK(l[2].nombre == "Luz MÁRQUEZ" && l[2].apellido == "MÁRQUEZ", "«Nombre APELLIDO» queda igual");
    CHECK(l[3].nombre == "Eva Gil" && l[3].apellido.empty(), "sin pistas no se inventa el apellido");

    l = leer("JUAN PEREZ LOPEZ");
    CHECK(l[0].nombre == "JUAN PEREZ LOPEZ" && l[0].apellido.empty(), "todo en mayúsculas no dice cuál es el apellido");
    l = leer("Jose\xCC\x81 \xC2\xA0 Pen\xCC\x83" "a");
    CHECK(l[0].nombre == "José Peña", "las tildes sueltas de una Mac se juntan");
    l = leer("nombre;mención\n\"Paz; Ana\";Escolta");
    CHECK(l.size() == 1 && l[0].mencion == "Escolta", "punto y coma, con comillas");
    CHECK(leer("  \n\t\n").empty(), "sin nada no hay nadie");
}

void los_avisos_proponen() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "Martin Gonzalez\nMARÍA DE LA PEÑA\nCher\nPÃ©rez Ana\nÁngel Gómez\nana paz\nAna Paz"}});
    CHECK(quien(d, "Martin Gonzalez")["avisos"][0]["propone"] == "Martín González", "propone las tildes");
    CHECK(quien(d, "MARÍA DE LA PEÑA")["avisos"][0]["propone"] == "María de la Peña", "propone las mayúsculas de siempre");
    CHECK(avisa(quien(d, "Cher"), "incompleto"), "un solo nombre");
    CHECK(avisa(quien(d, "PÃ©rez Ana"), "raro"), "letras rotas");
    CHECK(quien(d, "Ángel Gómez")["avisos"].empty(), "uno bien escrito no avisa");
    CHECK(avisa(quien(d, "Ana Paz"), "repetido"), "la misma persona dos veces");

    const std::string m = id(d, "Martin Gonzalez");
    hacer(d, "revisar", {{"id", m}});
    CHECK(quien(d, "Martin Gonzalez")["avisos"].empty(), "si la familia lo escribe sin tilde y alguien lo leyó, está bien");
    hacer(d, "aceptar", {{"id", m}});
    CHECK(id(d, "Martín González") == m, "aceptar pone la propuesta");
    CHECK(quien(d, "Martín González")["revisado"] == false, "y hay que volver a leerlo");
    CHECK(!aplicar(d, "aceptar", {{"id", id(d, "Ángel Gómez")}}, {}).error.empty(), "sin propuesta no hace nada");
}

void volver_a_pegar() {
    json d = tres();
    const std::string ana = id(d, "Ana Paz"), carla = id(d, "Carla Ruiz");
    hacer(d, "editar", {{"id", ana}, {"pronunciacion", "PAS"}});
    hacer(d, "editar", {{"id", carla}, {"nota", "sube por la rampa"}});
    hacer(d, "revisar");
    const json args = {{"texto", "6.º A:\nPaz, Ana\nCarla Ruíz\n6.º B:\nDana Gil"}};
    const json antes = d;
    const json c = hacer(d, "comparar", args).respuesta;
    CHECK(d == antes, "comparar no toca nada");
    CHECK(c["nuevos"] == json({"Dana Gil"}) && c["faltan"] == json({"Bruno Sosa"}), "dice quién entra y quién sale");
    CHECK(c["cambian"].size() == 1 && c["cambian"][0]["de"] == "Carla Ruiz", "y a quién le cambia la escritura");
    hacer(d, "pegar", args);
    CHECK(id(d, "Ana Paz") == ana && quien(d, "Ana Paz")["pronunciacion"] == "PAS" && quien(d, "Ana Paz")["revisado"] == true, "quien sigue igual conserva todo");
    CHECK(id(d, "Carla Ruíz") == carla && quien(d, "Carla Ruíz")["grupo"] == "6.º A" && quien(d, "Carla Ruíz")["nota"] == "sube por la rampa", "cambiar de curso no pierde la nota");
    CHECK(quien(d, "Carla Ruíz")["revisado"] == false, "otra tilde: hay que volver a leerla");

    hacer(d, "llamar", {{"id", id(d, "Dana Gil")}});
    hacer(d, "pegar", {{"texto", "6.º B:\nEva Luz"}});
    CHECK(!id(d, "Dana Gil").empty(), "a quien ya se nombró no lo borra una planilla");

    json u = vacio();
    hacer(u, "pegar", {{"texto", "Ana Paz\nBruno Sosa"}});
    hacer(u, "pegar", {{"texto", "Ana Paz\nBruno Sosa\nEva Luz"}});
    CHECK(u["grupos"].size() == 1 && vista(u)["total"] == 3, "sin grupos, la lista nueva reemplaza a la única que hay");
    hacer(u, "pegar", {{"texto", "Marta Ríos;Directora"}, {"clase", "autoridades"}});
    CHECK(u["grupos"][0]["clase"] == "autoridades" && vista(u)["total"] == 3, "las autoridades van aparte y primero");
}

void llamar_y_faltar() {
    json d = tres();
    Resultado r = hacer(d, "siguiente", {}, {1000, 0, 0});
    CHECK(efecto(r, "grafico", "fuente") == "Zócalo" && r.efectos[0]["valores"] == json({{"nombre", "Ana Paz"}, {"cargo", "6.º A"}}), "sin mención va el curso");
    r = hacer(d, "ausente");
    CHECK(efecto(r, "ocultar", "fuente") == "Zócalo", "si no sube, el nombre se va");
    CHECK(vista(d)["siguiente"]["nombre"] == "Bruno Sosa" && vista(d)["ausentes"] == 1, "y sigue el que seguía");
    hacer(d, "siguiente", {}, {2000, 0, 0});
    hacer(d, "llego", {{"id", id(d, "Ana Paz")}, {"cuando", "ahora"}});
    CHECK(vista(d)["siguiente"]["nombre"] == "Ana Paz", "llegó: va justo después");
    hacer(d, "siguiente", {}, {3000, 0, 0});
    hacer(d, "siguiente", {}, {4000, 0, 0});
    CHECK(vista(d)["actual"]["nombre"] == "Carla Ruiz" && vista(d)["van"] == 3, "la última");
    r = hacer(d, "anterior", {}, {5000, 0, 0});
    CHECK(efecto(r, "grafico", "grafico") == "zocalo" && vista(d)["actual"]["nombre"] == "Ana Paz", "apretó de más: vuelve al de antes");
    CHECK(quien(d, "Ana Paz")["llamadoMs"] == 3000, "con su minuto de verdad");
    CHECK(vista(d)["siguiente"]["nombre"] == "Carla Ruiz", "y el otro vuelve a esperar");
    hacer(d, "siguiente");
    r = hacer(d, "siguiente");
    CHECK(r.error.empty() && vista(d)["enPantalla"] == false, "después del último, el nombre se va");
    CHECK(!aplicar(d, "siguiente", {}, {}).error.empty(), "y ya no hay a quién llamar");

    json s = tres(); // se saltea a alguien tocando otro: no se pierde
    hacer(s, "llamar", {{"id", id(s, "Bruno Sosa")}});
    hacer(s, "siguiente");
    CHECK(vista(s)["actual"]["nombre"] == "Carla Ruiz" && vista(s)["siguiente"]["nombre"] == "Ana Paz", "el salteado queda para el final");
    hacer(s, "quitar", {{"id", id(s, "Carla Ruiz")}});
    CHECK(vista(s)["actual"].is_null() && vista(s)["siguiente"]["nombre"] == "Ana Paz", "quitar al que se ve no rompe el orden");
}

void orden() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "Zárate, Ana\nÁlvarez, Beto\nCarla de la Fuente"}});
    const std::string g = d["grupos"][0]["id"];
    const json r = hacer(d, "ordenar", {{"grupo", g}}).respuesta;
    CHECK(d["grupos"][0]["personas"][0]["nombre"] == "Beto Álvarez", "la Á va con la A");
    CHECK(r["supuestos"] == json({"Carla de la Fuente"}), "dice con quién tuvo que suponer el apellido");
    hacer(d, "mover", {{"id", id(d, "Ana Zárate")}, {"lugar", 0}});
    CHECK(d["grupos"][0]["personas"][0]["nombre"] == "Ana Zárate", "mover a un lugar");
    hacer(d, "mover", {{"id", id(d, "Ana Zárate")}, {"paso", 1}});
    CHECK(d["grupos"][0]["personas"][1]["nombre"] == "Ana Zárate", "o de a uno");
    hacer(d, "agregar", {{"nombre", "Eva Gil"}, {"despuesDe", id(d, "Ana Zárate")}});
    CHECK(d["grupos"][0]["personas"][2]["nombre"] == "Eva Gil", "agregar en su lugar");
}

void el_locutor() {
    json d = tres();
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"pronunciacion", "SO-sa"}, {"mencion", "Escolta"}});
    Resultado r = hacer(d, "siguiente");
    const std::string t = efecto(r, "prompter", "texto");
    CHECK(t == lectura(d), "le llega lo que hay");
    CHECK(t.find("Ana Paz") < t.find("Bruno Sosa\n[SO-sa]\nEscolta"), "primero el que se ve, después el que sigue, con cómo se dice");
    CHECK(t.find("— 6.º B —") != std::string::npos, "y dónde cambia el curso");
    r = hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"nombre", "Ana Páez"}});
    CHECK(r.efectos[0]["valores"]["nombre"] == "Ana Páez" && efecto(r, "prompter", "texto").find("Ana Páez") != std::string::npos, "corregir al que se ve lo corrige en los dos lados");
    r = hacer(d, "editar", {{"id", id(d, "Ana Páez")}, {"nota", "x"}});
    CHECK(efecto(r, "prompter", "texto").empty(), "si no le cambia nada, no se le mueve el texto");
    hacer(d, "opciones", {{"locutor", false}});
    CHECK(efecto(hacer(d, "siguiente"), "prompter", "texto").empty(), "se puede apagar");
}

void el_minuto() {
    json d = tres();
    hacer(d, "siguiente", {}, {100000, 40000, 70000});
    hacer(d, "siguiente", {}, {160000, 40000, 70000});
    json p = quien(d, "Bruno Sosa");
    CHECK(p["grabaSeg"] == 120 && p["vivoSeg"] == 90 && p["seg"] == 82, "ocho segundos antes, en el vivo");
    hacer(d, "video", {{"url", "https://youtu.be/abc"}, {"id", id(d, "Ana Paz")}, {"seg", 20}});
    p = quien(d, "Bruno Sosa");
    CHECK(p["enlace"] == "https://youtu.be/abc?t=72s", "con el minuto de uno se corrigen todos");
    const json f = hacer(d, "minutos").respuesta;
    CHECK(f["texto"].get<std::string>().find("Bruno Sosa;0:02:00;0:01:12;https://youtu.be/abc?t=72s") != std::string::npos, "la lista para mandar");
    hacer(d, "llamar", {{"id", id(d, "Ana Paz")}}, {900000, 40000, 70000});
    CHECK(quien(d, "Ana Paz")["grabaSeg"] == 60, "volver a mostrar a alguien no le cambia el minuto");
    CHECK(!aplicar(d, "video", {{"id", id(d, "Carla Ruiz")}, {"seg", 5}}, {}).error.empty(), "sin minuto no hay con qué corregir");
}

void lo_publico() {
    json d = tres();
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"imagen", "no"}, {"nota", "secreto"}, {"pronunciacion", "tampoco"}});
    hacer(d, "pegar", {{"texto", "Marta Ríos;Directora"}, {"clase", "autoridades"}});
    CHECK(publico(d).dump().find("Ana") == std::string::npos, "de fábrica no sale ningún nombre");
    CHECK(publico(d)["grupos"].size() == 2, "las autoridades no van en la lista");
    hacer(d, "opciones", {{"publicar", "inicial"}});
    CHECK(publico(d)["grupos"][0]["personas"][0]["nombre"] == "Ana P.", "nombre e inicial");
    hacer(d, "opciones", {{"publicar", "completo"}});
    const std::string t = publico(d).dump();
    CHECK(t.find("Bruno") == std::string::npos, "sin permiso de imagen no sale nunca");
    CHECK(t.find("secreto") == std::string::npos && t.find("tampoco") == std::string::npos, "ni notas ni pronunciación");
    hacer(d, "ausente", {{"id", id(d, "Ana Paz")}});
    const json a = publico(d)["grupos"][0]["personas"][0];
    CHECK(a["estado"] == "pendiente" && a["faltan"] == 3, "que faltó no se publica: va como el último");
    CHECK(publico(d)["grupos"][0]["personas"][1]["faltan"] == 1, "cuántos faltan para cada uno");
}

void el_ensayo() {
    json d = tres();
    hacer(d, "ausente", {{"id", id(d, "Carla Ruiz")}});
    json antes = d;
    hacer(d, "ensayo", {{"si", true}});
    hacer(d, "siguiente");
    CHECK(publico(d)["actual"].is_null() && publico(d)["van"] == 0, "un ensayo no se ve afuera");
    hacer(d, "ensayo", {{"si", false}});
    CHECK(vista(d)["grupos"] == vista(antes)["grupos"], "y no deja rastro");
}

void sin_efectos_raros() {
    json d = tres();
    const json antes = d;
    CHECK(!aplicar(d, "volar", {}, {}).error.empty() && d == antes, "una acción que no existe no toca nada");
    CHECK(!aplicar(d, "editar", {{"id", id(d, "Ana Paz")}, {"nombre", "  "}}, {}).error.empty() && d == antes, "ni un nombre vacío");
    const json todas = acciones();
    for (const auto& [accion, que] : todas.items()) {
        json x = tres();
        CHECK(aplicar(x, accion, {{"id", "p1"}, {"grupo", "g1"}}, {}).error.find("No existe") == std::string::npos, accion.c_str());
    }
    json nada;
    CHECK(vista(nada)["total"] == 0 && publico(nada)["grupos"].empty(), "sin datos es una lista vacía");
    hacer(d, "opciones", {{"escenaEntrega", "Egresados"}, {"escenaSinImagen", "General"}});
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", "no"}});
    CHECK(efecto(hacer(d, "siguiente"), "escena", "escena") == "General", "sin permiso, plano general");
    CHECK(efecto(hacer(d, "siguiente"), "escena", "escena") == "Egresados", "y vuelve");
    json f = vacio();
    hacer(f, "agregar", {{"nombre", "=HYPERLINK(1) X"}});
    CHECK(hacer(f, "planilla").respuesta["texto"].get<std::string>().find(";'=HYPERLINK") != std::string::npos, "la planilla no ejecuta un nombre");
}

} // namespace

int main() {
    leer_planillas();
    los_avisos_proponen();
    volver_a_pegar();
    llamar_y_faltar();
    orden();
    el_locutor();
    el_minuto();
    lo_publico();
    el_ensayo();
    sin_efectos_raros();
    std::printf(g_fallos ? "%d fallos\n" : "test_oficio_nombres: bien\n", g_fallos);
    return g_fallos ? 1 : 0;
}
