// src/app/oficio/Nombres.cpp — el llamado de nombres de una colación: a quién le toca, saltear al que
// no vino y volver a llamarlo al final
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;

json vacio() { return {{"grupos", json::array()}, {"actual", ""}, {"enPantalla", true}}; }

/// Todas las personas, en orden, para recorrerlas sin mirar el grupo.
std::vector<json*> todas(json& d) {
    std::vector<json*> v;
    for (auto& g : d["grupos"])
        for (auto& p : g["personas"])
            v.push_back(&p);
    return v;
}
std::string idDePersona(const json& d) {
    json t = json::array();
    for (const auto& g : d["grupos"])
        for (const auto& p : g["personas"])
            t.push_back({{"id", p["id"]}});
    return idNuevo(t, "n");
}

/// La que sigue a la actual sin llamar; si no quedan más adelante, la primera que falte.
json* proxima(json& d) {
    const auto v = todas(d);
    bool paso = texto(d, "actual").empty();
    json* antes = nullptr;
    for (json* p : v) {
        const bool falta = texto(*p, "estado") == "pendiente";
        if (paso && falta) return p;
        if (falta && antes == nullptr) antes = p;
        if (texto(*p, "id") == texto(d, "actual")) paso = true;
    }
    return antes;
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "cargar") { // «# 5.º A» abre un grupo; «Ana Pérez; Mejor promedio; ruta de la foto»
        json g = json::array();
        int n = 0;
        for (const std::string& l : lineas(texto(a, "texto"))) {
            if (l[0] == '#') {
                g.push_back({{"id", idNuevo(g, "g")},
                             {"titulo", recortar(l.substr(1))},
                             {"personas", json::array()}});
                continue;
            }
            if (g.empty()) g.push_back({{"id", "g1"}, {"titulo", ""}, {"personas", json::array()}});
            const auto c = columnas(l);
            if (c[0].empty()) continue;
            g.back()["personas"].push_back({{"id", "n" + std::to_string(++n)},
                                            {"nombre", c[0]},
                                            {"mencion", c.size() > 1 ? c[1] : ""},
                                            {"foto", c.size() > 2 ? c[2] : ""},
                                            {"estado", "pendiente"},
                                            {"llamadoMs", 0}});
        }
        if (n == 0) return traducir("oficio", "Escribí un nombre por línea. Con «# 5.º A» empieza un grupo.");
        d["grupos"] = g, d["actual"] = "";
        return {};
    }
    if (accion == "persona") {
        if (texto(a, "id").empty()) {
            if (texto(a, "nombre").empty()) return traducir("oficio", "Falta el nombre.");
            if (d["grupos"].empty())
                d["grupos"].push_back({{"id", "g1"}, {"titulo", ""}, {"personas", json::array()}});
            json* g = porId(d["grupos"], texto(a, "grupo"));
            if (g == nullptr) g = &d["grupos"].back();
            const std::string id = idDePersona(d);
            (*g)["personas"].push_back({{"id", id},
                                        {"nombre", texto(a, "nombre")},
                                        {"mencion", texto(a, "mencion")},
                                        {"foto", texto(a, "foto")},
                                        {"estado", "pendiente"},
                                        {"llamadoMs", 0}});
            return {};
        }
        for (json* p : todas(d))
            if (texto(*p, "id") == texto(a, "id")) {
                copiarTextos(*p, a, {"nombre", "mencion", "foto"});
                return {};
            }
        return traducir("oficio", "Esa persona no está en la lista.");
    }
    if (accion == "siguiente" || accion == "llamar") {
        json* p = nullptr;
        if (accion == "siguiente") {
            p = proxima(d);
            if (p == nullptr) return traducir("oficio", "Ya se llamó a todos.");
        } else {
            for (json* x : todas(d))
                if (texto(*x, "id") == texto(a, "id")) p = x;
            if (p == nullptr) return traducir("oficio", "Esa persona no está en la lista.");
        }
        (*p)["estado"] = "llamado", (*p)["llamadoMs"] = m.ahoraMs;
        d["actual"] = (*p)["id"], d["enPantalla"] = true;
        return {};
    }
    if (accion == "volver") { // el último que se llamó vuelve a la fila
        json *ult = nullptr, *previo = nullptr;
        for (json* p : todas(d))
            if (texto(*p, "id") == texto(d, "actual")) ult = p;
        if (ult == nullptr) return traducir("oficio", "Todavía no se llamó a nadie.");
        (*ult)["estado"] = "pendiente", (*ult)["llamadoMs"] = 0;
        for (json* p : todas(d))
            if (texto(*p, "estado") == "llamado" &&
                (previo == nullptr || p->value("llamadoMs", 0LL) >= previo->value("llamadoMs", 0LL)))
                previo = p;
        d["actual"] = previo != nullptr ? (*previo)["id"] : json("");
        return {};
    }
    if (accion == "ausente") { // sin id, al que toca ahora: se saltea y queda para el final
        json* p = nullptr;
        if (texto(a, "id").empty())
            p = proxima(d);
        else
            for (json* x : todas(d))
                if (texto(*x, "id") == texto(a, "id")) p = x;
        if (p == nullptr) return traducir("oficio", "Esa persona no está en la lista.");
        (*p)["estado"] = "ausente";
        if (texto(*p, "id") == texto(d, "actual")) d["enPantalla"] = false;
        return {};
    }
    if (accion == "pantalla") {
        d["enPantalla"] = logico(a, "nombre", true);
        return {};
    }
    if (accion == "reiniciar") {
        for (json* p : todas(d))
            (*p)["estado"] = "pendiente", (*p)["llamadoMs"] = 0;
        d["actual"] = "";
        return {};
    }
    if (accion == "mover") {
        for (auto& g : d["grupos"])
            mover(g["personas"], texto(a, "id"), entero(a, "lugares"));
        mover(d["grupos"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "quitar") {
        if (texto(a, "id") == texto(d, "actual")) d["actual"] = "";
        for (auto& g : d["grupos"])
            if (quitarPorId(g["personas"], texto(a, "id"))) return {};
        if (!quitarPorId(d["grupos"], texto(a, "id"))) pedirPorId(d["grupos"], a, e);
        return e;
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento&) {
    json grupos = json::array(), detalle = json::object(), actual = nullptr, ausentes = json::array();
    int total = 0, llamados = 0;
    for (const auto& g : d["grupos"]) {
        json ps = json::array();
        for (const auto& p : g["personas"]) {
            const std::string id = texto(p, "id"), est = texto(p, "estado");
            ++total, llamados += est == "llamado";
            // En la página nadie figura como ausente.
            ps.push_back({{"id", id},
                          {"nombre", p["nombre"]},
                          {"mencion", p["mencion"]},
                          {"estado", est == "ausente" ? "pendiente" : est}});
            detalle[id] = {{"foto", p["foto"]},
                           {"estado", est},
                           {"grupo", g["titulo"]},
                           {"nombre", p["nombre"]},
                           {"mencion", p["mencion"]}};
            if (est == "ausente") ausentes.push_back(id);
            if (id == texto(d, "actual")) actual = id;
        }
        grupos.push_back({{"id", g["id"]}, {"titulo", g["titulo"]}, {"personas", ps}});
    }
    json copia = d;
    const json* sigue = proxima(copia);
    return {{"grupos", grupos},
            {"actual", actual},
            {"privado",
             {{"detalle", detalle},
              {"sigue", sigue != nullptr ? (*sigue)["id"] : json(nullptr)},
              {"total", total},
              {"llamados", llamados},
              {"ausentes", ausentes},
              {"enPantalla", d["enPantalla"]}}}};
}

json rotulos(const json& v) {
    if (!v["actual"].is_string() || !logico(v["privado"], "enPantalla")) return json::array();
    const json& p = v["privado"]["detalle"][v["actual"].get<std::string>()];
    return json::array(
        {{{"grafico", "zocalo"},
          {"valores",
           {{"nombre", p["nombre"]}, {"cargo", texto(p, "mencion").empty() ? p["grupo"] : p["mencion"]}}}}});
}

json acciones() {
    return {{"cargar", "texto: un nombre por línea, «nombre; mención; foto»; «# 5.º A» empieza un grupo "
                       "(reemplaza la lista)"},
            {"persona", "id (para cambiarla) o grupo, nombre, mencion, foto (ruta)"},
            {"siguiente", "llama al que toca y lo pone en pantalla"},
            {"llamar", "id"},
            {"volver", "deshace el último llamado"},
            {"ausente", "id (sin id, el que toca): lo saltea"},
            {"pantalla", "nombre: false lo saca de la pantalla"},
            {"reiniciar", ""},
            {"mover", "id, lugares"},
            {"quitar", "id"}};
}
} // namespace
Oficio nombres() { return {"nombres", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
