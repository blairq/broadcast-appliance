// ============================================================================
// src/app/oficio/Agenda.cpp — ver Agenda.hpp
// ============================================================================
#include "oficio/Agenda.hpp"
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace ba::oficio::agenda {

namespace {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

constexpr int64_t kMinuto = 60 * 1000;
constexpr int64_t kDia = 24 * 60 * kMinuto;
constexpr int kMaxMinutos = 24 * 60;
constexpr std::size_t kMaxAviso = 120; ///< en bytes: se lee de lejos y de un vistazo

std::string texto(const json& j, const char* clave) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
int64_t numero(const json& j, const char* clave, int64_t sino = 0) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_number() ? it->get<int64_t>() : sino;
}
bool cierto(const json& j, const char* clave) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}
json error(const std::string& e) { return {{"ok", false}, {"error", e}}; }

/// Una hora en minutos, o -1: «09:30», «9.30», «9h30», «09:30:00» (como la copia una planilla), «9:30 AM»
/// o «2:30 p. m.».
int minutosDe(const std::string& hora) {
    std::size_t i = 0;
    const auto cifras = [&](int maximo, int* sale) {
        int n = 0;
        *sale = 0;
        while (i < hora.size() && n < maximo && hora[i] >= '0' && hora[i] <= '9') *sale = *sale * 10 + (hora[i++] - '0'), ++n;
        return n;
    };
    while (i < hora.size() && hora[i] == ' ') ++i;
    int h = 0, m = 0, s = 0;
    if (cifras(2, &h) == 0 || i >= hora.size() || (hora[i] != ':' && hora[i] != '.' && hora[i] != 'h' && hora[i] != 'H')) return -1;
    ++i;
    if (cifras(2, &m) != 2) return -1;
    if (i < hora.size() && hora[i] == ':' && (++i, cifras(2, &s) != 2)) return -1;
    std::string resto;
    for (; i < hora.size(); ++i)
        if (hora[i] != ' ' && hora[i] != '.') resto += static_cast<char>(hora[i] >= 'A' && hora[i] <= 'Z' ? hora[i] + 32 : hora[i]);
    if (resto == "am" || resto == "pm") {
        if (h < 1 || h > 12) return -1;
        h = h % 12 + (resto == "pm" ? 12 : 0);
    } else if (!resto.empty()) {
        return -1;
    }
    if (h > 23 || m > 59) return -1;
    return h * 60 + m;
}
std::string horaDe(int64_t minutos) {
    minutos = ((minutos % kMaxMinutos) + kMaxMinutos) % kMaxMinutos;
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", static_cast<int>(minutos / 60), static_cast<int>(minutos % 60));
    return b;
}
bool existe(int a, int m, int d) {
    static const int kDias[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (a < 1900 || a > 2999 || m < 1 || m > 12 || d < 1 || d > kDias[m - 1]) return false;
    return m != 2 || d < 29 || (a % 4 == 0 && (a % 100 != 0 || a % 400 == 0));
}
bool diaValido(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    char sobra = 0;
    return dia.size() == 10 && std::sscanf(dia.c_str(), "%4d-%2d-%2d%c", &a, &m, &d, &sobra) == 3 && existe(a, m, d);
}
/// Una fecha como se escribe en una planilla, en «YYYY-MM-DD»; "" si no es una fecha que exista. «13/05/2027»,
/// «13-05-2027» y «13.05.2027» van con el día primero, salvo que así no pueda ser («05/13/2027»).
std::string diaDe(const std::string& escrito) {
    const std::string t = ba::app::oficio::recortar(escrito);
    if (diaValido(t)) return t;
    int x = 0, y = 0, a = 0;
    char s1 = 0, s2 = 0, sobra = 0;
    if (std::sscanf(t.c_str(), "%2d%c%2d%c%4d%c", &x, &s1, &y, &s2, &a, &sobra) != 5 || s1 != s2 || (s1 != '/' && s1 != '-' && s1 != '.') || a < 1000)
        return {};
    const int dia = x > 12 || y <= 12 ? x : y, mes = dia == x ? y : x;
    if (!existe(a, mes, dia)) return {};
    char b[16];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", a, mes, dia);
    return b;
}

bool esColor(const std::string& c) {
    return c.size() == 7 && c[0] == '#' && c.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
}

const std::set<std::string> kTipos = {"charla", "panel", "pausa", "apertura", "cierre"};
/// Lo que se puede escribir de una charla. Los estados y las horas reales, solo con sus acciones.
const std::vector<const char*> kTextos = {"titulo", "quien", "cargo", "sala", "dia", "hora", "tipo", "resumen", "idioma",
                                          "foto", "documento", "video", "laminas", "contacto", "nota", "separado"};
const std::vector<const char*> kNumeros = {"minutos", "preguntasMin", "minimo"};
const std::vector<const char*> kBanderas = {"fija", "distancia", "publicarDocumento", "publicarVideo", "llego"};

json charlaNueva() {
    json c = {{"id", ""}, {"tipo", "charla"}, {"minutos", 30}, {"preguntasMin", 0}, {"minimo", 0}, {"estado", "pendiente"},
              {"empezoMs", 0}, {"terminoMs", 0}, {"sumadoMin", 0}, {"recorteMin", 0}, {"prueba", "pendiente"}, {"pruebaNota", ""},
              {"cerroA", ""}, {"grabaArchivo", ""}, {"grabaInicioMs", 0}, {"grabaDesdeSeg", 0}, {"grabaHastaSeg", 0}, {"partida", false},
              {"vivoInicioMs", 0}, {"vivoDesdeSeg", 0}};
    for (const char* k : kTextos)
        if (!c.contains(k)) c[k] = "";
    c["laminas"] = "falta";
    for (const char* k : kBanderas) c[k] = false;
    return c;
}

std::string llana(const std::string& t);

/// Una sala escrita de varias formas («Auditorio», «auditorio», «AUDITORIO») es una sola, con la forma de la
/// primera vez. Y si el programa tiene una sola sala, lo que no dice sala (el café del ejemplo) es de esa.
void unaSalaPorNombre(json& charlas) {
    std::map<std::string, std::string> salas;
    for (json& c : charlas) {
        const std::string sala = ba::app::oficio::recortar(texto(c, "sala"));
        c["sala"] = sala.empty() ? sala : salas.emplace(llana(sala), sala).first->second;
    }
    if (salas.size() == 1)
        for (json& c : charlas)
            if (texto(c, "sala").empty()) c["sala"] = salas.begin()->second;
}

json base(const json& datos) {
    json d = datos.is_object() ? datos : json::object();
    for (const char* k : {"charlas", "auspiciantes"})
        if (!d.contains(k) || !d[k].is_array()) d[k] = json::array();
    json limpias = json::array();
    for (const json& c : d["charlas"]) {
        if (!c.is_object()) continue;
        json n = charlaNueva();
        n.update(c);
        limpias.push_back(std::move(n));
    }
    unaSalaPorNombre(limpias);
    d["charlas"] = std::move(limpias);
    if (!d.contains("avisos") || !d["avisos"].is_object()) d["avisos"] = json::object();
    json pantalla = {{"tema", ""}, {"temaVentana", ""}, {"destacado", ""}, {"fondo", ""}, {"sala", ""}, {"cuantas", 7},
                     {"escena", ""}, {"franja", false}, {"apoyo", false}, {"carpetaLogos", ""}};
    json papeles = {{"evento", ""}, {"proyecto", ""}, {"firma", ""}, {"cargo", ""}, {"logo", ""}, {"detalle", ""}, {"medida", "mediana"}, {"hoja", "a4"}, {"apoyo", false}};
    for (auto& [clave, de] : {std::pair<const char*, json&>{"pantalla", pantalla}, {"papeles", papeles}}) {
        if (d.contains(clave) && d[clave].is_object()) de.update(d[clave]);
        d[clave] = de;
    }
    return d;
}

std::string idNuevo(const json& lista, const char* prefijo) {
    int mayor = 0;
    for (const json& x : lista) {
        const std::string id = texto(x, "id");
        int n = 0;
        if (id.rfind(prefijo, 0) == 0 && std::sscanf(id.c_str() + 1, "%d", &n) == 1) mayor = std::max(mayor, n);
    }
    return prefijo + std::to_string(mayor + 1);
}

json* buscar(json& lista, const std::string& id) {
    for (json& x : lista)
        if (texto(x, "id") == id) return &x;
    return nullptr;
}

bool mismaFila(const json& a, const json& b) { return texto(a, "dia") == texto(b, "dia") && texto(a, "sala") == texto(b, "sala"); }
bool esPausa(const json& c) { return texto(c, "tipo") == "pausa"; }

/// El orden de la agenda: por día, hora y, a la misma hora, sala.
void ordenar(json& charlas) {
    std::stable_sort(charlas.begin(), charlas.end(), [](const json& a, const json& b) {
        return std::make_tuple(texto(a, "dia"), minutosDe(texto(a, "hora")), texto(a, "sala")) <
               std::make_tuple(texto(b, "dia"), minutosDe(texto(b, "hora")), texto(b, "sala"));
    });
}

int preguntasDe(const json& c) { return static_cast<int>(std::max<int64_t>(0, numero(c, "preguntasMin") - numero(c, "recorteMin"))); }
int64_t duraMs(const json& c) {
    return std::max<int64_t>(1, numero(c, "minutos") + numero(c, "sumadoMin") - numero(c, "recorteMin")) * kMinuto;
}
/// Hasta dónde se achica una pausa: lo que se dijo o, si no, la mitad.
int64_t minimoMs(const json& c) {
    const int64_t dicho = numero(c, "minimo"), minutos = numero(c, "minutos");
    return std::min(dicho > 0 ? dicho : (minutos + 1) / 2, minutos) * kMinuto;
}

/// Escribe en `c` lo que trae `args`. "" o el error.
std::string escribir(json& c, const json& args) {
    for (const char* k : kTextos)
        if (args.contains(k)) {
            if (!args[k].is_string()) return llenar(traducir("oficio", "«%1» tiene que ser un texto."), {k});
            c[k] = args[k];
        }
    for (const char* k : kNumeros)
        if (args.contains(k)) {
            const int64_t v = args[k].is_number() ? args[k].get<int64_t>() : -1;
            if (v < 0 || v > kMaxMinutos) return llenar(traducir("oficio", "«%1» tiene que ser una cantidad de minutos."), {k});
            c[k] = v;
        }
    for (const char* k : kBanderas)
        if (args.contains(k)) {
            if (!args[k].is_boolean()) return llenar(traducir("oficio", "«%1» tiene que ser sí o no."), {k});
            c[k] = args[k];
        }
    if (texto(c, "titulo").empty()) return traducir("oficio", "Falta el título.");
    if (kTipos.count(texto(c, "tipo")) == 0) return traducir("oficio", "El tipo es charla, panel, pausa, apertura o cierre.");
    if (!diaValido(texto(c, "dia"))) return traducir("oficio", "El día va como 2026-05-14.");
    if (minutosDe(texto(c, "hora")) < 0) return traducir("oficio", "La hora va como 09:30.");
    c["hora"] = horaDe(minutosDe(texto(c, "hora")));
    if (numero(c, "minutos") < 1) return traducir("oficio", "Tiene que durar al menos un minuto.");
    if (numero(c, "preguntasMin") >= numero(c, "minutos")) return traducir("oficio", "Las preguntas no pueden ocupar toda la charla.");
    const std::string laminas = texto(c, "laminas");
    if (laminas != "falta" && laminas != "recibida" && laminas != "probada" && laminas != "sin")
        return traducir("oficio", "Las láminas van como falta, recibida, probada o sin.");
    return {};
}

/// Lo que falta de una charla nueva: el día de la última y, en su sala, a continuación.
json conLugar(const json& charlas, json args) {
    if (!args.contains("dia") && !charlas.empty()) args["dia"] = texto(charlas.back(), "dia");
    if (!args.contains("hora")) {
        int fin = 9 * 60;
        for (const json& c : charlas)
            if (mismaFila(c, args)) fin = std::max<int>(fin, minutosDe(texto(c, "hora")) + static_cast<int>(numero(c, "minutos")));
        args["hora"] = horaDe(fin);
    }
    return args;
}

/// El id de una charla nueva. No se vuelve a usar el de una que se quitó: el video ya separado y lo que se
/// anotó de ella van por id.
std::string idDeCharla(json& d) {
    int n = 0;
    std::sscanf(idNuevo(d["charlas"], "c").c_str() + 1, "%d", &n);
    n = std::max<int>(n, static_cast<int>(numero(d, "ultimaCharla")) + 1);
    d["ultimaCharla"] = n;
    return "c" + std::to_string(n);
}

std::string agregar(json& d, const json& args, std::string* id) {
    json& charlas = d["charlas"];
    json c = charlaNueva();
    json lugar = args;
    if (lugar.is_object() && lugar.contains("dia") && lugar["dia"].is_string())
        if (const std::string dia = diaDe(texto(lugar, "dia")); !dia.empty()) lugar["dia"] = dia;
    if (const std::string e = escribir(c, conLugar(charlas, lugar)); !e.empty()) return e;
    *id = idDeCharla(d);
    c["id"] = *id;
    charlas.push_back(std::move(c));
    ordenar(charlas);
    return {};
}

/// La charla de `args` (id) o, sin id, la primera de la sala en ese estado.
json* cual(json& charlas, const json& args, const char* estado) {
    if (const std::string id = texto(args, "id"); !id.empty()) return buscar(charlas, id);
    for (json& c : charlas)
        if (texto(c, "estado") == estado && (!args.contains("sala") || texto(c, "sala") == texto(args, "sala")) &&
            (!args.contains("dia") || texto(c, "dia") == texto(args, "dia")))
            return &c;
    return nullptr;
}

/// Cambia de lugar con la de al lado en su fila: cada una toma el turno que le toca.
bool mover(json& charlas, const std::string& id, int64_t pasos) {
    std::vector<json*> fila;
    const json* esta = buscar(charlas, id);
    for (json& c : charlas)
        if (mismaFila(c, *esta)) fila.push_back(&c);
    const auto donde = std::find(fila.begin(), fila.end(), esta) - fila.begin();
    const auto otra = donde + (pasos < 0 ? -1 : 1);
    if (otra < 0 || otra >= static_cast<std::ptrdiff_t>(fila.size())) return false;
    json &primera = *fila[static_cast<std::size_t>(std::min(donde, otra))], &segunda = *fila[static_cast<std::size_t>(std::max(donde, otra))];
    if (texto(primera, "estado") != "pendiente" || cierto(primera, "fija") || cierto(segunda, "fija")) return false;
    const int empieza = minutosDe(texto(primera, "hora"));
    const int64_t hueco = std::max<int64_t>(0, minutosDe(texto(segunda, "hora")) - empieza - numero(primera, "minutos"));
    primera["hora"] = horaDe(empieza + numero(segunda, "minutos") + hueco);
    segunda["hora"] = horaDe(empieza);
    ordenar(charlas);
    return true;
}

/// Una palabra de la planilla para comparar: sin acentos, mayúsculas ni signos.
std::string llana(const std::string& t) {
    static const std::vector<std::pair<const char*, const char*>> kAcentos = {
        {"á", "a"}, {"é", "e"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"}, {"ü", "u"}, {"ñ", "n"}, {"Á", "a"}, {"É", "e"}, {"Í", "i"}, {"Ó", "o"}, {"Ú", "u"}, {"Ñ", "n"}};
    std::string s = t, sale;
    for (const auto& [con, sin] : kAcentos)
        for (std::size_t p = 0; (p = s.find(con, p)) != std::string::npos;) s.replace(p, std::string(con).size(), sin);
    for (const char x : s) {
        const auto u = static_cast<unsigned char>(x);
        if (u >= 'A' && u <= 'Z') sale += static_cast<char>(u + 32);
        else if ((u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || u >= 128) sale += x;
        else if (!sale.empty() && sale.back() != ' ') sale += ' ';
    }
    while (!sale.empty() && sale.back() == ' ') sale.pop_back();
    return sale;
}

/// El campo que nombra un encabezado, en español o en inglés; "" si no se conoce.
std::string campoDe(const std::string& encabezado) {
    static const std::map<std::string, std::string> kCampos = {
        {"hora", "hora"}, {"inicio", "hora"}, {"empieza", "hora"}, {"time", "hora"}, {"start", "hora"}, {"start time", "hora"},
        {"minutos", "minutos"}, {"min", "minutos"}, {"duracion", "minutos"}, {"minutes", "minutos"}, {"duration", "minutos"}, {"length", "minutos"},
        {"quien habla", "quien"}, {"quien", "quien"}, {"orador", "quien"}, {"oradora", "quien"}, {"oradores", "quien"}, {"ponente", "quien"}, {"speaker", "quien"}, {"speakers", "quien"}, {"who speaks", "quien"},
        {"titulo", "titulo"}, {"charla", "titulo"}, {"tema", "titulo"}, {"title", "titulo"}, {"talk", "titulo"}, {"session", "titulo"},
        {"cargo", "cargo"}, {"organizacion", "cargo"}, {"cargo y organizacion", "cargo"}, {"role", "cargo"}, {"organization", "cargo"}, {"organisation", "cargo"}, {"company", "cargo"},
        {"sala", "sala"}, {"room", "sala"}, {"track", "sala"}, {"dia", "dia"}, {"fecha", "dia"}, {"day", "dia"}, {"date", "dia"},
        {"preguntas", "preguntasMin"}, {"minutos de preguntas", "preguntasMin"}, {"questions", "preguntasMin"}, {"q a", "preguntasMin"}, {"qa", "preguntasMin"},
        {"idioma", "idioma"}, {"language", "idioma"}, {"a distancia", "distancia"}, {"distancia", "distancia"}, {"remoto", "distancia"}, {"remote", "distancia"},
        {"fija", "fija"}, {"fixed", "fija"}, {"contacto", "contacto"}, {"correo", "contacto"}, {"email", "contacto"}, {"e mail", "contacto"}, {"contact", "contacto"},
        {"resumen", "resumen"}, {"de que trata", "resumen"}, {"abstract", "resumen"}, {"summary", "resumen"}, {"que es", "tipo"}, {"tipo", "tipo"}, {"type", "tipo"}, {"kind", "tipo"}};
    const auto it = kCampos.find(llana(encabezado));
    return it != kCampos.end() ? it->second : std::string();
}

/// Qué es un renglón que no lo dice. Que falte quién habla no alcanza para una pausa: la apertura, los
/// premios o el cierre tampoco lo dicen, y a una pausa se le tapa la imagen.
std::string tipoPorTitulo(const std::string& titulo, const std::string& quien) {
    if (!quien.empty()) return "charla";
    static const std::vector<std::pair<const char*, const char*>> kPalabras = {
        {"cafe", "pausa"}, {"coffee", "pausa"}, {"almuerzo", "pausa"}, {"lunch", "pausa"}, {"receso", "pausa"}, {"recreo", "pausa"}, {"pausa", "pausa"},
        {"break", "pausa"}, {"descanso", "pausa"}, {"intervalo", "pausa"}, {"cena", "pausa"}, {"dinner", "pausa"}, {"desayuno", "pausa"}, {"breakfast", "pausa"},
        {"merienda", "pausa"}, {"refrigerio", "pausa"}, {"cuarto intermedio", "pausa"}, {"brunch", "pausa"},
        {"apertura", "apertura"}, {"bienvenida", "apertura"}, {"opening", "apertura"}, {"welcome", "apertura"},
        {"cierre", "cierre"}, {"clausura", "cierre"}, {"closing", "cierre"}};
    // Lo que puede ir antes de la palabra de una pausa: un orden («Segundo café», «2.º receso», «Second coffee
    // break»), un artículo o el momento del día («Afternoon break»).
    static const std::set<std::string> kAntes = {"el", "la", "un", "una", "the", "a", "an", "primer", "primero", "primera",
        "segundo", "segunda", "tercer", "tercero", "tercera", "cuarto", "cuarta", "quinto", "quinta", "ultimo", "ultima", "otro",
        "otra", "nuevo", "nueva", "breve", "first", "second", "third", "fourth", "fifth", "last", "another", "short", "final",
        "morning", "afternoon", "evening", "mid", "\xc2\xba", "\xc2\xaa"};
    // Una pausa lo dice al principio («Café», «Pausa para el almuerzo»): «Charla: café y ciencia» es una charla.
    // La apertura y el cierre, en cualquier lugar.
    const std::string t = " " + llana(titulo) + " ";
    std::string resto = t;
    for (int vueltas = 0; vueltas < 4; ++vueltas) {
        const std::size_t fin = resto.find(' ', 1);
        if (fin == std::string::npos) break;
        const std::string palabra = resto.substr(1, fin - 1);
        if (!(kAntes.count(palabra) > 0 || (!palabra.empty() && palabra[0] >= '0' && palabra[0] <= '9'))) break;
        resto = resto.substr(fin);
    }
    for (const auto& [palabra, tipo] : kPalabras) {
        const std::string buscada = " " + std::string(palabra) + " ";
        if (std::string(tipo) == "pausa" ? t.rfind(buscada, 0) == 0 || resto.rfind(buscada, 0) == 0 : t.find(buscada) != std::string::npos)
            return tipo;
    }
    return "charla";
}

/// Lo que se pega de una planilla: una celda entre comillas puede traer saltos de línea, que no cortan el
/// renglón; las comillas de afuera se sacan.
std::string sinSaltosEnCeldas(const std::string& pegado) {
    std::string sale;
    bool adentro = false;
    for (const char x : pegado) {
        if (x == '"') adentro = !adentro;
        sale += adentro && (x == '\n' || x == '\r') ? ' ' : x;
    }
    return sale;
}
std::string sinComillas(std::string t) {
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') t = t.substr(1, t.size() - 2);
    for (std::size_t p = 0; (p = t.find("\"\"", p)) != std::string::npos; ++p) t.erase(p, 1);
    return ba::app::oficio::recortar(t);
}
/// Minutos como se escriben: «30», «30 min», «30'», «1 h», «1:30». -1 si no se entiende.
int duracionDe(const std::string& escrito) {
    const std::string t = llana(escrito);
    int a = 0, b = 0;
    char sobra = 0;
    if (std::sscanf(escrito.c_str(), " %d:%2d%c", &a, &b, &sobra) == 2 && b < 60) return a * 60 + b;
    a = 0;
    std::size_t i = 0;
    while (i < t.size() && t[i] >= '0' && t[i] <= '9') a = a * 10 + (t[i++] - '0');
    if (i == 0 || i > 4) return -1;
    std::string unidad = ba::app::oficio::recortar(t.substr(i));
    static const std::set<std::string> kMinutos = {"", "m", "min", "mins", "minuto", "minutos", "minute", "minutes"};
    static const std::set<std::string> kHoras = {"h", "hs", "hr", "hrs", "hora", "horas", "hour", "hours"};
    if (escrito.find('\'') != std::string::npos && unidad.empty()) return a;
    if (kMinutos.count(unidad)) return a;
    if (kHoras.count(unidad)) return a * 60;
    return -1;
}

/// El programa pegado de una planilla: una charla por línea, «09:30; 30; Quién habla; Título; Cargo; Sala».
/// Con una línea de encabezados, las columnas van en cualquier orden y puede haber más (preguntas, idioma,
/// a distancia, fija, contacto, resumen, qué es). Una línea que es solo una fecha dice el día de las que siguen.
std::string leerPrograma(const std::string& pegado, std::string dia, json* lista) {
    static const std::map<std::string, std::string> kTipoDicho = {
        {"charla", "charla"}, {"talk", "charla"}, {"panel", "panel"}, {"pausa", "pausa"}, {"break", "pausa"},
        {"apertura", "apertura"}, {"opening", "apertura"}, {"cierre", "cierre"}, {"closing", "cierre"}};
    static const std::set<std::string> kSi = {"si", "s", "x", "1", "true", "yes", "y"};
    *lista = json::array();
    std::vector<std::string> campos = {"hora", "minutos", "quien", "titulo", "cargo", "sala"};
    int n = 0;
    for (const std::string& linea : ba::app::oficio::lineas(sinSaltosEnCeldas(pegado))) {
        ++n;
        const std::string sola = sinComillas(ba::app::oficio::recortar(linea));
        if (const std::string fecha = diaDe(sola); !fecha.empty()) {
            dia = fecha;
            continue;
        }
        if (linea.find_first_of("\t;|") == std::string::npos && !sola.empty() && sola.find_first_not_of("0123456789/-. ") == std::string::npos)
            return llenar(traducir("oficio", "Línea %1: «%2» no es una fecha que exista."), {std::to_string(n), sola});
        std::vector<std::string> c = ba::app::oficio::columnas(linea);
        for (std::string& x : c) x = sinComillas(x);
        std::vector<std::string> nombra;
        for (const std::string& x : c) nombra.push_back(campoDe(x));
        if (lista->empty() && std::count(nombra.begin(), nombra.end(), "hora") == 1 && std::count(nombra.begin(), nombra.end(), "titulo") == 1) {
            campos = nombra;
            continue;
        }
        std::map<std::string, std::string> v;
        for (std::size_t i = 0; i < c.size() && i < campos.size(); ++i)
            if (!campos[i].empty() && v[campos[i]].empty()) v[campos[i]] = c[i];
        const int minutos = duracionDe(v["minutos"]), preguntas = v["preguntasMin"].empty() ? 0 : duracionDe(v["preguntasMin"]);
        if (minutosDe(v["hora"]) < 0 || minutos < 0 || v["titulo"].empty() || preguntas < 0)
            return llenar(traducir("oficio", "Línea %1: va como «09:30; 30; Quién habla; Título; Cargo; Sala»."), {std::to_string(n)});
        if (!v["dia"].empty()) {
            dia = diaDe(v["dia"]);
            if (dia.empty()) return llenar(traducir("oficio", "Línea %1: %2"), {std::to_string(n), traducir("oficio", "El día va como 2026-05-14.")});
        }
        if (dia.empty()) return traducir("oficio", "Falta el día: escribilo arriba de todo, como 2026-05-14.");
        const auto dicho = kTipoDicho.find(llana(v["tipo"]));
        json una = {{"dia", dia}, {"hora", horaDe(minutosDe(v["hora"]))}, {"minutos", minutos}, {"preguntasMin", preguntas},
                    {"tipo", dicho != kTipoDicho.end() ? dicho->second : tipoPorTitulo(v["titulo"], v["quien"])}};
        for (const char* k : {"quien", "titulo", "cargo", "sala", "idioma", "contacto", "resumen"}) una[k] = v[k];
        for (const char* k : {"distancia", "fija"}) una[k] = kSi.count(llana(v[k])) > 0;
        lista->push_back(std::move(una));
    }
    return {};
}

/// Las palabras de un nombre.
std::size_t palabras(const std::string& t) {
    std::size_t n = 0;
    bool en = false;
    for (const char x : t) {
        if (x != ' ' && !en) ++n;
        en = x != ' ';
    }
    return n;
}

/// Los que hablan, uno por uno: «Ana Prado, Luis Sosa y Eva Lin». Con «;» se separa solo por ahí: es la
/// forma segura de decir «son dos» o «es uno». Si no, por comas y por « y », pero una palabra suelta no es
/// otra persona: «Gómez, Juan», «Ana Prado, PhD» y «José Ortega y Gasset» son uno.
std::vector<std::string> nombresDe(const json& c) {
    const std::string quien = texto(c, "quien");
    std::vector<std::string> salen;
    const auto partir = [](const std::string& t, const std::string& por) {
        std::vector<std::string> partes;
        std::size_t desde = 0;
        while (desde <= t.size()) {
            const auto hasta = std::min(t.find(por, desde), t.size());
            partes.push_back(ba::app::oficio::recortar(t.substr(desde, hasta - desde)));
            desde = hasta + por.size();
        }
        return partes;
    };
    if (quien.find(';') != std::string::npos) {
        for (std::string& uno : partir(quien, ";"))
            if (!uno.empty()) salen.push_back(std::move(uno));
        return salen;
    }
    for (std::string& parte : partir(quien, ",")) {
        if (parte.empty()) continue;
        // « y », « e », « and », « & »: solo si a los dos lados hay un nombre con apellido.
        std::vector<std::string> estos = {parte};
        for (const char* junta : {" y ", " e ", " and ", " & "}) {
            std::vector<std::string> otros;
            for (const std::string& x : estos)
                for (std::size_t i = 0; const std::string& pedazo : partir(x, junta)) {
                    if (i++ > 0 && (palabras(pedazo) < 2 || palabras(otros.back()) < 2)) otros.back() += junta + pedazo;
                    else otros.push_back(pedazo);
                }
            estos = std::move(otros);
        }
        for (std::string& x : estos) {
            if (palabras(x) == 1 && !salen.empty()) salen.back() += ", " + x; // «Gómez, Juan», «Prado, PhD»
            else salen.push_back(std::move(x));
        }
    }
    return salen;
}

/// La sala que se transmite, si se dijo y sigue en el programa. "" = no se sabe (o hay una sola).
std::string salaQueSale(const json& d) {
    const std::string dicha = llana(texto(d, "salaAlAire"));
    for (const json& c : d["charlas"])
        if (llana(texto(c, "sala")) == dicha) return texto(c, "sala");
    return {};
}
/// Las salas del programa (las canceladas no cuentan).
std::size_t cuantasSalas(const json& d) {
    std::set<std::string> salas;
    for (const json& c : d["charlas"])
        if (texto(c, "estado") != "cancelada") salas.insert(texto(c, "sala"));
    return salas.size();
}
/// Si lo que pasa en la sala de esta charla es lo que se transmite y se graba. Con varias salas y sin decir
/// cuál, ninguna: lo grabado sería de una sola y no se sabe de cuál.
bool saleDeAca(const json& d, const json& c) {
    const std::string sale = salaQueSale(d);
    return sale.empty() ? cuantasSalas(d) <= 1 : texto(c, "sala") == sale;
}

/// El nombre del evento: el que se escribió o, si no, el del proyecto (los de plantilla, no).
std::string nombreDelEvento(const json& d) {
    for (const char* k : {"evento", "proyecto"})
        if (const std::string n = texto(d["papeles"], k); !n.empty() && n.find("‹") == std::string::npos) return n;
    return {};
}

/// «jueves 15».
std::string diaDicho(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    if (std::sscanf(dia.c_str(), "%4d-%2d-%2d", &a, &m, &d) != 3 || m < 1 || m > 12) return dia;
    static const int kMes[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    const int y = m < 3 ? a - 1 : a;
    const std::string nombres[] = {traducir("oficio", "domingo"), traducir("oficio", "lunes"), traducir("oficio", "martes"), traducir("oficio", "miércoles"),
                                   traducir("oficio", "jueves"), traducir("oficio", "viernes"), traducir("oficio", "sábado")};
    return nombres[(y + y / 4 - y / 100 + y / 400 + kMes[m - 1] + d) % 7] + " " + std::to_string(d);
}

/// Un renglón de la cartelera: «09:30 | Título | Quién habla | estado» (plugins/cartelera).
std::string renglon(const std::string& a, const json& c, const std::string& estado = {}) {
    std::string t = a + " | ";
    for (const char* k : {"titulo", "quien"}) {
        std::string v = texto(c, k);
        for (char& x : v)
            if (x == '|' || x == '\n' || x == '\r') x = x == '|' ? '/' : ' ';
        t += v + " | ";
    }
    return t + estado;
}

/// Suma lo que lleva en la imagen un auspiciante, si está puesto, y sigue contando desde acá: si el
/// programa se cierra de golpe se pierde lo de después de la última vez, y nada más.
void sumarAuspicio(json& a, int64_t ahora) {
    const int64_t desde = numero(a, "desdeMs");
    if (desde <= 0) return;
    const int64_t seg = std::max<int64_t>(0, ahora - desde) / 1000;
    a["segundos"] = numero(a, "segundos") + seg;
    a["esteSeg"] = numero(a, "esteSeg") + seg;
    a["desdeMs"] = desde + seg * 1000;
}
/// Dónde buscar una captura en la grabación: unos segundos después de que entró, ya sin la transición.
/// Con la grabación que andaba cuando entró; si no había, con la que se prendió mientras se veía.
void anotarCaptura(json& a, const Momento& m) {
    if (!texto(a, "esteArchivo").empty() || m.grabaDesdeMs <= 0 || m.grabaArchivo.empty()) return;
    a["esteArchivo"] = m.grabaArchivo;
    a["esteCaptura"] = std::max<int64_t>(0, std::max(numero(a, "inicioMs"), m.grabaDesdeMs) - m.grabaDesdeMs) / 1000;
}
void cerrarAuspicio(json& a, const Momento& m) {
    if (numero(a, "desdeMs") <= 0) return;
    anotarCaptura(a, m);
    sumarAuspicio(a, m.ahoraMs);
    if (!a.contains("apariciones") || !a["apariciones"].is_array()) a["apariciones"] = json::array();
    if (a["apariciones"].size() < 2000) {
        json v = {{"desdeMs", numero(a, "inicioMs")}, {"segundos", numero(a, "esteSeg")}};
        if (!texto(a, "esteArchivo").empty()) {
            v["archivo"] = a["esteArchivo"];
            v["seg"] = numero(a, "esteCaptura") + std::min<int64_t>(numero(a, "esteSeg") / 2, 5);
        }
        a["apariciones"].push_back(std::move(v));
    }
    a["desdeMs"] = 0;
    a["solo"] = false;
}

/// Su logo entra o sale de la imagen. Lo que ya está no se cuenta de nuevo.
void ponerAuspicio(json& a, bool va, const Momento& m) {
    if (!va) return cerrarAuspicio(a, m);
    if (numero(a, "desdeMs") > 0) {
        anotarCaptura(a, m);
        return sumarAuspicio(a, m.ahoraMs);
    }
    a["veces"] = numero(a, "veces") + 1;
    a["desdeMs"] = a["inicioMs"] = m.ahoraMs;
    a["esteSeg"] = 0;
    a["esteArchivo"] = "";
    anotarCaptura(a, m);
}

/// Lo que quedó anotado de su video, en blanco: se tocó por error o no se hace.
void olvidarVideo(json& c) {
    c["grabaArchivo"] = c["separado"] = "";
    c["grabaInicioMs"] = c["grabaDesdeSeg"] = c["grabaHastaSeg"] = c["vivoInicioMs"] = c["vivoDesdeSeg"] = 0;
    c["partida"] = false;
}
/// En qué segundo de la grabación y del vivo arranca la charla. Solo si `sale`: lo de la otra sala no está ahí.
void anotarComienzo(json& c, const Momento& m, bool sale) {
    olvidarVideo(c);
    if (sale && m.transmiteDesdeMs > 0) {
        c["vivoInicioMs"] = m.transmiteDesdeMs;
        c["vivoDesdeSeg"] = std::max<int64_t>(0, m.ahoraMs - m.transmiteDesdeMs) / 1000;
    }
    if (!sale || m.grabaDesdeMs <= 0 || m.grabaArchivo.empty()) return;
    c["grabaArchivo"] = m.grabaArchivo;
    c["grabaInicioMs"] = m.grabaDesdeMs;
    c["grabaDesdeSeg"] = std::max<int64_t>(0, m.ahoraMs - m.grabaDesdeMs) / 1000;
}
void anotarFinal(json& c, const Momento& m) {
    if (numero(c, "vivoInicioMs") == 0 && m.transmiteDesdeMs > 0) c["vivoInicioMs"] = m.transmiteDesdeMs; // se salió con la charla en curso
    const bool graba = m.grabaDesdeMs > 0 && !m.grabaArchivo.empty();
    if (graba && texto(c, "grabaArchivo").empty()) { // se empezó a grabar con la charla en curso
        c["grabaArchivo"] = m.grabaArchivo;
        c["grabaInicioMs"] = m.grabaDesdeMs;
        c["grabaDesdeSeg"] = 0;
    }
    if (texto(c, "grabaArchivo").empty()) return;
    if (graba && texto(c, "grabaArchivo") == m.grabaArchivo) c["grabaHastaSeg"] = std::max<int64_t>(0, m.ahoraMs - m.grabaDesdeMs) / 1000;
    // Otra grabación (o ninguna): su video llega hasta donde se cortó la primera.
    else c["partida"] = !graba || numero(c, "grabaInicioMs") != m.grabaDesdeMs;
}
void cerrar(json& c, const Momento& m, bool sale) {
    c["estado"] = "hecho";
    c["terminoMs"] = m.ahoraMs;
    if (sale) anotarFinal(c, m);
}

/// Una que quedó sin terminar y ya es otro día (con seis horas de gracia, por si se cruza la medianoche).
void cerrarLasDeAyer(json& charlas, const Momento& m) {
    for (json& c : charlas)
        if (texto(c, "estado") == "actual" && m.medianoche && m.medianoche(texto(c, "dia")) + kDia + 6 * 60 * kMinuto <= m.ahoraMs) {
            c["estado"] = "hecho";
            c["terminoMs"] = numero(c, "empezoMs") + duraMs(c);
        }
}

std::string reloj(int64_t seg) {
    char b[24];
    std::snprintf(b, sizeof b, "%02d:%02d:%02d", static_cast<int>(seg / 3600), static_cast<int>(seg / 60 % 60), static_cast<int>(seg % 60));
    return b;
}

/// Los capítulos de un video, como los lee YouTube: «0:00 Inicio», y uno por charla. YouTube pide tres o
/// más, cada uno de diez segundos por lo menos; si no alcanzan, sin texto.
json capitulosDe(std::map<int64_t, std::string> marcas) {
    if (marcas.begin()->first < 10) { // el primero tiene que ser 0:00
        auto primera = marcas.extract(marcas.begin());
        primera.key() = 0;
        marcas.insert(std::move(primera));
    } else {
        marcas[0] = traducir("oficio", "Inicio");
    }
    std::string t;
    int cuantos = 0;
    int64_t antes = -10;
    for (const auto& [seg, que] : marcas) {
        if (seg - antes < 10) continue;
        char b[24];
        if (marcas.rbegin()->first >= 3600) std::snprintf(b, sizeof b, "%d:%02d:%02d ", static_cast<int>(seg / 3600), static_cast<int>(seg / 60 % 60), static_cast<int>(seg % 60));
        else std::snprintf(b, sizeof b, "%d:%02d ", static_cast<int>(seg / 60), static_cast<int>(seg % 60));
        t += b + que + "\n";
        antes = seg;
        ++cuantos;
    }
    return {{"marcas", cuantos}, {"texto", cuantos >= 3 ? t : std::string()}};
}

/// Las capturas para mandarle a cada auspiciante: hasta seis, repartidas entre sus apariciones grabadas.
/// [{id, auspiciante, archivo, seg, titulo}]. El título dice cuándo fue: así cada una se saca una sola vez.
json capturas(const json& d, const Momento& m) {
    constexpr size_t kTope = 6;
    std::set<std::string> dias;
    for (const json& c : d["charlas"]) dias.insert(texto(c, "dia"));
    json salen = json::array();
    for (const json& a : d["auspiciantes"]) {
        std::vector<json> grabadas;
        for (const json& v : a.value("apariciones", json::array()))
            if (!texto(v, "archivo").empty() && numero(v, "segundos") > 0) grabadas.push_back(v);
        const size_t van = std::min(kTope, grabadas.size());
        for (size_t i = 0; i < van; ++i) {
            const json& v = grabadas[van == 1 ? 0 : i * (grabadas.size() - 1) / (van - 1)];
            const int64_t ms = numero(v, "desdeMs");
            std::string cuando = std::to_string(ms);
            for (const std::string& dia : dias)
                if (const int64_t desde = m.medianoche ? m.medianoche(dia) : 0; desde > 0 && ms >= desde && ms < desde + kDia) {
                    cuando = dia + " " + reloj((ms - desde) / 1000);
                    std::replace(cuando.begin(), cuando.end(), ':', '.');
                }
            salen.push_back({{"id", "foto-" + texto(a, "id") + "-" + std::to_string(ms)}, {"auspiciante", texto(a, "id")}, {"archivo", texto(v, "archivo")},
                             {"seg", numero(v, "seg")}, {"titulo", cuando + " " + texto(a, "nombre")}});
        }
    }
    return salen;
}

/// Los de cada día: contados desde que empezó el vivo y desde que empezó cada grabación
/// [{dia, de: «vivo» | «grabacion», n, marcas, texto}]. Quien no dio permiso para su video va sin su nombre.
json capitulos(const json& charlas) {
    std::map<std::tuple<std::string, int, int64_t, std::string>, std::map<int64_t, std::string>> videos;
    for (const json& c : charlas) {
        const std::string estado = texto(c, "estado"), archivo = texto(c, "grabaArchivo");
        if (estado != "hecho" && estado != "actual") continue;
        const std::string que = texto(c, "titulo") + (texto(c, "quien").empty() || !cierto(c, "publicarVideo") ? "" : " - " + texto(c, "quien"));
        if (const int64_t vivo = numero(c, "vivoInicioMs"); vivo > 0) videos[{texto(c, "dia"), 0, vivo, ""}][numero(c, "vivoDesdeSeg")] = que;
        // Una grabación puede quedar en varios archivos: la cuenta es desde que se empezó a grabar.
        const int64_t inicio = numero(c, "grabaInicioMs");
        if (!archivo.empty()) videos[{texto(c, "dia"), 1, inicio, inicio > 0 ? "" : archivo}][numero(c, "grabaDesdeSeg")] = que;
    }
    json salen = json::array();
    for (const auto& [clave, marcas] : videos) {
        json uno = capitulosDe(marcas);
        uno["dia"] = std::get<0>(clave);
        uno["de"] = std::get<1>(clave) == 0 ? "vivo" : "grabacion";
        uno["n"] = !salen.empty() && salen.back()["dia"] == uno["dia"] && salen.back()["de"] == uno["de"] ? salen.back()["n"].get<int>() + 1 : 1;
        salen.push_back(std::move(uno));
    }
    return salen;
}

} // namespace

json calcular(const json& datos, const Momento& m) {
    json d = base(datos);
    cerrarLasDeAyer(d["charlas"], m);
    // De a minutos enteros: si no, con un atraso cambiaría (y se publicaría) a cada segundo.
    const int64_t ahora = m.ahoraMs / kMinuto * kMinuto;
    json& charlas = d["charlas"];
    ordenar(charlas);

    struct Fila {
        int64_t libreMs = 0;  ///< cuándo queda libre la sala
        bool esperando = false; ///< ya pasó la primera pendiente
        json resumen;
    };
    std::map<std::pair<std::string, std::string>, Fila> filas;
    json actuales = json::array();
    const auto paso = [&](const std::string& dia) { return m.medianoche && m.medianoche(dia) + kDia <= m.ahoraMs; };
    for (json& c : charlas) {
        if (texto(c, "estado") != "actual") continue;
        int64_t& libre = filas[{texto(c, "dia"), texto(c, "sala")}].libreMs; // una que se salteó espera a que termine la que está
        libre = std::max({libre, numero(c, "empezoMs") + duraMs(c), ahora});
    }

    for (json& c : charlas) {
        const std::string dia = texto(c, "dia"), sala = texto(c, "sala"), estado = texto(c, "estado");
        Fila& f = filas[{dia, sala}];
        const int64_t medianoche = m.medianoche ? m.medianoche(dia) : 0;
        const int64_t anunciada = medianoche + static_cast<int64_t>(std::max(0, minutosDe(texto(c, "hora")))) * kMinuto;
        const int64_t finAnunciado = anunciada + numero(c, "minutos") * kMinuto;
        int64_t inicio = anunciada, fin = anunciada + duraMs(c), faltan = 0;
        if (f.resumen.is_null())
            f.resumen = {{"dia", dia}, {"sala", sala}, {"atrasoMin", 0}, {"actual", ""}, {"sigue", ""}, {"finAnunciadoMs", 0}, {"finMs", 0},
                         {"paso", paso(dia)}, {"hoy", !paso(dia) && medianoche <= m.ahoraMs}};

        if (estado == "hecho" || estado == "actual") {
            inicio = numero(c, "empezoMs", anunciada);
            fin = inicio + duraMs(c);
            c["preguntasMs"] = preguntasDe(c) > 0 ? fin - preguntasDe(c) * kMinuto : 0;
            c["terminaMs"] = fin; // lo que marca el reloj del orador
            if (estado == "hecho") fin = numero(c, "terminoMs", fin);
            else {
                actuales.push_back(c["id"]);
                f.resumen["actual"] = c["id"];
                fin = std::max(fin, ahora); // se pasó: lo que sigue se corre
            }
        } else if (estado == "pendiente") {
            int64_t desde = std::max(anunciada, f.libreMs);
            // Ya es la hora y nadie la empezó: a esta altura, es desde ahora (solo en su día).
            if (!f.esperando && ahora > desde && m.ahoraMs < medianoche + kDia) desde = ahora;
            inicio = desde;
            fin = inicio + duraMs(c);
            if (esPausa(c)) {
                fin = std::max(finAnunciado, inicio + minimoMs(c));
                if (cierto(c, "fija")) faltan = fin - finAnunciado;
            } else if (cierto(c, "fija")) {
                faltan = inicio - anunciada;
                inicio = anunciada;
                fin = inicio + duraMs(c);
            }
            c["preguntasMs"] = preguntasDe(c) > 0 ? fin - preguntasDe(c) * kMinuto : 0;
            c["terminaMs"] = fin;
            if (!f.esperando) {
                f.resumen["sigue"] = c["id"];
                f.resumen["atrasoMin"] = (std::max(inicio, anunciada + faltan) - anunciada) / kMinuto;
            }
            f.esperando = true;
        }
        c["nombres"] = nombresDe(c);
        c["inicioMs"] = inicio;
        c["finMs"] = fin;
        c["horaEstimada"] = horaDe((inicio - medianoche) / kMinuto);
        c["atrasoMin"] = (inicio - anunciada) / kMinuto;
        c["faltanMin"] = (faltan + kMinuto - 1) / kMinuto;
        if (estado == "cancelada") continue; // no ocupa la sala
        f.libreMs = std::max(f.libreMs, fin);
        f.resumen["finAnunciadoMs"] = std::max(numero(f.resumen, "finAnunciadoMs"), finAnunciado);
        f.resumen["finMs"] = f.libreMs;
    }

    d["filas"] = json::array();
    for (auto& [clave, f] : filas) d["filas"].push_back(std::move(f.resumen));
    // De cada sala, la fila que toca: con una charla en curso o, si no, la primera de hoy en adelante a la
    // que le quede algo. `enCurso`, la de la sala que se transmite (sin saber cuál, la primera).
    const std::string alAire = salaQueSale(d);
    d["salaAlAire"] = alAire;
    // Varias salas y no se dijo cuál se transmite: la ventana no tapa ni silencia nada y no deja salir en vivo.
    d["faltaSala"] = alAire.empty() && cuantasSalas(d) > 1;
    d["porSala"] = json::object();
    d["enCurso"] = nullptr;
    for (const bool conCharla : {true, false})
        for (const json& f : d["filas"]) {
            if (conCharla ? texto(f, "actual").empty() : texto(f, "sigue").empty() || cierto(f, "paso")) continue;
            const std::string sala = texto(f, "sala");
            if (!d["porSala"].contains(sala)) d["porSala"][sala] = f;
            if (d["enCurso"].is_null() && (alAire.empty() || sala == alAire)) d["enCurso"] = f;
        }
    d["capitulos"] = capitulos(charlas);
    d["actual"] = actuales.empty() ? json(nullptr) : actuales.front();
    d["actuales"] = std::move(actuales);
    for (json& a : d["auspiciantes"]) {
        const int64_t desde = numero(a, "desdeMs");
        a["total"] = numero(a, "segundos") + (desde > 0 ? std::max<int64_t>(0, m.ahoraMs - desde) / 1000 : 0);
    }
    d["capturas"] = capturas(d, m);
    return d;
}

/// Los auspiciantes a pantalla entera: los logos que ya están y el nombre de los que no lo mandaron.
json auspiciantesEnPantalla(const json& d) {
    const json& como = d["pantalla"];
    std::string logos, nombres;
    for (const json& a : d["auspiciantes"]) {
        if (!texto(a, "logo").empty() && !texto(como, "carpetaLogos").empty()) logos += texto(como, "carpetaLogos") + "/" + texto(a, "logo") + "\n";
        else nombres += texto(a, "nombre") + "\n";
    }
    return {{"titulo", traducir("oficio", "Con el apoyo de")}, {"logos", logos}, {"nombres", nombres},
            {"tema", texto(como, "tema").empty() ? texto(como, "temaVentana") : texto(como, "tema")},
            {"destacado", texto(como, "destacado")}, {"fondo", texto(como, "fondo")}};
}

json enPantalla(const json& d) {
    const json& como = d["pantalla"];
    const json* fila = d["enCurso"].is_object() ? &d["enCurso"] : nullptr;
    if (const std::string sala = texto(como, "sala"); !sala.empty()) // la de hoy en esa sala; si no quedan, ninguna
        fila = d["porSala"].contains(sala) ? &d["porSala"][sala] : nullptr;
    if (fila == nullptr) return nullptr;
    const std::string sala = texto(*fila, "sala");
    std::string programa, ahora, despues, titulo = sala.empty() ? traducir("oficio", "Programa") : sala;
    // Terminado el día se ve el que sigue: que no parezca el de hoy.
    const std::string dia = diaDicho(texto(*fila, "dia"));
    if (!cierto(*fila, "hoy")) titulo += ", " + dia;
    bool enPausa = false;
    int64_t primero = 0;
    for (const json& c : d["charlas"]) {
        if (!mismaFila(c, *fila)) continue;
        const std::string estado = texto(c, "estado"), hora = texto(c, "horaEstimada");
        if (estado == "hecho") continue;
        programa += renglon(hora, c, estado == "actual" ? "ahora" : estado == "cancelada" ? "cancelada" : esPausa(c) ? "pausa" : "") + "\n";
        if (estado == "actual") {
            enPausa = esPausa(c);
            ahora = renglon(traducir("oficio", "Ahora"), c);
        } else if (estado == "pendiente" && (despues.empty() || numero(c, "inicioMs") < primero)) {
            // Lo que sigue es lo que empieza antes, aunque esté más arriba en la lista (una salteada).
            primero = numero(c, "inicioMs");
            despues = renglon(hora, c);
            if (enPausa || std::any_of(d["charlas"].begin(), d["charlas"].end(), [&](const json& x) { return mismaFila(x, *fila) && texto(x, "estado") == "actual" && esPausa(x); }))
                titulo = llenar(traducir("oficio", "Volvemos a las %1"), {hora});
        }
    }
    const std::string tema = texto(como, "tema").empty() ? texto(como, "temaVentana") : texto(como, "tema");
    const json aspecto = {{"tema", tema}, {"destacado", texto(como, "destacado")}, {"fondo", texto(como, "fondo")}};
    std::string logos;
    if (cierto(como, "apoyo") && !texto(como, "carpetaLogos").empty())
        for (const json& a : d["auspiciantes"])
            if (!texto(a, "logo").empty()) logos += texto(como, "carpetaLogos") + "/" + texto(a, "logo") + "\n";
    const std::string evento = nombreDelEvento(d);
    json todo = {{"titulo", titulo}, {"programa", programa}, {"cuantas", numero(como, "cuantas", 7)}, {"evento", evento.empty() ? dia : evento + ", " + dia},
                 {"mas", traducir("oficio", "y %1 más")}, {"logos", logos}, {"apoyo", logos.empty() ? "" : traducir("oficio", "Con el apoyo de")}};
    json franja = {{"ahora", ahora}, {"despues", despues}};
    todo.update(aspecto);
    franja.update(aspecto);
    return {{"programa", std::move(todo)}, {"ahora", std::move(franja)}};
}

std::vector<std::string> cargosDe(const json& charla) { return ba::app::oficio::columnas(texto(charla, "cargo")); }

json publico(const json& datos, const Momento& m) {
    const json d = calcular(datos, m);
    json out = {{"charlas", json::array()}, {"auspiciantes", json::array()}, {"actual", d["actual"]}, {"actuales", d["actuales"]}, {"avisos", d["avisos"]}};
    for (const json& c : d["charlas"]) {
        json p = json::object();
        for (const char* k : {"id", "tipo", "titulo", "quien", "cargo", "sala", "dia", "hora", "minutos", "preguntasMin", "estado", "fija",
                              "distancia", "empezoMs", "terminoMs", "inicioMs", "finMs", "preguntasMs", "terminaMs", "horaEstimada",
                              "atrasoMin", "sumadoMin", "resumen", "idioma", "foto"})
            p[k] = c.value(k, json(nullptr));
        p["documento"] = cierto(c, "publicarDocumento") ? texto(c, "documento") : std::string();
        p["video"] = cierto(c, "publicarVideo") ? texto(c, "video") : std::string();
        out["charlas"].push_back(std::move(p));
    }
    // Los documentos del evento son públicos: las láminas de quien no dio permiso se nombran para que
    // la base las saque (y borre esta clave).
    std::set<std::string> conPermiso, sinPermiso;
    for (const json& c : d["charlas"]) (cierto(c, "publicarDocumento") ? conPermiso : sinPermiso).insert(texto(c, "documento"));
    out["sinPublicar"] = json::array();
    for (const std::string& doc : sinPermiso)
        if (!doc.empty() && conPermiso.count(doc) == 0) out["sinPublicar"].push_back(doc);
    for (const json& a : d["auspiciantes"])
        out["auspiciantes"].push_back({{"id", texto(a, "id")}, {"nombre", texto(a, "nombre")}, {"enlace", texto(a, "enlace")}, {"logo", texto(a, "logo")}});
    return out;
}

json aplicar(const json& datos, const std::string& accion, const json& pedido, const Momento& m) {
    json d = base(datos);
    json& charlas = d["charlas"];
    cerrarLasDeAyer(charlas, m);
    json& auspiciantes = d["auspiciantes"];
    json args = pedido.is_object() ? pedido : json::object();
    std::string id, nota;
    const auto noEsta = [] { return error(traducir("oficio", "No encontré esa charla.")); };
    // Un teléfono emparejado para UNA sala (ControlWeb pone `acotado`, y la página no lo puede cambiar):
    // la sala de la charla la dice la agenda, no el botón de la página.
    if (const json ac = args.value("acotado", json()); ac.is_object() && ac.contains("sala") && ac["sala"].is_string()) {
        const std::string suya = ac["sala"].get<std::string>();
        static const std::set<std::string> deSala{"ver", "empezar", "terminar", "volver", "sumar", "avisar"};
        if (!deSala.count(accion))
            return error(llenar(traducir("oficio", "Este teléfono es de la sala «%1»: eso se hace en la computadora."), {suya}));
        std::string sala = texto(args, "sala");
        if (const std::string cualId = texto(args, "id"); !cualId.empty()) {
            const json* c = buscar(charlas, cualId);
            if (c == nullptr) return noEsta();
            sala = texto(*c, "sala");
        } else if (sala.empty()) {
            args["sala"] = sala = suya; // «la que sigue» es la que sigue en su sala
        }
        if (sala != suya)
            return error(llenar(traducir("oficio", "Este teléfono es de la sala «%1» y eso es de «%2»."), {suya, sala}));
    }

    if (accion == "agregar") {
        if (const std::string e = agregar(d, args, &id); !e.empty()) return error(e);
    } else if (accion == "cargar") {
        json lista = args.value("charlas", json::array());
        if (const std::string pegado = texto(args, "texto"); !pegado.empty()) {
            if (const std::string e = leerPrograma(pegado, texto(args, "dia"), &lista); !e.empty()) return error(e);
        }
        if (!lista.is_array() || lista.empty()) return error(traducir("oficio", "Falta la lista de charlas."));
        json viejas = json::array();
        if (cierto(args, "reemplazar")) {
            if (std::any_of(charlas.begin(), charlas.end(), [](const json& c) { return texto(c, "estado") == "actual"; }))
                return error(traducir("oficio", "Hay una charla en curso: terminala antes de reemplazar la agenda."));
            viejas = std::move(charlas);
            charlas = json::array();
            int mayor = 0; // los ids de antes no se repiten
            std::sscanf(idNuevo(viejas, "c").c_str() + 1, "%d", &mayor);
            d["ultimaCharla"] = std::max<int64_t>(numero(d, "ultimaCharla"), mayor - 1);
        }
        // Al reemplazar, la que sigue en el programa nuevo (mismo título y quién habla) conserva lo hecho: su
        // estado, su grabación, sus permisos, su contacto y sus láminas.
        const auto misma = [](const json& a, const json& b) { return llana(texto(a, "titulo")) == llana(texto(b, "titulo")) && llana(texto(a, "quien")) == llana(texto(b, "quien")); };
        for (std::size_t i = 0; i < lista.size(); ++i) {
            if (!lista[i].is_object()) return error(llenar(traducir("oficio", "Charla %1: %2"), {std::to_string(i + 1), traducir("oficio", "Falta el título.")}));
            auto vieja = std::find_if(viejas.begin(), viejas.end(), [&](const json& v) { return !v.is_null() && misma(v, lista[i]); });
            std::string e;
            if (vieja != viejas.end()) {
                json c = std::move(*vieja);
                *vieja = nullptr;
                json nuevo = json::object();
                for (const auto& [k, v] : lista[i].items()) // lo que el programa nuevo no dice, queda como estaba
                    if (!(v.is_string() && v.get<std::string>().empty()) && !(v.is_boolean() && !v.get<bool>())) nuevo[k] = v;
                if (nuevo.contains("dia") && nuevo["dia"].is_string()) nuevo["dia"] = diaDe(texto(nuevo, "dia"));
                e = escribir(c, nuevo);
                charlas.push_back(std::move(c));
            } else {
                e = agregar(d, lista[i], &id);
            }
            if (!e.empty()) return error(llenar(traducir("oficio", "Charla %1: %2"), {std::to_string(i + 1), e}));
        }
        ordenar(charlas);
        std::string perdidas;
        int cuantas = 0;
        for (const json& v : viejas)
            if (!v.is_null() && texto(v, "estado") == "hecho") perdidas += (cuantas++ ? ", " : "") + texto(v, "titulo");
        if (cuantas > 0 && !cierto(args, "seguro"))
            return error(llenar(traducir("oficio", "El programa nuevo no trae %1 charla(s) que ya se hicieron (%2): se perderían su grabación, sus permisos y sus contactos. Para reemplazarlo igual, confirmalo."),
                                {std::to_string(cuantas), perdidas}));
        id.clear();
        std::string pausas, varias, sinSala;
        const json todas = base(d);
        const bool salas = cuantasSalas(todas) > 1;
        for (const json& c : todas["charlas"]) {
            const bool nueva = std::any_of(lista.begin(), lista.end(), [&](const json& x) { return misma(x, c); });
            if (!nueva) continue;
            if (esPausa(c)) pausas += (pausas.empty() ? "" : ", ") + texto(c, "titulo");
            if (const auto nombres = nombresDe(c); nombres.size() > 1) {
                std::string ellos;
                for (const std::string& n : nombres) ellos += (ellos.empty() ? "«" : " / «") + n + "»";
                varias += (varias.empty() ? "" : "; ") + ellos;
            }
            if (salas && texto(c, "sala").empty()) sinSala += (sinSala.empty() ? "" : ", ") + texto(c, "titulo");
        }
        nota = pausas.empty() ? traducir("oficio", "Ningún renglón quedó como pausa.") : llenar(traducir("oficio", "Quedaron como pausa: %1."), {pausas});
        if (!varias.empty())
            nota += " " + llenar(traducir("oficio", "Se leen como varias personas: %1. Si no es así, separalas con «;» o escribí «;» al final si es una sola."), {varias});
        if (!sinSala.empty())
            nota += " " + llenar(traducir("oficio", "Sin sala, con varias salas: %1. Decí de qué sala son: en vivo no tapan ni silencian nada."), {sinSala});
    } else if (accion == "cambiar") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        id = texto(*c, "id");
        const std::string alAire = salaQueSale(d), salaAntes = texto(*c, "sala");
        json cambio = args;
        if (cambio.contains("dia") && cambio["dia"].is_string())
            if (const std::string dia = diaDe(texto(cambio, "dia")); !dia.empty()) cambio["dia"] = dia;
        if (const std::string e = escribir(*c, cambio); !e.empty()) return error(e);
        const std::string salaAhora = texto(*c, "sala");
        ordenar(charlas);
        // Se le cambió el nombre a la sala que se transmite: la que se transmite sigue siendo esa.
        if (!alAire.empty() && salaAntes == alAire && salaAhora != alAire && salaQueSale(d).empty()) d["salaAlAire"] = salaAhora;
    } else if (accion == "quitar") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        if (texto(*c, "estado") == "actual") return error(traducir("oficio", "Está en curso: terminala primero."));
        charlas.erase(charlas.begin() + (c - &charlas[0]));
    } else if (accion == "mover") {
        id = texto(args, "id");
        if (buscar(charlas, id) == nullptr) return noEsta();
        if (!mover(charlas, id, numero(args, "pasos", 1)))
            return error(traducir("oficio", "No se puede mover ahí: es la punta, ya pasó o es fija."));
    } else if (accion == "empezar") {
        json* c = nullptr;
        if (!texto(args, "id").empty() || args.contains("dia")) {
            c = cual(charlas, args, "pendiente");
        } else { // sin id, la que ofrece el botón grande: la que sigue hoy (una de ayer que no se hizo, no)
            const json hoy = calcular(d, m);
            const json& fila = args.contains("sala") ? hoy["porSala"].value(texto(args, "sala"), json(nullptr)) : hoy["enCurso"];
            if (fila.is_object() && !texto(fila, "sigue").empty()) c = buscar(charlas, texto(fila, "sigue"));
        }
        if (c == nullptr) return noEsta();
        if (texto(*c, "estado") == "actual") return error(traducir("oficio", "Esa charla ya empezó."));
        if (texto(*c, "estado") == "hecho")
            return error(traducir("oficio", "Esa charla ya se hizo. Si se terminó por error, usá «volver»: así no se pierde dónde empezó en la grabación."));
        const bool sale = saleDeAca(d, *c);
        (*c)["cerroA"] = "";
        for (json& otra : charlas)
            if (texto(otra, "estado") == "actual" && texto(otra, "sala") == texto(*c, "sala")) {
                cerrar(otra, m, sale);
                (*c)["cerroA"] = otra["id"];
            }
        id = texto(*c, "id");
        (*c)["estado"] = "actual";
        (*c)["empezoMs"] = m.ahoraMs;
        (*c)["terminoMs"] = 0;
        anotarComienzo(*c, m, sale);
        if (sale) d["habla"] = "";
        d["avisos"].erase(texto(*c, "sala")); // era para quien hablaba antes
    } else if (accion == "terminar") {
        json* c = cual(charlas, args, "actual");
        if (c == nullptr || texto(*c, "estado") != "actual") return error(traducir("oficio", "No hay ninguna charla en curso."));
        id = texto(*c, "id");
        cerrar(*c, m, saleDeAca(d, *c));
        if (saleDeAca(d, *c)) d["habla"] = "";
        d["avisos"].erase(texto(*c, "sala"));
    } else if (accion == "volver") { // se tocó por error
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        id = texto(*c, "id");
        if (texto(*c, "estado") == "hecho") {
            for (const json& otra : charlas)
                if (texto(otra, "estado") == "actual" && texto(otra, "sala") == texto(*c, "sala"))
                    return error(traducir("oficio", "Hay otra charla en curso en esa sala."));
            (*c)["estado"] = "actual";
            (*c)["grabaHastaSeg"] = 0;
            (*c)["partida"] = false;
        } else {
            // Una que lleva rato: volverla a pendiente le borra el comienzo (su reloj y su video empiezan de nuevo).
            if (const int64_t lleva = (m.ahoraMs - numero(*c, "empezoMs")) / kMinuto;
                texto(*c, "estado") == "actual" && lleva >= 2 && !cierto(args, "seguro"))
                return error(llenar(traducir("oficio", "«%1» lleva %2 minutos: si vuelve a pendiente, se pierde dónde empezó y su reloj arranca de nuevo. Para hacerlo igual, confirmalo."),
                                    {texto(*c, "titulo"), std::to_string(lleva)}));
            // Al empezar terminó la que estaba en la sala: también vuelve.
            if (json* antes = buscar(charlas, texto(*c, "cerroA")); antes != nullptr && texto(*c, "estado") == "actual" && texto(*antes, "estado") == "hecho" &&
                                                                    numero(*antes, "terminoMs") == numero(*c, "empezoMs")) {
                (*antes)["estado"] = "actual";
                (*antes)["terminoMs"] = (*antes)["grabaHastaSeg"] = 0;
                (*antes)["partida"] = false;
            }
            (*c)["estado"] = "pendiente";
            (*c)["empezoMs"] = 0;
            olvidarVideo(*c);
        }
        (*c)["terminoMs"] = 0;
    } else if (accion == "cancelar") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        if (texto(*c, "estado") == "actual") return error(traducir("oficio", "Está en curso: terminala primero."));
        id = texto(*c, "id");
        (*c)["estado"] = "cancelada";
        olvidarVideo(*c);
    } else if (accion == "sumar") {
        json* c = cual(charlas, args, "actual");
        if (c == nullptr) return error(traducir("oficio", "No hay ninguna charla en curso."));
        const int64_t minutos = numero(args, "minutos");
        if (minutos == 0) return error(traducir("oficio", "Decí cuántos minutos."));
        if (numero(*c, "minutos") + numero(*c, "sumadoMin") + minutos < 1 || std::abs(minutos) > kMaxMinutos)
            return error(traducir("oficio", "No le queda tanto tiempo para sacarle."));
        id = texto(*c, "id");
        (*c)["sumadoMin"] = numero(*c, "sumadoMin") + minutos;
    } else if (accion == "recuperar") {
        // Saca tiempo de las preguntas de las que vienen (hasta la mitad de cada una), nunca de la exposición.
        const std::string sala = texto(args, "sala");
        std::string dia = texto(args, "dia");
        int64_t falta = numero(args, "minutos");
        const json hoy = calcular(d, m);
        for (const json& f : hoy["filas"])
            if (texto(f, "sala") == sala && (dia.empty() ? numero(f, "atrasoMin") > 0 : texto(f, "dia") == dia)) {
                dia = texto(f, "dia");
                if (falta <= 0) falta = numero(f, "atrasoMin");
                break;
            }
        if (falta <= 0) return error(traducir("oficio", "Esa sala no está atrasada."));
        const int64_t pedidos = falta;
        for (json& c : charlas) {
            if (falta == 0) break;
            if (texto(c, "dia") != dia || texto(c, "sala") != sala || texto(c, "estado") != "pendiente") continue;
            const int64_t puede = std::min(falta, std::max<int64_t>(0, numero(c, "preguntasMin") / 2 - numero(c, "recorteMin")));
            c["recorteMin"] = numero(c, "recorteMin") + puede;
            falta -= puede;
        }
        if (falta == pedidos) return error(traducir("oficio", "Las charlas que vienen no tienen preguntas para acortar."));
        nota = llenar(falta > 0 ? traducir("oficio", "Se recuperan %1 minutos de las preguntas; faltan %2.")
                                : traducir("oficio", "Se recuperan %1 minutos de las preguntas."),
                      {std::to_string(pedidos - falta), std::to_string(falta)});
    } else if (accion == "soltar") {
        for (json& c : charlas)
            if (texto(c, "estado") == "pendiente") c["recorteMin"] = 0;
    } else if (accion == "al_aire") { // la sala que se transmite: de ahí sale el nombre en pantalla
        const std::string antes = salaQueSale(d);
        d["salaAlAire"] = texto(args, "sala");
        const std::string sale = salaQueSale(d);
        if (sale != antes) {
            d["habla"] = "";
            for (json& c : charlas) { // lo que se graba pasa a ser de la otra sala
                if (texto(c, "estado") != "actual" || sale.empty()) continue;
                if (texto(c, "sala") != sale) {
                    // Solo la que se estaba transmitiendo: la de otra sala no tiene nada en la grabación.
                    if (texto(c, "grabaArchivo").empty() && (antes.empty() || texto(c, "sala") != antes)) continue;
                    anotarFinal(c, m);
                    if (!cierto(c, "partida") && numero(c, "grabaHastaSeg") <= numero(c, "grabaDesdeSeg")) olvidarVideo(c);
                } else if (texto(c, "grabaArchivo").empty()) {
                    anotarComienzo(c, m, true);
                } else if (const int64_t hasta = numero(c, "grabaHastaSeg"); hasta > numero(c, "grabaDesdeSeg") && m.grabaDesdeMs > 0 && m.grabaArchivo == texto(c, "grabaArchivo")) {
                    // Vuelve a esta sala: su video tiene en el medio el rato de la otra. Se avisa al separarlo.
                    c["otraSala"] = json::array({hasta, std::max<int64_t>(0, m.ahoraMs - m.grabaDesdeMs) / 1000});
                    c["grabaHastaSeg"] = 0;
                }
            }
        }
    } else if (accion == "tapa") {
        // La pone la ventana: lo que tapó y silenció una pausa, para devolverlo al empezar la charla aunque
        // haya habido dos pausas seguidas o se haya cerrado el programa en el medio.
        if (cierto(args, "quitar")) d.erase("tapa");
        else d["tapa"] = {{"escena", texto(args, "escena")}, {"canales", args.value("canales", json::array())}, {"placa", cierto(args, "placa")}};
    } else if (accion == "reiniciar") {
        // El mismo evento otra vez («Repetir»): queda el programa, los auspiciantes y cómo se ve; lo que pasó,
        // los permisos y los contactos, no.
        for (json& c : charlas) {
            olvidarVideo(c);
            c.erase("otraSala");
            c["estado"] = "pendiente";
            c["empezoMs"] = c["terminoMs"] = c["sumadoMin"] = c["recorteMin"] = 0;
            c["prueba"] = "pendiente";
            c["laminas"] = texto(c, "documento").empty() ? "falta" : "recibida";
            for (const char* k : {"pruebaNota", "cerroA", "video", "contacto", "nota"}) c[k] = "";
            for (const char* k : {"publicarDocumento", "publicarVideo", "llego"}) c[k] = false;
        }
        for (json& a : auspiciantes) {
            a["veces"] = a["segundos"] = a["desdeMs"] = 0;
            a["apariciones"] = json::array();
            for (const char* k : {"esteArchivo", "inicioMs", "esteSeg", "esteCaptura", "solo"}) a.erase(k);
        }
        d["avisos"] = json::object();
        for (const char* k : {"habla", "pedido", "tapa"}) d.erase(k);
    } else if (accion == "habla") { // en un panel, de quién es el nombre en pantalla
        const std::string quien = ba::app::oficio::recortar(texto(args, "nombre"));
        bool esta = quien.empty();
        for (const json& c : charlas) {
            const auto nombres = nombresDe(c);
            esta = esta || (texto(c, "estado") == "actual" && saleDeAca(d, c) && std::find(nombres.begin(), nombres.end(), quien) != nombres.end());
        }
        if (!esta) return error(traducir("oficio", "Esa persona no está en la charla en curso."));
        d["habla"] = quien;
    } else if (accion == "pantalla" || accion == "papeles") { // cómo se ve la cartelera; quién firma los certificados
        json& de = d[accion];
        for (auto& [clave, valor] : de.items()) {
            if (!args.contains(clave)) continue;
            if (valor.is_boolean()) {
                valor = cierto(args, clave.c_str());
                continue;
            }
            if (valor.is_number()) {
                valor = std::clamp<int64_t>(numero(args, clave.c_str(), 7), 2, 10); // cuántas se ven
                continue;
            }
            const std::string v = ba::app::oficio::recortar(texto(args, clave.c_str()));
            if ((clave == "destacado" || clave == "fondo") && !v.empty() && !esColor(v)) return error(traducir("oficio", "El color va como #ff8261."));
            valor = v;
        }
        if (accion == "pantalla" && !texto(de, "fondo").empty() && llana(texto(de, "fondo")) == llana(texto(de, "destacado")))
            return error(traducir("oficio", "El color destacado y el de fondo no pueden ser el mismo: la charla en curso no se distinguiría."));
    } else if (accion == "pedir") { // lo que hace la ventana, pedido desde otro lado
        const std::string que = texto(args, "que");
        if (que != "separar_videos" && que != "guardar_cuenta") return error(traducir("oficio", "Eso no se puede pedir."));
        if (que == "guardar_cuenta" && d["auspiciantes"].empty()) return error(traducir("oficio", "No hay auspiciantes."));
        if (que == "separar_videos" && std::none_of(charlas.begin(), charlas.end(), [](const json& c) {
                return texto(c, "estado") == "hecho" && texto(c, "tipo") != "pausa" && !texto(c, "grabaArchivo").empty() && texto(c, "separado").empty();
            }))
            return error(traducir("oficio", "No hay ninguna charla grabada para separar."));
        d["pedido"] = {{"que", que}, {"ms", m.ahoraMs}};
    } else if (accion == "avisar") { // un mensaje en el reloj de quien habla
        const json hoy = calcular(d, m);
        const std::string sala = args.contains("sala") ? texto(args, "sala") : hoy["enCurso"].is_object() ? texto(hoy["enCurso"], "sala") : texto(d, "salaAlAire");
        const std::string aviso = ba::app::oficio::recortar(texto(args, "texto"));
        if (aviso.size() > kMaxAviso) return error(traducir("oficio", "Es muy largo para leerlo de lejos: que sean pocas palabras."));
        if (aviso.empty()) d["avisos"].erase(sala);
        else d["avisos"][sala] = aviso;
    } else if (accion == "prueba") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        const std::string como = texto(args, "prueba");
        if (como != "ok" && como != "problema" && como != "pendiente")
            return error(traducir("oficio", "La prueba va como ok, problema o pendiente."));
        id = texto(*c, "id");
        (*c)["prueba"] = como;
        (*c)["pruebaNota"] = texto(args, "nota");
    } else if (accion == "auspiciante") {
        json* a = buscar(auspiciantes, texto(args, "id"));
        if (a == nullptr) {
            if (!texto(args, "id").empty()) return error(traducir("oficio", "No encontré ese auspiciante."));
            auspiciantes.push_back({{"id", idNuevo(auspiciantes, "a")}, {"nombre", ""}, {"enlace", ""}, {"logo", ""}, {"escena", ""},
                                    {"veces", 0}, {"segundos", 0}, {"desdeMs", 0}});
            a = &auspiciantes.back();
        }
        for (const char* k : {"nombre", "enlace", "logo", "escena"})
            if (args.contains(k)) (*a)[k] = texto(args, k);
        if (texto(*a, "nombre").empty()) return error(traducir("oficio", "Falta el nombre."));
        id = texto(*a, "id");
    } else if (accion == "auspiciante_quitar") {
        json* a = buscar(auspiciantes, texto(args, "id"));
        if (a == nullptr) return error(traducir("oficio", "No encontré ese auspiciante."));
        auspiciantes.erase(auspiciantes.begin() + (a - &auspiciantes[0]));
    } else if (accion == "auspicio") {
        json* a = buscar(auspiciantes, texto(args, "id"));
        if (a == nullptr) return error(traducir("oficio", "No encontré ese auspiciante."));
        id = texto(*a, "id");
        ponerAuspicio(*a, args.contains("puesto") ? cierto(args, "puesto") : numero(*a, "desdeMs") <= 0, m);
    } else if (accion == "auspicio_escena") { // la escena que ve el público; vacía, ninguna. Solo cuenta lo que sale en vivo
        const std::string escena = m.transmiteDesdeMs > 0 ? texto(args, "escena") : std::string();
        const bool programa = !escena.empty() && cierto(d["pantalla"], "apoyo") && escena == texto(d["pantalla"], "escena");
        for (json& a : auspiciantes) {
            const std::string suya = texto(a, "escena");
            if (!escena.empty() && (suya == escena || (programa && !texto(a, "logo").empty()))) {
                if (numero(a, "desdeMs") <= 0) a["solo"] = true;
                ponerAuspicio(a, true, m);
            } else if (!suya.empty() || cierto(a, "solo")) {
                cerrarAuspicio(a, m);
            } else {
                ponerAuspicio(a, numero(a, "desdeMs") > 0, m); // el que se marca a mano sigue como estaba
            }
        }
    } else if (accion == "auspicio_corte") { // terminó el vivo o se abre el programa: no queda ninguno contando
        for (json& a : auspiciantes) {
            if (cierto(args, "alAbrir") && numero(a, "desdeMs") > 0) a["desdeMs"] = m.ahoraMs; // el rato apagado no se vio
            cerrarAuspicio(a, m);
        }
    } else if (accion == "auspicio_cero") {
        id = texto(args, "id");
        if (!id.empty() && buscar(auspiciantes, id) == nullptr) return error(traducir("oficio", "No encontré ese auspiciante."));
        for (json& a : auspiciantes)
            if (id.empty() || texto(a, "id") == id) {
                a["veces"] = a["segundos"] = a["desdeMs"] = 0;
                a["apariciones"] = json::array();
                a["esteArchivo"] = "";
            }
    } else {
        return error(llenar(traducir("oficio", "No conozco la acción «%1»."), {accion}));
    }

    unaSalaPorNombre(d["charlas"]);
    json r = {{"ok", true}, {"datos", std::move(d)}};
    if (!id.empty()) r["id"] = id;
    if (!nota.empty()) r["nota"] = nota;
    return r;
}

