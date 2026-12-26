// test_oficio_acreditacion.cpp — asambleas de verdad contra oficio/Acreditacion.cpp
#include "OficioPrueba.hpp"
#include "votos/Votos.hpp"

namespace {
/// Con la huella de la urna: sin ella no va al acta.
json firmada(json v) {
    v["huella"] = ba::votos::huella(v);
    return v;
}
std::string acta(const Sesion& s) { return s.o->archivo(s.d, "acta", s.m)["texto"]; }
/// Una votación cerrada como la devuelve la urna.
json cerrada(std::int64_t desde, int si, int no, int abst, int presentes, int podian, const json& regla) {
    return firmada({{"hubo", true}, {"abierta", false}, {"modo", "formal"}, {"vinculante", true}, {"secreta", false}, {"ponderada", false},
            {"pregunta", "¿Se aprueba?"}, {"desdeMs", desde}, {"hastaMs", desde + 120000}, {"votaron", si + no + abst},
            {"presentes", presentes}, {"podian", podian}, {"regla", regla},
            {"resultado", {{{"opcion", "A favor"}, {"votos", si}}, {{"opcion", "En contra"}, {"votos", no}}, {{"opcion", "Abstención"}, {"votos", abst}}}},
            {"quienes", json::array({{{"nombre", "Ana"}, {"opcion", "A favor"}}})}});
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
    CHECK(s.v()["privado"]["miembros"][2]["parecido"] == "m1" && s.v()["privado"]["miembros"][2]["titular"] == "" && s.v()["privado"]["avisos"].dump().find("repetidos") != std::string::npos,
          "dos con el mismo nombre: se pregunta antes de juntarlos");
    CHECK(s("misma_persona", {{"todos", true}}) && s.v()["privado"]["avisos"].dump().find("repetidos") == std::string::npos, "son el mismo");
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
        {"simple", 3, 2, 1, "aprobado"}, {"simple", 3, 3, 0, "empate"}, {"simple", 0, 0, 6, "abstenciones"},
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
    CHECK(s("votacion", {{"votacion", s.d["registros"][0]}}) && s.v()["asuntos"].size() == i && s.d["registros"].size() == i, "la misma votación no entra dos veces");
    CHECK(s("desempatar", {{"id", "a2"}, {"aFavor", true}, {"como", "voto doble de la presidencia"}}) && veredicto(s, 1) == "aprobado", "desempate");
    CHECK(!s("quitar", {{"id", "a1"}}) && !s("anular", {{"id", "a1"}}), "lo votado no se borra; anular pide el motivo");
    CHECK(s("anular", {{"id", "a1"}, {"motivo", "la pregunta estaba mal"}}) && s.v()["privado"]["siguiente"]["id"] == "a1", "se vota de nuevo");
    json abierta = cerrada(9, 1, 0, 0, 1, 1, json::object());
    abierta["abierta"] = true;
    CHECK(!s("votacion", {{"votacion", firmada(abierta)}}), "abierta no va al acta");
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
    CHECK(s("votacion", {{"votacion", firmada(v)}}) && veredicto(s, 0) == "rechazado", "el 60 % con una sola unidad no alcanza");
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
        // La urna no manda cuánto sumó cada una: dice qué se decidió.
        for (json& o : v["resultado"]) o.erase("peso");
        v["pesoReservado"] = true, v["votaronPeso"] = pesoSi + pesoNo;
        v["decision"] = {{"mayoria", "simple"}, {"veredicto", pesoSi > pesoNo ? "aprobado" : "rechazado"}};
        CHECK(s("votacion", {{"votacion", firmada(v)}}), "va al acta");
    };
    votar(0, 7, 5, 62.72, 37.21);
    const json uno = s.v()["asuntos"][0];
    CHECK(uno["veredicto"] == "aprobado" && uno["votos"]["no"] == 5 && uno["pesoReservado"] == true, "se decide igual");
    CHECK(!uno["votos"].contains("porcentajes"), "la página no lleva el porcentaje");
    CHECK(s.v().dump().find("37.21") == std::string::npos, "ni la ventana");
    CHECK(acta(s).find("37,21") == std::string::npos && acta(s).find("se sabría quién votó") != std::string::npos, "ni el acta, que dice por qué");
}

void pocosVotosSecretos() { // con un solo voto, el reparto y «Votó: Ana» dicen todo
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro"}});
    s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir");
    s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"secreta", true}, {"opciones", {"Lista A", "Lista B"}}});
    json v = cerrada(50, 0, 0, 0, 2, 3, s.v()["privado"]["asuntos"][0]["regla"]);
    v["secreta"] = true, v["votaron"] = 1, v["repartoReservado"] = true;
    v["resultado"] = {{{"opcion", "Lista A"}}, {{"opcion", "Lista B"}}, {{"opcion", "En blanco"}}};
    v["decision"] = {{"primeros", {"Lista B"}}};
    CHECK(s("votacion", {{"votacion", firmada(v)}}) && s.v()["privado"]["asuntos"][0]["elegido"] == "Lista B", "sale quien sale");
    CHECK(s.v()["asuntos"][0]["repartoReservado"] == true && acta(s).find("Con tan pocos votos secretos") != std::string::npos, "sin decir cuántos");
}

void loVotadoNoSeToca() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora\nEli"}});
    for (const char* i : {"m1", "m2", "m3", "m4", "m5"}) s("llego", {{"id", i}});
    s("asunto", {{"titulo", "Obra"}}), s("asunto", {{"titulo", "Pintura"}});
    CHECK(s("constituir") && !s("reglas", {{"voto", "persona"}}), "empezada, las reglas no se cambian");
    json v = cerrada(50, 2, 3, 0, 5, 5, s.v()["privado"]["asuntos"][0]["regla"]);
    json otra = v;
    otra["resultado"][0]["votos"] = 5;
    CHECK(!s("votacion", {{"votacion", otra}}), "una que no salió de la urna no entra");
    CHECK(s("votacion", {{"votacion", v}}) && veredicto(s, 0) == "rechazado", "rechazada");
    CHECK(!s("asunto", {{"id", "a1"}, {"titulo", "Otra cosa"}}) && !s("asunto", {{"id", "a1"}, {"resultado", "Aprobado por unanimidad"}}) &&
              !s("asunto", {{"id", "a1"}, {"mayoria", "absoluta"}}) && !s("asunto", {{"id", "a1"}, {"si", 5}, {"no", 0}}) &&
              !s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 5}}}}}) && !s("tratar", {{"id", "a1"}}),
          "votado: ni el título, ni el resultado, ni la regla, ni otra cuenta encima");
    CHECK(s("asunto", {{"id", "a1"}, {"notas", "Habló Beto."}}), "lo que se dijo, sí");
    CHECK(!s("quitar", {{"id", "m1"}}) && !s("cargar", {{"texto", "Zoe"}}) && !s("todos_afuera"), "ni la gente");
    CHECK(s("asunto", {{"id", "a2"}, {"titulo", "Pintar el frente"}}) && acta(s).find("El asunto «Pintura» pasó a decir «Pintar el frente».") != std::string::npos, "lo que se corrige va al acta");
    json tocado = s.d;
    tocado["asuntos"][0]["votacion"]["resultado"][0]["votos"] = 4;
    CHECK(s.o->archivo(tocado, "acta", s.m)["texto"].get<std::string>().find("se cambió después de cerrarla") != std::string::npos, "si alguien toca el archivo, el acta lo dice");
    tocado = s.d;
    tocado["registros"][0]["votaron"] = 1;
    CHECK(s.o->vista(tocado, s.m)["privado"]["avisos"].dump().find("huella") != std::string::npos, "y la ventana también");
    CHECK(s("cadena", {{"intacta", false}}) && acta(s).find("guardadas en este evento se cambiaron") != std::string::npos, "lo mismo si tocaron las de la urna");
}

