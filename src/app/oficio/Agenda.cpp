// src/app/oficio/Agenda.cpp — las charlas en orden, quién habla y cuánto le queda
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdio>

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;

json vacio() { return {{"charlas", json::array()}, {"avisoMin", 5}}; }

json nueva(const json& lista) {
    return {{"id", idNuevo(lista, "c")},
            {"titulo", ""},
            {"quien", ""},
            {"cargo", ""},
            {"ficha", ""},
            {"foto", ""},
            {"sala", ""},
            {"dia", ""},
            {"hora", ""},
            {"minutos", 20},
            {"extra", 0},
            {"estado", "pendiente"},
            {"empezoMs", 0},
            {"terminoMs", 0}};
}

bool horaValida(const std::string& h) {
    int a = 0, b = 0;
    char c = 0;
    return h.empty() || (std::sscanf(h.c_str(), "%d%c%d", &a, &c, &b) == 3 && c == ':' && a >= 0 && a < 24 &&
                         b >= 0 && b < 60);
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    json& l = d["charlas"];
    if (accion == "cargar") { // «10:00; 20; Marta Ruiz; Energía en el barrio; Cooperativa Sur»
        json n = json::array();
        for (const std::string& s : lineas(texto(a, "texto"))) {
            const auto c = columnas(s);
            if (c.size() < 4 || !horaValida(c[0]))
                return traducir("oficio",
                                "Escribí una charla por línea: «10:00; 20; Quién habla; Título; Cargo».");
            json x = nueva(n);
            x["hora"] = c[0], x["minutos"] = std::clamp(entero({{"n", c[1]}}, "n", 20), 1, 600),
            x["quien"] = c[2], x["titulo"] = c[3];
            if (c.size() > 4) x["cargo"] = c[4];
            if (c.size() > 5) x["sala"] = c[5];
            n.push_back(x);
        }
        if (n.empty())
            return traducir("oficio",
                            "Escribí una charla por línea: «10:00; 20; Quién habla; Título; Cargo».");
        l = n;
        return {};
    }
    if (accion == "charla") {
        if (!horaValida(texto(a, "hora"))) return traducir("oficio", "La hora va así: 15:30.");
        json* x = nullptr;
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty() && texto(a, "quien").empty())
                return traducir("oficio", "Falta el título o quién habla.");
            l.push_back(nueva(l));
            x = &l.back();
        } else if ((x = pedirPorId(l, a, e)) == nullptr) {
            return e;
        }
        copiarTextos(*x, a, {"titulo", "quien", "cargo", "ficha", "foto", "sala", "dia", "hora"});
        if (a.contains("minutos")) (*x)["minutos"] = std::clamp(entero(a, "minutos", 20), 1, 600);
        return {};
    }
    if (accion == "empezar") {
        json* x = pedirPorId(l, a, e);
        if (x == nullptr) return e;
        for (auto& o : l)
            if (texto(o, "estado") == "actual" && &o != x) o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
        (*x)["estado"] = "actual", (*x)["empezoMs"] = m.ahoraMs, (*x)["extra"] = 0;
        return {};
    }
    if (accion == "siguiente") return avanzar(l, m.ahoraMs) ? "" : traducir("oficio", "No quedan charlas.");
    if (accion == "anterior")
        return retroceder(l, m.ahoraMs) ? "" : traducir("oficio", "Ya estás en el primero.");
    if (accion == "terminar") {
        for (auto& o : l)
            if (texto(o, "estado") == "actual") {
                o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
                return {};
            }
        return traducir("oficio", "No hay ninguna charla en curso.");
    }
    if (accion == "sumar_tiempo") {
        for (auto& o : l)
            if (texto(o, "estado") == "actual") {
                o["extra"] = std::clamp(entero(o, "extra") + entero(a, "minutos", 1), -600, 600);
                return {};
            }
        return traducir("oficio", "No hay ninguna charla en curso.");
    }
    if (accion == "aviso") {
        d["avisoMin"] = std::clamp(entero(a, "minutos", 5), 0, 60);
        return {};
    }
    if (accion == "reiniciar") {
        for (auto& o : l)
            o["estado"] = "pendiente", o["empezoMs"] = 0, o["terminoMs"] = 0, o["extra"] = 0;
        return {};
    }
    if (accion == "mover") {
        mover(l, texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "quitar") {
        if (!quitarPorId(l, texto(a, "id"))) pedirPorId(l, a, e);
        return e;
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento&) {
    json charlas = json::array(), actual = nullptr, sigue = nullptr, detalle = json::object();
    std::int64_t hasta = 0;
    for (const auto& x : d["charlas"]) {
        charlas.push_back(
            {{"id", x["id"]},
             {"titulo", x["titulo"]},
             {"quien", x["quien"]},
             {"cargo", x["cargo"]},
             {"sala", x["sala"]},
             {"dia", x["dia"]},
             {"hora", x["hora"]},
             {"minutos", entero(x, "minutos") + (texto(x, "estado") == "actual" ? entero(x, "extra") : 0)},
             {"estado", x["estado"]},
             {"empezoMs", x["empezoMs"]}});
        detalle[texto(x, "id")] = {{"ficha", x["ficha"]}, {"foto", x["foto"]}, {"terminoMs", x["terminoMs"]}};
        if (texto(x, "estado") == "actual")
            actual = x["id"],
            hasta = x.value("empezoMs", 0LL) + (entero(x, "minutos") + entero(x, "extra")) * 60000LL;
        if (texto(x, "estado") == "pendiente" && sigue.is_null()) sigue = x["id"];
    }
    return {{"charlas", charlas},
            {"actual", actual},
            {"privado",
             {{"detalle", detalle}, {"sigue", sigue}, {"hastaMs", hasta}, {"avisoMin", d["avisoMin"]}}}};
}

json rotulos(const json& v) {
    const json* x = v["actual"].is_string() ? porId(v["charlas"], v["actual"].get<std::string>()) : nullptr;
    if (x == nullptr) return json::array();
    return json::array({{{"grafico", "zocalo"},
                         {"valores",
                          {{"nombre", (*x)["quien"]},
                           {"cargo", texto(*x, "cargo").empty() ? (*x)["titulo"] : (*x)["cargo"]}}}}});
}

json acciones() {
    return {
        {"cargar", "texto: una charla por línea, «hora; minutos; quién habla; título; cargo; sala»"},
        {"charla", "id (para cambiarla), titulo, quien, cargo, ficha, foto (ruta), sala, dia, hora, minutos"},
        {"empezar", "id: arranca su reloj"},
        {"siguiente", "termina la actual y empieza la que sigue"},
        {"anterior", ""},
        {"terminar", ""},
        {"sumar_tiempo", "minutos (negativo resta)"},
        {"aviso", "minutos: cuánto antes del final cambia de color el reloj del orador"},
        {"reiniciar", ""},
        {"mover", "id, lugares"},
        {"quitar", "id"}};
}
} // namespace
Oficio agenda() { return {"agenda", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
