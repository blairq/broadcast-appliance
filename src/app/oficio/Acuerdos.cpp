// src/app/oficio/Acuerdos.cpp — los temas de la reunión con su tiempo, lo que se decidió, quién hace qué
// para cuándo y lo que quedó sin resolver. Con eso se arma la minuta, entera o para cada persona.
// Al empezar otra reunión en el mismo proyecto, lo que quedó sin hacer pasa solo y lo que quedó sin
// resolver vuelve como tema.
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <regex>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

json vacio() {
    return {{"titulo", ""},
            {"dia", ""},
            {"temas", json::array()},
            {"decisiones", json::array()},
            {"tareas", json::array()},
            {"abiertos", json::array()},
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

std::int64_t ms(const json& x, const char* clave) {
    const auto it = x.find(clave);
    return it != x.end() && it->is_number() ? it->get<std::int64_t>() : 0;
}

int minutosValidos(int n) { return std::clamp(n, 0, 600); }

/// Los minutos de «10 min», «10'» o «10»; 0 si es otra cosa.
int minutosDe(const std::string& s) {
    static const std::regex re(R"((\d{1,3})\s*(?:min(?:utos?|utes?|s)?\.?|m|')?)", std::regex::icase);
    std::smatch r;
    return std::regex_match(s, r, re) ? minutosValidos(std::stoi(r[1].str())) : 0;
}

/// Un tema de una línea escrita o pegada: «Presupuesto - 10 min - Laura», «2. Presupuesto (10 min)»
/// o columnas de una planilla. Sin minutos, los guiones son del título («Obra - etapa 2»).
struct Linea {
    std::string titulo, quien;
    int minutos = 0;
};
Linea leerLinea(const std::string& linea) {
    if (linea.size() > 400) return {linea, "", 0}; // un párrafo pegado: no hay nada que separar
    static const std::regex vineta(R"(^\s*(?:[-*]\s+|\xE2\x80\xA2\s*|\d{1,2}[.)]\s+))");
    static const std::regex guion(R"(\s+(?:-|\xE2\x80\x93|\xE2\x80\x94)\s+)");
    static const std::regex final_(
        R"(^(.*\S)\s*(?:\(\s*(\d{1,3})\s*(?:min(?:utos?|utes?|s)?\.?|')\s*\)|[\s,:]\s*(\d{1,3})\s*min(?:utos?|utes?|s)?\.?)$)",
        std::regex::icase);
    const std::string l = std::regex_replace(linea, vineta, "");
    std::string titulo, quien;
    int minutos = 0;
    if (std::vector<std::string> c = columnas(l); c.size() > 1) {
        titulo = c[0];
        for (std::size_t i = 1; i < c.size(); ++i) {
            if (const int n = minutosDe(c[i]); n > 0 && minutos == 0)
                minutos = n;
            else if (quien.empty())
                quien = c[i];
        }
    } else {
        const std::vector<std::string> p(std::sregex_token_iterator(l.begin(), l.end(), guion, -1),
                                         std::sregex_token_iterator());
        std::size_t donde = 0;
        for (std::size_t i = p.size(); i-- > 1 && donde == 0;)
            if (minutosDe(p[i]) > 0) donde = i;
        if (donde > 0) {
            minutos = minutosDe(p[donde]);
            for (std::size_t i = 0; i < p.size(); ++i) {
                if (i == donde) continue;
                std::string& a = i < donde ? titulo : quien;
                a += (a.empty() ? "" : " - ") + p[i];
            }
        } else {
            titulo = l;
        }
    }
    if (std::smatch r; minutos == 0 && std::regex_match(titulo, r, final_)) {
        minutos = minutosValidos(std::stoi(r[2].matched ? r[2].str() : r[3].str()));
        titulo = r[1].str(); // al final: `r` mira adentro de `titulo`
        while (!titulo.empty() && (titulo.back() == ':' || titulo.back() == ',' || titulo.back() == ' '))
            titulo.pop_back();
    }
    return {recortar(titulo), recortar(quien), minutos};
}

json* actual(json& temas) {
    for (auto& t : temas)
        if (texto(t, "estado") == "actual") return &t;
    return nullptr;
}

void cerrar(json& t, std::int64_t ahoraMs) {
    t["estado"] = "hecho";
    t["usadoSeg"] = ms(t, "usadoSeg") + std::max<std::int64_t>(0, ahoraMs - ms(t, "empezoMs")) / 1000;
}

/// Pasa a tratar `x` y cierra el que estaba. Un tema que se retoma sigue con el tiempo que ya usó.
void tratar(json& temas, json& x, std::int64_t ahoraMs) {
    if (texto(x, "estado") == "actual") return;
    if (json* antes = actual(temas)) cerrar(*antes, ahoraMs);
    x["estado"] = "actual", x["empezoMs"] = ahoraMs;
}

/// Lo que se anota lleva el tema del momento y, si se está grabando, en qué segundo de la grabación.
json anotacion(json& d, const json& a, const std::string& prefijo, const char* lista, const Momento& m) {
    const json* t = a.contains("tema") ? porId(d["temas"], texto(a, "tema")) : actual(d["temas"]);
    return {{"id", idNuevo(d[lista], prefijo)},
            {"texto", texto(a, "texto")},
            {"tema", t ? texto(*t, "id") : ""},
            {"temaTitulo", t                    ? texto(*t, "titulo")
                           : a.contains("tema") ? texto(a, "tema")
                                                : ""},
            {"creadoMs", m.ahoraMs},
            {"grabacionSeg", m.grabaDesdeMs > 0 ? (m.ahoraMs - m.grabaDesdeMs) / 1000 : -1}};
}

std::string cambiarTema(json& d, json& x, const json& a) {
    if (!a.contains("tema")) return {};
    const json* t = porId(d["temas"], texto(a, "tema"));
    x["tema"] = t ? texto(*t, "id") : "";
    x["temaTitulo"] = t ? texto(*t, "titulo") : texto(a, "tema");
    return {};
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (texto(d, "dia").empty()) d["dia"] = m.dia;
    if (accion == "reunion") {
        if (!fechaValida(texto(a, "dia"))) return traducir("oficio", "El día va así: 2026-10-25.");
        copiarTextos(d, a, {"titulo", "dia"});
        return {};
    }
    if (accion == "temas") {
        json n = logico(a, "sumar") ? d["temas"] : json::array();
        const std::size_t habia = n.size();
        for (const std::string& l : lineas(texto(a, "texto"))) {
            const Linea t = leerLinea(l);
            if (t.titulo.empty()) continue;
            n.push_back({{"id", idNuevo(n, "m")},
                         {"titulo", t.titulo},
                         {"quien", t.quien},
                         {"minutos", t.minutos},
                         {"estado", "pendiente"},
                         {"empezoMs", 0},
                         {"usadoSeg", 0}});
        }
        if (n.size() == habia) return traducir("oficio", "Escribí al menos un tema, uno por línea.");
        d["temas"] = n;
        return {};
    }
    if (accion == "tema") {
        json* x = pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e;
        if (!texto(a, "titulo").empty()) (*x)["titulo"] = texto(a, "titulo");
        copiarTextos(*x, a, {"quien"});
        if (a.contains("minutos"))
            (*x)["minutos"] = minutosValidos(entero(a, "minutos", entero(*x, "minutos")));
        return {};
    }
    if (accion == "sumar_minutos") { // sin id, al que se está tratando
        json* x = texto(a, "id").empty() ? actual(d["temas"]) : pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e.empty() ? traducir("oficio", "No se está tratando ningún tema.") : e;
        (*x)["minutos"] = minutosValidos(entero(*x, "minutos") + entero(a, "minutos", 5));
        return {};
    }
    if (accion == "tratar") {
        json* x = pedirPorId(d["temas"], a, e);
        if (x != nullptr) tratar(d["temas"], *x, m.ahoraMs);
        return e;
    }
    if (accion == "siguiente") {
        for (auto& t : d["temas"])
            if (texto(t, "estado") == "pendiente") {
                tratar(d["temas"], t, m.ahoraMs);
                return {};
            }
        json* t = actual(d["temas"]);
        if (t == nullptr) return traducir("oficio", "No quedan temas.");
        cerrar(*t, m.ahoraMs);
        return {};
    }
    if (accion == "mover") {
        if (pedirPorId(d["temas"], a, e) != nullptr) mover(d["temas"], texto(a, "id"), entero(a, "lugares"));
        return e;
    }
    if (accion == "decision" || accion == "abierto") {
        const bool decision = accion == "decision";
        const char* lista = decision ? "decisiones" : "abiertos";
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty())
                return decision ? traducir("oficio", "Escribí qué se decidió.")
                                : traducir("oficio", "Escribí qué quedó sin resolver.");
            d[lista].push_back(anotacion(d, a, decision ? "d" : "s", lista, m));
            return {};
        }
        json* x = pedirPorId(d[lista], a, e);
        if (x == nullptr) return e;
        if (!texto(a, "texto").empty()) (*x)["texto"] = texto(a, "texto");
        return cambiarTema(d, *x, a);
    }
    if (accion == "tarea") {
        if (!fechaValida(texto(a, "vence"))) return traducir("oficio", "El día va así: 2026-10-25.");
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty()) return traducir("oficio", "Escribí qué hay que hacer.");
            json t = anotacion(d, a, "t", "tareas", m);
            t["quien"] = texto(a, "quien"), t["vence"] = texto(a, "vence");
            t["hecha"] = logico(a, "hecha"), t["desde"] = texto(d, "dia");
            d["tareas"].push_back(t);
            return {};
        }
        json* x = pedirPorId(d["tareas"], a, e);
        if (x == nullptr) return e;
        if (!texto(a, "texto").empty()) (*x)["texto"] = texto(a, "texto");
        copiarTextos(*x, a, {"quien", "vence"});
        if (a.contains("hecha")) (*x)["hecha"] = logico(a, "hecha");
        return cambiarTema(d, *x, a);
    }
    if (accion == "quitar") {
        for (const char* lista : {"temas", "decisiones", "tareas", "abiertos"})
            if (quitarPorId(d[lista], texto(a, "id"))) return {};
        pedirPorId(d["tareas"], a, e);
        return e;
    }
    if (accion == "nueva") { // cierra esta y empieza otra: se guarda y sigue lo pendiente
        json quedan = json::array(), temas = json::array();
        const auto sumarTema = [&temas](const json& x, const std::string& titulo) {
            temas.push_back({{"id", idNuevo(temas, "m")},
                             {"titulo", titulo},
                             {"quien", texto(x, "quien")},
                             {"minutos", entero(x, "minutos")},
                             {"estado", "pendiente"},
                             {"empezoMs", 0},
                             {"usadoSeg", 0}});
        };
        for (const auto& t : d["temas"])
            if (texto(t, "estado") == "pendiente")
                sumarTema(t, texto(t, "titulo")); // lo que no se llegó a tratar
        for (const auto& x : d["abiertos"])
            sumarTema(x, texto(x, "texto")); // lo que quedó sin resolver se vuelve a tratar
        for (auto t : d["tareas"])
            if (!logico(t, "hecha")) {
                t["tema"] = "",
                t["grabacionSeg"] = -1; // el tema y la grabación son de la reunión que se cierra
                quedan.push_back(t);
            }
        if (!d["decisiones"].empty() || !d["tareas"].empty() || !d["abiertos"].empty())
            d["reuniones"].push_back({{"titulo", d["titulo"]},
                                      {"dia", d["dia"]},
                                      {"decisiones", d["decisiones"]},
                                      {"tareas", d["tareas"]},
                                      {"abiertos", d["abiertos"]}});
        while (d["reuniones"].size() > 60)
            d["reuniones"].erase(d["reuniones"].begin());
        if (!texto(a, "titulo").empty()) d["titulo"] = texto(a, "titulo");
        d["dia"] = m.dia;
        d["temas"] = temas;
        d["decisiones"] = json::array(), d["abiertos"] = json::array();
        d["tareas"] = quedan;
        return {};
    }
    return noConozco(accion);
}