void deshacerNoPasaLoVotado() {
    Mesa mesa(*buscar("acreditacion"));
    Momento m;
    m.ahoraMs = 1000, m.hora = "15:00";
    mesa.hacer("cargar", {{"texto", "Ana\nBeto"}}, m), mesa.hacer("llego", {{"id", "m1"}}, m), mesa.hacer("llego", {{"id", "m2"}}, m);
    mesa.hacer("asunto", {{"titulo", "Obra"}}, m), mesa.hacer("constituir", {}, m);
    CHECK(mesa.puedeDeshacer(m), "antes de votar, sí");
    CHECK(mesa.hacer("votacion", {{"votacion", cerrada(50, 2, 0, 0, 2, 2, mesa.vista(m)["privado"]["asuntos"][0]["regla"])}}, m).empty(), "votada");
    CHECK(!mesa.puedeDeshacer(m) && !mesa.hacer("deshacer", {}, m).empty(), "no se deshace un voto");
    CHECK(mesa.hacer("se_fue", {{"id", "m2"}}, m).empty() && mesa.puedeDeshacer(m), "lo de después, sí");
    m.deAfuera = true;
    CHECK(!mesa.hacer("deshacer", {}, m).empty(), "pero no desde un teléfono");
}

void terminadaNoCambia() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}});
    s("asunto", {{"titulo", "Obra"}}), s("asunto", {{"titulo", "Pintura"}}), s("constituir"), s("tratar", {{"id", "a1"}});
    s("mesa", {{"preside", "Olga"}});
    CHECK(s("cerrar") && s.d["asuntos"][0]["estado"] == "pendiente", "lo que estaba en «Ahora» queda sin tratar");
    const json d = s.d;
    for (const auto& [accion, datos] : std::vector<std::pair<const char*, json>>{
             {"asunto", {{"id", "a1"}, {"si", 1}, {"no", 0}}}, {"asunto", {{"id", "a1"}, {"resultado", "Aprobado por unanimidad"}}}, {"asunto", {{"titulo", "Otro"}}},
             {"a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}}}}}, {"poder", {{"id", "m3"}, {"a", "m1"}}}, {"corregir", {{"id", "m1"}, {"nombre", "Otra"}}},
             {"agregar", {{"nombre", "Zoe"}}}, {"quitar", {{"id", "a2"}}}, {"mover", {{"id", "a2"}, {"lugares", -1}}}, {"reglas", {{"voto", "unidad"}}}})
        CHECK(!s(accion, datos) && s.d == d, "terminada: hay que seguirla primero");
    json v = cerrada(50, 2, 0, 0, 2, 3, json{{"asunto", "a1"}});
    v["desdeMs"] = s.m.ahoraMs + 5000, v["hastaMs"] = s.m.ahoraMs + 9000;
    CHECK(!s("votacion", {{"votacion", firmada(v)}}), "ni entra una votación abierta después");
    CHECK(acta(s).find("Con la asamblea terminada") == std::string::npos, "nada para decir");
    CHECK(s("mesa", {{"secretaria", "Nélida"}}) && s("mesa", {{"observaciones", "Sin novedad."}}) && s("mesa", {{"lugar", "SUM"}}) && s.d["correcciones"].size() == 3, "el acta se completa, y cada dato deja su renglón");
    CHECK(acta(s).find("se completó «Observaciones»: «Sin novedad.»") != std::string::npos, "que dice qué se escribió");
    s("mesa", {{"preside", "Zoe"}}), s("mesa", {{"preside", "Olga"}});
    CHECK(s.d["correcciones"].size() == 5, "ida y vuelta, dos renglones");
    CHECK(s("mesa", {{"preside", "Otro"}}) && s("asunto", {{"id", "a1"}, {"notas", "Habló Beto."}}), "cambiar un dato, también");
    CHECK(acta(s).find("decía «Olga» y pasó a decir «Otro»") != std::string::npos && acta(s).find("se completó lo que se dijo en «Obra»") != std::string::npos, "y queda en el acta");
    { // «Deshacer» tampoco la sigue ni borra lo escrito
        const Oficio* o = buscar("acreditacion");
        Mesa mesa(*o);
        Momento m = s.m;
        m.deAfuera = false;
        mesa.hacer("cargar", {{"texto", "Ana\nBeto"}}, m), mesa.hacer("llego", {{"id", "m1"}}, m), mesa.hacer("llego", {{"id", "m2"}}, m);
        mesa.hacer("asunto", {{"titulo", "Informe"}, {"tipo", "informe"}}, m), mesa.hacer("constituir", {}, m), mesa.hacer("asunto", {{"id", "a1"}, {"resultado", "Se informó"}}, m);
        CHECK(mesa.puedeDeshacer(m), "antes de terminar se deshace");
        CHECK(mesa.hacer("cerrar", {}, m).empty() && !mesa.puedeDeshacer(m), "terminada, no se ofrece");
        CHECK(!mesa.hacer("deshacer", {}, m).empty() && !mesa.datos()["cerrada"].is_null() && mesa.datos()["asuntos"][0]["resultado"] == "Se informó", "ni se hace");
    }
    CHECK(s("reabrir") && s("poder", {{"id", "m3"}, {"a", "m1"}}), "siguiéndola, se puede");
}

void deAfuera() { // el asistente y los teléfonos
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro"}});
    s("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Ana"}, {"codigo", "AAAA22"}}, {{"id", "m2"}, {"nombre", "Beto"}, {"codigo", "BBBB33"}}, {{"id", "m3"}, {"nombre", "Caro"}, {"codigo", "CCCC44"}}}}});
    s.m.deAfuera = true;
    CHECK(s("llego", {{"id", "m1"}}) && s("llego", {{"id", "m2"}}), "la puerta marca");
    const std::string v = s.o->paraAfuera(s.v()).dump();
    CHECK(v.find("BBBB33") != std::string::npos && v.find("AAAA22") == std::string::npos && v.find("CCCC44") == std::string::npos, "se ve el código de quien se atiende, y ninguno más");
    s("llego", {{"id", "m1"}}), s("se_fue", {{"id", "m1"}}), s("llego", {{"id", "m1"}});
    CHECK(s.o->paraAfuera(s.v()).dump().find("AAAA22") == std::string::npos, "marcando de nuevo no se vuelve a ver: no se juntan los de todos");
    // A quien marcó la ventana, la puerta no le saca el código: ni sacándolo ni diciendo que fue un error.
    s.m.deAfuera = false, s("llego", {{"id", "m3"}}), s.m.deAfuera = true;
    for (const bool error : {false, true}) {
        s("se_fue", {{"id", "m3"}, {"error", error}}), s("llego", {{"id", "m3"}});
        CHECK(s.o->paraAfuera(s.v()).dump().find("CCCC44") == std::string::npos, "el código de quien ya estaba no sale por la puerta");
    }
    { // tampoco el de quien se marcó en la recepción del programa
        Sesion r("acreditacion");
        r("cargar", {{"texto", "Ana\nBeto"}}), r("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Ana"}, {"codigo", "AAAA22"}, {"estado", "llego"}, {"llegoMs", 1}}}}});
        CHECK(r.v()["privado"]["miembros"][0]["presente"] == true, "la recepción lo marca");
        r.m.deAfuera = true;
        r("se_fue", {{"id", "m1"}}), r("llego", {{"id", "m1"}});
        CHECK(r.o->paraAfuera(r.v()).dump().find("AAAA22") == std::string::npos, "y su código no sale por la puerta");
    }
    s("asunto", {{"titulo", "Obra"}});
    // Antes de empezar, con gente marcada, tampoco se borra ni se empieza solo.
    const json gente = s.d["miembros"], estatuto = s.d["estatuto"];
    s.m.porTelefono = true;
    for (const auto& [accion, datos] : std::map<std::string, json>{{"todos_afuera", json::object()}, {"cargar", {{"texto", "Zoe"}}}, {"reglas", {{"voto", "unidad"}}},
                                                                  {"quitar", {{"id", "m2"}}}, {"constituir", json::object()}, {"ensayo", {{"si", true}}}}) {
        CHECK(s(accion.c_str(), datos) && s.d["asuntos"][0]["estado"] == "pendiente" && s.v()["privado"]["pedido"]["accion"] == accion, "queda pedido");
        CHECK(s.d["miembros"] == gente && s.d["estatuto"] == estatuto && s.d["constituida"].is_null() && s.d["ensayo"] == false, "y nada cambia");
    }
    CHECK(s.v()["privado"]["pedido"]["texto"].get<std::string>().find("teléfono") != std::string::npos, "se dice quién lo pide");
    CHECK(!s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}}}}) && s.d["asuntos"][0]["votacion"].is_null(), "contar sin empezar, ni pedido: no se cuenta antes de empezar");
    s.m.deAfuera = false, s.m.porTelefono = false;
    s("pedido", {{"si", false}}), s("constituir");
    s.m.deAfuera = true;
    CHECK(!s("votacion", {{"votacion", cerrada(50, 2, 0, 0, 2, 3, json::object())}}), "una votación no se carga desde afuera");
    CHECK(!s("todos_afuera") && !s("reglas", {{"voto", "unidad"}}), "ni se borra ni se cambian reglas");
    CHECK(s("cerrar") && s.v()["cerrada"] == false && s.v()["privado"]["pedido"]["accion"] == "cerrar", "terminar queda pedido");
    s("asunto", {{"id", "a1"}, {"si", 1}, {"no", 1}});
    CHECK(s.v()["privado"]["pedido"]["texto"].get<std::string>().find("A favor 1, En contra 1, Abstención 0") != std::string::npos, "la cuenta que se pide se lee");
    s("cerrar");
    CHECK(!s("pedido", {{"si", true}}), "y no se lo confirma solo");
    s.m.deAfuera = false;
    CHECK(s("pedido", {{"si", true}}) && s.v()["cerrada"] == true && s.v()["privado"]["pedido"].is_null(), "lo confirma una persona");
}

