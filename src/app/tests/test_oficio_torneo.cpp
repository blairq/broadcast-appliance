// test_oficio_torneo.cpp — llaves de cualquier tamaño, grupos, tablas, partido en juego y horarios
#include "OficioPrueba.hpp"

#include <map>
#include <set>
#include <tuple>

namespace {
json nombresDe(int n) {
    json e = json::array();
    for (int i = 1; i <= n; ++i)
        e.push_back("Equipo " + std::to_string(i));
    return e;
}
json partidoN(const json& v, int n) {
    for (const auto& r : v["rondas"])
        for (const auto& p : r["partidos"])
            if (p["n"] == n) return p;
    for (const auto& g : v["grupos"])
        for (const auto& p : g["partidos"])
            if (p["n"] == n) return p;
    return v["tercero"].is_object() && v["tercero"]["n"] == n ? v["tercero"] : json(nullptr);
}
bool resultado(Sesion& s, int n, int l, int v, json mas = json::object()) {
    mas["id"] = partidoN(s.v(), n)["id"];
    mas["tantosLocal"] = l, mas["tantosVisitante"] = v;
    return s("resultado", mas);
}

void llaveDeOcho() {
    Sesion s("torneo");
    CHECK(s("armar", {{"nombre", "Copa"}, {"equipos", nombresDe(8)}}), "se arma con ocho");
    json v = s.v();
    CHECK(v["rondas"].size() == 3 && v["rondas"][0]["partidos"].size() == 4, "cuartos, semis y final");
    CHECK(v["rondas"][0]["nombre"] == "Cuartos de final" && v["rondas"][2]["nombre"] == "Final",
          "los nombres de las rondas");
    CHECK(v["rondas"][1]["partidos"][0]["localTexto"] == "Ganador del partido 1",
          "la semi dice de dónde sale");
    CHECK(v["rondas"][0]["partidos"][0]["sigue"]["partido"] == v["rondas"][1]["partidos"][0]["id"],
          "el 1 sigue en la primera semi");
    CHECK(partidoN(v, 7)["id"] == v["tercero"]["id"] &&
              partidoN(v, 8)["id"] == v["rondas"][2]["partidos"][0]["id"],
          "el tercer puesto va antes que la final");
    CHECK(!resultado(s, 5, 1, 0), "la semi no se carga sin saber quiénes juegan");
    CHECK(resultado(s, 1, 2, 0) && resultado(s, 2, 0, 1), "dos cuartos");
    CHECK(!resultado(s, 3, 1, 1), "empate en la llave pide penales");
    CHECK(partidoN(s.v(), 3)["estado"] == "pendiente", "y no queda a medio cargar");
    CHECK(resultado(s, 3, 1, 1, {{"penalesLocal", 3}, {"penalesVisitante", 4}}), "con penales sí");
    CHECK(partidoN(s.v(), 3)["ganador"] == "visitante", "gana el de los penales");
    CHECK(resultado(s, 4, 3, 1) && resultado(s, 5, 0, 2) && resultado(s, 6, 1, 0), "hasta las semis");
    v = s.v();
    CHECK(v["campeon"].is_null() && v["tercero"]["local"].is_string(),
          "el tercer puesto ya tiene a los que perdieron");
    CHECK(!resultado(s, 1, 0, 2) && partidoN(s.v(), 1)["tantosLocal"] == 2,
          "corregir el 1 cambiaría una semi jugada: no deja");
    CHECK(resultado(s, 1, 5, 0), "corregir los tantos sin cambiar al ganador, sí");
    CHECK(!s("armar", {{"equipos", nombresDe(4)}}), "rearmar con resultados pide confirmar");
    CHECK(resultado(s, 8, 0, 1) && s.v()["campeon"] == partidoN(s.v(), 8)["visitante"], "hay campeón");
    CHECK(s("borrar_resultado", {{"id", partidoN(s.v(), 8)["id"]}}) && s.v()["campeon"].is_null(),
          "borrar la final deja sin campeón");
    CHECK(!s("borrar_resultado", {{"id", partidoN(s.v(), 1)["id"]}}),
          "borrar uno del que depende otro jugado, no");
}

void llavesDeCualquierTamano() {
    for (int n = 2; n <= 33; ++n) {
        Sesion s("torneo");
        CHECK(s("armar", {{"equipos", nombresDe(n)}, {"tercerPuesto", false}}), "se arma");
        int jugados = 0;
        for (int i = 1; i < 200 && s.v()["campeon"].is_null(); ++i, ++jugados)
            CHECK(resultado(s, i, 2, 1), "se juega en el orden de los números");
        CHECK(jugados == n - 1 && s.v()["campeon"].is_string(), "se juegan n-1 partidos y sale un campeón");
    }
}

void grupos() {
    for (const auto& [n, g, c] : std::vector<std::tuple<int, int, int>>{
             {8, 2, 2}, {16, 4, 2}, {12, 3, 2}, {12, 4, 1}, {9, 3, 1}, {32, 8, 2}, {12, 2, 4}}) {
        Sesion s("torneo");
        CHECK(
            s("armar", {{"equipos", nombresDe(n)}, {"formato", "grupos"}, {"grupos", g}, {"clasifican", c}}),
            "grupos y llave");
        // Ningún cruce de la primera ronda es entre dos del mismo grupo.
        for (const auto& p : s.d["partidos"])
            if (p["fase"] == "llave" && p["local"].contains("grupo") && p["visitante"].contains("grupo"))
                CHECK(p["local"]["grupo"] != p["visitante"]["grupo"], "no se cruzan dos del mismo grupo");
    }
    Sesion s("torneo");
    CHECK(s("armar", {{"equipos", "Norte; NOR; #112233\nSur\nEste\nOeste\nCentro\nValle\nRío\nMonte"},
                      {"formato", "grupos"},
                      {"grupos", 2}}),
          "equipos por texto");
    json v = s.v();
    CHECK(v["equipos"][0]["sigla"] == "NOR" && v["equipos"][0]["color"] == "#112233" &&
              v["equipos"][6]["sigla"] == "RÍO",
          "siglas y colores");
    CHECK(v["grupos"].size() == 2 && v["grupos"][0]["partidos"].size() == 6, "todos contra todos");
    CHECK(v["rondas"][0]["partidos"][0]["localTexto"] == "1.º del grupo A" &&
              v["rondas"][0]["partidos"][0]["visitanteTexto"] == "2.º del grupo B",
          "los cruces");
    for (int i = 1; i <= 12; ++i)
        CHECK(resultado(s, i, i % 3, 1), "los de grupo pueden empatar");
    v = s.v();
    int pts = 0, dif = 0;
    for (const auto& f : v["grupos"][0]["tabla"])
        pts += f["pts"].get<int>(), dif += f["dif"].get<int>();
    CHECK(dif == 0 && pts >= 12 && pts <= 18, "las diferencias suman cero");
    CHECK(v["rondas"][0]["partidos"][0]["local"] == v["grupos"][0]["tabla"][0]["equipo"],
          "el primero del A ya está en la semi");
}

void desempate() {
    Sesion s("torneo");
    s("armar", {{"equipos", json::array({"Uno", "Dos", "Tres"})}, {"formato", "liga"}});
    for (int i = 1; i <= 3; ++i)
        resultado(s, i, 1, 1);
    json v = s.v();
    CHECK(v["grupos"][0]["tabla"][0]["empatado"] == true && v["campeon"].is_null(),
          "los tres iguales: no se inventa un campeón");
    CHECK(s("desempatar", {{"id", "e3"}}) && s.v()["campeon"] == "e3", "el sorteo lo define");
}

void enVivo() {
    Sesion s("torneo");
    s("armar", {{"equipos", json::array({"Los Ceibos", "La Ribera", "San Martín del Sur", "Unión"})}});
    json v = s.v();
    CHECK(v["equipos"][0]["sigla"] == "CEI" && v["equipos"][1]["sigla"] == "RIB" &&
              v["equipos"][2]["sigla"] == "SMD",
          "siglas de varias palabras");
    CHECK(v["privado"]["proximo"] == partidoN(v, 1)["id"], "el próximo es el 1");
    CHECK(!s("tanto", {{"lado", "local"}}), "sin partido en juego no hay goles");
    const json antes = s.o->rotulos(v);
    CHECK(antes[0]["grafico"] == "marcador" && antes[0]["valores"].empty() && antes[0]["deEjemplo"]["local"] == "CEI" &&
              antes[0]["deEjemplo"]["golesLocal"] == 0,
          "antes de empezar, los que siguen en lugar de los de ejemplo");
    CHECK(s("jugar", {{"id", v["privado"]["proximo"]}}) && s("tiempo", {{"tiempo", "1T"}}), "arranca");
    s.m.ahoraMs += 22 * 60000 + 5000;
    CHECK(s("tanto", {{"lado", "local"}, {"quien", "9 Gómez"}}), "gol");
    v = s.v();
    CHECK(partidoN(v, 1)["tantos"][0]["minuto"] == "23", "a los 23");
    CHECK(s.rotulo("marcador")["golesLocal"] == 1 && s.rotulo("marcador")["tiempo"] == "1T 23'" &&
              s.rotulo("marcador")["local"] == "CEI",
          "el marcador lo dice");
    CHECK(s("tiempo", {{"tiempo", "ET"}}) && s.rotulo("marcador")["tiempo"] == "ET",
          "en el entretiempo el reloj para");
    s.m.ahoraMs += 15 * 60000;
    CHECK(s("tiempo", {{"tiempo", "2T"}}), "segundo tiempo");
    s.m.ahoraMs += 60000;
    CHECK(s.rotulo("marcador")["tiempo"] == "2T 47'", "que arranca en 45");
    CHECK(s("tanto", {{"lado", "visitante"}}) && !s("tiempo", {{"tiempo", "Final"}}),
          "1 a 1 en una llave: no termina sin penales");
    CHECK(s("quitar_tanto", {{"lado", "visitante"}}) && s("tiempo", {{"tiempo", "Final"}}),
          "era un error: se quita y termina");
    v = s.v();
    CHECK(v["enJuego"].is_null() && partidoN(v, 1)["estado"] == "final" && partidoN(v, 4)["local"] == "e1",
          "gana y pasa a la final");
    CHECK(s.rotulo("marcador")["tiempo"] == "Final", "el marcador queda con el final hasta elegir otro");
    CHECK(json::parse(s.rotulo("llave")["llave"].get<std::string>()).size() == 2, "la llave para el gráfico");
    CHECK(!publico(s.v()).contains("privado"), "lo privado no sale");
}

void calendario() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(8)}, {"formato", "grupos"}, {"grupos", 2}});
    CHECK(s("horarios", {{"dia", "2026-10-31"},
                         {"desde", "09:00"},
                         {"cadaMin", 60},
                         {"hasta", "18:00"},
                         {"lugares", {"Cancha 1", "Cancha 2"}}}),
          "se reparte");
    std::map<std::string, std::set<std::string>> juegan;
    std::map<std::string, std::string> cuando;
    const json v = s.v();
    for (int n = 1; n <= 16; ++n) {
        const json p = partidoN(v, n);
        const std::string h = p["dia"].get<std::string>() + " " + p["hora"].get<std::string>();
        cuando[p["id"]] = h;
        for (const char* l : {"local", "visitante"})
            if (p[l].is_string()) CHECK(juegan[h].insert(p[l]).second, "nadie juega dos partidos a la vez");
    }
    CHECK(cuando[v["rondas"][1]["partidos"][0]["id"]] > cuando[v["rondas"][0]["partidos"][1]["id"]],
          "la final después de las semis");
    CHECK(!s("horarios", {{"dia", "31/10"}, {"desde", "09:00"}}), "el día mal escrito se dice");
}

