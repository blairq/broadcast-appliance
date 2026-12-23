// ============================================================================
// src/app/oficio/Acreditacion.cpp — la puerta de la asamblea: quién llegó, a quién representa y
// cuánto suma, para el quórum de la primera y la segunda convocatoria
//
// Un miembro cuenta si está o si le dio poder a alguien que está: si el apoderado se va, sus
// representados dejan de contar solos. El coeficiente es el porcentaje del consorcio; sin
// coeficientes, cada uno vale uno.
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;

json vacio() {
    return {{"miembros", json::array()},
            {"maxPoderes", 0},
            {"primera", {{"hora", ""}, {"porcentaje", 50}, {"masUno", true}}},
            {"segunda", {{"hora", ""}, {"porcentaje", 0}, {"masUno", false}}},
            {"enSegunda", false},
            {"asuntos", json::array()}};
}

/// «12,5» o «12.5%» → 12.5; sin depender del idioma del sistema.
double decimal(const json& a, const char* clave) {
    const auto it = a.find(clave);
    if (it == a.end()) return 0;
    if (it->is_number()) return std::max(0.0, it->get<double>());
    if (!it->is_string()) return 0;
    double n = 0, escala = 0;
    for (const char c : it->get<std::string>()) {
        if (c >= '0' && c <= '9') {
            if (escala > 0)
                n += (c - '0') * escala, escala /= 10;
            else
                n = n * 10 + (c - '0');
        } else if ((c == ',' || c == '.') && escala == 0) {
            escala = 0.1;
        } else if (c != ' ' && c != '%') {
            return 0;
        }
    }
    return n;
}

bool presente(const json& x) { return logico(x, "presente"); }
/// Está, o lo representa alguien que está.
bool cuenta(const json& d, const json& x) {
    if (presente(x)) return true;
    const json* r = porId(d["miembros"], texto(x, "apoderado"));
    return r != nullptr && presente(*r);
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "cargar") { // «1.º A; García, Marta; 4,25»: unidad, nombre, coeficiente. O solo el nombre.
        json n = logico(a, "sumar") ? d["miembros"] : json::array();
        const std::size_t antes = n.size();
        for (const std::string& l : lineas(texto(a, "texto"))) {
            const auto c = columnas(l);
            json x = {{"id", idNuevo(n, "m")},
                      {"unidad", c.size() > 1 ? c[0] : ""},
                      {"nombre", c.size() > 1 ? c[1] : c[0]},
                      {"coeficiente", c.size() > 2 ? decimal({{"n", c[2]}}, "n") : 0.0},
                      {"presente", false},
                      {"como", ""},
                      {"llegoMs", 0},
                      {"apoderado", ""}};
            if (!texto(x, "nombre").empty()) n.push_back(x);
        }
        if (n.size() == antes)
            return traducir("oficio", "Escribí uno por línea: «1.º A; Marta García; 4,25».");
        d["miembros"] = n;
        return {};
    }
    if (accion == "llego" || accion == "se_fue") {
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        (*x)["presente"] = accion == "llego";
        if (accion == "llego") {
            (*x)["como"] = texto(a, "como") == "remoto" ? "remoto" : "sala";
            (*x)["llegoMs"] = m.ahoraMs;
            (*x)["apoderado"] = ""; // vino: el poder que había dado ya no vale
        }
        return {};
    }
    if (accion == "poder") { // `id` le da su voto a `a`
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        const std::string quien = texto(a, "a");
        if (quien.empty()) {
            (*x)["apoderado"] = "";
            return {};
        }
        const json* r = porId(d["miembros"], quien);
        if (r == nullptr) return llenar(traducir("oficio", "No encontré «%1» en la lista."), {quien});
        if (r == x) return traducir("oficio", "Nadie puede representarse a sí mismo.");
        if (presente(*x)) return traducir("oficio", "Está presente: no necesita que lo representen.");
        if (!texto(*r, "apoderado").empty())
            return traducir("oficio", "Esa persona ya le dio su poder a otra.");
        int lleva = 0;
        for (const auto& o : d["miembros"]) {
            if (&o != x && texto(o, "apoderado") == quien) ++lleva;
            if (texto(o, "apoderado") == texto(*x, "id"))
                return traducir("oficio", "Esa persona representa a otras: su poder no se puede pasar.");
        }
        if (const int tope = entero(d, "maxPoderes"); tope > 0 && lleva >= tope)
            return llenar(traducir("oficio", "Ya representa a %1, que es el máximo."),
                          {std::to_string(lleva)});
        (*x)["apoderado"] = quien;
        return {};
    }
    if (accion == "reglas") {
        if (a.contains("maxPoderes")) d["maxPoderes"] = std::clamp(entero(a, "maxPoderes"), 0, 1000);
        for (const char* k : {"primera", "segunda"})
            if (a.contains(k) && a[k].is_object()) {
                if (a[k].contains("hora")) d[k]["hora"] = texto(a[k], "hora");
                if (a[k].contains("porcentaje"))
                    d[k]["porcentaje"] = std::clamp(entero(a[k], "porcentaje"), 0, 100);
                if (a[k].contains("masUno")) d[k]["masUno"] = logico(a[k], "masUno");
            }
        return {};
    }
    if (accion == "convocatoria") {
        d["enSegunda"] = logico(a, "segunda");
        return {};
    }
    if (accion == "asunto") { // lo que se votó, para el acta y la página
        json votos = nullptr;
        if (a.contains("si") || a.contains("no"))
            votos = {{"si", std::max(0, entero(a, "si"))},
                     {"no", std::max(0, entero(a, "no"))},
                     {"abstenciones", std::max(0, entero(a, "abstenciones"))}};
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["asuntos"].push_back({{"id", idNuevo(d["asuntos"], "a")},
                                    {"titulo", texto(a, "titulo")},
                                    {"resultado", texto(a, "resultado")},
                                    {"votos", votos}});
            return {};
        }
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"titulo", "resultado"});
        if (!votos.is_null()) (*x)["votos"] = votos;
        return {};
    }
    if (accion == "quitar") {
        const std::string id = texto(a, "id");
        if (quitarPorId(d["asuntos"], id)) return {};
        if (!quitarPorId(d["miembros"], id)) pedirPorId(d["miembros"], a, e);
        for (auto& x : d["miembros"])
            if (texto(x, "apoderado") == id) x["apoderado"] = "";
        return e;
    }
    if (accion == "todos_afuera") {
        for (auto& x : d["miembros"])
            x["presente"] = false, x["apoderado"] = "", x["como"] = "", x["llegoMs"] = 0;
        d["enSegunda"] = false;
        return {};
    }
    return noConozco(accion);
}

