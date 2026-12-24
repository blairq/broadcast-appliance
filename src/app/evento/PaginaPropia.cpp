// SPDX-License-Identifier: GPL-2.0-or-later
// src/app/evento/PaginaPropia.cpp — ver PaginaPropia.hpp
#include "evento/PaginaPropia.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/ArchivoConfig.hpp"
#include "persist/Escritor.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <system_error>
#include <vector>

namespace ba::evento {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

fs::path& carpetaRef() {
    static fs::path p;
    return p;
}

std::vector<std::string> partir(const std::string& ruta) {
    std::vector<std::string> v;
    std::size_t ini = 0;
    for (std::size_t p = ruta.find('.'); p != std::string::npos; p = ruta.find('.', ini)) {
        v.push_back(ruta.substr(ini, p - ini));
        ini = p + 1;
    }
    v.push_back(ruta.substr(ini));
    return v;
}

/// El valor vacío del mismo tipo: la página lee «no hay», no un campo que falta.
json vacioComo(const json& v) {
    if (v.is_array()) return json::array();
    if (v.is_string()) return "";
    if (v.is_boolean()) return false;
    if (v.is_number()) return 0;
    return nullptr;
}

/// Vacía en `j` lo que nombra la ruta.
void vaciar(json& j, const std::vector<std::string>& ruta, std::size_t i = 0) {
    if (i >= ruta.size()) return;
    if (ruta[i] == "*") {
        if (!j.is_array()) return;
        for (json& x : j) {
            if (i + 1 == ruta.size()) x = vacioComo(x);
            else vaciar(x, ruta, i + 1);
        }
        return;
    }
    if (!j.is_object()) return;
    const auto it = j.find(ruta[i]);
    if (it == j.end()) return;
    if (i + 1 == ruta.size()) *it = vacioComo(*it);
    else vaciar(*it, ruta, i + 1);
}

enum class Campo { Texto, Parrafo, Enlace, Archivo };
struct Def {
    const char* clave;
    Campo tipo;
};
/// Los campos sueltos de la ficha.
constexpr Def kSueltos[] = {{"presenta", Campo::Texto},   {"organiza", Campo::Texto},  {"detalle", Campo::Texto},
                            {"presentacion", Campo::Parrafo}, {"lugar", Campo::Texto}, {"direccion", Campo::Texto},
                            {"mapa", Campo::Enlace},      {"contacto", Campo::Texto},  {"colaborarTexto", Campo::Parrafo},
                            {"colaborarDato", Campo::Texto}, {"colaborarEnlace", Campo::Enlace}};
/// Las listas y lo que lleva cada elemento.
const std::map<std::string, std::vector<Def>>& listas() {
    static const std::map<std::string, std::vector<Def>> k = {
        {"avisos", {{"titulo", Campo::Texto}, {"texto", Campo::Parrafo}}},
        {"proximos", {{"titulo", Campo::Texto}, {"detalle", Campo::Texto}, {"dia", Campo::Texto}, {"hora", Campo::Texto}}},
        {"anteriores", {{"titulo", Campo::Texto}, {"detalle", Campo::Texto}, {"dia", Campo::Texto}, {"enlace", Campo::Enlace}}},
        {"enlaces", {{"titulo", Campo::Texto}, {"detalle", Campo::Texto}, {"enlace", Campo::Enlace}}},
        {"personas", {{"nombre", Campo::Texto}, {"cargo", Campo::Texto}, {"texto", Campo::Parrafo}, {"foto", Campo::Archivo}}},
        {"auspiciantes", {{"nombre", Campo::Texto}, {"enlace", Campo::Enlace}, {"foto", Campo::Archivo}}},
        {"fotos", {{"texto", Campo::Texto}, {"foto", Campo::Archivo}}},
        {"pasos", {{"titulo", Campo::Texto}, {"texto", Campo::Parrafo}}},
    };
    return k;
}

/// Un nombre suelto de imagen de la carpeta Web/ (sin carpetas).
bool archivoValido(const std::string& s) {
    if (s.empty() || s.size() > 120 || s.front() == '.' || s.find_first_of("/\\:?#%") != std::string::npos) return false;
    std::string b = s;
    for (char& c : b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char* e : {".jpg", ".jpeg", ".png", ".webp"})
        if (b.ends_with(e)) return true;
    return false;
}

bool valido(Campo t, const std::string& s) {
    if (s.empty()) return false;
    switch (t) {
        case Campo::Texto: return s.size() <= 400;
        case Campo::Parrafo: return s.size() <= 6000;
        case Campo::Enlace: return s.size() <= 1000 && (s.rfind("https://", 0) == 0 || s.rfind("http://", 0) == 0);
        case Campo::Archivo: return archivoValido(s);
    }
    return false;
}

fs::path archivoDe(const fs::path& carpetaEvento) { return carpetaEvento / "pagina.json"; }

/// Qué guardan las reglas con la clave: nada, claves enteras o solo partes del oficio.
enum class Reserva { Nada, Entera, Parte };
/// Se lee una vez y se olvida al cambiar de carpeta.
std::optional<Reserva>& reservaRef() {
    static std::optional<Reserva> r;
    return r;
}

} // namespace

