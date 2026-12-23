// src/app/oficio/Cartelera.cpp — los carteles de un lugar: la lista de precios, el turno que se llama
// y qué escena toca a cada hora
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

json vacio() {
    return {{"listas", json::array()},
            {"moneda", "$"},
            {"turno",
             {{"numero", 0}, {"puesto", ""}, {"ultimos", json::array()}, {"llamadoMs", 0}, {"usado", false}}},
            {"horarios", json::array()},
            {"programacion", false}};
}

/// «1.250,50», «1250.5», «$ 1.250» → 1250.5; -1 si no es un número («a consultar» queda como está).
double precio(const std::string& s) {
    std::string n;
    for (const char c : s) {
        if ((c >= '0' && c <= '9') || c == ',' || c == '.')
            n += c;
        else if (c != ' ' && c != '$')
            return -1;
    }
    if (n.empty()) return -1;
    const auto ult = n.find_last_of(",.");
    // Tres cifras después del último separador es de miles («1.250»); una o dos, los centavos.
    const bool decimales = ult != std::string::npos && n.size() - ult - 1 != 3;
    double v = 0, escala = 0.1;
    for (std::size_t i = 0; i < n.size(); ++i) {
        if (n[i] == ',' || n[i] == '.') continue;
        if (decimales && i > ult)
            v += (n[i] - '0') * escala, escala /= 10;
        else
            v = v * 10 + (n[i] - '0');
    }
    return v;
}
/// Como estaba escrito: con los mismos separadores y con centavos solo si los tenía.
std::string escribir(double v, const std::string& modelo) {
    const auto ult = modelo.find_last_of(",.");
    const std::size_t resto = ult == std::string::npos ? 0 : modelo.size() - ult - 1;
    const bool centavos = ult != std::string::npos && resto != 3;
    const char decimal = centavos ? modelo[ult] : ',';
    const char miles = ult == std::string::npos ? '\0'
                       : centavos ? (modelo.find_first_of(",.") != ult ? (decimal == ',' ? '.' : ',') : '\0')
                                  : modelo[ult];
    const auto total = static_cast<long long>(std::llround(v * 100));
    std::string e = std::to_string(total / 100);
    if (miles != '\0')
        for (int i = static_cast<int>(e.size()) - 3; i > 0; i -= 3)
            e.insert(static_cast<std::size_t>(i), 1, miles);
    if (centavos) {
        char b[8];
        std::snprintf(b, sizeof b, "%c%02d", decimal, static_cast<int>(total % 100));
        e += b;
    }
    return e;
}

int minutosDe(const std::string& hora) {
    int h = 0, m = 0;
    char c = 0;
    return std::sscanf(hora.c_str(), "%d%c%d", &h, &c, &m) == 3 && c == ':' && h >= 0 && h <= 24 && m >= 0 &&
                   m < 60
               ? h * 60 + m
               : -1;
}