/// Un sábado de inferiores: menores en cancha, atraso, lluvia, y lo que se pasa a la noche.
void sabadoDeInferiores() {
    Sesion s("torneo");
    s("armar", {{"equipos", json::array({"Unión Sur", "Norte", "Racing", "Villa Luro"})}, {"minutos", 25}});
    s("horarios", {{"dia", "2026-10-24"}, {"desde", "15:00"}, {"cadaMin", 70}});
    CHECK(s("jugadores", {{"id", "e1"}, {"texto", "9 Martina\n10\tJulia\nSofía"}}), "la lista pegada");
    CHECK(s.v()["privado"]["jugadores"]["e1"][1]["nombre"] == "Julia", "número y nombre");
    s.m.transmiteDesdeMs = s.m.ahoraMs - 65000;
    CHECK(s("siguiente", {{"arranca", true}}) && s.v()["privado"]["reloj"]["corre"] == true,
          "un toque y arranca");
    CHECK(!s("siguiente"), "con uno en juego, no pasa al que sigue");
    s("tanto", {{"lado", "local"}});
    CHECK(s("quien", {{"quien", "9"}}), "lo hizo la 9");
    json v = s.v();
    const std::string id = v["enJuego"];
    CHECK(partidoN(v, 1)["tantos"][0]["quien"] == "Nº 9" && v["goleadores"][0]["quien"] == "Nº 9",
          "el público ve el número");
    CHECK(publico(v).dump().find("Martina") == std::string::npos &&
              s.o->rotulos(v).dump().find("Martina") == std::string::npos,
          "el nombre de una menor no sale ni en la página ni en la imagen");
    CHECK(v["privado"]["tantos"][id][0]["nombre"] == "9 Martina", "el operador sí lo ve");
    s("quien", {{"quien", "Sofía"}});
    CHECK(partidoN(s.v(), 1)["tantos"][0]["quien"] == "", "un nombre sin número tampoco sale");
    s("ajustes", {{"mostrarNombres", true}});
    s("quien", {{"quien", "9"}});
    CHECK(partidoN(s.v(), 1)["tantos"][0]["quien"] == "Martina", "si se autorizó, sale");
    // El gol en contra suma para uno y no cuenta como gol de nadie.
    s("tanto", {{"lado", "visitante"}, {"quien", "9"}, {"tipo", "en_contra"}});
    v = s.v();
    CHECK(partidoN(v, 1)["tantosVisitante"] == 1 && v["goleadores"].size() == 1 &&
              v["goleadores"][0]["goles"] == 1,
          "en contra no es del goleador");
    CHECK(s.rotulo("resultado")["autoresVisitante"].get<std::string>().rfind("Martina", 0) == 0,
          "y dice que fue la del otro equipo");
    s("tarjeta", {{"lado", "local"}, {"color", "amarilla"}, {"quien", "10"}});
    CHECK(s.v()["privado"]["sanciones"][0]["nombre"] == "10 Julia", "las tarjetas para la liga");
    CHECK(publico(s.v()).dump().find("amarilla") == std::string::npos, "las tarjetas no se publican");
    // El reloj, que alguien largó tarde.
    s.m.ahoraMs += 10 * 60000;
    CHECK(s("reloj", {{"sumaSeg", 60}}) && s.v()["privado"]["reloj"]["jugadoMs"] == 11 * 60000,
          "un minuto más");
    CHECK(s("reloj", {{"sumaSeg", -3600}}) && s.v()["privado"]["reloj"]["jugadoMs"] == 0,
          "nunca menos de cero");
    // Se larga a llover: queda para otro día con lo jugado, y no se ofrece como el que sigue.
    CHECK(s("suspender", {{"motivo", "Lluvia"}}), "se suspende");
    v = s.v();
    CHECK(v["enJuego"].is_null() && partidoN(v, 1)["motivo"] == "Lluvia" && v["privado"]["proximo"] != id,
          "el que sigue es otro");
    CHECK(s("correr", {{"minutos", 30}}) && partidoN(s.v(), 2)["hora"] == "16:40",
          "vamos media hora atrasados");
    CHECK(!s("correr", {{"minutos", 600}}) && partidoN(s.v(), 2)["hora"] == "16:40", "no se pasa de día");
    CHECK(s("partido", {{"id", id}, {"dia", "2026-10-31"}, {"hora", "10:00"}}) &&
              partidoN(s.v(), 1)["motivo"] == "",
          "con fecha nueva vuelve a la lista");
    CHECK(!s("partido", {{"id", id}, {"video", "javascript:x"}}), "el video es un enlace https");
    CHECK(s("jugar", {{"id", id}}) && partidoN(s.v(), 1)["tantosLocal"] == 1, "sigue desde donde estaba");
    // El árbitro corrige: el gol que sobra se va también de la lista.
    CHECK(s("resultado", {{"id", id}, {"tantosLocal", 0}, {"tantosVisitante", 1}}), "corregido");
    CHECK(partidoN(s.v(), 1)["tantos"].size() == 1, "queda el que vale");
    s.m.ahoraMs += 3600000;
    s("siguiente", {{"arranca", true}});
    CHECK(partidoN(s.v(), 1)["vivoSeg"] == 65 && partidoN(s.v(), 1)["tantos"][0]["vivoSeg"] == 65 &&
              partidoN(s.v(), 1)["videoSeg"].is_null(),
          "la página abre el video en el partido o en el gol; sin grabación, no inventa");
    {
        Sesion g("torneo");
        g("armar", {{"equipos", json::array({"Norte", "Sur"})}});
        g.m.grabaDesdeMs = g.m.ahoraMs - 40000;
        g("siguiente", {{"arranca", true}});
        g.m.ahoraMs += 600000;
        g("resultado", {{"id", g.v()["enJuego"]}, {"tantosLocal", 1}, {"tantosVisitante", 0}});
        const json x = g.v()["privado"]["partes"];
        CHECK(x.size() == 1 && x[0]["titulo"] == "Norte - Sur" && x[0]["desde_ms"] == g.m.ahoraMs - 660000 &&
                  x[0]["hasta_ms"] == g.m.ahoraMs + 30000,
              "de dónde a dónde va cada partido en la grabación");
    }
    CHECK(s.v()["privado"]["capitulos"] ==
              "0:00 Comienzo\n1:05 Unión Sur - Villa Luro\n1:11:05 Norte - Racing",
          "los minutos para la descripción de YouTube");
    CHECK(s.o->rotulos(s.v()).size() == 6, "marcador, resultado, posiciones, fixture y la llave, también la del plugin");
}

