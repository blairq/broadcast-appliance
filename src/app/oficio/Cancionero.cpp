// src/app/oficio/Cancionero.cpp — los cantos por estrofa y las lecturas, en el orden de la celebración.
// La biblioteca de cantos es de la instalación (sirve para todos los domingos); el orden, del proyecto.
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;

json vacio() {
    return {{"biblioteca", json::array()},
            {"orden", json::array()},
            {"item", ""},
            {"parte", 0},
            {"enBlanco", true}};
}

/// La letra en partes: una línea en blanco separa una estrofa de la que sigue. Las de más de seis
/// renglones se parten: no entran en una pantalla con letra que se lea desde el fondo.
json partesDe(const std::string& letra) {
    std::vector<std::vector<std::string>> partes(1);
    std::string l;
    const auto cerrar = [&]() {
        l = recortar(l);
        if (l.empty()) {
            if (!partes.back().empty()) partes.emplace_back();
        } else {
            partes.back().push_back(l);
        }
        l.clear();
    };
    for (const char c : letra) {
        if (c == '\n')
            cerrar();
        else
            l += c;
    }
    cerrar();
    json out = json::array();
    for (const auto& p : partes) {
        const std::size_t cuantas = (p.size() + 5) / 6,
                          porParte = cuantas == 0 ? 0 : (p.size() + cuantas - 1) / cuantas;
        for (std::size_t i = 0; i < p.size(); i += porParte) {
            std::string s;
            for (std::size_t j = i; j < std::min(p.size(), i + porParte); ++j)
                s += (s.empty() ? "" : "\n") + p[j];
            out.push_back(s);
        }
    }
    return out;
}

/// Una lectura larga, en partes de unas pocas frases (hasta ~260 letras).
json partesDeLectura(const std::string& t) {
    json out = json::array();
    for (const std::string& parrafo : lineas(t)) {
        std::string s;
        std::size_t desde = 0;
        while (desde < parrafo.size()) {
            std::size_t fin = parrafo.find_first_of(".;:?!", desde);
            fin = fin == std::string::npos ? parrafo.size() : fin + 1;
            const std::string frase = recortar(parrafo.substr(desde, fin - desde));
            if (!s.empty() && s.size() + frase.size() > 260) out.push_back(s), s.clear();
            if (!frase.empty()) s += (s.empty() ? "" : " ") + frase;
            desde = fin;
        }
        if (!s.empty()) out.push_back(s);
    }
    return out;
}

