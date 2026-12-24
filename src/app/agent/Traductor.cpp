// src/app/agent/Traductor.cpp — ver Traductor.hpp

#include "agent/Traductor.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "ajustes/Ajustes.hpp"

#include "agent/FlujosTexto.hpp"
#include "Subtitulos608.hpp"
#include "agent/ModelosLocales.hpp"
#include "agent/VozIdioma.hpp"
#include "i18n/I18nPerfiles.hpp"
#include "persist/ColaEscritura.hpp"
#include "platform/Paths.hpp"
#include "plugins/Hijo.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QPointer>
#include <QProcessEnvironment>
#include <QTimer>

#include <algorithm>
#include <sstream>
#include <fstream>

namespace fs = std::filesystem;

namespace ba::app::agent {

namespace {
using json = nlohmann::json;

QString q(const fs::path& p) { return QString::fromStdWString(p.wstring()); }
QString q(const std::string& s) { return QString::fromStdString(s); }

QVariant qv(const json& j) {
    if (j.is_array() || j.is_object())
        return QJsonDocument::fromJson(QByteArray::fromStdString(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).toVariant();
    return QJsonDocument::fromJson(QByteArray::fromStdString(json::array({j}).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)))
        .toVariant()
        .toList()
        .value(0);
}
json dejson(const QVariant& v) {
    const json j =
        json::parse(QJsonDocument::fromVariant(QVariantList{v}).toJson(QJsonDocument::Compact).toStdString(),
                    nullptr, false);
    return j.is_array() && !j.empty() ? j[0] : json();
}
/// Las variantes en castellano de un término (una o varias), la primera es su clave.
std::vector<std::string> variantes(const json& e) {
    std::vector<std::string> v;
    const json es = e.value("es", json());
    if (es.is_string())
        v.push_back(es.get<std::string>());
    else if (es.is_array())
        for (const auto& x : es)
            if (x.is_string() && !x.get<std::string>().empty()) v.push_back(x.get<std::string>());
    return v;
}
std::string clave(const json& e) {
    const auto v = variantes(e);
    return v.empty() ? std::string() : QString::fromStdString(v[0]).toLower().toStdString();
}
const char* kIdiomas[] = {"es", "en", "pt", "fr", "de", "ru", "zh"};
/// La clave de cada término del glosario: sus formas en castellano (es el formato del
/// archivo, datos/glosario-traduccion.json; los demás idiomas son columnas).
constexpr const char* kClaveGlosario = "es";
inline int kMaxCaidas() { return ba::ajustes::entero("traductor.maxCaidas", 5); }
} // namespace

// Los nombres se traducen al mostrarlos (QCoreApplication::translate("idiomas", …)): el MCP
// también los lee de acá.
const std::map<std::string, std::string>& Traductor::nombresIdiomas() {
    static const std::map<std::string, std::string> m{
        {"es", QT_TRANSLATE_NOOP("idiomas", "castellano")}, {"en", QT_TRANSLATE_NOOP("idiomas", "inglés")},
        {"pt", QT_TRANSLATE_NOOP("idiomas", "portugués (Brasil)")}, {"fr", QT_TRANSLATE_NOOP("idiomas", "francés")},
        {"de", QT_TRANSLATE_NOOP("idiomas", "alemán")}, {"ru", QT_TRANSLATE_NOOP("idiomas", "ruso")},
        {"zh", QT_TRANSLATE_NOOP("idiomas", "chino mandarín")}};
    return m;
}

std::string Traductor::codigoDe(const std::string& idioma) {
    // La única correspondencia entre los dos: ba::i18n dice "pt-BR"; los paquetes, "pt".
    const std::string l = voz_idioma::lengua(idioma);
    return nombresIdiomas().count(l) ? l : std::string();
}

std::string Traductor::origen() { return codigoDe(ba::i18n::idiomaDelEvento()); }

json Traductor::destinos(const std::string& de) const {
    json out = json::array();
    for (const char* k : kIdiomas) {
        if (de.empty() || de == k) continue;
        std::string err;
        const json ps = pasos(de, k, &err);
        if (!err.empty()) continue;
        out.push_back({{"codigo", k},
                       {"nombre", QCoreApplication::translate("idiomas", nombresIdiomas().at(k).c_str()).toStdString()},
                       {"pasos", ps.size()}});
    }
    return out;
}

QVariantMap Traductor::destinosPor() const {
    // Cómo se llama cada lengua en la suya: con su alfabeto.
    static const std::map<std::string, std::string> propios{{"es", "castellano"}, {"en", "English"}, {"pt", "português"}, {"fr", "français"},
                                                            {"de", "Deutsch"},    {"ru", "русский"}, {"zh", "中文"}};
    QVariantMap out;
    for (const char* de : kIdiomas) {
        json l = destinos(de);
        for (json& d : l) d["enElVideo"] = motor::cabe608(propios.at(d.value("codigo", std::string())));
        out.insert(de, qv(l).toList());
    }
    return out;
}

QVariantMap Traductor::idiomasDelEvento(const QString& idiomaEvento) const {
    // "" = el del operador (como ba::i18n::idiomaDelEvento).
    const std::string ev = idiomaEvento.isEmpty() ? ba::i18n::idiomaDelOperador() : idiomaEvento.toStdString();
    const std::string de = codigoDe(ev);
    const ba::i18n::Perfil p = ba::i18n::perfil(ev);
    const QString nombreEv = QString::fromStdString(p.nombre.empty() ? ev : p.nombre);
    QVariantMap out{{"evento", nombreEv},
                    {"origen", q(de)},
                    {"nombre", de.empty() ? nombreEv
                                          : QCoreApplication::translate("idiomas", nombresIdiomas().at(de).c_str())},
                    {"destinos", qv(destinos(de)).toList()},
                    {"ejemplo", QString::fromStdString(ba::i18n::En(ev).traducir(
                                    "traduccion", "Señor presidente, solicito pasar a cuarto intermedio."))}};
    if (de.empty())
        out["error"] = tr("No hay paquetes para traducir desde el idioma del evento (%1).").arg(nombreEv);
    else if (out["destinos"].toList().isEmpty())
        out["error"] = tr("No hay paquetes para traducir del %1 a otro idioma.").arg(out["nombre"].toString());
    return out;
}

Traductor::Traductor(fs::path dataRoot, ModelosLocales& modelos, FlujosTexto& flujos, QObject* parent)
    : QObject(parent), root_(std::move(dataRoot)), modelos_(modelos), flujos_(flujos) {
    QFile f(":/agent/glosario-traduccion.json");
    if (f.open(QIODevice::ReadOnly)) {
        const json g = json::parse(f.readAll().toStdString(), nullptr, false);
        if (g.is_object()) fabrica_ = g.value("terminos", json::array());
    }
    leer();
    leerGlosario();
    connect(&flujos_, &FlujosTexto::frase, this, &Traductor::alFrase);
    connect(&modelos_, &ModelosLocales::descargaCambio, this, [this]() {
        if (!modelos_.descargando()) emit cambio();
    });
    // Un paquete nuevo (o uno que se borra) cambia a qué idiomas se puede traducir.
    connect(this, &Traductor::cambio, this, &Traductor::delEventoCambio);
}

void Traductor::setIdiomaEvento(const QString& codigo) {
    if (codigo == idiomaEvento_) return;
    idiomaEvento_ = codigo;
    emit delEventoCambio();
}

Traductor::~Traductor() {
    if (hijo_) {
        hijo_->disconnect(this);
        hijo_->escribir("{\"op\":\"salir\"}\n");
        hijo_->terminar();
    }
}

// --- Configuración --------------------------------------------------------------------

namespace {
/// `nombre` vacío = «<desde> · <a>» (sigue al idioma si se lo cambia).
json resolverNombre(json t) {
    if (t.value("nombre", std::string()).empty())
        t["nombre"] = t.value("desde", std::string()) + " · " + t.value("a", std::string("en"));
    return t;
}
} // namespace

void Traductor::leer() {
    if (tarjetas_.listar) {
        json l = json::array();
        for (const auto& t : tarjetas_.listar())
            l.push_back(resolverNombre(t));
        for (const auto& t : porMigrar_)
            l.push_back(t);
        traducciones_ = l;
        return;
    }
    const json j = config::leerObjeto(root_ / "Config" / "traducciones.json");
    traducciones_ = j.is_object() ? j.value("traducciones", json::array()) : json::array();
}

void Traductor::guardar() const {
    if (!tarjetas_.listar)
        config::guardar(root_ / "Config" / "traducciones.json", {{"traducciones", traducciones_}});
}

void Traductor::setTarjetas(Tarjetas t) {
    porMigrar_ = traducciones_; // las del archivo
    tarjetas_ = std::move(t);
    migrar();
    sincronizar();
}

void Traductor::migrar() {
    if (porMigrar_.empty() || migrando_) return;
    migrando_ = true; // agregar una tarjeta avisa que cambió el rack, y eso vuelve acá
    json quedan = json::array();
    for (const auto& v : porMigrar_) {
        std::string id;
        if (tarjetas_.agregar(v, &id).empty()) {
            // La última frase sigue a la vista con el id nuevo.
            const auto u = ultima_.find(v.value("id", std::string()));
            if (u != ultima_.end()) ultima_[id] = u->second;
        } else {
            quedan.push_back(v);
        }
    }
    porMigrar_ = quedan;
    const fs::path a = root_ / "Config" / "traducciones.json";
    std::error_code ec;
    if (porMigrar_.empty()) {
        ba::persist::cola().vaciar(); // lo encolado antes, al disco: si no, el escritor lo recrea
        fs::rename(a, a.string() + ".migrado", ec);
    } else
        config::guardar(a, {{"traducciones", porMigrar_}});
    migrando_ = false;
}

void Traductor::sincronizar() {
    migrar();
    const json antes = traducciones_;
    leer();
    if (traducciones_ == antes) return;
    emit cambio();
    emit flujos_.cambio();
}

json Traductor::lista() const {
    json out = json::array();
    for (json t : traducciones_) {
        std::string err;
        pasos(t.value("idioma_desde", std::string()), t.value("a", std::string()), &err);
        const json f = faltan(t.value("idioma_desde", std::string()), t.value("a", std::string()));
        t["faltan"] = f;
        // «pausada» y «lista» son estados (los compara EstadoIA); el resto, el texto que se muestra.
        t["estado"] = t.value("desde", std::string()).empty() ? tr("elegí qué salida de texto traducir").toStdString()
                      : !err.empty()                          ? err
                      : !f.empty() ? tr("falta bajar %n paquete", "", static_cast<int>(f.size())).toStdString()
                      : !t.value("activa", true)   ? "pausada"
                      : motor_.startsWith("error") ? motor_.toStdString()
                                                   : "lista";
        const auto u = ultima_.find(t.value("id", std::string()));
        if (u != ultima_.end()) t["ultima"] = u->second;
        out.push_back(t);
    }
    return out;
}

std::string Traductor::agregar(const std::string& desde, const std::string& idiomaDesde, const std::string& a,
                               const std::string& nombre, const json& opciones, json* hecha) {
    const std::string de = idiomaDesde.empty() ? origen() : idiomaDesde;
    if (desde.empty()) return tr("falta la salida de texto a traducir (`desde`)").toStdString();
    if (de.empty()) return sinOrigen();
    if (!nombresIdiomas().count(a)) return tr("idioma «%1» desconocido (hay: es, en, pt, fr, de, ru, zh)").arg(q(a)).toStdString();
    if (!nombresIdiomas().count(de)) return tr("idioma de origen «%1» desconocido").arg(q(de)).toStdString();
    std::string err;
    pasos(de, a, &err);
    if (!err.empty()) return err;
    const std::string n = nombre.empty() ? desde + " · " + a : nombre;
    if (n == desde) return tr("la salida traducida no puede llamarse igual que la original").toStdString();
    for (const auto& t : traducciones_)
        if (t.value("nombre", "") == n) return tr("ya hay una traducción que publica en «%1»").arg(q(n)).toStdString();
    json t{{"desde", desde},
           {"idioma_desde", de},
           {"a", a},
           {"nombre", nombre},
           {"activa", opciones.value("activa", true)},
           {"rotulo", opciones.value("rotulo", std::string())},
           {"archivo", opciones.value("archivo", false)},
           {"espera_ms", opciones.value("espera_ms", 600)},
           {"maximo_ms", opciones.value("maximo_ms", 8000)}};
    if (opciones.contains("fuente")) t["fuente"] = opciones["fuente"];
    if (tarjetas_.agregar) {
        std::string id;
        const std::string e = tarjetas_.agregar(t, &id);
        if (!e.empty()) return e;
        sincronizar();
        for (const auto& x : traducciones_)
            if (x.value("id", "") == id && hecha) *hecha = x;
        return {};
    }
    t["id"] = "t" + std::to_string(QDateTime::currentMSecsSinceEpoch());
    t["nombre"] = n;
    traducciones_.push_back(t);
    guardar();
    if (hecha) *hecha = t;
    emit cambio();
    emit flujos_.cambio();
    return {};
}

std::string Traductor::ajustar(const std::string& id, const json& cambios) {
    json c = json::object();
    for (const char* k :
         {"activa", "rotulo", "archivo", "nombre", "a", "idioma_desde", "espera_ms", "maximo_ms", "desde"})
        if (cambios.contains(k)) c[k] = cambios[k];
    if (c.contains("a") && !nombresIdiomas().count(c.value("a", std::string())))
        return tr("idioma «%1» desconocido").arg(q(c.value("a", std::string()))).toStdString();
    if (c.contains("idioma_desde") && !nombresIdiomas().count(c.value("idioma_desde", std::string())))
        return tr("idioma de origen «%1» desconocido").arg(q(c.value("idioma_desde", std::string()))).toStdString();
    for (auto& t : porMigrar_)
        if (t.value("id", "") == id) {
            for (auto it = c.begin(); it != c.end(); ++it)
                t[it.key()] = it.value();
            config::guardar(root_ / "Config" / "traducciones.json", {{"traducciones", porMigrar_}});
            sincronizar();
            return {};
        }
    if (tarjetas_.ajustar) {
        const std::string e = tarjetas_.ajustar(id, c);
        if (e.empty()) sincronizar();
        return e;
    }
    for (auto& t : traducciones_) {
        if (t.value("id", "") != id) continue;
        for (auto it = c.begin(); it != c.end(); ++it)
            t[it.key()] = it.value();
        guardar();
        emit cambio();
        emit flujos_.cambio();
        return {};
    }
    return tr("no hay una traducción «%1»").arg(q(id)).toStdString();
}

std::string Traductor::quitar(const std::string& id) {
    for (auto it = porMigrar_.begin(); it != porMigrar_.end(); ++it)
        if (it->value("id", "") == id) {
            porMigrar_.erase(it);
            config::guardar(root_ / "Config" / "traducciones.json", {{"traducciones", porMigrar_}});
            sincronizar();
            return {};
        }
    if (tarjetas_.quitar) {
        const std::string e = tarjetas_.quitar(id);
        if (e.empty()) sincronizar();
        return e;
    }
    const auto n = traducciones_.size();
    traducciones_.erase(std::remove_if(traducciones_.begin(), traducciones_.end(),
                                       [&](const json& t) { return t.value("id", "") == id; }),
                        traducciones_.end());
    if (traducciones_.size() == n) return tr("no hay una traducción «%1»").arg(q(id)).toStdString();
    guardar();
    emit cambio();
    emit flujos_.cambio();
    return {};
}

json Traductor::salidas() const {
    json out = json::array();
    for (const auto& t : traducciones_) {
        if (t.value("desde", std::string()).empty()) continue;
        const auto idioma = nombresIdiomas().find(t.value("a", std::string("en")));
        out.push_back(
            {{"flujo", t.value("nombre", "")},
             {"fuente", t.value("desde", "")},
             {"origen",
              tr("Traducción al %1 de «%2»")
                  .arg(idioma != nombresIdiomas().end() ? QCoreApplication::translate("idiomas", idioma->second.c_str())
                                                        : q(t.value("a", std::string())),
                       q(t.value("desde", std::string())))
                  .toStdString()},
             {"modo", "traduccion"},
             {"salidas",
              {{"archivo", t.value("archivo", false)}, {"rotulo", t.value("rotulo", std::string())}}}});
    }
    return out;
}

json Traductor::salidaDe(const std::string& flujo) const {
    for (const auto& s : salidas())
        if (s.value("flujo", "") == flujo) return s;
    return nullptr;
}

// --- Paquetes -----------------------------------------------------------------------------

std::string Traductor::sinOrigen() {
    const std::string ev = ba::i18n::idiomaDelEvento();
    const ba::i18n::Perfil p = ba::i18n::perfil(ev);
    return tr("no hay paquetes para traducir desde el idioma del evento (%1); hay: es, en, pt, fr, de, ru, zh")
        .arg(QString::fromStdString(p.nombre.empty() ? ev : p.nombre))
        .toStdString();
}

json Traductor::pasos(const std::string& desde, const std::string& a, std::string* error) const {
    // Sin origen: el idioma del evento.
    const std::string de = desde.empty() ? origen() : desde;
    if (de.empty()) {
        if (error) *error = sinOrigen();
        return json::array();
    }
    json directos = json::object(); // "es>en" -> {repo, archivo, instalado}
    for (const QVariant& v : modelos_.catalogo()) {
        const QVariantMap m = v.toMap();
        if (m.value("tipo").toString() != "traduccion") continue;
        directos[(m.value("de").toString() + ">" + m.value("a").toString()).toStdString()] =
            json{{"repo", m.value("repo").toString().toStdString()},
                 {"archivo", m.value("archivo").toString().toStdString()},
                 {"instalado", m.value("instalado").toBool()}};
    }
    json out = json::array();
    if (de == a) {
        if (error) *error = tr("el idioma de origen y el de destino son el mismo").toStdString();
        return out;
    }
    const auto armar = [&](const std::string& x, const std::string& y) {
        json p = directos.contains(x + ">" + y) ? directos[x + ">" + y] : json();
        if (p.is_null()) return false;
        p["de"] = x;
        p["a"] = y;
        out.push_back(p);
        return true;
    };
    if (armar(de, a)) return out;
    out = json::array();
    // Sin paquete directo, pasando por otro idioma: el inglés primero (casi todos los
    // paquetes van y vienen del inglés), después cualquiera que tenga los dos tramos.
    std::vector<std::string> intermedios{"en"};
    for (const char* k : kIdiomas)
        if (std::string(k) != "en") intermedios.emplace_back(k);
    for (const std::string& x : intermedios) {
        if (x == de || x == a) continue;
        out = json::array();
        if (armar(de, x) && armar(x, a)) return out;
    }
    if (error) *error = tr("no hay cómo traducir de %1 a %2").arg(q(de)).arg(q(a)).toStdString();
    return json::array();
}

json Traductor::faltan(const std::string& de, const std::string& a) const {
    json out = json::array();
    std::string err;
    for (const auto& p : pasos(de, a, &err))
        if (!p.value("instalado", false)) out.push_back(p.value("repo", ""));
    return out;
}

std::string Traductor::bajar(const std::string& de, const std::string& a) {
    std::string err;
    pasos(de, a, &err);
    if (!err.empty()) return err;
    // A la cola de descargas: la que ya está en la cola o bajada no se repite.
    for (const auto& r : faltan(de, a)) modelos_.descargar(q(r.get<std::string>()));
    return {};
}

// --- El motor -------------------------------------------------------------------------------

void Traductor::arrancarMotor() {
    if (hijo_ && hijo_->corriendo()) return;
    const fs::path raiz = ba::platform::bundleRoot();
#if defined(_WIN32)
    const fs::path python = raiz / "python" / "python.exe";
#else
    const fs::path python = raiz / "python" / "bin" / "python3";
#endif
    const fs::path script = raiz / "traductor" / "traductor.py";
    std::error_code ec;
    if (!fs::exists(python, ec) || !fs::exists(script, ec)) {
        motor_ = "error: " + tr("el programa no trae el Python o el traductor"); // «error» es el estado
        fallarCola();
        return;
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString& k : env.keys())
        if (k.startsWith("PYTHON")) env.remove(k);
    hijo_ = std::make_unique<plugins::Hijo>();
    connect(hijo_.get(), &plugins::Hijo::salida, this, &Traductor::leerSalida);
    connect(hijo_.get(), &plugins::Hijo::termino, this, [this](int, bool) { alSalir(); });
    QString err;
    if (!hijo_->iniciar(q(python), {"-I", "-B", q(script)}, env, q(raiz), false, &err)) {
        motor_ = "error: " + err;
        hijo_.reset();
        fallarCola();
        return;
    }
    motor_ = "arrancando";
    emit cambio();
}

void Traductor::fallarCola() {
    // Si el motor no arranca, lo pedido se contesta con el error: antes quedaba
    // esperando para siempre (y el MCP `traducir` no volvía).
    auto cola = std::move(cola_);
    cola_.clear();
    for (auto& p : cola)
        p.listo({{"error", motor_.toStdString()}});
    emit cambio();
}

void Traductor::leerSalida() {
    if (!hijo_) return;
    pendiente_ += hijo_->leerSalida();
    hijo_->leerErrores(); // diagnóstico: no se acumula
    int i;
    while ((i = pendiente_.indexOf('\n')) >= 0) {
        const QByteArray l = pendiente_.left(i);
        pendiente_.remove(0, i + 1);
        const json m = json::parse(l.toStdString(), nullptr, false);
        if (!m.is_object()) continue;
        if (m.value("ev", "") == "listo") {
            motor_ = "listo";
            caidas_ = 0;
            emit cambio();
            mandar();
            continue;
        }
        const long long id = m.value("id", json(-1)).is_number() ? m["id"].get<long long>() : -1;
        auto it = enCurso_.find(id);
        if (it == enCurso_.end()) continue;
        Listo cb = std::move(it->second);
        enCurso_.erase(it);
        cb(m);
    }
}

void Traductor::alSalir() {
    hijo_.reset();
    pendiente_.clear();
    auto pend = std::move(enCurso_);
    enCurso_.clear();
    for (auto& [id, cb] : pend)
        cb({{"error", tr("el traductor se cerró").toStdString()}});
    if (++caidas_ > kMaxCaidas()) {
        motor_ = "error: " + tr("el traductor se cayó varias veces seguidas (ver Logs)");
        for (auto& p : cola_)
            p.listo({{"error", motor_.toStdString()}});
        cola_.clear();
        emit cambio();
        return;
    }
    motor_ = "apagado";
    emit cambio();
    if (!cola_.empty()) QTimer::singleShot(ba::ajustes::entero("traductor.relanzarMs", 500), this, [this]() { arrancarMotor(); });
}

void Traductor::mandar() {
    if (motor_ != "listo" || !hijo_) return arrancarMotor();
    // Una a la vez: el motor es secuencial y así una frase no espera a otra que ya no importa.
    while (!cola_.empty() && enCurso_.empty()) {
        Pedido p = std::move(cola_.front());
        cola_.pop_front();
        const long long id = ++n_;
        p.mensaje["id"] = id;
        enCurso_[id] = [this, cb = std::move(p.listo)](json r) {
            cb(std::move(r));
            QTimer::singleShot(0, this, [this]() { mandar(); });
        };
        hijo_->escribir(QByteArray::fromStdString(p.mensaje.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) + "\n"));
    }
}

