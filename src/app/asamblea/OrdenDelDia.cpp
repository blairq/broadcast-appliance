// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/OrdenDelDia.hpp"
#include "asamblea/Quorum.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "i18n/I18nTexto.hpp"

#include "control/BusEventos.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>

#include <fstream>
#include <map>
#include <regex>
#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace ba::app::asamblea {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
std::int64_t ahoraMs() { return QDateTime::currentMSecsSinceEpoch(); }

QVariant aQv(const json& j) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(json{{"v", j}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).object().value("v").toVariant();
}

std::string recortar(std::string s) {
    const auto a = s.find_first_not_of(" \t\r\"");
    const auto b = s.find_last_not_of(" \t\r\"");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string mmss(std::int64_t seg) {
    char b[32];
    if (seg >= 3600)
        std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", static_cast<long long>(seg / 3600),
                      static_cast<long long>(seg / 60 % 60), static_cast<long long>(seg % 60));
    else
        std::snprintf(b, sizeof b, "%lld:%02lld", static_cast<long long>(seg / 60), static_cast<long long>(seg % 60));
    return b;
}

/// Lo que va en una celda de una tabla del acta: sin «|» ni saltos, que la partirían.
std::string celda(std::string t) {
    for (auto p = t.find('|'); p != std::string::npos; p = t.find('|', p + 2)) t.replace(p, 1, "\\|");
    for (char& c : t)
        if (c == '\n' || c == '\r') c = ' ';
    return t;
}

const std::set<std::string> kEstados{"pendiente", "en_tratamiento", "tratado", "votado", "comision", "retirado"};
constexpr const char* kDatos[] = {"titulo", "expediente", "autor", "comision", "mayoria", "resumen"};
} // namespace

OrdenDelDia::OrdenDelDia(const fs::path& datos, control::BusEventos& bus, QObject* parent)
    : QObject(parent), archivo_(datos / "Config" / "orden-del-dia.json"), bus_(bus) {
    const json j = config::leerObjeto(archivo_);
    if (!j.empty()) {
        puntos_ = j.value("puntos", json::array());
        tramos_ = j.value("tramos", json::array());
    }
    // Cada cambio del orador presencial al aire cierra el tramo del anterior.
    sub_ = bus_.suscribir("oradores/al_aire", [this](const std::string&, const json& v) {
        const std::int64_t ahora = ahoraMs();
        const std::string nombre = v.is_object() ? v.value("nombre", std::string()) : std::string();
        if (enCurso_.is_object() && enCurso_.value("nombre", std::string()) == nombre) return;
        cerrarTramo(ahora);
        if (!nombre.empty()) {
            const json a = actual();
            enCurso_ = {{"nombre", nombre},
                        {"banca", v.value("banca", std::string())},
                        {"desde_ms", ahora},
                        {"punto", a.is_object() && !a.empty() ? a.value("n", 0) : 0}};
        }
    });
}

OrdenDelDia::~OrdenDelDia() { bus_.desuscribir(sub_); }

void OrdenDelDia::cerrarTramo(std::int64_t ahora) {
    if (!enCurso_.is_object()) return;
    json t = enCurso_;
    t["hasta_ms"] = ahora;
    if (!reserva_ && ahora - t.value("desde_ms", ahora) >= 1000) tramos_.push_back(t);
    enCurso_ = nullptr;
    guardar();
}

void OrdenDelDia::guardar() const {
    config::guardar(archivo_, {{"puntos", puntos_}, {"tramos", tramos_}});
}

void OrdenDelDia::publicar() {
    guardar();
    // Lo leen la bitácora, los plugins, la botonera y los celulares: de lo reservado, nada.
    bus_.publicar("sesion/punto", actualPublico());
    emit cambio();
}