void elBotonGrande() { // el recorrido entero, con un informe en el medio y otro al final
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}});
    s("asunto", {{"titulo", "Obra"}}), s("asunto", {{"titulo", "Seguro"}, {"tipo", "informe"}}), s("asunto", {{"titulo", "Pintura"}}), s("asunto", {{"titulo", "Portería"}, {"tipo", "informe"}});
    std::string pasos;
    for (int i = 0; i < 20 && !s.v()["cerrada"]; ++i) {
        const json q = s.v()["privado"]["siguiente"];
        const std::string que = q["que"];
        pasos += que + " ";
        if (que == "tratado") s("asunto", {{"id", q["id"]}, {"resultado", "Se informó"}});
        else if (que == "votar") s("asunto", {{"id", q["id"]}, {"si", 2}, {"no", 0}});
        else s(que.c_str(), {{"id", q.value("id", std::string())}});
    }
    CHECK(pasos == "constituir tratar votar tratar tratado tratar votar tratar tratado cerrar ", pasos.c_str());
    CHECK(s.v()["privado"]["siguiente"]["que"] == "acta" && s("reabrir") && s.v()["cerrada"] == false && acta(s).find("y siguió") != std::string::npos, "terminada por error: sigue, y se dice");
}

void aMano() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "1; Ana; 40\n2; Beto; 30\n3; Caro; 30"}});
    for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
    s("constituir"), s("asunto", {{"titulo", "Obra"}});
    s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"opciones", {"Ana", "Beto"}}});
    CHECK(!s("asunto", {{"id", "a1"}, {"si", 71}, {"no", 2}}) && !s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 71}, {"peso", 70}}}}}), "71 no son 3");
    CHECK(!s("asunto", {{"id", "a1"}, {"si", 2}, {"no", 1}}), "por coeficiente hace falta cuánto suman");
    CHECK(!s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}, {"peso", 90}}, {{"votos", 1}, {"peso", 30}}}}}), "ni más coeficiente del que hay");
    CHECK(s("a_mano", {{"id", "a1"}, {"conto", "Nélida"}, {"conteo", {{{"votos", 2}, {"peso", 70}}, {{"votos", 1}, {"peso", 30}}}}}) && veredicto(s, 0) == "aprobado", "con la regla");
    CHECK(acta(s).find("Contó: Nélida.") != std::string::npos && s("anular", {{"id", "a1"}, {"motivo", "mal contado"}}), "dice quién contó, y se anula");
    s("tratar", {{"id", "a2"}});
    CHECK(s("a_mano", {{"id", "a2"}, {"conteo", {{{"votos", 1}, {"peso", 30}}, {{"votos", 1}, {"peso", 30}}, {{"votos", 1}, {"peso", 40}}}}}) && veredicto(s, 1) == "empate", "el blanco no gana");
    CHECK(!s("desempatar", {{"id", "a2"}, {"elegido", "Caro"}}), "solo entre los que empataron");
    CHECK(s("desempatar", {{"id", "a2"}, {"elegido", "Ana"}, {"como", "la presidencia, art. 12"}}) && s("desempatar", {{"id", "a2"}, {"elegido", "Beto"}, {"como", "la presidencia, art. 12"}}), "se corrige");
    CHECK(s.v()["privado"]["asuntos"][1]["elegido"] == "Beto" && acta(s).find("art. 12") != std::string::npos, "y dice por qué");
}

void segundaVuelta() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora"}});
    for (const char* i : {"m1", "m2", "m3", "m4"}) s("llego", {{"id", i}});
    s("constituir"), s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"opciones", {"Ana", "Beto", "Caro"}}});
    s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}, {{"votos", 2}}}}});
    CHECK(s.v()["privado"]["siguiente"]["que"] == "segunda_vuelta" && s("segunda_vuelta", {{"id", "a1"}}), "no termina en empate");
    CHECK(s.v()["privado"]["asuntos"][0]["opciones"].size() == 3 && s.v()["privado"]["siguiente"]["que"] == "votar", "Ana, Beto y en blanco");
    s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 3}}, {{"votos", 1}}}}});
    CHECK(s.v()["privado"]["asuntos"][0]["elegido"] == "Ana" && acta(s).find("Hubo empate y se volvió a votar") != std::string::npos, "queda dicho");
}

void abiertaPorError() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir"), s("asunto", {{"titulo", "Obra"}}), s("tratar", {{"id", "a1"}});
    s("votando", {{"asunto", "a1"}, {"votaron", 0}, {"presentes", 2}});
    CHECK(!s("cerrar") && !s("asunto", {{"id", "a1"}, {"titulo", "Otra"}}) && s("error_votacion", {{"id", "a1"}}), "nadie votó");
    CHECK(s("votacion", {{"votacion", cerrada(50, 0, 0, 0, 2, 2, s.v()["privado"]["asuntos"][0]["regla"])}}) && s.v()["privado"]["siguiente"]["que"] == "votar", "sigue sin votar");
    CHECK(acta(s).find("Se abrió la votación") == std::string::npos && s.d["registros"].empty(), "el acta no la nombra");
    s("votando", {{"asunto", "a1"}, {"votaron", 1}, {"presentes", 2}});
    CHECK(!s("error_votacion", {{"id", "a1"}}), "con un voto, ya no");
}

void laBase() { // «de todos los miembros», deban o no
    for (const bool todos : {false, true}) {
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Nombre\tDebe\nAna\tno\nBeto\tno\nCaro\tno\nDora\tno\nEli\tsí"}});
        s("reglas", {{"deudor", "cuenta"}, {"mayoria", "absoluta_miembros"}});
        for (const char* i : {"m1", "m2", "m3", "m4"}) s("llego", {{"id", i}});
        s("asunto", {{"titulo", "Estatuto"}});
        CHECK(s.v()["privado"]["avisos"].dump().find("\"base\"") != std::string::npos, "falta decirlo");
        CHECK(s("reglas", {{"base", todos ? "todos" : "pueden"}}) && s("constituir"), "dicho");
        CHECK(s("asunto", {{"id", "a1"}, {"si", 3}, {"no", 1}}) && veredicto(s, 0) == "aprobado", "tres");
        CHECK(acta(s).find(todos ? "Hacían falta 3 votos, sobre 5: todos los miembros, deban o no." : "Hacían falta 3 votos, sobre 4: los miembros que pueden votar.") != std::string::npos, "la base, con su número");
    }
}

