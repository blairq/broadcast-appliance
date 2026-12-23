// src/app/oficio/Programa.cpp — los temas del programa, los momentos marcados para recortar y la meta
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;

json vacio() { return {{"temas", json::array()}, {"momentos", json::array()}, {"meta", nullptr}}; }

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "temas") {
        json n = json::array();
        for (const std::string& l : lineas(texto(a, "texto")))
            n.push_back({{"id", idNuevo(n, "t")},
                         {"titulo", l},
                         {"estado", "pendiente"},
                         {"empezoMs", 0},
                         {"terminoMs", 0}});
        if (n.empty()) return traducir("oficio", "Escribí al menos un tema, uno por línea.");
        d["temas"] = n;
        return {};
    }
    if (accion == "tema") {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
        if (texto(a, "id").empty()) {
            d["temas"].push_back({{"id", idNuevo(d["temas"], "t")},
                                  {"titulo", texto(a, "titulo")},
                                  {"estado", "pendiente"},
                                  {"empezoMs", 0},
                                  {"terminoMs", 0}});
            return {};
        }
        json* x = pedirPorId(d["temas"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"titulo"});
        return e;
    }
    if (accion == "hablar") { // salta a ese tema, en el orden que salga la charla
        json* x = pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e;
        for (auto& o : d["temas"])
            if (texto(o, "estado") == "actual" && &o != x) o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
        (*x)["estado"] = "actual", (*x)["empezoMs"] = m.ahoraMs;
        return {};
    }
    if (accion == "siguiente")
        return avanzar(d["temas"], m.ahoraMs) ? "" : traducir("oficio", "No quedan temas.");
    if (accion == "reiniciar") {
        for (auto& o : d["temas"])
            o["estado"] = "pendiente", o["empezoMs"] = 0, o["terminoMs"] = 0;
        return {};
    }
    if (accion == "marcar") {
        // Lo gracioso ya pasó cuando uno lo marca: el recorte arranca `atras` segundos antes.
        const int atras = std::clamp(entero(a, "atras", 30), 0, 600);
        const std::int64_t seg =
            m.grabaDesdeMs > 0 ? std::max<std::int64_t>(0, (m.ahoraMs - m.grabaDesdeMs) / 1000 - atras) : -1;
        std::string t = texto(a, "titulo");
        if (t.empty()) {
            for (const auto& o : d["temas"])
                if (texto(o, "estado") == "actual") t = texto(o, "titulo");
            if (t.empty())
                t = llenar(traducir("oficio", "Momento %1"), {std::to_string(d["momentos"].size() + 1)});
        }
        d["momentos"].push_back({{"id", idNuevo(d["momentos"], "k")},
                                 {"titulo", t},
                                 {"ms", m.ahoraMs},
                                 {"desdeSeg", seg},
                                 {"publico", logico(a, "publico", true)}});
        return {};
    }
    if (accion == "momento") {
        json* x = pedirPorId(d["momentos"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"titulo"});
        if (a.contains("publico")) (*x)["publico"] = logico(a, "publico");
        if (a.contains("desdeSeg")) (*x)["desdeSeg"] = std::max(0, entero(a, "desdeSeg"));
        return {};
    }
    if (accion == "borrar_momentos") {
        d["momentos"] = json::array();
        return {};
    }
    if (accion == "meta") {
        if (texto(a, "titulo").empty())
            d["meta"] = nullptr;
        else
            d["meta"] = {{"titulo", texto(a, "titulo")},
                         {"van", std::max(0, entero(a, "van"))},
                         {"objetivo", std::max(1, entero(a, "objetivo", 100))}};
        return {};
    }
    if (accion == "sumar_meta") {
        if (!d["meta"].is_object()) return traducir("oficio", "Poné primero la meta.");
        d["meta"]["van"] = std::max(0, entero(d["meta"], "van") + entero(a, "cuanto", 1));
        return {};
    }
    if (accion == "mover") {
        mover(d["temas"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "quitar") {
        if (!quitarPorId(d["temas"], texto(a, "id")) && !quitarPorId(d["momentos"], texto(a, "id")))
            pedirPorId(d["temas"], a, e);
        return e;
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento& m) {
    json temas = json::array(), momentos = json::array(), empezo = json::object();
    for (const auto& t : d["temas"]) {
        temas.push_back({{"id", t["id"]}, {"titulo", t["titulo"]}, {"estado", t["estado"]}});
        empezo[texto(t, "id")] = t["empezoMs"];
    }
    std::string capitulos;
    for (const auto& k : d["momentos"]) {
        if (logico(k, "publico", true))
            momentos.push_back(
                {{"id", k["id"]}, {"titulo", k["titulo"]}, {"ms", k["ms"]}, {"desdeSeg", k["desdeSeg"]}});
        if (k.value("desdeSeg", -1LL) >= 0)
            capitulos +=
                (capitulos.empty() ? "" : "\n") + mmss(k.value("desdeSeg", 0LL)) + " " + texto(k, "titulo");
    }
    return {{"temas", temas},
            {"momentos", momentos},
            {"meta", d["meta"]},
            {"privado",
             {{"momentos", d["momentos"]},
              {"empezo", empezo},
              {"capitulos", capitulos},
              {"graba", m.grabaDesdeMs > 0}}}};
}

json rotulos(const json& v) {
    json out = json::array();
    if (v["meta"].is_object())
        out.push_back({{"grafico", "meta"},
                       {"valores",
                        {{"titulo", v["meta"]["titulo"]},
                         {"van", v["meta"]["van"]},
                         {"objetivo", v["meta"]["objetivo"]}}}});
    return out;
}

json acciones() {
    return {{"temas", "texto: uno por línea (reemplaza)"},
            {"tema", "id (para cambiarlo), titulo"},
            {"hablar", "id: el tema del que se habla ahora"},
            {"siguiente", ""},
            {"marcar", "titulo, atras (segundos antes de ahora, 30), publico: marca el momento en la "
                       "grabación para recortarlo"},
            {"momento", "id, titulo, desdeSeg, publico"},
            {"borrar_momentos", ""},
            {"meta", "titulo, van, objetivo (titulo vacío la saca)"},
            {"sumar_meta", "cuanto"},
            {"reiniciar", ""},
            {"mover", "id, lugares"},
            {"quitar", "id"}};
}
} // namespace
Oficio programa() { return {"programa", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
