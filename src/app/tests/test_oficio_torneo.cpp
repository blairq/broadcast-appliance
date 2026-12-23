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
    CHECK(s("jugar", {{"id", v["privado"]["proximo"]}}) && s("tiempo", {{"tiempo", "1T"}}), "arranca");
    s.m.ahoraMs += 22 * 60000 + 5000;
    CHECK(s("tanto", {{"lado", "local"}, {"quien", "Gómez"}}), "gol");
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

} // namespace

int main() {
    llaveDeOcho();
    llavesDeCualquierTamano();
    grupos();
    desempate();
    enVivo();
    calendario();
    return fin();
}