json archivo(const json& datos, const std::string& cual, const Momento& m) {
    const json d = calcular(datos, m);
    std::string t;
    if (cual == "auspiciantes") {
        if (d["auspiciantes"].empty()) return nullptr;
        std::set<std::string> dias;
        for (const json& c : d["charlas"]) dias.insert(texto(c, "dia"));
        const auto cuando = [&](int64_t ms) {
            for (const std::string& dia : dias)
                if (const int64_t desde = m.medianoche ? m.medianoche(dia) : 0; ms >= desde && ms < desde + kDia) return dia + "  " + horaDe((ms - desde) / kMinuto);
            return std::string("-");
        };
        if (const std::string evento = nombreDelEvento(d); !evento.empty()) t += evento + "\n";
        if (!dias.empty()) t += *dias.begin() + (dias.size() > 1 ? " / " + *dias.rbegin() : "") + "\n";
        for (const json& a : d["auspiciantes"]) {
            t += "\n" + llenar(traducir("oficio", "%1: %2 veces, %3 en pantalla"), {texto(a, "nombre"), std::to_string(numero(a, "veces")), reloj(numero(a, "total"))}) + "\n";
            for (const json& v : a.value("apariciones", json::array())) t += "  " + cuando(numero(v, "desdeMs")) + "  " + reloj(numero(v, "segundos")) + "\n";
        }
        return {{"nombre", "auspiciantes.txt"}, {"texto", t}};
    }
    if (cual == "capitulos") {
        for (const json& v : d["capitulos"])
            if (!texto(v, "texto").empty())
                t += texto(v, "dia") + ", " + (texto(v, "de") == "vivo" ? traducir("oficio", "el vivo") : llenar(traducir("oficio", "grabación %1"), {std::to_string(numero(v, "n"))})) + "\n" + texto(v, "texto") + "\n";
        return t.empty() ? json(nullptr) : json{{"nombre", "capitulos.txt"}, {"texto", t}};
    }
    if (cual == "cortes") {
        for (const json& c : d["charlas"]) {
            if (esPausa(c) || texto(c, "estado") != "hecho" || texto(c, "grabaArchivo").empty()) continue;
            const int64_t hasta = numero(c, "grabaHastaSeg");
            t += reloj(numero(c, "grabaDesdeSeg")) + "\t" + (hasta > 0 ? reloj(hasta) : traducir("oficio", "final")) + "\t" +
                 texto(c, "titulo") + "\t" + texto(c, "quien") + "\t" + texto(c, "grabaArchivo") + "\n";
        }
        return t.empty() ? json(nullptr) : json{{"nombre", "cortes.txt"}, {"texto", t}};
    }
    return nullptr;
}