json OrdenDelDia::entender(const std::string& texto, std::string* error) {
    json nuevos = json::array();
    std::istringstream is(texto);
    std::string l;
    // «3. Expte. 123/24 – Título», «3) Título», «3;123/24;Título», «Título» (numerado solo).
    // std::regex trabaja por BYTES: los guiones largos y «Nº» (UTF-8 de varios
    // bytes) se normalizan antes, y las expresiones quedan en ASCII.
    // El número de punto tiene hasta cuatro cifras y lo sigue «.», «)» o «:» (sin otra cifra pegada,
    // que sería «12.500 viviendas») o un guion con un espacio: «123-DE-2024» y «2024-1234» son expedientes.
    static const std::regex numerado(R"(^\s*(\d{1,4})\s*(?:[\.\):](?!\d)|-(?=\s))\s*(.*)$)");
    static const std::regex expte(R"(^(?:expte\.?|expediente|exp\.?)\s*(?:n\.?\s*)?([\w/\.-]+)\s*[\-:,]?\s*(.*)$)",
                                  std::regex::icase);
    // Lo que se saltea de una planilla: solo su primera línea, si nombra la columna del número.
    static const std::regex encabezado(R"(^(?:n\.?(?:\xC2\xBA|\xC2\xB0)?\.?|nro\.?|no\.?|num\.?|numero|n\xC3\xBAmero|number|#|punto|orden|item|\xC3\xADtem)$)", std::regex::icase);
    const auto normalizar = [](std::string x) {
        for (const char* r : {"\xE2\x80\x93", "\xE2\x80\x94"}) // – —
            for (auto p = x.find(r); p != std::string::npos; p = x.find(r)) x.replace(p, 3, "-");
        for (const char* r : {"N\xC2\xBA", "N\xC2\xB0", "n\xC2\xBA", "n\xC2\xB0"}) // Nº N°
            for (auto p = x.find(r); p != std::string::npos; p = x.find(r)) x.replace(p, 3, "N");
        return x;
    };
    const auto numeroDePunto = [](const std::string& x) {
        return !x.empty() && x.size() <= 4 && std::all_of(x.begin(), x.end(), [](unsigned char c) { return std::isdigit(c); });
    };
    int auto_n = 0, renglon = 0;
    bool primera = true;
    std::map<int, std::vector<int>> renglones; // en qué renglones está cada número
    while (std::getline(is, l)) {
        ++renglon;
        l = recortar(normalizar(l));
        if (l.empty()) continue;
        const bool esPrimera = primera;
        primera = false;
        int n = 0;
        std::string expediente, titulo;
        json extra = json::object();
        std::vector<std::string> c;
        if (l.find(';') != std::string::npos) {
            std::string x;
            std::istringstream cs(l);
            while (std::getline(cs, x, ';')) c.push_back(recortar(x));
        }
        if (c.size() > 1 && numeroDePunto(c[0])) {
            n = std::stoi(c[0]);
            expediente = c.size() > 2 ? c[1] : "";
            titulo = c.size() > 2 ? c[2] : c[1];
            if (c.size() > 3) extra["autor"] = c[3];
            if (c.size() > 4) extra["comision"] = c[4];
            if (c.size() > 5 && Quorum::existeMayoria(c[5])) extra["mayoria"] = c[5];
            if (c.size() > 6) extra["resumen"] = c[6];
        } else if (c.size() > 1 && esPrimera && std::regex_match(c[0], encabezado)) {
            continue; // «n;expediente;título»
        } else {
            // Una línea con «;» que no es de planilla es un título que lleva «;».
            std::smatch m;
            std::string resto = l;
            if (std::regex_match(l, m, numerado)) {
                n = std::stoi(m[1].str());
                resto = m[2].str();
            }
            std::smatch e;
            if (std::regex_match(resto, e, expte)) {
                expediente = e[1].str();
                titulo = recortar(e[2].str());
            } else {
                titulo = resto;
            }
        }
        if (titulo.empty()) continue;
        if (n == 0) n = auto_n + 1;
        auto_n = n;
        renglones[n].push_back(renglon);
        json p{{"n", n}, {"expediente", expediente}, {"titulo", titulo}, {"estado", "pendiente"},
               {"inicio_ms", 0}, {"fin_ms", 0}, {"resultado", ""}};
        p.update(extra);
        nuevos.push_back(p);
    }
    std::string err;
    if (nuevos.empty())
        err = ba::i18n::traducir("asamblea", "no encontré puntos en el texto (una línea por punto: «1. Expte. 123/24 – Título»)");
    // El número es el que usan la votación, los documentos y la página: no puede haber dos iguales.
    for (const auto& [n, r] : renglones) {
        if (r.size() < 2 || !err.empty()) continue;
        std::string cuales;
        for (const int x : r) cuales += (cuales.empty() ? "" : ", ") + std::to_string(x);
        err = ba::i18n::llenar(ba::i18n::traducir("asamblea", "El punto %1 está dos veces (renglones %2). Si la lista tiene secciones, numerá los puntos seguidos o sacales los números, que se numeran solos."),
                               {std::to_string(n), cuales});
    }
    if (error != nullptr) *error = err;
    return err.empty() ? nuevos : json::array();
}

