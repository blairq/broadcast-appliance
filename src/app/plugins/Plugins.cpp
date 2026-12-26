// src/app/plugins/Plugins.cpp — ver Plugins.hpp

#include "plugins/Plugins.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "fault/ModoSeguro.hpp"
#include "i18n/I18nTexto.hpp"
#include "ajustes/Ajustes.hpp"
#include "modulos/Modulos.hpp"

#include "net/Descargas.hpp"

#include <QPointer>
#include "Permisos.hpp"
#include "Piezas.hpp" // motor::resondearSinAviso
#include "control/BusEventos.hpp"
#include "plugins/Hijo.hpp"

#include "arranque/RuntimeMotor.hpp"
#include "net/Credentials.hpp"
#include "platform/Paths.hpp"
#include "ptz/ControlCamaras.hpp"
#include "ptz/PtzPlugin.hpp"
#include "ui/Formulario.hpp"
#include "ui/OperatorMessages.hpp"
#include "video/CatalogoGst.hpp"
#include "ui/VideoViewModel.hpp"
#include "video/VideoGrafos.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QUrl>

#include "emision/FuentesApp.hpp"
#include "diag/Registro.hpp"
#include "platform/Hilo.hpp"

#if defined(BA_HAVE_GST)
#include <gst/gst.h>
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <QCryptographicHash>
#include <QFile>

#include <fstream>
#include <sstream>
#include <thread>
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

namespace fs = std::filesystem;

namespace ba::app::plugins {

namespace {
using json = nlohmann::json;

QString q(const fs::path& p) { return QString::fromStdWString(p.wstring()); }
QString q(const std::string& s) { return QString::fromStdString(s); }

QVariant qv(const json& j) {
    if (j.is_null()) return {};
    if (j.is_array() || j.is_object())
        return QJsonDocument::fromJson(QByteArray::fromStdString(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).toVariant();
    return QJsonDocument::fromJson(QByteArray::fromStdString(json::array({j}).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)))
        .toVariant()
        .toList()
        .value(0);
}

json dejson(const QVariant& v) {
    const QByteArray b = QJsonDocument::fromVariant(QVariantList{v}).toJson(QJsonDocument::Compact);
    const json j = json::parse(b.toStdString(), nullptr, false);
    return j.is_array() && !j.empty() ? j[0] : json();
}

json leerJson(const fs::path& p) {
    std::ifstream f(p);
    if (!f) return json::object();
    json j = json::parse(f, nullptr, false);
    return j.is_discarded() ? json::object() : j;
}

bool escribirTexto(const fs::path& p, const std::string& s) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << s;
    return static_cast<bool>(f);
}

std::string leerTexto(const fs::path& p, size_t max = 200000) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (s.size() > max) s = ba::i18n::llenar(ba::i18n::traducir("plugins", "%1\n…(cortado)"), {s.substr(0, max)});
    return s;
}

/// Un id es una carpeta: minúsculas, números y guiones.
bool idValido(const std::string& id) {
    if (id.empty() || id.size() > 64 || id[0] == '.' || id[0] == '_') return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

/// Una ruta relativa adentro de la carpeta del plugin (nada de «..», ni absolutas, ni _libs).
bool rutaValida(const std::string& r) {
    if (r.empty() || r[0] == '/' || r[0] == '\\' || r.find(':') != std::string::npos) return false;
    const fs::path p(r);
    for (const auto& parte : p)
        if (parte == ".." || parte == "_libs") return false;
    return true;
}

bool coincide(const std::string& patron, const std::string& nombre) {
    // "plugin/canal", "*/canal", "plugin/*"
    const auto a = patron.find('/'), b = nombre.find('/');
    const std::string pp = a == std::string::npos ? "*" : patron.substr(0, a),
                      pc = a == std::string::npos ? patron : patron.substr(a + 1);
    const std::string np = nombre.substr(0, b), nc = b == std::string::npos ? "" : nombre.substr(b + 1);
    return (pp == "*" || pp == np) && (pc == "*" || pc == nc);
}

/// El entorno de un Python del programa: el del sistema sin PYTHON* (corre con -I igual).
QProcessEnvironment entornoPython() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString& k : env.keys())
        if (k.startsWith("PYTHON")) env.remove(k);
    return env;
}

inline int kMaxCaidas() { return ba::ajustes::entero("plugins.maxCaidas", 5); }
inline qint64 kVentanaCaidasMs() { return ba::ajustes::entero64("plugins.ventanaCaidasS", 60) * 1000; }
} // namespace

struct Plugins::Proceso {
    std::unique_ptr<Hijo> p;
    QByteArray pendiente; ///< stdout sin línea completa
    QByteArray errPendiente;
    std::string estado = "apagado"; ///< apagado | arrancando | corriendo | reiniciando | caido | dependencias
    std::string error;
    json estadoPlugin;              ///< lo que dijo con plugin.estado(...)
    json declarado = json::array(); ///< entradas, tarjetas, ptz, controles, escuchas
    std::vector<std::string> escucha;
    std::deque<std::string> registro;
    int puerto = 0;
    qint64 desde = 0;
    std::vector<qint64> caidas;
    int reinicios = 0;
    bool listo = false;
    bool porPedido = false; ///< se cerró porque se pidió (no es una caída)
    std::vector<std::function<void(json)>> alListo;
    QTimer* reintento = nullptr;
    QTimer* plazo = nullptr;
    std::string python;
    std::string sdkVersion;
};

Plugins::Plugins(AppRuntime& rt, VideoViewModel* video, ptz::ControlCamaras* camaras,
                 OperatorMessages* mensajes, QObject* parent)
    : QObject(parent), rt_(rt), video_(video), camaras_(camaras), mensajes_(mensajes) {
    carpeta_ = rt.dataRoot() / "Plugins";
    logs_ = ba::platform::dataRoot() / "Logs" / "plugins";
    config_ = rt.dataRoot() / "Config" / "plugins.json";
    credenciales_ = q(ba::platform::credentialsDir());
    std::error_code ec;
    fs::create_directories(carpeta_, ec);
    fs::create_directories(logs_, ec);
    // El PTZ «plugin» manda sus órdenes por acá.
    auto& e = ptz::PtzPlugin::enlace();
    e.pedir = [this](const QString& plugin, const std::string& accion, const json& args) {
        pedir(plugin.toStdString(), accion, args, [plugin, accion](json r) {
            if (!r.value("ok", false))
                ba::diag::registro().linea(ba::diag::Nivel::Aviso, "plugins", 0,
                                           plugin.toStdString() + " " + accion + ": " + r.value("error", std::string()));
        });
    };
    e.capacidades = [this](const QString& plugin, const QString& entrada) -> json {
        auto it = procesos_.find(plugin.toStdString());
        if (it == procesos_.end() || it->second->estado != "corriendo") return nullptr;
        for (const auto& d : it->second->declarado)
            if (d.value("t", "") == "ptz" && d.value("entrada", "") == entrada.toStdString())
                return d.value("capacidades", json::object());
        return nullptr;
    };
    // Los que salieron de un ejemplo de la app se ponen al día con ella.
    actualizarEjemplos();
}

Plugins::~Plugins() {
    guardarValores();
    auto& e = ptz::PtzPlugin::enlace();
    e.pedir = nullptr;
    e.capacidades = nullptr;
    for (auto& [id, pr] : procesos_) {
        if (!pr->p) continue;
        pr->porPedido = true;
        pr->p->disconnect(this);
        pr->p->escribir("{\"t\":\"chau\"}\n");
        pr->p->cerrarEntrada();
        pr->p->terminar();
        // ~Hijo lo mata (al grupo) si sigue vivo.
    }
    for (auto& [n, pe] : pendientes_)
        delete pe.timer;
}

fs::path Plugins::python() const {
#if defined(_WIN32)
    return ba::platform::bundleRoot() / "python" / "python.exe";
#else
    return ba::platform::bundleRoot() / "python" / "bin" / "python3";
#endif
}
fs::path Plugins::sdk() const { return ba::platform::bundleRoot() / "plugins-python" / "sdk"; }
fs::path Plugins::ejemplos() const { return ba::platform::bundleRoot() / "plugins-python" / "ejemplos"; }

// --- Guardado ------------------------------------------------------------------------------

json Plugins::leerActivos() const {
    return config::leerObjeto(config_).value("activos", json::array());
}

void Plugins::guardarActivos() const {
    json activos = json::array();
    for (const auto& [id, pr] : procesos_)
        if (pr->estado != "apagado" && !porHoy_.contains(id)) activos.push_back(id);
    config::guardar(config_, {{"activos", activos}});
}

// --- Aprobados para el aire ----------------------------------------------------------------

namespace {
/// Lo que NO es código: dependencias bajadas, datos del plugin, cachés de Python y
/// lo que escribe la app (los valores del panel).
bool volatil(const std::string& rel) {
    return rel.rfind("_libs", 0) == 0 || rel.rfind("datos", 0) == 0 || rel.find("__pycache__") != std::string::npos ||
           rel == ".panel.json" || (rel.size() > 4 && rel.compare(rel.size() - 4, 4, ".pyc") == 0) ||
           rel.find(".DS_Store") != std::string::npos || (rel.size() > 4 && rel.compare(rel.size() - 4, 4, ".log") == 0);
}
} // namespace

namespace {
/// Lo que la app escribe en plugin.json y no es código: no cuenta para el hash
/// (cambiar un ajuste no le quita la aprobación; el mismo ejemplo instalado con
/// otro id es el mismo código). `categoria` ordena los ejemplos en «Nuevo desde un
/// ejemplo»: sumársela a un ejemplo no tiene que «actualizar» las copias instaladas.
const char* const kNoEsCodigo[] = {"config", "id", "ejemplo", "ejemplo_huella", "categoria"};

/// El hash de una carpeta de plugin: un hash por archivo (nombre + contenido) y
/// el total sobre la lista, así se puede decir QUÉ archivo cambió. `v` 1 es el de
/// antes (plugin.json entero), para las aprobaciones viejas.
std::string hashCarpeta(const fs::path& dir, std::vector<std::string>* archivos, int v = 2) {
    std::vector<std::string> rels;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const std::string r = fs::relative(it->path(), dir, ec).generic_string();
        if (volatil(r)) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (it->is_regular_file()) rels.push_back(r);
    }
    std::sort(rels.begin(), rels.end());
    QCryptographicHash total(QCryptographicHash::Sha256);
    for (const std::string& r : rels) {
        QCryptographicHash h(QCryptographicHash::Sha256);
        if (v >= 2 && r == "plugin.json") {
            json man = leerJson(dir / r);
            for (const char* k : kNoEsCodigo) man.erase(k);
            h.addData(QByteArray::fromStdString(man.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)));
        } else {
            QFile f(q(dir / r));
            if (f.open(QIODevice::ReadOnly)) h.addData(&f);
        }
        const QByteArray uno = h.result().toHex();
        total.addData(QByteArray::fromStdString(r));
        total.addData(QByteArrayView("\0", 1));
        total.addData(uno);
        if (archivos) archivos->push_back(r + "=" + uno.toStdString());
    }
    return total.result().toHex().toStdString();
}
} // namespace

std::string Plugins::hashCodigo(const std::string& id, std::vector<std::string>* archivos) const {
    return hashCarpeta(carpetaDe(id), archivos);
}

json Plugins::leerAprobados() const {
    // Por id del plugin, bajo «aprobados» (un id no choca con `esquema`).
    const json j = config::leerObjeto(rt_.dataRoot() / "Config" / "plugins-aprobados.json").value("aprobados", json::object());
    return j.is_object() ? j : json::object();
}

json Plugins::aprobar(const std::string& id, const std::string& quien) {
    if (!idValido(id) || !fs::exists(carpetaDe(id) / "plugin.json")) return {{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id})}};
    std::vector<std::string> archivos;
    const std::string h = hashCodigo(id, &archivos);
    json a = leerAprobados();
    a[id] = {{"hash", h}, {"v", 2}, {"ms", QDateTime::currentMSecsSinceEpoch()}, {"quien", quien}, {"archivos", archivos}};
    config::guardar(rt_.dataRoot() / "Config" / "plugins-aprobados.json", {{"aprobados", a}});
    emit cambio();
    return {{"id", id}, {"hash", h}, {"archivos", archivos.size()}};
}

std::string Plugins::desaprobar(const std::string& id) {
    json a = leerAprobados();
    if (!a.contains(id)) return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no estaba aprobado"), {id});
    a.erase(id);
    config::guardar(rt_.dataRoot() / "Config" / "plugins-aprobados.json", {{"aprobados", a}});
    emit cambio();
    return {};
}

bool Plugins::aprobadoVigente(const std::string& id) const {
    const json a = leerAprobados();
    if (!a.contains(id)) return false;
    const std::string h = a[id].value("hash", std::string());
    // Las de antes se hicieron con plugin.json entero (v 1).
    return h == hashCodigo(id) || (a[id].value("v", 1) < 2 && h == hashCarpeta(carpetaDe(id), nullptr, 1));
}