// --- La minuta -------------------------------------------------------------------------------

/// «2026-12-26» como se lee en el idioma del evento: 26/12.
std::string diaCorto(const std::string& f) {
    if (f.size() != 10 || !fechaValida(f)) return f;
    return llenar(traducirEvento("oficio", "%1/%2"),
                  {std::to_string(std::stoi(f.substr(8, 2))), std::to_string(std::stoi(f.substr(5, 2)))});
}

std::string enGrabacion(const json& x) {
    const std::int64_t s = x.contains("grabacionSeg") ? ms(x, "grabacionSeg") : -1;
    return s < 0 ? std::string() : " [" + llenar(traducirEvento("oficio", "grabación %1"), {mmss(s)}) + "]";
}

std::string plazo(const json& t) {
    return texto(t, "vence").empty()
               ? traducirEvento("oficio", "sin fecha")
               : llenar(traducirEvento("oficio", "para el %1"), {diaCorto(texto(t, "vence"))});
}

std::string encabezado(const json& d) {
    std::string s = texto(d, "titulo").empty() ? traducirEvento("oficio", "Reunión") : texto(d, "titulo");
    if (!texto(d, "dia").empty()) s += " (" + diaCorto(texto(d, "dia")) + ")";
    return s;
}

/// Las decisiones y lo que quedó sin resolver: igual en la minuta entera y en la de cada uno.
std::string loDeTodos(const json& d) {
    std::string s;
    if (!d["decisiones"].empty()) s += "\n\n" + traducirEvento("oficio", "Decidimos:");
    for (const auto& x : d["decisiones"])
        s += "\n- " + texto(x, "texto") +
             (texto(x, "temaTitulo").empty() ? "" : " (" + texto(x, "temaTitulo") + ")") + enGrabacion(x);
    if (!d["abiertos"].empty()) s += "\n\n" + traducirEvento("oficio", "Quedó sin resolver:");
    for (const auto& x : d["abiertos"])
        s += "\n- " + texto(x, "texto") + enGrabacion(x);
    return s;
}