void OrdenDelDia::cambiarDato(json& p, const std::string& k, const json& v) const {
    if (p.value(k, json()) == v) return;
    // En reserva, el texto nuevo de un punto que ya se veía no sale hasta que la Secretaría lo diga (`revelar`).
    if (reserva_ && !p.value("oculto", false)) {
        json& antes = p["publico_antes"];
        if (!antes.contains(k)) antes[k] = p.value(k, json(""));
        else if (antes[k] == v) antes.erase(k);
        if (antes.empty()) p.erase("publico_antes");
    } else if (p.contains("publico_antes")) {
        // Fuera de la reserva se dice a la vista de todos: ese dato ya es público.
        p["publico_antes"].erase(k);
        if (p["publico_antes"].empty()) p.erase("publico_antes");
    }
    p[k] = v;
}

json OrdenDelDia::vistaPublica(json p) {
    if (const json antes = p.value("publico_antes", json::object()); antes.is_object())
        for (const auto& [k, v] : antes.items()) p[k] = v;
    p.erase("publico_antes");
    return p;
}

std::string OrdenDelDia::cargar(const std::string& texto, int* cuantos) {
    std::string error;
    json leidos = entender(texto, &error);
    if (!error.empty()) return error;
    json nuevos = json::array();
    std::set<std::size_t> siguen;
    for (json p : leidos) {
        // Volver a cargar la lista en plena sesión no borra lo que ya se trató.
        bool estaba = false;
        for (std::size_t i = 0; i < puntos_.size(); ++i) {
            const json& v = puntos_[i];
            const std::string t = p.value("titulo", std::string());
            if (v.value("n", 0) != p.value("n", 0) || (v.value("titulo", std::string()) != t && vistaPublica(v).value("titulo", std::string()) != t)) continue;
            json q = v;
            for (const char* k : kDatos)
                if (std::string(k) != "titulo" && (p.contains(k) || std::string(k) == "expediente")) cambiarDato(q, k, p[k]);
            p = std::move(q);
            siguen.insert(i);
            estaba = true;
        }
        // Un tema nuevo en reserva tampoco se dice.
        if (!estaba && reserva_) p["oculto"] = p["reservado"] = true;
        nuevos.push_back(std::move(p));
    }
    // Los temas agregados en reserva no están en la lista que se pega: siguen, al final si su número ya se usa.
    int ultimo = 0;
    for (const auto& p : nuevos) ultimo = std::max(ultimo, p.value("n", 0));
    for (std::size_t i = 0; i < puntos_.size(); ++i) {
        if (siguen.count(i) || !puntos_[i].value("oculto", false)) continue;
        json p = puntos_[i];
        const int n = p.value("n", 0);
        if (std::any_of(nuevos.begin(), nuevos.end(), [n](const json& x) { return x.value("n", 0) == n; })) p["n"] = ++ultimo;
        else ultimo = std::max(ultimo, n);
        nuevos.push_back(std::move(p));
    }
    puntos_ = nuevos;
    if (cuantos != nullptr) *cuantos = static_cast<int>(leidos.size());
    publicar();
    return {};
}

void OrdenDelDia::reservar(bool reservada) {
    if (reservada == reserva_) return;
    // Quién habló y cuánto, durante la reserva, no va al acta: se corta ahí el tiempo del que hablaba.
    if (enCurso_.is_object()) {
        json sigue = enCurso_;
        const std::int64_t ahora = ahoraMs();
        cerrarTramo(ahora);
        sigue["desde_ms"] = ahora;
        enCurso_ = sigue;
    }
    reserva_ = reservada;
    for (auto& p : puntos_) {
        if (p.value("estado", std::string()) != "en_tratamiento") continue;
        // El rato reservado va aparte: ni suma en la duración del acta ni se le ve la hora.
        const std::int64_t ahora = ahoraMs();
        const bool empezoEnReserva = p.contains("publico_ms");
        if (reservada || !empezoEnReserva) {
            if (p.contains("veces") && !p["veces"].empty()) p["veces"].back()["hasta"] = ahora;
            p["veces"].push_back({{"desde", ahora}, {"hasta", 0}});
            if (reservada) p["veces"].back()["reservado"] = true;
        }
        if (reservada) p["reservado"] = true;
        else if (!empezoEnReserva) p.erase("reservado"); // ya se trataba en público: sigue ahí
    }
    publicar();
}