json Plugins::aprobados() const {
    json out = json::object();
    const json todos = leerAprobados(); // en un local: .items() de un temporal queda colgado
    for (const auto& [id, d] : todos.items()) {
        std::vector<std::string> ahora;
        const bool existe = fs::exists(carpetaDe(id) / "plugin.json");
        const int v = d.value("v", 1);
        const std::string h = existe ? hashCarpeta(carpetaDe(id), &ahora, v < 2 ? 1 : 2) : std::string();
        json x{{"hash", d.value("hash", std::string())}, {"ms", d.value("ms", 0LL)}, {"quien", d.value("quien", std::string())},
               {"vigente", existe && aprobadoVigente(id)}};
        if (!x["vigente"].get<bool>() && existe) {
            // Qué cambió: archivos nuevos, borrados o con otro contenido.
            std::set<std::string> antes, despues;
            for (const auto& s : d.value("archivos", json::array())) antes.insert(s.get<std::string>());
            for (const auto& s : ahora) despues.insert(s);
            json cambiaron = json::array();
            for (const auto& s : despues) if (!antes.count(s)) cambiaron.push_back(s.substr(0, s.find('=')));
            for (const auto& s : antes)
                if (!despues.count(s)) {
                    const std::string n = s.substr(0, s.find('='));
                    if (std::find(cambiaron.begin(), cambiaron.end(), n) == cambiaron.end()) cambiaron.push_back(n);
                }
            x["cambiaron"] = cambiaron;
        }
        out[id] = x;
    }
    return out;
}

void Plugins::arrancarGuardados() {
    // Modo seguro (F1-10): ninguno arranca solo; siguen activos para el arranque normal.
    if (ba::fault::delProceso().apagada(ba::fault::Pieza::PluginsPython)) return;
    if (!modulos::prendido("plugins")) return; // el módulo apagado: siguen activos para cuando se prenda
    for (const auto& id : leerActivos())
        if (id.is_string() && fs::exists(carpetaDe(id.get<std::string>()) / "plugin.json"))
            activar(id.get<std::string>(), true, [](json) {});
}

// --- Lo que hay -----------------------------------------------------------------------------

json Plugins::estado(const std::string& id) const {
    const json man = leerJson(carpetaDe(id) / "plugin.json");
    json e{{"id", id},
           {"nombre", man.value("nombre", id)},
           {"descripcion", man.value("descripcion", std::string())},
           {"version", man.value("version", std::string())},
           {"dependencias", man.value("dependencias", json::array())},
           {"carpeta", carpetaDe(id).string()},
           {"estado", "apagado"}};
    if (const json sec = secretosDe(id); !sec.empty()) e["secretos"] = sec;
    // Un plugin que automatiza algo («cuando pasa X, hacé Y») se declara
    // disparador: aparece también en la lista de Disparadores.
    if (man.value("disparador", false)) e["disparador"] = true;
    // Qué herramientas puede llamar (T51): la lista del plugin.json, o todas si no la declara.
    e["herramientas"] = man.contains("herramientas") && man["herramientas"].is_array() ? man["herramientas"] : json("todas");
    if (const json ap = leerAprobados(); ap.contains(id))
        e["aprobado"] = ap[id].value("hash", std::string()) == hashCodigo(id) ? "vigente" : "cambio";
    auto it = procesos_.find(id);
    if (it == procesos_.end()) return e;
    const Proceso& p = *it->second;
    e["estado"] = p.estado;
    if (!p.error.empty()) e["error"] = p.error;
    if (!p.estadoPlugin.is_null()) e["dice"] = p.estadoPlugin;
    if (p.estado == "corriendo") {
        e["desde_s"] = (QDateTime::currentMSecsSinceEpoch() - p.desde) / 1000;
        e["puerto_medios"] = p.puerto;
        e["pid"] = p.p ? static_cast<long long>(p.p->pid()) : 0;
    }
    if (p.reinicios) e["reinicios"] = p.reinicios;
    json ent = json::array(), tar = json::array(), ptz = json::array(), ctl = json::array(),
         esc = json::array(), doc = json::array();
    for (const auto& d : p.declarado) {
        const std::string t = d.value("t", "");
        json x = d;
        x.erase("t");
        if (t == "entrada")
            ent.push_back(x);
        else if (t == "tarjeta")
            tar.push_back(x);
        else if (t == "ptz")
            ptz.push_back(x);
        else if (t == "control")
            ctl.push_back(x);
        else if (t == "escuchar")
            esc.push_back(d.value("canal", ""));
        else if (t == "documento")
            doc.push_back(x);
    }
    e["entradas"] = ent;
    e["tarjetas"] = tar;
    e["ptz"] = ptz;
    e["controles"] = ctl;
    if (!esc.empty()) e["escucha"] = esc;
    if (!doc.empty()) e["documentos"] = doc;
    if (const json pn = panel(id); !pn.is_null()) e["panel"] = pn;
    return e;
}

json Plugins::tiposDocumento() const {
    // Solo los que corren y terminaron de declararse: a uno apagado no se le puede
    // pedir que lea nada, y ofrecerlo en el tótem sería un paso que nunca anda.
    json out = json::array();
    for (const auto& [id, p] : procesos_) {
        if (!p || !p->listo || p->estado != "corriendo") continue;
        for (const auto& d : p->declarado) {
            if (d.value("t", "") != "documento") continue;
            const std::string nombre = d.value("nombre", std::string());
            if (nombre.empty()) continue;
            out.push_back({{"id", "plugin:" + id + "/" + nombre},
                           {"plugin", id},
                           {"nombre", nombre},
                           {"titulo", d.value("titulo", nombre)},
                           {"comoSeDice", d.value("como_se_dice", std::string(ba::i18n::traducir("plugins", "tu documento")))},
                           {"formatos", d.value("formatos", json::array())},
                           {"pais", d.value("pais", std::string())},
                           {"descripcion", d.value("descripcion", std::string())}});
        }
    }
    return out;
}

json Plugins::listar() const {
    json out = json::array();
    std::error_code ec;
    for (const auto& d : fs::directory_iterator(carpeta_, ec)) {
        const std::string id = d.path().filename().string();
        // .herramientas, .papelera: de la app, no plugins.
        if (!d.is_directory() || id.empty() || id[0] == '.' || !fs::exists(d.path() / "plugin.json"))
            continue;
        out.push_back(estado(id));
    }
    std::sort(out.begin(), out.end(),
              [](const json& a, const json& b) { return a.value("nombre", "") < b.value("nombre", ""); });
    return out;
}

json Plugins::ejemplosDisponibles() const {
    json out = json::array();
    std::error_code ec;
    // Por categoría (en este orden) y, adentro, primero los «ejemplo-…» (los moldes
    // para arrancar uno nuevo) y después los listos para usar. El orden del disco
    // cambia de un sistema a otro: la lista tiene que salir igual en todos.
    static const std::vector<std::string> kOrden{"inicio", "video", "automatizacion", "equipo", "superficie", "documentos"};
    auto rango = [](const std::string& c) {
        const auto it = std::find(kOrden.begin(), kOrden.end(), c);
        return static_cast<int>(it - kOrden.begin());
    };
    std::vector<json> todos;
    for (const auto& d : fs::directory_iterator(ejemplos(), ec)) {
        const json man = leerJson(d.path() / "plugin.json");
        if (man.empty()) continue;
        const std::string ej = d.path().filename().string();
        // El id para la copia: «ejemplo-video-gst» → «mi-video-gst».
        const std::string sugerido = ej.rfind("ejemplo-", 0) == 0 ? "mi-" + ej.substr(8) : "mi-" + ej;
        todos.push_back({{"ejemplo", ej},
                         {"nombre", man.value("nombre", std::string())},
                         {"descripcion", man.value("descripcion", std::string())},
                         {"categoria", man.value("categoria", std::string("otros"))},
                         {"molde", ej.rfind("ejemplo-", 0) == 0},
                         {"id_sugerido", sugerido.substr(0, 40)}});
    }
    std::sort(todos.begin(), todos.end(), [&](const json& a, const json& b) {
        const int ra = rango(a["categoria"].get<std::string>()), rb = rango(b["categoria"].get<std::string>());
        if (ra != rb) return ra < rb;
        if (a["molde"] != b["molde"]) return a["molde"].get<bool>();
        return a["ejemplo"].get<std::string>() < b["ejemplo"].get<std::string>();
    });
    for (auto& e : todos)
        out.push_back(std::move(e));
    return out;
}

json Plugins::ver(const std::string& id, const std::string& archivo) const {
    const fs::path dir = fs::exists(carpetaDe(id)) ? carpetaDe(id) : ejemplos() / id;
    if (!idValido(id) || !fs::exists(dir / "plugin.json"))
        return {{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id})}};
    json archivos = json::array();
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        const auto rel = fs::relative(it->path(), dir, ec);
        const std::string r = rel.generic_string();
        if (r.rfind("_libs", 0) == 0 || r.rfind("datos", 0) == 0 ||
            r.find("__pycache__") != std::string::npos) {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (it->is_regular_file())
            archivos.push_back({{"archivo", r}, {"bytes", static_cast<long long>(it->file_size(ec))}});
    }
    const json man = leerJson(dir / "plugin.json");
    const std::string a = archivo.empty() ? man.value("principal", std::string("plugin.py")) : archivo;
    json out{{"id", id}, {"carpeta", dir.string()}, {"manifiesto", man}, {"archivos", archivos}};
    if (rutaValida(a)) {
        out["archivo"] = a;
        out["contenido"] = leerTexto(dir / a);
    }
    if (fs::exists(carpetaDe(id))) out["estado"] = estado(id);
    return out;
}

// --- Escribir ---------------------------------------------------------------------------------