void aDistancia() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "Ana\nBeto"}});
    const auto padron = [&](const char* porDonde) {
        return s("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Ana"}, {"codigo", "AAAA22"}, {"estado", "llego"}, {"porDonde", porDonde}, {"vota", true}, {"llegoMs", 5}},
                                       {{"id", "m2"}, {"nombre", "Beto"}, {"codigo", "BBBB33"}, {"estado", "invitado"}, {"vota", true}}}}});
    };
    CHECK(padron("qr") && s.v()["presentes"] == 0 && s.v()["privado"]["miembros"][0]["dice"] == true, "se marcó sola: dice que llegó, y no cuenta");
    CHECK(s("llego", {{"id", "m1"}, {"como", "remoto"}}) && s.v()["presentes"] == 1 && s.v()["privado"]["miembros"][0]["dice"] == false, "lo acepta la mesa");
    CHECK(s("en_la_sala", {{"id", "m1"}, {"nombre", "ana del 1A"}}) && s("conectados", {{"nombres", {"Ana del 1A"}}}) && s.v()["privado"]["miembros"][0]["corteMin"] == -1, "conectada");
    CHECK(s("conectados", {{"nombres", json::array()}}), "se le cortó");
    s.m.ahoraMs += 2 * 60000;
    CHECK(s.v()["privado"]["miembros"][0]["corteMin"] == 2 && s.v()["presentes"] == 1 && s.v()["privado"]["avisos"].dump().find("cortados") != std::string::npos, "se avisa, y lo decide una persona");
}

void convocar() {
    Sesion s("acreditacion");
    s("mesa", {{"entidad", "Los Tilos"}, {"fecha", "2026-11-05"}, {"lugar", "SUM"}});
    s("reglas", {{"primera", {{"hora", "19:00"}}}, {"segunda", {{"hora", "20:00"}}}});
    s("asunto", {{"titulo", "Balance"}});
    const std::string t = s.o->archivo(s.d, "convocatoria", s.m)["texto"];
    for (const char* x : {"05/11/2026", "19:00", "20:00", "SUM", "Balance", "Carta poder", "Los Tilos"}) CHECK(t.find(x) != std::string::npos, x);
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
    CHECK(valores("tablero-votacion")["asunto"] == "Arreglo del techo" && valores("tablero-votacion")["resultado"] == "Todavía no se votó.",
          "sin ninguna votación, el tablero dice que no se votó: la escena no queda vacía");
    s("votando", {{"asunto", "a2"}, {"votaron", 2}, {"presentes", 3}});
    const json va = valores("tablero-votacion");
    CHECK(va["asunto"] == "Arreglo del techo" && va["votaron"] == 2 && va["habilitados"] == 3 && va["resultado"] == "" && va["opciones"] == "" && va["sobre"] == "" && va["textos"]["voto"] == "%1 voto", "abierta: cuántos van, no qué");
    CHECK(s.v()["votando"]["votaron"] == 2, "lo mismo en la página");
    json v = cerrada(70, 2, 1, 0, 3, 3, s.v()["privado"]["asuntos"][1]["regla"]);
    v["ponderada"] = true, v["presentesPeso"] = 100, v["podianPeso"] = 100;
    v["resultado"][0]["peso"] = 70, v["resultado"][1]["peso"] = 30, v["resultado"][2]["peso"] = 0;
    CHECK(s("votacion", {{"votacion", firmada(v)}}) && s.v()["votando"].is_null(), "cerró");
    const json ya = valores("tablero-votacion");
    CHECK(ya["resultado"] == "Aprobado" && ya["aprobado"] == "si" && ya["opciones"][0]["peso"] == 70 && ya["sobre"] == 100 && ya["votos"] == "", "el resultado con su peso y sin nombres");
    s.m.ahoraMs += 60000;
    CHECK(s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 1}, {"peso", 40}}, {{"votos", 2}, {"peso", 60}}}}}), "a mano alzada");
    CHECK(valores("tablero-votacion")["asunto"] == "Balance" && valores("tablero-votacion")["opciones"][1]["votos"] == 2, "también sale el que se contó a mano");
    s("asunto", {{"titulo", "Pintura"}});
    s.m.ahoraMs += 60000;
    CHECK(s("votacion", {{"votacion", cerrada(80, 0, 0, 0, 3, 3, s.v()["privado"]["asuntos"][2]["regla"])}}), "nadie votó");
    const json nadie = valores("tablero-votacion");
    CHECK(nadie["asunto"] == "Pintura" && nadie["resultado"] == "Nadie votó." && nadie["votaron"] == 0 && nadie["habilitados"] == 3,
          "el tablero sigue con la pregunta y dice que nadie votó, en vez de irse");
    s.m.ahoraMs += 60000;
    CHECK(s("a_mano", {{"id", "a3"}, {"conteo", {{{"votos", 3}, {"peso", 100}}, {{"votos", 0}, {"peso", 0}}}}}) && valores("tablero-votacion")["resultado"] == "Aprobado", "repetida, el resultado");
    CHECK(valores("tablero-votacion")["reservado"] == "", "con el reparto a la vista, sin la nota");
    // Secreta y muy pocos votos: el reparto no se dice. Antes salían tres barras en cero al aire.
    s("asunto", {{"titulo", "Cuotas"}, {"secreta", true}});
    s.m.ahoraMs += 60000;
    json sec = cerrada(9000, 2, 1, 0, 3, 3, s.v()["privado"]["asuntos"][3]["regla"]);
    sec.erase("huella"), sec.erase("quienes"), sec["secreta"] = true, sec["repartoReservado"] = true;
    for (json& o : sec["resultado"]) o.erase("votos");
    sec["decision"] = {{"veredicto", "aprobado"}};
    CHECK(s("votacion", {{"votacion", firmada(sec)}}), "secreta con pocos votos");
    const json res = valores("tablero-votacion");
    CHECK(res["asunto"] == "Cuotas" && res["resultado"] == "Aprobado" && res["opciones"] == "" && res["afirmativos"] == "" &&
              res["reservado"].get<std::string>().find("muy pocos") != std::string::npos,
          "sin barras: el resultado y que el reparto no se dice");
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
    v["hastaMs"] = s.m.ahoraMs;
    v = firmada(v);
    s("votacion", {{"votacion", v}});
    json eleccion = v;
    eleccion["desdeMs"] = 77, eleccion["regla"] = {{"tipo", "eleccion"}}, eleccion["pregunta"] = "Consejo";
    eleccion["resultado"] = {{{"opcion", "Yamila Paz"}, {"votos", 3}}, {{"opcion", "Nadie"}, {"votos", 1}}};
    CHECK(s("votacion", {{"votacion", firmada(eleccion)}}) && s.v()["privado"]["asuntos"][1]["elegido"] == "Yamila Paz", "elección");
    CHECK(s("se_fue", {{"id", "m1"}}) && s("cerrar"), "se va antes");
    const json a = s.o->archivo(s.d, "acta", s.m);
    const std::string t = a["texto"];
    CHECK(a["nombre"] == "acta-2026-10-24.html", "nombre del acta");
    for (const char* x : {"15:00", "15:09", "15:10", "Consorcio Los Tilos", "representado por", "Aprobado", "Yamila Paz", "&lt;b&gt;"})
        CHECK(t.find(x) != std::string::npos, x);
    CHECK(t.find(v["huella"].get<std::string>()) != std::string::npos && t.find("se cambió después") == std::string::npos, "la huella de la urna");
    CHECK(t.find("<b>Ríos") == std::string::npos, "lo que escribió la gente no es HTML");
    CHECK(s.o->archivo(s.d, "planilla", s.m)["texto"].get<std::string>().find("Ximena") != std::string::npos, "planilla de firmas");
    CHECK(s.o->archivo(s.d, "planilla", s.m)["texto"].get<std::string>().find("Código") == std::string::npos, "la planilla que firman todos no muestra códigos");
    const std::string quienes = s.o->archivo(s.d, "asistencia", s.m)["texto"];
    CHECK(quienes.find("llegó a las 15:00; se fue a las 15:10") != std::string::npos && quienes.find("representado por") != std::string::npos, "el registro trae las horas");
    const json reg = json::parse(s.o->archivo(s.d, "votaciones", s.m)["texto"].get<std::string>());
    CHECK(reg["votaciones"].size() == 2 && v["huella"] == ba::votos::huella(json::parse(reg["votaciones"][0]["texto"].get<std::string>())), "y cada votación, con su huella");
    CHECK(s.o->archivo(s.d, "codigos", s.m).is_null(), "sin códigos todavía, no hay papelitos");
    s("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Zulma"}, {"codigo", "AAAA22"}}, {{"id", "m2"}, {"nombre", "Yamila Paz"}, {"codigo", "K7QM3T"}}, {{"id", "m3"}, {"nombre", "Ximena Sol"}, {"codigo", "BBBB33"}}}}});
    const json papelitos = s.o->archivo(s.d, "codigos", s.m);
    CHECK(papelitos.is_object() && papelitos["texto"].get<std::string>().find("<span>K7QM3T</span>") != std::string::npos, "un papelito por persona");
    const std::string publica = publico(s.v()).dump();
    CHECK(s.v()["asuntos"][0]["aprueba"] == "más votos a favor que en contra" && s.v()["lugar"] == "SUM", "la página dice con qué se aprueba y dónde es");
    for (const char* x : {"Zulma", "Yamila", "Ximena", "\"miembros\":", "\"quienes\":"})
        CHECK(publica.find(x) == std::string::npos, "la página no lleva nombres");
    CHECK(!s("todos_afuera"), "la asamblea de verdad no se borra");
    s.d["ensayo"] = true;
    CHECK(acta(s).find("ENSAYO") != std::string::npos && s("todos_afuera") && s.v()["presentes"] == 0 && s.v()["privado"]["miembros"].size() == 3 && s.v()["asuntos"][0]["estado"] == "pendiente",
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
/// Los nombres entre comillas simples de una plantilla no son nadie.
void losDeEjemplo() {
    Sesion s("acreditacion");
    const json gente = json::array({{{"id", "a1"}, {"nombre", "‹Asociado 1›"}, {"vota", true}}, {{"id", "a2"}, {"nombre", "Ana"}, {"codigo", "AAAA22"}, {"vota", true}}});
    CHECK(s("padron", {{"gente", gente}}) && s.d["miembros"].size() == 1 && s.d["miembros"][0]["nombre"] == "Ana", "los de la plantilla no se suman");
}
/// La del año que viene sale de ésta: lo que no cambia, y nada de lo que pasó.
void repetir() {
    Sesion s("acreditacion");
    s("cargar", {{"texto", "1A; Zulma Ríos; 40; ; sí\n1B; Yamila Paz; 30\n2A; Zulma Ríos; 30"}});
    s("misma_persona", {{"id", "m3"}, {"de", "m1"}});
    s("agregar", {{"nombre", "Un abogado"}, {"invitado", true}});
    s("poder", {{"id", "m2"}, {"a", "m1"}});
    s("mesa", {{"entidad", "Los Tilos"}, {"fecha", "2026-10-24"}, {"observaciones", "algo"}});
    s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"secreta", true}, {"opciones", {"Zulma", "Yamila"}}});
    s("padron", {{"gente", {{{"id", "m1"}, {"nombre", "Zulma Ríos"}, {"codigo", "AAAA22"}, {"estado", "llego"}, {"llegoMs", 5}}, {{"id", "m2"}, {"nombre", "Yamila Paz"}}, {{"id", "m4"}, {"nombre", "Un abogado"}}}}});
    CHECK(!s("reiniciar", {{"lista", true}}) && s.d["miembros"].size() == 4, "la asamblea abierta no se vacía");
    json d = s.d;
    CHECK(hacer(*s.o, d, "reiniciar", {{"lista", true}}, {}).empty() && d["miembros"].size() == 3 && d["miembros"][2]["titular"] == "m1", "la lista, sin los de afuera");
    const std::string todo = d.dump();
    for (const char* x : {"AAAA22", "2026-10-24", "algo", "\"debe\":true", "\"presente\":true", "\"apoderado\":\"m1\""})
        CHECK(todo.find(x) == std::string::npos, "ni códigos, ni fecha, ni deudas, ni poderes");
    CHECK(d["mesa"]["entidad"] == "Los Tilos" && d["asuntos"].size() == 1 && d["asuntos"][0]["secreta"] == true && d["asuntos"][0]["opciones"].size() <= 1, "los asuntos, sin los candidatos");
    d = s.d;
    CHECK(hacer(*s.o, d, "reiniciar", {}, {}).empty() && d["miembros"].empty(), "sin pedirla, sin la lista");
}