json OrdenDelDia::publicos(bool terminada) const {
    json l = json::array();
    for (json p : puntos_) {
        if (p.value("oculto", false)) continue;
        p = vistaPublica(std::move(p));
        if (p.contains("publico_ms")) p["inicio_ms"] = p["publico_ms"];
        if (p.value("reservado", false)) {
            const bool vistoEnPublico = p.value("inicio_ms", 0LL) > 0;
            p["inicio_ms"] = 0;
            if (p.value("por_votacion", false)) {
                p["estado"] = "votado";
            } else {
                // El que se vio empezar en público tampoco «está pendiente».
                p["estado"] = terminada || vistoEnPublico ? "sin_decir" : "pendiente";
                p["resultado"] = "";
            }
        } else if (p.value("resultado_reservado", false)) {
            // Cómo quedó se decidió en reserva: la página no dice nada, tampoco «sin votación».
            p["resultado"] = "";
            p["estado"] = "sin_decir";
        }
        for (const char* k : {"publico_ms", "reservado", "resultado_reservado", "por_votacion", "fin_ms", "veces", "al_levantar", "votado_en_reserva", "revelado"}) p.erase(k);
        l.push_back(std::move(p));
    }
    return l;
}

json OrdenDelDia::sinTratar() const {
    json l = json::array();
    for (json p : puntos_) {
        if (p.value("oculto", false)) continue;
        p = vistaPublica(std::move(p));
        for (const char* k : {"publico_ms", "reservado", "resultado_reservado", "por_votacion", "fin_ms", "veces", "al_levantar"}) p.erase(k);
        p["estado"] = "pendiente";
        p["resultado"] = "";
        p["inicio_ms"] = 0;
        l.push_back(std::move(p));
    }
    return l;
}

json OrdenDelDia::sinReservados() const {
    json l = json::array();
    for (json p : puntos_) {
        p = vistaPublica(std::move(p));
        if (p.value("oculto", false)) {
            p = {{"n", p.value("n", 0)}, {"titulo", ba::i18n::traducir("asamblea", "(tema agregado en sesión reservada)")}, {"estado", "reservado"}};
        } else if (p.value("reservado", false) && !p.value("por_votacion", false)) {
            // Los ratos que se trató a la vista de todos quedan: ya se vieron en vivo y llevan su video.
            json vistos = json::array();
            for (const auto& v : p.value("veces", json::array()))
                if (!v.value("reservado", false) && v.value("hasta", 0LL) > 0) vistos.push_back(v);
            for (const char* k : {"inicio_ms", "fin_ms", "publico_ms", "veces", "resultado"}) p.erase(k);
            if (!vistos.empty()) {
                p["inicio_ms"] = vistos.front()["desde"];
                p["fin_ms"] = vistos.back()["hasta"];
                p["veces"] = std::move(vistos);
            }
            p["estado"] = "reservado";
        } else if (p.value("resultado_reservado", false)) {
            p["resultado"] = "";
        }
        l.push_back(std::move(p));
    }
    return l;
}

std::string OrdenDelDia::revelar(int n) {
    for (auto& p : puntos_) {
        if (p.value("n", 0) != n) continue;
        if (reserva_) return ba::i18n::traducir("asamblea", "La sesión es reservada: esto se dice cuando vuelva a ser pública.");
        for (const char* k : {"reservado", "resultado_reservado", "oculto", "publico_antes"}) p.erase(k);
        // Lo votado en reserva pasa a decirse también cuando se vuelvan a leer las votaciones.
        p["revelado"] = true;
        publicar();
        return {};
    }
    return ba::i18n::llenar(ba::i18n::traducir("asamblea", "no hay un punto %1"), {std::to_string(n)});
}

json OrdenDelDia::actual() const {
    for (const auto& p : puntos_)
        if (p.value("estado", std::string()) == "en_tratamiento") return p;
    return json::object();
}

json OrdenDelDia::actualPublico() const {
    for (json& p : publicos(false))
        if (p.value("estado", std::string()) == "en_tratamiento") return p;
    return json::object();
}

void OrdenDelDia::dejar(json& p, std::int64_t ahora) {
    p["fin_ms"] = ahora;
    if (p.contains("veces") && !p["veces"].empty()) p["veces"].back()["hasta"] = ahora;
}

void OrdenDelDia::levantar(bool levantada) {
    const std::int64_t ahora = ahoraMs();
    bool cambio = false;
    for (auto& p : puntos_) {
        const std::string e = p.value("estado", std::string());
        if (levantada && e == "en_tratamiento") {
            p["estado"] = p.value("resultado", std::string()).empty() ? "tratado" : "votado";
            p["al_levantar"] = true;
            dejar(p, ahora);
            cambio = true;
        } else if (!levantada && p.value("al_levantar", false)) {
            p.erase("al_levantar");
            cambio = true;
            if (e != "tratado" && e != "votado") continue;
            p["estado"] = "en_tratamiento";
            p["fin_ms"] = 0;
            p["veces"].push_back({{"desde", ahora}, {"hasta", 0}});
            if (reserva_) p["veces"].back()["reservado"] = true;
        }
    }
    if (cambio) publicar();
}