void setCarpetaPropia(const fs::path& dir) {
    carpetaRef() = dir;
    reservaRef().reset();
}

namespace {
/// Una parte del oficio («oficio.datos.x»), y no una clave de arriba.
bool esParte(const std::vector<std::string>& ruta) { return ruta.size() > 1 && ruta[0] == "oficio"; }
bool soloPartes(const json& conClave) {
    return !conClave.empty() &&
           std::all_of(conClave.begin(), conClave.end(), [](const json& x) { return esParte(partir(x.get<std::string>())); });
}
Reserva reserva() {
    if (!reservaRef()) {
        const json c = reglasPropias().value("con_clave", json::array());
        reservaRef() = soloPartes(c) ? Reserva::Parte : c.empty() ? Reserva::Nada : Reserva::Entera;
    }
    return *reservaRef();
}
} // namespace

bool reservaConClave() { return reserva() == Reserva::Entera; }
bool sumaConClave() { return reserva() == Reserva::Parte; }
fs::path carpetaPropia() { return carpetaRef(); }

bool hayPaginaPropia() {
    std::error_code ec;
    return !carpetaRef().empty() && fs::is_regular_file(carpetaRef() / "portada.html", ec);
}

bool ocultaEnLaPagina(const std::string& ruta) {
    std::string error;
    const json r = reglasPropias(&error);
    if (!error.empty()) return true;
    const json ocultar = r.value("ocultar", json::array());
    return std::any_of(ocultar.begin(), ocultar.end(), [&](const json& x) {
        const std::string o = x.is_string() ? x.get<std::string>() : std::string();
        return !o.empty() && (ruta == o || ruta.rfind(o + ".", 0) == 0);
    });
}

json reglasPropias(std::string* error) {
    if (!hayPaginaPropia()) return json::object();
    std::string texto;
    json j;
    if (ba::persist::leerArchivo(carpetaRef() / "reglas.json", texto)) j = json::parse(texto, nullptr, false);
    const auto lista = [&](const char* k) {
        if (!j.is_object() || !j.contains(k) || !j[k].is_array()) return false;
        for (const json& x : j[k])
            if (!x.is_string() || x.get<std::string>().empty()) return false;
        return true;
    };
    if (lista("ocultar") && lista("con_clave")) return j;
    if (error) *error = ba::i18n::traducir("evento", "no se pudieron leer las reglas de la página (reglas.json)");
    return json::object();
}

Recorte recortar(const json& estado, const json& reglas, bool privada) {
    Recorte r;
    r.publico = estado;
    if (!reglas.is_object()) return r;
    for (const json& x : reglas.value("ocultar", json::array())) vaciar(r.publico, partir(x.get<std::string>()));
    // Lo reservado sale de lo que ya quedó sin lo oculto: con la clave tampoco se ve.
    const json conClave = reglas.value("con_clave", json::array());
    r.parte = !privada && soloPartes(conClave);
    const json entero = r.publico;
    for (const json& x : conClave) {
        std::vector<std::string> ruta = partir(x.get<std::string>());
        if (!esParte(ruta)) ruta.resize(1); // de lo demás, entero: la sala mira si está la clave
        if (!entero.is_object() || !entero.contains(ruta[0])) continue;
        const json antes = r.publico[ruta[0]];
        vaciar(r.publico, ruta);
        if (ruta.size() == 1 || r.publico[ruta[0]] != antes) r.reservado[ruta[0]] = entero[ruta[0]];
    }
    if (privada && r.publico.is_object()) {
        // Lo que la sala y la página necesitan antes de tener la clave: no dice de qué evento se trata.
        static const std::set<std::string> kTecnico = {"estado", "idioma", "huso", "tema", "color", "barra", "pagina",
                                                       "aire", "version", "ahoraMs", "participacion", "inscripcion"};
        for (auto it = r.publico.begin(); it != r.publico.end(); ++it) {
            if (kTecnico.count(it.key())) continue;
            if (!r.reservado.contains(it.key())) r.reservado[it.key()] = it.value();
            it.value() = vacioComo(it.value());
        }
        r.publico["privada"] = true;
    }
    return r;
}

