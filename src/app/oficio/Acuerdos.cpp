// src/app/oficio/Acuerdos.cpp — los temas de la reunión con su tiempo, lo que se decidió, quién hace qué
// para cuándo y lo que quedó sin resolver. Con eso se arma la minuta, entera o para cada persona.
// Al empezar otra reunión en el mismo proyecto, lo que quedó sin hacer pasa solo y lo que quedó sin
// resolver vuelve como tema.
// Lo marcado «solo para nosotros» (`reservado`) no sale de la ventana: ni la página, ni la minuta que se manda,
// ni el mensaje de cada uno, ni el tablero de la imagen lo llevan.
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <regex>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

json vacio() {
    return {{"titulo", ""},
            {"dia", ""},    // el día de la reunión, como se ve en «Invitar»; "" si no se cargó
            {"empezo", ""}, // el día en que se empezó a anotar o a tratar los temas
            {"numero", 1},  // cuántas van en este proyecto: dos reuniones nunca comparten minuta
            {"temas", json::array()},
            {"decisiones", json::array()},
            {"tareas", json::array()},
            {"abiertos", json::array()},
            {"notas", json::array()},
            {"presentes", json::array()},
            {"quitado", json::object()},
            {"tablero", json::object()},
            {"entrada", ""},
            {"cita", ""},
            {"anterioresEnPagina", false},
            {"reuniones", json::array()}};
}

/// Cuántas reuniones cerradas se guardan; la más vieja se va cuando llega otra.
constexpr std::size_t kGuardadas = 60;

/// Las listas de lo que se anota: de cualquiera se puede quitar una línea y devolverla.
constexpr const char* kListas[] = {"temas", "decisiones", "tareas", "abiertos", "notas"};

/// «2026-12-01» bien escrita, o vacía.
bool fechaValida(const std::string& f) {
    if (f.empty()) return true;
    if (f.size() != 10 || f[4] != '-' || f[7] != '-') return false;
    for (std::size_t i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (f[i] < '0' || f[i] > '9')) return false;
    const std::chrono::year_month_day f2{std::chrono::year(std::stoi(f.substr(0, 4))),
                                         std::chrono::month(static_cast<unsigned>(std::stoi(f.substr(5, 2)))),
                                         std::chrono::day(static_cast<unsigned>(std::stoi(f.substr(8, 2))))};
    return f2.ok(); // el 31 de febrero no
}

/// El día que lleva la minuta: el cargado para la reunión o, si no hay, el día en que se empezó.
std::string diaDe(const json& d) { return texto(d, "dia").empty() ? texto(d, "empezo") : texto(d, "dia"); }

bool reservado(const json& x) { return logico(x, "reservado"); }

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

/// Falta tratarlo, o se dejó a la mitad para pasar a otro.
bool pendiente(const json& t) { return texto(t, "estado") == "pendiente" || texto(t, "estado") == "a_medias"; }

void cerrar(json& t, std::int64_t ahoraMs, const char* estado = "hecho") {
    t["estado"] = estado;
    t["cerroMs"] = ahoraMs;
    t["usadoSeg"] = ms(t, "usadoSeg") + std::max<std::int64_t>(0, ahoraMs - ms(t, "empezoMs")) / 1000;
}