void Traductor::traducir(const QString& texto, const std::string& de, const std::string& a, Listo listo) {
    const std::string desde = de.empty() ? origen() : de;
    std::string err;
    const json ps = pasos(desde, a, &err);
    if (!err.empty()) return listo({{"error", err}});
    json cadena = json::array();
    for (const auto& p : ps) {
        const fs::path carpeta = modelos_.carpetaInstalada(q(p.value("repo", "")));
        if (carpeta.empty())
            return listo({{"error", tr("falta bajar %1 (Traducción: «Bajar», o traduccion_bajar)").arg(q(p.value("repo", std::string()))).toStdString()}});
        cadena.push_back({{"de", p["de"]},
                          {"a", p["a"]},
                          {"paquete", (carpeta / p.value("archivo", std::string())).string()}});
    }
    // Si se juntan muchas (alguien habla rapidísimo), se descartan las más viejas.
    while (cola_.size() > 8) {
        cola_.front().listo({{"error", tr("descartada: llegaron otras más nuevas").toStdString()}});
        cola_.pop_front();
    }
    cola_.push_back({{{"op", "traducir"},
                      {"texto", texto.toStdString()},
                      {"de", desde},
                      {"a", a},
                      {"pasos", cadena},
                      {"glosario", glosarioActivo()}},
                     std::move(listo)});
    mandar();
}

