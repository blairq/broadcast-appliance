// test_oficio_acreditacion.cpp — asambleas de verdad contra oficio/Acreditacion.cpp
#include "OficioPrueba.hpp"

namespace {
/// Una votación cerrada como la devuelve la urna.
json cerrada(std::int64_t desde, int si, int no, int abst, int presentes, int podian, const json& regla) {
    return {{"hubo", true}, {"abierta", false}, {"modo", "formal"}, {"vinculante", true}, {"secreta", false}, {"ponderada", false},
            {"pregunta", "¿Se aprueba?"}, {"desdeMs", desde}, {"hastaMs", desde + 120000}, {"votaron", si + no + abst},
            {"presentes", presentes}, {"podian", podian}, {"regla", regla},
            {"resultado", {{{"opcion", "A favor"}, {"votos", si}}, {{"opcion", "En contra"}, {"votos", no}}, {{"opcion", "Abstención"}, {"votos", abst}}}},
            {"quienes", json::array({{{"nombre", "Ana"}, {"opcion", "A favor"}}})}};
}
std::string veredicto(const Sesion& s, std::size_t i) { return s.v()["asuntos"][i]["veredicto"]; }

void consorcio() {
    Sesion s("acreditacion");
    CHECK(s("cargar", {{"texto", "1A; Ana; 30\n1B; Beto; 20,5\n2A; Caro; 49,5"}}), "tres unidades");
    CHECK(s("llego", {{"id", "m1"}}) && s.v()["porcentaje"] == 30 && s.v()["hayQuorum"] == false, "30 %");
    CHECK(s("poder", {{"id", "m2"}, {"a", "m1"}}) && s.v()["porcentaje"] == 50.5 && s.v()["hayQuorum"] == true, "con el poder, 50,5 %");
    CHECK(!s("poder", {{"id", "m3"}, {"a", "m2"}}) && !s("poder", {{"id", "m1"}, {"a", "m3"}}), "un poder no se pasa");
    const json u = s.v()["privado"]["urna"];
    CHECK(u["ponderada"] == true && u["podian"] == 3 && u["presentes"] == 2 && u["presentesPeso"] == 50.5, "la urna pesa por coeficiente");
    CHECK(u["habilitados"].empty(), "sin código no hay con qué votar");
    CHECK(s("se_fue", {{"id", "m1"}}) && s.v()["porcentaje"] == 0 && s.v()["representados"] == 0, "se va el apoderado: no cuenta ninguno");
    CHECK(s("reglas", {{"segunda", {{"hora", "15:30"}, {"porcentaje", 0}}}}) && s.v()["privado"]["tocaSegunda"] == false, "todavía no");
    CHECK(!s("convocatoria", {{"segunda", true}}), "la segunda no se adelanta");
    s.m.hora = "15:30";
    CHECK(s.v()["privado"]["tocaSegunda"] == true && s.v()["privado"]["siguiente"]["que"] == "segunda", "ya es la hora");
    CHECK(s("convocatoria", {{"segunda", true}}) && s.v()["hayQuorum"] == false && !s("constituir"), "sin nadie no se constituye");
    CHECK(s("llego", {{"id", "m2"}}) && s.v()["hayQuorum"] == true && s("constituir"), "en segunda, con los que estén");
    CHECK(!s("constituir"), "una sola vez");
}

void planilla() {
    Sesion s("acreditacion");
    CHECK(s("cargar", {{"texto", "Nombre\tUnidad\tCoeficiente\tDebe\nPérez, Juan\t1\t25\tno\nGómez, Eva\t2\t25\tsí\nPEREZ, JUAN\t3\t25\t\nLuz\t4\t25\t"}}),
          "con títulos, en cualquier orden");
    const json ms = s.v()["privado"]["miembros"];
    CHECK(ms.size() == 4 && ms[0]["unidad"] == "1" && ms[1]["debe"] == true && ms[2]["titular"] == "m1", "leída, y Juan es uno solo");
    CHECK(s("llego", {{"id", "m3"}}) && s.v()["porcentaje"] == 50, "Juan llega una vez y suman sus dos unidades");
    CHECK(s("reglas", {{"voto", "persona"}}) && s.v()["total"] == 3 && s.v()["presentes"] == 1, "por persona vale uno");
    CHECK(s("reglas", {{"voto", "unidad"}}) && s.v()["total"] == 4 && s.v()["presentes"] == 2, "por unidad, dos");
    CHECK(s("reglas", {{"deudor", "fuera"}}) && s.v()["total"] == 3, "el que debe no entra en la cuenta");
    CHECK(s("reglas", {{"deudor", "cuenta"}}) && s.v()["total"] == 4 && s.v()["privado"]["urna"]["podian"] == 3, "cuenta y no vota");
    CHECK(s("misma_persona", {{"id", "m3"}, {"de", ""}}) && s.v()["privado"]["miembros"][2]["presente"] == false, "eran dos Juanes");
    CHECK(s("cargar", {{"texto", "1; Pérez, Juan; 40\n2; Gómez, Eva; 20\n3; Pérez, Juan; 20\n4; Luz; 20"}}) &&
              s.v()["privado"]["miembros"][0]["presente"] == true && s.v()["privado"]["miembros"][0]["coeficiente"] == 40 &&
              s.v()["privado"]["miembros"][2]["titular"] == "",
          "se vuelve a pegar corregida y no se pierde quién llegó");
    CHECK(s("misma_persona", {{"id", "m3"}, {"de", "m1"}}) &&
              s("padron", {{"gente", json::array({{{"id", "m1"}, {"nombre", "Pérez, Juan"}, {"codigo", "JJJJJJ"}, {"estado", "llego"}, {"vota", true}},
                                                  {{"id", "m2"}, {"nombre", "Gómez, Eva"}, {"codigo", "EEEEEE"}, {"estado", "invitado"}, {"vota", true}},
                                                  {{"id", "m4"}, {"nombre", "Luz"}, {"codigo", "LLLLLL"}, {"estado", "invitado"}, {"vota", true}}})}}) &&
              s.v()["privado"]["miembros"].size() == 4 && s.v()["privado"]["urna"]["habilitados"][0]["boletas"].size() == 2,
          "la puerta tiene a Juan una vez; la asamblea, sus dos unidades");
    CHECK(!s("cargar", {{"texto", "1; Ana; diez"}}) && s.v()["privado"]["miembros"].size() == 4, "un coeficiente mal escrito no carga nada");
    CHECK(!s("reglas", {{"voto", "sorteo"}}) && !s("reglas", {{"mayoria", "casi"}}), "reglas que no existen");
}

void poderes() {
    Sesion s("acreditacion");
    CHECK(s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora\nEli"}}) && s("reglas", {{"maxPoderes", 2}}), "una cooperativa");
    CHECK(s("poder", {{"id", "m2"}, {"a", "m1"}}) && s("poder", {{"id", "m3"}, {"a", "m1"}}), "dos");
    CHECK(!s("poder", {{"id", "m4"}, {"a", "m1"}}), "tres no");
    CHECK(s("poder", {{"id", "m2"}, {"a", "m1"}}), "repetir el mismo no suma");
    CHECK(s("agregar", {{"nombre", "La abogada"}, {"invitado", true}}) && s("poder", {{"id", "m4"}, {"a", "m6"}}) && s("llego", {{"id", "m6"}}), "viene un tercero");
    CHECK(s.v()["total"] == 5 && s.v()["presentes"] == 0 && s.v()["representados"] == 1, "no cuenta por sí misma");
    CHECK(s("llego", {{"id", "m1"}}) && s.v()["representados"] == 3 && s("llego", {{"id", "m2"}}) && s.v()["representados"] == 2 && s.v()["presentes"] == 2,
          "llega el dueño: el poder no vale más");
    s("padron", {{"gente", json::array({{{"id", "m1"}, {"nombre", "Ana"}, {"codigo", "AAAAAA"}, {"estado", "llego"}, {"vota", true}, {"llegoMs", 5}},
                                        {{"id", "m3"}, {"nombre", "Caro"}, {"codigo", "CCCCCC"}, {"estado", "invitado"}, {"vota", true}},
                                        {{"id", "x9"}, {"nombre", "Prensa"}, {"codigo", "PPPPPP"}, {"estado", "llego"}, {"vota", false}},
                                        {{"id", "a7"}, {"nombre", "Zoe"}, {"codigo", "ZZZZZZ"}, {"estado", "llego"}, {"vota", true}, {"llegoMs", 6}}})}});
    const json v = s.v();
    CHECK(v["total"] == 3 && v["presentes"] == 2 && v["representados"] == 1, "la lista de la puerta manda; quien no vota no entra");
    const json h = v["privado"]["urna"]["habilitados"];
    CHECK(h.size() == 2 && h[1]["codigo"] == "AAAAAA" && h[1]["boletas"].size() == 2 && h[1]["boletas"][0]["id"] == "m1", "Ana: la suya y la de Caro");
}

void mayorias() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora\nEli\nFede\nGabi\nHugo\nInés\nJuan"}});
    for (const char* i : {"m1", "m2", "m3", "m4", "m5", "m6"}) s("llego", {{"id", i}});
    CHECK(s("constituir"), "seis de diez");
    const struct { const char* mayoria; int si, no, abst; const char* sale; } casos[] = {
        {"simple", 3, 2, 1, "aprobado"}, {"simple", 3, 3, 0, "empate"}, {"simple", 0, 0, 6, "rechazado"},
        {"absoluta", 3, 0, 3, "rechazado"}, {"absoluta", 4, 2, 0, "aprobado"},
        {"absoluta_miembros", 5, 1, 0, "rechazado"}, {"absoluta_miembros", 6, 0, 0, "aprobado"},
        {"dos_tercios_presentes", 4, 2, 0, "aprobado"}, {"dos_tercios_miembros", 6, 0, 0, "rechazado"},
        {"tres_cuartos_presentes", 4, 2, 0, "rechazado"}, {"tres_cuartos_presentes", 5, 1, 0, "aprobado"},
        {"unanimidad_presentes", 6, 0, 0, "aprobado"}, {"unanimidad_miembros", 6, 0, 0, "rechazado"}};
    std::size_t i = 0;
    for (const auto& c : casos) {
        s("asunto", {{"titulo", c.mayoria}, {"mayoria", c.mayoria}});
        const json regla = s.v()["privado"]["asuntos"][i]["regla"];
        CHECK(s("votacion", {{"votacion", cerrada(1000 + static_cast<int>(i), c.si, c.no, c.abst, 6, 10, regla)}}) && veredicto(s, i) == c.sale, c.mayoria);
        ++i;
    }
    CHECK(s("votacion", {{"votacion", cerrada(1000, 3, 2, 1, 6, 10, json::object())}}) && s.v()["asuntos"].size() == i, "la misma votación no entra dos veces");
    CHECK(s("desempatar", {{"id", "a2"}, {"aFavor", true}, {"como", "voto doble de la presidencia"}}) && veredicto(s, 1) == "aprobado", "desempate");
    CHECK(!s("quitar", {{"id", "a1"}}) && !s("anular", {{"id", "a1"}}), "lo votado no se borra; anular pide el motivo");
    CHECK(s("anular", {{"id", "a1"}, {"motivo", "la pregunta estaba mal"}}) && s.v()["privado"]["siguiente"]["id"] == "a1", "se vota de nuevo");
    json abierta = cerrada(9, 1, 0, 0, 1, 1, json::object());
    abierta["abierta"] = true;
    CHECK(!s("votacion", {{"votacion", abierta}}), "abierta no va al acta");
}

void doble() { // mayoría de unidades y de coeficiente a la vez
    Sesion s("acreditacion");
    s("cargar", {{"texto", "1; Ana; 60\n2; Beto; 20\n3; Caro; 20"}});
    s("reglas", {{"voto", "doble"}, {"mayoria", "absoluta_miembros"}});
    s("llego", {{"id", "m1"}});
    CHECK(s.v()["hayQuorum"] == false && s.v()["porcentaje"] == 33.33, "60 % del coeficiente, una de tres unidades: no");
    s("llego", {{"id", "m2"}});
    CHECK(s("constituir") && s("asunto", {{"titulo", "Obra"}}), "con dos, sí");
    json v = cerrada(50, 1, 1, 0, 2, 3, s.v()["privado"]["asuntos"][0]["regla"]);
    v["ponderada"] = true, v["presentesPeso"] = 80, v["podianPeso"] = 100;
    v["resultado"][0]["peso"] = 60, v["resultado"][1]["peso"] = 20, v["resultado"][2]["peso"] = 0;
    CHECK(s("votacion", {{"votacion", v}}) && veredicto(s, 0) == "rechazado", "el 60 % con una sola unidad no alcanza");
    CHECK(s.v()["asuntos"][0]["votos"]["porcentajes"]["si"] == 60, "el porcentaje, a la página");
}

void secretaPorCoeficiente() { // «en contra, 1,37 %» dice quién fue: los coeficientes los conocen todos
    Sesion s("acreditacion");
    std::string lista;
    for (int i = 1; i <= 12; ++i) lista += std::to_string(i) + "; Vecino " + std::to_string(i) + "; " + (i == 1 ? "1.37" : "8.96") + "\n";
    s("cargar", {{"texto", lista}});
    s("reglas", {{"voto", "coeficiente"}});
    for (int i = 1; i <= 12; ++i) s("llego", {{"id", "m" + std::to_string(i)}});
    CHECK(s("constituir"), "vinieron todos");
    const auto votar = [&](int asunto, int si, int no, double pesoSi, double pesoNo) {
        s("asunto", {{"titulo", "Obra " + std::to_string(asunto)}, {"secreta", true}});
        json v = cerrada(50 + asunto, si, no, 0, 12, 12, s.v()["privado"]["asuntos"][static_cast<std::size_t>(asunto)]["regla"]);
        v["secreta"] = true, v["ponderada"] = true, v["presentesPeso"] = 99.93, v["podianPeso"] = 99.93;
        v["resultado"][0]["peso"] = pesoSi, v["resultado"][1]["peso"] = pesoNo, v["resultado"][2]["peso"] = 0;
        CHECK(s("votacion", {{"votacion", v}}), "va al acta");
    };
    votar(0, 11, 1, 98.56, 1.37);
    const json uno = s.v()["asuntos"][0];
    CHECK(uno["veredicto"] == "aprobado" && uno["votos"]["no"] == 1 && uno["pesoReservado"] == true, "se decide igual");
    CHECK(!uno["votos"].contains("porcentajes"), "la página no lleva el porcentaje");
    CHECK(s.v().dump().find("98.56") == std::string::npos, "ni la ventana");
    CHECK(s.o->archivo(s.d, "acta", s.m)["texto"].get<std::string>().find("98,56") == std::string::npos && s.o->archivo(s.d, "acta", s.m)["texto"].get<std::string>().find("se sabría quién votó") != std::string::npos,
          "ni el acta, que dice por qué");
    votar(1, 7, 5, 62.72, 37.21);
    CHECK(s.v()["asuntos"][1]["votos"].contains("porcentajes") && s.o->archivo(s.d, "acta", s.m)["texto"].get<std::string>().find("62,72") != std::string::npos,
          "con cinco o más en cada opción, sí");
}

void enLaEscena() { // cada gráfico con las claves de su ficha (assets/graficos/<id>/grafico.json)
    Sesion s("acreditacion");
    const auto valores = [&](const std::string& grafico) {
        for (const json& r : s.o->rotulos(s.v()))
            if (r.value("grafico", std::string()) == grafico) return r["valores"];
        return json();
    };
    CHECK(s.o->rotulos(s.v()).empty(), "sin lista, nada en la escena");
    s("cargar", {{"texto", "1; Ana; 40\n2; Beto; 30\n3; Caro; 30"}});
    s("asunto", {{"titulo", "Balance"}});
    s("asunto", {{"titulo", "Arreglo del techo"}});
    s("llego", {{"id", "m1"}});
    CHECK(valores("quorum")["estado"] == "SIN QUÓRUM", "todavía no");
    s("llego", {{"id", "m2"}});
    CHECK(s("constituir"), "dos de tres");
    const json con = valores("quorum");
    CHECK(con["estado"] == "CON QUÓRUM", "constituida");
    s("llego", {{"id", "m3"}});
    CHECK(valores("quorum") == con, "el que llega tarde no hace entrar el gráfico de nuevo");
    s("tratar", {{"id", "a2"}});
    CHECK(valores("punto-orden-del-dia")["n"] == "2" && valores("punto-orden-del-dia")["titulo"] == "Arreglo del techo", "el asunto que se trata");
    CHECK(valores("tablero-votacion").is_null(), "sin ninguna votación, el tablero no sale");
    s("votando", {{"asunto", "a2"}, {"votaron", 2}, {"presentes", 3}});
    const json va = valores("tablero-votacion");
    CHECK(va["asunto"] == "Arreglo del techo" && va["votaron"] == 2 && va["habilitados"] == 3 && va["resultado"] == "" && va["opciones"] == "", "abierta: cuántos van, no qué");
    CHECK(s.v()["votando"]["votaron"] == 2, "lo mismo en la página");
    json v = cerrada(70, 2, 1, 0, 3, 3, s.v()["privado"]["asuntos"][1]["regla"]);
    v["ponderada"] = true, v["presentesPeso"] = 100, v["podianPeso"] = 100;
    v["resultado"][0]["peso"] = 70, v["resultado"][1]["peso"] = 30, v["resultado"][2]["peso"] = 0;
    CHECK(s("votacion", {{"votacion", v}}) && s.v()["votando"].is_null(), "cerró");
    const json ya = valores("tablero-votacion");
    CHECK(ya["resultado"] == "Aprobado" && ya["aprobado"] == "si" && ya["opciones"][0]["peso"] == 70 && ya["votos"] == "", "el resultado con su peso y sin nombres");
    s.m.ahoraMs += 60000;
    s("reglas", {{"voto", "persona"}});
    CHECK(s("asunto", {{"id", "a1"}, {"si", 1}, {"no", 2}, {"abstenciones", 0}}), "a mano alzada");
    CHECK(valores("tablero-votacion")["asunto"] == "Balance" && valores("tablero-votacion")["negativos"] == 2, "también sale el que se contó a mano");
}

void actaYPrivacidad() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "1A; Zulma <b>Ríos</b>; 40\n1B; Yamila Paz; 30\n1C; Ximena Sol; 30"}});
    s("mesa", {{"entidad", "Consorcio Los Tilos"}, {"preside", "Yamila Paz"}, {"lugar", "SUM"}});
    s("poder", {{"id", "m3"}, {"a", "m1"}});
    s("llego", {{"id", "m1"}});
    s("asunto", {{"titulo", "Balance"}});
    CHECK(s("constituir"), "70 %");
    s.m.ahoraMs += 10 * 60000, s.m.hora = "15:10";
    s("llego", {{"id", "m2"}});
    json v = cerrada(s.m.ahoraMs - 60000, 2, 0, 0, 3, 3, s.v()["privado"]["asuntos"][0]["regla"]);
    v["hastaMs"] = s.m.ahoraMs, v["huella"] = "abc123";
    s("votacion", {{"votacion", v}});
    json eleccion = v;
    eleccion["desdeMs"] = 77, eleccion["regla"] = {{"tipo", "eleccion"}}, eleccion["pregunta"] = "Consejo";
    eleccion["resultado"] = {{{"opcion", "Yamila Paz"}, {"votos", 3}}, {{"opcion", "Nadie"}, {"votos", 1}}};
    CHECK(s("votacion", {{"votacion", eleccion}}) && s.v()["privado"]["asuntos"][1]["elegido"] == "Yamila Paz", "elección");
    CHECK(s("se_fue", {{"id", "m1"}}) && s("cerrar"), "se va antes");
    const json a = s.o->archivo(s.d, "acta", s.m);
    const std::string t = a["texto"];
    CHECK(a["nombre"] == "acta-2026-10-24.html", "nombre del acta");
    for (const char* x : {"15:00", "15:09", "15:10", "Consorcio Los Tilos", "abc123", "representado por", "Aprobado", "Yamila Paz", "&lt;b&gt;"})
        CHECK(t.find(x) != std::string::npos, x);
    CHECK(t.find("<b>Ríos") == std::string::npos, "lo que escribió la gente no es HTML");
    CHECK(s.o->archivo(s.d, "asistencia", s.m)["texto"].get<std::string>().find("Ximena") != std::string::npos, "planilla de firmas");
    CHECK(s.o->archivo(s.d, "asistencia", s.m)["texto"].get<std::string>().find("Código") == std::string::npos, "la planilla que firman todos no muestra códigos");
    CHECK(s.o->archivo(s.d, "codigos", s.m).is_null(), "sin códigos todavía, no hay papelitos");
    s("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Zulma"}, {"codigo", "AAAA22"}}, {{"id", "m2"}, {"nombre", "Yamila Paz"}, {"codigo", "K7QM3T"}}, {{"id", "m3"}, {"nombre", "Ximena Sol"}, {"codigo", "BBBB33"}}}}});
    const json papelitos = s.o->archivo(s.d, "codigos", s.m);
    CHECK(papelitos.is_object() && papelitos["texto"].get<std::string>().find("<span>K7QM3T</span>") != std::string::npos, "un papelito por persona");
    const std::string publica = publico(s.v()).dump();
    CHECK(s.v()["asuntos"][0]["aprueba"] == "más votos a favor que en contra" && s.v()["lugar"] == "SUM", "la página dice con qué se aprueba y dónde es");
    for (const char* x : {"Zulma", "Yamila", "Ximena", "miembros", "quienes"})
        CHECK(publica.find(x) == std::string::npos, "la página no lleva nombres");
    CHECK(s("todos_afuera") && s.v()["presentes"] == 0 && s.v()["privado"]["miembros"].size() == 3 && s.v()["asuntos"][0]["estado"] == "pendiente",
          "después del ensayo queda la lista");
    CHECK(s("votacion", {{"votacion", v}}) && s.v()["asuntos"][0]["estado"] == "pendiente", "la votación del ensayo no vuelve");
}
void equivocaciones() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "1A; Zulma Ríos; 40\n1B; Yamila Paz; 30\n1C; Ximena Sol; 30"}});
    s("poder", {{"id", "m2"}, {"a", "m1"}});
    s("llego", {{"id", "m1"}});
    s("llego", {{"id", "m2"}}); // era otra
    CHECK(s("se_fue", {{"id", "m2"}, {"error", true}}), "se deshace");
    CHECK(s.d["movimientos"].size() == 1 && s.v()["presentes"] == 1 && s.v()["representados"] == 1, "no queda rastro y el poder vuelve");
    s("constituir");
    CHECK(!s("se_fue", {{"id", "m1"}, {"error", true}}), "si ya se contó con ella, no se borra");
}
} // namespace

int main() {
    equivocaciones();
    consorcio();
    planilla();
    poderes();
    mayorias();
    doble();
    secretaPorCoeficiente();
    enLaEscena();
    actaYPrivacidad();
    return fin();
}
