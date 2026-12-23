// ============================================================================
// src/app/oficio/Agenda.cpp — ver Agenda.hpp
// ============================================================================
#include "oficio/Agenda.hpp"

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

const std::set<std::string> kTipos = {"charla", "panel", "pausa", "apertura", "cierre"};
/// Lo que se puede escribir de una charla. Los estados y las horas reales, solo con sus acciones.
const std::vector<const char*> kTextos = {"titulo", "quien", "cargo", "sala", "dia", "hora", "tipo", "resumen", "idioma",
                                          "foto", "documento", "video", "laminas", "contacto", "nota"};
const std::vector<const char*> kNumeros = {"minutos", "preguntasMin", "minimo"};
const std::vector<const char*> kBanderas = {"fija", "distancia", "publicarDocumento"};

json charlaNueva() {
    json c = {{"id", ""}, {"tipo", "charla"}, {"minutos", 30}, {"preguntasMin", 0}, {"minimo", 0}, {"estado", "pendiente"},
              {"empezoMs", 0}, {"terminoMs", 0}, {"sumadoMin", 0}, {"recorteMin", 0}, {"prueba", "pendiente"}, {"pruebaNota", ""}};
    for (const char* k : kTextos)
        if (!c.contains(k)) c[k] = "";
    c["laminas"] = "falta";
    for (const char* k : kBanderas) c[k] = false;
    return c;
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
    d["charlas"] = std::move(limpias);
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

/// Lo que ocupa la imagen un auspiciante hasta ahora, si está puesto.
void cerrarAuspicio(json& a, int64_t ahora) {
    const int64_t desde = numero(a, "desdeMs");
    if (desde > 0) a["segundos"] = numero(a, "segundos") + std::max<int64_t>(0, ahora - desde) / 1000;
    a["desdeMs"] = 0;
}

} // namespace

json calcular(const json& datos, const Momento& m) {
    json d = base(datos);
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
            f.resumen = {{"dia", dia}, {"sala", sala}, {"atrasoMin", 0}, {"sigue", ""}, {"finAnunciadoMs", 0}, {"finMs", 0}};

        if (estado == "hecho" || estado == "actual") {
            inicio = numero(c, "empezoMs", anunciada);
            fin = inicio + duraMs(c);
            c["preguntasMs"] = preguntasDe(c) > 0 ? fin - preguntasDe(c) * kMinuto : 0;
            c["terminaMs"] = fin; // lo que marca el reloj del orador
            if (estado == "hecho") fin = numero(c, "terminoMs", fin);
            else {
                actuales.push_back(c["id"]);
                fin = std::max(fin, m.ahoraMs); // se pasó: lo que sigue se corre
            }
        } else if (estado == "pendiente") {
            int64_t desde = std::max(anunciada, f.libreMs);
            // Ya es la hora y nadie la empezó: a esta altura, es desde ahora (solo en su día).
            if (!f.esperando && m.ahoraMs > desde && m.ahoraMs < medianoche + kDia) desde = m.ahoraMs;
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
    d["actual"] = actuales.empty() ? json(nullptr) : actuales.front();
    d["actuales"] = std::move(actuales);
    for (json& a : d["auspiciantes"]) {
        const int64_t desde = numero(a, "desdeMs");
        a["total"] = numero(a, "segundos") + (desde > 0 ? std::max<int64_t>(0, m.ahoraMs - desde) / 1000 : 0);
    }
    return d;
}

json publico(const json& datos, const Momento& m) {
    const json d = calcular(datos, m);
    json out = {{"charlas", json::array()}, {"auspiciantes", json::array()}, {"actual", d["actual"]}, {"actuales", d["actuales"]}};
    for (const json& c : d["charlas"]) {
        json p = json::object();
        for (const char* k : {"id", "tipo", "titulo", "quien", "cargo", "sala", "dia", "hora", "minutos", "preguntasMin", "estado", "fija",
                              "distancia", "empezoMs", "terminoMs", "inicioMs", "finMs", "preguntasMs", "terminaMs", "horaEstimada",
                              "atrasoMin", "sumadoMin", "resumen", "idioma", "foto", "video"})
            p[k] = c.value(k, json(nullptr));
        p["documento"] = cierto(c, "publicarDocumento") ? texto(c, "documento") : std::string();
        out["charlas"].push_back(std::move(p));
    }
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
        const json lista = args.value("charlas", json::array());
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
            if (texto(otra, "estado") == "actual" && texto(otra, "sala") == texto(*c, "sala")) {
                otra["estado"] = "hecho";
                otra["terminoMs"] = m.ahoraMs;
            }
        id = texto(*c, "id");
        (*c)["estado"] = "actual";
        (*c)["empezoMs"] = m.ahoraMs;
        (*c)["terminoMs"] = 0;
    } else if (accion == "terminar") {
        json* c = cual(charlas, args, "actual");
        if (c == nullptr || texto(*c, "estado") != "actual") return error(traducir("oficio", "No hay ninguna charla en curso."));
        id = texto(*c, "id");
        (*c)["estado"] = "hecho";
        (*c)["terminoMs"] = m.ahoraMs;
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
            auspiciantes.push_back({{"id", idNuevo(auspiciantes, "a")}, {"nombre", ""}, {"enlace", ""}, {"logo", ""},
                                    {"veces", 0}, {"segundos", 0}, {"desdeMs", 0}});
            a = &auspiciantes.back();
        }
        for (const char* k : {"nombre", "enlace", "logo"})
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
        const bool estaba = numero(*a, "desdeMs") > 0, va = args.contains("puesto") ? cierto(args, "puesto") : !estaba;
        if (va && !estaba) {
            (*a)["veces"] = numero(*a, "veces") + 1;
            (*a)["desdeMs"] = m.ahoraMs;
        } else if (!va) {
            cerrarAuspicio(*a, m.ahoraMs);
        }
    } else {
        return error(llenar(traducir("oficio", "No conozco la acción «%1»."), {accion}));
    }

    json r = {{"ok", true}, {"datos", std::move(d)}};
    if (!id.empty()) r["id"] = id;
    if (!nota.empty()) r["nota"] = nota;
    return r;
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
        {"laminas", "falta | recibida | probada | sin"}, {"video", traducir("oficio", "el enlace al video de la charla")},
        {"contacto", traducir("oficio", "privado")}, {"nota", traducir("oficio", "privado")}};
    json conId = ficha;
    conId["id"] = charla;
    return json::array({
        una("agregar", traducir("oficio", "Suma una charla o una pausa. Sin hora, va después de la última de su sala."), ficha),
        una("cargar", traducir("oficio", "Carga el programa entero de una vez."),
            {{"charlas", traducir("oficio", "una lista con los campos de agregar")}, {"reemplazar", traducir("oficio", "true borra el programa de antes")}}),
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
        una("prueba", traducir("oficio", "Anota cómo salió la prueba con un orador."), {{"id", charla}, {"prueba", "ok | problema | pendiente"}, {"nota", traducir("oficio", "privado")}}),
        una("auspiciante", traducir("oficio", "Suma o cambia un auspiciante."), {{"id", traducir("oficio", "solo para cambiarlo")}, {"nombre", ""}, {"enlace", ""}, {"logo", ""}}),
        una("auspiciante_quitar", traducir("oficio", "Saca un auspiciante."), {{"id", ""}}),
        una("auspicio", traducir("oficio", "Anota que su logo entró o salió de pantalla, para contar veces y tiempo."), {{"id", ""}, {"puesto", "true | false"}}),
    });
}

} // namespace ba::oficio::agenda