std::string OrdenDelDia::punto(int n, const std::string& estado, const std::string& resultado) {
    if (!kEstados.count(estado)) return ba::i18n::traducir("asamblea", "estado: pendiente, en_tratamiento, tratado, votado, comision o retirado");
    json* p = nullptr;
    for (auto& x : puntos_)
        if (x.value("n", 0) == n) p = &x;
    if (p == nullptr) return ba::i18n::llenar(ba::i18n::traducir("asamblea", "no hay un punto %1"), {std::to_string(n)});
    const std::int64_t ahora = ahoraMs();
    if (estado == "en_tratamiento") {
        // Uno solo a la vez: el que estaba en tratamiento queda votado solo si hay un resultado.
        for (auto& x : puntos_)
            if (&x != p && x.value("estado", std::string()) == "en_tratamiento") {
                x["estado"] = x.value("resultado", std::string()).empty() ? "tratado" : "votado";
                dejar(x, ahora);
            }
        if (p->value("estado", std::string()) != "en_tratamiento") {
            (*p)["veces"].push_back({{"desde", ahora}, {"hasta", 0}});
            if (reserva_) (*p)["veces"].back()["reservado"] = true;
            (*p)["fin_ms"] = 0;
        } else if (!reserva_ && p->value("reservado", false)) {
            // Se lo sigue tratando a la vista de todos.
            if (p->contains("veces") && !(*p)["veces"].empty()) (*p)["veces"].back()["hasta"] = ahora;
            (*p)["veces"].push_back({{"desde", ahora}, {"hasta", 0}});
        }
        const bool primera = p->value("inicio_ms", 0LL) == 0;
        if (primera) (*p)["inicio_ms"] = ahora;
        if (reserva_) {
            (*p)["reservado"] = true;
            // El momento del video es el de cuando se trate en público, si pasa.
            if (primera) (*p)["publico_ms"] = 0;
        } else {
            // Tratarlo a la vista de todos lo dice, también si se agregó en reserva en otra sesión.
            p->erase("oculto");
            if (p->value("reservado", false)) {
                p->erase("reservado");
                if (p->contains("publico_ms")) (*p)["publico_ms"] = ahora;
            }
        }
        // El orador que está hablando sigue, pero desde acá su tiempo cuenta para este punto.
        if (enCurso_.is_object()) {
            json sigue = enCurso_;
            cerrarTramo(ahora);
            sigue["desde_ms"] = ahora;
            sigue["punto"] = n;
            enCurso_ = sigue;
        }
    } else if (p->value("estado", std::string()) == "en_tratamiento") {
        dejar(*p, ahora);
    }
    (*p)["estado"] = estado;
    p->erase("al_levantar");
    // Lo que se decide en reserva sobre otro punto tampoco es público.
    if (reserva_ && estado != "pendiente") (*p)["reservado"] = true;
    if (!resultado.empty()) {
        (*p)["resultado"] = resultado;
        if (reserva_) (*p)["resultado_reservado"] = true;
        else p->erase("resultado_reservado");
    }
    publicar();
    return {};
}

std::string OrdenDelDia::siguiente() {
    for (const auto& p : puntos_)
        if (p.value("estado", std::string()) == "pendiente") return punto(p.value("n", 0), "en_tratamiento", "");
    return ba::i18n::traducir("asamblea", "no quedan puntos pendientes");
}

std::string OrdenDelDia::editar(int n, const json& datos) {
    if (const std::string m = datos.value("mayoria", std::string()); !m.empty() && !Quorum::existeMayoria(m))
        return ba::i18n::traducir("asamblea", "mayoría desconocida");
    json* p = nullptr;
    int ultimo = 0;
    for (auto& x : puntos_) {
        ultimo = std::max(ultimo, x.value("n", 0));
        if (x.value("n", 0) == n) p = &x;
    }
    if (n != 0 && p == nullptr) return ba::i18n::llenar(ba::i18n::traducir("asamblea", "no hay un punto %1"), {std::to_string(n)});
    const std::string titulo = datos.value("titulo", p != nullptr ? p->value("titulo", std::string()) : std::string());
    if (titulo.empty()) return ba::i18n::traducir("asamblea", "Falta el título del punto.");
    if (p == nullptr) {
        puntos_.push_back({{"n", ultimo + 1}, {"expediente", ""}, {"titulo", titulo}, {"estado", "pendiente"},
                           {"inicio_ms", 0}, {"fin_ms", 0}, {"resultado", ""}});
        p = &puntos_.back();
        // Agregado en reserva: el tema tampoco se dice.
        if (reserva_) (*p)["oculto"] = (*p)["reservado"] = true;
    }
    for (const char* k : kDatos)
        if (datos.contains(k) && datos[k].is_string()) cambiarDato(*p, k, datos[k]);
    // Sacarle la reserva es otra cosa: `revelar`.
    if (datos.value("reservado", json()) == true) (*p)["reservado"] = true;
    publicar();
    return {};
}