/// Se manda por correo o se pega en un chat: texto solo.
std::string minuta(const json& d) {
    std::string s = encabezado(d);
    bool titulo = false;
    for (const auto& t : d["tareas"]) {
        if (!titulo) s += "\n\n" + traducirEvento("oficio", "Quién hace qué:"), titulo = true;
        s += "\n- " +
             (texto(t, "quien").empty() ? traducirEvento("oficio", "FALTA QUIÉN") : texto(t, "quien")) +
             ": " + texto(t, "texto") +
             (logico(t, "hecha") ? " (" + traducirEvento("oficio", "hecha") + ")" : ", " + plazo(t)) +
             enGrabacion(t);
    }
    return s + loDeTodos(d);
}

std::string minusculas(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/// Lo de cada persona con algo pendiente, con su mensaje: primero lo suyo, después lo de todos.
json porPersona(const json& d) {
    json l = json::array();
    for (const auto& t : d["tareas"]) {
        const std::string q = texto(t, "quien");
        if (q.empty() || logico(t, "hecha")) continue;
        auto it = std::find_if(l.begin(), l.end(),
                               [&](const json& x) { return minusculas(texto(x, "quien")) == minusculas(q); });
        if (it == l.end()) {
            l.push_back({{"quien", q},
                         {"tareas", 0},
                         {"texto", encabezado(d) + "\n\n" +
                                       llenar(traducirEvento("oficio", "%1, te quedó esto:"), {q})}});
            it = l.end() - 1;
        }
        (*it)["tareas"] = entero(*it, "tareas") + 1;
        (*it)["texto"] = texto(*it, "texto") + "\n- " + texto(t, "texto") + ", " + plazo(t);
    }
    for (auto& x : l)
        x["texto"] = texto(x, "texto") + loDeTodos(d);
    return l;
}

// --- El tablero que se ve en la escena (assets/graficos/tablero-reunion) -------------------------

/// «Hasta las 10:40», o que se pasó. Sin minutos, o sin saber el huso, nada.
std::string hastaCuando(const json& t, const Momento& m) {
    const std::int64_t minutos = entero(t, "minutos");
    if (minutos <= 0) return {};
    const std::int64_t fin = ms(t, "empezoMs") - ms(t, "usadoSeg") * 1000 + minutos * 60000;
    if (m.ahoraMs > fin) return traducirEvento("oficio", "Se pasó del tiempo");
    if (!m.medianoche) return {};
    const std::int64_t delDia = ((fin - m.medianoche(m.dia)) / 60000 % 1440 + 1440) % 1440;
    const std::string mm = std::to_string(delDia % 60);
    return llenar(traducirEvento("oficio", "Hasta las %1"),
                  {std::to_string(delDia / 60) + ":" + (mm.size() < 2 ? "0" : "") + mm});
}

/// Lo que va en cada forma del tablero, ya escrito en el idioma del evento.
json tablero(const json& d, const Momento& m) {
    const std::string mas = traducirEvento("oficio", "y %1 más");
    const auto lista = [&mas](const std::string& rotulo) {
        return json{{"rotulo", rotulo}, {"mas", mas}, {"filas", json::array()}};
    };
    const auto fila = [](const std::string& titulo, const std::string& detalle, const std::string& estado) {
        return json{{"titulo", titulo}, {"detalle", detalle}, {"estado", estado}};
    };
    json ahora = json::object(), temas = lista(traducirEvento("oficio", "Temas")),
         tareas = lista(traducirEvento("oficio", "Quién hace qué")),
         decisiones = lista(traducirEvento("oficio", "Se decidió"));
    std::string sigue;
    for (const auto& t : d["temas"]) {
        const std::string estado = texto(t, "estado");
        std::string detalle = texto(t, "quien");
        if (entero(t, "minutos") > 0)
            detalle += (detalle.empty() ? "" : ", ") +
                       llenar(traducirEvento("oficio", "%1 min"), {std::to_string(entero(t, "minutos"))});
        temas["filas"].push_back(fila(texto(t, "titulo"), detalle, estado));
        if (estado == "actual")
            ahora = {{"rotulo", traducirEvento("oficio", "Ahora")},
                     {"titulo", texto(t, "titulo")},
                     {"quien", texto(t, "quien")},
                     {"hasta", hastaCuando(t, m)},
                     {"sigue", ""}};
        else if (estado == "pendiente" && sigue.empty()) // el mismo que trata «siguiente»
            sigue = texto(t, "titulo");
    }
    if (!ahora.empty() && !sigue.empty())
        ahora["sigue"] = llenar(traducirEvento("oficio", "Sigue: %1"), {sigue});
    for (const auto& t : d["tareas"]) {
        const std::string quien =
            texto(t, "quien").empty() ? traducirEvento("oficio", "Falta quién") : texto(t, "quien");
        tareas["filas"].push_back(
            fila(texto(t, "texto"), quien + ", " + plazo(t), logico(t, "hecha") ? "hecho" : ""));
    }
    for (const auto& x : d["decisiones"])
        decisiones["filas"].push_back(fila(texto(x, "texto"), texto(x, "temaTitulo"), ""));
    return {{"ahora", ahora}, {"temas", temas}, {"tareas", tareas}, {"decisiones", decisiones}};
}

json vista(const json& d, const Momento& m) {
    json temas = json::array();
    for (const auto& t : d["temas"]) {
        const std::int64_t usado = ms(t, "usadoSeg"), empezo = ms(t, "empezoMs");
        const bool ahora = texto(t, "estado") == "actual";
        temas.push_back({{"id", texto(t, "id")},
                         {"titulo", texto(t, "titulo")},
                         {"quien", texto(t, "quien")},
                         {"minutos", entero(t, "minutos")},
                         {"estado", texto(t, "estado")},
                         // Si se retomó, corrido para atrás lo que ya había usado: empezoMs + minutos es
                         // cuando se termina.
                         {"empezoMs", ahora ? empezo - usado * 1000 : 0},
                         {"usadoSeg", usado}});
    }
    const auto publicas = [&d](const char* lista) {
        json l = json::array();
        for (const auto& x : d[lista])
            l.push_back({{"id", texto(x, "id")},
                         {"texto", texto(x, "texto")},
                         {"tema", texto(x, "tema")},
                         {"temaTitulo", texto(x, "temaTitulo")},
                         {"creadoMs", ms(x, "creadoMs")}});
        return l;
    };
    json tareas = publicas("tareas"), vencidas = json::array(), deAntes = json::array(),
         incompletas = json::array();
    int pendientes = 0;
    for (std::size_t i = 0; i < tareas.size(); ++i) {
        const json& t = d["tareas"][i];
        const std::string vence = texto(t, "vence");
        tareas[i]["quien"] = texto(t, "quien"), tareas[i]["vence"] = vence,
        tareas[i]["hecha"] = logico(t, "hecha");
        if (logico(t, "hecha")) continue;
        ++pendientes;
        if (!vence.empty() && vence < m.dia) vencidas.push_back(t["id"]);
        if (vence.empty() || texto(t, "quien").empty()) incompletas.push_back(t["id"]);
        if (texto(t, "desde") != texto(d, "dia")) deAntes.push_back(t["id"]);
    }
    return {{"temas", temas},
            {"decisiones", publicas("decisiones")},
            {"tareas", tareas},
            {"abiertos", publicas("abiertos")},
            {"privado",
             {{"titulo", d["titulo"]},
              {"dia", d["dia"]},
              {"hoy", m.dia},
              {"pendientes", pendientes},
              {"vencidas", vencidas},
              {"incompletas", incompletas},
              {"deAntes", deAntes},
              {"anteriores", d["reuniones"].size()},
              {"porPersona", porPersona(d)},
              {"minuta", minuta(d)},
              {"tablero", tablero(d, m)}}}};
}

/// El tablero se pone al día solo en cada escena que lo tenga. Qué muestra, dónde y con qué tema es de cada uno.
json rotulos(const json& v) {
    return json::array({{{"grafico", "tablero-reunion"}, {"valores", v["privado"]["tablero"]}}});
}

json acciones() {
    return {
        {"reunion", "titulo, dia"},
        {"temas", "texto: uno por línea, «Tema - 10 min - quién lo lleva»; sumar: true para no reemplazar"},
        {"tema", "id, titulo, quien, minutos"},
        {"sumar_minutos", "minutos (5 si no va), id (el que se trata ahora si no va)"},
        {"tratar", "id: el tema que se trata ahora"},
        {"siguiente", "pasa al tema que sigue; en el último, lo cierra"},
        {"mover", "id, lugares (negativo: para arriba)"},
        {"decision", "id (para cambiarla), texto, tema (id; si no va, el que se trata ahora)"},
        {"tarea", "id (para cambiarla), texto, quien, vence (AAAA-MM-DD), hecha, tema"},
        {"abierto", "id (para cambiarlo), texto, tema: algo que quedó sin resolver"},
        {"quitar", "id"},
        {"nueva", "titulo: guarda esta reunión y empieza otra con lo que quedó sin hacer y sin resolver"}};
}

json archivo(const json& d, const std::string& cual, const Momento&) {
    if (cual != "minuta" || (d["decisiones"].empty() && d["tareas"].empty() && d["abiertos"].empty()))
        return nullptr;
    const std::string dia = texto(d, "dia");
    return {{"nombre", traducir("oficio", "minuta") + (dia.empty() ? "" : "-" + dia) + ".txt"},
            {"texto", minuta(d) + "\n"}};
}
} // namespace
Oficio acuerdos() { return {"acuerdos", vacio, aplicar, vista, rotulos, acciones, "", archivo}; }
} // namespace ba::app::oficio
