// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Cuerpo.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <sstream>
#include <vector>

namespace ba::app::asamblea {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

/// Minúsculas y sin tildes (UTF-8 de las vocales acentuadas y la ñ), para comparar.
std::string plano(std::string s) {
    static const std::pair<const char*, const char*> kTildes[] = {
        {"á", "a"}, {"é", "e"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"}, {"ü", "u"}, {"ñ", "n"},
        {"Á", "a"}, {"É", "e"}, {"Í", "i"}, {"Ó", "o"}, {"Ú", "u"}, {"Ü", "u"}, {"Ñ", "n"}};
    for (const auto& [a, b] : kTildes)
        for (size_t i = 0; (i = s.find(a, i)) != std::string::npos;) s.replace(i, std::string(a).size(), b);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    // Sin espacios de los costados.
    const auto b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
}

std::string ahoraIso() {
    const std::time_t t = std::time(nullptr);
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&t));
    return b;
}

/// Una línea de CSV en campos (comillas dobles, separador `sep`).
std::vector<std::string> campos(const std::string& linea, char sep) {
    std::vector<std::string> out;
    std::string cur;
    bool entre = false;
    for (size_t i = 0; i < linea.size(); ++i) {
        const char c = linea[i];
        if (entre) {
            if (c == '"' && i + 1 < linea.size() && linea[i + 1] == '"') cur += '"', ++i;
            else if (c == '"') entre = false;
            else cur += c;
        } else if (c == '"') {
            entre = true;
        } else if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else if (c != '\r') {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

// (preset_ptz no: es la toma de la banca, ver Cuerpo::guardar.)
// `prueba`: lo creó la «Prueba de asamblea» (Cuerpo::esDePrueba); la interfaz no lo edita.
const char* kCampos[] = {"persona_id", "nombre",    "cargo_oficial", "bloque", "distrito", "banca",
                         "foto",       "microfono", "dcn_unidad",    "prioridad", "prueba",
                         "de_microfono"};

} // namespace

std::string Cuerpo::normalizar(const std::string& s) { return plano(s); }

Cuerpo::Cuerpo(fs::path config) : archivo_(std::move(config)) {
    const json j = config::leerObjeto(archivo_);
    datos_ = !j.empty() ? j : json{{"nombre", ""}, {"integrantes", json::array()}};
    if (!datos_.contains("integrantes") || !datos_["integrantes"].is_array()) datos_["integrantes"] = json::array();
    if (!datos_.contains("tomas") || !datos_["tomas"].is_object()) datos_["tomas"] = json::object();
    // Antes la toma era de la persona: pasa a su banca (una vez; la de la banca gana).
    bool migro = false;
    for (auto& i : datos_["integrantes"]) {
        if (!i.contains("preset_ptz")) continue;
        const json p = i["preset_ptz"];
        const std::string banca = i.value("banca", std::string());
        if (p.is_object() && !p.value("camara", std::string()).empty() && !banca.empty() && toma(banca).empty())
            datos_["tomas"][banca] = {{"camara", p.value("camara", std::string())}, {"posicion", p.value("posicion", std::string())}};
        i.erase("preset_ptz");
        migro = true;
    }
    if (migro) guardarArchivo();
}

std::string Cuerpo::claveToma(const std::string& banca) const {
    const std::string k = plano(banca);
    if (k.empty()) return {};
    const json tomas = datos_.value("tomas", json::object()); // (no recorrer un temporal)
    for (const auto& [clave, v] : tomas.items())
        if (plano(clave) == k) return clave;
    return {};
}

json Cuerpo::toma(const std::string& banca) const {
    const std::string k = claveToma(banca);
    if (k.empty()) return json::object();
    const json t = datos_["tomas"][k];
    return t.is_object() && !t.value("camara", std::string()).empty() ? t : json::object();
}

std::string Cuerpo::ponerToma(const std::string& banca, const std::string& camara, const std::string& posicion) {
    if (plano(banca).empty()) return ba::i18n::traducir("asamblea", "falta la banca");
    if (!camara.empty() && posicion.empty()) return ba::i18n::traducir("asamblea", "falta la posición de la cámara");
    const std::string ya = claveToma(banca);
    if (!ya.empty()) datos_["tomas"].erase(ya);
    if (!camara.empty()) datos_["tomas"][ya.empty() ? banca : ya] = {{"camara", camara}, {"posicion", posicion}};
    return {};
}

std::string Cuerpo::setToma(const std::string& banca, const std::string& camara, const std::string& posicion, bool fija) {
    std::string e;
    if (fija && posicion.empty() && !camara.empty() && !plano(banca).empty()) {
        const std::string ya = claveToma(banca);
        datos_["tomas"][ya.empty() ? banca : ya] = {{"camara", camara}, {"posicion", ""}};
    } else {
        e = ponerToma(banca, camara, posicion);
    }
    if (e.empty()) guardarArchivo();
    return e;
}

json Cuerpo::conToma(json i) const {
    if (!i.is_object()) return i;
    const json t = toma(i.value("banca", std::string()));
    if (!t.empty()) i["preset_ptz"] = t;
    return i;
}

json Cuerpo::integrantes() const {
    json out = json::array();
    for (const auto& i : datos_.value("integrantes", json::array())) out.push_back(conToma(i));
    return out;
}

void Cuerpo::guardarArchivo() const {
    config::guardar(archivo_, datos_);
    // Todo cambio termina guardándose acá: es el lugar para avisar.
    if (alCambiar_ && !importando_) alCambiar_();
}

// --- Las salas estándar ------------------------------------------------------------------
// En anchos de banca desde el centro de la presidencia (y negativa hacia arriba), como lo que se
// ubica a mano: así la ventana, la página y el tablero las dibujan igual, y se retocan arrastrando.
namespace {
using Punto = std::pair<double, double>;
constexpr double kEntre = 1.2, kPaso = 1.32, kPi = 3.14159265358979;
// En un arco, entre dos vecinas va más que la diagonal de una banca: si no, se pisan donde dobla.
constexpr double kArco = 1.46, kRadial = 1.45;

bool formaEstandar(const std::string& f) {
    return f == "hemiciclo" || f == "herradura" || f == "enfrentadas" || f == "filas" || f == "mesa";
}

/// Reparte `n` en partes proporcionales a `largos` (todas suman n).
std::vector<int> repartir(int n, const std::vector<double>& largos) {
    double suma = 0;
    for (double l : largos) suma += l;
    std::vector<int> out;
    int van = 0;
    for (double l : largos) out.push_back(static_cast<int>(std::floor(n * l / suma))), van += out.back();
    for (std::size_t k = out.size(); van < n; ++van) ++out[k = (k + out.size() - 1) % out.size()];
    return out;
}

/// Arcos con dos tramos rectos de largo `recto` a cada lado (0: hemiciclo; si no, herradura).
std::vector<Punto> arcos(int n, int filas, bool herradura) {
    const double resto = kPi * kRadial * filas * (filas - 1) / 2;
    const double r0 = std::max(herradura ? 1.6 : 1.9, (kArco * n - resto) / (filas * (herradura ? kPi + 2 : kPi)));
    const double recto = herradura ? r0 : 0;
    std::vector<double> largos;
    for (int f = 0; f < filas; ++f) largos.push_back(kPi * (r0 + kRadial * f) + 2 * recto);
    const std::vector<int> cuantas = repartir(n, largos);
    std::vector<Punto> out;
    for (int f = 0; f < filas; ++f) {
        const double r = r0 + kRadial * f;
        const std::size_t k = static_cast<std::size_t>(f);
        for (int i = 0; i < cuantas[k]; ++i) {
            const double d = (i + 0.5) / cuantas[k] * largos[k]; // de izquierda a derecha
            const double base = herradura ? 0.9 : 0;
            if (d < recto) out.emplace_back(-r, -base - d);
            else if (d > largos[k] - recto) out.emplace_back(r, -base - (largos[k] - d));
            else {
                const double a = kPi - (d - recto) / r;
                out.emplace_back(r * std::cos(a), -base - recto - r * std::sin(a));
            }
        }
    }
    return out;
}

std::vector<Punto> sala(const std::string& forma, int n) {
    std::vector<Punto> out;
    if (n <= 0) return out;
    if (forma == "hemiciclo") return arcos(n, n <= 9 ? 1 : n <= 26 ? 2 : n <= 50 ? 3 : n <= 85 ? 4 : 5 + (n - 86) / 60, false);
    if (forma == "herradura") return arcos(n, n <= 16 ? 1 : n <= 40 ? 2 : 3 + (n - 41) / 50, true);
    if (forma == "enfrentadas") {
        // Dos bloques que se miran, con el pasillo en el medio.
        const int izquierda = (n + 1) / 2, lineas = std::max(1, (izquierda + 7) / 8), porLinea = (izquierda + lineas - 1) / lineas;
        for (int k = 0; k < n; ++k) {
            const int i = k < izquierda ? k : k - izquierda;
            out.emplace_back((k < izquierda ? -1 : 1) * (1.5 + kEntre * (i / porLinea)), -1.4 - 1.1 * (i % porLinea));
        }
        return out;
    }
    if (forma == "filas") {
        const int columnas = std::max(1, static_cast<int>(std::ceil(std::sqrt(n * 2.4))));
        for (int k = 0; k < n; ++k) {
            const int fila = k / columnas, enFila = std::min(columnas, n - fila * columnas);
            out.emplace_back((k % columnas - (enFila - 1) / 2.0) * kEntre, -1.4 - kEntre * fila);
        }
        return out;
    }
    // Una mesa larga: la presidencia en una punta, los demás a los lados y, si sobra uno, enfrente.
    const int lado = n / 2;
    for (int k = 0; k < lado; ++k) out.emplace_back(-1.15, -1.2 - 1.1 * k);
    if (n % 2 == 1) out.emplace_back(0, -1.2 - 1.1 * lado);
    for (int k = lado - 1; k >= 0; --k) out.emplace_back(1.15, -1.2 - 1.1 * k);
    return out;
}

/// Dónde va una banca sin ubicar a mano: en su arco, o en la grilla.
Punto lugarDe(const json& b, const std::string& distribucion, int columnas) {
    if (distribucion == "hemiciclo") {
        if (b.contains("x") && b.contains("y")) return {b.value("x", 0.0), b.value("y", 0.0)};
        const double radio = std::max(1.4 * columnas / kPi, 1.4) + kPaso * b.value("fila", 0);
        const double a = kPi * (1 - (b.value("columna", 0) + 0.5) / std::max(1, columnas));
        return {radio * std::cos(a), -radio * std::sin(a)};
    }
    // La fila de adelante es la primera, contra la presidencia.
    return {(b.value("columna", 0) - (columnas - 1) / 2.0) * kEntre, -1.4 - kEntre * b.value("fila", 0)};
}
double aCentesimos(double v) { return std::round(v * 100) / 100; }
} // namespace

std::vector<std::string> Cuerpo::enOrden(const std::string& presidencia) const {
    std::vector<std::string> bancas;
    for (const auto& i : datos_["integrantes"])
        if (const std::string b = i.value("banca", std::string()); !b.empty() && plano(b) != plano(presidencia)) bancas.push_back(b);
    std::sort(bancas.begin(), bancas.end(), [](const std::string& a, const std::string& b) {
        const bool na = !a.empty() && std::all_of(a.begin(), a.end(), ::isdigit), nb = !b.empty() && std::all_of(b.begin(), b.end(), ::isdigit);
        if (na && nb) return std::stoll(a) < std::stoll(b);
        if (na != nb) return na;
        return a < b;
    });
    return bancas;
}

void Cuerpo::ubicarPorForma(json& r) const {
    const std::string forma = r.value("forma", std::string());
    if (!formaEstandar(forma)) return;
    const std::string pres = r.contains("presidencia") ? r["presidencia"].value("banca", std::string()) : std::string();
    const std::vector<std::string> bancas = enOrden(pres);
    const int n = static_cast<int>(bancas.size());
    // La grilla de atrás (para quien la mire así) alcanza para todas.
    const int columnas = std::clamp(static_cast<int>(std::ceil(std::sqrt(n * 2.0))), 1, 60);
    r["distribucion"] = "hemiciclo";
    r["columnas"] = columnas;
    r["filas"] = std::max(1, (n + columnas - 1) / columnas);
    r["bancas"] = json::array();
    const std::vector<Punto> p = sala(forma, n);
    for (int k = 0; k < n; ++k)
        r["bancas"].push_back({{"banca", bancas[static_cast<std::size_t>(k)]}, {"fila", k / columnas}, {"columna", k % columnas},
                               {"x", aCentesimos(p[static_cast<std::size_t>(k)].first)}, {"y", aCentesimos(p[static_cast<std::size_t>(k)].second)}});
}

void Cuerpo::reacomodar() {
    if (!datos_.contains("recinto") || !datos_["recinto"].is_object()) return;
    json r = datos_["recinto"];
    ubicarPorForma(r);
    datos_["recinto"] = r;
}

json Cuerpo::lugares() const {
    const json r = recinto(true);
    json out = json::object();
    for (const auto& b : r["bancas"])
        if (b.contains("px")) out[b.value("banca", std::string())] = {b["px"], b["py"]};
    if (!out.empty() && r.contains("presidencia")) out[r["presidencia"].value("banca", std::string())] = {0.0, 0.0};
    return out;
}

void Cuerpo::vaciar() {
    datos_["integrantes"] = json::array();
    datos_.erase("ejemplo");
    if (datos_.contains("recinto") && datos_["recinto"].is_object()) {
        datos_["recinto"]["bancas"] = json::array();
        datos_["recinto"].erase("presidencia");
    }
    guardarArchivo();
}

json Cuerpo::recinto(bool completo) const {
    json r = datos_.value("recinto", json::object());
    if (!r.is_object()) r = json::object();
    json out{{"filas", r.value("filas", 0)}, {"columnas", r.value("columnas", 0)}, {"bancas", json::array()},
             {"distribucion", r.value("distribucion", std::string("grilla"))}};
    if (r.contains("forma")) out["forma"] = r["forma"];
    std::vector<std::string> ubicadas;
    // La banca con su toma y, con `completo`, quién se sienta.
    const auto conDatos = [&](json lugar) {
        const std::string banca = lugar["banca"].get<std::string>();
        if (const json t = toma(banca); !t.empty()) lugar["toma"] = t;
        ubicadas.push_back(plano(banca));
        if (completo) {
            const json i = buscar(banca);
            if (!i.empty() && plano(i.value("banca", std::string())) == ubicadas.back())
                lugar["integrante"] = {{"id", i.value("id", std::string())},
                                       {"nombre", i.value("nombre", std::string())},
                                       {"bloque", i.value("bloque", std::string())},
                                       {"preset_ptz", i.value("preset_ptz", json::object())},
                                       {"validado", i.contains("validado_por")}};
        }
        return lugar;
    };
    for (const auto& b : r.value("bancas", json::array())) {
        json lugar{{"banca", b.value("banca", std::string())}, {"fila", b.value("fila", 0)}, {"columna", b.value("columna", 0)}};
        if (b.contains("x") && b["x"].is_number() && b.contains("y") && b["y"].is_number()) {
            lugar["x"] = b["x"];
            lugar["y"] = b["y"];
        }
        if (completo && out["distribucion"] != "lista") {
            const Punto p = lugarDe(lugar, out["distribucion"], r.value("columnas", 1));
            lugar["px"] = aCentesimos(p.first);
            lugar["py"] = aCentesimos(p.second);
        }
        out["bancas"].push_back(conDatos(lugar));
    }
    const json pres = r.value("presidencia", json::object());
    if (pres.is_object() && !pres.value("banca", std::string()).empty())
        out["presidencia"] = conDatos(json{{"banca", pres.value("banca", std::string())}});
    if (completo) {
        json sin = json::array();
        for (const auto& i : datos_["integrantes"]) {
            const std::string b = i.value("banca", std::string());
            if (!b.empty() && std::find(ubicadas.begin(), ubicadas.end(), plano(b)) == ubicadas.end()) sin.push_back(b);
        }
        out["sin_lugar"] = sin;
    }
    return out;
}

std::string Cuerpo::setRecinto(const json& c) {
    json r = recinto(false);
    if (c.contains("filas")) r["filas"] = c.value("filas", 0);
    if (c.contains("columnas")) r["columnas"] = c.value("columnas", 0);
    // Cómo se dibuja: la grilla de siempre, un hemiciclo (las filas son arcos y las
    // columnas se reparten de izquierda a derecha) o una lista.
    if (c.contains("distribucion")) {
        const std::string d = c.value("distribucion", std::string());
        if (d != "grilla" && d != "hemiciclo" && d != "lista") return ba::i18n::traducir("asamblea", "distribucion: grilla, hemiciclo o lista");
        r["distribucion"] = d;
        r.erase("forma");
        if (c.size() == 1) {
            datos_["recinto"] = r;
            guardarArchivo();
            return {};
        }
    }
    if (c.contains("forma")) {
        const std::string forma = c["forma"].is_string() ? c["forma"].get<std::string>() : std::string();
        if (!formaEstandar(forma)) return ba::i18n::traducir("asamblea", "forma: hemiciclo, herradura, enfrentadas, filas o mesa");
        // La primera vez, quien preside va a la mesa.
        if (!r.contains("forma") && !r.contains("presidencia") && !c.contains("presidencia"))
            for (const auto& i : datos_["integrantes"])
                if (const std::string b = i.value("banca", std::string()); !b.empty() && plano(i.value("cargo_oficial", std::string())).rfind("president", 0) == 0) {
                    r["presidencia"] = {{"banca", b}};
                    break;
                }
        if (c.contains("presidencia") && c["presidencia"].is_string()) {
            if (const std::string b = c["presidencia"]; plano(b).empty()) r.erase("presidencia");
            else r["presidencia"] = {{"banca", b}};
        }
        r["forma"] = forma;
        ubicarPorForma(r);
        datos_["recinto"] = r;
        guardarArchivo();
        return {};
    }
    // Cualquier cambio a mano sobre una sala estándar: desde ahí manda lo que se puso.
    if (r.contains("forma")) r["forma"] = "a_mano";
    const int filas = r.value("filas", 0), columnas = r.value("columnas", 0);
    if (filas < 1 || filas > 40 || columnas < 1 || columnas > 60)
        return ba::i18n::traducir("asamblea", "filas entre 1 y 40 y columnas entre 1 y 60");
    if (c.contains("bancas")) {
        if (!c["bancas"].is_array()) return ba::i18n::traducir("asamblea", "bancas: una lista de {banca, fila, columna}");
        r["bancas"] = json::array();
        for (const auto& b : c["bancas"]) {
            json lugar{{"banca", b.value("banca", std::string())}, {"fila", b.value("fila", 0)}, {"columna", b.value("columna", 0)}};
            if (b.contains("x") && b["x"].is_number() && b.contains("y") && b["y"].is_number()) {
                lugar["x"] = b["x"];
                lugar["y"] = b["y"];
            }
            r["bancas"].push_back(lugar);
        }
    }
    // La presidencia va en la mesa: sale de la grilla (y de la presidencia sale la que había).
    const auto presidencia = [&r]() {
        return r.contains("presidencia") ? r["presidencia"].value("banca", std::string()) : std::string();
    };
    const auto sacarDeLaGrilla = [&r](const std::string& banca) {
        auto& lista = r["bancas"];
        for (auto it = lista.begin(); it != lista.end();)
            it = plano(it->value("banca", std::string())) == plano(banca) ? lista.erase(it) : it + 1;
    };
    if (c.contains("presidencia")) {
        const std::string banca = c["presidencia"].is_string() ? c["presidencia"].get<std::string>() : std::string();
        if (plano(banca).empty()) {
            r.erase("presidencia");
        } else {
            sacarDeLaGrilla(banca);
            r["presidencia"] = {{"banca", banca}};
        }
    }
    if (c.value("auto", false)) {
        // Las bancas del cuerpo en orden (numérico si son números), de adelante
        // para atrás y de izquierda a derecha.
        const std::vector<std::string> bancas = enOrden(presidencia());
        if (static_cast<int>(bancas.size()) > filas * columnas)
            return ba::i18n::llenar(ba::i18n::traducir("asamblea", "no entran %1 bancas en %2×%3"),
                                    {std::to_string(bancas.size()), std::to_string(filas), std::to_string(columnas)});
        r["bancas"] = json::array();
        for (size_t k = 0; k < bancas.size(); ++k)
            r["bancas"].push_back({{"banca", bancas[k]}, {"fila", static_cast<int>(k) / columnas}, {"columna", static_cast<int>(k) % columnas}});
    }
    if (c.contains("mover")) {
        const json m = c["mover"];
        const std::string banca = m.value("banca", std::string());
        if (banca.empty()) return ba::i18n::traducir("asamblea", "mover: falta la banca");
        sacarDeLaGrilla(banca);
        if (plano(presidencia()) == plano(banca)) r.erase("presidencia");
        if (m.value("fila", 0) >= 0) r["bancas"].push_back({{"banca", banca}, {"fila", m.value("fila", 0)}, {"columna", m.value("columna", 0)}});
    }
    // A mano en el hemiciclo (o de vuelta a su arco).
    if (c.value("posiciones_auto", false))
        for (auto& b : r["bancas"]) b.erase("x"), b.erase("y");
    if (c.contains("posicion")) {
        const json p = c["posicion"];
        const std::string banca = p.is_object() ? p.value("banca", std::string()) : std::string();
        json* lugar = nullptr;
        for (auto& b : r["bancas"])
            if (plano(b.value("banca", std::string())) == plano(banca) && !plano(banca).empty()) lugar = &b;
        if (!lugar)
            return ba::i18n::llenar(ba::i18n::traducir("asamblea", "posicion: la banca «%1» no está en el recinto"), {banca});
        if (p.contains("x") && p["x"].is_number() && p.contains("y") && p["y"].is_number()) {
            const double x = p["x"].get<double>(), y = p["y"].get<double>();
            if (std::abs(x) > 200 || std::abs(y) > 200) return ba::i18n::traducir("asamblea", "posicion: x e y entre -200 y 200");
            (*lugar)["x"] = std::round(x * 100) / 100;
            (*lugar)["y"] = std::round(y * 100) / 100;
        } else {
            lugar->erase("x");
            lugar->erase("y");
        }
    }
    // Cada banca en un lugar válido, una sola vez, y un lugar por banca.
    std::vector<std::string> vistas, lugares;
    if (!plano(presidencia()).empty()) vistas.push_back(plano(presidencia()));
    for (const auto& b : r["bancas"]) {
        const std::string banca = b.value("banca", std::string());
        const int f = b.value("fila", -1), col = b.value("columna", -1);
        if (banca.empty()) return ba::i18n::traducir("asamblea", "hay un lugar sin banca");
        if (f < 0 || f >= filas || col < 0 || col >= columnas)
            return ba::i18n::llenar(ba::i18n::traducir("asamblea", "la banca «%1» queda fuera de la grilla (%2×%3)"),
                                    {banca, std::to_string(filas), std::to_string(columnas)});
        if (std::find(vistas.begin(), vistas.end(), plano(banca)) != vistas.end())
            return ba::i18n::llenar(ba::i18n::traducir("asamblea", "la banca «%1» está dos veces"), {banca});
        const std::string lugar = std::to_string(f) + "," + std::to_string(col);
        if (std::find(lugares.begin(), lugares.end(), lugar) != lugares.end())
            return ba::i18n::llenar(ba::i18n::traducir("asamblea", "dos bancas en la fila %1, columna %2"),
                                    {std::to_string(f + 1), std::to_string(col + 1)});
        vistas.push_back(plano(banca));
        lugares.push_back(lugar);
    }
    datos_["recinto"] = r;
    guardarArchivo();
    return {};
}

void Cuerpo::setNombre(const std::string& n) {
    datos_["nombre"] = n;
    guardarArchivo();
}

json Cuerpo::buscar(const std::string& clave) const {
    const std::string k = plano(clave);
    for (const auto& i : datos_["integrantes"])
        if (i.value("id", std::string()) == clave || plano(i.value("banca", std::string())) == k ||
            plano(i.value("nombre", std::string())) == k)
            return conToma(i);
    return json::object();
}

std::string Cuerpo::guardar(const json& c, std::string* error) {
    std::string id = c.value("id", std::string());
    json* x = nullptr;
    for (auto& i : datos_["integrantes"])
        if (!id.empty() && i.value("id", std::string()) == id) x = &i;
    // Todo lo que puede fallar, ANTES de crear: un integrante nuevo que no pasa la
    // validación no tiene que quedar a medias en la lista (se guardaba con el próximo cambio).
    if (c.contains("banca") && !c.value("banca", std::string()).empty()) {
        const json otro = buscar(c.value("banca", std::string()));
        if (!otro.empty() && otro.value("id", std::string()) != id &&
            plano(otro.value("banca", std::string())) == plano(c.value("banca", std::string()))) {
            if (error)
                *error = ba::i18n::llenar(ba::i18n::traducir("asamblea", "la banca «%1» ya es de %2"),
                                          {c.value("banca", std::string()), otro.value("nombre", std::string())});
            return {};
        }
    }
    if (c.contains("preset_ptz") && c["preset_ptz"].is_object() && !c["preset_ptz"].value("camara", std::string()).empty()) {
        const std::string banca = c.contains("banca") ? c.value("banca", std::string())
                                  : x != nullptr      ? (*x).value("banca", std::string())
                                                      : std::string();
        if (banca.empty()) {
            if (error) *error = ba::i18n::traducir("asamblea", "sin banca no hay toma de cámara: poné primero su banca");
            return {};
        }
        if (c["preset_ptz"].value("posicion", std::string()).empty()) {
            if (error) *error = ba::i18n::traducir("asamblea", "falta la posición de la cámara");
            return {};
        }
    }
    if (x == nullptr) {
        if (c.value("nombre", std::string()).empty()) {
            if (error) *error = ba::i18n::traducir("asamblea", "falta el nombre");
            return {};
        }
        if (id.empty()) {
            int n = static_cast<int>(datos_["integrantes"].size()) + 1;
            const auto usado = [&](const std::string& cand) { return !buscar(cand).empty(); };
            while (usado("l" + std::to_string(n))) ++n;
            id = "l" + std::to_string(n);
        }
        datos_["integrantes"].push_back(json{{"id", id}});
        x = &datos_["integrantes"].back();
    }
    // La toma (preset_ptz) es de la banca: la de este integrante, la nueva si la cambia.
    if (c.contains("preset_ptz")) {
        const std::string banca = c.contains("banca") ? c.value("banca", std::string()) : (*x).value("banca", std::string());
        const json p = c["preset_ptz"].is_object() ? c["preset_ptz"] : json::object();
        // (Validado arriba: no falla.) Se guarda abajo, con lo demás.
        if (!banca.empty()) ponerToma(banca, p.value("camara", std::string()), p.value("posicion", std::string()));
    }
    bool cambioVisible = false;
    // La prioridad (la grilla de personas ordena por ella: mayor, antes) es un número; de la
    // planilla o de una celda de texto llega escrita. Vacía = sin prioridad.
    json cn = c;
    if (cn.contains("prioridad") && cn["prioridad"].is_string()) {
        const std::string t = cn["prioridad"].get<std::string>();
        char* fin = nullptr;
        const long v = std::strtol(t.c_str(), &fin, 10);
        if (t.empty() || fin == t.c_str()) cn.erase("prioridad");
        else cn["prioridad"] = static_cast<int>(v);
        if (t.empty()) x->erase("prioridad");
    }
    for (const char* k : kCampos)
        if (cn.contains(k)) {
            if ((std::string(k) == "nombre" || std::string(k) == "cargo_oficial") && (*x).value(k, json()) != cn[k])
                cambioVisible = true;
            (*x)[k] = cn[k];
        }
    // Lo que sale en un zócalo cambió: hay que volver a validarlo.
    if (cambioVisible && !c.contains("validado_por")) {
        x->erase("validado_por");
        x->erase("validado_en");
    }
    datos_.erase("ejemplo");
    reacomodar();
    guardarArchivo();
    return id;
}

void Cuerpo::enLote(const std::function<void()>& f) {
    const bool antes = importando_;
    importando_ = true;
    f();
    importando_ = antes;
    guardarArchivo();
}

void Cuerpo::restaurarRecinto(const json& r) {
    if (r.is_object()) datos_["recinto"] = r;
    else datos_.erase("recinto");
    guardarArchivo();
}

bool Cuerpo::borrar(const std::string& id) {
    auto& v = datos_["integrantes"];
    const auto antes = v.size();
    for (auto it = v.begin(); it != v.end(); ++it)
        if (it->value("id", std::string()) == id) {
            v.erase(it);
            break;
        }
    if (v.size() == antes) return false;
    reacomodar();
    guardarArchivo();
    return true;
}

bool Cuerpo::validar(const std::string& id, const std::string& quien) {
    for (auto& i : datos_["integrantes"])
        if (i.value("id", std::string()) == id) {
            i["validado_por"] = quien.empty() ? "operador" : quien;
            i["validado_en"] = ahoraIso();
            guardarArchivo();
            return true;
        }
    return false;
}

json Cuerpo::importarCsv(const fs::path& archivo, bool reemplazar) {
    json res{{"importados", 0}, {"actualizados", 0}, {"errores", json::array()}};
    std::ifstream f(archivo);
    if (!f) {
        res["errores"].push_back(ba::i18n::llenar(ba::i18n::traducir("asamblea", "no se pudo abrir %1"), {archivo.string()}));
        return res;
    }
    std::string cab;
    std::getline(f, cab);
    if (cab.size() >= 3 && static_cast<unsigned char>(cab[0]) == 0xEF) cab = cab.substr(3); // BOM de Excel
    const char sep = std::count(cab.begin(), cab.end(), ';') > std::count(cab.begin(), cab.end(), ',') ? ';' : ',';
    std::vector<std::string> cols;
    for (const auto& c : campos(cab, sep)) {
        const std::string p = plano(c);
        cols.push_back(p == "cargo" || p == "cargo oficial" ? "cargo_oficial"
                       : p == "camara" || p == "cámara"     ? "camara"
                       : p == "posicion" || p == "preset"   ? "posicion"
                       : p == "microfono" || p == "mic"     ? "microfono"
                       : p == "unidad dcn" || p == "unidad_dcn" || p == "dcn_unidad" || p == "unidad" ? "dcn_unidad"
                                                            : p);
    }
    if (std::find(cols.begin(), cols.end(), "nombre") == cols.end()) {
        res["errores"].push_back(ba::i18n::traducir("asamblea", "la planilla no tiene la columna «nombre»"));
        return res;
    }
    // Los inventados de la plantilla no se mezclan con los de verdad.
    if (deEjemplo() && datos_.contains("recinto") && datos_["recinto"].is_object()) {
        datos_["recinto"].erase("presidencia");
        datos_["recinto"]["forma"] = "hemiciclo";
    }
    if (reemplazar || deEjemplo()) datos_["integrantes"] = json::array();
    importando_ = true;
    std::string linea;
    int nro = 1;
    while (std::getline(f, linea)) {
        ++nro;
        if (plano(linea).empty()) continue;
        const auto v = campos(linea, sep);
        json c = json::object();
        std::string camara, posicion;
        for (size_t i = 0; i < cols.size() && i < v.size(); ++i) {
            const std::string val = v[i];
            if (cols[i] == "camara") camara = val;
            else if (cols[i] == "posicion") posicion = val;
            else if (cols[i] == "microfono") { if (!val.empty()) c["microfono"] = {{"fuente", val}}; }
            else if (cols[i] == "nombre" || cols[i] == "cargo_oficial" || cols[i] == "bloque" ||
                     cols[i] == "distrito" || cols[i] == "banca" || cols[i] == "foto" || cols[i] == "dcn_unidad" ||
                     cols[i] == "prioridad")
                c[cols[i]] = val;
        }
        if (!camara.empty()) c["preset_ptz"] = {{"camara", camara}, {"posicion", posicion}};
        const json existe = !c.value("banca", std::string()).empty() ? buscar(c.value("banca", std::string()))
                                                                       : buscar(c.value("nombre", std::string()));
        if (!existe.empty()) c["id"] = existe["id"];
        std::string err;
        if (guardar(c, &err).empty())
            res["errores"].push_back(ba::i18n::llenar(ba::i18n::traducir("asamblea", "fila %1: %2"), {std::to_string(nro), err}));
        else
            res[existe.empty() ? "importados" : "actualizados"] = res.value(existe.empty() ? "importados" : "actualizados", 0) + 1;
    }
    importando_ = false;
    if (alCambiar_) alCambiar_();
    return res;
}

bool Cuerpo::escribirPlantilla(const fs::path& archivo) {
    std::error_code ec;
    fs::create_directories(archivo.parent_path(), ec);
    std::ofstream o(archivo);
    o << "banca;nombre;cargo;bloque;distrito;camara;posicion;microfono\n"
         "1;Nombre Apellido;Consejera;Bloque A;Distrito 1;Cámara sala;banca 1;Mic banca 1\n"
         "2;Otro Nombre;Consejero;Bloque B;Distrito 2;Cámara sala;banca 2;Mic banca 2\n";
    return static_cast<bool>(o);
}

} // namespace ba::app::asamblea