/// Los partidos de una liga (una copia: `v()` es un temporal).
json deLiga(const Sesion& s) { return s.v()["grupos"][0]["partidos"]; }

/// Una liga de todos los sábados, a dos ruedas.
void ligaDeSabados() {
    Sesion s("torneo");
    CHECK(s("armar", {{"equipos", nombresDe(5)}, {"formato", "liga"}, {"vueltas", 2}}), "ida y vuelta");
    CHECK(s.v()["privado"]["total"] == 20, "veinte partidos");
    std::set<std::string> cruces;
    for (const auto& p : deLiga(s))
        CHECK(cruces.insert(p["local"].get<std::string>() + p["visitante"].get<std::string>()).second,
              "la vuelta es en la otra cancha");
    CHECK(s("horarios", {{"dia", "2026-10-24"},
                         {"desde", "15:00"},
                         {"cadaMin", 60},
                         {"fechaPorDia", true},
                         {"cadaDias", 7}}),
          "una fecha por sábado");
    std::map<std::string, std::map<std::string, int>> porDia;
    for (const auto& p : deLiga(s))
        for (const char* l : {"local", "visitante"})
            ++porDia[p["dia"]][p[l]];
    CHECK(porDia.size() == 10 && porDia.count("2026-10-31") == 1, "diez sábados seguidos");
    for (const auto& [dia, quienes] : porDia)
        for (const auto& [e, n] : quienes)
            CHECK(n == 1, "cada equipo, una vez por fecha");

    // El reglamento: dos puntos por ganar, y primero lo jugado entre ellos.
    Sesion r("torneo");
    r("armar", {{"equipos", json::array({"Uno", "Dos", "Tres", "Cuatro"})}, {"formato", "liga"}});
    const auto cargar = [&](const char* l, const char* v, int gl, int gv) {
        for (const auto& p : deLiga(r)) {
            if (p["local"] == l && p["visitante"] == v)
                return r("resultado", {{"id", p["id"]}, {"tantosLocal", gl}, {"tantosVisitante", gv}});
            if (p["local"] == v && p["visitante"] == l)
                return r("resultado", {{"id", p["id"]}, {"tantosLocal", gv}, {"tantosVisitante", gl}});
        }
        return false;
    };
    CHECK(cargar("e1", "e2", 1, 0) && cargar("e1", "e3", 0, 1) && cargar("e2", "e3", 9, 0),
          "tres resultados");
    CHECK(cargar("e1", "e4", 1, 0) && cargar("e2", "e4", 1, 0) && cargar("e3", "e4", 0, 1),
          "y los otros tres");
    CHECK(r.v()["grupos"][0]["tabla"][0]["equipo"] == "e2", "por diferencia, el de los nueve goles");
    CHECK(r("ajustes", {{"desempate", "entre"}, {"puntos", {{"gana", 2}, {"empata", 1}, {"pierde", 0}}}}),
          "reglamento");
    CHECK(r.v()["grupos"][0]["tabla"][0]["equipo"] == "e1" && r.v()["grupos"][0]["tabla"][0]["pts"] == 4,
          "entre ellos, el que le ganó");

    // En una sola cancha, con lugar para elegir, nadie juega dos seguidos.
    Sesion u("torneo");
    u("armar", {{"equipos", nombresDe(6)}, {"formato", "liga"}});
    u("horarios", {{"dia", "2026-10-24"}, {"desde", "08:00"}, {"cadaMin", 30}, {"hasta", "23:00"}});
    std::map<std::string, json> porHora;
    for (const auto& p : deLiga(u))
        porHora[p["hora"]] = p;
    int seguidos = 0, n = 0;
    const json* antes = nullptr;
    for (const auto& [h, p] : porHora) {
        CHECK(p["n"] == ++n, "los números siguen al horario");
        if (antes != nullptr)
            for (const char* a : {"local", "visitante"})
                for (const char* b : {"local", "visitante"})
                    seguidos += p[a] == (*antes)[b] ? 1 : 0;
        antes = &p;
    }
    CHECK(porHora.size() == 15 && seguidos <= 1, "se descansa entre partido y partido");
    CHECK(u("jugadores", {{"id", "e2"}, {"texto", "7 Ana"}}) &&
              u("armar", {{"formato", "grupos"}, {"grupos", 2}}),
          "cambiar cómo se juega no pide los equipos de nuevo");
    CHECK(u.v()["privado"]["jugadores"]["e2"][0]["nombre"] == "Ana" && u.v()["equipos"].size() == 6,
          "ni pierde a los jugadores");
}

/// La llave a dos partidos: se suman, y la final es a uno.
void idaYVuelta() {
    Sesion s("torneo");
    CHECK(s("armar", {{"equipos", nombresDe(4)}, {"idaYVuelta", true}, {"tercerPuesto", false}}), "se arma");
    json v = s.v();
    CHECK(v["privado"]["total"] == 5 && v["rondas"][0]["idas"].size() == 2 && v["rondas"][1]["idas"].empty(),
          "dos semis a dos partidos y la final a uno");
    const json vuelta = v["rondas"][0]["partidos"][0];
    const std::string idVuelta = vuelta["id"], idIda = vuelta["ida"];
    const json ida = v["rondas"][0]["idas"][0];
    CHECK(ida["id"] == idIda && ida["local"] == vuelta["visitante"] && ida["visitante"] == vuelta["local"],
          "la ida es en la otra cancha");
    CHECK(v["privado"]["proximo"] == idIda && !s("jugar", {{"id", idVuelta}}), "la vuelta espera a la ida");
    CHECK(s("horarios", {{"dia", "2026-10-24"}, {"desde", "15:00"}, {"fechaPorDia", true}, {"cadaDias", 7}}),
          "se reparte");
    v = s.v();
    CHECK(v["rondas"][0]["idas"][0]["dia"] == "2026-10-24" &&
              v["rondas"][0]["partidos"][0]["dia"] == "2026-10-31" &&
              v["rondas"][1]["partidos"][0]["dia"] == "2026-11-07",
          "ida, vuelta y final, cada una su sábado");
    CHECK(s("resultado", {{"id", idIda}, {"tantosLocal", 2}, {"tantosVisitante", 1}}), "la ida, 2 a 1");
    v = s.v();
    CHECK(v["rondas"][0]["partidos"][0]["ganador"].is_null() &&
              v["rondas"][0]["partidos"][0]["global"]["visitante"] == 2,
          "todavía no pasó nadie; se ve cómo va la serie");
    CHECK(!s("resultado", {{"id", idVuelta}, {"tantosLocal", 1}, {"tantosVisitante", 0}}),
          "2 a 2 en la suma: faltan los penales");
    CHECK(s("resultado", {{"id", idVuelta}, {"tantosLocal", 3}, {"tantosVisitante", 1}}), "la vuelta, 3 a 1");
    v = s.v();
    CHECK(v["rondas"][0]["partidos"][0]["ganador"] == "local" &&
              v["rondas"][1]["partidos"][0]["local"] == vuelta["local"],
          "4 a 3: pasa a la final");
    CHECK(!s("resultado", {{"id", idIda}, {"tantosLocal", 3}, {"tantosVisitante", 1}}),
          "corregir la ida no puede dejar la serie empatada");
    CHECK(!s("borrar_resultado", {{"id", idIda}}), "ni borrarse con la vuelta jugada");
    const json r = json::parse(s.rotulo("llave")["llave"].get<std::string>());
    CHECK(r[0]["p"][0]["tl"] == 4 && r[0]["p"][0]["tv"] == 3, "el árbol muestra la suma");
    Sesion libre("torneo");
    libre("armar", {{"equipos", nombresDe(3)}, {"idaYVuelta", true}});
    CHECK(libre.v()["rondas"][0]["idas"].size() == 1, "el que pasa libre no juega ida");
}