void sacarSinPermiso(json& estado, json& archivos) {
    if (!estado.is_object() || !estado.contains("oficio") || !estado["oficio"].is_object()) return;
    json& oficio = estado["oficio"];
    if (!oficio.contains("datos") || !oficio["datos"].is_object() || !oficio["datos"].contains("sinPublicar")) return;
    const json ids = oficio["datos"]["sinPublicar"];
    oficio["datos"].erase("sinPublicar");
    if (!ids.is_array()) return;
    json quedan = json::array();
    for (const json& d : estado.value("documentos", json::array()))
        if (std::find(ids.begin(), ids.end(), d.value("id", json())) == ids.end()) quedan.push_back(d);
    estado["documentos"] = std::move(quedan);
    for (const json& id : ids)
        if (id.is_string() && archivos.is_object()) archivos.erase(id.get<std::string>());
}

json limpiarFicha(const json& ficha) {
    json out = json::object();
    if (!ficha.is_object()) return out;
    const auto pasar = [](const json& de, json& a, const Def& d) {
        const auto it = de.find(d.clave);
        if (it != de.end() && it->is_string() && valido(d.tipo, it->get_ref<const std::string&>())) a[d.clave] = *it;
    };
    for (const Def& d : kSueltos) pasar(ficha, out, d);
    for (const auto& [clave, campos] : listas()) {
        const auto it = ficha.find(clave);
        if (it == ficha.end() || !it->is_array()) continue;
        json l = json::array();
        for (const json& x : *it) {
            if (!x.is_object() || l.size() >= 200) continue;
            json e = json::object();
            for (const Def& d : campos) pasar(x, e, d);
            // El primero dice qué es (el título, el nombre); una foto alcanza con el archivo.
            if (e.contains(campos.front().clave) || e.contains("foto")) l.push_back(std::move(e));
        }
        if (!l.empty()) out[clave] = std::move(l);
    }
    return out;
}

json leerFicha(const fs::path& carpetaEvento) {
    return limpiarFicha(ba::persist::leerJson(archivoDe(carpetaEvento))); // lo encolado cuenta
}

std::string cambiarFicha(const fs::path& carpetaEvento, const json& campos) {
    if (!campos.is_object()) return ba::i18n::traducir("evento", "la ficha de la página va como un objeto");
    json f = leerFicha(carpetaEvento);
    for (auto it = campos.begin(); it != campos.end(); ++it) {
        bool conocido = listas().count(it.key()) > 0;
        for (const Def& d : kSueltos) conocido = conocido || it.key() == d.clave;
        if (!conocido) return ba::i18n::llenar(ba::i18n::traducir("evento", "la ficha de la página no tiene «%1»"), {it.key()});
        if (it->is_null() || it->empty() || (it->is_string() && it->get_ref<const std::string&>().empty())) {
            f.erase(it.key());
            continue;
        }
        const json limpio = limpiarFicha(json{{it.key(), *it}});
        if (!limpio.contains(it.key()) || (it->is_array() && limpio[it.key()].size() != it->size()))
            return ba::i18n::llenar(ba::i18n::traducir("evento", "«%1» no se entiende: mirá los campos y que los enlaces empiecen con https://"), {it.key()});
        f[it.key()] = limpio[it.key()];
    }
    ba::persist::guardarJsonEnCola(archivoDe(carpetaEvento), f, 2);
    return {};
}

} // namespace ba::evento