namespace {
/// Termina una oración: punto, signo de pregunta o de exclamación, puntos suspensivos.
bool cierra(const QString& t) {
    const QString s = t.trimmed();
    if (s.isEmpty()) return false;
    const QChar c = s.back();
    return c == '.' || c == '?' || c == '!' || c == QChar(0x2026) || c == QChar(0x3002) || c == ':' ||
           c == ';';
}
inline std::size_t kLargoMaximo() { return static_cast<std::size_t>(ba::ajustes::entero("traductor.largoMax", 280)); } ///< caracteres: más que esto no se espera
} // namespace

void Traductor::alFrase(const QString& flujo, const QString& texto) {
    const std::string f = flujo.toStdString();
    for (const auto& t : traducciones_) {
        if (t.value("desde", "") != f || !t.value("activa", true)) continue;
        const std::string id = t.value("id", "");
        Junta& j = juntas_[id];
        const qint64 ahora = QDateTime::currentMSecsSinceEpoch();
        if (j.texto.isEmpty()) j.desde = ahora;
        j.texto = j.texto.isEmpty() ? texto.trimmed() : j.texto + " " + texto.trimmed();
        if (!j.timer) {
            j.timer = new QTimer(this);
            j.timer->setSingleShot(true);
            connect(j.timer, &QTimer::timeout, this, [this, id]() { soltar(id); });
        }
        const int espera = t.value("espera_ms", 600);
        const qint64 maximo = t.value("maximo_ms", 8000);
        if (cierra(j.texto)) {
            j.timer->stop();
            soltar(id);
        } else if (j.texto.size() > kLargoMaximo() || ahora - j.desde >= maximo) {
            // Demasiado largo o demasiado tiempo sin punto: se traduce hasta la
            // última coma (si deja algo razonable) y el resto sigue juntándose.
            j.timer->stop();
            const int c = j.texto.lastIndexOf(',');
            const QString resto = c > 40 ? j.texto.mid(c + 1).trimmed() : QString();
            if (c > 40) j.texto = j.texto.left(c + 1);
            soltar(id);
            Junta& r = juntas_[id];
            r.texto = resto;
            r.desde = ahora;
            if (!resto.isEmpty()) r.timer->start(espera);
        } else {
            // La pausa normal, sin pasarse del máximo.
            j.timer->start(static_cast<int>(std::clamp<qint64>(maximo - (ahora - j.desde), 0, espera)));
        }
    }
}