/// Cómo se ve la llave: un solo lugar para la imagen y la página.
void arbol() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(8)}});
    s.m.tema = "ladrillo";
    json v = s.v();
    CHECK(v["arbol"]["colores"].is_null() && s.rotulo("llave")["fondo"] == "#fffcfa",
          "de fábrica sigue el tema de la ventana");
    CHECK(s("arbol", {{"tema", "pizarra"}}) && s.v()["arbol"]["colores"]["fondo"] == "#16181d" &&
              s.rotulo("llave")["fondo"] == "#16181d",
          "o el suyo, igual en la imagen y en la página");
    CHECK(!s("arbol", {{"tema", "fucsia"}}) && !s("arbol", {{"fondo", "rojo"}}) &&
              !s("arbol", {{"forma", "x"}}),
          "lo que no existe se dice");
    CHECK(s("arbol", {{"tema", "propio"}, {"fondo", "#ffffff"}, {"acento", "#ffff00"}}),
          "los colores del club");
    CHECK(s.rotulo("llave")["tinta"] == "#111111" && s.rotulo("llave")["fuerte"] == "#111111",
          "amarillo sobre blanco no se lee: los tantos van en negro");
    CHECK(s.v()["arbol"]["forma"] == "derecha", "ocho equipos entran de corrido");
    CHECK(s("arbol", {{"desde", 1}, {"forma", "centro"}}) &&
              json::parse(s.rotulo("llave")["llave"].get<std::string>()).size() == 2,
          "desde las semifinales");
    CHECK(s("arbol", {{"resaltar", "e1"}}) && s.v()["arbol"]["resaltados"].size() == 1,
          "el camino de un equipo");
    CHECK(!s("arbol", {{"resaltar", "p99"}}), "que exista");
    CHECK(s("equipo", {{"id", "e1"}, {"escudo", "logo-1.png"}}) &&
              s.v()["equipos"][0]["escudo"] == "logo-1.png",
          "el escudo");
    CHECK(!s("equipo", {{"id", "e1"}, {"escudo", "../clave.png"}}) &&
              !s("equipo", {{"id", "e1"}, {"escudo", "a.exe"}}),
          "es una imagen de la carpeta del evento");
    s("arbol", {{"desde", 0}});
    CHECK(json::parse(s.rotulo("llave")["llave"].get<std::string>())[0]["p"][0]["el"] == "logo-1.png",
          "va en el árbol");
    CHECK(s.rotulo("llave")["tercero"] != "" && s("arbol", {{"tercero", false}}) &&
              s.rotulo("llave")["tercero"] == "",
          "el tercer puesto se puede sacar");
    Sesion g("torneo");
    g("armar", {{"equipos", nombresDe(16)}});
    CHECK(g.v()["arbol"]["forma"] == "centro", "dieciséis se ven mejor de los dos lados");
    CHECK(completar(*g.o, {{"nombre", "Viejo"}}).contains("arbol"), "un archivo de antes no rompe nada");
}

} // namespace

std::string s_llave(Sesion& s) { return s.rotulo("llave")["llave"]; }

void seRetira() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(8)}});
    CHECK(resultado(s, 1, 2, 0) && resultado(s, 2, 1, 0), "dos jugados");
    const json tercero = partidoN(s.v(), 3), primero = partidoN(s.v(), 1);
    CHECK(s("retirar", {{"id", tercero["local"]}}), "se retira uno del tercero");
    json p = partidoN(s.v(), 3);
    CHECK(p["estado"] == "final" && p["ganador"] == "visitante" && p["tantosVisitante"] == 3,
          "pasa el rival");
    CHECK(p["motivo"].get<std::string>().rfind("Se retiró Equipo", 0) == 0, "con el motivo a la vista");
    CHECK(partidoN(s.v(), 1)["tantosLocal"] == 2 && partidoN(s.v(), 1)["ganador"] == primero["ganador"],
          "lo jugado no cambia");
    CHECK(s.v()["privado"]["jugados"] == 3, "cuenta como jugado");
    CHECK(!resultado(s, 3, 1, 0), "no se le carga un resultado");
    CHECK(s.v()["privado"]["proximo"] != p["id"], "ni es el que sigue");
    // Se baja uno que ya había pasado: gana quien le toque.
    CHECK(s("retirar", {{"id", primero["local"]}}), "se retira uno que ya ganó");
    CHECK(partidoN(s.v(), 1)["ganador"] == "local", "ese lo ganó en la cancha");
    CHECK(s.v()["rondas"][1]["partidos"][0]["ganador"] == "visitante" ||
              s.v()["rondas"][1]["partidos"][1]["ganador"] == "visitante" ||
              s.v()["rondas"][1]["partidos"][0]["ganador"] == "local",
          "el rival de la semifinal pasa");
    CHECK(s("retirar", {{"id", tercero["local"]}, {"vuelve", true}}), "vuelve");
    CHECK(partidoN(s.v(), 3)["estado"] == "pendiente", "y su partido se juega");

    Sesion g("torneo");
    g("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    resultado(g, 1, 1, 1);
    g("retirar", {{"id", "e4"}});
    int ganados = 0;
    const json tabla = g.v()["grupos"][0]["tabla"]; // de una vista propia: la del for ya no existiría
    for (const auto& f : tabla)
        ganados += f["g"].get<int>();
    CHECK(ganados >= 2, "en la tabla, los rivales suman");
}

/// El que se baja con los grupos sin terminar no pasa: entra el que sigue. Con los grupos cerrados, su rival
/// pasa.
void seRetiraEnGrupos() {
    const auto cruce = [](const json& v, int cual) { return v["rondas"][0]["partidos"][cual]; };
    const auto deGrupos = [](Sesion& s, bool todos) {
        s("armar", {{"equipos", nombresDe(8)},
                    {"formato", "grupos"},
                    {"grupos", 2},
                    {"clasifican", 2},
                    {"tercero", true}});
        const json tabla = s.v()["grupos"][0]["tabla"];
        const std::string primero = tabla[0]["equipo"];
        int suyos = 0;
        const json grupos = s.v()["grupos"];
        for (const auto& g : grupos)
            for (const auto& p : g["partidos"]) {
                const bool suyo = p["local"] == primero || p["visitante"] == primero;
                if (suyo && ++suyos == 3 && !todos) continue;
                resultado(s, p["n"], p["visitante"] == primero ? 0 : 3, p["visitante"] == primero ? 3 : 0);
            }
        return primero;
    };
    Sesion a("torneo");
    const std::string baja = deGrupos(a, false);
    CHECK(a.v()["grupos"][0]["tabla"][0]["equipo"] == baja, "iba primero");
    CHECK(a("retirar", {{"id", baja}}), "se baja antes del tercer partido");
    json v = a.v();
    CHECK(v["grupos"][0]["tabla"][3]["equipo"] == baja && v["grupos"][0]["tabla"][3]["clasifica"] == false,
          "queda al final");
    CHECK(v["grupos"][0]["tabla"][1]["clasifica"] == true, "clasifican los dos que siguen");
    for (int i = 0; i < 2; ++i)
        CHECK(cruce(v, i)["estado"] == "pendiente" && cruce(v, i)["local"] != baja &&
                  cruce(v, i)["visitante"] != baja,
              "las semifinales se juegan");
    CHECK(a("retirar", {{"id", baja}, {"vuelve", true}}) && a.v()["grupos"][0]["tabla"][0]["equipo"] == baja,
          "si vuelve, recupera su lugar");

    Sesion b("torneo");
    const std::string pasa = deGrupos(b, true);
    CHECK(b("retirar", {{"id", pasa}}), "se baja ya clasificado");
    v = b.v();
    const json suya =
        cruce(v, 0)["local"] == pasa || cruce(v, 0)["visitante"] == pasa ? cruce(v, 0) : cruce(v, 1);
    CHECK(suya["estado"] == "final" && suya["retiro"].is_string(), "su semifinal es del rival");
    CHECK(v["tercero"]["estado"] == "pendiente", "el tercer puesto espera a la otra semifinal");
    CHECK(s_llave(b).find("\"m\":\"Se retiró\"") != std::string::npos, "y la escena lo dice");
}

