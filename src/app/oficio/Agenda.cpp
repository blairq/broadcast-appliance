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

/// «HH:MM» en minutos, o -1.
int minutosDe(const std::string& hora) {
    int h = 0, m = 0;
    char sobra = 0;
    if (std::sscanf(hora.c_str(), "%2d:%2d%c", &h, &m, &sobra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}
std::string horaDe(int64_t minutos) {
    minutos = ((minutos % kMaxMinutos) + kMaxMinutos) % kMaxMinutos;
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", static_cast<int>(minutos / 60), static_cast<int>(minutos % 60));
    return b;
}
bool diaValido(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    char sobra = 0;
    return dia.size() == 10 && std::sscanf(dia.c_str(), "%4d-%2d-%2d%c", &a, &m, &d, &sobra) == 3 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

<<<<<<< HEAD
const std::set<std::string> kTipos = {"charla", "panel", "pausa", "apertura", "cierre"};
/// Lo que se puede escribir de una charla. Los estados y las horas reales, solo con sus acciones.
const std::vector<const char*> kTextos = {"titulo", "quien", "cargo", "sala", "dia", "hora", "tipo", "resumen", "idioma",
                                          "foto", "documento", "video", "laminas", "contacto", "nota"};
const std::vector<const char*> kNumeros = {"minutos", "preguntasMin", "minimo"};
const std::vector<const char*> kBanderas = {"fija", "distancia", "publicarDocumento", "publicarVideo"};

json charlaNueva() {
    json c = {{"id", ""}, {"tipo", "charla"}, {"minutos", 30}, {"preguntasMin", 0}, {"minimo", 0}, {"estado", "pendiente"},
              {"empezoMs", 0}, {"terminoMs", 0}, {"sumadoMin", 0}, {"recorteMin", 0}, {"prueba", "pendiente"}, {"pruebaNota", ""},
              {"grabaArchivo", ""}, {"grabaDesdeSeg", 0}, {"grabaHastaSeg", 0}};
    for (const char* k : kTextos)
        if (!c.contains(k)) c[k] = "";
    c["laminas"] = "falta";
    for (const char* k : kBanderas) c[k] = false;
    return c;
}

=======
bool esColor(const std::string& c) {
    return c.size() == 7 && c[0] == '#' && c.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
}

const std::set<std::string> kTipos = {"charla", "panel", "pausa", "apertura", "cierre"};
/// Lo que se puede escribir de una charla. Los estados y las horas reales, solo con sus acciones.
const std::vector<const char*> kTextos = {"titulo", "quien", "cargo", "sala", "dia", "hora", "tipo", "resumen", "idioma",
                                          "foto", "documento", "video", "laminas", "contacto", "nota"};
const std::vector<const char*> kNumeros = {"minutos", "preguntasMin", "minimo"};
const std::vector<const char*> kBanderas = {"fija", "distancia", "publicarDocumento", "publicarVideo"};

json charlaNueva() {
    json c = {{"id", ""}, {"tipo", "charla"}, {"minutos", 30}, {"preguntasMin", 0}, {"minimo", 0}, {"estado", "pendiente"},
              {"empezoMs", 0}, {"terminoMs", 0}, {"sumadoMin", 0}, {"recorteMin", 0}, {"prueba", "pendiente"}, {"pruebaNota", ""},
              {"grabaArchivo", ""}, {"grabaDesdeSeg", 0}, {"grabaHastaSeg", 0}};
    for (const char* k : kTextos)
        if (!c.contains(k)) c[k] = "";
    c["laminas"] = "falta";
    for (const char* k : kBanderas) c[k] = false;
    return c;
}

>>>>>>> origin/claude/project-thread-ef9bw1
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
    d["charlas"] = std::move(limpias);
    if (!d.contains("avisos") || !d["avisos"].is_object()) d["avisos"] = json::object();
<<<<<<< HEAD
=======
    json pantalla = {{"tema", ""}, {"temaVentana", ""}, {"destacado", ""}, {"fondo", ""}, {"sala", ""}}, papeles = {{"evento", ""}, {"firma", ""}, {"cargo", ""}, {"logo", ""}};
    for (auto& [clave, de] : {std::pair<const char*, json&>{"pantalla", pantalla}, {"papeles", papeles}}) {
        if (d.contains(clave) && d[clave].is_object()) de.update(d[clave]);
        d[clave] = de;
    }
>>>>>>> origin/claude/project-thread-ef9bw1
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

std::string agregar(json& charlas, const json& args, std::string* id) {
    json c = charlaNueva();
    if (const std::string e = escribir(c, conLugar(charlas, args)); !e.empty()) return e;
    *id = idNuevo(charlas, "c");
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

/// El programa pegado de una planilla: una charla por línea, «09:30; 30; Quién habla; Título; Cargo; Sala».
/// Una línea que es solo una fecha dice el día de las que siguen. Sin quién habla y sin preguntas, es una pausa.
std::string leerPrograma(const std::string& pegado, std::string dia, json* lista) {
    *lista = json::array();
    int n = 0;
    for (const std::string& linea : ba::app::oficio::lineas(pegado)) {
        ++n;
        const std::string sola = ba::app::oficio::recortar(linea);
        if (diaValido(sola)) {
            dia = sola;
            continue;
        }
        const std::vector<std::string> c = ba::app::oficio::columnas(linea);
        int minutos = 0;
        char sobra = 0;
        if (c.size() < 4 || minutosDe(c[0]) < 0 || std::sscanf(c[1].c_str(), "%d%c", &minutos, &sobra) != 1)
            return llenar(traducir("oficio", "Línea %1: va como «09:30; 30; Quién habla; Título; Cargo; Sala»."), {std::to_string(n)});
        if (dia.empty()) return traducir("oficio", "Falta el día: escribilo arriba de todo, como 2026-05-14.");
        json una = {{"dia", dia}, {"hora", c[0]}, {"minutos", minutos}, {"quien", c[2]}, {"titulo", c[3]}, {"tipo", c[2].empty() ? "pausa" : "charla"}};
        if (c.size() > 4) una["cargo"] = c[4];
        if (c.size() > 5) una["sala"] = c[5];
        lista->push_back(std::move(una));
    }
    return {};
}

<<<<<<< HEAD
=======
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

>>>>>>> origin/claude/project-thread-ef9bw1
/// Lo que ocupa la imagen un auspiciante hasta ahora, si está puesto.
void cerrarAuspicio(json& a, int64_t ahora) {
    const int64_t desde = numero(a, "desdeMs");
    if (desde > 0) a["segundos"] = numero(a, "segundos") + std::max<int64_t>(0, ahora - desde) / 1000;
    a["desdeMs"] = 0;
}

/// Su logo entra o sale de la imagen. Lo que ya está no se cuenta de nuevo.
void ponerAuspicio(json& a, bool va, int64_t ahora) {
    if (!va) return cerrarAuspicio(a, ahora);
    if (numero(a, "desdeMs") > 0) return;
    a["veces"] = numero(a, "veces") + 1;
    a["desdeMs"] = ahora;
}

/// En qué segundo de la grabación arranca la charla.
void anotarComienzo(json& c, const Momento& m) {
    const bool graba = m.grabaDesdeMs > 0 && !m.grabaArchivo.empty();
    c["grabaArchivo"] = graba ? m.grabaArchivo : std::string();
    c["grabaDesdeSeg"] = graba ? std::max<int64_t>(0, m.ahoraMs - m.grabaDesdeMs) / 1000 : 0;
    c["grabaHastaSeg"] = 0;
}
void cerrar(json& c, const Momento& m) {
    c["estado"] = "hecho";
    c["terminoMs"] = m.ahoraMs;
    if (m.grabaDesdeMs <= 0 || m.grabaArchivo.empty()) return; // se cortó la grabación: va hasta el final del archivo
    if (texto(c, "grabaArchivo").empty()) {                    // se empezó a grabar con la charla en curso
        c["grabaArchivo"] = m.grabaArchivo;
        c["grabaDesdeSeg"] = 0;
    }
    if (texto(c, "grabaArchivo") == m.grabaArchivo) c["grabaHastaSeg"] = std::max<int64_t>(0, m.ahoraMs - m.grabaDesdeMs) / 1000;
}

std::string reloj(int64_t seg) {
    char b[24];
    std::snprintf(b, sizeof b, "%02d:%02d:%02d", static_cast<int>(seg / 3600), static_cast<int>(seg / 60 % 60), static_cast<int>(seg % 60));
    return b;
}

<<<<<<< HEAD
=======
/// Los capítulos del video del día, como los lee YouTube: «0:00 Inicio», y uno por charla. Del último
/// archivo que se grabó. YouTube pide tres o más, cada uno de diez segundos por lo menos; si no, "".
std::string capitulos(const json& charlas) {
    std::string archivo;
    for (const json& c : charlas)
        if (!texto(c, "grabaArchivo").empty()) archivo = texto(c, "grabaArchivo");
    if (archivo.empty()) return {};
    std::map<int64_t, std::string> marcas;
    for (const json& c : charlas)
        if (texto(c, "grabaArchivo") == archivo)
            marcas[numero(c, "grabaDesdeSeg")] = texto(c, "titulo") + (texto(c, "quien").empty() ? "" : " - " + texto(c, "quien"));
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
    return cuantos >= 3 ? t : std::string();
}

>>>>>>> origin/claude/project-thread-ef9bw1
} // namespace

json calcular(const json& datos, const Momento& m) {
    json d = base(datos);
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

    for (json& c : charlas) {
        const std::string dia = texto(c, "dia"), sala = texto(c, "sala"), estado = texto(c, "estado");
        Fila& f = filas[{dia, sala}];
        const int64_t medianoche = m.medianoche ? m.medianoche(dia) : 0;
        const int64_t anunciada = medianoche + static_cast<int64_t>(std::max(0, minutosDe(texto(c, "hora")))) * kMinuto;
        const int64_t finAnunciado = anunciada + numero(c, "minutos") * kMinuto;
        int64_t inicio = anunciada, fin = anunciada + duraMs(c), faltan = 0;
        if (f.resumen.is_null())
            f.resumen = {{"dia", dia}, {"sala", sala}, {"atrasoMin", 0}, {"actual", ""}, {"sigue", ""}, {"finAnunciadoMs", 0}, {"finMs", 0}};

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
    // La fila que lleva la ventana: la de la sala que se transmite, con una charla en curso o, si
    // no, la primera de hoy en adelante a la que le quede algo.
    d["enCurso"] = nullptr;
    const std::string alAire = texto(d, "salaAlAire");
    for (const bool conCharla : {true, false})
        for (const json& f : d["filas"]) {
            if (!d["enCurso"].is_null() || (!alAire.empty() && texto(f, "sala") != alAire)) continue;
            const bool paso = m.medianoche && m.medianoche(texto(f, "dia")) + kDia <= m.ahoraMs;
            if (conCharla ? !texto(f, "actual").empty() : !texto(f, "sigue").empty() && !paso) d["enCurso"] = f;
        }
<<<<<<< HEAD
=======
    d["capitulos"] = capitulos(charlas);
>>>>>>> origin/claude/project-thread-ef9bw1
    d["actual"] = actuales.empty() ? json(nullptr) : actuales.front();
    d["actuales"] = std::move(actuales);
    for (json& a : d["auspiciantes"]) {
        const int64_t desde = numero(a, "desdeMs");
        a["total"] = numero(a, "segundos") + (desde > 0 ? std::max<int64_t>(0, m.ahoraMs - desde) / 1000 : 0);
    }
    return d;
}

<<<<<<< HEAD
=======
json enPantalla(const json& d) {
    const json& como = d["pantalla"];
    const json* fila = d["enCurso"].is_object() ? &d["enCurso"] : nullptr;
    if (const std::string sala = texto(como, "sala"); !sala.empty()) {
        fila = nullptr;
        for (const json& f : d["filas"]) // la de hoy en esa sala; si no quedan, ninguna
            if (fila == nullptr && texto(f, "sala") == sala && (!texto(f, "actual").empty() || !texto(f, "sigue").empty())) fila = &f;
    }
    if (fila == nullptr) return nullptr;
    const std::string sala = texto(*fila, "sala");
    std::string programa, ahora, despues, titulo = sala.empty() ? traducir("oficio", "Programa") : sala;
    bool enPausa = false;
    for (const json& c : d["charlas"]) {
        if (!mismaFila(c, *fila)) continue;
        const std::string estado = texto(c, "estado"), hora = texto(c, "horaEstimada");
        if (estado == "hecho") continue;
        programa += renglon(hora, c, estado == "actual" ? "ahora" : estado == "cancelada" ? "cancelada" : esPausa(c) ? "pausa" : "") + "\n";
        if (estado == "actual") {
            enPausa = esPausa(c);
            ahora = renglon(traducir("oficio", "Ahora"), c);
        } else if (estado == "pendiente" && despues.empty()) {
            despues = renglon(hora, c);
            if (enPausa) titulo = llenar(traducir("oficio", "Volvemos a las %1"), {hora});
        }
    }
    const std::string tema = texto(como, "tema").empty() ? texto(como, "temaVentana") : texto(como, "tema");
    const json aspecto = {{"tema", tema}, {"destacado", texto(como, "destacado")}, {"fondo", texto(como, "fondo")}};
    json todo = {{"titulo", titulo}, {"programa", programa}}, franja = {{"ahora", ahora}, {"despues", despues}};
    todo.update(aspecto);
    franja.update(aspecto);
    return {{"programa", std::move(todo)}, {"ahora", std::move(franja)}};
}

>>>>>>> origin/claude/project-thread-ef9bw1
json publico(const json& datos, const Momento& m) {
    const json d = calcular(datos, m);
    json out = {{"charlas", json::array()}, {"auspiciantes", json::array()}, {"actual", d["actual"]}, {"actuales", d["actuales"]}, {"avisos", d["avisos"]}};
    for (const json& c : d["charlas"]) {
        json p = json::object();
        for (const char* k : {"id", "tipo", "titulo", "quien", "cargo", "sala", "dia", "hora", "minutos", "preguntasMin", "estado", "fija",
                              "distancia", "empezoMs", "terminoMs", "inicioMs", "finMs", "preguntasMs", "terminaMs", "horaEstimada",
                              "atrasoMin", "sumadoMin", "resumen", "idioma", "foto", "video"})
            p[k] = c.value(k, json(nullptr));
        p["documento"] = cierto(c, "publicarDocumento") ? texto(c, "documento") : std::string();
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
    json& auspiciantes = d["auspiciantes"];
    const json args = pedido.is_object() ? pedido : json::object();
    std::string id, nota;
    const auto noEsta = [] { return error(traducir("oficio", "No encontré esa charla.")); };

    if (accion == "agregar") {
        if (const std::string e = agregar(charlas, args, &id); !e.empty()) return error(e);
    } else if (accion == "cargar") {
        json lista = args.value("charlas", json::array());
        if (const std::string pegado = texto(args, "texto"); !pegado.empty()) {
            if (const std::string e = leerPrograma(pegado, texto(args, "dia"), &lista); !e.empty()) return error(e);
        }
        if (!lista.is_array() || lista.empty()) return error(traducir("oficio", "Falta la lista de charlas."));
        if (cierto(args, "reemplazar")) {
            if (std::any_of(charlas.begin(), charlas.end(), [](const json& c) { return texto(c, "estado") == "actual"; }))
                return error(traducir("oficio", "Hay una charla en curso: terminala antes de reemplazar la agenda."));
            charlas = json::array();
        }
        for (std::size_t i = 0; i < lista.size(); ++i)
            if (const std::string e = lista[i].is_object() ? agregar(charlas, lista[i], &id) : traducir("oficio", "Falta el título."); !e.empty())
                return error(llenar(traducir("oficio", "Charla %1: %2"), {std::to_string(i + 1), e}));
        id.clear();
    } else if (accion == "cambiar") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        id = texto(*c, "id");
        if (const std::string e = escribir(*c, args); !e.empty()) return error(e);
        ordenar(charlas);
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
        json* c = cual(charlas, args, "pendiente");
        if (c == nullptr) return noEsta();
        if (texto(*c, "estado") == "actual") return error(traducir("oficio", "Esa charla ya empezó."));
        for (json& otra : charlas)
            if (texto(otra, "estado") == "actual" && texto(otra, "sala") == texto(*c, "sala"))
                cerrar(otra, m);
        id = texto(*c, "id");
        (*c)["estado"] = "actual";
        (*c)["empezoMs"] = m.ahoraMs;
        (*c)["terminoMs"] = 0;
        anotarComienzo(*c, m);
        d["avisos"].erase(texto(*c, "sala")); // era para quien hablaba antes
    } else if (accion == "terminar") {
        json* c = cual(charlas, args, "actual");
        if (c == nullptr || texto(*c, "estado") != "actual") return error(traducir("oficio", "No hay ninguna charla en curso."));
        id = texto(*c, "id");
        cerrar(*c, m);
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
        } else {
            (*c)["estado"] = "pendiente";
            (*c)["empezoMs"] = 0;
        }
        (*c)["terminoMs"] = 0;
    } else if (accion == "cancelar") {
        json* c = buscar(charlas, texto(args, "id"));
        if (c == nullptr) return noEsta();
        if (texto(*c, "estado") == "actual") return error(traducir("oficio", "Está en curso: terminala primero."));
        id = texto(*c, "id");
        (*c)["estado"] = "cancelada";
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
        d["salaAlAire"] = texto(args, "sala");
<<<<<<< HEAD
=======
    } else if (accion == "pantalla" || accion == "papeles") { // cómo se ve la cartelera; quién firma los certificados
        json& de = d[accion];
        for (auto& [clave, valor] : de.items()) {
            if (!args.contains(clave)) continue;
            const std::string v = ba::app::oficio::recortar(texto(args, clave.c_str()));
            if ((clave == "destacado" || clave == "fondo") && !v.empty() && !esColor(v)) return error(traducir("oficio", "El color va como #ff8261."));
            valor = v;
        }
>>>>>>> origin/claude/project-thread-ef9bw1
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
        ponerAuspicio(*a, args.contains("puesto") ? cierto(args, "puesto") : numero(*a, "desdeMs") <= 0, m.ahoraMs);
    } else if (accion == "auspicio_escena") { // la escena que ve el público; vacía, ninguna
        const std::string escena = texto(args, "escena");
        for (json& a : auspiciantes)
            if (const std::string suya = texto(a, "escena"); !suya.empty()) ponerAuspicio(a, suya == escena, m.ahoraMs);
    } else {
        return error(llenar(traducir("oficio", "No conozco la acción «%1»."), {accion}));
    }

    json r = {{"ok", true}, {"datos", std::move(d)}};
    if (!id.empty()) r["id"] = id;
    if (!nota.empty()) r["nota"] = nota;
    return r;
}

json archivo(const json& datos, const std::string& cual, const Momento& m) {
    const json d = calcular(datos, m);
    std::string t;
    if (cual == "auspiciantes") {
        for (const json& a : d["auspiciantes"])
            t += llenar(traducir("oficio", "%1: %2 veces, %3 en pantalla"),
                        {texto(a, "nombre"), std::to_string(numero(a, "veces")), reloj(numero(a, "total"))}) + "\n";
        return t.empty() ? json(nullptr) : json{{"nombre", "auspiciantes.txt"}, {"texto", t}};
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
        {"contacto", traducir("oficio", "privado")}, {"nota", traducir("oficio", "privado")}};
    json conId = ficha;
    conId["id"] = charla;
    return json::array({
        una("agregar", traducir("oficio", "Suma una charla o una pausa. Sin hora, va después de la última de su sala."), ficha),
        una("cargar", traducir("oficio", "Carga el programa entero de una vez."),
            {{"charlas", traducir("oficio", "una lista con los campos de agregar")},
             {"texto", traducir("oficio", "o una por línea: hora; minutos; quién habla; título; cargo; sala. Una línea con la fecha dice el día")}, {"dia", "YYYY-MM-DD"}, {"reemplazar", traducir("oficio", "true borra el programa de antes")}}),
        una("cambiar", traducir("oficio", "Cambia algo de una charla."), conId),
        una("quitar", traducir("oficio", "La saca del programa."), {{"id", charla}}),
        una("mover", traducir("oficio", "La cambia de lugar con la de al lado."), {{"id", charla}, {"pasos", "-1 | 1"}}),
        una("empezar", traducir("oficio", "Arranca su reloj y termina la que estaba en esa sala. Sin id, la que sigue."), {{"id", charla}, {"sala", sala}}),
        una("terminar", traducir("oficio", "Termina la charla en curso."), {{"id", charla}, {"sala", sala}}),
        una("volver", traducir("oficio", "Deshace un «empezar» o un «terminar» tocado por error."), {{"id", charla}}),
        una("cancelar", traducir("oficio", "La deja en el programa como cancelada."), {{"id", charla}}),
        una("sumar", traducir("oficio", "Le da minutos a la charla en curso, o le saca con un número negativo."), {{"id", charla}, {"minutos", "5"}}),
        una("recuperar", traducir("oficio", "Acorta las preguntas de las que vienen para recuperar el atraso."),
            {{"sala", sala}, {"dia", "YYYY-MM-DD"}, {"minutos", traducir("oficio", "sin esto, todo el atraso")}}),
        una("soltar", traducir("oficio", "Devuelve los minutos que sacó recuperar."), json::object()),
        una("al_aire", traducir("oficio", "Con dos salas a la vez, cuál se transmite: de ahí sale el nombre en pantalla."), {{"sala", sala}}),
<<<<<<< HEAD
=======
        una("pantalla", traducir("oficio", "Cómo se ve la cartelera (el programa en la imagen): su tema, sus colores y de qué sala es. Vacío, como la ventana."),
            {{"tema", "escenario | auditorio | neon | papel"}, {"destacado", "#ff8261"}, {"fondo", "#05262c"}, {"sala", sala}}),
        una("papeles", traducir("oficio", "Lo que dicen las credenciales y los certificados."),
            {{"evento", traducir("oficio", "el nombre del evento")}, {"firma", traducir("oficio", "quién firma los certificados")}, {"cargo", ""}, {"logo", traducir("oficio", "un PNG o JPG de esta computadora")}}),
>>>>>>> origin/claude/project-thread-ef9bw1
        una("avisar", traducir("oficio", "Muestra un mensaje corto en el reloj del orador. Lo puede leer cualquiera que abra el reloj. Vacío, lo saca."), {{"sala", sala}, {"texto", traducir("oficio", "pocas palabras")}}),
        una("prueba", traducir("oficio", "Anota cómo salió la prueba con un orador."), {{"id", charla}, {"prueba", "ok | problema | pendiente"}, {"nota", traducir("oficio", "privado")}}),
        una("auspiciante", traducir("oficio", "Suma o cambia un auspiciante."), {{"id", traducir("oficio", "solo para cambiarlo")}, {"nombre", ""}, {"enlace", ""}, {"logo", ""},
             {"escena", traducir("oficio", "la escena donde se ve su logo: con eso se cuenta solo")}}),
        una("auspiciante_quitar", traducir("oficio", "Saca un auspiciante."), {{"id", ""}}),
        una("auspicio", traducir("oficio", "Anota que su logo entró o salió de pantalla, para contar veces y tiempo."), {{"id", ""}, {"puesto", "true | false"}}),
    });
}

} // namespace ba::oficio::agenda

// --- Lo que ve el programa ------------------------------------------------------------------
namespace ba::app::oficio {
namespace {
namespace ag = ba::oficio::agenda;

ag::Momento momento(const Momento& m) { return {m.ahoraMs, m.medianoche, m.grabaDesdeMs, m.grabaArchivo}; }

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
<<<<<<< HEAD
json rotulos(const json& v) {
=======
json nombreEnPantalla(const json& v) {
>>>>>>> origin/claude/project-thread-ef9bw1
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
    const std::string cargo = texto(*habla, "cargo");
    return json::array({{{"grafico", "zocalo"}, {"valores", {{"nombre", texto(*habla, "quien")}, {"cargo", cargo.empty() ? texto(*habla, "titulo") : cargo}}}}});
}

<<<<<<< HEAD
=======
/// El nombre de quien habla y, si están en alguna escena, el programa y «ahora y después».
json rotulos(const json& v) {
    json r = nombreEnPantalla(v);
    if (const json p = ag::enPantalla(v["privado"]); p.is_object())
        for (const char* k : {"programa", "ahora"}) r.push_back({{"grafico", std::string("plugin-cartelera-") + k}, {"valores", p[k]}});
    return r;
}

>>>>>>> origin/claude/project-thread-ef9bw1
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
