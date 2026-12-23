// src/app/oficio/Acuerdos.cpp — los temas de la reunión, lo que se decidió y quién hace qué para cuándo.
// Al empezar otra reunión en el mismo proyecto, lo que quedó sin hacer pasa solo.
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;

json vacio() {
    return {{"titulo", ""},
            {"dia", ""},
            {"temas", json::array()},
            {"decisiones", json::array()},
            {"tareas", json::array()},
            {"reuniones", json::array()}};
}

/// «2026-12-01» bien escrita, o vacía.
bool fechaValida(const std::string& f) {
    if (f.empty()) return true;
    if (f.size() != 10 || f[4] != '-' || f[7] != '-') return false;
    for (std::size_t i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (f[i] < '0' || f[i] > '9')) return false;
    const int m = std::stoi(f.substr(5, 2)), d = std::stoi(f.substr(8, 2));
    return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (texto(d, "dia").empty()) d["dia"] = m.dia;
    if (accion == "reunion") {
        copiarTextos(d, a, {"titulo", "dia"});
        return {};
    }
    if (accion == "temas") {
        json n = logico(a, "sumar") ? d["temas"] : json::array();
        for (const std::string& l : lineas(texto(a, "texto")))
            n.push_back({{"id", idNuevo(n, "m")},
                         {"titulo", l},
                         {"estado", "pendiente"},
                         {"empezoMs", 0},
                         {"terminoMs", 0}});
        if (n.empty()) return traducir("oficio", "Escribí al menos un tema, uno por línea.");
        d["temas"] = n;
        return {};
    }
    if (accion == "tema") {
        json* x = pedirPorId(d["temas"], a, e);
        if (x != nullptr && !texto(a, "titulo").empty()) (*x)["titulo"] = texto(a, "titulo");
        return e;
    }
    if (accion == "tratar") {
        json* x = pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e;
        for (auto& o : d["temas"])
            if (texto(o, "estado") == "actual" && &o != x) o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
        (*x)["estado"] = "actual", (*x)["empezoMs"] = m.ahoraMs;
        return {};
    }
    if (accion == "siguiente")
        return avanzar(d["temas"], m.ahoraMs) ? "" : traducir("oficio", "No quedan temas.");
    if (accion == "mover") {
        mover(d["temas"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "decision") {
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty()) return traducir("oficio", "Escribí qué se decidió.");
            std::string tema = texto(a, "tema");
            for (const auto& t : d["temas"])
                if (!a.contains("tema") && texto(t, "estado") == "actual")
                    tema = texto(t, "titulo"); // se decide sobre lo que se está tratando
            d["decisiones"].push_back(
                {{"id", idNuevo(d["decisiones"], "d")}, {"texto", texto(a, "texto")}, {"tema", tema}});
            return {};
        }
        json* x = pedirPorId(d["decisiones"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"texto", "tema"});
        return e;
    }
    if (accion == "tarea") {
        if (!fechaValida(texto(a, "vence"))) return traducir("oficio", "El día va así: 2026-10-25.");
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty()) return traducir("oficio", "Escribí qué hay que hacer.");
            d["tareas"].push_back({{"id", idNuevo(d["tareas"], "t")},
                                   {"texto", texto(a, "texto")},
                                   {"quien", texto(a, "quien")},
                                   {"vence", texto(a, "vence")},
                                   {"hecha", false},
                                   {"desde", texto(d, "dia")}});
            return {};
        }
        json* x = pedirPorId(d["tareas"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"texto", "quien", "vence"});
        if (a.contains("hecha")) (*x)["hecha"] = logico(a, "hecha");
        return {};
    }
    if (accion == "quitar") {
        if (quitarPorId(d["temas"], texto(a, "id")) || quitarPorId(d["decisiones"], texto(a, "id")) ||
            quitarPorId(d["tareas"], texto(a, "id")))
            return {};
        pedirPorId(d["tareas"], a, e);
        return e;
    }
    if (accion == "nueva") { // cierra esta y empieza otra: se guarda y sigue lo pendiente
        json quedan = json::array(), temas = json::array();
        for (const auto& t : d["tareas"])
            if (!logico(t, "hecha")) quedan.push_back(t);
        for (const auto& t : d["temas"])
            if (texto(t, "estado") == "pendiente") temas.push_back(t); // lo que no se llegó a tratar
        if (!d["decisiones"].empty() || !d["tareas"].empty())
            d["reuniones"].push_back({{"titulo", d["titulo"]},
                                      {"dia", d["dia"]},
                                      {"decisiones", d["decisiones"]},
                                      {"tareas", d["tareas"]}});
        while (d["reuniones"].size() > 60)
            d["reuniones"].erase(d["reuniones"].begin());
        d["titulo"] = texto(a, "titulo");
        d["dia"] = m.dia;
        d["temas"] = temas;
        d["decisiones"] = json::array();
        d["tareas"] = quedan;
        return {};
    }
    return noConozco(accion);
}