void cambianLosEquipos() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(5)}, {"tercerPuesto", false}});
    s("horarios", {{"dia", "2026-10-24"}, {"desde", "09:00"}, {"cadaMin", 50}});
    json v = s.v();
    CHECK(v["privado"]["calendario"]["desde"] == "09:00" && v["privado"]["armado"]["tercerPuesto"] == false,
          "se acuerda de cómo se armó");
    CHECK(s("sumar_equipos", {{"equipos", "Los del Sur"}}) && s.v()["equipos"].size() == 6, "entra uno");
    CHECK(partidoN(s.v(), 1)["hora"] == "09:00" && s.v()["tercero"].is_null(), "igual que antes");
    CHECK(s("quitar_equipo", {{"id", "e2"}}) && s.v()["equipos"].size() == 5, "sale otro");
    s("partido", {{"id", partidoN(s.v(), 1)["id"]}, {"hora", "15:00"}});
    CHECK(s.v()["privado"]["tocados"] == 1, "un horario cambiado a mano");
    CHECK(!s("armar", {{"formato", "eliminacion"}}) && !s("quitar_equipo", {{"id", "e3"}}),
          "no se pierde sin preguntar");
    CHECK(s("armar", {{"formato", "eliminacion"}, {"reemplazar", true}}), "confirmado, sí");
    resultado(s, 1, 1, 0);
    CHECK(!s("quitar_equipo", {{"id", "e3"}}) && !s("sumar_equipos", {{"equipos", "Otro"}}),
          "con algo jugado, no");
}

void definicion() {
    Sesion s("torneo");
    s("armar", {{"equipos", json::array({"Norte", "Sur"})}});
    s("siguiente", {{"arranca", true}});
    const std::string id = s.v()["enJuego"];
    CHECK(!s("tiempo", {{"tiempo", "3E"}}), "no se saltea");
    s("tanto", {{"lado", "local"}});
    CHECK(!s("tiempo", {{"tiempo", "1E"}}) && !s("penal", {{"lado", "local"}}), "no están empatados");
    s("tanto", {{"lado", "visitante"}});
    s("tiempo", {{"tiempo", "2T"}});
    s.m.ahoraMs += 46 * 60000;
    CHECK(partidoN(s.v(), 1)["minuto"] == "90+2", "el tiempo agregado");
    CHECK(s.rotulo("marcador")["tiempo"] == "2T 90+2'", "también en el marcador");
    s("reloj", {{"corre", false}});
    CHECK(s.rotulo("marcador")["tiempo"] == "2T 90+2'", "y con el reloj parado");
    json x = s.v()["privado"]["enVivo"][id];
    CHECK(x["define"] == true && x["extra"] == "1E", "se ofrece el alargue");
    CHECK(s("tiempo", {{"tiempo", "1E"}}), "primer tiempo extra");
    CHECK(s.v()["privado"]["tiempos"] == json::array({"1T", "ET", "2T", "1E", "2E", "Final"}), "son dos");
    CHECK(partidoN(s.v(), 1)["minuto"] == "91", "arranca en los 90");
    s.m.ahoraMs += 60000;
    CHECK(partidoN(s.v(), 1)["minuto"] == "92", "y corre");
    s("tiempo", {{"tiempo", "2E"}});
    CHECK(s.v()["privado"]["enVivo"][id]["extra"] == "", "no hay un tercero");
    CHECK(s("penal", {{"lado", "local"}, {"gol", true}}), "a los penales");
    CHECK(partidoN(s.v(), 1)["tiempo"] == "PEN" && partidoN(s.v(), 1)["penales"]["local"] == 1,
          "se ven de a uno");
    CHECK(s.rotulo("marcador")["tiempo"] == "PEN 1 - 0", "al aire");
    Sesion q("torneo");
    q("armar", {{"equipos", json::array({"Norte", "Sur"})}});
    q("siguiente", {{"arranca", true}});
    q("tiempo", {{"tiempo", "2T"}});
    for (int i = 0; i < 3; ++i)
        q("penal", {{"lado", "local"}, {"gol", true}}), q("penal", {{"lado", "visitante"}, {"gol", false}});
    CHECK(s.v()["privado"]["enVivo"][id]["definida"] == false, "uno a cero no alcanza");
    CHECK(q.v()["privado"]["enVivo"][q.v()["enJuego"].get<std::string>()]["definida"] == true,
          "tres a cero, sí");
    CHECK(!q("penal", {{"lado", "local"}}), "ya está definida");
    CHECK(q("quitar_penal") && q("penal", {{"lado", "visitante"}, {"gol", false}}), "el último se corrige");
    CHECK(q("terminar"), "termina con la tanda");
    CHECK(partidoN(q.v(), 1)["penales"] == json({{"local", 3}, {"visitante", 0}}) &&
              partidoN(q.v(), 1)["ganador"] == "local",
          "y pasa quien la ganó");
}

void sets() {
    Sesion s("torneo");
    s("armar", {{"equipos", json::array({"Norte", "Sur"})}, {"deporte", "voley"}});
    s("siguiente", {{"arranca", true}});
    const auto jugar = [&](int l, int v) {
        for (int i = 0; i < l; ++i)
            s("tanto", {{"lado", "local"}});
        for (int i = 0; i < v; ++i)
            s("tanto", {{"lado", "visitante"}});
    };
    jugar(25, 20);
    json p = partidoN(s.v(), 1);
    CHECK(p["tantosLocal"] == 0 && p["puntos"]["local"] == 25, "los puntos no son el resultado");
    CHECK(s.rotulo("marcador")["tiempo"] == "1S · 25 - 20", "el marcador lleva las dos cosas");
    s("quitar_tanto", {{"lado", "local"}});
    CHECK(partidoN(s.v(), 1)["puntos"]["local"] == 24, "se saca un punto");
    s("tiempo", {{"tiempo", "2S"}});
    jugar(25, 3);
    s("tiempo", {{"tiempo", "3S"}});
    jugar(25, 10);
    CHECK(s.v()["privado"]["enVivo"][s.v()["enJuego"].get<std::string>()]["ultimoSet"] == true,
          "con ese, gana");
    CHECK(s("terminar"), "termina");
    p = partidoN(s.v(), 1);
    CHECK(p["tantosLocal"] == 3 && p["tantosVisitante"] == 0 && p["sets"].size() == 3 &&
              p["sets"][0]["local"] == 24,
          "tres sets, con sus puntos");
}

void dosCanchas() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}});
    s("siguiente", {{"arranca", true}});
    const std::string uno = s.v()["enJuego"], dos = partidoN(s.v(), 2)["id"];
    CHECK(s("jugar", {{"id", dos}, {"otraCancha", true}}), "empieza el de la otra cancha");
    CHECK(s.v()["enJuego"] == uno && s.v()["privado"]["enVivo"].size() == 2,
          "el marcador sigue con el primero");
    s("tanto", {{"id", dos}, {"lado", "local"}});
    CHECK(partidoN(s.v(), 2)["tantosLocal"] == 1 && partidoN(s.v(), 1)["tantosLocal"] == 0,
          "cada uno lo suyo");
    CHECK(s("terminar", {{"id", dos}}) && s.v()["enJuego"] == uno, "y termina solo ese");
}

void queSeDeshace() {
    Mesa s(*buscar("torneo")); // con los pasos, como en el programa
    Momento m;
    const auto hace = [&](const char* accion, const json& a) { return s.hacer(accion, a, m).empty(); };
    const auto ultimo = [&] { return s.vista(m)["privado"]["pasos"][0]; };
    hace("armar", {{"equipos", json::array({"Norte", "Sur"})}});
    hace("siguiente", {{"arranca", true}});
    hace("tanto", {{"lado", "local"}});
    CHECK(ultimo()["que"] == "el gol de Norte", "dice qué deshace");
    hace("tarjeta", {{"lado", "visitante"}, {"color", "amarilla"}});
    CHECK(ultimo()["que"] == "la tarjeta a Sur", "lo último");
    CHECK(hace("quitar_tanto", {{"lado", "local"}}), "el gol se saca solo");
    json p = partidoN(s.vista(m), 1);
    CHECK(p["tantosLocal"] == 0 && s.vista(m)["privado"]["tarjetas"][p["id"].get<std::string>()].size() == 1,
          "sin perder la tarjeta");
    // Uno de más atrás se deshace solo: lo que se hizo después queda.
    hace("tanto", {{"lado", "visitante"}});
    const json gol = ultimo()["id"];
    hace("tarjeta", {{"lado", "local"}, {"color", "roja"}});
    CHECK(hace("deshacer", {{"paso", gol}}), "se deshace el gol, no la tarjeta");
    p = partidoN(s.vista(m), 1);
    CHECK(p["tantosVisitante"] == 0 &&
              s.vista(m)["privado"]["tarjetas"][p["id"].get<std::string>()].size() == 2,
          "la tarjeta queda");
}

/// Los gráficos del partido llevan los colores elegidos para la llave, y se leen.
void coloresDeLasPlacas() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}});
    s("siguiente", {{"arranca", true}});
    s("arbol", {{"tema", "propio"}, {"fondo", "#5b2a86"}, {"acento", "#ffd400"}});
    CHECK(s.rotulo("marcador")["panel"] == "#5b2a86" && s.rotulo("marcador")["acento2"] == "#ffd400",
          "el marcador, violeta y amarillo");
    CHECK(s.rotulo("resultado")["panel"] == "#5b2a86", "y la placa");
    s("arbol", {{"fondo", "#808080"}, {"acento", "#888888"}});
    const json c = s.v()["privado"]["coloresDelArbol"];
    CHECK(c["acento"] != "#888888" && c["fondo"] == "#808080", "dos colores que se confunden se separan");
}