json acciones() {
    const auto una = [](const char* accion, std::string que, json campos) { return json{{"accion", accion}, {"que", std::move(que)}, {"datos", std::move(campos)}}; };
    const std::string charla = traducir("oficio", "el id de la charla"), sala = traducir("oficio", "la sala; vacía si hay una sola");
    const json ficha = {
        {"titulo", traducir("oficio", "de la charla o la pausa")}, {"quien", traducir("oficio", "quién habla; en un panel, todos")},
        {"cargo", traducir("oficio", "cargo y organización")}, {"dia", "YYYY-MM-DD"}, {"hora", "HH:MM"}, {"sala", sala},
        {"minutos", traducir("oficio", "cuánto dura, con las preguntas")}, {"preguntasMin", traducir("oficio", "de esos, cuántos son de preguntas")},
        {"tipo", "charla | panel | pausa | apertura | cierre"}, {"fija", traducir("oficio", "true si no se puede correr")},
        {"minimo", traducir("oficio", "hasta cuánto se achica una pausa")}, {"distancia", traducir("oficio", "true si habla desde otro lado")},
        {"resumen", traducir("oficio", "lo que lee el público")}, {"idioma", traducir("oficio", "en qué idioma habla")},
        {"documento", traducir("oficio", "el id de su presentación")}, {"publicarDocumento", traducir("oficio", "true solo con el permiso del orador")},
        {"publicarVideo", traducir("oficio", "true solo con el permiso del orador")}, {"laminas", "falta | recibida | probada | sin"}, {"video", traducir("oficio", "el enlace al video de la charla")},
        {"llego", traducir("oficio", "true cuando ya está en la sala")}, {"contacto", traducir("oficio", "privado")}, {"nota", traducir("oficio", "privado")}};
    json conId = ficha;
    conId["id"] = charla;
    return json::array({
        una("agregar", traducir("oficio", "Suma una charla o una pausa. Sin hora, va después de la última de su sala."), ficha),
        una("cargar", traducir("oficio", "Carga el programa entero de una vez."),
            {{"charlas", traducir("oficio", "una lista con los campos de agregar")},
             {"texto", traducir("oficio", "o una por línea: hora; minutos; quién habla; título; cargo; sala. Una línea con la fecha dice el día. Con encabezados puede traer también preguntas, idioma, a distancia, fija, contacto, resumen y qué es")}, {"dia", "YYYY-MM-DD"}, {"reemplazar", traducir("oficio", "true borra el programa de antes; las que siguen (mismo título y quién habla) conservan lo hecho")},
             {"seguro", traducir("oficio", "true para reemplazar aunque se pierdan charlas ya hechas: solo si el usuario lo confirmó")}}),
        una("cambiar", traducir("oficio", "Cambia algo de una charla."), conId),
        una("quitar", traducir("oficio", "La saca del programa."), {{"id", charla}}),
        una("mover", traducir("oficio", "La cambia de lugar con la de al lado."), {{"id", charla}, {"pasos", "-1 | 1"}}),
        una("empezar", traducir("oficio", "Arranca su reloj y termina la que estaba en esa sala. Sin id, la que sigue."), {{"id", charla}, {"sala", sala}}),
        una("terminar", traducir("oficio", "Termina la charla en curso."), {{"id", charla}, {"sala", sala}}),
        una("volver", traducir("oficio", "Deshace un «empezar», un «terminar» o un «cancelar» tocado por error."),
            {{"id", charla}, {"seguro", traducir("oficio", "true para volver a pendiente una que lleva más de dos minutos: solo si el usuario lo confirmó")}}),
        una("cancelar", traducir("oficio", "La deja en el programa como cancelada."), {{"id", charla}}),
        una("sumar", traducir("oficio", "Le da minutos a la charla en curso, o le saca con un número negativo."), {{"id", charla}, {"minutos", "5"}}),
        una("recuperar", traducir("oficio", "Acorta las preguntas de las que vienen para recuperar el atraso."),
            {{"sala", sala}, {"dia", "YYYY-MM-DD"}, {"minutos", traducir("oficio", "sin esto, todo el atraso")}}),
        una("soltar", traducir("oficio", "Devuelve los minutos que sacó recuperar."), json::object()),
        una("al_aire", traducir("oficio", "Con dos salas a la vez, cuál se transmite: de ahí sale el nombre en pantalla."), {{"sala", sala}}),
        una("habla", traducir("oficio", "En un panel, pone en pantalla el nombre de quien tiene la palabra. Vacío, lo saca."), {{"nombre", traducir("oficio", "como está en el programa")}}),
        una("pantalla", traducir("oficio", "Cómo se ve la cartelera (el programa en la imagen): su tema, sus colores y de qué sala es. Vacío, como la ventana."),
            {{"tema", "escenario | auditorio | neon | papel"}, {"destacado", "#ff8261"}, {"fondo", "#05262c"}, {"sala", sala}, {"cuantas", "2 a 10"},
             {"apoyo", traducir("oficio", "true para sumar abajo los logos de los auspiciantes")}, {"escena", traducir("oficio", "cuál es la escena del programa: sale sola en las pausas")}}),
        una("papeles", traducir("oficio", "Lo que dicen las credenciales y los certificados."),
            {{"evento", traducir("oficio", "el nombre del evento")}, {"firma", traducir("oficio", "quién firma los certificados")}, {"cargo", ""}, {"logo", traducir("oficio", "un PNG o JPG de esta computadora")},
             {"detalle", traducir("oficio", "un renglón más en el certificado: horas o modalidad")}, {"medida", "chica | mediana | grande"}, {"hoja", "a4 | carta"},
             {"apoyo", traducir("oficio", "true para sumar abajo los logos de los auspiciantes")}}),
        una("pedir", traducir("oficio", "Le pide a la ventana que separe el video de cada charla grabada o que guarde la cuenta de los auspiciantes en la carpeta del evento."), {{"que", "separar_videos | guardar_cuenta"}}),
        una("avisar", traducir("oficio", "Muestra un mensaje corto en el reloj del orador. Lo puede leer cualquiera que abra el reloj. Vacío, lo saca."), {{"sala", sala}, {"texto", traducir("oficio", "pocas palabras")}}),
        una("prueba", traducir("oficio", "Anota cómo salió la prueba con un orador."), {{"id", charla}, {"prueba", "ok | problema | pendiente"}, {"nota", traducir("oficio", "privado")}}),
        una("auspiciante", traducir("oficio", "Suma o cambia un auspiciante."), {{"id", traducir("oficio", "solo para cambiarlo")}, {"nombre", ""}, {"enlace", ""}, {"logo", ""},
             {"escena", traducir("oficio", "la escena donde se ve su logo: con eso se cuenta solo")}}),
        una("auspiciante_quitar", traducir("oficio", "Saca un auspiciante."), {{"id", ""}}),
        una("auspicio", traducir("oficio", "Anota que su logo entró o salió de pantalla, para contar veces y tiempo."), {{"id", ""}, {"puesto", "true | false"}}),
        una("reiniciar", traducir("oficio", "La usa el programa al repetir el evento: queda el programa, los auspiciantes y cómo se ve; se borra lo que pasó, los permisos y los contactos."), json::object()),
        una("auspicio_cero", traducir("oficio", "Pone su cuenta en cero, después de los ensayos. Sin id, la de todos."), {{"id", ""}}),
    });
}

} // namespace ba::oficio::agenda