std::string Plugins::escribir(const std::string& id, const json& archivos, const json& manifiesto,
                              json* hecho) {
    if (!idValido(id)) return ba::i18n::llenar(ba::i18n::traducir("plugins", "id «%1»: minúsculas, números y guiones (es el nombre de la carpeta)"), {id});
    const fs::path dir = carpetaDe(id);
    json man = leerJson(dir / "plugin.json");
    const bool nuevo = man.empty();
    if (manifiesto.is_object()) man.update(manifiesto);
    man["id"] = id;
    if (!man.contains("principal")) man["principal"] = "plugin.py";
    if (!man.contains("nombre")) man["nombre"] = id;
    if (!man.contains("version")) man["version"] = "1.0";
    if (!man.contains("dependencias")) man["dependencias"] = json::array();
    // Todo revisado antes de escribir nada: a medias quedaba una carpeta sin plugin.json
    // (o un plugin con la mitad del código nuevo).
    if (archivos.is_object())
        for (const auto& [ruta, contenido] : archivos.items())
            if (rutaValida(ruta) && ruta != "plugin.json" && !contenido.is_string())
                return ba::i18n::llenar(ba::i18n::traducir("plugins", "el contenido de «%1» tiene que ser texto"), {ruta});
    std::error_code ec;
    // Si falla el disco a mitad de uno nuevo, no queda nada.
    const auto fallo = [&](const std::string& e) {
        if (nuevo) fs::remove_all(dir, ec);
        return e;
    };
    json escritos = json::array();
    if (archivos.is_object()) {
        for (const auto& [ruta, contenido] : archivos.items()) {
            if (!rutaValida(ruta) || ruta == "plugin.json") continue;
            if (!escribirTexto(dir / ruta, contenido.get<std::string>())) return fallo(ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo escribir «%1»"), {ruta}));
            escritos.push_back(ruta);
        }
    }
    if (!escribirTexto(dir / "plugin.json", man.dump(2, ' ', false, nlohmann::json::error_handler_t::replace)))
        return fallo(ba::i18n::traducir("plugins", "no se pudo escribir plugin.json"));
    fs::create_directories(dir / "datos", ec);
    if (hecho != nullptr)
        *hecho = {{"id", id},
                  {"carpeta", dir.string()},
                  {"nuevo", nuevo},
                  {"escritos", escritos},
                  {"manifiesto", man}};
    emit cambio();
    return {};
}

std::string Plugins::desdeEjemplo(const std::string& ejemplo, const std::string& id) {
    if (!idValido(id)) return ba::i18n::llenar(ba::i18n::traducir("plugins", "id «%1»: minúsculas, números y guiones"), {id});
    const fs::path desde = ejemplos() / ejemplo;
    if (!fs::exists(desde / "plugin.json")) return ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el ejemplo «%1»"), {ejemplo});
    if (fs::exists(carpetaDe(id))) return ba::i18n::llenar(ba::i18n::traducir("plugins", "ya hay un plugin «%1»"), {id});
    std::error_code ec;
    fs::copy(desde, carpetaDe(id), fs::copy_options::recursive, ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo copiar: %1"), {ec.message()});
    json man = leerJson(carpetaDe(id) / "plugin.json");
    man["id"] = id;
    // De dónde salió: así se actualiza con la app (actualizarEjemplos).
    man["ejemplo"] = ejemplo;
    man["ejemplo_huella"] = hashCarpeta(desde, nullptr);
    escribirTexto(carpetaDe(id) / "plugin.json", man.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    emit cambio();
    return {};
}

json Plugins::actualizarEjemplos() {
    json hechos = json::array();
    std::error_code ec;
    const json aprobadosAntes = leerAprobados();
    for (const auto& d : fs::directory_iterator(carpeta_, ec)) {
        const std::string id = d.path().filename().string();
        if (!d.is_directory() || id.empty() || id[0] == '.') continue;
        json man = leerJson(d.path() / "plugin.json");
        if (man.empty()) continue;
        // Los instalados antes de anotar el origen: el ejemplo de la misma carpeta.
        std::string ejemplo = man.value("ejemplo", std::string());
        const bool viejo = ejemplo.empty();
        if (viejo) ejemplo = id;
        const fs::path desde = ejemplos() / ejemplo;
        if (!idValido(ejemplo) || !fs::exists(desde / "plugin.json")) continue;
        const std::string nueva = hashCarpeta(desde, nullptr);
        const std::string anotada = man.value("ejemplo_huella", std::string());
        if (anotada == nueva) continue; // al día
        const std::string instalada = hashCarpeta(d.path(), nullptr);
        if (!viejo && instalada != anotada) {
            // Lo tocó alguien: no se pisa; que lo decida una persona.
            hechos.push_back({{"id", id}, {"estado", "modificado"},
                              {"texto", ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» tiene una versión nueva en la app, pero su código se cambió a mano: no se actualizó"), {id})}});
            continue;
        }
        if (instalada != nueva) {
            // Copia de lo que había (por las dudas) y el código nuevo encima; los
            // ajustes (config), el id y datos/ quedan.
            const fs::path copia = carpeta_ / ".papelera" /
                                   (id + "-antes-de-actualizar-" + std::to_string(QDateTime::currentSecsSinceEpoch()));
            fs::create_directories(copia.parent_path(), ec);
            fs::copy(d.path(), copia, fs::copy_options::recursive, ec);
            if (ec) {
                hechos.push_back({{"id", id}, {"estado", "error"}, {"texto", ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo copiar «%1»: %2"), {id, ec.message()})}});
                continue;
            }
            for (auto it = fs::recursive_directory_iterator(desde, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
                const std::string r = fs::relative(it->path(), desde, ec).generic_string();
                if (volatil(r)) {
                    if (it->is_directory()) it.disable_recursion_pending();
                    continue;
                }
                if (r == "plugin.json") continue;
                if (it->is_directory()) fs::create_directories(d.path() / r, ec);
                else fs::copy_file(it->path(), d.path() / r, fs::copy_options::overwrite_existing, ec);
            }
            json nuevoMan = leerJson(desde / "plugin.json");
            json conf = nuevoMan.value("config", json::object());
            const json suya = man.value("config", json::object()); // en un local: .items() de un temporal queda colgado
            for (const auto& [k, v] : suya.items()) conf[k] = v; // lo del operador gana
            nuevoMan["config"] = conf;
            nuevoMan["id"] = id;
            man = nuevoMan;
        }
        man["ejemplo"] = ejemplo;
        man["ejemplo_huella"] = nueva;
        escribirTexto(d.path() / "plugin.json", man.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
        if (instalada != nueva) {
            // Si estaba aprobado para el aire, el código nuevo viene con la app: se re-aprueba y queda anotado.
            if (aprobadosAntes.contains(id)) aprobar(id, ba::i18n::traducir("plugins", "la app (ejemplo actualizado)"));
            hechos.push_back({{"id", id}, {"estado", "actualizado"},
                              {"texto", ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» actualizado con la versión de la app (los ajustes quedaron)"), {id})}});
        }
    }
    for (const auto& h : hechos)
        ba::diag::registro().linea(h.value("estado", "") == "actualizado" ? ba::diag::Nivel::Info : ba::diag::Nivel::Aviso,
                                   "plugins", 0, h.value("texto", std::string()));
    if (!hechos.empty()) emit cambio();
    return hechos;
}

std::string Plugins::borrar(const std::string& id) {
    if (!idValido(id) || !fs::exists(carpetaDe(id))) return ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id});
    detener(id, true);
    procesos_.erase(id);
    guardarActivos();
    // Sus entradas se van con él (las que creó: tienen `ba_plugin` = id).
    std::vector<std::string> suyas;
    for (const auto& [n, tipo] : fuentes::listar())
        if (fuentes::ajustesDe(n).value("ba_plugin", std::string()) == id) suyas.push_back(n);
    // Sacada de todas las escenas, el motor la suelta.
    for (const auto& n : suyas)
        for (const auto& sc : rt_.engine().sceneNames())
            for (const auto& src : rt_.engine().sceneSources(sc))
                if (src == n) rt_.removeSource(sc, n);
    if (!suyas.empty()) rt_.save();
    // No se borra: se mueve a Plugins/.papelera (un plugin hecho a mano vale).
    std::error_code ec;
    const fs::path pap =
        carpeta_ / ".papelera" / (id + "-" + std::to_string(QDateTime::currentSecsSinceEpoch()));
    fs::create_directories(pap.parent_path(), ec);
    fs::rename(carpetaDe(id), pap, ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo mover a la papelera: %1"), {ec.message()});
    emit cambio();
    return {};
}

// --- Dependencias y prueba ----------------------------------------------------------------------

void Plugins::dependencias(const std::string& id, std::function<void(std::string, std::string)> listo) {
    const fs::path dir = carpetaDe(id);
    const json man = leerJson(dir / "plugin.json");
    if (man.empty()) return listo(ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id}), {});
    json deps = man.value("dependencias", json::array());
    if (!deps.is_array() || deps.empty()) return listo({}, {});
        // Lo que ya trae el Python del programa (numpy) no se baja de nuevo.
#if defined(_WIN32)
    const fs::path incluidos = python().parent_path() / "Lib" / "site-packages";
#else
    const fs::path incluidos = python().parent_path().parent_path() / "lib" / "python3.12" / "site-packages";
#endif
    // Por el nombre de la DISTRIBUCIÓN (el .dist-info), no de la carpeta: pyserial
    // se importa como «serial», python-osc como «pythonosc», hidapi es un .so suelto.
    std::set<std::string> instalados;
    {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(incluidos, ec)) {
            std::string n = e.path().filename().string();
            if (n.size() < 11 || n.compare(n.size() - 10, 10, ".dist-info") != 0) continue;
            n = n.substr(0, n.find('-'));
            for (auto& c : n)
                c = (c == '-' || c == '.') ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            instalados.insert(n);
        }
    }
    auto yaViene = [&](std::string paquete) {
        const size_t corte = paquete.find_first_of("=<>![ ");
        if (corte != std::string::npos) paquete = paquete.substr(0, corte);
        for (auto& c : paquete)
            c = (c == '-' || c == '.') ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return !paquete.empty() && (instalados.count(paquete) > 0 || fs::exists(incluidos / paquete));
    };
    std::vector<std::string> lista;
    for (const auto& d : deps)
        if (d.is_string() && !yaViene(d.get<std::string>())) lista.push_back(d.get<std::string>());
    if (lista.empty()) return listo({}, ba::i18n::traducir("plugins", "ya vienen con el programa"));
    std::sort(lista.begin(), lista.end());
    std::string firma;
    for (const auto& d : lista)
        firma += d + "\n";
    const fs::path sello = dir / "_libs" / ".dependencias";
    if (leerTexto(sello) == firma) return listo({}, ba::i18n::traducir("plugins", "ya estaban"));
    if (!fs::exists(python())) return listo(ba::i18n::llenar(ba::i18n::traducir("plugins", "falta el Python del programa (%1)"), {python().string()}), {});
    QStringList args{"-I",
                     "-B",
                     "-m",
                     "pip",
                     "install",
                     "--disable-pip-version-check",
                     "--no-warn-script-location",
                     "--upgrade",
                     "--target",
                     q(dir / "_libs")};
    for (const auto& d : lista)
        args << q(d);
    auto it = procesos_.find(id);
    if (it != procesos_.end() && it->second->estado == "apagado") it->second->estado = "dependencias";
    // Por la cola única de descargas: se ve en «Descargas» y, si otro ya pidió las
    // mismas (el plugin al arrancar y su prueba, por ejemplo), se espera a ésa.
    esperandoDeps_[id].push_back(std::move(listo));
    auto salida = std::make_shared<std::string>();
    QPointer<Plugins> yo(this);
    net::Descargas::Pedido p;
    p.id = "plugin:" + id;
    p.tipo = "plugin";
    p.titulo = ba::i18n::llenar(ba::i18n::traducir("plugins", "Dependencias de «%1» (pip)"), {man.value("nombre", id)});
    p.version = std::to_string(std::hash<std::string>{}(firma) % 1000000);
    p.trabajo = [yo, args, id, firma, salida](net::Descargas::Contexto& ctx) -> std::string {
        ctx.avance(0, ba::i18n::llenar(ba::i18n::traducir("plugins", "pip: %1…"), {firma.substr(0, firma.find('\n'))}));
        // El pip que corre, para cortarlo si se cancela la descarga.
        auto pip = std::make_shared<QPointer<Hijo>>();
        return ctx.enLaInterfaz([yo, args, id, firma, salida, pip](std::function<void(const std::string&)> listo) {
            if (!yo) return listo("cancelada");
            yo->escribirRegistro(id, "[pip] bajando: " + QByteArray::fromStdString(firma).replace('\n', ' ') + "\n");
            *pip = Hijo::correr(yo.data(), q(yo->python()), args, entornoPython(), ba::ajustes::entero("plugins.pipMin", 15) * 60 * 1000,
                         [yo, id, salida, listo](int codigo, QByteArray out, QByteArray err) {
                             *salida = (out + err).toStdString();
                             if (yo) yo->escribirRegistro(id, QByteArray::fromStdString("[pip] " + *salida));
                             listo(codigo == 0 ? std::string() : std::string(ba::i18n::traducir("plugins", "pip no pudo bajar las dependencias")));
                         });
        }, [pip]() {
            // Cancelada: se corta pip (y lo que lance: va en su grupo). Lo que dejó a
            // medias en _libs no vale (no se escribe el sello) y se rehace la próxima vez.
            if (*pip) (*pip)->terminar();
        });
    };
    p.alTerminar = [yo, id, sello, firma, salida](bool ok, const std::string& error) {
        if (!yo) return;
        if (ok) escribirTexto(sello, firma);
        if (!ok && error == "cancelada") yo->escribirRegistro(id, "[pip] cancelado\n");
        const std::string& s = *salida;
        const std::string cola = ok ? (s.size() > 800 ? s.substr(s.size() - 800) : s)
                                    : (s.size() > 3000 ? s.substr(s.size() - 3000) : s);
        auto esperan = std::move(yo->esperandoDeps_[id]);
        yo->esperandoDeps_.erase(id);
        for (auto& l : esperan) l(ok ? std::string() : error, cola);
    };
    const auto r = net::Descargas::la().pedir(std::move(p));
    if (r == net::Descargas::Resultado::Invalida) {
        auto esperan = std::move(esperandoDeps_[id]);
        esperandoDeps_.erase(id);
        for (auto& l : esperan) l(ba::i18n::traducir("plugins", "no se pudo pedir la descarga"), {});
    }
}

void Plugins::probar(const std::string& id, double segundos, const json& controles, bool ptz,
                     std::function<void(json)> listo0) {
    // El último informe de cada uno queda para la interfaz.
    auto listo = [this, id, listo0](json r) {
        r["cuando"] = QDateTime::currentDateTime().toString("HH:mm:ss").toStdString();
        pruebas_[id] = r;
        emit cambio();
        listo0(r);
    };
    pruebas_[id] = {{"probando", true}};
    emit cambio();
    dependencias(id, [this, id, segundos, controles, ptz, listo](std::string err, std::string salida) {
        if (!err.empty()) return listo(json{{"ok", false}, {"error", err}, {"pip", salida}});
        QStringList args{"-I",
                         "-B",
                         q(sdk() / "ba_plugin" / "probar.py"),
                         q(carpetaDe(id)),
                         "--segundos",
                         QString::number(segundos)};
        if (controles.is_array())
            for (const auto& c : controles)
                args << "--control" << q(c.value("nombre", std::string()))
                     << q(c.value("args", json::object()).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
        if (ptz) args << "--ptz";
        Hijo::correr(this, q(python()), args, entornoPython(), static_cast<int>((segundos + 60) * 1000),
                     [listo](int codigo, QByteArray out, QByteArray err) {
                         json r = json::parse(out.toStdString(), nullptr, false);
                         if (r.is_discarded() || !r.is_object())
                             r = {{"ok", false},
                                  {"error", codigo < 0 ? ba::i18n::traducir("plugins", "el probador se cortó (¿tardó demasiado?)")
                                                       : ba::i18n::traducir("plugins", "el probador no devolvió un informe")},
                                  {"salida", out.right(2000).toStdString()},
                                  {"registro", err.right(3000).toStdString()}};
                         listo(r);
                     });
    });
}

// --- Correr ---------------------------------------------------------------------------------------

void Plugins::activar(const std::string& id, bool activo, std::function<void(json)> listo) {
    if (!idValido(id) || !fs::exists(carpetaDe(id) / "plugin.json"))
        return listo(json{{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id})}});
    if (activo && !modulos::prendido("plugins"))
        return listo(json{{"error", ba::i18n::traducir("plugins", "los plugins están apagados en este equipo (Configuración → Módulos)")}});
    auto& pr = procesos_[id];
    if (!pr) pr = std::make_unique<Proceso>();
    if (!activo) {
        detener(id, true);
        pr->estado = "apagado";
        guardarActivos();
        emit cambio();
        return listo(estado(id));
    }
    if (pr->estado == "corriendo") return listo(estado(id));
    pr->alListo.push_back(listo);
    if (pr->estado == "arrancando" || pr->estado == "dependencias") return;
    pr->caidas.clear();
    pr->estado = "dependencias";
    pr->error.clear();
    guardarActivos();
    emit cambio();
    dependencias(id, [this, id](std::string err, std::string salida) {
        auto it = procesos_.find(id);
        if (it == procesos_.end() || it->second->estado != "dependencias") return;
        if (!err.empty()) {
            it->second->estado = "caido";
            it->second->error =
                err +
                (salida.empty() ? "" : ": " + salida.substr(salida.size() > 600 ? salida.size() - 600 : 0));
            auto cbs = std::move(it->second->alListo);
            for (auto& cb : cbs)
                cb(estado(id));
            emit cambio();
            return;
        }
        arrancar(id);
    });
}

void Plugins::reiniciar(const std::string& id, std::function<void(json)> listo) {
    detener(id, true);
    auto it = procesos_.find(id);
    if (it != procesos_.end()) it->second->estado = "apagado";
    activar(id, true, std::move(listo));
}

void Plugins::arrancar(const std::string& id) {
    auto& pr = procesos_[id];
    if (!pr) pr = std::make_unique<Proceso>();
    Proceso& p = *pr;
    if (p.reintento) {
        p.reintento->stop();
        p.reintento->deleteLater();
        p.reintento = nullptr;
    }
    // En vivo, solo lo aprobado para el aire (y sin cambios desde que se aprobó).
    if (enVivo_ && enVivo_() && !aprobadoVigente(id)) {
        p.estado = "bloqueado";
        p.error = leerAprobados().contains(id)
                      ? ba::i18n::traducir("plugins", "el código cambió desde que se aprobó para el aire: en vivo no arranca (revisalo y aprobalo de nuevo)")
                      : ba::i18n::traducir("plugins", "en vivo solo arrancan los plugins aprobados para el aire (Plugins → «Aprobar para el aire»)");
        avisar(ba::i18n::llenar(ba::i18n::traducir("plugins", "Plugin «%1»: %2"), {id, p.error}), "aviso");
        auto cbs = std::move(p.alListo);
        for (auto& cb : cbs)
            cb(estado(id));
        emit cambio();
        return;
    }
    if (!fs::exists(python())) {
        p.estado = "caido";
        p.error = ba::i18n::llenar(ba::i18n::traducir("plugins", "falta el Python del programa (%1)"), {python().string()});
        auto cbs = std::move(p.alListo);
        for (auto& cb : cbs)
            cb(estado(id));
        emit cambio();
        return;
    }
    p.pendiente.clear();
    p.errPendiente.clear();
    p.declarado = json::array();
    p.escucha.clear();
    p.listo = false;
    p.porPedido = false;
    p.puerto = 0;
    p.estadoPlugin = nullptr;
    p.estado = "arrancando";
    QProcessEnvironment env = entornoPython();
    env.insert("BA_PLUGIN_DIR", q(carpetaDe(id)));
    env.insert("BA_PLUGIN_ID", q(id));
    env.insert("BA_PLUGIN_CANAL", "stdio");
    env.insert("BA_DATA_ROOT", q(rt_.dataRoot()));
    p.p = std::make_unique<Hijo>();
    Hijo* proc = p.p.get();
    connect(proc, &Hijo::salida, this, [this, id]() { alLeer(id); });
    connect(proc, &Hijo::errores, this, [this, id, proc]() { escribirRegistro(id, proc->leerErrores()); });
    connect(proc, &Hijo::termino, this, [this, id](int c, bool caido) {
        // Fuera de la señal: alSalir suelta el Hijo que la emite.
        QTimer::singleShot(0, this, [this, id, c, caido]() { alSalir(id, c, caido); });
    });
    // Tiene 20 s para declararse.
    if (p.plazo) p.plazo->deleteLater();
    p.plazo = new QTimer(this);
    p.plazo->setSingleShot(true);
    connect(p.plazo, &QTimer::timeout, this, [this, id]() {
        auto it = procesos_.find(id);
        if (it == procesos_.end() || it->second->listo || !it->second->p) return;
        it->second->error =
            ba::i18n::traducir("plugins", "no terminó de arrancar en 20 s (¿se quedó esperando algo antes de plugin.correr()?)");
        it->second->p->matar();
    });
    p.plazo->start(20000);
    escribirRegistro(id, "---- arranca " + QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8() +
                             " ----\n");
    QString err;
    if (!proc->iniciar(q(python()), {"-I", "-B", "-u", q(sdk() / "correr.py"), q(carpetaDe(id))}, env,
                       q(carpetaDe(id)), false, &err)) {
        p.p.reset();
        p.plazo->stop();
        p.estado = "caido";
        p.error = err.toStdString();
        auto cbs = std::move(p.alListo);
        for (auto& cb : cbs)
            cb(estado(id));
    } else {
        escribirRegistro(id, "[app] proceso " + QByteArray::number(proc->pid()) + " arrancado\n");
    }
    emit cambio();
}

void Plugins::detener(const std::string& id, bool porPedido) {
    auto it = procesos_.find(id);
    if (it == procesos_.end()) return;
    Proceso& p = *it->second;
    if (p.reintento) {
        p.reintento->stop();
        p.reintento->deleteLater();
        p.reintento = nullptr;
    }
    if (!p.p) return;
    p.porPedido = porPedido;
    Hijo* proc = p.p.release();
    proc->disconnect(this);
    proc->setParent(this);
    proc->escribir("{\"t\":\"chau\"}\n");
    proc->cerrarEntrada();
    // Si en 3 s no se fue, se lo mata (al grupo). Sin esperar acá: no se traba la app.
    QTimer::singleShot(3000, proc, [proc]() { proc->matar(); });
    connect(proc, &Hijo::termino, proc, &QObject::deleteLater);
    anotarPuerto(id, 0);
    p.listo = false;
    p.puerto = 0;
    if (camaras_) camaras_->refrescarPlugins();
    avisarCambio(); // lo que escuchaba deja de pedirse al bus
}

void Plugins::alError(const std::string& id) {
    auto it = procesos_.find(id);
    if (it == procesos_.end()) return;
    it->second->error = ba::i18n::traducir("plugins", "no se pudo arrancar Python");
    alSalir(id, -1, true);
}

void Plugins::alSalir(const std::string& id, int codigo, bool caido) {
    auto it = procesos_.find(id);
    if (it == procesos_.end() || !it->second->p) return;
    Proceso& p = *it->second;
    escribirRegistro(id, p.p->leerErrores());
    p.p.reset();
    anotarPuerto(id, 0);
    p.puerto = 0;
    const bool estabaListo = p.listo;
    p.listo = false;
    if (camaras_) camaras_->refrescarPlugins();
    // Sus aparatos de hardware dejan de estar (vuelven cuando arranque de nuevo).
    for (const auto& sid : superficiesDe_[id])
        if (bajaSup_) bajaSup_(sid);
    superficiesDe_.erase(id);
    if (p.porPedido || p.estado == "apagado") {
        emit cambio();
        return;
    }
    // Una caída: se reintenta con espera creciente; muchas seguidas, se apaga.
    const qint64 ahora = QDateTime::currentMSecsSinceEpoch();
    p.caidas.push_back(ahora);
    p.caidas.erase(std::remove_if(p.caidas.begin(), p.caidas.end(),
                                  [&](qint64 t) { return ahora - t > kVentanaCaidasMs(); }),
                   p.caidas.end());
    if (p.error.empty()) p.error = caido ? ba::i18n::traducir("plugins", "se cayó") : ba::i18n::llenar(ba::i18n::traducir("plugins", "terminó (código %1)"), {std::to_string(codigo)});
    {
        // La última línea del registro suele ser el motivo.
        for (auto r = p.registro.rbegin(); r != p.registro.rend(); ++r)
            if (!r->empty() && r->rfind("----", 0) != 0) {
                p.error += ": " + r->substr(0, 300);
                break;
            }
    }
    auto cbs = std::move(p.alListo);
    if (!estabaListo)
        for (auto& cb : cbs)
            cb(estado(id));
    if (static_cast<int>(p.caidas.size()) >= kMaxCaidas()) {
        p.estado = "caido";
        avisar(ba::i18n::llenar(ba::i18n::traducir("plugins", "El plugin «%1» se cayó %2 veces en un minuto y quedó apagado: %3"), {id, std::to_string(kMaxCaidas()), p.error}),
               "warning");
        emit cambio();
        return;
    }
    p.estado = "reiniciando";
    ++p.reinicios;
    const int espera = 1000 * (1 << std::min<int>(static_cast<int>(p.caidas.size()) - 1, 4));
    p.reintento = new QTimer(this);
    p.reintento->setSingleShot(true);
    connect(p.reintento, &QTimer::timeout, this, [this, id]() { arrancar(id); });
    p.reintento->start(espera);
    emit cambio();
}

void Plugins::escribirRegistro(const std::string& id, const QByteArray& datos) {
    if (datos.isEmpty()) return;
    auto it = procesos_.find(id);
    if (it != procesos_.end()) {
        Proceso& p = *it->second;
        p.errPendiente += datos;
        int nl;
        while ((nl = p.errPendiente.indexOf('\n')) >= 0) {
            p.registro.push_back(p.errPendiente.left(nl).toStdString());
            p.errPendiente.remove(0, nl + 1);
            if (p.registro.size() > 400) p.registro.pop_front();
        }
    }
    const fs::path arch = logs_ / (id + ".log");
    std::error_code ec;
    if (fs::exists(arch, ec) && fs::file_size(arch, ec) > 2'000'000)
        fs::rename(arch, logs_ / (id + ".log.1"), ec);
    std::ofstream f(arch, std::ios::app | std::ios::binary);
    f.write(datos.constData(), datos.size());
    emit registroCambio(QString::fromStdString(id));
}

std::string Plugins::registro(const std::string& id, int lineas) const {
    std::string out;
    auto it = procesos_.find(id);
    if (it != procesos_.end() && !it->second->registro.empty()) {
        const auto& r = it->second->registro;
        const size_t desde =
            r.size() > static_cast<size_t>(lineas) ? r.size() - static_cast<size_t>(lineas) : 0;
        for (size_t i = desde; i < r.size(); ++i)
            out += r[i] + "\n";
        return out;
    }
    // Sin proceso (o recién abierta la app): del archivo.
    const std::string s = leerTexto(logs_ / (id + ".log"), 10'000'000);
    if (s.empty())
        return fs::exists(carpetaDe(id)) ? ba::i18n::traducir("plugins", "(todavía no corrió: no hay registro)")
                                         : ba::i18n::llenar(ba::i18n::traducir("plugins", "(no existe el plugin «%1»)"), {id});
    size_t pos = s.size();
    for (int k = 0; k <= lineas && pos > 0 && pos != std::string::npos; ++k)
        pos = s.rfind('\n', pos - 1);
    return pos == std::string::npos || pos == 0 ? s : s.substr(pos + 1);
}

// --- Protocolo ---------------------------------------------------------------------------------------

void Plugins::alLeer(const std::string& id) {
    auto it = procesos_.find(id);
    if (it == procesos_.end() || !it->second->p) return;
    Proceso& p = *it->second;
    p.pendiente += p.p->leerSalida();
    int nl;
    while ((nl = p.pendiente.indexOf('\n')) >= 0) {
        const QByteArray linea = p.pendiente.left(nl);
        p.pendiente.remove(0, nl + 1);
        json m = json::parse(linea.toStdString(), nullptr, false);
        if (m.is_discarded() || !m.is_object()) {
            escribirRegistro(
                id, QByteArray::fromStdString(ba::i18n::llenar(
                        ba::i18n::traducir("plugins", "[app] línea que no es del protocolo (¿un print a stdout?): %1\n"),
                        {linea.left(200).toStdString()})));
            continue;
        }
        try {
            recibir(id, m);
        } catch (const std::exception& e) {
            escribirRegistro(id, QByteArray::fromStdString(
                                     ba::i18n::llenar(ba::i18n::traducir("plugins", "[app] error con «%1»: %2\n"),
                                                      {m.value("t", std::string()), e.what()})));
        }
        // recibir() puede haber terminado con el proceso.
        it = procesos_.find(id);
        if (it == procesos_.end() || !it->second->p) return;
    }
    if (p.pendiente.size() > 4 * 1024 * 1024) p.pendiente.clear(); // un plugin que escribe basura por stdout
}

void Plugins::enviar(const std::string& id, const json& m) {
    auto it = procesos_.find(id);
    if (it == procesos_.end() || !it->second->p || !it->second->p->corriendo()) return;
    it->second->p->escribir(QByteArray::fromStdString(m.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) + "\n"));
}

void Plugins::avisarCambio() {
    if (cambioJuntado_ == nullptr) {
        cambioJuntado_ = new QTimer(this);
        cambioJuntado_->setSingleShot(true);
        cambioJuntado_->setInterval(100);
        connect(cambioJuntado_, &QTimer::timeout, this, &Plugins::cambio);
    }
    if (!cambioJuntado_->isActive()) cambioJuntado_->start();
}

void Plugins::recibir(const std::string& id, const json& m) {
    Proceso& p = *procesos_.at(id);
    const std::string t = m.value("t", "");
    if (t == "hola") {
        escribirRegistro(id, QByteArray::fromStdString(ba::i18n::llenar(ba::i18n::traducir("plugins", "[app] hola (pid %1, medios en %2)\n"), {std::to_string(m.value("pid", 0)), std::to_string(m.value("medios", 0))})));
        p.puerto = m.value("medios", 0);
        p.python = m.value("python", std::string());
        anotarPuerto(id, p.puerto);
    } else if (t == "entrada" || t == "tarjeta" || t == "ptz" || t == "control" || t == "escuchar" ||
               t == "panel" || t == "grafico" || t == "documento") {
        const std::string clave = m.value("nombre", m.value("entrada", m.value("canal", std::string())));
        auto& d = p.declarado;
        d.erase(std::remove_if(d.begin(), d.end(),
                               [&](const json& x) {
                                   return x.value("t", "") == t &&
                                          x.value("nombre",
                                                  x.value("entrada", x.value("canal", std::string()))) ==
                                              clave;
                               }),
                d.end());
        d.push_back(m);
        if (t == "escuchar") p.escucha.push_back(clave);
        // Un gráfico animado queda en el catálogo de gráficos aunque el plugin se apague
        // (al usarlo sin el plugin corriendo, lo dice).
        if (t == "grafico" && alGrafico_) alGrafico_(id, m);
        if (p.listo) {
            if (t == "entrada") declararEntrada(id, m);
            if (t == "ptz") declararPtz(id, m);
        }
        avisarCambio();
    } else if (t == "listo") {
        escribirRegistro(id, "[app] listo: " + QByteArray::number(static_cast<int>(p.declarado.size())) +
                                 " declaraciones\n");
        p.listo = true;
        p.estado = "corriendo";
        p.error.clear();
        p.desde = QDateTime::currentMSecsSinceEpoch();
        if (p.plazo) p.plazo->stop();
        // Las entradas primero (el PTZ va sobre una entrada que exista).
        for (const auto& d : json(p.declarado))
            if (d.value("t", "") == "entrada") declararEntrada(id, d);
        for (const auto& d : json(p.declarado))
            if (d.value("t", "") == "ptz") declararPtz(id, d);
        // El panel vuelve como lo dejó el operador (solo lo que él puso, no lo que mostró el plugin).
        if (const json g = leerJson(carpetaDe(id) / ".panel.json"); g.is_object() && !g.empty()) {
            enviar(id, {{"t", "valores"}, {"valores", g}});
            valoresDe(id).update(g);
        }
        auto cbs = std::move(p.alListo);
        for (auto& cb : cbs)
            cb(estado(id));
        avisarCambio();
    } else if (t == "estado") {
        p.estadoPlugin = {{"texto", m.value("texto", std::string())}, {"ok", m.value("ok", true)}};
        avisarCambio();
    } else if (t == "valores") {
        // Lo que muestra el plugin (indicadores, medidores): no se guarda en disco.
        if (m.contains("valores") && m["valores"].is_object()) {
            valoresDe(id).update(m["valores"]);
            emit valoresCambio(q(id));
        }
    } else if (t == "aviso") {
        avisar(ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1»: %2"), {id, m.value("texto", std::string())}), m.value("prioridad", std::string("info")));
    } else if (t == "evento") {
        publicarEvento(id, m);
    } else if (t == "superficie_registrar") {
        // Un aparato de hardware del plugin: es una botonera más.
        const std::string sid = "plugin:" + id + "/" + m.value("id", std::string("1"));
        superficiesDe_[id].insert(sid);
        if (altaSup_) altaSup_(sid, m.value("nombre", id), m.value("capacidades", json::object()));
    } else if (t == "superficie_quitar") {
        const std::string sid = "plugin:" + id + "/" + m.value("id", std::string("1"));
        superficiesDe_[id].erase(sid);
        if (bajaSup_) bajaSup_(sid);
    } else if (t == "superficie_entrada") {
        // Solo lo de un aparato que este plugin registró, y solo tipos de entrada.
        const std::string sid = "plugin:" + id + "/" + m.value("id", std::string("1"));
        static const std::set<std::string> tipos{"hola",      "presionar", "soltar",   "valor", "girar",
                                                 "pagina",    "confirmar", "cancelar", "salida"};
        const json msg = m.value("msg", json::object());
        if (superficiesDe_[id].count(sid) && msg.is_object() && tipos.count(msg.value("type", std::string())) && entradaSup_)
            entradaSup_(sid, msg);
    } else if (t == "llamar") {
        const int n = m.value("n", 0);
        if (!llamador_) {
            enviar(
                id,
                {{"t", "respuesta"}, {"n", n}, {"ok", false}, {"error", ba::i18n::traducir("plugins", "el sistema todavía no está listo")}});
            return;
        }
        const std::string herramienta = m.value("herramienta", std::string());
        // T51: si el plugin declara `herramientas` en su plugin.json, solo esas.
        const json man = leerJson(carpetaDe(id) / "plugin.json");
        if (man.contains("herramientas") && man["herramientas"].is_array()) {
            bool permitida = false;
            for (const auto& h : man["herramientas"]) permitida = permitida || (h.is_string() && h.get<std::string>() == herramienta);
            if (!permitida) {
                enviar(id, {{"t", "respuesta"},
                            {"n", n},
                            {"ok", false},
                            {"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no está en las herramientas del plugin (plugin.json → herramientas)"), {herramienta})}});
                return;
            }
        }
        QPointer<Plugins> yo(this);
        llamador_(id, herramienta, m.value("args", json::object()), [yo, id, n](json r) {
            if (!yo) return;
            // El resultado de una herramienta MCP: {content: [...], isError, structuredContent?}
            json out{{"t", "respuesta"}, {"n", n}};
            const bool error = r.value("isError", false);
            json res;
            if (r.contains("structuredContent")) {
                res = r["structuredContent"];
            } else {
                // El primer bloque de texto (los siguientes son avisos del servidor).
                std::string texto;
                for (const auto& c : r.value("content", json::array()))
                    if (c.value("type", "") == "text") {
                        texto = c.value("text", std::string());
                        break;
                    }
                res = json::parse(texto, nullptr, false);
                if (res.is_discarded()) res = texto;
                // Una foto (foto_fuente, foto_programa…): sin esto le llegaba solo su epígrafe.
                for (const auto& c : r.value("content", json::array()))
                    if (c.value("type", "") == "image") {
                        res = {{"texto", texto}, {"imagen", c.value("data", std::string())}, {"tipo", c.value("mimeType", std::string())}};
                        break;
                    }
            }
            if (error) {
                out["ok"] = false;
                out["error"] = res.is_string() ? res.get<std::string>() : res.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
            } else {
                out["ok"] = true;
                out["resultado"] = res;
            }
            yo->enviar(id, out);
        });
    } else if (t == "secreto") {
        // Una clave que el operador cargó (cifrada): solo las que declara el plugin.
        const std::string nombre = m.value("nombre", std::string());
        bool declarada = false;
        for (const auto& x : secretosDe(id))
            declarada = declarada || x.value("clave", "") == nombre;
        json r{{"t", "respuesta"}, {"n", m.value("n", 0)}};
        QByteArray valor;
        if (!declarada) {
            r["ok"] = false;
            r["error"] = ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no está en \"secretos\" de plugin.json"), {nombre});
        } else if (!cred::read(credenciales_, ("plugin-" + id + "-" + nombre).c_str(), valor)) {
            r["ok"] = true;
            r["resultado"] = nullptr; // todavía no la cargaron
        } else {
            r["ok"] = true;
            r["resultado"] = valor.toStdString();
        }
        enviar(id, r);
    } else if (t == "respuesta") {
        auto pe = pendientes_.find(m.value("n", 0));
        if (pe == pendientes_.end()) return;
        auto listo = std::move(pe->second.listo);
        pe->second.timer->stop();
        pe->second.timer->deleteLater();
        pendientes_.erase(pe);
        json r = m;
        r.erase("t");
        r.erase("n");
        listo(r);
    }
}

void Plugins::anotarPuerto(const std::string& id, int puerto) {
#if defined(BA_HAVE_GST)
    // En el registro de GStreamer: baplugin/bapluginsrc lo leen al (re)conectar.
    const std::string clave = "ba-plugin-puerto:" + id;
    g_object_set_data(G_OBJECT(gst_registry_get()), clave.c_str(), GINT_TO_POINTER(std::max(0, puerto)));
#else
    (void)id;
    (void)puerto;
#endif
}

void Plugins::declararEntrada(const std::string& id, const json& d) {
    if (!video_) return;
    const std::string nombre = d.value("nombre", std::string());
    if (nombre.empty()) return;
    const bool conVideo = d.value("video", false), conAudio = d.value("audio", false);
    std::string pv = d.value("gst", std::string()), pa = d.value("gst_audio", std::string());
    // Sin pipeline propio: los cuadros los manda el plugin (bapluginsrc).
    auto comillas = [](const std::string& s) {
        std::string o = "\"";
        for (char c : s) {
            if (c == '"' || c == '\\') o += '\\';
            o += c;
        }
        return o + "\"";
    };
    // Una cámara del equipo (`camara`: su id, o "" para la primera): la abre el motor
    // como cualquier cámara (en cada sistema con lo suyo), sin pipeline escrito.
    json extra{{"ba_plugin", id}};
    if (d.contains("camara")) {
        const std::string c = d.value("camara", std::string());
        extra["camara"] = c.empty() ? std::string("default") : c;
        if (d.contains("camara_modo")) extra["camara_modo"] = d.value("camara_modo", std::string());
        pv.clear();
    } else if (pv.empty() && conVideo) {
        pv = "bapluginsrc plugin=" + comillas(id) + " entrada=" + comillas(nombre) + " medio=video";
    }
    if (pa.empty() && conAudio && !d.contains("gst_audio"))
        pa = "bapluginsrc plugin=" + comillas(id) + " entrada=" + comillas(nombre) + " medio=audio";
    const bool propio = d.contains("gst") || d.contains("camara");
    const int normalizar =
        d.contains("normalizar") ? (d.value("normalizar", false) ? 1 : 0) : (propio ? 1 : 0);
    const int latencia = d.value("latencia_ms", propio ? 100 : 60);
    const json man = leerJson(carpetaDe(id) / "plugin.json");
    const std::string escena = d.value("escena", man.value("escena", std::string("Plugins")));
    // La entrada la arma el grafo, en el dueño del motor; si no se pudo, queda anotado.
    QPointer<Plugins> yo(this);
    video_->pedir(
        "plugin_entrada",
        [nombre, pv, pa, escena, latencia, normalizar, extra](video::VideoGrafos& g) {
            return g.crearEntradaPipeline(nombre, pv, pa, escena, latencia, normalizar, extra);
        },
        [yo, id, nombre](const std::string& e) {
            if (e.empty() || !yo) return;
            ba::diag::registro().linea(ba::diag::Nivel::Aviso, "plugins", 0,
                                       ba::i18n::llenar(ba::i18n::traducir("plugins", "%1: entrada «%2»: %3"), {id, nombre, e}));
            auto it = yo->procesos_.find(id);
            if (it != yo->procesos_.end())
                it->second->error = ba::i18n::llenar(ba::i18n::traducir("plugins", "entrada «%1»: %2"), {nombre, e});
        });
}

void Plugins::declararPtz(const std::string& id, const json& d) {
    if (!camaras_) return;
    const QString entrada = q(d.value("entrada", std::string()));
    camaras_->sincronizar();
    const QString e =
        errorDe([&] { camaras_->configurar(entrada, "plugin", QVariantMap{{"plugin", q(id)}, {"entrada", entrada}}); });
    if (!e.isEmpty()) {
        ba::diag::registro().linea(ba::diag::Nivel::Aviso, "plugins", 0,
                                   ba::i18n::llenar(ba::i18n::traducir("plugins", "%1: PTZ de «%2»: %3"), {id, entrada.toStdString(), e.toStdString()}));
        auto it = procesos_.find(id);
        if (it != procesos_.end())
            it->second->error = ba::i18n::llenar(ba::i18n::traducir("plugins", "PTZ de «%1»: %2"), {entrada.toStdString(), e.toStdString()});
    }
    camaras_->refrescarPlugins();
}

void Plugins::publicarEvento(const std::string& id, const json& m) {
    const std::string canal = m.value("canal", std::string());
    json ev{{"de", id},
            {"canal", canal},
            {"datos", m.contains("datos") ? m["datos"] : json()},
            {"hora_ns", m.value("hora_ns", 0LL)},
            {"recibido", QDateTime::currentDateTime().toString(Qt::ISODateWithMs).toStdString()}};
    ultimoEvento_[id + "/" + canal] = ev;
    eventos_.push_back(ev);
    while (eventos_.size() > 300)
        eventos_.pop_front();
    // A los que escuchan (otros plugins o el mismo).
    const std::string nombre = id + "/" + canal;
    for (const auto& [otro, pr] : procesos_) {
        if (!pr->p || !pr->listo) continue;
        for (const auto& patron : pr->escucha)
            if (coincide(patron, nombre)) {
                enviar(otro, {{"t", "evento"},
                              {"de", id},
                              {"canal", canal},
                              {"datos", ev["datos"]},
                              {"hora_ns", ev["hora_ns"]}});
                break;
            }
    }
    emit evento(q(id), q(canal), q(ev["datos"].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)));
    emit eventosCambio();
    if (alPublicar_) alPublicar_("plugin/" + id + "/" + canal, ev["datos"]);
}

void Plugins::superficieEstado(const std::string& sid, const json& msg) {
    // sid = "plugin:<plugin>/<aparato>"
    if (sid.rfind("plugin:", 0) != 0) return;
    const std::string resto = sid.substr(7);
    const auto barra = resto.find('/');
    if (barra == std::string::npos) return;
    const std::string id = resto.substr(0, barra);
    auto it = procesos_.find(id);
    if (it == procesos_.end() || !it->second->p || !it->second->listo) return;
    enviar(id, {{"t", "superficie_estado"}, {"id", resto.substr(barra + 1)}, {"msg", msg}});
}

void Plugins::eventoApp(const std::string& tema, const json& datos) {
    for (const auto& [id, pr] : procesos_) {
        if (!pr->p || !pr->listo) continue;
        for (const auto& patron : pr->escucha)
            if (control::BusEventos::coincide(patron, tema)) {
                enviar(id, {{"t", "evento"}, {"de", "app"}, {"canal", tema}, {"datos", datos}});
                break;
            }
    }
}

std::vector<std::string> Plugins::escuchas() const {
    std::vector<std::string> out;
    for (const auto& [id, pr] : procesos_)
        if (pr->p)
            for (const auto& patron : pr->escucha) out.push_back(patron);
    return out;
}

json Plugins::eventos(const std::string& id, const std::string& canal, int cuantos) const {
    json ultimos = json::object();
    for (const auto& [k, v] : ultimoEvento_)
        if ((id.empty() || v.value("de", "") == id) && (canal.empty() || v.value("canal", "") == canal))
            ultimos[k] = v;
    json recientes = json::array();
    for (auto it = eventos_.rbegin(); it != eventos_.rend() && static_cast<int>(recientes.size()) < cuantos;
         ++it)
        if ((id.empty() || it->value("de", "") == id) && (canal.empty() || it->value("canal", "") == canal))
            recientes.push_back(*it);
    return {{"ultimo_por_canal", ultimos}, {"recientes", recientes}};
}

void Plugins::pedir(const std::string& id, const std::string& accion, const json& args,
                    std::function<void(json)> listo, int timeoutMs) {
    if (timeoutMs <= 0) timeoutMs = ba::ajustes::entero("plugins.pedidoMs", 10000); // Configuración → avanzado
    auto it = procesos_.find(id);
    if (it == procesos_.end() || !it->second->p || !it->second->listo)
        return listo(json{{"ok", false}, {"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "el plugin «%1» no está corriendo"), {id})}});
    const int n = ++n_;
    auto* t = new QTimer(this);
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, this, [this, n, accion, timeoutMs]() {
        auto pe = pendientes_.find(n);
        if (pe == pendientes_.end()) return;
        auto cb = std::move(pe->second.listo);
        pe->second.timer->deleteLater();
        pendientes_.erase(pe);
        cb(json{{"ok", false},
                {"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no contestó en %2 s"), {accion, std::to_string(timeoutMs / 1000)})}});
    });
    pendientes_[n] = {std::move(listo), t};
    t->start(timeoutMs);
    enviar(id, {{"t", "pedido"}, {"n", n}, {"accion", accion}, {"args", args}});
}

void Plugins::avisar(const std::string& texto, const std::string& prioridad) const {
    if (!mensajes_) return;
    mensajes_->post({{"kind", "message"}, {"text", texto}, {"priority", prioridad}});
}

// --- En el grafo y en el audio --------------------------------------------------------------------

void Plugins::ponerTarjeta(const std::string& id, const std::string& tarjeta, const std::string& entrada,
                           const json& parametros, std::function<void(const std::string&, const json&)> listo) {
    const auto fallar = [&listo](const std::string& e) { listo(e, json::object()); };
    if (!video_) return fallar(ba::i18n::traducir("plugins", "el video no está disponible"));
    auto it = procesos_.find(id);
    bool existe = false;
    if (it != procesos_.end())
        for (const auto& d : it->second->declarado)
            if (d.value("t", "") == "tarjeta" && d.value("nombre", "") == tarjeta) {
                existe = true;
                if (d.value("medio", "video") == "audio")
                    return fallar(ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» es de audio: va como filtro de una fuente (plugin_tarjeta con `fuente`)"), {tarjeta}));
            }
    if (!existe)
        return fallar(ba::i18n::llenar(ba::i18n::traducir("plugins", "el plugin «%1» no declaró la tarjeta «%2» (¿está corriendo? plugin_activar; plugin_ver dice lo que declara)"), {id, tarjeta}));
    // Con TODOS sus parámetros (los de fábrica que declara, con lo pedido encima):
    // así se ven y se ajustan desde el grafo.
    json todos = json::object();
    for (const auto& d : it->second->declarado)
        if (d.value("t", "") == "tarjeta" && d.value("nombre", "") == tarjeta)
            todos = d.value("parametros", json::object());
    if (!todos.is_object()) todos = json::object();
    if (parametros.is_object()) todos.update(parametros);
    json props{{"plugin", id}, {"tarjeta", tarjeta}};
    if (!todos.empty()) props["parametros"] = todos.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    // La tarjeta la pone el grafo, en el dueño del motor.
    auto hecho = std::make_shared<json>(json::object());
    video_->pedir(
        "plugin_tarjeta",
        [entrada, props, hecho](video::VideoGrafos& g) { return g.agregarTarjetaGst(entrada, "baplugin", props, hecho.get()); },
        [listo, hecho](const std::string& e) { listo(e, *hecho); });
}

std::string Plugins::ponerFiltroAudio(const std::string& id, const std::string& tarjeta,
                                      const std::string& fuente, const json& parametros, json* hecho) {
    if (!rt_.engine().sourceExists(fuente)) return ba::i18n::llenar(ba::i18n::traducir("plugins", "no hay una fuente «%1»"), {fuente});
    const auto conAudio = rt_.engine().audioSources();
    if (std::find(conAudio.begin(), conAudio.end(), fuente) == conAudio.end()) return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no tiene audio"), {fuente});
    // Una tarjeta `baplugin` en la cadena de audio de la entrada (la misma tarjeta se reemplaza).
    const std::string fid = "plugin_" + id + "_" + tarjeta;
    const json s = json::parse(rt_.engine().sourceSettingsJson(fuente), nullptr, false);
    json previo = s.is_object() ? s.value("filtros_audio", json()) : json();
    if (previo.is_string()) previo = json::parse(previo.get<std::string>(), nullptr, false);
    json lista = json::array();
    if (previo.is_array())
        for (const auto& f : previo)
            if (f.value("id", std::string()) != fid) lista.push_back(f);
    lista.push_back({{"id", fid},
                     {"elemento", "baplugin"},
                     {"propiedades",
                      {{"plugin", id},
                       {"tarjeta", tarjeta},
                       {"parametros", (parametros.is_object() ? parametros : json::object()).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)}}}});
    if (!rt_.updateSourceSettings(fuente, json{{"filtros_audio", lista.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))) return rt_.lastError();
    rt_.save();
    if (hecho != nullptr)
        *hecho = {{"fuente", fuente}, {"filtro", fid}, {"plugin", id}, {"tarjeta", tarjeta}};
    return {};
}

// --- Dispositivos ------------------------------------------------------------------------------------

namespace {
/// Cámaras y micrófonos que ve GStreamer. En un hilo aparte: en macOS el
/// monitor (AVFoundation) despacha al hilo principal y desde ahí se traba.
json camarasGstImpl() {
    json gst = json::array();
#if defined(BA_HAVE_GST)
    if (video::iniciarGStreamer()) {
        GstDeviceMonitor* mon = gst_device_monitor_new();
        gst_device_monitor_add_filter(mon, "Video/Source", nullptr);
        // macOS: con el permiso sin contestar, enumerar los micrófonos no vuelve.
        if (ba::motor::permisoContestado(ba::motor::Permiso::Microfono)) gst_device_monitor_add_filter(mon, "Audio/Source", nullptr);
        if (gst_device_monitor_start(mon)) {
            ba::motor::resondearSinAviso(); // lo enchufado con la app abierta (macOS no avisa)
            GList* lista = gst_device_monitor_get_devices(mon);
            for (GList* l = lista; l != nullptr; l = l->next) {
                auto* dev = GST_DEVICE(l->data);
                gchar* nombre = gst_device_get_display_name(dev);
                gchar* clase = gst_device_get_device_class(dev);
                json d{{"nombre", nombre ? nombre : ""}, {"clase", clase ? clase : ""}};
                g_free(nombre);
                g_free(clase);
                if (GstElement* e = gst_device_create_element(dev, nullptr)) {
                    GstElementFactory* fab = gst_element_get_factory(e);
                    std::string desc = fab ? GST_OBJECT_NAME(fab) : "";
                    // Las propiedades que lo identifican (device-index, device, device-path…).
                    for (const char* prop :
                         {"device-index", "device-path", "device", "unique-id", "device-name"}) {
                        GParamSpec* ps = g_object_class_find_property(G_OBJECT_GET_CLASS(e), prop);
                        if (ps == nullptr || !(ps->flags & G_PARAM_READABLE)) continue;
                        GValue v = G_VALUE_INIT;
                        g_value_init(&v, ps->value_type);
                        g_object_get_property(G_OBJECT(e), prop, &v);
                        gchar* s = gst_value_serialize(&v);
                        if (s && *s && std::string(s) != "NULL" && std::string(s) != "-1") {
                            std::string val = s;
                            if (G_VALUE_HOLDS_STRING(&v)) val = "\"" + val + "\"";
                            desc += std::string(" ") + prop + "=" + val;
                        }
                        g_free(s);
                        g_value_unset(&v);
                    }
                    d["gst"] = desc;
                    gst_object_unref(e);
                }
                if (GstCaps* caps = gst_device_get_caps(dev)) {
                    json formatos = json::array();
                    for (guint i = 0; i < gst_caps_get_size(caps) && formatos.size() < 12; ++i) {
                        gchar* s = gst_structure_to_string(gst_caps_get_structure(caps, i));
                        formatos.push_back(s ? s : "");
                        g_free(s);
                    }
                    d["formatos"] = formatos;
                    gst_caps_unref(caps);
                }
                if (GstStructure* pr = gst_device_get_properties(dev)) {
                    gchar* s = gst_structure_to_string(pr);
                    d["propiedades"] = s ? s : "";
                    g_free(s);
                    gst_structure_free(pr);
                }
                gst.push_back(d);
            }
            g_list_free_full(lista, gst_object_unref);
            gst_device_monitor_stop(mon);
        }
        gst_object_unref(mon);
    }
#endif
    return gst;
}
} // namespace

void Plugins::dispositivos(std::function<void(json)> listo0) {
    buscandoEquipos_ = true;
    emit equiposCambio();
    auto listo = [this, listo0](json r) {
        equipos_ = r;
        buscandoEquipos_ = false;
        emit equiposCambio();
        listo0(r);
    };
    // 1) Cámaras y micrófonos (GStreamer, en otro hilo); 2) USB, HID y serie (Python).
    QPointer<Plugins> yo(this);
    std::thread([yo, listo]() {
        ba::platform::nombrarHilo("plugins-equipos");
        json gst = camarasGstImpl();
        QMetaObject::invokeMethod(
            qApp,
            [yo, listo, gst]() {
                if (yo) yo->dispositivosPython(gst, listo);
            },
            Qt::QueuedConnection);
    }).detach();
}

void Plugins::dispositivosPython(json gst, std::function<void(json)> listo) {
    // 2) USB, HID y serie: con el SDK (pyusb/hidapi/pyserial en una carpeta propia).
    const fs::path herr = carpeta_ / ".herramientas";
    std::error_code ec;
    fs::create_directories(herr, ec);
    if (!fs::exists(herr / "plugin.json"))
        escribirTexto(
            herr / "plugin.json",
            json{{"id", ".herramientas"}, {"dependencias", {"pyusb", "libusb-package", "hidapi", "pyserial"}}}
                .dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    const std::string script = R"PY(import json, sys
sys.path[:0] = [sys.argv[1], sys.argv[2]]
from ba_plugin import dispositivos as d
out = {}
for k, f in (("usb", d.usb_listar), ("hid", d.hid_listar), ("serie", d.serie_listar)):
    try:
        out[k] = f()
    except Exception as e:
        out[k + "_error"] = f"{type(e).__name__}: {e}"
print(json.dumps(out, ensure_ascii=False, default=str))
)PY";
    escribirTexto(herr / "listar.py", script);
    dependencias(".herramientas", [this, herr, gst, listo](std::string err, std::string) {
        if (!err.empty()) return listo(json{{"camaras_y_microfonos", gst}, {"usb_error", err}});
        Hijo::correr(this, q(python()), {"-I", "-B", q(herr / "listar.py"), q(sdk()), q(herr / "_libs")},
                     entornoPython(), 30000, [gst, listo](int, QByteArray out, QByteArray err) {
                         json r = json::parse(out.toStdString(), nullptr, false);
                         if (r.is_discarded() || !r.is_object())
                             r = {{"usb_error", err.right(1500).toStdString()}};
                         r["camaras_y_microfonos"] = gst;
                         listo(r);
                     });
    });
}

// --- Para la interfaz -------------------------------------------------------------------------------

QVariantList Plugins::listaQml() const {
    json l = listar();
    // Cada control con su formulario (los parámetros que declara, con el tipo del ejemplo).
    for (json& p : l)
        for (json& c : p["controles"])
            if (c.is_object()) c["campos"] = dejson(camposDeControl(c.value("parametros", json::object())));
    return qv(l).toList();
}

QVariantList Plugins::camposDeControl(const json& parametros) {
    namespace f = formulario;
    QVariantList out;
    if (!parametros.is_object()) return out;
    for (const auto& [k, ej] : parametros.items()) {
        const QString n = q(k);
        const QString kind = ej.is_boolean() ? "bool" : ej.is_number() ? "number" : ej.is_string() ? "text" : "json";
        QVariantMap c = f::campo(n, n, kind, QVariant());
        // Un ejemplo numérico es el valor de fábrica; un texto, cómo se escribe.
        c["placeholder"] = ej.is_string() ? q(ej.get<std::string>()) : q(ej.dump());
        out << c;
    }
    return out;
}

void Plugins::controlCamposUi(const QString& id, const QString& control, const QVariantMap& escrito) {
    json parametros = json::object();
    for (const json& p : listar())
        if (p.value("id", std::string()) == id.toStdString())
            for (const json& c : p.value("controles", json::array()))
                if (c.value("nombre", std::string()) == control.toStdString()) parametros = c.value("parametros", json::object());
    QVariantMap args;
    if (const QString e = formulario::convertirTodos(camposDeControl(parametros), escrito, &args); !e.isEmpty()) {
        emit respuesta(id, control, e, false);
        return;
    }
    controlUi(id, control, q(dejson(args).dump()));
}
QVariantList Plugins::ejemplosQml() const { return qv(ejemplosDisponibles()).toList(); }
QVariantList Plugins::tarjetasVideoQml() const {
    // Solo las de los que corren: una tarjeta de un plugin apagado no tiene quién la
    // procese (pasaría la imagen sin tocar), así que no se ofrece para agregar.
    json out = json::array();
    for (const auto& [id, p] : procesos_) {
        if (!p || p->estado != "corriendo") continue;
        const json man = leerJson(carpetaDe(id) / "plugin.json");
        for (const auto& d : p->declarado)
            if (d.value("t", "") == "tarjeta" && d.value("medio", "video") == "video")
                out.push_back({{"plugin", id},
                               {"tarjeta", d.value("nombre", std::string())},
                               {"nombre", man.value("nombre", id) + " · " + d.value("nombre", std::string())},
                               {"descripcion", d.value("descripcion", std::string())},
                               {"parametros", d.value("parametros", json::object())}});
    }
    return qv(out).toList();
}
QVariantMap Plugins::pruebasQml() const {
    json o = json::object();
    for (const auto& [k, v] : pruebas_)
        o[k] = v;
    return qv(o).toMap();
}
QVariantList Plugins::eventosQml() const { return qv(eventos("", "", 30)["recientes"]).toList(); }
QVariantMap Plugins::equiposQml() const {
    return equipos_.is_object() ? qv(equipos_).toMap() : QVariantMap{};
}
QString Plugins::carpetaTexto() const { return q(carpeta_); }
bool Plugins::hayPython() const { return fs::exists(python()); }

void Plugins::prenderPorHoy(const QString& id) {
    const std::string n = id.toStdString();
    const auto it = procesos_.find(n);
    if (it != procesos_.end() && it->second->estado == "corriendo") return; // ya anda: queda como lo dejaron
    prender(id, true);
    porHoy_.insert(n);
    guardarActivos();
}

void Plugins::prender(const QString& id, bool activo) {
    porHoy_.erase(id.toStdString());
    activar(id.toStdString(), activo, [this, id, activo](json e) {
        if (activo && e.value("estado", "") != "corriendo")
            avisar(ba::i18n::llenar(ba::i18n::traducir("plugins", "El plugin «%1» no arrancó: %2"), {id.toStdString(), e.value("error", ba::i18n::traducir("plugins", "mirá su registro"))}),
                   "warning");
        emit cambio();
    });
}

void Plugins::aprobarUi(const QString& id) {
    const json r = aprobar(id.toStdString(), "persona");
    avisarError(r.contains("error") ? q(r.value("error", std::string())) : QString());
}

QString Plugins::desaprobarUi(const QString& id) { return q(desaprobar(id.toStdString())); }

QVariantMap Plugins::aprobacionUi(const QString& id) const {
    const json a = aprobados();
    if (!a.contains(id.toStdString())) return {};
    return qv(a[id.toStdString()]).toMap();
}

void Plugins::reiniciarUi(const QString& id) {
    reiniciar(id.toStdString(), [this](json) { emit cambio(); });
}

void Plugins::probarUi(const QString& id) {
    probar(id.toStdString(), 3.0, json::array(), false, [](json) {});
}

QString Plugins::registroUi(const QString& id) const { return q(registro(id.toStdString(), 200)); }

bool Plugins::copiarEjemplo(const QString& ejemplo, const QString& id) {
    return sinError(q(desdeEjemplo(ejemplo.toStdString(), id.toStdString())));
}

bool Plugins::borrarUi(const QString& id) { return sinError(q(borrar(id.toStdString()))); }

QString Plugins::configTexto(const QString& id) const {
    return q(leerJson(carpetaDe(id.toStdString()) / "plugin.json").value("config", json::object()).dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
}

QString Plugins::guardarConfig(const QString& id, const QString& texto) {
    const json c = json::parse(texto.toStdString(), nullptr, false);
    if (c.is_discarded() || !c.is_object()) return tr("No es un JSON válido (tiene que ser un objeto: { … })");
    const fs::path arch = carpetaDe(id.toStdString()) / "plugin.json";
    json man = leerJson(arch);
    if (man.empty()) return tr("No existe el plugin");
    man["config"] = c;
    if (!escribirTexto(arch, man.dump(2, ' ', false, nlohmann::json::error_handler_t::replace))) return tr("No se pudo guardar");
    enviar(id.toStdString(), {{"t", "config"}, {"config", c}});
    emit cambio();
    return {};
}

QVariantList Plugins::camposDe(const json& config) const {
    namespace f = formulario;
    const auto termina = [](const std::string& k, const char* fin) {
        const std::string s(fin);
        return k == s.substr(1) || (k.size() > s.size() && k.compare(k.size() - s.size(), s.size(), s) == 0);
    };
    QVariantList escenas;
    if (const auto foto = rt_.ultimaFoto())
        for (const FotoMotor::Escena& e : foto->escenas) escenas << QVariantMap{{"value", q(e.nombre)}, {"label", q(e.nombre)}};
    QVariantList camaras{QVariantMap{{"value", QString()}, {"label", tr("La primera que haya")}}};
    if (opcionesDispositivo_)
        for (const QVariant& d : opcionesDispositivo_())
            camaras << QVariantMap{{"value", d.toMap().value("value")}, {"label", d.toMap().value("name")}};
    QVariantList out;
    if (!config.is_object()) return out;
    for (const auto& [k, v] : config.items()) {
        const QString n = q(k);
        const bool textoONada = v.is_string() || v.is_null();
        if (textoONada && termina(k, "_escena")) out << f::campo(n, n, "list", qv(v), {}, escenas);
        else if (textoONada && termina(k, "_dispositivo")) out << f::campo(n, n, "list", v.is_null() ? QVariant(QString()) : qv(v), {}, camaras);
        else if (v.is_boolean()) out << f::campo(n, n, "bool", v.get<bool>());
        else if (v.is_number()) out << f::campo(n, n, "number", qv(v));
        else if (v.is_string()) out << f::campo(n, n, "text", qv(v));
        else out << f::campo(n, n, "json", qv(v));
    }
    return out;
}

QVariantMap Plugins::esquemaConfig(const QString& id, const QString& texto) const {
    json c;
    if (texto.trimmed().isEmpty()) {
        c = leerJson(carpetaDe(id.toStdString()) / "plugin.json").value("config", json::object());
    } else {
        c = json::parse(texto.toStdString(), nullptr, false);
        if (c.is_discarded() || !c.is_object()) return {{"campos", QVariantList{}}, {"error", tr("No es un JSON válido (tiene que ser un objeto: { … })")}};
    }
    return {{"campos", camposDe(c)}, {"error", QString()}};
}

QString Plugins::configConCampos(const std::string& id, const json& config, const QVariantMap& cambios, json* out) const {
    (void)id;
    QVariantMap valores;
    if (const QString e = formulario::convertirTodos(camposDe(config), cambios, &valores); !e.isEmpty()) return e;
    *out = config.is_object() ? config : json::object();
    for (auto it = valores.cbegin(); it != valores.cend(); ++it) (*out)[it.key().toStdString()] = dejson(it.value());
    return {};
}

QString Plugins::guardarConfigCampos(const QString& id, const QVariantMap& cambios) {
    json c;
    const json antes = leerJson(carpetaDe(id.toStdString()) / "plugin.json").value("config", json::object());
    if (const QString e = configConCampos(id.toStdString(), antes, cambios, &c); !e.isEmpty()) return e;
    return guardarConfig(id, q(c.dump(2, ' ', false, nlohmann::json::error_handler_t::replace)));
}

QVariantMap Plugins::configConCambios(const QString& id, const QVariantMap& cambios) const {
    json c;
    const json antes = leerJson(carpetaDe(id.toStdString()) / "plugin.json").value("config", json::object());
    if (const QString e = configConCampos(id.toStdString(), antes, cambios, &c); !e.isEmpty())
        return {{"texto", QString()}, {"error", e}};
    return {{"texto", q(c.dump(2, ' ', false, nlohmann::json::error_handler_t::replace))}, {"error", QString()}};
}

void Plugins::controlUi(const QString& id, const QString& control, const QString& argsJson) {
    json args = json::parse(argsJson.trimmed().isEmpty() ? std::string("{}") : argsJson.toStdString(),
                            nullptr, false);
    if (args.is_discarded() || !args.is_object()) {
        emit respuesta(id, control, tr("Los argumentos no son un JSON válido"), false);
        return;
    }
    QPointer<Plugins> yo(this);
    pedir(
        id.toStdString(), "control", {{"nombre", control.toStdString()}, {"args", args}},
        [yo, id, control](json r) {
            if (!yo) return;
            const bool ok = r.value("ok", false);
            emit yo->respuesta(
                id, control,
                q(ok ? (r.contains("resultado") ? r["resultado"].dump(2, ' ', false, nlohmann::json::error_handler_t::replace) : std::string("hecho"))
                     : r.value("error", std::string())),
                ok);
        },
        30000);
}

// --- El panel ---------------------------------------------------------------------------------

json Plugins::panel(const std::string& id) const {
    auto it = procesos_.find(id);
    if (it == procesos_.end()) return nullptr;
    for (const auto& d : it->second->declarado)
        if (d.value("t", "") == "panel")
            return {{"titulo", d.value("titulo", std::string())},
                    {"controles", d.value("controles", json::array())}};
    return nullptr;
}

json& Plugins::valoresDe(const std::string& id) const {
    auto it = valores_.find(id);
    if (it != valores_.end()) return it->second;
    json g = leerJson(carpetaDe(id) / ".panel.json");
    return valores_[id] = g.is_object() ? g : json::object();
}

json Plugins::valores(const std::string& id) const { return valoresDe(id); }

std::string Plugins::ponerValor(const std::string& id, const std::string& clave, const json& valor) {
    const json pn = panel(id);
    if (pn.is_null()) return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no tiene panel (o no está prendido)"), {id});
    auto it = procesos_.find(id);
    if (it == procesos_.end() || it->second->estado != "corriendo") return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no está corriendo"), {id});
    std::string tipo;
    json c;
    for (const auto& x : pn["controles"])
        if (x.value("clave", "") == clave) {
            tipo = x.value("tipo", "");
            c = x;
        }
    if (tipo.empty() || tipo == "seccion")
        return ba::i18n::llenar(ba::i18n::traducir("plugins", "el panel de «%1» no tiene el control «%2»"), {id, clave});
    if (tipo == "indicador" || tipo == "medidor")
        return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» lo muestra el plugin: no se mueve desde afuera"), {clave});
    json v = valor;
    // Que llegue del tipo que espera el plugin (la interfaz y el asistente mandan lo que tienen).
    if (tipo == "deslizador" || tipo == "numero") {
        double d = v.is_number()   ? v.get<double>()
                   : v.is_string() ? std::atof(v.get<std::string>().c_str())
                                   : 0.0;
        if (c.contains("minimo") && c["minimo"].is_number()) d = std::max(d, c["minimo"].get<double>());
        if (c.contains("maximo") && c["maximo"].is_number()) d = std::min(d, c["maximo"].get<double>());
        const bool entero = c.contains("paso") && c["paso"].is_number() &&
                            std::floor(c["paso"].get<double>()) == c["paso"].get<double>();
        v = entero ? json(static_cast<long long>(std::llround(d))) : json(d);
    } else if (tipo == "interruptor") {
        v = v.is_boolean()  ? v.get<bool>()
            : v.is_string() ? (v == "true" || v == "si" || v == "sí" || v == "1")
                            : v.is_number() && v.get<double>() != 0;
    } else if (tipo == "opcion") {
        const std::string o = v.is_string() ? v.get<std::string>() : v.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        bool hay = false;
        for (const auto& x : c.value("opciones", json::array()))
            hay = hay || x == o;
        if (!hay) return ba::i18n::llenar(ba::i18n::traducir("plugins", "«%1» no es una opción de «%2»"), {o, clave});
        v = o;
    } else if (tipo == "texto") {
        v = v.is_string() ? v.get<std::string>() : v.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    } else if (tipo == "boton") {
        v = true;
    }
    enviar(id, {{"t", "valor"}, {"clave", clave}, {"valor", v}});
    if (tipo != "boton") {
        valoresDe(id)[clave] = v;
        valoresSucios_.insert(id);
        if (!guardarValoresT_) {
            guardarValoresT_ = new QTimer(this);
            guardarValoresT_->setSingleShot(true);
            guardarValoresT_->setInterval(800);
            connect(guardarValoresT_, &QTimer::timeout, this, [this]() { guardarValores(); });
        }
        guardarValoresT_->start();
        emit valoresCambio(q(id));
    }
    return {};
}

void Plugins::guardarValores() {
    for (const auto& id : valoresSucios_) {
        // Solo lo que mueve el operador (los controles de entrada), no lo que muestra el plugin.
        json g = json::object();
        const json pn = panel(id);
        if (pn.is_null()) continue; // apagado: lo que hay en disco queda como está
        const json& v = valoresDe(id);
        for (const auto& c : pn["controles"]) {
            const std::string t = c.value("tipo", ""), k = c.value("clave", "");
            if ((t == "deslizador" || t == "interruptor" || t == "opcion" || t == "texto" || t == "numero") &&
                v.contains(k))
                g[k] = v[k];
        }
        escribirTexto(carpetaDe(id) / ".panel.json", g.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    valoresSucios_.clear();
}

QVariantMap Plugins::valoresQml() const {
    // Los que ya se leyeron (los de los plugins que arrancaron): sin ir al disco acá.
    QVariantMap out;
    for (const auto& [id, v] : valores_) out.insert(q(id), qv(v));
    return out;
}

void Plugins::panelUi(const QString& id, const QString& clave, const QVariant& valor) {
    avisarError(q(ponerValor(id.toStdString(), clave.toStdString(), dejson(valor))));
}

bool Plugins::tarjetaUi(const QString& id, const QString& tarjeta, const QString& destino, bool audio) {
    json hecho;
    if (audio)
        return sinError(q(ponerFiltroAudio(id.toStdString(), tarjeta.toStdString(), destino.toStdString(), json::object(), &hecho)));
    // La de video la pone el grafo (en el dueño del motor): si no se pudo, llega como aviso.
    QPointer<Plugins> yo(this);
    ponerTarjeta(id.toStdString(), tarjeta.toStdString(), destino.toStdString(), json::object(),
                 [yo](const std::string& e, const json&) {
                     if (yo && !e.empty()) emit yo->aviso(QString::fromStdString(e), false);
                 });
    return true;
}

void Plugins::buscarEquipos() {
    if (buscandoEquipos_) return;
    dispositivos([](json) {});
}

void Plugins::abrirCarpeta(const QString& id) const {
    QDesktopServices::openUrl(QUrl::fromLocalFile(q(id.isEmpty() ? carpeta_ : carpetaDe(id.toStdString()))));
}

QString Plugins::codigo(const QString& id) const {
    const json v = ver(id.toStdString(), "");
    return q(v.value("contenido", std::string()));
}

json Plugins::secretosDe(const std::string& id) const {
    json out = json::array();
    const json man = leerJson(carpetaDe(id) / "plugin.json");
    for (const auto& x : man.value("secretos", json::array())) {
        const std::string clave = x.is_string() ? x.get<std::string>() : x.value("clave", std::string());
        if (clave.empty() || !idValido(clave)) continue;
        const std::string etiqueta = x.is_object() ? x.value("etiqueta", clave) : clave;
        out.push_back({{"clave", clave},
                       {"etiqueta", etiqueta},
                       {"cargada", cred::exists(credenciales_, ("plugin-" + id + "-" + clave).c_str())}});
    }
    return out;
}

QString Plugins::guardarSecreto(const QString& id, const QString& nombre, const QString& valor) {
    const std::string i = id.toStdString(), n = nombre.toStdString();
    bool declarada = false;
    for (const auto& x : secretosDe(i))
        declarada = declarada || x.value("clave", "") == n;
    if (!declarada) return tr("El plugin no declara la clave «%1»").arg(nombre);
    const std::string nom = "plugin-" + i + "-" + n;
    if (valor.isEmpty())
        cred::remove(credenciales_, nom.c_str());
    else if (!cred::write(credenciales_, nom.c_str(), valor.toUtf8()))
        return tr("No se pudo guardar");
    emit cambio();
    return {};
}

// --- Exportar e importar (con el zipfile del Python del programa: nada más que vendorear) ----

namespace {
const char* kZip = R"PY(import json, os, shutil, sys, zipfile
accion = sys.argv[1]
if accion == "exportar":
    origen, destino = sys.argv[2], sys.argv[3]
    base = os.path.basename(origen.rstrip("/"))
    with zipfile.ZipFile(destino, "w", zipfile.ZIP_DEFLATED) as z:
        for raiz, dirs, archivos in os.walk(origen):
            rel = os.path.relpath(raiz, origen)
            dirs[:] = [d for d in dirs if not (rel == "." and d in ("_libs", "datos")) and d != "__pycache__"]
            for a in archivos:
                if a.endswith(".pyc"):
                    continue
                p = os.path.join(raiz, a)
                z.write(p, os.path.join(base, os.path.relpath(p, origen)))
    print(json.dumps({"archivo": destino}))
else:
    archivo, carpeta, reemplazar = sys.argv[2], sys.argv[3], sys.argv[4] == "1"
    with zipfile.ZipFile(archivo) as z:
        nombres = [n for n in z.namelist() if not n.startswith("__MACOSX")]
        mans = [n for n in nombres if n.count("/") == 1 and n.endswith("/plugin.json")]
        if len(mans) != 1:
            print(json.dumps({"error": "no es un plugin exportado (tiene que tener <id>/plugin.json)"})); sys.exit(0)
        base = mans[0].split("/")[0]
        man = json.loads(z.read(mans[0]))
        pid = man.get("id") or base
        if not pid or pid.startswith(".") or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789-_" for c in pid):
            print(json.dumps({"error": f"id inválido: {pid!r}"})); sys.exit(0)
        destino = os.path.join(carpeta, pid)
        if os.path.exists(destino):
            if not reemplazar:
                print(json.dumps({"error": f"ya hay un plugin «{pid}» (reemplazar: true para pisarlo; su _libs y datos se conservan)", "id": pid})); sys.exit(0)
        for n in nombres:
            if not n.startswith(base + "/") or ".." in n.split("/") or n.endswith("/"):
                continue
            rel = n[len(base) + 1:]
            if rel.split("/")[0] in ("_libs", "datos"):
                continue
            p = os.path.join(destino, rel)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with z.open(n) as src, open(p, "wb") as dst:
                shutil.copyfileobj(src, dst)
    print(json.dumps({"id": pid}))
)PY";
} // namespace

void Plugins::exportar(const std::string& id, std::function<void(json)> listo) {
    if (!idValido(id) || !fs::exists(carpetaDe(id) / "plugin.json"))
        return listo(json{{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe el plugin «%1»"), {id})}});
    const json man = leerJson(carpetaDe(id) / "plugin.json");
    const fs::path dir = rt_.dataRoot() / "Exportado";
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path destino = dir / ("plugin-" + id + "-" + man.value("version", std::string("1.0")) + ".zip");
    Hijo::correr(this, q(python()), {"-I", "-B", "-c", kZip, "exportar", q(carpetaDe(id)), q(destino)},
                 entornoPython(), 120000, [listo](int, QByteArray out, QByteArray err) {
                     json r = json::parse(out.toStdString(), nullptr, false);
                     listo(r.is_discarded() || !r.is_object()
                               ? json{{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo armar el zip: %1"), {err.right(800).toStdString()})}}
                               : r);
                 });
}

void Plugins::importar(const std::string& archivo, bool reemplazar, std::function<void(json)> listo) {
    if (!fs::exists(archivo)) return listo(json{{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no existe «%1»"), {archivo})}});
    Hijo::correr(
        this, q(python()),
        {"-I", "-B", "-c", kZip, "importar", q(fs::path(archivo)), q(carpeta_), reemplazar ? "1" : "0"},
        entornoPython(), 120000, [this, listo](int, QByteArray out, QByteArray err) {
            json r = json::parse(out.toStdString(), nullptr, false);
            if (r.is_discarded() || !r.is_object())
                r = {{"error", ba::i18n::llenar(ba::i18n::traducir("plugins", "no se pudo abrir el zip: %1"), {err.right(800).toStdString()})}};
            if (!r.contains("error")) {
                r["estado"] = estado(r.value("id", std::string()));
                r["siguiente"] = ba::i18n::traducir(
                    "asistente", "plugin_probar y plugin_activar (las bibliotecas se bajan al probarlo o prenderlo)");
                emit cambio();
            }
            listo(r);
        });
}

void Plugins::exportarUi(const QString& id) {
    QPointer<Plugins> yo(this);
    exportar(id.toStdString(), [yo](json r) {
        if (!yo) return;
        if (r.contains("error")) return emit yo->aviso(q(r.value("error", std::string())), false);
        const QString arch = q(r.value("archivo", std::string()));
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(arch).absolutePath()));
        emit yo->aviso(QCoreApplication::translate("plugins", "Exportado: %1").arg(arch), true);
    });
}

void Plugins::importarUi(const QUrl& archivo) {
    QPointer<Plugins> yo(this);
    importar(archivo.toLocalFile().toStdString(), false, [yo](json r) {
        if (!yo) return;
        emit yo->aviso(r.contains("error")
                           ? q(r.value("error", std::string()))
                           : tr("Instalado «%1»: probalo y prendelo").arg(q(r.value("id", std::string()))),
                       !r.contains("error"));
    });
}

json Plugins::camarasYMicrofonos() { return camarasGstImpl(); }

void Plugins::correrPython(const QString& codigo, const QStringList& args, std::function<void(json)> listo) {
    const fs::path herr = carpeta_ / ".herramientas";
    std::error_code ec;
    fs::create_directories(herr, ec);
    if (!fs::exists(herr / "plugin.json"))
        escribirTexto(
            herr / "plugin.json",
            json{{"id", ".herramientas"}, {"dependencias", {"pyusb", "libusb-package", "hidapi", "pyserial"}}}
                .dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    QPointer<Plugins> yo(this);
    dependencias(".herramientas", [yo, herr, codigo, args, listo](std::string err, std::string) {
        if (!yo) return;
        if (!err.empty()) return listo(json{{"error", err}});
        const QString pre =
            QString("import sys; sys.path[:0] = [%1, %2]\n")
                .arg(q(json(yo->sdk().string()).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)), q(json((herr / "_libs").string()).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)));
        Hijo::correr(yo, q(yo->python()), QStringList{"-I", "-B", "-c", pre + codigo} + args, entornoPython(),
                     ba::ajustes::sAMs("plugins.herramientaS", 60), [listo](int, QByteArray out, QByteArray errb) {
                         json r = json::parse(out.trimmed().toStdString(), nullptr, false);
                         if (r.is_discarded())
                             r = {{"error", (errb.right(1500) + out.right(500)).toStdString()}};
                         listo(r);
                     });
    });
}

} // namespace ba::app::plugins