// --- Lo que encontró la revisión adversarial -----------------------------------------------------------

/// Un partido suspendido con goles cuenta como jugado: no se arma de nuevo ni lo hereda otro equipo.
void elSuspendidoCuenta() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("siguiente", {{"arranca", true}});
    s("tanto", {{"lado", "local"}});
    s("tanto", {{"lado", "local"}});
    CHECK(s("suspender", json::object()), "se suspende");
    CHECK(!s("sumar_equipos", {{"equipos", "Nuevo"}}) && s.d["equipos"].size() == 4, "no se suman equipos sin confirmar");
    CHECK(partidoN(s.v(), 1)["tantosLocal"] == 2 && partidoN(s.v(), 1)["empezado"] == true, "el 2-0 queda, y se ve");

    Sesion k("torneo");
    k("armar", {{"equipos", nombresDe(8)}});
    for (int n = 1; n <= 4; ++n) resultado(k, n, 1, 0);
    const json semi = k.v()["rondas"][1]["partidos"][0];
    k("jugar", {{"id", semi["id"]}, {"arranca", true}});
    k("tanto", {{"lado", "local"}, {"quien", "9"}});
    k("suspender", json::object());
    CHECK(!resultado(k, 1, 0, 1), "corregir el cuarto no le pasa la semi a otro");
    CHECK(partidoN(k.v(), 5)["local"] == "e1" && partidoN(k.v(), 5)["tantosLocal"] == 1, "la semi sigue igual");
}

/// Cambiar el desempate o los puntos no puede cambiar quién jugó la final.
void lasReglasNoCambianLoJugado() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(8)}, {"formato", "grupos"}, {"grupos", 2}, {"clasifican", 1}});
    const auto pon = [&](const char* l, const char* v, int tl, int tv) {
        const json vista = s.v();
        for (const auto& p : vista["grupos"][0]["partidos"]) {
            if (p["local"] == l && p["visitante"] == v) return s("resultado", {{"id", p["id"]}, {"tantosLocal", tl}, {"tantosVisitante", tv}});
            if (p["local"] == v && p["visitante"] == l) return s("resultado", {{"id", p["id"]}, {"tantosLocal", tv}, {"tantosVisitante", tl}});
        }
        return false;
    };
    pon("e1", "e4", 0, 1), pon("e1", "e5", 2, 0), pon("e1", "e8", 2, 0);
    pon("e4", "e5", 1, 0), pon("e4", "e8", 0, 1), pon("e5", "e8", 0, 0);
    const json grupoB = s.v()["grupos"][1]["partidos"];
    for (const auto& p : grupoB)
        s("resultado", {{"id", p["id"]}, {"tantosLocal", p["local"] == "e2" ? 1 : 0}, {"tantosVisitante", p["visitante"] == "e2" ? 1 : 0}});
    const json fin = s.v()["rondas"].back()["partidos"][0];
    CHECK(fin["local"] == "e1", "la final la juega el primero por diferencia");
    s("resultado", {{"id", fin["id"]}, {"tantosLocal", 3}, {"tantosVisitante", 0}});
    CHECK(!s("ajustes", {{"desempate", "entre"}}), "«Lo jugado entre ellos» no se acepta");
    CHECK(s.d["desempate"] == "diferencia" && s.v()["campeon"] == "e1", "nada cambió");
    CHECK(!s("ajustes", {{"puntos", {{"gana", 0}, {"empata", 3}, {"pierde", 0}}}}), "unos puntos que cambian al primero, tampoco");
    CHECK(s("ajustes", {{"puntos", {{"gana", 3}, {"empata", 1}, {"pierde", 0}}}}), "unos que no cambian nada, sí");
}

/// El teléfono deshace lo del partido y nada de la computadora: ni los nombres, ni el armado.
void elTelefonoDeshaceLoSuyo() {
    Mesa s(*buscar("torneo"));
    Momento m;
    m.ahoraMs = 1'000'000'000'000LL;
    const auto pc = [&](const char* accion, const json& a) { m.porTelefono = m.deAfuera = false; m.ahoraMs += 1000; return s.hacer(accion, a, m); };
    const auto tel = [&](const char* accion, const json& a) { m.porTelefono = m.deAfuera = true; m.ahoraMs += 1000; return s.hacer(accion, a, m); };
    pc("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    pc("jugadores", {{"id", "e1"}, {"texto", "9 Martina Gomez"}});
    pc("ajustes", {{"mostrarNombres", true}});
    pc("siguiente", {{"arranca", true}});
    pc("tanto", {{"lado", "local"}, {"quien", "9"}});
    pc("ajustes", {{"mostrarNombres", false}});
    CHECK(!tel("deshacer", json::object()).empty() && s.datos()["mostrarNombres"] == false, "no vuelve a mostrar los nombres");
    const json pasos = s.pasos();
    for (const auto& p : pasos)
        if (p["accion"] == "armar" || p["accion"] == "ajustes")
            CHECK(!tel("deshacer", {{"paso", p["id"]}}).empty(), "ni eligiendo el paso");
    CHECK(s.datos()["equipos"].size() == 4, "los equipos quedan");
    CHECK(tel("tanto", {{"lado", "visitante"}}).empty() && tel("deshacer", json::object()).empty(), "su gol sí lo deshace");
    CHECK(pc("deshacer", json::object()).empty() && s.datos()["mostrarNombres"] == true, "la computadora deshace lo suyo");
}

/// Lo que un teléfono manda a mano: valores del deporte, textos con tope, el marcador no se le saca al otro.
void loQueMandaUnTelefono() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("siguiente", {{"arranca", true}});
    const std::string uno = s.d["enJuego"];
    CHECK(!s("tanto", {{"lado", "local"}, {"vale", 2000000000}}), "un gol no vale dos mil millones");
    CHECK(!s("tanto", {{"lado", "local"}, {"vale", 2}}), "en fútbol vale 1");
    CHECK(!s("tanto", {{"lado", "local"}, {"quien", std::string(61, 'x')}}), "un nombre de 61 letras no entra");
    CHECK(s("tanto", {{"lado", "local"}, {"quien", std::string(60, 'x')}}), "uno de 60, sí");
    CHECK(!s("quien", {{"quien", std::string(5000, 'x')}}), "ni al completar quién fue");
    CHECK(!s("tanto", {{"lado", "local"}, {"tipo", "<script>"}}), "el tipo es uno de los conocidos");
    s.m.porTelefono = s.m.deAfuera = true;
    const std::string otro = partidoN(s.v(), 2)["id"];
    CHECK(s("jugar", {{"id", otro}, {"arranca", true}}), "un teléfono empieza el de su cancha");
    CHECK(s.d["enJuego"] == uno, "y el marcador sigue con el que estaba");
    Sesion b("torneo");
    b("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}, {"deporte", "basquet"}});
    b("siguiente", {{"arranca", true}});
    CHECK(b("tanto", {{"lado", "local"}, {"vale", 3}}) && !b("tanto", {{"lado", "local"}, {"vale", 4}}), "en básquet 3 sí, 4 no");
}

/// Cada gol tiene su id: «quién lo hizo» va a ese, aunque en el medio se cargue otro.
void elNombreVaASuGol() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}});
    s("siguiente", {{"arranca", true}});
    const std::string p = s.d["enJuego"];
    s("tanto", {{"lado", "local"}});
    const std::string suyo = s.d["partidos"][0]["tantos"].back()["id"];
    s.m.ahoraMs += 1000;
    s("tanto", {{"lado", "visitante"}});
    CHECK(s("quien", {{"tanto", suyo}, {"quien", "9"}}), "se contesta por ese gol");
    const json t = s.d["partidos"][0]["tantos"];
    CHECK(t[0]["quien"] == "9" && t[1]["quien"] == "", "el 9 va al gol local, no al visitante");
    s("quitar_tanto", {{"lado", "local"}});
    CHECK(!s("quien", {{"tanto", suyo}, {"quien", "10"}}), "si ese gol ya no está, lo dice");
}