double redondear(double x) { return std::round(x * 100) / 100; }

json vista(const json& d, const Momento& m) {
    int total = 0, presentes = 0, representados = 0;
    double suma = 0, hay = 0;
    bool coeficientes = false;
    for (const auto& x : d["miembros"])
        coeficientes = coeficientes || decimal(x, "coeficiente") > 0;
    json miembros = json::array();
    for (json x : d["miembros"]) {
        const double vale = coeficientes ? decimal(x, "coeficiente") : 1;
        const bool c = cuenta(d, x);
        ++total, suma += vale;
        if (presente(x))
            ++presentes;
        else if (c)
            ++representados;
        if (c) hay += vale;
        int representa = 0;
        for (const auto& o : d["miembros"])
            representa += texto(o, "apoderado") == texto(x, "id") ? 1 : 0;
        const json* r = porId(d["miembros"], texto(x, "apoderado"));
        x["cuenta"] = c, x["representa"] = representa,
        x["apoderadoNombre"] = r != nullptr ? (*r)["nombre"] : json("");
        miembros.push_back(x);
    }
    const json& reglas = d[logico(d, "enSegunda") ? "segunda" : "primera"];
    const double porcentaje = suma > 0 ? hay * 100 / suma : 0, necesario = entero(reglas, "porcentaje");
    // «La mitad más uno»: tiene que pasar el porcentaje, no solo llegar.
    const bool quorum = hay > 0 && (logico(reglas, "masUno") ? porcentaje > necesario + 1e-9
                                                             : porcentaje + 1e-9 >= necesario);
    const std::string hora2 = texto(d["segunda"], "hora");
    return {{"total", total},
            {"presentes", presentes},
            {"representados", representados},
            {"porcentaje", redondear(porcentaje)},
            {"necesario", necesario},
            {"hayQuorum", quorum},
            {"asuntos", d["asuntos"]},
            {"privado",
             {{"miembros", miembros},
              {"coeficientes", coeficientes},
              {"suma", redondear(suma)},
              {"maxPoderes", d["maxPoderes"]},
              {"primera", d["primera"]},
              {"segunda", d["segunda"]},
              {"enSegunda", d["enSegunda"]},
              {"masUno", reglas["masUno"]},
              // Ya es la hora de la segunda y en la primera no alcanzó: se ofrece pasar.
              {"tocaSegunda", !logico(d, "enSegunda") && !quorum && !hora2.empty() && m.hora >= hora2}}}};
}

json rotulos(const json& v) {
    if (entero(v, "total") == 0) return json::array();
    return json::array(
        {{{"grafico", "quorum"},
          {"valores",
           {{"presentes", entero(v, "presentes") + entero(v, "representados")}, {"total", v["total"]}}}}});
}

json acciones() {
    return {{"cargar", "texto: uno por línea, «unidad; nombre; coeficiente» o solo el nombre; sumar: true "
                       "para no reemplazar"},
            {"llego", "id, como: sala | remoto"},
            {"se_fue", "id"},
            {"poder", "id (quien no viene), a (id de quien lo representa; vacío lo saca)"},
            {"reglas", "maxPoderes (0 = sin tope), primera y segunda: {hora, porcentaje, masUno}"},
            {"convocatoria", "segunda: true | false"},
            {"asunto", "id (para cambiarlo), titulo, resultado, si, no, abstenciones"},
            {"quitar", "id"},
            {"todos_afuera", "vacía la acreditación, sin borrar la lista"}};
}
} // namespace
Oficio acreditacion() { return {"acreditacion", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