void OrdenDelDia::resultados(const std::map<int, std::string>& porPunto, const std::map<int, std::string>& enReserva) {
    bool cambio = false;
    for (auto& p : puntos_) {
        const json antes = p;
        const int n = p.value("n", 0);
        const auto r = porPunto.find(n);
        const auto k = enReserva.find(n);
        if (r != porPunto.end()) {
            p["resultado"] = r->second;
            p["por_votacion"] = true;
            for (const char* x : {"resultado_reservado", "votado_en_reserva"}) p.erase(x);
            p.erase("oculto"); // se votó en público: el tema ya se dijo
            if (p.value("estado", std::string()) == "tratado") p["estado"] = "votado";
        } else if (k != enReserva.end()) {
            // Votado en reserva: la mesa lo ve; afuera no se dice nada hasta que la Secretaría lo diga (`revelar`).
            p["resultado"] = k->second;
            p["votado_en_reserva"] = true;
            p.erase("por_votacion");
            if (p.value("revelado", false)) p.erase("resultado_reservado");
            else p["resultado_reservado"] = true;
            if (p.value("estado", std::string()) == "tratado") p["estado"] = "votado";
        } else if (p.value("por_votacion", false) || p.value("votado_en_reserva", false)) {
            p["resultado"] = "";
            for (const char* x : {"por_votacion", "votado_en_reserva", "resultado_reservado"}) p.erase(x);
            if (p.value("estado", std::string()) == "votado") p["estado"] = "tratado";
        }
        cambio = cambio || p != antes;
    }
    if (cambio) publicar();
}

json OrdenDelDia::tiemposPalabra(const json& remotos) const {
    std::map<std::string, json> por;
    const auto sumar = [&](const std::string& nombre, const std::string& banca, std::int64_t seg, int punto) {
        json& o = por[nombre];
        if (o.is_null()) o = {{"nombre", nombre}, {"banca", banca}, {"segundos", 0}, {"por_punto", json::object()}};
        o["segundos"] = o.value("segundos", 0LL) + seg;
        if (punto > 0) {
            const std::string k = std::to_string(punto);
            o["por_punto"][k] = o["por_punto"].value(k, 0LL) + seg;
        }
    };
    json todos = tramos_;
    if (enCurso_.is_object() && !reserva_) {
        json t = enCurso_;
        t["hasta_ms"] = ahoraMs();
        todos.push_back(t);
    }
    for (const auto& t : todos)
        sumar(t.value("nombre", std::string()), t.value("banca", std::string()),
              (t.value("hasta_ms", 0LL) - t.value("desde_ms", 0LL)) / 1000, t.value("punto", 0));
    if (remotos.is_array())
        for (const auto& r : remotos)
            if (r.value("segundos", 0LL) > 0) sumar(r.value("nombre", std::string()), "", r.value("segundos", 0LL), 0);
    json out = json::array();
    for (auto& [k, v] : por) out.push_back(v);
    std::sort(out.begin(), out.end(), [](const json& a, const json& b) { return a.value("segundos", 0) > b.value("segundos", 0); });
    return out;
}

json OrdenDelDia::capitulos(std::int64_t recInicioMs) const {
    json out = json::array();
    for (const auto& x : puntos_) {
        // Van a la descripción del video: lo tratado en reserva no se nombra.
        if (x.value("reservado", false) || x.value("oculto", false)) continue;
        const json p = vistaPublica(x);
        const std::int64_t ini = p.value("publico_ms", p.value("inicio_ms", 0LL));
        if (ini <= 0 || ini < recInicioMs) continue;
        const std::int64_t seg = (ini - recInicioMs) / 1000;
        out.push_back({{"seg", seg}, {"marca", mmss(seg)},
                       // Los capítulos van a la descripción del video: en el idioma del evento.
                       {"titulo", ba::i18n::llenar(ba::i18n::traducirEvento("asamblea", "Punto %1: %2"),
                                                   {std::to_string(p.value("n", 0)), p.value("titulo", std::string())})}});
    }
    return out;
}

