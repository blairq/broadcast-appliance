// SPDX-License-Identifier: GPL-2.0-or-later
// src/app/control/ControlWeb.cpp — ver el .hpp
#include "control/ControlWeb.hpp"
#include "security/Comparar.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "persist/Escritor.hpp"

#include "ajustes/Ajustes.hpp"
#include "diag/Registro.hpp"
#include "i18n/I18nTexto.hpp"
#include "mcp/McpCore.hpp"
#include "mcp/McpTraza.hpp"
#include "modulos/Modulos.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QRegularExpression>

#include <algorithm>
#include <optional>
#include <fstream>

namespace ba::app::control {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;
namespace fs = std::filesystem;

namespace {

constexpr int kMaxAparatos = 32;
/// La categoría de las herramientas que administran esto: ningún aparato la usa
/// (ampliar un perfil o aprobar otro aparato lo hace una persona en la app).
constexpr const char* kCategoriaPropia = "control_web";
/// Cuántas herramientas por mensaje en el auth (el catálogo entero no entra en uno).
constexpr std::size_t kTanda = 120;
inline std::int64_t kCodigoMs() { return ba::ajustes::entero64("controlWeb.codigoMin", 5) * 60 * 1000; }
inline int kLlamadasPorSegundo() { return ba::ajustes::entero("controlWeb.llamadasPorSegundo", 30); }
inline std::int64_t kSondeoTrabadoMs() { return ba::ajustes::entero64("controlWeb.sondeoTrabadoMs", 5000); }

std::int64_t ahoraMs() { return QDateTime::currentMSecsSinceEpoch(); }

std::string hexAleatorio(int bytes) {
    static const char* h = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < bytes; ++i) {
        const quint32 b = QRandomGenerator::system()->generate() & 0xFF;
        s += h[b >> 4];
        s += h[b & 15];
    }
    return s;
}

std::string sha256(const std::string& s) {
    return QCryptographicHash::hash(QByteArray::fromStdString(s), QCryptographicHash::Sha256).toHex().toStdString();
}

std::string volcar(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }

QVariant aQv(const json& j) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(volcar(json{{"v", j}}))).object().value("v").toVariant();
}

/// Un tema en una salida: el tema solo para la por omisión, «tema@salida» para las demás.
std::string claveSondeo(const std::string& tema, const std::string& salida) {
    return salida.empty() ? tema : tema + "@" + salida;
}

std::string textoDe(const json& j, const char* k) {
    return j.is_object() && j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string();
}

/// El perfil para leerlo: «todo» o «escenas, audio».
std::string perfilTexto(const json& p) {
    if (!p.is_array() || p.empty()) return "nada";
    if (p.size() == 1 && p[0] == "*") return "todo";
    std::string s;
    for (const auto& c : p) s += (s.empty() ? "" : ", ") + c.get<std::string>();
    return s;
}

/// Del texto de la interfaz («todo», «*», «escenas, audio») al perfil.
json perfilDeTexto(const QString& t) {
    const QString x = t.trimmed().toLower();
    if (x.isEmpty() || x == "todo" || x == "*") return json::array({"*"});
    json out = json::array();
    for (const QString& c : t.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts)) out.push_back(c.toStdString());
    return out;
}

/// Lo que devolvió una herramienta, para el aparato: structuredContent, o el
/// texto como JSON si lo es, o el texto. Si trae imágenes (el QR de room_link),
/// van en `imagenes: [{mime, data}]` (y el texto suelto, en `texto`).
json datosDe(const json& structured, const json& content) {
    std::string t;
    json imagenes = json::array();
    for (const auto& c : content.is_array() ? content : json::array()) {
        const std::string tipo = c.value("type", std::string());
        if (tipo == "text") t += (t.empty() ? "" : "\n") + c.value("text", std::string());
        else if (tipo == "image")
            imagenes.push_back({{"mime", c.value("mimeType", std::string())}, {"data", c.value("data", std::string())}});
    }
    json d = structured;
    if (d.is_null()) {
        d = json::parse(t, nullptr, false);
        if (d.is_discarded()) d = json(t);
    }
    if (imagenes.empty()) return d;
    if (!d.is_object()) d = json{{"texto", d}};
    d["imagenes"] = std::move(imagenes);
    return d;
}

} // namespace

ControlWeb::ControlWeb(const fs::path& datos, QObject* parent)
    : QObject(parent), archivo_(datos / "Config" / "control-web.json") {
    cargar();
    quitarVencidos();
    connect(&vencidos_, &QTimer::timeout, this, &ControlWeb::quitarVencidos);
    vencidos_.start(10 * 60 * 1000);
}

ControlWeb::~ControlWeb() {
    // Que el Mezclador (u otro) no quede midiendo para nadie.
    if (g_.mirando)
        for (const auto& [tema, s] : sondeos_) g_.mirando(tema, false);
}

void ControlWeb::setCore(mcp::McpCore* core) { core_ = core; }

const std::vector<ControlWeb::Tema>& ControlWeb::temas() {
    static const std::vector<Tema> t = {
        {"escenas", {"scene_list"}, 500},
        {"audio", {"mezclador_estado"}, 66},
        {"ptz", {"ptz_camaras"}, 500},
        {"salidas", {"stream_salud", "record_disco"}, 1000},
        {"latencias", {"tiempos_mapa"}, 1000},
        {"estado", {"status"}, 2000},
        {"sala", {"room_status"}, 1000},
        {"oradores", {"remotos_fila_ver"}, 1000},
        {"graficos", {"dsk_capas_ver", "grafico_en_escena"}, 1000},
        // La línea de tiempo (L8): la escaleta, el presentador y la pantalla de cámara.
        {"linea", {"linea_estado", "linea_ver"}, 1000},
        {"linea-camaras", {"linea_camaras"}, 1000},
        // El teleprompter (la tarjeta del control): antes preguntaba ella cada 2 s.
        {"prompter", {"prompter_estado"}, 1000},
        // La multipantalla del control (programa y preview de la salida del aparato): cuadros
        // JPEG chicos de lo que ya tiene la interfaz, ~4 por segundo; solo cuando cambian.
        {"monitores", {"mesa_ver"}, 250},
    };
    return t;
}

// ============================================================================
// Persistencia
// ============================================================================

void ControlWeb::cargar() {
    datos_ = config::leerObjeto(archivo_);
    if (!datos_.contains("aparatos") || !datos_["aparatos"].is_array()) datos_["aparatos"] = json::array();
    if (!datos_.contains("tunel") || !datos_["tunel"].is_object()) datos_["tunel"] = {{"habilitado", false}};
    // Un perfil roto no se adivina: queda vacío (no puede nada) hasta que una persona lo arregle.
    for (auto& a : datos_["aparatos"]) {
        const json p = normalizarPerfil(a.value("perfil", json()));
        a["perfil"] = p.is_null() ? json::array() : p;
    }
}