// Lo que encontró el análisis adversarial (sistemas/adversarial/asambleas.md), uno por uno.
void adversarial() {
    const auto votando = [](Sesion& s, const char* asunto) { return s("votando", {{"asunto", asunto}, {"votaron", 1}, {"presentes", 4}}); };
    { // 5: con la urna abierta no cambia lo que pesa un voto; desde afuera, el coeficiente lo confirma la ventana
        Sesion s("acreditacion");
        s("cargar", {{"texto", "1A;Ana;25\n1B;Beto;25\n2A;Caro;25\n2B;Dora;25"}});
        for (const char* i : {"m1", "m2", "m3", "m4"}) s("llego", {{"id", i}});
        s("asunto", {{"titulo", "Obra"}}), s("constituir"), votando(s, "a1");
        CHECK(!s("corregir", {{"id", "m4"}, {"coeficiente", 5}}) && !s("corregir", {{"id", "m4"}, {"debe", true}}) && !s("corregir", {{"id", "m4"}, {"invitado", true}}),
              "votando: ni el coeficiente, ni la deuda, ni si vota");
        CHECK(s("corregir", {{"id", "m4"}, {"contacto", "dora@x"}}) && s("corregir", {{"id", "m4"}, {"coeficiente", 25}}), "lo demás sí, y el mismo valor también");
        s("votando", {{"asunto", ""}});
        CHECK(!s("corregir", {{"id", "m4"}, {"coeficiente", "veinte"}}) && s.d["miembros"][3]["coeficiente"] == 25, "un coeficiente ilegible no queda en 0");
        s.m.deAfuera = true;
        CHECK(s("corregir", {{"id", "m4"}, {"coeficiente", 5}}) && s.d["miembros"][3]["coeficiente"] == 25 && s.d["pedido"].is_object(), "desde afuera, empezada: lo confirma una persona");
        CHECK(s.v()["privado"]["pedido"]["texto"].get<std::string>().find("coeficiente de «Dora» a 5") != std::string::npos, "y se le dice qué");
        CHECK(s("corregir", {{"id", "m4"}, {"debe", true}}) == false || s.d["miembros"][3]["debe"] == true, "la deuda la sigue marcando la puerta");
    }
    { // urna: una secreta que la urna no pudo leer no da resultado; el asunto sigue abierto
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro"}});
        for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
        s("asunto", {{"titulo", "Obra"}}), s("constituir");
        json v = cerrada(50, 0, 0, 0, 3, 3, s.v()["privado"]["asuntos"][0]["regla"]);
        v.erase("huella"), v["votaron"] = 3, v["secreta"] = true, v["ilegible"] = true, v["resultado"] = json::array(), v.erase("quienes");
        v["decision"] = {{"veredicto", "ilegible"}, {"ilegible", true}, {"primeros", json::array()}};
        const bool okv = s("votacion", {{"votacion", firmada(v)}});
        CHECK(okv && s.d["asuntos"][0]["estado"] != "votado" && s.d["asuntos"][0]["veredicto"] == "", "ilegible: ni aprobado ni rechazado, sigue abierto");
        CHECK(s.v()["privado"]["avisos"].dump().find("\"ilegible\"") != std::string::npos, "la sala ve que hay que repetirla");
        CHECK(acta(s).find("no se pudo contar") != std::string::npos && acta(s).find("Atención") == std::string::npos, "el acta lo dice, sin falsa alarma");
        CHECK(s("votacion", {{"votacion", cerrada(9000, 3, 0, 0, 3, 3, s.v()["privado"]["asuntos"][0]["regla"])}}) && veredicto(s, 0) == "aprobado" &&
                  s.v()["privado"]["avisos"].dump().find("\"ilegible\"") == std::string::npos,
              "repetida, cuenta");
    }
    { // urna: un final borrado se nota aunque la cadena siga intacta
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto"}});
        CHECK(s("cadena", {{"intacta", true}, {"completa", true}, {"n", 3}, {"huella", "h3"}, {"primera", "h1"}}) && acta(s).find("Atención") == std::string::npos, "se anota la última");
        CHECK(s("cadena", {{"intacta", true}, {"completa", false}, {"n", 2}, {"huella", "h2"}, {"primera", "h1"}}), "faltó la 3");
        CHECK(s("cadena", {{"intacta", true}, {"completa", true}, {"n", 2}, {"huella", "h2"}, {"primera", "h1"}}), "y después sigue intacta");
        CHECK(acta(s).find("faltan votaciones guardadas") != std::string::npos && acta(s).find("número 3") != std::string::npos, "el acta lo sigue diciendo");
        CHECK(s.v()["privado"]["avisos"].dump().find("ya no está en la urna") != std::string::npos, "y la ventana");
    }
    { // por coeficiente: la ventana, la página, el tablero y el acta dan el porcentaje sobre la misma base
        Sesion s("acreditacion");
        s("cargar", {{"texto", "1A;Ana;20,84\n1B;Beto;11,36\n2A;Caro;32,5\n2B;Dora;35,3"}});
        for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
        s("reglas", {{"voto", "coeficiente"}});
        s("asunto", {{"titulo", "Balance del año"}, {"mayoria", "simple"}}), s("constituir");
        json v = cerrada(50, 1, 2, 0, 3, 4, s.v()["privado"]["asuntos"][0]["regla"]);
        v["ponderada"] = true, v["presentesPeso"] = 64.7, v["podianPeso"] = 100;
        v["resultado"][0]["peso"] = 20.84, v["resultado"][1]["peso"] = 43.86, v["resultado"][2]["peso"] = 0;
        v.erase("huella");
        CHECK(s("votacion", {{"votacion", firmada(v)}}), "votada por coeficiente");
        const json pc = s.v()["asuntos"][0]["votos"]["porcentajes"];
        CHECK(pc["si"] == 32.21 && pc["sobre"] == "presentes", "la página: 32,21 % de los presentes, no 20,84 % de todos");
        CHECK(s.v()["privado"]["asuntos"][0]["basePeso"]["peso"] == 64.7, "la ventana, la misma base");
        json tab;
        for (const json& r : s.o->rotulos(s.v()))
            if (r.value("grafico", std::string()) == "tablero-votacion") tab = r["valores"];
        CHECK(tab["sobre"] == 64.7 && tab["mayoria"].get<std::string>().find("de los presentes") != std::string::npos, "el tablero, la misma, y lo dice");
        const std::string t = acta(s);
        CHECK(t.find("20,84 (32,21 %)") != std::string::npos && t.find("se midió sobre 64,7, el de los presentes") != std::string::npos, "y el acta");
        json viejo = s.d; // guardado antes, sobre todos los que podían
        viejo["asuntos"][0]["votos"]["porcentajes"] = {{"si", 20.84}, {"no", 43.86}, {"abstenciones", 0}};
        CHECK(s.o->vista(viejo, s.m)["asuntos"][0]["votos"]["porcentajes"]["si"] == 32.21, "lo guardado antes también se muestra sobre la base");
    }
    { // una elección: el tablero al aire no dice nombres, salvo que la ventana lo elija (como la página)
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Zulma\nYamila\nXimena"}});
        for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
        s("constituir"), s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"opciones", {"Lista Azul", "Lista Roja"}}});
        CHECK(s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}, {{"votos", 1}}, {{"votos", 0}}}}}) && s.v()["privado"]["asuntos"][0]["elegido"] == "Lista Azul", "elegida");
        const auto tablero = [&s]() {
            for (const json& r : s.o->rotulos(s.v()))
                if (r.value("grafico", std::string()) == "tablero-votacion") return r["valores"];
            return json();
        };
        CHECK(tablero().dump().find("Lista") == std::string::npos && tablero()["reservado"] != "" && tablero()["opciones"] == "",
              "por defecto, ni el elegido ni los candidatos al aire");
        CHECK(s.v()["privado"]["asuntos"][0]["resultado"].get<std::string>().find("Lista Azul") != std::string::npos, "en la sala, sí");
        s.m.deAfuera = true;
        CHECK(s("nombres_al_aire", {{"si", true}}) && s.d["pedido"].is_object() && !logico(s.d, "nombresAlAire"), "desde afuera lo confirma una persona");
        s.m.deAfuera = false;
        CHECK(s("nombres_al_aire", {{"si", true}}) && tablero()["resultado"].get<std::string>().find("Lista Azul") != std::string::npos &&
                  tablero()["opciones"].dump().find("Lista Roja") != std::string::npos && tablero()["reservado"] == "",
              "elegido en la ventana, salen");
    }
    { // 7: «no era esta persona» con la urna abierta no borra una llegada que pudo votar
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("llego", {{"id", "m3"}});
        s("asunto", {{"titulo", "Obra"}}), s("constituir"), votando(s, "a1"), s("llego", {{"id", "m4"}});
        CHECK(!s("se_fue", {{"id", "m4"}, {"error", true}}) && s.d["miembros"][3]["presente"] == true, "se niega y explica");
        CHECK(s("se_fue", {{"id", "m4"}}) && s.d["miembros"][3]["presente"] == false, "«Se fue», sí");
    }
    { // 10: el acta saca el resultado de lo votado; lo contado a mano lleva sello
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro"}});
        for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
        s("asunto", {{"titulo", "Obra"}}), s("asunto", {{"titulo", "Pintura"}}), s("constituir");
        CHECK(s("votacion", {{"votacion", cerrada(50, 0, 3, 0, 3, 3, s.v()["privado"]["asuntos"][0]["regla"])}}) && veredicto(s, 0) == "rechazado", "rechazada");
        CHECK(s("a_mano", {{"id", "a2"}, {"conteo", {{{"votos", 0}}, {{"votos", 3}}}}}) && veredicto(s, 1) == "rechazado", "a mano, rechazada");
        CHECK(acta(s).find("Atención") == std::string::npos && s.v()["privado"]["avisos"].dump().find("\"resultado\"") == std::string::npos, "sin tocar, nada");
        for (int i : {0, 1}) {
            json t = s.d;
            t["asuntos"][i]["veredicto"] = "aprobado";
            CHECK(s.o->archivo(t, "acta", s.m)["texto"].get<std::string>().find("el resultado guardado no es el que sale") != std::string::npos, "el veredicto cambiado en el archivo se nota");
            CHECK(s.o->vista(t, s.m)["privado"]["avisos"].dump().find("\"resultado\"") != std::string::npos, "y en la ventana");
        }
        json t = s.d;
        t["asuntos"][1]["votacion"]["resultado"][0]["votos"] = 3, t["asuntos"][1]["votacion"]["veredicto"] = "aprobado", t["asuntos"][1]["veredicto"] = "aprobado";
        CHECK(s.o->archivo(t, "acta", s.m)["texto"].get<std::string>().find("el resultado guardado no es el que sale") != std::string::npos, "lo contado a mano, rehecho entero, también");
        t = s.d;
        t["asuntos"][0]["votacion"]["mayoria"] = "unanimidad_presentes";
        CHECK(s.o->archivo(t, "acta", s.m)["texto"].get<std::string>().find("el resultado guardado no es el que sale") != std::string::npos, "y otra mayoría aplicada");
    }
    { // 11: «Deshacer» no reabre una asamblea terminada
        Mesa mesa(*buscar("acreditacion"));
        Momento m;
        m.ahoraMs = 1000, m.hora = "15:00";
        mesa.hacer("cargar", {{"texto", "Ana\nBeto"}}, m), mesa.hacer("llego", {{"id", "m1"}}, m), mesa.hacer("llego", {{"id", "m2"}}, m), mesa.hacer("constituir", {}, m);
        CHECK(mesa.hacer("cerrar", {}, m).empty() && !mesa.puedeDeshacer(m) && !mesa.hacer("deshacer", {}, m).empty(), "terminar no se deshace");
        CHECK(mesa.hacer("reabrir", {}, m).empty(), "se sigue con «La terminé por error»");
    }
    { // 12: unir las dos unidades de quien ya llegó la deja presente, en los dos órdenes
        for (const char* llega : {"m3", "m1"}) {
            Sesion s("acreditacion");
            s("cargar", {{"texto", "1A;Marta;10\n2A;Beto;45\n3A;Marta;45"}}), s("llego", {{"id", llega}});
            CHECK(s("misma_persona", {{"id", "m3"}, {"de", "m1"}}) && s.v()["presentes"] == 2 && s.v()["porcentaje"] == 55, "sigue presente, con las dos unidades");
            CHECK(s.d["atendido"].is_null() || s.d["atendido"]["id"] == "m1", "y se muestra su código, el de la primera fila");
            CHECK(s.d["movimientos"].size() == 1, "sin un «se fue» que no pasó");
        }
        Sesion s("acreditacion");
        s("cargar", {{"texto", "1A;Marta;10\n2A;Beto;45\n3A;Marta;45\n4A;Luis;0"}}), s("llego", {{"id", "m2"}});
        s("poder", {{"id", "m1"}, {"a", "m2"}}), s("poder", {{"id", "m4"}, {"a", "m3"}});
        CHECK(!s("misma_persona", {{"id", "m3"}, {"de", "m1"}}), "dio su poder y a la otra fila le dieron: no quedan en cadena");
    }
    { // 13: «Socio 101» no es un título; separada por comas; antes de aceptar, lo que se entendió
        Sesion s("acreditacion");
        CHECK(s("cargar", {{"texto", "Socio 101;Juan Pérez;1\nSocio 102;Rosa Díaz;1"}}) && s.d["miembros"].size() == 2 && s.d["miembros"][0]["nombre"] == "Juan Pérez", "la primera fila es una persona");
        CHECK(s("cargar", {{"texto", "Unidad,Nombre,Coeficiente\n1A,\"García, Marta\",4,25\n1B,Luis,95.75"}}) && s.d["miembros"].size() == 2, "con comas");
        CHECK(s.d["miembros"][0]["nombre"] == "García, Marta" && s.d["miembros"][0]["coeficiente"] == 4.25 && s.d["miembros"][1]["coeficiente"] == 95.75, "sin partir el nombre ni el decimal");
        CHECK(s("cargar", {{"texto", "1A,García, Marta,4,25\n1B,Luis,95,75"}}) && s.d["miembros"][0]["nombre"] == "García, Marta" && s.d["miembros"][1]["coeficiente"] == 95.75, "sin comillas ni títulos, también");
        const json antes = s.d["miembros"];
        CHECK(s("cargar", {{"texto", "Unidad;Nombre;Coeficiente\n1A;Ana;30\n1B;Beto;70\n2A;Caro"}, {"probar", true}}) && s.d["miembros"] == antes, "probar no carga");
        const json pv = s.v()["privado"]["previa"];
        CHECK(pv["cuantos"] == 3 && pv["titulos"] == true && pv["columnas"].size() == 3 && pv["primeras"][0]["nombre"] == "Ana" && pv["sinCoeficiente"] == 1, "dice cuántos, qué columnas y las primeras");
    }
    { // 14: el máximo de poderes, por los tres caminos
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro\nDora"}}), s("reglas", {{"maxPoderes", 3}}), s("llego", {{"id", "m1"}});
        for (const char* i : {"m2", "m3", "m4"}) s("poder", {{"id", i}, {"a", "m1"}});
        CHECK(s("reglas", {{"maxPoderes", 1}}) && s.v()["privado"]["bloqueo"].get<std::string>().find("sobran 2") != std::string::npos, "bajar el máximo: lo dice");
        CHECK(!s("constituir") && s.v()["privado"]["avisos"].dump().find("\"poderes\"") != std::string::npos, "y no se empieza");
        s("llego", {{"id", "m3"}}), s("poder", {{"id", "m4"}, {"a", ""}}); // Caro vino: su poder no vale más
        CHECK(s.v()["privado"]["bloqueo"] == "" && s("constituir"), "resuelto, sí");
    }
    { // 15: sumar a la lista empezada deja su renglón; con la urna abierta, no
        Sesion s("acreditacion");
        s("cargar", {{"texto", "1A;Ana;25\n1B;Beto;75"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir");
        CHECK(s("cargar", {{"texto", "1A;Ana;70\n9Z;Zoe;5"}, {"sumar", true}}), "se suma");
        CHECK(acta(s).find("El coeficiente de Ana pasó de 25.0 a 70.0.") != std::string::npos && acta(s).find("Se agregó a Zoe a la lista.") != std::string::npos, "y queda en el acta");
        votando(s, "a1");
        CHECK(!s("cargar", {{"texto", "9Y;Yago;5"}, {"sumar", true}}), "votando, no");
        s("votando", {{"asunto", ""}});
        s.m.deAfuera = true;
        CHECK(s("cargar", {{"texto", "1A;Ana;10\n9Y;Yago;5"}, {"sumar", true}}) &&
                  s.v()["privado"]["pedido"]["texto"].get<std::string>().find("sumar 1 a la lista de miembros y cambiar el coeficiente de 1") != std::string::npos,
              "el pedido dice lo que va a pasar");
    }
    { // 16: dos tercios es una fracción
        for (const auto& [presentes, total, hay] : std::vector<std::tuple<int, int, bool>>{{2, 3, true}, {40, 60, true}, {39, 60, false}}) {
            Sesion s("acreditacion");
            std::string lista;
            for (int i = 0; i < total; ++i) lista += "P" + std::to_string(i) + "\n";
            s("cargar", {{"texto", lista}}), s("reglas", {{"primera", {{"porcentaje", 66.67}, {"masUno", false}}}});
            for (int i = 1; i <= presentes; ++i) s("llego", {{"id", "m" + std::to_string(i)}});
            CHECK(s.v()["hayQuorum"] == hay, "dos tercios exactos");
        }
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro"}}), s("reglas", {{"primera", {{"porcentaje", 67}}}});
        CHECK(s.v()["privado"]["avisos"].dump().find("dos_tercios") != std::string::npos, "la guardada con 67 pregunta");
    }
    { // 17, 18 y 19: el ensayo con votos, empezar fuera de hora, la segunda después de medianoche
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto"}}), s("ensayo", {{"si", true}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir");
        s("asunto", {{"titulo", "Obra"}}), s("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}}}});
        CHECK(!s("ensayo", {{"si", false}}) && s.v()["privado"]["ensayoConVotos"] == true, "con votos, se ofrece empezar limpio");
        CHECK(s("ensayo", {{"si", false}, {"insistir", true}}) && acta(s).find("«Obra» se votó mientras era ensayo") != std::string::npos, "si insiste, el acta lo dice");
        Sesion t("acreditacion");
        t("cargar", {{"texto", "Ana\nBeto"}}), t("asunto", {{"titulo", "Obra"}}), t("llego", {{"id", "m1"}}), t("llego", {{"id", "m2"}});
        CHECK(!t("a_mano", {{"id", "a1"}, {"conteo", {{{"votos", 2}}}}}), "sin empezar no se cuenta");
        t("mesa", {{"fecha", "2026-10-31"}}), t("reglas", {{"primera", {{"hora", "19:30"}}}});
        CHECK(!t("constituir") && t.v()["privado"]["fueraDeHora"].get<std::string>().find("31/10/2026") != std::string::npos, "otro día: pide confirmación");
        CHECK(t("constituir", {{"confirmar", true}}) && acta(t).find("estaba convocada para el 31/10/2026") != std::string::npos, "y queda en el acta");
        Sesion u("acreditacion");
        u("cargar", {{"texto", "Ana\nBeto\nCaro"}}), u("reglas", {{"primera", {{"hora", "23:30"}}}, {"segunda", {{"hora", "00:30"}}}});
        for (const auto& [hora, puede] : std::vector<std::pair<const char*, bool>>{{"23:34", false}, {"00:29", false}, {"00:30", true}}) {
            u.m.hora = hora;
            CHECK(u("convocatoria", {{"segunda", true}}) == puede, "la segunda, al día siguiente");
        }
    }
    { // 20 y 21: sin votos no se decide; una secreta anulada no publica su reparto
        Sesion s("acreditacion");
        s("cargar", {{"texto", "A\nB\nC\nD\nE\nF"}});
        for (const char* i : {"m1", "m2", "m3", "m4", "m5", "m6"}) s("llego", {{"id", i}});
        s("asunto", {{"titulo", "Remover"}, {"secreta", true}}), s("constituir"), s("tratar", {{"id", "a1"}});
        json v = cerrada(50, 0, 0, 0, 6, 6, s.v()["privado"]["asuntos"][0]["regla"]);
        v["secreta"] = true, v["quienes"] = json::array();
        CHECK(s("votacion", {{"votacion", firmada(v)}}) && veredicto(s, 0) == "" && s.d["asuntos"][0]["estado"] == "actual", "nadie votó: no se decidió y sigue abierto");
        CHECK(acta(s).find("nadie votó") != std::string::npos, "y el acta lo dice");
        v = cerrada(60, 3, 3, 0, 6, 6, s.v()["privado"]["asuntos"][0]["regla"]);
        v["secreta"] = true, v["quienes"] = {{{"nombre", "A"}}, {{"nombre", "B"}}, {{"nombre", "C"}}, {{"nombre", "D"}}, {{"nombre", "E"}}, {{"nombre", "F"}}};
        v = firmada(v);
        CHECK(s("votacion", {{"votacion", v}}) && s("anular", {{"id", "a1"}, {"motivo", "se leyó mal"}}), "anulada");
        const std::string a = acta(s);
        CHECK(a.find("se anuló, no se escribe cuántos votos") != std::string::npos && a.find("se cambió después de cerrarla") == std::string::npos, "sin reparto, y sin falsa alarma");
        CHECK(s.o->archivo(s.d, "votaciones", s.m)["texto"].get<std::string>().find("\"anulada\": true") != std::string::npos, "ni en el registro que se publica");
    }
    { // 20 (decidido): solo abstenciones no es «Rechazado» con mayoría simple; otra mayoría lo resuelve
        for (const auto& [may, dice] : std::vector<std::pair<const char*, const char*>>{{"simple", "abstenciones"}, {"absoluta", "rechazado"}}) {
            Sesion s("acreditacion");
            s("cargar", {{"texto", "Ana\nBeto\nCaro"}}), s("reglas", {{"mayoria", may}});
            for (const char* i : {"m1", "m2", "m3"}) s("llego", {{"id", i}});
            s("asunto", {{"titulo", "Obra"}}), s("constituir");
            CHECK(s("votacion", {{"votacion", cerrada(50, 0, 0, 3, 3, 3, s.v()["privado"]["asuntos"][0]["regla"])}}) && veredicto(s, 0) == dice, "solo abstenciones");
            if (std::string(dice) == "abstenciones")
                CHECK(acta(s).find("No se aprobó: no hubo votos a favor ni en contra, y hubo 3 abstenciones.") != std::string::npos && acta(s).find("Atención") == std::string::npos,
                      "el acta lo dice, sin falsa alarma");
        }
    }
    { // 24 (decidido): con la asamblea empezada, sumar desde la puerta lo confirma la ventana; marcar una llegada, no
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto\nCaro"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir");
        s.m.deAfuera = true, s.m.porTelefono = true;
        CHECK(s("agregar", {{"nombre", "Zoe"}}) && s.d["miembros"].size() == 3 && s.d["pedido"].is_object(), "Zoe queda pedida, no en la lista");
        CHECK(s.v()["privado"]["pedido"]["texto"].get<std::string>().find("sumar a «Zoe» a la lista") != std::string::npos, "y se dice qué");
        CHECK(s("llego", {{"id", "m3"}}) && s.d["miembros"][2]["presente"] == true, "la llegada de Caro, sin confirmar");
        s.m.deAfuera = false, s.m.porTelefono = false;
        CHECK(s("pedido", {{"si", true}}) && s.d["miembros"].size() == 4, "confirmada en la ventana, está");
    }
    { // 6: el mínimo de cinco cuenta personas, no boletas
        Sesion s("acreditacion");
        s("cargar", {{"texto", "1;Ana\n2;Beto\n3;Caro\n4;Dora\n5;Eva"}});
        s("asunto", {{"titulo", "Echar"}, {"secreta", true}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("constituir");
        json v = cerrada(50, 4, 1, 0, 5, 5, s.v()["privado"]["asuntos"][0]["regla"]);
        v["secreta"] = true, v["decision"] = {{"veredicto", "aprobado"}};
        v["quienes"] = {{{"nombre", "Ana (1)"}}, {{"nombre", "Beto (2)"}}, {{"nombre", "Caro (3)"}, {"por", "Ana"}}, {{"nombre", "Dora (4)"}, {"por", "Ana"}}, {{"nombre", "Eva (5)"}, {"por", "Ana"}}};
        CHECK(s("votacion", {{"votacion", firmada(v)}}) && s.v()["asuntos"][0]["repartoReservado"] == true, "dos personas, cinco boletas: sin reparto");
    }
    { // 23: candidatos repetidos o de más
        Sesion s("acreditacion");
        json once = json::array();
        for (int i = 1; i <= 10; ++i) once.push_back("Lista " + std::to_string(i));
        CHECK(!s("asunto", {{"titulo", "Consejo"}, {"tipo", "eleccion"}, {"opciones", once}}), "diez candidatos y el blanco no entran en la urna");
        CHECK(!s("asunto", {{"titulo", "Presidente"}, {"tipo", "eleccion"}, {"opciones", {"Ana", "ana", "Beto"}}}), "repetidos, no");
        CHECK(s("asunto", {{"titulo", "Presidente"}, {"tipo", "eleccion"}, {"opciones", {"García, Marta", "Beto"}}}), "con coma en el nombre, sí");
    }
    { // 24: la votación que no entra al acta queda a la vista; el reloj atrasado no la descarta sola
        Sesion s("acreditacion");
        s("cargar", {{"texto", "Ana\nBeto"}}), s("llego", {{"id", "m1"}}), s("llego", {{"id", "m2"}}), s("asunto", {{"titulo", "Obra"}}), s("constituir");
        json v = cerrada(50, 2, 0, 0, 2, 2, s.v()["privado"]["asuntos"][0]["regla"]);
        CHECK(s("no_entro", {{"votacion", v}, {"error", "algo"}}) && s.v()["privado"]["avisos"].dump().find("no_entro") != std::string::npos, "se ve");
        CHECK(s("reintentar") && veredicto(s, 0) == "aprobado" && s.d["noEntro"].is_null(), "y se reintenta");
        Sesion t("acreditacion");
        t("cargar", {{"texto", "Ana\nBeto"}}), t("ensayo", {{"si", true}}), t("llego", {{"id", "m1"}}), t("llego", {{"id", "m2"}}), t("asunto", {{"titulo", "Obra"}}), t("constituir");
        CHECK(t("votacion", {{"votacion", cerrada(20, 2, 0, 0, 2, 2, t.v()["privado"]["asuntos"][0]["regla"])}}), "en el ensayo");
        t.m.ahoraMs += 1000;
        CHECK(t("todos_afuera"), "se termina");
        CHECK(t("votacion", {{"votacion", cerrada(20, 2, 0, 0, 2, 2, t.v()["privado"]["asuntos"][0]["regla"])}}), "la del ensayo, por su huella, se descarta");
        json atrasada = cerrada(30, 2, 0, 0, 2, 2, t.v()["privado"]["asuntos"][0]["regla"]);
        CHECK(!t("votacion", {{"votacion", atrasada}}), "una distinta con la hora de antes, se avisa");
    }
}
} // namespace

int main() {
    adversarial();
    equivocaciones();
    repetir();
    losDeEjemplo();
    consorcio();
    planilla();
    poderes();
    mayorias();
    doble();
    secretaPorCoeficiente();
    pocosVotosSecretos();
    loVotadoNoSeToca();
    deshacerNoPasaLoVotado();
    deAfuera();
    terminadaNoCambia();
    elBotonGrande();
    aMano();
    segundaVuelta();
    abiertaPorError();
    laBase();
    aDistancia();
    convocar();
    enLaEscena();
    actaYPrivacidad();
    return fin();
}