std::string OrdenDelDia::capitulosTexto(std::int64_t recInicioMs) const {
    if (recInicioMs <= 0) return {};
    std::string t;
    for (const auto& c : capitulos(recInicioMs))
        t += c.value("marca", std::string()) + " " + c.value("titulo", std::string()) + "\n";
    return t;
}

std::string OrdenDelDia::anexoActa(const json& remotos) const {
    // El acta es del evento: va en su idioma (se arma cada vez que se pide).
    using ba::i18n::traducirEvento;
    std::string t;
    if (!puntos_.empty()) {
        t += "## " + traducirEvento("asamblea", "Orden del día") + "\n\n| " + traducirEvento("asamblea", "N.º") + " | " +
             traducirEvento("asamblea", "Punto") + " | " + traducirEvento("asamblea", "Tratamiento") + " | " +
             traducirEvento("asamblea", "Resultado") + " |\n|---|---|---|---|\n";
        // Si lo tratado ocupa más de un día, cada hora lleva su fecha.
        std::set<std::int64_t> dias;
        for (const auto& x : puntos_)
            if (const std::int64_t i = x.value("inicio_ms", 0LL); i > 0) dias.insert(QDateTime::fromMSecsSinceEpoch(i).date().toJulianDay());
        const bool variosDias = dias.size() > 1;
        for (const auto& x : puntos_) {
            const json p = vistaPublica(x);
            if (p.value("oculto", false)) {
                t += "| " + std::to_string(p.value("n", 0)) + " | " + traducirEvento("asamblea", "Tema agregado en sesión reservada") + " | " +
                     traducirEvento("asamblea", "en sesión reservada") + " |  |\n";
                continue;
            }
            std::string dur;
            const std::int64_t ini = p.value("inicio_ms", 0LL), fin = p.value("fin_ms", 0LL);
            if (ini > 0) {
                std::int64_t total = 0, primera = 0;
                for (const auto& v : p.value("veces", json::array({{{"desde", ini}, {"hasta", fin}}}))) {
                    if (v.value("reservado", false)) continue;
                    const std::int64_t hasta = v.value("hasta", 0LL);
                    if (primera == 0) primera = v.value("desde", 0LL);
                    total += (hasta > 0 ? hasta : ahoraMs()) - v.value("desde", 0LL);
                }
                if (primera > 0)
                    dur = QDateTime::fromMSecsSinceEpoch(primera).toString(variosDias ? "dd/MM HH:mm" : "HH:mm").toStdString() + " (" + mmss(total / 1000) + ")";
            }
            // El estado se guarda como clave; al acta va su etiqueta.
            std::string est = p.value("estado", std::string());
            if (est == "pendiente") est = traducirEvento("asamblea", "pendiente");
            else if (est == "en_tratamiento") est = traducirEvento("asamblea", "en tratamiento");
            else if (est == "tratado") est = traducirEvento("asamblea", "tratado");
            else if (est == "votado") est = traducirEvento("asamblea", "votado");
            else if (est == "comision") est = traducirEvento("asamblea", "a comisión");
            else if (est == "retirado") est = traducirEvento("asamblea", "retirado");
            std::string res = p.value("resultado_reservado", false) ? std::string() : p.value("resultado", std::string());
            // El acta es pública: de lo tratado en reserva va que se trató así, y el motivo ya está entre los hechos.
            if (p.value("reservado", false) && !p.value("por_votacion", false)) {
                est = traducirEvento("asamblea", "en sesión reservada");
                dur.clear();
                res.clear();
            }
            // El número de expediente, con su tema: en columna aparte partía los encabezados en el PDF.
            const std::string exp = p.value("expediente", std::string());
            t += "| " + std::to_string(p.value("n", 0)) + " | " +
                 celda((exp.empty() ? "" : ba::i18n::llenar(traducirEvento("asamblea", "Expte. %1"), {exp}) + ": ") + p.value("titulo", std::string())) +
                 " | " + est + (dur.empty() ? "" : ", " + dur) + " | " + celda(res) + " |\n";
        }
        t += "\n";
    }
    const json tp = tiemposPalabra(remotos);
    if (!tp.empty()) {
        t += "## " + traducirEvento("asamblea", "Uso de la palabra") + "\n\n| " + traducirEvento("asamblea", "Orador") + " | " +
             traducirEvento("asamblea", "Banca") + " | " + traducirEvento("asamblea", "Tiempo") + " | " +
             traducirEvento("asamblea", "Por punto") + " |\n|---|---|---|---|\n";
        for (const auto& o : tp) {
            std::string pp;
            const json porPunto = o.value("por_punto", json::object()); // en una variable: items() no alarga el temporal
            for (const auto& [k, v] : porPunto.items())
                //: el tiempo que habló en un punto del orden del día: «P2 3:15» (P de punto)
                pp += (pp.empty() ? "" : ", ") + ba::i18n::llenar(traducirEvento("asamblea", "P%1 %2"), {k, mmss(v.get<std::int64_t>())});
            t += "| " + celda(o.value("nombre", std::string())) + " | " + celda(o.value("banca", std::string())) + " | " +
                 mmss(o.value("segundos", 0LL)) + " | " + pp + " |\n";
        }
        t += "\n";
    }
    return t;
}