/// Pasa a tratar `x`; el que estaba queda como diga `comoQueda`. Un tema que se retoma sigue con el tiempo que ya usó.
void tratar(json& temas, json& x, std::int64_t ahoraMs, const char* comoQueda = "hecho") {
    if (texto(x, "estado") == "actual") return;
    if (json* antes = actual(temas)) cerrar(*antes, ahoraMs, comoQueda);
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

/// Si se anotó algo que valga una minuta.
bool hayMinuta(const json& d) {
    return !d["decisiones"].empty() || !d["tareas"].empty() || !d["abiertos"].empty() || !d["notas"].empty();
}

/// Si pasó algo que valga guardar la reunión: se anotó algo, se trató un tema o se anotó quiénes estuvieron.
bool huboReunion(const json& d) {
    return hayMinuta(d) || !d["presentes"].empty() ||
           std::any_of(d["temas"].begin(), d["temas"].end(), [](const json& t) { return texto(t, "estado") != "pendiente"; });
}

// --- Cómo se ve el tablero: se guarda con la reunión, así al abrirla mañana está igual -----------------
struct Opcion {
    const char* clave;
    std::vector<std::string> valores; ///< el primero, el de fábrica
};
const std::vector<Opcion>& opcionesDelTablero() {
    static const std::vector<Opcion> o = {{"muestra", {"nada", "ahora", "temas", "tareas", "decisiones"}},
                                          {"lugar", {"derecha", "izquierda", "completo"}},
                                          {"letra", {"normal", "chica", "grande", "telefono"}},
                                          {"renglones", {"6", "4", "10"}},
                                          {"tema", {"coral", "bosque", "ciruela", "noche"}},
                                          {"sigue", {"si", "no"}}};
    return o;
}

std::string minusculas(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string cambiarTablero(json& d, const json& a) {
    json& t = d["tablero"];
    for (const Opcion& o : opcionesDelTablero()) {
        if (!a.contains(o.clave)) continue;
        const std::string v = minusculas(texto(a, o.clave));
        if (std::find(o.valores.begin(), o.valores.end(), v) == o.valores.end()) {
            std::string hay;
            for (const std::string& x : o.valores)
                hay += (hay.empty() ? "" : ", ") + x;
            return llenar(traducir("oficio", "«%1» del tablero puede ser: %2."), {o.clave, hay});
        }
        t[o.clave] = v;
        if (std::string(o.clave) == "muestra") t["tanda"] = 0; // otra lista empieza por el principio
    }
    if (a.contains("tanda")) t["tanda"] = std::clamp(entero(a, "tanda"), 0, 999);
    return {};
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    // Preparar no es empezar: los temas se cargan días antes. Lo demás sí (tratar, anotar, quién estuvo).
    static const std::vector<std::string> deAntes = {"reunion", "tablero", "entrada", "temas", "tema", "mover",
                                                     "sumar_minutos", "quitar", "devolver", "nueva"};
    if (texto(d, "empezo").empty() && std::find(deAntes.begin(), deAntes.end(), accion) == deAntes.end())
        d["empezo"] = m.dia;
    if (accion == "reunion") {
        if (!fechaValida(texto(a, "dia"))) return traducir("oficio", "El día va así: 2026-10-25.");
        copiarTextos(d, a, {"titulo", "dia"});
        if (a.contains("anterioresEnPagina")) d["anterioresEnPagina"] = logico(a, "anterioresEnPagina");
        return {};
    }
    if (accion == "tablero") return cambiarTablero(d, a);
    if (accion == "entrada") { // lo llena la ventana con el enlace de la invitación
        copiarTextos(d, a, {"entrada", "cita"});
        return {};
    }
    if (accion == "presentes") {
        json n = logico(a, "sumar") ? d["presentes"] : json::array();
        for (const std::string& l : lineas(texto(a, "nombres"))) {
            const std::string q = minusculas(l);
            if (std::none_of(n.begin(), n.end(), [&q](const json& x) { return minusculas(x.get<std::string>()) == q; }))
                n.push_back(l);
        }
        d["presentes"] = n;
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
        // Saltar a otro deja el de ahora a medias; volver al que quedó a medias da por terminado el del medio.
        if (x != nullptr)
            tratar(d["temas"], *x, m.ahoraMs, texto(*x, "estado") == "a_medias" ? "hecho" : "a_medias");
        return e;
    }
    if (accion == "anterior") { // un toque de más: se vuelve al que se cerró último
        json* x = nullptr;
        for (auto& t : d["temas"])
            if (texto(t, "estado") == "hecho" && (x == nullptr || ms(t, "cerroMs") >= ms(*x, "cerroMs"))) x = &t;
        if (x == nullptr) return traducir("oficio", "No hay un tema anterior.");
        const json* ahora = actual(d["temas"]);
        const bool recien = ahora != nullptr && ms(*ahora, "usadoSeg") == 0 && m.ahoraMs - ms(*ahora, "empezoMs") < 60000;
        tratar(d["temas"], *x, m.ahoraMs, recien ? "pendiente" : "a_medias");
        return {};
    }
    if (accion == "siguiente") {
        for (auto& t : d["temas"])
            if (pendiente(t)) {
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
    if (accion == "decision" || accion == "abierto" || accion == "nota") {
        const bool decision = accion == "decision", nota = accion == "nota";
        const char* lista = decision ? "decisiones" : nota ? "notas" : "abiertos";
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty())
                return decision ? traducir("oficio", "Escribí qué se decidió.")
                       : nota   ? traducir("oficio", "Escribí la nota.")
                                : traducir("oficio", "Escribí qué quedó sin resolver.");
            json x = anotacion(d, a, decision ? "d" : nota ? "n" : "s", lista, m);
            if (accion == "abierto") x["quien"] = texto(a, "quien"); // quién lo trae la próxima vez
            x["reservado"] = logico(a, "reservado");
            d[lista].push_back(x);
            return {};
        }
        json* x = pedirPorId(d[lista], a, e);
        if (x == nullptr) return e;
        if (!texto(a, "texto").empty()) (*x)["texto"] = texto(a, "texto");
        if (accion == "abierto") copiarTextos(*x, a, {"quien"});
        if (a.contains("reservado")) (*x)["reservado"] = logico(a, "reservado");
        return cambiarTema(d, *x, a);
    }
    if (accion == "tarea") {
        if (!fechaValida(texto(a, "vence"))) return traducir("oficio", "El día va así: 2026-10-25.");
        if (texto(a, "id").empty()) {
            if (texto(a, "texto").empty()) return traducir("oficio", "Escribí qué hay que hacer.");
            json t = anotacion(d, a, "t", "tareas", m);
            t["quien"] = texto(a, "quien"), t["vence"] = texto(a, "vence");
            t["hecha"] = logico(a, "hecha"), t["desde"] = diaDe(d).empty() ? m.dia : diaDe(d);
            t["deReunion"] = entero(d, "numero", 1), t["reservado"] = logico(a, "reservado");
            d["tareas"].push_back(t);
            return {};
        }
        json* x = pedirPorId(d["tareas"], a, e);
        if (x == nullptr) return e;
        if (!texto(a, "texto").empty()) (*x)["texto"] = texto(a, "texto");
        copiarTextos(*x, a, {"quien", "vence"});
        if (a.contains("hecha")) (*x)["hecha"] = logico(a, "hecha");
        if (a.contains("reservado")) (*x)["reservado"] = logico(a, "reservado");
        return cambiarTema(d, *x, a);
    }
    if (accion == "quitar") {
        for (const char* lista : kListas) {
            const json* x = porId(d[lista], texto(a, "id"));
            if (x == nullptr) continue;
            const json linea = *x;
            const auto donde = std::find(d[lista].begin(), d[lista].end(), linea) - d[lista].begin();
            quitarPorId(d[lista], texto(a, "id"));
            d["quitado"] = {{"lista", lista}, {"lugar", donde}, {"linea", linea}};
            return {};
        }
        pedirPorId(d["tareas"], a, e);
        return e;
    }
    if (accion == "devolver") { // la última línea quitada, aunque después haya cambiado otra cosa
        const std::string lista = texto(d["quitado"], "lista");
        if (std::find(std::begin(kListas), std::end(kListas), lista) == std::end(kListas))
            return traducir("oficio", "No hay nada para devolver.");
        json linea = d["quitado"]["linea"];
        json& l = d[lista];
        if (porId(l, texto(linea, "id")) != nullptr) linea["id"] = idNuevo(l, texto(linea, "id").substr(0, 1));
        if (texto(linea, "estado") == "actual") cerrar(linea, ms(linea, "empezoMs"), "a_medias");
        const std::size_t lugar = std::min<std::size_t>(static_cast<std::size_t>(entero(d["quitado"], "lugar")), l.size());
        l.insert(l.begin() + static_cast<std::ptrdiff_t>(lugar), linea);
        d["quitado"] = json::object();
        return {};
    }
    if (accion == "nueva") { // cierra esta y empieza otra: se guarda y sigue lo pendiente
        // Cerrar corta la grabación: eso lo decide la persona, en «La minuta», no el asistente ni un teléfono.
        if (m.deAfuera && m.grabaDesdeMs > 0)
            return traducir("oficio", "Se está grabando: la próxima la prepara la persona, en «La minuta», así decide cortar.");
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
        // Lo que no se llegó a tratar, y el que se estaba tratando cuando se acabó el tiempo.
        for (const auto& t : d["temas"])
            if (pendiente(t) || texto(t, "estado") == "actual") sumarTema(t, texto(t, "titulo"));
        // Lo que quedó sin resolver se vuelve a tratar. Lo reservado no puede ser un tema, que sale en la página:
        // sigue como algo sin resolver, reservado.
        json siguenAbiertos = json::array();
        for (const auto& x : d["abiertos"])
            if (reservado(x)) {
                json y = x;
                y["tema"] = "", y["temaTitulo"] = "", y["grabacionSeg"] = -1;
                siguenAbiertos.push_back(y);
            } else {
                sumarTema(x, texto(x, "texto"));
            }
        for (auto t : d["tareas"])
            if (!logico(t, "hecha")) {
                t["tema"] = "",
                t["grabacionSeg"] = -1; // el tema y la grabación son de la reunión que se cierra
                quedan.push_back(t);
            }
        if (huboReunion(d)) {
            json hecha = json::object();
            for (const char* clave : {"titulo", "temas", "decisiones", "tareas", "abiertos", "notas", "presentes"})
                hecha[clave] = d[clave];
            hecha["dia"] = diaDe(d).empty() ? m.dia : diaDe(d);
            hecha["numero"] = entero(d, "numero", 1);
            d["reuniones"].push_back(hecha);
        }
        while (d["reuniones"].size() > kGuardadas)
            d["reuniones"].erase(d["reuniones"].begin());
        if (!texto(a, "titulo").empty()) d["titulo"] = texto(a, "titulo");
        // El día de la próxima lo carga la ventana (o la persona): no puede quedar el de la que se cerró.
        d["dia"] = "", d["empezo"] = "";
        d["numero"] = entero(d, "numero", 1) + 1;
        d["temas"] = temas;
        d["decisiones"] = json::array(), d["abiertos"] = siguenAbiertos;
        d["notas"] = json::array(), d["presentes"] = json::array();
        d["tareas"] = quedan, d["quitado"] = json::object();
        d["cita"] = "";
        // Lo que se repasó en la anterior no puede quedar a la vista del que entra a la que viene.
        if (const std::string v = texto(d["tablero"], "muestra"); v == "tareas" || v == "decisiones")
            d["tablero"]["muestra"] = "ahora";
        d["tablero"]["tanda"] = 0;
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
    if (!diaDe(d).empty()) s += " (" + diaCorto(diaDe(d)) + ")";
    return s;
}

/// «Estuvieron: Ana, Luis» y «Se trató: Presupuesto, Obra», cada uno en su renglón.
std::string quienesYQue(const json& d) {
    const auto juntar = [](const std::vector<std::string>& l) {
        std::string s;
        for (const std::string& x : l)
            s += (s.empty() ? "" : ", ") + x;
        return s;
    };
    std::vector<std::string> gente, temas;
    for (const auto& x : d["presentes"])
        if (x.is_string()) gente.push_back(x.get<std::string>());
    for (const auto& t : d["temas"])
        if (texto(t, "estado") != "pendiente") temas.push_back(texto(t, "titulo"));
    std::string s;
    if (!gente.empty()) s += "\n" + llenar(traducirEvento("oficio", "Estuvieron: %1"), {juntar(gente)});
    if (!temas.empty()) s += "\n" + llenar(traducirEvento("oficio", "Se trató: %1"), {juntar(temas)});
    return s;
}

/// Lo que se manda (`reservados` false) o solo lo marcado «solo para nosotros» (true).
json soloLas(const json& lista, bool reservados) {
    json l = json::array();
    for (const auto& x : lista)
        if (reservado(x) == reservados) l.push_back(x);
    return l;
}

/// Las decisiones, lo que quedó sin resolver y las notas: igual en la minuta entera y en la de cada uno.
/// `reservados`: solo lo que no se manda.
std::string loDeTodos(const json& d, bool reservados = false) {
    std::string s;
    const json decisiones = soloLas(d["decisiones"], reservados), abiertos = soloLas(d["abiertos"], reservados),
               notas = soloLas(d["notas"], reservados);
    if (!decisiones.empty()) s += "\n\n" + traducirEvento("oficio", "Decidimos:");
    for (const auto& x : decisiones)
        s += "\n- " + texto(x, "texto") +
             (texto(x, "temaTitulo").empty() ? "" : " (" + texto(x, "temaTitulo") + ")") + enGrabacion(x);
    if (!abiertos.empty()) s += "\n\n" + traducirEvento("oficio", "Quedó sin resolver:");
    for (const auto& x : abiertos)
        s += "\n- " + texto(x, "texto") +
             (texto(x, "quien").empty() ? "" : " (" + llenar(traducirEvento("oficio", "lo trae %1"), {texto(x, "quien")}) + ")") +
             enGrabacion(x);
    if (!notas.empty()) s += "\n\n" + traducirEvento("oficio", "Notas:");
    for (const auto& x : notas)
        s += "\n- " + texto(x, "texto") + enGrabacion(x);
    return s;
}

/// Se manda por correo o se pega en un chat: texto solo. Sin lo reservado, que va aparte (`reservadoDe`).
std::string minuta(const json& d) {
    std::string s = encabezado(d) + quienesYQue(d);
    bool titulo = false;
    for (const auto& t : soloLas(d["tareas"], false)) {
        if (!titulo) s += "\n\n" + traducirEvento("oficio", "Quién hace qué:"), titulo = true;
        s += "\n- " +
             (texto(t, "quien").empty() ? traducirEvento("oficio", "FALTA QUIÉN") : texto(t, "quien")) +
             ": " + texto(t, "texto") +
             (logico(t, "hecha") ? " (" + traducirEvento("oficio", "hecha") + ")" : ", " + plazo(t)) +
             enGrabacion(t);
    }
    return s + loDeTodos(d);
}

/// Lo marcado «solo para nosotros», para leerlo en la ventana: no va en la minuta, ni en la página. "" si no hay.
std::string reservadoDe(const json& d) {
    std::string s;
    for (const auto& t : soloLas(d["tareas"], true))
        s += "\n- " + (texto(t, "quien").empty() ? traducirEvento("oficio", "FALTA QUIÉN") : texto(t, "quien")) + ": " +
             texto(t, "texto") + (logico(t, "hecha") ? " (" + traducirEvento("oficio", "hecha") + ")" : ", " + plazo(t));
    s += loDeTodos(d, true);
    if (s.empty()) return s;
    return traducirEvento("oficio", "Solo para nosotros (no va en la minuta ni en la página):") + s;
}

/// Lo de cada persona con algo pendiente, con su mensaje: primero lo suyo, después lo de todos.
json porPersona(const json& d) {
    json l = json::array();
    for (const auto& t : d["tareas"]) {
        const std::string q = texto(t, "quien");
        if (q.empty() || logico(t, "hecha") || reservado(t)) continue;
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

/// Una reunión guardada, con las listas que no tenía cuando se guardó.
json completas(json r) {
    if (!r.is_object()) r = json::object();
    for (const char* clave : {"temas", "decisiones", "tareas", "abiertos", "notas", "presentes"})
        if (!r.contains(clave) || !r[clave].is_array()) r[clave] = json::array();
    for (const char* clave : {"titulo", "dia", "empezo"})
        r[clave] = texto(r, clave);
    return r;
}

// --- El tablero que se ve en la escena (assets/graficos/tablero-reunion) -------------------------

/// El huso de quien organiza, «UTC-3»: el que mira desde otro país necesita saber de dónde es la hora.
std::string huso(const Momento& m) {
    if (!m.medianoche || m.dia.size() != 10 || !fechaValida(m.dia)) return {};
    const std::chrono::sys_days civil = std::chrono::year(std::stoi(m.dia.substr(0, 4))) /
                                        std::stoi(m.dia.substr(5, 2)) / std::stoi(m.dia.substr(8, 2));
    const std::int64_t dias = civil.time_since_epoch().count();
    const std::int64_t min = (dias * 86400000 - m.medianoche(m.dia)) / 60000;
    const std::int64_t h = std::abs(min) / 60, r = std::abs(min) % 60;
    if (h > 14) return {}; // no es un huso
    return std::string("UTC") + (min < 0 ? "-" : "+") + std::to_string(h) + (r > 0 ? ":" + std::to_string(r) : "");
}

/// «Hasta las 10:40 (UTC-3)», o que se pasó. Sin minutos, o sin saber el huso, nada.
std::string hastaCuando(const json& t, const Momento& m) {
    const std::int64_t minutos = entero(t, "minutos");
    if (minutos <= 0) return {};
    const std::int64_t fin = ms(t, "empezoMs") - ms(t, "usadoSeg") * 1000 + minutos * 60000;
    if (m.ahoraMs > fin) return traducirEvento("oficio", "Se pasó del tiempo");
    if (!m.medianoche) return {};
    const std::int64_t delDia = ((fin - m.medianoche(m.dia)) / 60000 % 1440 + 1440) % 1440;
    const std::string mm = std::to_string(delDia % 60);
    const std::string zona = huso(m);
    return llenar(traducirEvento("oficio", "Hasta las %1"),
                  {std::to_string(delDia / 60) + ":" + (mm.size() < 2 ? "0" : "") + mm +
                   (zona.empty() ? "" : " (" + zona + ")")});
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
        else if (pendiente(t) && sigue.empty()) // el mismo que trata «siguiente»
            sigue = texto(t, "titulo");
    }
    if (!ahora.empty() && !sigue.empty())
        ahora["sigue"] = llenar(traducirEvento("oficio", "Sigue: %1"), {sigue});
    for (const auto& t : d["tareas"]) {
        if (logico(t, "hecha") || reservado(t)) continue; // en el repaso importa lo que falta; lo reservado no sale
        const std::string quien =
            texto(t, "quien").empty() ? traducirEvento("oficio", "Falta quién") : texto(t, "quien");
        const bool vencida = !texto(t, "vence").empty() && texto(t, "vence") < m.dia;
        // La fecha adelante: si el nombre es largo, lo que se corta es el nombre.
        const std::string cuando =
            vencida ? llenar(traducirEvento("oficio", "venció el %1"), {diaCorto(texto(t, "vence"))}) : plazo(t);
        tareas["filas"].push_back(fila(texto(t, "texto"), cuando + ", " + quien, vencida ? "vencida" : ""));
    }
    for (const auto& x : soloLas(d["decisiones"], false))
        decisiones["filas"].push_back(fila(texto(x, "texto"), texto(x, "temaTitulo"), ""));
    json r = {{"ahora", ahora}, {"temas", temas}, {"tareas", tareas}, {"decisiones", decisiones}};
    for (const Opcion& o : opcionesDelTablero()) {
        const std::string v = texto(d["tablero"], o.clave);
        r[o.clave] = v.empty() ? o.valores.front() : v;
    }
    r["tanda"] = entero(d["tablero"], "tanda");
    return r;
}

/// Las reuniones ya cerradas, todas las guardadas, la última primero, con su minuta escrita y lo reservado aparte.
json anteriores(const json& d) {
    json l = json::array();
    for (auto it = d["reuniones"].rbegin(); it != d["reuniones"].rend(); ++it) {
        const json r = completas(*it);
        l.push_back({{"titulo", r["titulo"]}, {"dia", r["dia"]}, {"minuta", minuta(r)}, {"reservado", reservadoDe(r)}});
    }
    return l;
}

/// Lo mismo para la página, si se eligió mostrarlas: sin la minuta, que lleva los minutos de la grabación.
json anterioresPublicas(const json& d) {
    json l = json::array();
    if (!logico(d, "anterioresEnPagina")) return l;
    const auto textos = [](const json& lista) {
        json t = json::array();
        for (const auto& x : soloLas(lista, false))
            t.push_back(texto(x, "texto"));
        return t;
    };
    for (auto it = d["reuniones"].rbegin(); it != d["reuniones"].rend() && l.size() < 6; ++it) {
        const json r = completas(*it);
        l.push_back({{"titulo", r["titulo"]},
                     {"dia", r["dia"]},
                     {"decisiones", textos(r["decisiones"])},
                     {"abiertos", textos(r["abiertos"])}});
    }
    return l;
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
    // Cada lista entera, con `reservado`. Lo de afuera (la página) recibe solo lo que no lo es: no alcanza con
    // no dibujarlo.
    const auto completa = [&d](const char* lista) {
        json l = json::array();
        for (const auto& x : d[lista]) {
            json y = {{"id", texto(x, "id")},
                      {"texto", texto(x, "texto")},
                      {"tema", texto(x, "tema")},
                      {"temaTitulo", texto(x, "temaTitulo")},
                      {"creadoMs", ms(x, "creadoMs")},
                      {"reservado", reservado(x)}};
            if (std::string(lista) == "abiertos") y["quien"] = texto(x, "quien");
            if (std::string(lista) == "tareas")
                y["quien"] = texto(x, "quien"), y["vence"] = texto(x, "vence"), y["hecha"] = logico(x, "hecha");
            l.push_back(y);
        }
        return l;
    };
    const auto publicas = [](json l) {
        json p = soloLas(l, false);
        for (auto& x : p)
            x.erase("reservado");
        return p;
    };
    const json decisiones = completa("decisiones"), tareas = completa("tareas"), abiertos = completa("abiertos"),
               notas = completa("notas");
    json vencidas = json::array(), deAntes = json::array(), incompletas = json::array();
    int pendientes = 0;
    for (const json& t : d["tareas"]) {
        const std::string vence = texto(t, "vence");
        if (logico(t, "hecha")) continue;
        ++pendientes;
        if (!vence.empty() && vence < m.dia) vencidas.push_back(t["id"]);
        if (vence.empty() || texto(t, "quien").empty()) incompletas.push_back(t["id"]);
        // De una reunión anterior: las viejas no tenían el número, solo el día.
        if (t.contains("deReunion") ? entero(t, "deReunion") != entero(d, "numero", 1) : texto(t, "desde") != diaDe(d))
            deAntes.push_back(t["id"]);
    }
    return {{"temas", temas},
            {"decisiones", publicas(decisiones)},
            {"tareas", publicas(tareas)},
            {"abiertos", publicas(abiertos)},
            {"notas", publicas(notas)},
            {"entrada", texto(d, "entrada")},
            {"anteriores", anterioresPublicas(d)},
            {"privado",
             {{"titulo", d["titulo"]},
              {"dia", d["dia"]},
              {"diaMinuta", diaDe(d)},
              {"numero", entero(d, "numero", 1)},
              {"decisiones", decisiones},
              {"tareas", tareas},
              {"abiertos", abiertos},
              {"notas", notas},
              {"reservado", reservadoDe(d)},
              {"guardadas", kGuardadas},
              {"hoy", m.dia},
              {"pendientes", pendientes},
              {"vencidas", vencidas},
              {"incompletas", incompletas},
              {"deAntes", deAntes},
              {"anteriores", d["reuniones"].size()},
              {"reuniones", anteriores(d)},
              {"anterioresEnPagina", logico(d, "anterioresEnPagina")},
              {"presentes", d["presentes"]},
              {"quitado", d["quitado"].contains("linea")
                              ? json{{"id", texto(d["quitado"]["linea"], "id")},
                                     {"texto", d["quitado"]["linea"].contains("texto")
                                                   ? texto(d["quitado"]["linea"], "texto")
                                                   : texto(d["quitado"]["linea"], "titulo")}}
                              : json(nullptr)},
              {"porPersona", porPersona(d)},
              {"minuta", minuta(d)},
              {"tablero", tablero(d, m)}}}};
}

/// El tablero se pone al día solo en cada escena que lo tenga: los datos y lo que se eligió mostrar.
json rotulos(const json& v) {
    return json::array({{{"grafico", "tablero-reunion"}, {"valores", v["privado"]["tablero"]}}});
}

json acciones() {
    return {
        {"reunion", "titulo, dia (AAAA-MM-DD o vacío), anterioresEnPagina (true: la página muestra lo que se decidió en "
                    "las anteriores)"},
        {"temas", "texto: uno por línea, «Tema - 10 min - quién lo lleva»; sumar: true para no reemplazar"},
        {"tema", "id, titulo, quien, minutos"},
        {"sumar_minutos", "minutos (5 si no va), id (el que se trata ahora si no va)"},
        {"tratar", "id: el tema que se trata ahora"},
        {"anterior", "vuelve al último tema que se cerró"},
        {"siguiente", "pasa al tema que sigue; en el último, lo cierra"},
        {"mover", "id, lugares (negativo: para arriba)"},
        {"decision", "id (para cambiarla), texto, tema (id; si no va, el que se trata ahora), "
                     "reservado (true: solo para los de la reunión; no sale en la página, la minuta ni el tablero)"},
        {"tarea", "id (para cambiarla), texto, quien, vence (AAAA-MM-DD), hecha, tema, reservado"},
        {"abierto", "id (para cambiarlo), texto, quien (el que lo trae la próxima vez), tema, reservado: algo que quedó sin resolver"},
        {"nota", "id (para cambiarla), texto, tema, reservado: algo para dejar escrito que no es tarea ni decisión"},
        {"presentes", "nombres: uno por línea; sumar: true para no reemplazar"},
        {"tablero", "muestra (nada, ahora, temas, tareas, decisiones), lugar (derecha, izquierda, completo), "
                    "letra (chica, normal, grande, telefono), renglones (4, 6, 10), "
                    "tema (coral, bosque, ciruela, noche), sigue (si: el tema de la ventana; no), "
                    "tanda (0, 1, 2…: las que siguen cuando no entran todas)"},
        {"quitar", "id"},
        {"devolver", "la última línea quitada"},
        {"nueva", "titulo: guarda esta reunión y empieza otra con lo que quedó sin hacer y sin resolver"}};
}

json archivo(const json& d, const std::string& cual, const Momento& m) {
    // La cita la escribe la ventana, que es la que sabe el enlace y el huso.
    if (cual == "cita" && !texto(d, "cita").empty())
        return {{"nombre", traducir("oficio", "reunion") + ".ics"}, {"texto", texto(d, "cita") + "\r\n"}};
    if (cual != "minuta" || !hayMinuta(d)) return nullptr;
    // El número de la reunión va siempre: la de hoy y la de la semana que viene, o dos el mismo día, no se pisan.
    const std::string dia = diaDe(d).empty() ? m.dia : diaDe(d);
    return {{"nombre", traducir("oficio", "minuta") + (dia.empty() ? "" : "-" + dia) + "-" +
                           std::to_string(entero(d, "numero", 1)) + ".txt"},
            {"texto", minuta(d) + "\n"}};
}
} // namespace
Oficio acuerdos() { return {"acuerdos", vacio, aplicar, vista, rotulos, acciones, "", archivo}; }
} // namespace ba::app::oficio
