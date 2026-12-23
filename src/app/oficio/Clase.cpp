// src/app/oficio/Clase.cpp — la clase: los momentos con su tiempo, la consigna con su reloj, los
// materiales de cada momento, la tarea y a quién le toca contestar (sin repetir hasta que pasen todos)
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;

json vacio() {
    return {{"tema", ""},
            {"objetivo", ""},
            {"momentos", json::array()},
            {"consigna", nullptr},
            {"tareas", json::array()},
            {"materiales", json::array()},
            {"alumnos", json::array()},
            {"sorteado", ""}};
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "clase") {
        copiarTextos(d, a, {"tema", "objetivo"});
        return {};
    }
    if (accion == "momentos") { // el plan entero, una línea por momento: «Inicio; 5»
        json n = json::array();
        for (const std::string& l : lineas(texto(a, "texto"))) {
            const auto c = columnas(l);
            if (c[0].empty()) continue;
            n.push_back({{"id", idNuevo(n, "m")},
                         {"titulo", c[0]},
                         {"minutos", std::clamp(c.size() > 1 ? entero({{"n", c[1]}}, "n") : 0, 0, 600)},
                         {"estado", "pendiente"},
                         {"empezoMs", 0},
                         {"terminoMs", 0}});
        }
        if (n.empty())
            return traducir("oficio", "Escribí al menos un momento, uno por línea: «Explicación; 15».");
        d["momentos"] = n;
        return {};
    }
    if (accion == "momento") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["momentos"].push_back({{"id", idNuevo(d["momentos"], "m")},
                                     {"titulo", texto(a, "titulo")},
                                     {"minutos", std::clamp(entero(a, "minutos"), 0, 600)},
                                     {"estado", "pendiente"},
                                     {"empezoMs", 0},
                                     {"terminoMs", 0}});
            return {};
        }
        json* x = pedirPorId(d["momentos"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"titulo"});
        if (a.contains("minutos")) (*x)["minutos"] = std::clamp(entero(a, "minutos"), 0, 600);
        return {};
    }
    if (accion == "siguiente")
        return avanzar(d["momentos"], m.ahoraMs) ? "" : traducir("oficio", "No quedan momentos en el plan.");
    if (accion == "anterior")
        return retroceder(d["momentos"], m.ahoraMs) ? "" : traducir("oficio", "Ya estás en el primero.");
    if (accion == "reiniciar") {
        for (auto& x : d["momentos"])
            x["estado"] = "pendiente", x["empezoMs"] = 0, x["terminoMs"] = 0;
        d["consigna"] = nullptr;
        return {};
    }
    if (accion == "consigna") {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Escribí la consigna.");
        const int min = std::clamp(entero(a, "minutos"), 0, 600);
        d["consigna"] = {{"titulo", texto(a, "titulo")},
                         {"detalle", texto(a, "detalle")},
                         {"hastaMs", min > 0 ? m.ahoraMs + min * 60000LL : 0}};
        return {};
    }
    if (accion == "mas_tiempo") {
        if (!d["consigna"].is_object()) return traducir("oficio", "No hay ninguna consigna en pantalla.");
        d["consigna"]["hastaMs"] = std::max<std::int64_t>(m.ahoraMs, d["consigna"].value("hastaMs", 0LL)) +
                                   std::clamp(entero(a, "minutos", 1), 1, 600) * 60000LL;
        return {};
    }
    if (accion == "cerrar_consigna") {
        d["consigna"] = nullptr;
        return {};
    }
    if (accion == "tarea") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["tareas"].push_back({{"id", idNuevo(d["tareas"], "t")},
                                   {"titulo", texto(a, "titulo")},
                                   {"detalle", texto(a, "detalle")},
                                   {"entrega", texto(a, "entrega")}});
            return {};
        }
        json* x = pedirPorId(d["tareas"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"titulo", "detalle", "entrega"});
        return e;
    }
    if (accion == "material") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["materiales"].push_back({{"id", idNuevo(d["materiales"], "x")},
                                       {"titulo", texto(a, "titulo")},
                                       {"documento", texto(a, "documento")},
                                       {"enlace", texto(a, "enlace")},
                                       {"momento", texto(a, "momento")}});
            return {};
        }
        json* x = pedirPorId(d["materiales"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"titulo", "documento", "enlace", "momento"});
        return e;
    }
    if (accion == "quitar") {
        for (const char* l : {"momentos", "tareas", "materiales"})
            if (quitarPorId(d[l], texto(a, "id"))) return {};
        pedirPorId(d["tareas"], a, e);
        return e;
    }
    if (accion == "mover") {
        for (const char* l : {"momentos", "tareas", "materiales"})
            mover(d[l], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "alumnos") { // la lista para sortear; las marcas de quién ya pasó siguen por nombre
        std::vector<std::string> nombres;
        if (a.contains("nombres") && a["nombres"].is_array()) {
            for (const auto& x : a["nombres"])
                if (x.is_string() && !recortar(x.get<std::string>()).empty())
                    nombres.push_back(recortar(x.get<std::string>()));
        } else {
            nombres = lineas(texto(a, "nombres"));
        }
        json n = json::array();
        for (const std::string& s : nombres) {
            bool paso = false;
            for (const auto& x : d["alumnos"])
                paso = paso || (texto(x, "nombre") == s && logico(x, "paso"));
            n.push_back({{"nombre", s}, {"paso", paso}});
        }
        d["alumnos"] = n;
        return {};
    }
    if (accion == "sortear") {
        std::vector<json*> faltan;
        for (auto& x : d["alumnos"])
            if (!logico(x, "paso")) faltan.push_back(&x);
        if (faltan.empty()) {
            for (auto& x : d["alumnos"]) {
                x["paso"] = false;
                // Al empezar otra vuelta, no el mismo dos veces seguidas.
                if (d["alumnos"].size() == 1 || texto(x, "nombre") != texto(d, "sorteado"))
                    faltan.push_back(&x);
            }
        }
        if (faltan.empty()) return traducir("oficio", "Cargá primero los nombres de los alumnos.");
        json& x = *faltan[m.azar % faltan.size()];
        x["paso"] = true;
        d["sorteado"] = x["nombre"];
        return {};
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento& m) {
    json momentos = json::array(), tiempos = json::object();
    int total = 0, faltan = 0;
    for (const auto& x : d["momentos"]) {
        momentos.push_back(
            {{"id", x["id"]}, {"titulo", x["titulo"]}, {"minutos", x["minutos"]}, {"estado", x["estado"]}});
        tiempos[texto(x, "id")] = {{"empezoMs", x["empezoMs"]}, {"terminoMs", x["terminoMs"]}};
        total += entero(x, "minutos");
        if (texto(x, "estado") == "pendiente") faltan += entero(x, "minutos");
        if (texto(x, "estado") == "actual") {
            const auto van = static_cast<int>((m.ahoraMs - x.value("empezoMs", 0LL)) / 60000);
            faltan += std::max(0, entero(x, "minutos") - van);
        }
    }
    int pasaron = 0;
    for (const auto& x : d["alumnos"])
        pasaron += logico(x, "paso") ? 1 : 0;
    return {{"tema", d["tema"]},
            {"objetivo", d["objetivo"]},
            {"momentos", momentos},
            {"consigna", d["consigna"]},
            {"tareas", d["tareas"]},
            {"materiales", d["materiales"]},
            {"privado",
             {{"tiempos", tiempos},
              {"minutos", total},
              {"faltanMinutos", faltan},
              {"alumnos", d["alumnos"]},
              {"pasaron", pasaron},
              {"sorteado", d["sorteado"]}}}};
}

json rotulos(const json& v) {
    json out = json::array();
    if (v["consigna"].is_object())
        out.push_back({{"grafico", "consigna"},
                       {"valores",
                        {{"titulo", v["consigna"]["titulo"]},
                         {"detalle", v["consigna"]["detalle"]},
                         {"hastaMs", v["consigna"]["hastaMs"]}}}});
    return out;
}

json acciones() {
    return {{"clase", "tema, objetivo"},
            {"momentos", "texto: el plan entero, una línea por momento, «título; minutos»"},
            {"momento", "id (para cambiar uno), titulo, minutos"},
            {"siguiente", "pasa al momento que sigue"},
            {"anterior", "vuelve"},
            {"reiniciar", "el plan desde el principio"},
            {"consigna", "titulo, detalle, minutos: lo que tienen que hacer ahora, con su cuenta regresiva"},
            {"mas_tiempo", "minutos"},
            {"cerrar_consigna", ""},
            {"tarea", "id (para cambiarla), titulo, detalle, entrega (AAAA-MM-DD)"},
            {"material", "id (para cambiarlo), titulo, documento (id), enlace, momento (id)"},
            {"alumnos", "nombres: lista"},
            {"sortear", "elige a quién le toca, sin repetir"},
            {"mover", "id, lugares (negativo sube)"},
            {"quitar", "id"}};
}
} // namespace
Oficio clase() { return {"clase", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