void Traductor::soltar(const std::string& id) {
    auto jt = juntas_.find(id);
    if (jt == juntas_.end() || jt->second.texto.trimmed().isEmpty()) return;
    const QString texto = jt->second.texto;
    jt->second.texto.clear();
    for (const auto& t : traducciones_) {
        if (t.value("id", "") != id) continue;
        const std::string nombre = t.value("nombre", "");
        const QString flujo = QString::fromStdString(t.value("desde", std::string()));
        QPointer<Traductor> yo(this);
        traducir(texto, t.value("idioma_desde", std::string()), t.value("a", std::string()),
                 [yo, id, nombre, flujo](json r) {
                     if (!yo) return;
                     if (r.contains("texto") && !r["texto"].get<std::string>().empty()) {
                         yo->flujos_.publicar(q(nombre), q(r["texto"].get<std::string>()),
                                              tr("Traducción de «%1»").arg(flujo));
                         yo->ultima_[id] = {
                             {"texto", r["texto"]},
                             {"ms", r.value("ms", 0)},
                             {"hora", QDateTime::currentDateTime().toString("HH:mm:ss").toStdString()}};
                     } else {
                         yo->ultima_[id] = {{"error", r.value("error", std::string("sin texto"))}};
                     }
                     emit yo->cambio();
                 });
    }
}