/// Un pedido que llega dos veces (se cortó la red antes de la respuesta) cuenta una.
void unPedidoRepetido() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}});
    s("siguiente", {{"arranca", true}});
    s("tanto", {{"lado", "local"}, {"pedido", "cel-1"}});
    s("tanto", {{"lado", "local"}, {"pedido", "cel-1"}});
    CHECK(partidoN(s.v(), 1)["tantosLocal"] == 1, "un solo gol");
    s("tanto", {{"lado", "local"}, {"pedido", "cel-2"}});
    CHECK(partidoN(s.v(), 1)["tantosLocal"] == 2, "otro pedido, otro gol");
}

/// Suspendido por lluvia a las 10 y puesto a las 17 del mismo día: vuelve, y el reloj sigue.
void suspendidoYSeguido() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("horarios", {{"dia", "2026-10-24"}, {"desde", "10:00"}, {"cadaMin", 60}});
    s("siguiente", {{"arranca", true}});
    const std::string id = s.d["enJuego"];
    s.m.ahoraMs += 20 * 60000;
    s("suspender", json::object());
    CHECK(s("partido", {{"id", id}, {"dia", "2026-10-24"}, {"hora", "17:00"}}), "otra hora, el mismo día");
    CHECK(partidoN(s.v(), 1)["motivo"] == "", "deja de estar suspendido");
    for (int n = 2; n <= 6; ++n) resultado(s, n, 1, 0);
    CHECK(s.v()["privado"]["proximo"] == id, "y es el próximo");
    CHECK(s("siguiente", {{"arranca", true}}) && s.v()["privado"]["reloj"]["corre"] == true, "al seguirlo, el reloj corre");
    CHECK(partidoN(s.v(), 1)["minuto"] == "21", "desde el minuto en que quedó");
}

/// El que se retiró no sale campeón de la liga.
void elRetiradoNoEsCampeon() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    const auto pon = [&](const char* l, const char* v, int tl, int tv) {
        const json vista = s.v();
        for (const auto& p : vista["grupos"][0]["partidos"]) {
            if (p["local"] == l && p["visitante"] == v) return s("resultado", {{"id", p["id"]}, {"tantosLocal", tl}, {"tantosVisitante", tv}});
            if (p["local"] == v && p["visitante"] == l) return s("resultado", {{"id", p["id"]}, {"tantosLocal", tv}, {"tantosVisitante", tl}});
        }
        return false;
    };
    pon("e1", "e2", 5, 0), pon("e1", "e3", 5, 0);
    s("retirar", {{"id", "e1"}});
    pon("e2", "e3", 1, 0), pon("e2", "e4", 0, 1), pon("e3", "e4", 1, 0);
    const json t = s.v()["grupos"][0]["tabla"];
    CHECK(t.back()["equipo"] == "e1" && t.back()["retirado"] == true, "va al final de la tabla");
    CHECK(s.v()["campeon"] == "e4", "el campeón es el primero de los que siguen");
}

/// Básquet: un empate siempre va al suplementario, también en la liga, y nunca a penales.
void basquetSinEmpate() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}, {"deporte", "basquet"}});
    s("siguiente", {{"arranca", true}});
    for (const char* t : {"2C", "ET", "3C", "4C"}) s("tiempo", {{"tiempo", t}});
    CHECK(!s("terminar", json::object()), "empatado no termina");
    CHECK(s.v()["privado"]["enVivo"][s.d["enJuego"].get<std::string>()]["define"] == true, "pide definirlo");
    CHECK(!s("tiempo", {{"tiempo", "PEN"}}) && !s("penal", {{"lado", "local"}}), "sin penales");
    CHECK(s("tiempo", {{"tiempo", "1E"}}), "suplementario");
    s("tanto", {{"lado", "local"}, {"vale", 2}});
    CHECK(!s("tiempo", {{"tiempo", "2E"}}), "otro solo si siguen empatados");
    CHECK(s("terminar", json::object()) && s.v()["grupos"][0]["tabla"][0]["pts"] == 2, "gana y suma");
    CHECK(!resultado(s, 2, 70, 70), "un resultado empatado tampoco");
}

/// Cada deporte, con sus tarjetas y su forma de desempatar: en básquet no hay tarjetas ni penales.
void cadaDeporteConLoSuyo() {
    Sesion b("torneo");
    b("armar", {{"equipos", nombresDe(4)}, {"formato", "eliminacion"}, {"deporte", "basquet"}});
    CHECK(b.v()["privado"]["colores"].empty() && b.v()["privado"]["desempate"] == "suplementario", "básquet: ni tarjetas ni penales");
    b("siguiente", {{"arranca", true}});
    CHECK(!b("tarjeta", {{"lado", "local"}, {"color", "amarilla"}}), "básquet: la tarjeta se rechaza");
    CHECK(b.v()["privado"]["enVivo"][b.d["enJuego"].get<std::string>()]["penales"] == false, "básquet: el marcador no ofrece penales");
    Sesion h("torneo");
    h("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}, {"deporte", "hockey"}});
    h("siguiente", {{"arranca", true}});
    CHECK(h("tarjeta", {{"lado", "local"}, {"color", "verde"}}) && !h("tarjeta", {{"lado", "local"}, {"color", "azul"}}), "hockey: verde sí, azul no");
    Sesion f("torneo");
    f("armar", {{"equipos", nombresDe(4)}, {"formato", "eliminacion"}});
    CHECK(f.v()["privado"]["colores"] == json({"amarilla", "roja"}) && f.v()["privado"]["desempate"] == "penales", "fútbol: amarilla, roja y penales");
    Sesion v("torneo");
    v("armar", {{"equipos", nombresDe(4)}, {"formato", "eliminacion"}, {"deporte", "voley"}});
    CHECK(v.v()["privado"]["desempate"] == "", "vóley: no empata");
}

/// Las tarjetas se quitan y se cambian, también con el partido terminado.
void tarjetasQueSeCorrigen() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("siguiente", {{"arranca", true}});
    s("tarjeta", {{"lado", "local"}, {"color", "roja"}, {"quien", "9"}});
    const std::string id = s.d["enJuego"], roja = s.d["partidos"][0]["tarjetas"][0]["id"];
    s("terminar", json::object());
    CHECK(s("cambiar_tarjeta", {{"id", id}, {"tarjeta", roja}, {"quien", "5"}, {"color", "amarilla"}}), "se cambia");
    CHECK(s.d["partidos"][0]["tarjetas"][0]["quien"] == "5" && s.d["partidos"][0]["tarjetas"][0]["color"] == "amarilla", "con lo nuevo");
    CHECK(s("tarjeta", {{"id", id}, {"lado", "visitante"}, {"color", "roja"}, {"quien", "3"}}), "se agrega después del pitazo");
    CHECK(s("quitar_tarjeta", {{"id", id}, {"tarjeta", roja}}) && s.d["partidos"][0]["tarjetas"].size() == 1, "y se quita");
    CHECK(!s("tarjeta", {{"id", partidoN(s.v(), 2)["id"]}, {"lado", "local"}, {"color", "roja"}}), "no en uno que no empezó");
}

/// Corregir la ida no deja unos penales que ya no hacían falta.
void laIdaYLosPenales() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"idaYVuelta", true}});
    const json v = s.v()["rondas"][0]["partidos"][0];
    s("resultado", {{"id", v["ida"]}, {"tantosLocal", 1}, {"tantosVisitante", 0}});
    s("resultado", {{"id", v["id"]}, {"tantosLocal", 1}, {"tantosVisitante", 0}, {"penalesLocal", 4}, {"penalesVisitante", 2}});
    CHECK(!s("resultado", {{"id", v["ida"]}, {"tantosLocal", 3}, {"tantosVisitante", 0}}), "no se corrige sin revisar la vuelta");
    CHECK(s("borrar_resultado", {{"id", v["id"]}}) && s("resultado", {{"id", v["ida"]}, {"tantosLocal", 3}, {"tantosVisitante", 0}}), "borrando la vuelta, sí");
}

/// Un torneo nocturno: lo que no entra se dice, y desde las 22:30 se puede.
void deNoche() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    CHECK(s("horarios", {{"dia", "2026-10-24"}, {"desde", "20:00"}, {"cadaMin", 60}, {"hasta", "22:00"}}), "hasta las 22");
    CHECK(s.v()["privado"]["calendario"]["otroDia"] == 3, "tres pasan a otro día, y se sabe");
    CHECK(s("horarios", {{"dia", "2026-10-24"}, {"desde", "22:30"}, {"cadaMin", 30}, {"lugares", {"A", "B"}}}),
          "desde las 22:30 sin hora límite");
    CHECK(s.v()["privado"]["calendario"]["otroDia"] == 0, "entran todos");
    CHECK(!s("horarios", {{"dia", "2026-10-24"}, {"desde", "22:30"}, {"cadaMin", 30}, {"hasta", "22:00"}}) &&
              s.error.find("22:30") != std::string::npos, "el error dice la causa");
}