void ControlWeb::guardar() const {
    // Lleva los tokens de los aparatos: solo lo lee el dueño.
    config::guardar(archivo_, datos_,
                    {ba::persist::Durabilidad::Normal, ba::persist::Prioridad::Normal, ba::persist::Permisos::Privados, {}});
}

json* ControlWeb::buscarAparato(const std::string& id) {
    for (auto& a : datos_["aparatos"])
        if (a.value("id", std::string()) == id) return &a;
    return nullptr;
}

const json* ControlWeb::buscarAparato(const std::string& id) const {
    for (const auto& a : datos_["aparatos"])
        if (a.value("id", std::string()) == id) return &a;
    return nullptr;
}

json ControlWeb::autorizar(const std::string& aparato, const std::string& herramienta, bool lectura, bool confirmado) const {
    const json* a = buscarAparato(aparato);
    if (a == nullptr) return {{"ok", false}, {"error", traducir("control-web", "Este aparato no está emparejado (o fue quitado).")}};
    if (core_ == nullptr) return {{"ok", false}, {"error", traducir("control-web", "La app todavía está arrancando.")}};
    const std::string h = core_->nombreActual(herramienta);
    const mcp::Tool* tool = core_->findTool(h);
    if (tool == nullptr) return {{"ok", false}, {"error", llenar(traducir("control-web", "No existe la herramienta «%1»."), {h})}};
    if (!puede(*a, *tool, nullptr, lectura) || a->contains("solo"))
        return {{"ok", false},
                {"error", llenar(traducir("control-web", "«%1» (categoría «%2») no está en el perfil de este aparato. "
                                                         "Lo amplía una persona desde la app."),
                                 {h, tool->category})}};
    if (!lectura && !confirmado && core_->hayAire() && core_->aire().esDeAire(h, json::object()))
        return {{"ok", false},
                {"confirmar", true},
                {"texto", llenar(traducir("control-web", "«%1» cambia lo que sale y hay aire (transmisión o "
                                                         "grabación). ¿Lo hacés igual?"),
                                 {tool->title.empty() ? h : tool->title})}};
    return {{"ok", true}};
}

void ControlWeb::auditar(const std::string& aparato, const std::string& texto) const {
    const json* a = buscarAparato(aparato);
    const std::string quien = aparato + (a != nullptr ? " «" + a->value("nombre", std::string()) + "»" : std::string());
    ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0, quien + ": " + texto);
}

// ============================================================================
// Perfiles
// ============================================================================

json ControlWeb::normalizarPerfil(const json& perfil, std::string* error) {
    std::vector<std::string> v;
    if (perfil.is_string()) {
        v.push_back(perfil.get<std::string>());
    } else if (perfil.is_array()) {
        for (const auto& c : perfil) {
            if (!c.is_string() || c.get<std::string>().empty() || c.get<std::string>().size() > 64) {
                if (error) *error = traducir("control-web", "el perfil es una lista de categorías (texto) o \"*\"");
                return nullptr;
            }
            v.push_back(c.get<std::string>());
        }
    } else {
        if (error) *error = traducir("control-web", "el perfil es una lista de categorías o \"*\" (todas)");
        return nullptr;
    }
    for (auto& c : v)
        if (c == "todo" || c == "todas") c = "*";
    if (std::find(v.begin(), v.end(), "*") != v.end()) return json::array({"*"});
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    v.erase(std::remove(v.begin(), v.end(), std::string(kCategoriaPropia)), v.end());
    return v;
}

bool ControlWeb::amplia(const json& antes, const json& despues) {
    const auto tiene = [](const json& p, const std::string& c) {
        return p.is_array() && std::any_of(p.begin(), p.end(), [&](const json& x) { return x == c; });
    };
    if (tiene(antes, "*")) return false;
    if (!despues.is_array()) return false;
    for (const auto& c : despues)
        if (!tiene(antes, c.get<std::string>())) return true;
    return false;
}

bool ControlWeb::permite(const json& perfil, const std::string& categoria, bool lectura) {
    if (categoria == kCategoriaPropia || !perfil.is_array()) return false;
    for (const auto& c : perfil)
        if (c == "*" || c == categoria || (lectura && c == categoria + kSoloMirar)) return true;
    return false;
}

bool ControlWeb::puede(const json& aparato, const mcp::Tool& tool, const json& args, bool lectura) {
    if (!aparato.contains("solo")) return permite(aparato.value("perfil", json::array()), tool.category, lectura || tool.readOnly);
    if (tool.category == kCategoriaPropia) return false;
    const json& solo = aparato["solo"];
    if (!solo.is_object() || !solo.contains(tool.name)) return false;
    const json& acciones = solo[tool.name];
    if (!acciones.is_array()) {
        if (acciones != true) return false;
        // Una herramienta entera puede ir con sus campos contados: {"padron_cambiar": ["id", "estado",
        // "datos.entradas"]}. Cada argumento tiene que estar, o (si es un objeto) cada clave suya como
        // «arg.clave». Sin «campos» para ella, todo.
        const json campos = aparato.value("campos", json::object());
        if (!campos.is_object() || !campos.contains(tool.name) || !campos[tool.name].is_array() || !args.is_object()) return true;
        const json& deja = campos[tool.name];
        const auto esta = [&](const std::string& r) { return std::find(deja.begin(), deja.end(), json(r)) != deja.end(); };
        for (const auto& [k, v] : args.items()) {
            if (esta(k)) continue;
            if (!v.is_object()) return false;
            for (const auto& [k2, v2] : v.items()) {
                (void)v2;
                if (!esta(k + "." + k2)) return false;
            }
        }
        return true;
    }
    if (args.is_null()) return !acciones.empty();
    const std::string pedida = textoDe(args, "accion");
    if (!std::any_of(acciones.begin(), acciones.end(), [&](const json& x) { return x == pedida; })) return false;
    // Y, si la página lo dice, solo esos campos de esa acción (la puerta marca la llegada y la deuda,
    // no cambia el nombre ni el coeficiente de nadie). `id` siempre pasa: dice a quién.
    const json campos = aparato.value("campos", json::object());
    if (!campos.is_object() || !campos.contains(tool.name) || !campos[tool.name].is_object() || !campos[tool.name].contains(pedida))
        return true;
    const json& deja = campos[tool.name][pedida];
    const json datos = args.value("datos", json::object());
    if (!deja.is_array() || !datos.is_object()) return true;
    for (const auto& [k, v] : datos.items()) {
        (void)v;
        if (k != "id" && std::find(deja.begin(), deja.end(), json(k)) == deja.end()) return false;
    }
    return true;
}