void OrdenDelDia::limpiar() {
    puntos_ = json::array();
    tramos_ = json::array();
    enCurso_ = nullptr;
    publicar();
}

void OrdenDelDia::volverAlComienzo() {
    for (auto& p : puntos_) {
        p["estado"] = "pendiente";
        p["inicio_ms"] = p["fin_ms"] = 0;
        p["resultado"] = "";
        for (const char* k : {"publico_ms", "reservado", "resultado_reservado", "por_votacion", "veces", "al_levantar", "votado_en_reserva", "revelado"}) p.erase(k);
    }
    reserva_ = false;
    tramos_ = json::array();
    enCurso_ = nullptr;
    publicar();
}

void OrdenDelDia::dejarSinTratar() {
    json quedan = json::array();
    for (auto& p : puntos_) {
        const std::string e = p.value("estado", std::string());
        // El que se cortó al levantar, sin votarse, también quedó a medias.
        if (e != "pendiente" && e != "en_tratamiento" && !(e == "tratado" && p.value("al_levantar", false))) continue;
        p["n"] = quedan.size() + 1;
        quedan.push_back(p);
    }
    puntos_ = std::move(quedan);
    volverAlComienzo();
}

std::map<int, int> adondeFueron(const json& antes, const json& ahora) {
    // Se habla en números de punto (lo que guardan los documentos), no en posiciones.
    std::map<int, int> out;
    std::set<int> usados;
    const auto exp = [](const json& p) { return p.value("expediente", std::string()); };
    const auto buscar = [&](const json& a, auto&& igual) {
        for (const auto& b : ahora) {
            const int nb = b.value("n", 0);
            if (usados.count(nb) || !igual(a, b)) continue;
            usados.insert(nb);
            out[a.value("n", 0)] = nb;
            return true;
        }
        return false;
    };
    // El mismo expediente es el mismo tema, aunque se le corrija el título; el mismo título también,
    // salvo que traiga otro expediente.
    for (const auto& a : antes)
        if (!exp(a).empty()) buscar(a, [&](const json& x, const json& y) { return exp(x) == exp(y); });
    for (const auto& a : antes) {
        if (out.count(a.value("n", 0))) continue;
        buscar(a, [&](const json& x, const json& y) {
            return x.value("titulo", std::string()) == y.value("titulo", std::string()) && (exp(x).empty() || exp(y).empty() || exp(x) == exp(y));
        });
    }
    return out;
}

QVariantList OrdenDelDia::puntosUi() const { return aQv(puntos_).toList(); }
QVariantMap OrdenDelDia::actualUi() const { return aQv(actual()).toMap(); }
QVariantMap OrdenDelDia::entenderUi(const QString& texto) const {
    std::string e;
    const json l = entender(texto.toStdString(), &e);
    return aQv(json{{"puntos", l}, {"error", e}}).toMap();
}
bool OrdenDelDia::cargarUi(const QString& texto) {
    int n = 0;
    const std::string e = cargar(texto.toStdString(), &n);
    return sinError(QString::fromStdString(e));
}
bool OrdenDelDia::editarUi(int n, const QVariantMap& datos) {
    return sinError(QString::fromStdString(editar(
        n, json::parse(QJsonDocument(QJsonObject::fromVariantMap(datos)).toJson(QJsonDocument::Compact).toStdString(), nullptr, false))));
}
QString OrdenDelDia::puntoUi(int n, const QString& estado, const QString& resultado) {
    return QString::fromStdString(punto(n, estado.toStdString(), resultado.toStdString()));
}

} // namespace ba::app::asamblea

#include "moc_OrdenDelDia.cpp"