std::size_t lugarDe(const json& lista, const std::string& id) {
    std::size_t i = 0;
    while (i < lista.size() && texto(lista[i], "id") != id)
        ++i;
    return i;
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento&) {
    std::string e;
    if (accion == "canto") {
        json* x = nullptr;
        if (!texto(a, "id").empty() && (x = pedirPorId(d["biblioteca"], a, e)) == nullptr) return e;
        if (x == nullptr) {
            if (texto(a, "titulo").empty() || texto(a, "letra").empty())
                return traducir("oficio", "El canto necesita título y letra.");
            d["biblioteca"].push_back(
                {{"id", idNuevo(d["biblioteca"], "c")}, {"titulo", ""}, {"autor", ""}, {"letra", ""}});
            x = &d["biblioteca"].back();
        }
        copiarTextos(*x, a, {"titulo", "autor", "letra"});
        // El que ya está en el orden cambia también.
        for (auto& i : d["orden"])
            if (texto(i, "canto") == texto(*x, "id"))
                i["titulo"] = (*x)["titulo"], i["partes"] = partesDe(texto(*x, "letra"));
        return {};
    }
    if (accion == "borrar_canto") {
        if (!quitarPorId(d["biblioteca"], texto(a, "id"))) pedirPorId(d["biblioteca"], a, e);
        return e;
    }
    if (accion == "sumar") {
        json i = {{"id", idNuevo(d["orden"], "o")}, {"tipo", "momento"}, {"titulo", texto(a, "titulo")},
                  {"cita", texto(a, "cita")},       {"canto", ""},       {"partes", json::array()}};
        if (!texto(a, "canto").empty()) {
            const json* c = porId(d["biblioteca"], texto(a, "canto"));
            if (c == nullptr) return traducir("oficio", "Ese canto no está en el cancionero.");
            i["tipo"] = "canto", i["canto"] = (*c)["id"], i["titulo"] = (*c)["titulo"],
            i["cita"] = (*c)["autor"];
            i["partes"] = partesDe(texto(*c, "letra"));
        } else if (texto(a, "tipo") == "lectura") {
            i["tipo"] = "lectura";
            i["partes"] = partesDeLectura(texto(a, "texto"));
        }
        if (texto(i, "titulo").empty()) return traducir("oficio", "Falta el título.");
        d["orden"].push_back(i);
        return {};
    }
    if (accion == "quitar") {
        if (texto(d, "item") == texto(a, "id")) d["item"] = "", d["parte"] = 0, d["enBlanco"] = true;
        if (!quitarPorId(d["orden"], texto(a, "id"))) pedirPorId(d["orden"], a, e);
        return e;
    }
    if (accion == "mover") {
        mover(d["orden"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "vaciar_orden") {
        d["orden"] = json::array(), d["item"] = "", d["parte"] = 0, d["enBlanco"] = true;
        return {};
    }
    if (accion == "ir") {
        const json* i = pedirPorId(d["orden"], a, e);
        if (i == nullptr) return e;
        const int n = std::max(1, static_cast<int>((*i)["partes"].size()));
        d["item"] = (*i)["id"], d["parte"] = std::clamp(entero(a, "parte"), 0, n - 1),
        d["enBlanco"] = (*i)["partes"].empty();
        return {};
    }
    if (accion == "pantalla") {
        d["enBlanco"] = !logico(a, "letra", true);
        return {};
    }
    if (accion == "siguiente" || accion == "anterior") {
        const bool adelante = accion == "siguiente";
        const json& o = d["orden"];
        if (o.empty()) return traducir("oficio", "El orden está vacío: sumá un canto o una lectura.");
        std::size_t i = lugarDe(o, texto(d, "item"));
        int parte = entero(d, "parte");
        if (i == o.size())
            i = 0, parte = 0; // recién empieza
        else if (adelante) {
            if (parte + 1 < static_cast<int>(o[i]["partes"].size()))
                ++parte;
            else if (i + 1 < o.size())
                ++i, parte = 0;
            else {
                if (logico(d, "enBlanco")) return traducir("oficio", "Ya es lo último del orden.");
                d["enBlanco"] = true; // después de la última estrofa, la pantalla limpia
                return {};
            }
        } else if (parte > 0) {
            --parte;
        } else if (i > 0) {
            --i, parte = std::max(0, static_cast<int>(o[i]["partes"].size()) - 1);
        } else {
            return traducir("oficio", "Ya estás en el primero.");
        }
        d["item"] = o[i]["id"], d["parte"] = parte, d["enBlanco"] = o[i]["partes"].empty();
        return {};
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento&) {
    json orden = json::array(), biblioteca = json::array();
    for (const auto& i : d["orden"])
        orden.push_back({{"id", i["id"]},
                         {"tipo", i["tipo"]},
                         {"titulo", i["titulo"]},
                         {"cita", i["cita"]},
                         {"partes", i["partes"]}});
    for (const auto& c : d["biblioteca"])
        biblioteca.push_back({{"id", c["id"]},
                              {"titulo", c["titulo"]},
                              {"autor", c["autor"]},
                              {"letra", c["letra"]},
                              {"estrofas", partesDe(texto(c, "letra")).size()}});
    const json* i = porId(d["orden"], texto(d, "item"));
    json actual = nullptr;
    std::string sale;
    if (i != nullptr) {
        const auto p = static_cast<std::size_t>(std::max(0, entero(d, "parte")));
        actual = {{"item", d["item"]}, {"parte", d["parte"]}};
        if (!logico(d, "enBlanco") && p < (*i)["partes"].size()) sale = (*i)["partes"][p].get<std::string>();
    }
    return {{"orden", orden},
            {"actual", actual},
            {"privado",
             {{"biblioteca", biblioteca},
              {"enBlanco", d["enBlanco"]},
              {"texto", sale},
              {"titulo", i != nullptr ? (*i)["titulo"] : json("")},
              {"cita", i != nullptr ? (*i)["cita"] : json("")}}}};
}

json rotulos(const json& v) {
    if (v["orden"].empty()) return json::array();
    return json::array({{{"grafico", "letra"}, {"valores", {{"estrofa", v["privado"]["texto"]}}}}});
}

json acciones() {
    return {{"canto", "id (para cambiarlo), titulo, autor, letra (una línea en blanco entre estrofas): queda "
                      "en el cancionero para siempre"},
            {"borrar_canto", "id"},
            {"sumar",
             "al orden de la celebración: canto (id), o tipo: lectura | momento con titulo, cita y texto"},
            {"ir", "id del orden, parte (desde 0)"},
            {"siguiente", "la estrofa que sigue, o lo próximo del orden"},
            {"anterior", ""},
            {"pantalla", "letra: false la limpia, true la vuelve a mostrar"},
            {"mover", "id, lugares"},
            {"quitar", "id"},
            {"vaciar_orden", ""}};
}
} // namespace
Oficio cancionero() { return {"cancionero", vacio, aplicar, vista, rotulos, acciones, "biblioteca"}; }
} // namespace ba::app::oficio