// --- Glosario ---------------------------------------------------------------------------------

fs::path Traductor::archivoGlosario() const { return root_ / "Config" / "glosario-traduccion.json"; }

void Traductor::leerGlosario() {
    const json j = config::leerObjeto(archivoGlosario());
    operador_ = j.is_object() ? j : json::object();
    for (const char* k : {"terminos", "apagados", "grupos_apagados"})
        if (!operador_.contains(k) || !operador_[k].is_array()) operador_[k] = json::array();
}

void Traductor::guardarGlosario() const {
    json g = operador_;
    g["_comentario"] =
        "El glosario del operador para la traducción en vivo. Se suma al de fábrica y lo pisa por la primera "
        "forma en castellano "
        "(`es`). Cada término: {\"es\": [\"forma\", \"otra forma\"], \"en\": \"...\", \"pt\": \"...\", "
        "\"fr\": \"...\", \"de\": \"...\", "
        "\"ru\": \"...\", \"zh\": \"...\", \"grupo\": \"...\"}. `apagados`: términos de fábrica que no se "
        "usan; `grupos_apagados`: "
        "grupos enteros. Se puede editar a mano: la app lo relee al cambiar algo desde la interfaz o MCP.";
    config::guardar(archivoGlosario(), g);
}

json Traductor::glosario() const {
    std::set<std::string> apagados, gruposApagados, delOperador;
    for (const auto& x : operador_["apagados"])
        apagados.insert(QString::fromStdString(x.get<std::string>()).toLower().toStdString());
    for (const auto& x : operador_["grupos_apagados"])
        gruposApagados.insert(x.get<std::string>());
    json out = json::array();
    for (json e : operador_["terminos"]) {
        delOperador.insert(clave(e));
        e["origen"] = "operador";
        e["activo"] = !gruposApagados.count(e.value("grupo", std::string("operador")));
        if (!e.contains("grupo")) e["grupo"] = "operador";
        out.push_back(e);
    }
    for (json e : fabrica_) {
        if (delOperador.count(clave(e))) continue; // lo pisa el del operador
        e["origen"] = "fabrica";
        e["activo"] = !apagados.count(clave(e)) && !gruposApagados.count(e.value("grupo", std::string()));
        out.push_back(e);
    }
    return out;
}