json ControlWeb::soloEso(const json& j, const std::vector<std::string>& rutas) {
    if (std::any_of(rutas.begin(), rutas.end(), [](const std::string& r) { return r.empty(); })) return j;
    const auto adentro = [&](const std::string& clave) {
        std::vector<std::string> v;
        for (const std::string& r : rutas) {
            const std::size_t p = r.find('.');
            const std::string uno = r.substr(0, p);
            if (uno == "*" || uno == clave) v.push_back(p == std::string::npos ? std::string() : r.substr(p + 1));
        }
        return v;
    };
    if (j.is_array()) {
        json out = json::array();
        const auto resto = adentro("*");
        if (!resto.empty())
            for (const json& x : j) out.push_back(soloEso(x, resto));
        return out;
    }
    if (!j.is_object()) return nullptr;
    json out = json::object();
    for (const auto& [k, v] : j.items())
        if (const auto resto = adentro(k); !resto.empty()) out[k] = soloEso(v, resto);
    return out;
}

json ControlWeb::permisosDePagina(const fs::path& archivo) {
    std::string texto;
    if (!ba::persist::leerArchivo(archivo, texto)) return nullptr;
    json p = json::parse(texto, nullptr, false);
    if (!p.is_object()) p = json::object(); // roto: no se empareja (nunca con más permisos)
    const json solo = p.value("solo", json());
    bool bien = solo.is_object() && !solo.empty();
    for (const auto& [h, acciones] : solo.items())
        bien = bien && (acciones == true || (acciones.is_array() && std::all_of(acciones.begin(), acciones.end(), [](const json& x) { return x.is_string(); })));
    const json recibe = p.value("recibe", json::object());
    bien = bien && recibe.is_object();
    for (const auto& [h, rutas] : recibe.items())
        bien = bien && rutas.is_array() && std::all_of(rutas.begin(), rutas.end(), [](const json& x) { return x.is_string() && x != ""; });
    if (!bien) return {{"error", traducir("control-web", "Esta página no dice bien qué puede hacer el teléfono: no se empareja.")}};
    const json dice = p.value("dice", json::object());
    std::string lee; // en el idioma de la persona; si no está, el primero que haya
    for (const std::string& i : {ba::i18n::idiomaDelOperador(), std::string("en"), std::string("es")})
        if (lee.empty()) lee = textoDe(dice, i.c_str());
    json campos = p.value("campos", json::object()); // {herramienta: {accion: [campos]}}: lo que puede tocar
    if (!campos.is_object()) return {{"error", traducir("control-web", "Esta página no dice bien qué puede hacer el teléfono: no se empareja.")}};
    return {{"solo", solo}, {"recibe", recibe}, {"dice", lee}, {"campos", campos},
            {"vence", textoDe(p, "vence")}};
}

void ControlWeb::quitarVencidos() {
    static constexpr std::int64_t kSinUsoMs = 24LL * 3600 * 1000;
    std::vector<std::string> fuera;
    for (const auto& a : datos_["aparatos"]) {
        const std::string id = a.value("id", std::string());
        if (textoDe(a, "vence") != "evento" || ahoraMs() - a.value("ultimo_uso_ms", std::int64_t{0}) < kSinUsoMs) continue;
        if (std::none_of(conns_.begin(), conns_.end(), [&](const auto& c) { return c.second.aparato == id; })) fuera.push_back(id);
    }
    for (const std::string& id : fuera) {
        auditar(id, traducir("control-web", "venció: era para el evento y hace un día que no se usa"));
        quitar(id);
    }
}

// ============================================================================
// Aparatos y emparejamiento
// ============================================================================

json ControlWeb::aparatos() const {
    json out = json::array();
    for (const auto& a : datos_["aparatos"]) {
        const std::string id = a.value("id", std::string());
        const bool conectado = std::any_of(conns_.begin(), conns_.end(), [&](const auto& c) { return c.second.aparato == id; });
        out.push_back({{"id", id},
                       {"nombre", a.value("nombre", std::string())},
                       {"perfil", a.value("perfil", json::array())},
                       {"solo", a.value("solo", json())},
                       {"vence", a.value("vence", std::string())},
                       {"ip", a.value("ip", std::string())},
                       {"creado_ms", a.value("creado_ms", std::int64_t{0})},
                       {"ultimo_uso_ms", a.value("ultimo_uso_ms", std::int64_t{0})},
                       {"salida", salidaDe(id)},
                       {"conectado", conectado}});
    }
    return out;
}

json ControlWeb::solicitudes() const {
    json out = json::array();
    for (const auto& [id, s] : solicitudes_)
        out.push_back({{"id", id}, {"nombre", s.nombre}, {"ip", s.ip}, {"perfil", s.perfil}, {"ms", s.ms},
                       {"dice", textoDe(s.pagina, "dice")},
                       {"hasta", textoDe(s.pagina, "vence") == "evento" ? traducir("control-web", "Si pasa un día sin usarse, se olvida solo y hay que volver a aprobarlo.") : ""}, {"solo", s.pagina.is_object() ? s.pagina.value("solo", json()) : json()}});
    return out;
}

json ControlWeb::nuevoCodigo(const json& perfil, const std::string& nombre, const json& pagina) {
    if (pagina.is_object() && pagina.contains("error")) return pagina;
    const std::int64_t ahora = ahoraMs();
    for (auto it = codigos_.begin(); it != codigos_.end();) it = it->second.venceMs < ahora ? codigos_.erase(it) : std::next(it);
    std::string e;
    const json p = normalizarPerfil(perfil.is_null() ? json("*") : perfil, &e);
    if (p.is_null()) return {{"error", e}};
    const std::string codigo = hexAleatorio(16); // 128 bits
    codigos_[codigo] = {p, nombre.substr(0, 60), ahora + kCodigoMs(), pagina};
    ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0,
                               llenar(traducir("control-web", "código de emparejamiento (perfil %1)"), {perfilTexto(p)}));
    return {{"codigo", codigo}, {"vence_ms", ahora + kCodigoMs()}, {"perfil", p}};
}

std::string ControlWeb::solicitud(const std::string& sol, const std::string& codigo, const std::string& nombre,
                                  const std::string& ip) {
    auto it = codigos_.find(codigo);
    if (it == codigos_.end() || it->second.venceMs < ahoraMs()) {
        ba::diag::registro().linea(
            ba::diag::Nivel::Aviso, "control-web", 0,
            llenar(traducir("control-web", "emparejar rechazado desde %1: código inválido o vencido"), {ip}));
        return traducir("control-web", "código inválido o vencido");
    }
    const Codigo c = it->second;
    codigos_.erase(it); // de un solo uso
    if (static_cast<int>(datos_["aparatos"].size()) >= kMaxAparatos)
        return llenar(traducir("control-web", "ya hay %1 aparatos"), {std::to_string(kMaxAparatos)});
    const std::string n =
        !nombre.empty() ? nombre.substr(0, 60) : (!c.nombre.empty() ? c.nombre : traducir("control-web", "Navegador"));
    solicitudes_[sol] = {n, ip, c.perfil, ahoraMs(), c.pagina};
    ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0,
                               llenar(traducir("control-web", "«%1» (%2) pide emparejarse (perfil %3)"),
                                      {n, ip, perfilTexto(c.perfil)}));
    emit solicitudNueva(QString::fromStdString(sol), QString::fromStdString(n), QString::fromStdString(ip));
    emit solicitudesCambio();
    return {};
}