/// La minuta para pegar en un correo.
std::string minuta(const json& d) {
    std::string s = texto(d, "titulo").empty() ? traducir("oficio", "Reunión") : texto(d, "titulo");
    if (!texto(d, "dia").empty()) s += " (" + texto(d, "dia") + ")";
    if (!d["decisiones"].empty()) s += "\n\n" + traducir("oficio", "Decidimos:");
    for (const auto& x : d["decisiones"])
        s += "\n- " + texto(x, "texto") + (texto(x, "tema").empty() ? "" : " (" + texto(x, "tema") + ")");
    bool titulo = false;
    for (const auto& t : d["tareas"]) {
        if (!titulo) s += "\n\n" + traducir("oficio", "Queda para hacer:"), titulo = true;
        s += std::string("\n") + (logico(t, "hecha") ? "[x] " : "[ ] ") + texto(t, "texto");
        if (!texto(t, "quien").empty()) s += ", " + texto(t, "quien");
        if (!texto(t, "vence").empty()) s += ", " + texto(t, "vence");
    }
    return s;
}

json vista(const json& d, const Momento& m) {
    json temas = json::array(), empezo = json::object();
    for (const auto& t : d["temas"]) {
        temas.push_back({{"id", t["id"]}, {"titulo", t["titulo"]}, {"estado", t["estado"]}});
        empezo[texto(t, "id")] = t["empezoMs"];
    }
    json tareas = json::array(), vencidas = json::array(), deAntes = json::array();
    int pendientes = 0;
    for (const auto& t : d["tareas"]) {
        tareas.push_back({{"id", t["id"]},
                          {"texto", t["texto"]},
                          {"quien", t["quien"]},
                          {"vence", t["vence"]},
                          {"hecha", t["hecha"]}});
        if (logico(t, "hecha")) continue;
        ++pendientes;
        if (!texto(t, "vence").empty() && texto(t, "vence") < m.dia) vencidas.push_back(t["id"]);
        if (texto(t, "desde") != texto(d, "dia")) deAntes.push_back(t["id"]);
    }
    return {{"temas", temas},
            {"decisiones", d["decisiones"]},
            {"tareas", tareas},
            {"privado",
             {{"titulo", d["titulo"]},
              {"empezo", empezo},
              {"dia", d["dia"]},
              {"hoy", m.dia},
              {"pendientes", pendientes},
              {"vencidas", vencidas},
              {"deAntes", deAntes},
              {"anteriores", d["reuniones"].size()},
              {"minuta", minuta(d)}}}};
}

json rotulos(const json&) { return json::array(); }

json acciones() {
    return {{"reunion", "titulo, dia"},
            {"temas", "texto: uno por línea; sumar: true para no reemplazar"},
            {"tema", "id, titulo"},
            {"tratar", "id: el tema que se trata ahora"},
            {"siguiente", "pasa al tema que sigue"},
            {"mover", "id, lugares"},
            {"decision", "id (para cambiarla), texto, tema"},
            {"tarea", "id (para cambiarla), texto, quien, vence (AAAA-MM-DD), hecha"},
            {"quitar", "id"},
            {"nueva", "titulo: guarda esta reunión y empieza otra con lo que quedó sin hacer"}};
}
} // namespace
Oficio acuerdos() { return {"acuerdos", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