std::string Traductor::glosarioCsv() const {
    const auto campo = [](std::string v) {
        for (auto& c : v)
            if (c == ';' || c == '\n' || c == '\r') c = ' ';
        return v;
    };
    std::string out = "es;en;pt;fr;de;ru;zh;grupo;revisado_por\n";
    for (const auto& e : glosario()) {
        std::string es;
        for (const auto& f : variantes(e)) es += (es.empty() ? "" : "|") + f;
        out += campo(es);
        for (const char* k : {"en", "pt", "fr", "de", "ru", "zh"}) out += ";" + campo(e.value(k, std::string()));
        out += ";" + campo(e.value("grupo", std::string())) + ";" + campo(e.value("revisado_por", std::string())) + "\n";
    }
    return out;
}

std::string Traductor::glosarioImportarCsv(const std::string& csv, const std::string& revisadoPor, int* cuantos) {
    if (revisadoPor.empty()) return tr("falta `revisado_por`: quién revisó el glosario").toStdString();
    std::istringstream is(csv);
    std::string l;
    int n = 0;
    std::vector<std::string> errores;
    while (std::getline(is, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.empty() || l.rfind("es;", 0) == 0) continue; // encabezado
        std::vector<std::string> c;
        std::string x;
        std::istringstream cs(l);
        while (std::getline(cs, x, ';')) c.push_back(x);
        while (c.size() < 9) c.emplace_back();
        json e = json::object();
        json formas = json::array();
        std::istringstream fs(c[0]);
        while (std::getline(fs, x, '|'))
            if (!x.empty()) formas.push_back(x);
        e["es"] = formas;
        const char* idiomas[] = {"en", "pt", "fr", "de", "ru", "zh"};
        for (int i = 0; i < 6; ++i)
            if (!c[static_cast<std::size_t>(i + 1)].empty()) e[idiomas[i]] = c[static_cast<std::size_t>(i + 1)];
        if (!c[7].empty()) e["grupo"] = c[7];
        e["revisado_por"] = revisadoPor;
        if (const std::string err = glosarioAgregar(e); !err.empty()) errores.push_back(c[0] + ": " + err);
        else ++n;
    }
    if (cuantos != nullptr) *cuantos = n;
    if (n == 0) return errores.empty() ? tr("el CSV no tiene términos").toStdString() : errores.front();
    return {};
}