json ControlWeb::resolverSolicitud(const std::string& sol, bool aprobar, const json& perfil, bool humano) {
    auto it = solicitudes_.find(sol);
    if (it == solicitudes_.end()) return {{"error", traducir("control-web", "no hay esa solicitud")}};
    if (aprobar && !humano)
        return {{"error", traducir("control-web", "aprobar un aparato lo hace una persona (en la app, Servicios → Control web)")}};
    json p = it->second.perfil;
    json pagina = it->second.pagina;
    if (!perfil.is_null()) {
        std::string e;
        p = normalizarPerfil(perfil, &e);
        if (p.is_null()) return {{"error", e}};
        if (p != it->second.perfil) pagina = nullptr; // la persona eligió otra cosa: vale lo que eligió
    }
    const Solicitud s = it->second;
    solicitudes_.erase(it);
    resueltas_.push_back(sol);
    if (resueltas_.size() > 64) resueltas_.pop_front();
    emit solicitudesCambio();
    if (!aprobar) {
        ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0,
                                   llenar(traducir("control-web", "emparejamiento negado: «%1» (%2)"), {s.nombre, s.ip}));
        emit resuelta({{"solicitud", sol}, {"estado", "rechazada"}});
        return {{"aprobada", false}};
    }
    std::string id;
    do id = "cw-" + hexAleatorio(4);
    while (buscarAparato(id) != nullptr);
    const std::string token = hexAleatorio(32); // 256 bits
    const std::string sal = hexAleatorio(16);
    datos_["aparatos"].push_back({{"id", id},
                                  {"nombre", s.nombre},
                                  {"hash", sha256(sal + token)},
                                  {"sal", sal},
                                  {"perfil", p},
                                  {"ip", s.ip},
                                  {"creado_ms", ahoraMs()},
                                  {"ultimo_uso_ms", ahoraMs()}});
    if (pagina.is_object()) {
        datos_["aparatos"].back()["solo"] = pagina.value("solo", json::object());
        datos_["aparatos"].back()["recibe"] = pagina.value("recibe", json::object());
        datos_["aparatos"].back()["vence"] = textoDe(pagina, "vence");
        if (pagina.contains("acota") && pagina["acota"].is_object()) datos_["aparatos"].back()["acota"] = pagina["acota"];
        if (pagina.contains("campos") && pagina["campos"].is_object() && !pagina["campos"].empty())
            datos_["aparatos"].back()["campos"] = pagina["campos"];
    }
    guardar();
    auditar(id, llenar(traducir("control-web", "emparejado desde %1 con el perfil %2"), {s.ip, perfilTexto(p)}));
    // Primero las credenciales (para que el token ya valga) y después el token al aparato.
    emit credencialesCambio();
    emit resuelta({{"solicitud", sol}, {"estado", "aprobada"}, {"aparato", id}, {"token", token}});
    emit aparatosCambio();
    return {{"aprobada", true}, {"aparato", id}, {"token", token}, {"perfil", p}};
}

std::string ControlWeb::setPerfil(const std::string& aparato, const json& categorias, bool humano, bool* ampliaba) {
    if (ampliaba != nullptr) *ampliaba = false;
    json* a = buscarAparato(aparato);
    if (a == nullptr) return llenar(traducir("control-web", "no hay un aparato «%1»"), {aparato});
    std::string e;
    const json p = normalizarPerfil(categorias, &e);
    if (p.is_null()) return e;
    const json antes = a->value("perfil", json::array());
    if (!humano && amplia(antes, p)) {
        if (ampliaba != nullptr) *ampliaba = true;
        return traducir("control-web", "ampliar el perfil de un aparato lo hace una persona: solo se puede achicar");
    }
    (*a)["perfil"] = p;
    if (humano && p != antes) { // una persona le dio otra cosa: ya no es solo el de su página
        a->erase("solo");
        a->erase("recibe");
        a->erase("vence");
    }
    guardar();
    auditar(aparato, humano ? llenar(traducir("control-web", "perfil %1 → %2"), {perfilTexto(antes), perfilTexto(p)})
                            : llenar(traducir("control-web", "perfil %1 → %2 (achicado por el asistente)"),
                                     {perfilTexto(antes), perfilTexto(p)}));
    // Lo que mira y las herramientas que ve se rehacen ya.
    for (auto& [cid, c] : conns_) {
        if (c.aparato != aparato) continue;
        enviarAuth(cid);
        json t = json::array();
        for (const auto& x : c.temas) t.push_back(x);
        mirar(cid, {{"temas", t}});
    }
    emit aparatosCambio();
    return {};
}

bool ControlWeb::quitar(const std::string& aparato) {
    auto& v = datos_["aparatos"];
    const auto antes = v.size();
    v.erase(std::remove_if(v.begin(), v.end(), [&](const json& a) { return a.value("id", std::string()) == aparato; }), v.end());
    if (v.size() == antes) return false;
    guardar();
    ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0,
                               llenar(traducir("control-web", "%1: quitado (su token deja de valer)"), {aparato}));
    std::vector<std::string> cortarlas;
    for (const auto& [cid, c] : conns_)
        if (c.aparato == aparato) cortarlas.push_back(cid);
    for (const auto& cid : cortarlas) {
        conns_.erase(cid);
        emit cortar(QString::fromStdString(cid), tr("Este aparato fue quitado."));
    }
    reacomodarSondeos();
    emit credencialesCambio();
    emit aparatosCambio();
    if (!cortarlas.empty()) emit conexionesCambio();
    return true;
}

bool ControlWeb::tunel() const {
    const json& t = datos_["tunel"];
    return t.value("habilitado", false) && t.value("hash_pin", std::string()).size() == 64;
}