// --- Lo que ve el programa ------------------------------------------------------------------
namespace ba::app::oficio {
namespace {
namespace ag = ba::oficio::agenda;

ag::Momento momento(const Momento& m) { return {m.ahoraMs, m.medianoche, m.grabaDesdeMs, m.grabaArchivo, m.transmiteDesdeMs}; }

json vacio() { return {{"charlas", json::array()}, {"auspiciantes", json::array()}, {"salaAlAire", ""}, {"nota", ""}}; }

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    json r = ag::aplicar(d, accion, a, momento(m));
    if (!r["ok"].get<bool>()) return r["error"].get<std::string>();
    d = std::move(r["datos"]);
    d["nota"] = r.value("nota", std::string()); // lo que hay que contar de la última acción
    return {};
}

json vista(const json& d, const Momento& m) {
    json v = ag::publico(d, momento(m));
    v["privado"] = ag::calcular(d, momento(m));
    return v;
}

/// El nombre de quien habla. Con dos salas a la vez y sin decir cuál se transmite no se pone
/// ninguno: un nombre equivocado es peor que ninguno.
json nombreEnPantalla(const json& v) {
    const json *habla = nullptr, &p = v["privado"];
    bool hubo = false;
    const std::string sala = texto(p, "salaAlAire");
    for (const json& c : p["charlas"]) {
        const std::string estado = texto(c, "estado");
        hubo = hubo || estado == "hecho" || estado == "actual";
        if (estado == "actual" && (v["actuales"].size() == 1 || texto(c, "sala") == sala)) habla = &c;
    }
    if (!hubo) return json::array(); // todavía no empezó: el gráfico es de quien lo esté usando
    if (habla == nullptr || texto(*habla, "quien").empty()) return json::array({{{"ocultar", "zocalo"}}});
    const json& nombres = (*habla)["nombres"];
    if (nombres.size() > 1) { // un panel: de a uno, y ninguno hasta que se elige
        const std::string quien = texto(p, "habla");
        const auto donde = std::find(nombres.begin(), nombres.end(), quien);
        if (quien.empty() || donde == nombres.end()) return json::array({{{"ocultar", "zocalo"}}});
        const std::vector<std::string> cargos = ag::cargosDe(*habla);
        const auto i = static_cast<std::size_t>(donde - nombres.begin());
        return json::array({{{"grafico", "zocalo"}, {"valores", {{"nombre", quien}, {"cargo", cargos.size() == nombres.size() ? cargos[i] : texto(*habla, "titulo")}}}}});
    }
    const std::string cargo = texto(*habla, "cargo");
    return json::array({{{"grafico", "zocalo"}, {"valores", {{"nombre", texto(*habla, "quien")}, {"cargo", cargo.empty() ? texto(*habla, "titulo") : cargo}}}}});
}

/// El nombre de quien habla y, si están en alguna escena, el programa y «ahora y después».
json rotulos(const json& v) {
    json r = nombreEnPantalla(v);
    if (const json p = ag::enPantalla(v["privado"]); p.is_object())
        for (const char* k : {"programa", "ahora"}) r.push_back({{"grafico", std::string("plugin-cartelera-") + k}, {"valores", p[k]}});
    if (!v["privado"]["auspiciantes"].empty()) r.push_back({{"grafico", "plugin-cartelera-auspiciantes"}, {"valores", ag::auspiciantesEnPantalla(v["privado"])}});
    return r;
}

json acciones() {
    json r = json::object();
    for (const json& a : ag::acciones()) {
        std::string t = texto(a, "que");
        for (const auto& [campo, que] : a["datos"].items()) t += "\n  " + campo + (que.get<std::string>().empty() ? "" : ": " + que.get<std::string>());
        r[texto(a, "accion")] = t;
    }
    return r;
}

json archivo(const json& d, const std::string& cual, const Momento& m) { return ag::archivo(d, cual, momento(m)); }

} // namespace
Oficio agenda() { return {"agenda", vacio, aplicar, vista, rotulos, acciones, "", archivo}; }
} // namespace ba::app::oficio