QString Traductor::glosarioExportarUi() {
    const fs::path ruta = archivoGlosario().parent_path() / "glosario-para-revision.csv";
    std::ofstream o(ruta);
    if (!o) return {};
    o << glosarioCsv();
    return QString::fromStdString(ruta.string());
}

QString Traductor::glosarioImportarUi(const QUrl& url, const QString& revisadoPor) {
    std::ifstream f(url.toLocalFile().toStdString());
    if (!f) return tr("no pude leer el archivo");
    const std::string csv((std::istreambuf_iterator<char>(f)), {});
    int n = 0;
    const std::string e = glosarioImportarCsv(csv, revisadoPor.trimmed().toStdString(), &n);
    return QString::fromStdString(e);
}

json Traductor::glosarioActivo() const {
    json out = json::array();
    for (const auto& e : glosario())
        if (e.value("activo", true)) {
            json x = e;
            x.erase("origen");
            x.erase("activo");
            x.erase("grupo");
            out.push_back(x);
        }
    return out;
}

std::string Traductor::glosarioAgregar(const json& entrada) {
    leerGlosario(); // por si lo editaron a mano
    json e = entrada;
    if (e.contains("es") && e["es"].is_string()) e["es"] = json::array({e["es"]});
    if (variantes(e).empty()) return tr("falta `es`: el término en castellano (o una lista de formas)").toStdString();
    bool alguno = false;
    for (const char* k : kIdiomas)
        if (std::string(k) != "es" && e.contains(k) && e[k].is_string() && !e[k].get<std::string>().empty())
            alguno = true;
    if (!alguno) return tr("falta al menos una traducción (en, pt, fr, de, ru, zh)").toStdString();
    json limpio = json::object();
    for (const char* k : kIdiomas)
        if (e.contains(k)) limpio[k] = e[k];
    if (e.contains("grupo") && e["grupo"].is_string()) limpio["grupo"] = e["grupo"];
    if (e.contains("revisado_por") && e["revisado_por"].is_string() && !e["revisado_por"].get<std::string>().empty())
        limpio["revisado_por"] = e["revisado_por"];
    auto& t = operador_["terminos"];
    const std::string c = clave(limpio);
    t.erase(std::remove_if(t.begin(), t.end(), [&](const json& x) { return clave(x) == c; }), t.end());
    t.push_back(limpio);
    // Si era uno de fábrica apagado, vuelve a valer (ahora con lo del operador).
    auto& ap = operador_["apagados"];
    ap.erase(std::remove_if(ap.begin(), ap.end(),
                            [&](const json& x) {
                                return QString::fromStdString(x.get<std::string>()).toLower().toStdString() ==
                                       c;
                            }),
             ap.end());
    guardarGlosario();
    emit glosarioCambio();
    return {};
}