std::string ControlWeb::setTunel(bool habilitar, const std::string& pin, bool humano) {
    if (!habilitar) {
        datos_["tunel"] = {{"habilitado", false}};
        guardar();
        ba::diag::registro().linea(ba::diag::Nivel::Info, "control-web", 0,
                                   traducir("control-web", "acceso desde afuera: apagado"));
        emit credencialesCambio();
        emit aparatosCambio();
        return {};
    }
    if (!humano) return traducir("control-web", "habilitar el acceso desde afuera lo hace una persona");
    if (pin.size() < 4 || pin.size() > 12 || !std::all_of(pin.begin(), pin.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return traducir("control-web", "el PIN es de 4 a 12 cifras");
    const std::string sal = hexAleatorio(16);
    datos_["tunel"] = {{"habilitado", true}, {"sal", sal}, {"hash_pin", sha256(sal + pin)}};
    guardar();
    ba::diag::registro().linea(ba::diag::Nivel::Aviso, "control-web", 0,
                               traducir("control-web", "acceso desde afuera (túnel, con PIN): HABILITADO"));
    emit credencialesCambio();
    emit aparatosCambio();
    return {};
}

json ControlWeb::credencialesParaGateway() const {
    json ap = json::array();
    for (const auto& a : datos_["aparatos"])
        ap.push_back({{"id", a.value("id", std::string())}, {"hash", a.value("hash", std::string())}, {"sal", a.value("sal", std::string())}});
    const json& t = datos_["tunel"];
    return {{"aparatos", ap},
            {"tunel", {{"habilitado", tunel()}, {"sal", t.value("sal", std::string())}, {"hash_pin", t.value("hash_pin", std::string())}}}};
}

std::string ControlWeb::autenticar(const std::string& token) const {
    if (token.size() != 64) return {};
    std::string encontrado;
    for (const auto& a : datos_["aparatos"])
        if (ba::security::igualesEnTiempoConstante(sha256(a.value("sal", std::string()) + token), a.value("hash", std::string())))
            encontrado = a.value("id", std::string());
    return encontrado;
}

// ============================================================================
// Conexiones
// ============================================================================

void ControlWeb::mandar(const std::string& conexion, const json& msg) {
    emit enviar(QStringList{QString::fromStdString(conexion)}, msg);
}

void ControlWeb::conexion(const std::string& cid, const std::string& aparato, bool conectado, const std::string& ip,
                          const std::string& lugar) {
    if (!conectado) {
        const auto era = conns_.find(cid);
        if (era == conns_.end()) return;
        if (json* a = buscarAparato(era->second.aparato); a != nullptr) (*a)["ultimo_uso_ms"] = ahoraMs();
        conns_.erase(era);
        if (g_.cerrada) g_.cerrada(cid);
        reacomodarSondeos();
        emit conexionesCambio();
        emit aparatosCambio();
        return;
    }
    json* a = buscarAparato(aparato);
    if (a == nullptr) {
        mandar(cid, {{"type", "auth"},
                     {"ok", false},
                     {"error", traducir("control-web", "Este aparato no está emparejado (o fue quitado).")}});
        emit cortar(QString::fromStdString(cid), "");
        return;
    }
    Conn& c = conns_[cid];
    c.aparato = aparato;
    c.ip = ip;
    c.lugar = lugar.empty() ? "sala" : lugar;
    (*a)["ultimo_uso_ms"] = ahoraMs();
    if (!ip.empty()) (*a)["ip"] = ip;
    guardar();
    auditar(aparato, c.lugar == "afuera"
                         ? llenar(traducir("control-web", "conectado desde %1 (afuera)"), {ip.empty() ? std::string("?") : ip})
                         : llenar(traducir("control-web", "conectado desde %1"), {ip.empty() ? std::string("?") : ip}));
    enviarAuth(cid);
    emit conexionesCambio();
    emit aparatosCambio();
}

void ControlWeb::enviarAuth(const std::string& cid) {
    const auto it = conns_.find(cid);
    if (it == conns_.end()) return;
    const json* a = buscarAparato(it->second.aparato);
    if (a == nullptr) return;
    const json perfil = a->value("perfil", json::array());
    json herramientas = json::array();
    json categorias = json::array();
    if (core_ != nullptr) {
        for (const mcp::Tool& t : core_->tools()) {
            if (!puede(*a, t)) continue;
            herramientas.push_back({{"name", t.name},
                                    {"title", t.title},
                                    {"category", t.category},
                                    {"description", mcp::traducirParaVer(t.description)},
                                    {"inputSchema", mcp::esquemaParaVer(t.inputSchema)},
                                    {"readOnly", t.readOnly},
                                    {"destructive", t.destructive},
                                    {"aire", core_->aire().clase(t.name) != mcp::ClaseAire::Normal}});
        }
        for (const auto& [id, titulo] : core_->categoryTitles())
            if (!a->contains("solo") && permite(perfil, id, true)) categorias.push_back({{"id", id}, {"titulo", titulo}});
    }
    // En tandas: el catálogo entero (con los esquemas) no entra en un solo mensaje.
    std::size_t i = 0;
    bool primero = true;
    do {
        json tanda = json::array();
        for (std::size_t n = 0; n < kTanda && i < herramientas.size(); ++n, ++i) tanda.push_back(std::move(herramientas[i]));
        const bool mas = i < herramientas.size();
        if (primero) {
            mandar(cid, {{"type", "auth"},
                         {"ok", true},
                         {"aparato", it->second.aparato},
                         {"nombre", a->value("nombre", std::string())},
                         {"perfil", perfil},
                         {"lugar", it->second.lugar},
                         {"preferencias", a->value("preferencias", json::object())},
                         {"categorias", categorias},
                         {"salida", salidaDe(it->second.aparato)},
                         {"salidas", g_.salidas ? g_.salidas() : json::array()},
                         {"temas", [] {
                              json t = json::array();
                              for (const Tema& x : temas()) t.push_back(x.id);
                              return t;
                          }()},
                         {"tarjetas_apagadas", [] { // las de módulos apagados: el tablero web no las ofrece
                              json t = json::array();
                              for (const modulos::Modulo& m : modulos::catalogo())
                                  if (!modulos::prendido(m.id))
                                      for (const std::string& x : m.tarjetas) t.push_back(x);
                              return t;
                          }()},
                         {"herramientas", tanda},
                         {"mas", mas}});
            primero = false;
        } else {
            mandar(cid, {{"type", "herramientas"}, {"herramientas", tanda}, {"mas", mas}});
        }
    } while (i < herramientas.size());
}

void ControlWeb::entrada(const std::string& cid, const std::string& aparato, const json& msg) {
    if (!conns_.count(cid)) {
        // Una conexión de antes de que la app arrancara de nuevo (el gateway la sigue teniendo).
        if (aparato.empty() || buscarAparato(aparato) == nullptr) {
            emit cortar(QString::fromStdString(cid), "");
            return;
        }
        conexion(cid, aparato, true, "", "");
    }
    const std::string t = textoDe(msg, "type");
    if (t == "llamar") llamar(cid, msg);
    else if (t == "mirar") mirar(cid, msg);
    else if (t == "hola") enviarAuth(cid);
    else if (t == "preferencias") preferencias(cid, msg);
    else if (t == "replica") {
        const json* a = buscarAparato(conns_[cid].aparato);
        // El tablero entero no es para el teléfono de una página.
        if (g_.replica && a != nullptr && !a->contains("solo")) g_.replica(cid, conns_[cid].aparato, a->value("perfil", json::array()), msg);
    } else if (t == "salida") {
        if (const std::string e = setSalida(conns_[cid].aparato, textoDe(msg, "salida")); !e.empty()) {
            json m = mensajeSalida(conns_[cid].aparato);
            m["error"] = e;
            mandar(cid, m);
        }
    }
}

void ControlWeb::preferencias(const std::string& cid, const json& msg) {
    const json d = msg.contains("datos") ? msg["datos"] : json();
    json* a = buscarAparato(conns_[cid].aparato);
    if (a == nullptr || !d.is_object() || d.dump().size() > 8192) return;
    (*a)["preferencias"] = d;
    guardar();
    // Las otras pestañas o aparatos abiertos con el mismo registro lo ven en el acto (la
    // disposición de las tarjetas vuelve igual en todos).
    QStringList otras;
    for (const auto& [id, c] : conns_)
        if (id != cid && c.aparato == conns_[cid].aparato) otras << QString::fromStdString(id);
    if (!otras.isEmpty()) emit enviar(otras, json{{"type", "preferencias"}, {"datos", d}});
}

void ControlWeb::llamar(const std::string& cid, const json& msg) {
    Conn& c = conns_[cid];
    const json id = msg.contains("id") ? msg["id"] : json();
    const auto responder = [this, cid, id](bool ok, const json& datosOError) {
        json r{{"type", "resultado"}, {"id", id}, {"ok", ok}};
        r[ok ? "datos" : "error"] = datosOError;
        mandar(cid, r);
    };
    const json* a = buscarAparato(c.aparato);
    if (a == nullptr || core_ == nullptr)
        return responder(false, traducir("control-web", "La app no está lista para recibir órdenes."));
    // El límite por aparato (un joystick que se vuelve loco no tapa a la app).
    const std::int64_t ahora = ahoraMs();
    while (!c.llamadas.empty() && ahora - c.llamadas.front() > 1000) c.llamadas.pop_front();
    if (static_cast<int>(c.llamadas.size()) >= kLlamadasPorSegundo())
        return responder(false, traducir("control-web", "Demasiadas órdenes por segundo: esperá un momento."));
    c.llamadas.push_back(ahora);

    const std::string pedida = textoDe(msg, "herramienta");
    const std::string h = core_->nombreActual(pedida);
    json args = msg.contains("args") && msg["args"].is_object() ? msg["args"] : json::object();
    // Un aparato acotado (el teléfono del moderador de UNA sala): lo suyo pisa lo que mande la página,
    // que es un botón que cualquiera cambia. Lo hace cumplir la herramienta (oficio: `datos.acotado`).
    if (const json ac = a->value("acota", json::object()); ac.is_object() && ac.contains(h) && ac[h].is_object())
        args.merge_patch(ac[h]);
    // Una página con permisos propios que puede deshacer (la planilla): solo lo que hizo un teléfono,
    // no lo de la computadora (la pila de pasos es una sola).
    if (a->contains("solo") && h == "oficio" && textoDe(args, "accion") == "deshacer") {
        if (!args.contains("datos") || !args["datos"].is_object()) args["datos"] = json::object();
        args["datos"]["soloDeAfuera"] = true;
    }
    const mcp::Tool* tool = core_->findTool(h);
    if (tool == nullptr) {
        auditar(c.aparato, llenar(traducir("control-web", "pidió «%1», que no existe"), {pedida}));
        return responder(false, llenar(traducir("control-web", "No existe la herramienta «%1»."), {pedida}));
    }
    if (a->contains("solo") && !puede(*a, *tool, args)) {
        const std::string accion = textoDe(args, "accion");
        auditar(c.aparato, llenar(traducir("control-web", "RECHAZADA %1 (no es de las de su página)"), {accion.empty() ? h : h + " " + accion}));
        return responder(false, traducir("control-web", "Este teléfono no puede hacer eso. Se hace en la computadora."));
    }
    if (!puede(*a, *tool)) {
        auditar(c.aparato, llenar(traducir("control-web", "RECHAZADA %1 (categoría «%2» fuera de su perfil)"), {h, tool->category}));
        return responder(false, llenar(traducir("control-web", "«%1» (categoría «%2») no está en el perfil de este aparato. "
                                                               "Lo amplía una persona desde la app."),
                                       {h, tool->category}));
    }
    // El mismo pedido otra vez (el teléfono lo repite con su número si se cortó antes de la respuesta):
    // se contesta lo que pasó la primera, sin hacerlo de nuevo. Un gol tocado dos veces es uno.
    const std::string pedido = msg.contains("pedido") && msg["pedido"].is_string() && msg["pedido"].get<std::string>().size() <= 64
                                   ? c.aparato + ":" + msg["pedido"].get<std::string>()
                                   : std::string();
    for (auto it = hechos_.begin(); it != hechos_.end();) it = ahora - it->second.ms > 5 * 60 * 1000 ? hechos_.erase(it) : std::next(it);
    if (!pedido.empty())
        if (const auto it = hechos_.find(pedido); it != hechos_.end()) {
            auditar(c.aparato, llenar(traducir("control-web", "repetido, no se hace de nuevo: %1"), {h}));
            if (!it->second.terminado) {
                it->second.esperan.push_back({cid, id});
                return;
            }
            json m = it->second.respuesta;
            m["id"] = id;
            m["repetido"] = true;
            return mandar(cid, m);
        }
    const bool confirmado = msg.value("confirmado", false);
    if (!confirmado && core_->hayAire() && core_->aire().esDeAire(h, args)) {
        auditar(c.aparato, llenar(traducir("control-web", "a confirmar (de aire, con aire) %1 %2"),
                                  {h, mcp::Traza::resumir(args, 220)}));
        mandar(cid, {{"type", "confirmar"},
                     {"id", id},
                     {"herramienta", h},
                     {"texto", llenar(traducir("control-web", "«%1» cambia lo que sale y hay aire (transmisión o "
                                                              "grabación). ¿Lo hacés igual?"),
                                      {tool->title.empty() ? h : tool->title})}});
        return;
    }
    auditar(c.aparato, confirmado ? llenar(traducir("control-web", "llamó (confirmada) %1 %2"), {h, mcp::Traza::resumir(args, 220)})
                                  : llenar(traducir("control-web", "llamó %1 %2"), {h, mcp::Traza::resumir(args, 220)}));
    // Una persona apretando, como la botonera: no pasa por la aprobación del
    // asistente ni por la guarda de aire (la confirmó en su pantalla).
    mcp::CallContext ctx{"control-web:" + c.aparato, "", "control-web:" + c.aparato, true, {}};
    ctx.salida = salidaDe(c.aparato); // la que maneja el aparato (PLAN-SALIDAS)
    QPointer<ControlWeb> yo(this);
    std::optional<std::vector<std::string>> recibe; // lo único que su página declaró que necesita de esta herramienta
    if (const json r = a->value("recibe", json::object()); r.contains(h)) recibe = r[h].get<std::vector<std::string>>();
    if (!pedido.empty()) hechos_[pedido] = Hecho{ahora, false, json(), {}};
    core_->callTool({{"name", h}, {"arguments", args}},
                    [yo, cid, id, h, recibe, pedido](json r) {
                        if (!yo) return;
                        const bool ok = !r.value("isError", false);
                        json d = datosDe(r.contains("structuredContent") ? r["structuredContent"] : json(),
                                         r.value("content", json::array()));
                        if (ok && recibe && d.is_structured()) d = soloEso(d, *recibe); // un «Cambiado.» suelto pasa
                        json m{{"type", "resultado"}, {"ok", ok}};
                        m[ok ? "datos" : "error"] = d;
                        std::vector<std::pair<std::string, json>> otros;
                        if (const auto it = yo->hechos_.find(pedido); !pedido.empty() && it != yo->hechos_.end()) {
                            it->second.terminado = true;
                            it->second.respuesta = m;
                            otros.swap(it->second.esperan);
                        }
                        otros.insert(otros.begin(), {cid, id});
                        for (const auto& [conn, cual] : otros) {
                            if (!yo->conns_.count(conn)) continue; // se fue mientras tanto
                            json x = m;
                            x["id"] = cual;
                            yo->mandar(conn, x);
                        }
                    },
                    ctx);
}

std::string ControlWeb::motivoTema(const json& aparato, const Tema& t) const {
    if (core_ == nullptr) return traducir("control-web", "la app no está lista");
    int hay = 0;
    for (const auto& h : t.herramientas) {
        const mcp::Tool* tool = core_->findTool(h);
        if (tool == nullptr) continue;
        ++hay;
        if (!puede(aparato, *tool))
            return llenar(traducir("control-web", "necesita la categoría «%1», que no está en el perfil"), {tool->category});
    }
    return hay == 0 ? traducir("control-web", "no está disponible en esta app") : std::string();
}

void ControlWeb::mirar(const std::string& cid, const json& msg) {
    auto it = conns_.find(cid);
    if (it == conns_.end()) return;
    Conn& c = it->second;
    const json* a = buscarAparato(c.aparato);
    const json aparato = a != nullptr ? *a : json::object();
    std::set<std::string> nuevos;
    json rechazados = json::array();
    for (const auto& x : msg.value("temas", json::array())) {
        if (!x.is_string()) continue;
        const std::string id = x.get<std::string>();
        const auto t = std::find_if(temas().begin(), temas().end(), [&](const Tema& y) { return y.id == id; });
        const std::string motivo =
            t == temas().end() ? llenar(traducir("control-web", "no hay un tema «%1»"), {id}) : motivoTema(aparato, *t);
        if (motivo.empty()) nuevos.insert(id);
        else rechazados.push_back({{"tema", id}, {"error", motivo}});
    }
    std::set<std::string> agregados;
    std::set_difference(nuevos.begin(), nuevos.end(), c.temas.begin(), c.temas.end(),
                        std::inserter(agregados, agregados.begin()));
    c.temas = nuevos;
    json lista = json::array();
    for (const auto& x : nuevos) lista.push_back(x);
    mandar(cid, {{"type", "mirando"}, {"temas", lista}, {"rechazados", rechazados}});
    // Lo que ya se sabe de lo recién pedido, ya (sin esperar a que cambie). Lo
    // que nadie miraba arranca acá abajo y su primera consulta le llega a todos.
    const std::string sal = salidaDe(c.aparato);
    for (const auto& t : agregados) {
        const auto s = sondeos_.find(claveSondeo(t, sal));
        if (s != sondeos_.end() && !s->second.ultimo.empty())
            mandar(cid, {{"type", "estado"}, {"tema", t}, {"datos", s->second.datos}});
    }
    reacomodarSondeos();
}

void ControlWeb::reacomodarSondeos() {
    // Uno por tema y salida mirados; «mirando» avisa por tema (lo mire una salida o varias).
    std::map<std::string, std::pair<std::string, std::string>> mirados; // clave -> (tema, salida)
    for (const auto& [cid, c] : conns_) {
        const std::string sal = salidaDe(c.aparato);
        for (const auto& t : c.temas) mirados[claveSondeo(t, sal)] = {t, sal};
    }
    std::set<std::string> temasAntes, temasAhora;
    for (const auto& [k, s] : sondeos_) temasAntes.insert(s.tema);
    for (const auto& [k, ts] : mirados) temasAhora.insert(ts.first);
    for (auto it = sondeos_.begin(); it != sondeos_.end();) {
        if (mirados.count(it->first)) ++it;
        else it = sondeos_.erase(it); // nadie lo mira: no se consulta más
    }
    for (const auto& tema : temasAntes)
        if (!temasAhora.count(tema) && g_.mirando) g_.mirando(tema, false);
    for (const auto& [clave, ts] : mirados) {
        if (sondeos_.count(clave)) continue;
        const auto t = std::find_if(temas().begin(), temas().end(), [&](const Tema& y) { return y.id == ts.first; });
        if (t == temas().end()) continue;
        Sondeo& s = sondeos_[clave];
        s.tema = ts.first;
        s.salida = ts.second;
        s.timer = std::make_unique<QTimer>();
        s.timer->setInterval(t->periodoMs);
        const std::string k = clave;
        connect(s.timer.get(), &QTimer::timeout, this, [this, k]() { sondear(k); });
        s.timer->start();
        if (!temasAntes.count(ts.first) && g_.mirando) {
            g_.mirando(ts.first, true);
            temasAntes.insert(ts.first); // una vez por tema
        }
        sondear(clave);
    }
}

void ControlWeb::sondear(const std::string& clave) {
    auto it = sondeos_.find(clave);
    if (it == sondeos_.end() || core_ == nullptr) return;
    Sondeo& s = it->second;
    const std::string tema = s.tema, salida = s.salida;
    const std::int64_t ahora = ahoraMs();
    if (s.enCurso && ahora - s.desdeMs < kSondeoTrabadoMs()) return; // la consulta anterior todavía no volvió
    const auto t = std::find_if(temas().begin(), temas().end(), [&](const Tema& y) { return y.id == tema; });
    if (t == temas().end()) return;
    std::vector<std::string> herramientas;
    for (const auto& h : t->herramientas)
        if (core_->findTool(h) != nullptr) herramientas.push_back(h);
    if (herramientas.empty()) return;
    s.enCurso = true;
    s.desdeMs = ahora;
    // Son lecturas fijas y sin argumentos: van directo a la herramienta, sin pasar
    // por el despachador (que dejaría una línea en el registro cada 66 ms).
    auto acumulado = std::make_shared<json>(json::object());
    // Cada paso se sostiene solo mientras una herramienta no contestó (la
    // respuesta guarda el paso); el lambda se ve a sí mismo por un puntero débil
    // para no quedar dando vueltas en un ciclo.
    auto paso = std::make_shared<std::function<void(std::size_t)>>();
    std::weak_ptr<std::function<void(std::size_t)>> debil = paso;
    QPointer<ControlWeb> yo(this);
    const std::int64_t desde = ahora;
    *paso = [yo, clave, tema, salida, herramientas, acumulado, debil, desde](std::size_t i) {
        if (!yo) return;
        auto si = yo->sondeos_.find(clave);
        if (si == yo->sondeos_.end() || si->second.desdeMs != desde) return; // nadie lo mira, o vuelta vieja
        if (i >= herramientas.size()) {
            Sondeo& s = si->second;
            s.enCurso = false;
            const json datos = herramientas.size() == 1 ? (*acumulado)[herramientas[0]] : *acumulado;
            std::string v = volcar(datos);
            if (v == s.ultimo) return; // no cambió: no se manda nada
            s.ultimo = std::move(v);
            s.datos = datos;
            QStringList a;
            for (const auto& [cid, c] : yo->conns_)
                if (c.temas.count(tema) && yo->salidaDe(c.aparato) == salida) a << QString::fromStdString(cid);
            if (!a.isEmpty()) emit yo->enviar(a, json{{"type", "estado"}, {"tema", tema}, {"datos", datos}});
            return;
        }
        auto fuerte = debil.lock();
        if (!fuerte) return;
        const mcp::Tool* tool = yo->core_ != nullptr ? yo->core_->findTool(herramientas[i]) : nullptr;
        if (tool == nullptr || !tool->run) {
            (*fuerte)(i + 1);
            return;
        }
        const std::string h = herramientas[i];
        auto llamado = std::make_shared<bool>(false);
        try {
            // Sin despachador no hay contexto: una herramienta de salida la recibe en los argumentos.
            const json args = tool->porSalida && !salida.empty() ? json{{"salida", salida}} : json::object();
            tool->run(args, [fuerte, acumulado, h, i, llamado](mcp::ToolResult r) {
                if (*llamado) return; // una sola respuesta
                *llamado = true;
                (*acumulado)[h] = r.isError ? json{{"error", datosDe(nullptr, r.content)}} : datosDe(r.structured, r.content);
                (*fuerte)(i + 1);
            });
        } catch (const std::exception& e) {
            if (!*llamado) {
                *llamado = true;
                (*acumulado)[h] = {{"error", llenar(traducir("control-web", "la herramienta falló: %1"), {e.what()})}};
                (*fuerte)(i + 1);
            }
        }
    };
    (*paso)(0);
}

std::string ControlWeb::salidaExistente(const std::string& salida) const {
    if (salida.empty()) return {};
    if (!g_.salidas) return salida; // sin la lista (pruebas sin app): se confía
    const json lista = g_.salidas();
    for (const auto& s : lista)
        if (s.value("id", std::string()) == salida) return salida;
    const QString pedida = QString::fromStdString(salida);
    for (const auto& s : lista)
        if (QString::fromStdString(s.value("nombre", std::string())).compare(pedida, Qt::CaseInsensitive) == 0)
            return s.value("id", std::string());
    return {};
}

std::string ControlWeb::salidaDe(const std::string& aparato) const {
    const json* a = buscarAparato(aparato);
    if (a == nullptr) return {};
    const std::string s = salidaExistente(a->value("salida", std::string()));
    // La por omisión se maneja como "" (lo que no dice salida va a esa).
    if (g_.salidas)
        for (const auto& x : g_.salidas())
            if (x.value("id", std::string()) == s && x.value("por_omision", false)) return {};
    return s;
}

json ControlWeb::mensajeSalida(const std::string& aparato) const {
    return {{"type", "salida"}, {"salida", salidaDe(aparato)}, {"salidas", g_.salidas ? g_.salidas() : json::array()}};
}

std::string ControlWeb::setSalida(const std::string& aparato, const std::string& salida) {
    json* a = buscarAparato(aparato);
    if (a == nullptr) return traducir("control-web", "no hay ese aparato");
    std::string id;
    if (!salida.empty()) {
        id = salidaExistente(salida);
        if (id.empty()) return llenar(traducir("control-web", "no hay una salida «%1»"), {salida});
    }
    if (id.empty()) a->erase("salida");
    else (*a)["salida"] = id;
    guardar();
    auditar(aparato, llenar(traducir("control-web", "maneja la salida «%1»"), {id.empty() ? std::string("-") : id}));
    // A todas sus conexiones: la salida nueva y, de lo que miran, lo de esa salida.
    const json m = mensajeSalida(aparato);
    const std::string sal = salidaDe(aparato);
    reacomodarSondeos();
    for (const auto& [cid, c] : conns_) {
        if (c.aparato != aparato) continue;
        mandar(cid, m);
        for (const auto& t : c.temas)
            if (const auto s = sondeos_.find(claveSondeo(t, sal)); s != sondeos_.end() && !s->second.ultimo.empty())
                mandar(cid, {{"type", "estado"}, {"tema", t}, {"datos", s->second.datos}});
    }
    emit aparatosCambio();
    return {};
}

void ControlWeb::salidasCambiaron() {
    const std::string ahora = g_.salidas ? volcar(g_.salidas()) : std::string();
    if (ahora == ultimasSalidas_) return;
    ultimasSalidas_ = ahora;
    reacomodarSondeos(); // la de un aparato puede haber dejado de existir: vuelve a la por omisión
    for (const auto& [cid, c] : conns_) mandar(cid, mensajeSalida(c.aparato));
    emit aparatosCambio();
}

// ============================================================================
// Interfaz
// ============================================================================

QVariantList ControlWeb::salidasUi() const { return aQv(g_.salidas ? g_.salidas() : json::array()).toList(); }

void ControlWeb::salidaUi(const QString& aparato, const QString& salida) {
    avisarError(QString::fromStdString(setSalida(aparato.toStdString(), salida.toStdString())));
}

QVariantList ControlWeb::aparatosUi() const {
    QVariantList out;
    for (const auto& a : aparatos()) {
        QVariantMap m = aQv(a).toMap();
        m["perfil"] = QString::fromStdString(perfilTexto(a.value("perfil", json::array())));
        m["categorias"] = aQv(a.value("perfil", json::array()));
        out << m;
    }
    return out;
}

QVariantList ControlWeb::solicitudesUi() const {
    QVariantList out;
    for (const auto& s : solicitudes()) {
        QVariantMap m = aQv(s).toMap();
        m["perfil"] = QString::fromStdString(perfilTexto(s.value("perfil", json::array())));
        out << m;
    }
    return out;
}

void ControlWeb::aprobarUi(const QString& sol, bool aprobar, const QString& categorias) {
    const json r = resolverSolicitud(sol.toStdString(), aprobar, categorias.trimmed().isEmpty() ? json() : perfilDeTexto(categorias), true);
    avisarError(QString::fromStdString(textoDe(r, "error")));
}

QString ControlWeb::perfilUi(const QString& aparato, const QString& categorias) {
    return QString::fromStdString(setPerfil(aparato.toStdString(), perfilDeTexto(categorias), true));
}

bool ControlWeb::quitarUi(const QString& aparato) { return quitar(aparato.toStdString()); }

} // namespace ba::app::control

#include "moc_ControlWeb.cpp"