json* itemDe(json& d, const std::string& id) {
    for (auto& l : d["listas"])
        if (json* x = porId(l["items"], id); x != nullptr) return x;
    return nullptr;
}
std::string idDeItem(const json& d) {
    json todos = json::array();
    for (const auto& l : d["listas"])
        for (const auto& i : l["items"])
            todos.push_back(i);
    return idNuevo(todos, "i");
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "lista") { // crea o cambia una; con `texto`, sus renglones: «Café; 1.200; chico»
        json* l = nullptr;
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["listas"].push_back(
                {{"id", idNuevo(d["listas"], "l")}, {"titulo", ""}, {"items", json::array()}});
            l = &d["listas"].back();
        } else if ((l = pedirPorId(d["listas"], a, e)) == nullptr) {
            return e;
        }
        copiarTextos(*l, a, {"titulo"});
        if (a.contains("texto")) {
            (*l)["items"] = json::array();
            for (const std::string& s : lineas(texto(a, "texto"))) {
                const auto c = columnas(s);
                const std::string id = idDeItem(d);
                (*l)["items"].push_back({{"id", id},
                                         {"nombre", c[0]},
                                         {"precio", c.size() > 1 ? c[1] : ""},
                                         {"detalle", c.size() > 2 ? c[2] : ""},
                                         {"agotado", false}});
            }
        }
        return {};
    }
    if (accion == "item") {
        json* x = itemDe(d, texto(a, "id"));
        if (x == nullptr) {
            if (!texto(a, "id").empty())
                return llenar(traducir("oficio", "No encontré «%1» en la lista."), {texto(a, "id")});
            json* l = porId(d["listas"], texto(a, "lista"));
            if (l == nullptr) return traducir("oficio", "Falta en qué lista va.");
            if (texto(a, "nombre").empty()) return traducir("oficio", "Falta el nombre.");
            const std::string id = idDeItem(d);
            (*l)["items"].push_back(
                {{"id", id}, {"nombre", ""}, {"precio", ""}, {"detalle", ""}, {"agotado", false}});
            x = &(*l)["items"].back();
        }
        copiarTextos(*x, a, {"nombre", "precio", "detalle"});
        if (a.contains("agotado")) (*x)["agotado"] = logico(a, "agotado");
        return {};
    }
    if (accion == "cambiar_precios") {
        const int por = entero(a, "porcentaje"), redondeo = std::max(0, entero(a, "redondeo"));
        if (por == 0 || por <= -100 || por > 1000)
            return traducir("oficio", "Decime cuánto suben o bajan, en porcentaje.");
        int cambiados = 0;
        for (auto& l : d["listas"]) {
            if (!texto(a, "lista").empty() && texto(l, "id") != texto(a, "lista")) continue;
            for (auto& i : l["items"]) {
                const std::string s = texto(i, "precio");
                double v = precio(s);
                if (v <= 0) continue;
                v = v * (100 + por) / 100;
                if (redondeo > 0) v = std::max<double>(redondeo, std::round(v / redondeo) * redondeo);
                i["precio"] = escribir(v, s);
                ++cambiados;
            }
        }
        return cambiados > 0 ? "" : traducir("oficio", "No hay ningún precio para cambiar.");
    }
    if (accion == "llamar") {
        json& t = d["turno"];
        if (entero(t, "numero") > 0 && logico(t, "usado")) {
            t["ultimos"].insert(t["ultimos"].begin(),
                                json({{"numero", t["numero"]}, {"puesto", t["puesto"]}}));
            while (t["ultimos"].size() > 5)
                t["ultimos"].erase(t["ultimos"].size() - 1);
        }
        // Después del 999, el 1: los talonarios dan la vuelta.
        t["numero"] = a.contains("numero")         ? std::clamp(entero(a, "numero", 1), 1, 9999)
                      : entero(t, "numero") >= 999 ? 1
                                                   : entero(t, "numero") + 1;
        if (a.contains("puesto")) t["puesto"] = texto(a, "puesto");
        t["llamadoMs"] = m.ahoraMs, t["usado"] = true;
        return {};
    }
    if (accion == "repetir_turno") {
        if (!logico(d["turno"], "usado")) return traducir("oficio", "Todavía no se llamó a nadie.");
        d["turno"]["llamadoMs"] = m.ahoraMs;
        return {};
    }
    if (accion == "reiniciar_turnos") {
        d["turno"] = vacio()["turno"];
        return {};
    }
    if (accion == "horario") {
        const std::string escena = texto(a, "escena"), desde = texto(a, "desde"), hasta = texto(a, "hasta");
        if (escena.empty()) return traducir("oficio", "Falta qué cartel se muestra.");
        if (minutosDe(desde) < 0 || minutosDe(hasta) < 0 || minutosDe(desde) == minutosDe(hasta))
            return traducir("oficio", "Faltan la hora de inicio y la de fin: «08:00» y «12:00».");
        json dias = json::array();
        if (a.contains("dias") && a["dias"].is_array())
            for (const auto& x : a["dias"])
                if (x.is_number_integer() && x.get<int>() >= 1 && x.get<int>() <= 7) dias.push_back(x);
        json h = {{"id", ""}, {"escena", escena}, {"desde", desde}, {"hasta", hasta}, {"dias", dias}};
        if (texto(a, "id").empty()) {
            h["id"] = idNuevo(d["horarios"], "h");
            d["horarios"].push_back(h);
            return {};
        }
        json* x = pedirPorId(d["horarios"], a, e);
        if (x != nullptr) h["id"] = (*x)["id"], *x = h;
        return e;
    }
    if (accion == "programacion") {
        d["programacion"] = logico(a, "activa");
        return {};
    }
    if (accion == "moneda") {
        d["moneda"] = texto(a, "moneda");
        return {};
    }
    if (accion == "mover") {
        for (auto& l : d["listas"])
            mover(l["items"], texto(a, "id"), entero(a, "lugares"));
        mover(d["listas"], texto(a, "id"), entero(a, "lugares"));
        mover(d["horarios"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "quitar") {
        const std::string id = texto(a, "id");
        for (auto& l : d["listas"])
            if (quitarPorId(l["items"], id)) return {};
        if (!quitarPorId(d["listas"], id) && !quitarPorId(d["horarios"], id)) pedirPorId(d["listas"], a, e);
        return e;
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento& m) {
    const json& t = d["turno"];
    json turno = nullptr;
    if (logico(t, "usado"))
        turno = {{"numero", t["numero"]}, {"puesto", t["puesto"]}, {"ultimos", t["ultimos"]}};
    return {{"listas", d["listas"]},
            {"turno", turno},
            {"privado",
             {{"moneda", d["moneda"]},
              {"llamadoMs", t["llamadoMs"]},
              {"horarios", d["horarios"]},
              {"programacion", d["programacion"]},
              {"toca", escenaProgramada(d, m)}}}};
}

json rotulos(const json& v) {
    json out = json::array();
    if (!v["listas"].empty()) {
        const json& l = v["listas"][0];
        const std::string moneda = texto(v["privado"], "moneda");
        std::string r;
        int n = 0;
        for (const auto& i : l["items"]) {
            if (n == 8) break;
            const std::string p = texto(i, "precio");
            r +=
                (n++ == 0 ? "" : "\n") + texto(i, "nombre") + " | " +
                (logico(i, "agotado") ? traducirEvento("oficio", "Agotado")
                 : precio(p) >= 0 && !moneda.empty() && p.find(moneda) == std::string::npos ? moneda + " " + p
                                                                                            : p);
        }
        out.push_back({{"grafico", "menu"}, {"valores", {{"titulo", l["titulo"]}, {"renglones", r}}}});
    }
    if (v["turno"].is_object())
        out.push_back(
            {{"grafico", "turno"},
             {"valores", {{"titulo", texto(v["turno"], "numero")}, {"bajada", v["turno"]["puesto"]}}}});
    return out;
}

json acciones() {
    return {
        {"lista", "id (para cambiarla), titulo, texto: un renglón por línea, «nombre; precio; detalle»"},
        {"item", "id (para cambiarlo) o lista, nombre, precio, detalle, agotado"},
        {"cambiar_precios", "porcentaje (negativo baja), redondeo (a múltiplos de), lista (sin ella, todas)"},
        {"moneda", "moneda"},
        {"llamar", "el turno que sigue; puesto, numero (para saltar a uno)"},
        {"repetir_turno", ""},
        {"reiniciar_turnos", ""},
        {"horario",
         "id (para cambiarlo), escena, desde, hasta (HH:MM), dias: [1=lunes … 7=domingo] (vacío, todos)"},
        {"programacion", "activa: true hace que las escenas cambien solas a su hora"},
        {"mover", "id, lugares"},
        {"quitar", "id"}};
}
} // namespace

std::string escenaProgramada(const json& d, const Momento& m) {
    const int ahora = minutosDe(m.hora);
    if (ahora < 0) return {};
    for (const auto& h : d["horarios"]) { // el primero de la lista que toca, manda
        const int desde = minutosDe(texto(h, "desde")), hasta = minutosDe(texto(h, "hasta"));
        const bool cruza = hasta < desde; // «22:00 a 02:00»
        if (cruza ? ahora < desde && ahora >= hasta : ahora < desde || ahora >= hasta) continue;
        // Pasada la medianoche todavía es la noche del día anterior.
        const int dia = cruza && ahora < hasta ? (m.diaSemana == 1 ? 7 : m.diaSemana - 1) : m.diaSemana;
        const json& dias = h["dias"];
        if (dias.empty() || std::find(dias.begin(), dias.end(), dia) != dias.end()) return texto(h, "escena");
    }
    return {};
}

Oficio cartelera() { return {"cartelera", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