std::string Traductor::glosarioQuitar(const std::string& es) {
    leerGlosario();
    const std::string c = QString::fromStdString(es).toLower().toStdString();
    auto& t = operador_["terminos"];
    const auto n = t.size();
    t.erase(std::remove_if(t.begin(), t.end(),
                           [&](const json& x) {
                               const auto v = variantes(x);
                               return std::any_of(v.begin(), v.end(), [&](const std::string& s) {
                                   return QString::fromStdString(s).toLower().toStdString() == c;
                               });
                           }),
            t.end());
    bool deFabrica = false;
    for (const auto& e : fabrica_) {
        const auto v = variantes(e);
        if (std::any_of(v.begin(), v.end(), [&](const std::string& s) {
                return QString::fromStdString(s).toLower().toStdString() == c;
            })) {
            operador_["apagados"].push_back(clave(e));
            deFabrica = true;
        }
    }
    if (t.size() == n && !deFabrica) return tr("no hay un término «%1» en el glosario").arg(q(es)).toStdString();
    guardarGlosario();
    emit glosarioCambio();
    return {};
}

std::string Traductor::glosarioGrupo(const std::string& grupo, bool activo) {
    leerGlosario();
    auto& g = operador_["grupos_apagados"];
    g.erase(std::remove(g.begin(), g.end(), json(grupo)), g.end());
    if (!activo) g.push_back(grupo);
    guardarGlosario();
    emit glosarioCambio();
    return {};
}

// --- Interfaz ---------------------------------------------------------------------------------

QVariantList Traductor::traduccionesQml() const { return qv(lista()).toList(); }

QVariantList Traductor::idiomasQml() const {
    QVariantList out;
    for (const char* k : kIdiomas)
        out << QVariantMap{{"codigo", k}, {"nombre", QCoreApplication::translate("idiomas", nombresIdiomas().at(k).c_str())}};
    return out;
}

QVariantList Traductor::idiomasGlosarioQml() const {
    QVariantList out;
    for (const char* k : kIdiomas)
        if (std::string(k) != kClaveGlosario)
            out << QVariantMap{{"codigo", k}, {"nombre", QCoreApplication::translate("idiomas", nombresIdiomas().at(k).c_str())}};
    return out;
}

QVariantList Traductor::glosarioQml() const { return qv(glosario()).toList(); }

QVariantList Traductor::gruposQml() const {
    std::map<std::string, std::pair<int, bool>> g;
    for (const auto& e : glosario()) {
        auto& x = g[e.value("grupo", std::string("operador"))];
        ++x.first;
        x.second = x.second || e.value("activo", true);
    }
    std::set<std::string> apagados;
    for (const auto& x : operador_["grupos_apagados"])
        apagados.insert(x.get<std::string>());
    QVariantList out;
    static const std::map<std::string, const char*> nombres{
        {"general", QT_TRANSLATE_NOOP("traductor", "Generales de cabina")},
        {"asamblea", QT_TRANSLATE_NOOP("traductor", "Términos de asamblea")},
        {"localidades", QT_TRANSLATE_NOOP("traductor", "Localidades")},
        {"operador", QT_TRANSLATE_NOOP("traductor", "Agregados por el operador")}};
    for (const auto& [k, v] : g) {
        const auto n = nombres.find(k);
        out << QVariantMap{{"grupo", q(k)},
                           {"nombre", n != nombres.end() ? QCoreApplication::translate("traductor", n->second) : q(k)},
                           {"activo", !apagados.count(k)},
                           {"cuantos", v.first}};
    }
    return out;
}

QString Traductor::archivoGlosarioTexto() const { return q(archivoGlosario()); }

QStringList Traductor::salidasDisponibles() const {
    QStringList out;
    for (const QVariant& v : flujos_.flujos())
        out << v.toMap().value("nombre").toString();
    out.removeDuplicates();
    return out;
}

bool Traductor::agregarUi(const QString& desde, const QString& a, const QString& nombre, const QString& de) {
    avisarError(q(agregar(desde.toStdString(), de.toStdString(), a.toStdString(), nombre.toStdString(), json::object(),
                     nullptr))); // "" = el idioma del evento
    return true;
}
void Traductor::ajustarUi(const QString& id, const QVariantMap& cambios) {
    avisarError(q(ajustar(id.toStdString(), dejson(cambios))));
}
void Traductor::quitarUi(const QString& id) { return avisarError(q(quitar(id.toStdString()))); }
void Traductor::bajarUi(const QString& de, const QString& a) {
    avisarError(q(bajar(de.toStdString(), a.toStdString()))); // "" = el idioma del evento
}

void Traductor::probarUi(const QString& texto, const QString& a, const QString& de) {
    QPointer<Traductor> yo(this);
    traducir(texto, de.toStdString(), a.toStdString(), [yo, a](json r) { // "" = el idioma del evento
        if (!yo) return;
        const bool ok = r.contains("texto");
        emit yo->probado(a,
                         ok ? q(r["texto"].get<std::string>()) + "  (" + QString::number(r.value("ms", 0)) +
                                  " ms)"
                            : q(r.value("error", std::string("falló"))),
                         ok);
    });
}

bool Traductor::glosarioAgregarUi(const QVariantMap& entrada) {
    return sinError(q(glosarioAgregar(dejson(entrada))));
}
void Traductor::glosarioQuitarUi(const QString& es) { return avisarError(q(glosarioQuitar(es.toStdString()))); }
void Traductor::glosarioGrupoUi(const QString& grupo, bool activo) {
    avisarError(q(glosarioGrupo(grupo.toStdString(), activo)));
}

} // namespace ba::app::agent

#include "moc_Traductor.cpp"
