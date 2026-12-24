// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Tablero.hpp"

#include "i18n/I18nTexto.hpp"

namespace ba::app::asamblea {
namespace {
using json = nlohmann::json;
using ba::i18n::traducirEvento;

std::string mayoriaEnPalabras(const std::string& m) {
    if (m == "simple") return traducirEvento("asamblea", "Mayoría simple");
    if (m == "absoluta") return traducirEvento("asamblea", "Mayoría absoluta de los presentes");
    if (m == "absoluta_miembros") return traducirEvento("asamblea", "Mayoría absoluta del cuerpo");
    if (m == "dos_tercios_presentes") return traducirEvento("asamblea", "Dos tercios de los presentes");
    if (m == "dos_tercios_miembros") return traducirEvento("asamblea", "Dos tercios del cuerpo");
    if (m == "tres_cuartos_presentes") return traducirEvento("asamblea", "Tres cuartos de los presentes");
    if (m == "tres_cuartos_miembros") return traducirEvento("asamblea", "Tres cuartos del cuerpo");
    return {};
}

json textos() {
    return {{"votacion", traducirEvento("asamblea", "Votación")},      {"si", traducirEvento("asamblea", "A favor")},
            {"no", traducirEvento("asamblea", "En contra")},           {"abstencion", traducirEvento("asamblea", "Abstenciones")},
            {"noVotan", traducirEvento("asamblea", "No votan")},       {"votaron", traducirEvento("asamblea", "Votaron %1 de %2")},
            {"votos", traducirEvento("asamblea", "%1 votos")}};
}

/// {nombre, grupo, banca, voto} de cada uno que podía votar.
json votosDe(const json& lista) {
    json out = json::array();
    for (const auto& x : lista)
        out.push_back({{"nombre", x.value("nombre", std::string())}, {"grupo", x.value("bloque", std::string())},
                       {"banca", x.value("banca", std::string())}, {"voto", x.value("voto", std::string())}});
    return out;
}

json totales(const json& v) {
    json t = json::object();
    t["afirmativos"] = v.value("afirmativos", 0);
    t["negativos"] = v.value("negativos", 0);
    t["abstenciones"] = v.value("abstenciones", 0);
    int no = v.value("no_participan", 0);
    if (!v.contains("no_participan"))
        for (const auto& x : v.value("nominal", json::array())) no += x.value("voto", std::string()) == "no_participa";
    t["noParticipan"] = no;
    return t;
}
} // namespace

json rotulosDeSesion(const json& sesion, const json& oficiales, const json& punto, const std::string& tema) {
    json out = json::array();
    const std::string estado = sesion.value("estado", std::string("sin_abrir"));
    const json oculto{{"ocultar", "tablero-votacion"}};
    if (estado == "reservada") return json::array({oculto, {{"ocultar", "punto-orden-del-dia"}}});

    json v{{"textos", textos()}, {"temaVersion", tema}, {"votaron", ""}, {"habilitados", ""}, {"opciones", ""}, {"votos", ""}};
    if (const json a = sesion.value("votacion", json()); a.is_object()) {
        v.update(totales(a));
        v["asunto"] = a.value("asunto", std::string());
        v["mayoria"] = mayoriaEnPalabras(a.value("mayoria", std::string()));
        v["resultado"] = v["aprobado"] = "";
        v["habilitados"] = a.value("presentes", 0);
        if (a.value("metodo", std::string()) == "nominal") {
            json sala = json::array();
            for (const auto& i : sesion.value("integrantes", json::array()))
                if (i.value("presente", false)) sala.push_back(i);
            v["votos"] = votosDe(sala);
        } else {
            v["votaron"] = a.value("afirmativos", 0) + a.value("negativos", 0) + a.value("abstenciones", 0) + a.value("no_participan", 0);
        }
        out.push_back({{"grafico", "tablero-votacion"}, {"valores", v}});
    } else if (oficiales.is_array() && !oficiales.empty() && estado != "sin_abrir") {
        const json& o = oficiales.back();
        const bool si = o.value("aprobado", false);
        v.update(totales(o));
        v["asunto"] = o.value("asunto", std::string());
        v["mayoria"] = mayoriaEnPalabras(o.value("mayoria", std::string()));
        v["resultado"] = si ? traducirEvento("AsambleaViewModel", "APROBADO") : traducirEvento("AsambleaViewModel", "RECHAZADO");
        v["aprobado"] = si ? "si" : "no";
        if (o.value("metodo", std::string()) == "nominal") v["votos"] = votosDe(o.value("nominal", json::array()));
        out.push_back({{"grafico", "tablero-votacion"}, {"valores", v}});
    } else {
        out.push_back(oculto);
    }
    // El punto que se trata, en las escenas que tienen su placa y se están viendo.
    if (estado == "abierta" && punto.is_object() && punto.value("n", 0) > 0)
        out.push_back({{"grafico", "punto-orden-del-dia"},
                       {"soloAlAire", true},
                       {"valores", {{"n", std::to_string(punto.value("n", 0))}, {"titulo", punto.value("titulo", std::string())}}}});
    return out;
}

} // namespace ba::app::asamblea