/// La placa «Fixture» muestra el día que se juega, no el de un suspendido viejo.
void laPlacaDelDia() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("horarios", {{"dia", "2026-10-17"}, {"desde", "10:00"}, {"cadaMin", 60}, {"fechaPorDia", true}, {"cadaDias", 7}});
    s.m.dia = "2026-10-17";
    s("jugar", {{"id", partidoN(s.v(), 1)["id"]}, {"arranca", true}});
    s("suspender", json::object());
    resultado(s, 2, 1, 0);
    s.m.dia = "2026-10-24";
    CHECK(s.v()["privado"]["proximo"] == partidoN(s.v(), 3)["id"], "el próximo es de hoy");
    CHECK(s.rotulo("fixture")["renglones"].get<std::string>().find(partidoN(s.v(), 3)["localTexto"].get<std::string>()) == 0, "la placa, también");
}

/// Si el vivo se corta y se sale con otro, cada gol sabe de cuál es; un partido seguido otro día, dos partes.
void dosVivosYDosDias() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    const std::int64_t t0 = s.m.ahoraMs;
    s.m.transmiteDesdeMs = t0, s.m.grabaDesdeMs = t0;
    s("siguiente", {{"arranca", true}});
    s.m.ahoraMs += 10 * 60000;
    s("tanto", {{"lado", "local"}});
    s.m.transmiteDesdeMs = s.m.ahoraMs + 60000; // se cortó: otro vivo
    s.m.ahoraMs += 6 * 60000;
    s("tanto", {{"lado", "local"}});
    const json t = partidoN(s.v(), 1)["tantos"];
    CHECK(t[0]["vivoSeg"].is_null() && t[1]["vivoSeg"] == 300, "el segundo, en el vivo nuevo; el primero no se ofrece");
    s("suspender", json::object());
    s.m.ahoraMs += 7LL * 24 * 3600000;
    s.m.transmiteDesdeMs = s.m.grabaDesdeMs = s.m.ahoraMs;
    s("jugar", {{"id", partidoN(s.v(), 1)["id"]}, {"arranca", true}});
    s.m.ahoraMs += 30 * 60000;
    s("terminar", json::object());
    const json partes = s.v()["privado"]["partes"];
    CHECK(partes.size() == 1 && partes[0]["hasta_ms"].get<std::int64_t>() - partes[0]["desde_ms"].get<std::int64_t>() < 40 * 60000,
          "la parte de hoy dura lo de hoy, no una semana");
    CHECK(s.d["partidos"][0]["tramos"].size() == 2, "dos tramos");
}

/// «9», «Martina», «9 Martina» y «martina» son la misma jugadora.
void unaSolaGoleadora() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    s("jugadores", {{"id", "e1"}, {"texto", "9 Martina\n10 Sofía"}});
    s("siguiente", {{"arranca", true}});
    for (const char* q : {"9", "Martina", "9 Martina", "martina"}) s("tanto", {{"lado", "local"}, {"quien", q}});
    const json g = s.v()["privado"]["goleadores"];
    CHECK(g.size() == 1 && g[0]["goles"] == 4 && g[0]["nombre"] == "9 Martina", "una sola, con cuatro");
    CHECK(publico(s.v())["goleadores"].size() == 1 && publico(s.v())["goleadores"][0]["quien"] == "Nº 9", "en público, Nº 9 una vez");
}

/// Vóley: el 3-2 reparte 2 y 1 (o 3 y 0, si se elige) y un set cerrado de más se corrige.
void voley() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}, {"deporte", "voley"}});
    resultado(s, 1, 3, 2);
    const json t = s.v()["grupos"][0]["tabla"];
    CHECK(t[0]["pts"] == 2 && t[1]["pts"] == 1, "2 y 1");
    CHECK(s("ajustes", {{"puntos", {{"ganaAlFinal", 3}, {"pierdeAlFinal", 0}}}}) && s.v()["grupos"][0]["tabla"][0]["pts"] == 3, "o 3 y 0");
    s("siguiente", {{"arranca", true}});
    for (int i = 0; i < 3; ++i) s("tanto", {{"lado", "local"}});
    s("tiempo", {{"tiempo", "2S"}});
    CHECK(s("quitar_tanto", {{"lado", "local"}}), "el punto de más del set cerrado se quita");
    const json& p = *porId(s.d["partidos"], s.d["enJuego"].get<std::string>());
    CHECK(p["tiempo"] == "1S" && p["sets"].empty() && p["puntosLocal"] == 2, "vuelve al set 1, con 2");
    s("tanto", {{"lado", "local"}});
    s("tiempo", {{"tiempo", "2S"}});
    s("tanto", {{"lado", "visitante"}});
    CHECK(!s("tiempo", {{"tiempo", "1S"}}), "no se vuelve atrás con puntos en el set");
    const json& q = *porId(s.d["partidos"], s.d["enJuego"].get<std::string>());
    CHECK(q["sets"].size() == 1, "y no se inventa un set");
}

/// Iguales en todo en un grupo: hasta el sorteo, la llave no tiene esos equipos.
void empateTotal() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(8)}, {"formato", "grupos"}, {"grupos", 2}, {"clasifican", 2}});
    const json gs = s.v()["grupos"];
    for (const auto& g : gs)
        for (const auto& p : g["partidos"]) s("resultado", {{"id", p["id"]}, {"tantosLocal", 0}, {"tantosVisitante", 0}});
    CHECK(s.v()["grupos"][0]["tabla"][0]["sortear"] == true, "la tabla pide el sorteo");
    CHECK(s.v()["rondas"][0]["partidos"][0]["local"].is_null(), "la llave espera");
    CHECK(!s("siguiente", {{"arranca", true}}) && s.error.find("sorteo") != std::string::npos, "y lo dice");
    for (const char* g : {"A", "B"})
        for (int i = 0; i < 3; ++i) {
            const json t = s.v()["grupos"][g[0] == 'A' ? 0 : 1]["tabla"];
            for (const auto& f : t)
                if (f["sortear"] == true) {
                    s("desempatar", {{"id", f["equipo"]}});
                    break;
                }
        }
    CHECK(!s.v()["rondas"][0]["partidos"][0]["local"].is_null(), "con el sorteo, la llave se arma");
    Sesion l("torneo");
    l("armar", {{"equipos", nombresDe(4)}, {"formato", "liga"}});
    const json lp = l.v()["grupos"][0]["partidos"];
    for (const auto& p : lp) l("resultado", {{"id", p["id"]}, {"tantosLocal", 0}, {"tantosVisitante", 0}});
    CHECK(l.v()["campeon"].is_null() && l.v()["grupos"][0]["tabla"][0]["sortear"] == true, "liga: sin campeón hasta el sorteo");
    l("desempatar", {{"id", "e3"}});
    CHECK(l.v()["campeon"] == "e3", "y con el sorteo, el campeón");
}

/// La tanda a tres tiros, para los más chicos.
void tandaDeTres() {
    Sesion s("torneo");
    s("armar", {{"equipos", nombresDe(2)}});
    s("ajustes", {{"tiros", 3}});
    s("siguiente", {{"arranca", true}});
    for (const char* t : {"ET", "2T"}) s("tiempo", {{"tiempo", t}});
    s("tiempo", {{"tiempo", "PEN"}});
    for (int i = 0; i < 3; ++i) s("penal", {{"lado", "local"}, {"gol", true}}), s("penal", {{"lado", "visitante"}, {"gol", i < 2}});
    CHECK(s.v()["privado"]["enVivo"][s.d["enJuego"].get<std::string>()]["definida"] == true, "3 a 2 en tres tiros: definida");
    CHECK(!s("ajustes", {{"tiros", 4}}), "son 5 o 3");
}

int main() {
    seRetira();
    seRetiraEnGrupos();
    cambianLosEquipos();
    definicion();
    sets();
    dosCanchas();
    queSeDeshace();
    coloresDeLasPlacas();
    idaYVuelta();
    arbol();
    llaveDeOcho();
    llavesDeCualquierTamano();
    grupos();
    desempate();
    enVivo();
    calendario();
    sabadoDeInferiores();
    ligaDeSabados();
    elSuspendidoCuenta();
    lasReglasNoCambianLoJugado();
    elTelefonoDeshaceLoSuyo();
    loQueMandaUnTelefono();
    elNombreVaASuGol();
    unPedidoRepetido();
    suspendidoYSeguido();
    elRetiradoNoEsCampeon();
    basquetSinEmpate();
    cadaDeporteConLoSuyo();
    tarjetasQueSeCorrigen();
    laIdaYLosPenales();
    deNoche();
    laPlacaDelDia();
    dosVivosYDosDias();
    unaSolaGoleadora();
    voley();
    empateTotal();
    tandaDeTres();
    return fin();
}
