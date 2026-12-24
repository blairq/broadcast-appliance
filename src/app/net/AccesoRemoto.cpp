// ============================================================================
// src/app/net/AccesoRemoto.cpp — ver AccesoRemoto.hpp
// ============================================================================

#include "evento/EventoWeb.hpp"

#include "net/AccesoRemoto.hpp"
#include "sala/Direcciones.hpp"

#include "emision/VentanillaMotor.hpp"
#include "net/AsyncHttp.hpp"
#include "plugins/Hijo.hpp"
#include "security/CredentialStore.hpp"
#include "ui/ConferenceClient.hpp"

#include <QCoreApplication>
#include <QDnsLookup>
#include <QProcessEnvironment>
#include <QHostAddress>
#include <QHostInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRegularExpression>

#include <algorithm>

namespace ba::app {

using json = nlohmann::json;

namespace {

constexpr const char* kToken = "pinggy-token";
constexpr const char* kApiKey = "pinggy-api-key";
constexpr const char* kTokenCloudflare = "cloudflare-token"; // lo lee el gateway (main.cpp)
constexpr const char* kSesionesActivas = "https://dashboard.pinggy.io/backend/api/v1/session/active";
// El mismo backend que usa el panel web de pinggy: con la API key (Bearer) contesta
// también el token del túnel, el subdominio y cortar sesiones (probado 2026-10-12).
constexpr const char* kApiPinggy = "https://dashboard.pinggy.io/backend/api/v1";

/// Un secreto pegado del panel: sin espacios alrededor; adentro, nada de blancos.
QString validarSecreto(const QString& crudo, QString& limpio) {
    limpio = crudo.trimmed();
    if (limpio.isEmpty()) return QCoreApplication::translate("acceso", "Está vacío.");
    if (limpio.contains(QRegularExpression("\\s")))
        return QCoreApplication::translate("acceso", "Tiene espacios o saltos de línea: copialo de nuevo, entero.");
    if (limpio.size() < 6)
        return QCoreApplication::translate("acceso", "Es demasiado corto: copialo entero del panel de pinggy.");
    if (limpio.size() > 1024) return QCoreApplication::translate("acceso", "Es demasiado largo: ¿se pegó otra cosa?");
    return {};
}

QString normalHost(QString h) {
    h = h.trimmed().toLower();
    h.remove(QRegularExpression("^[a-z]+://"));
    h = h.section('/', 0, 0);
    while (h.endsWith('.')) h.chop(1);
    return h;
}

/// Nada que se llame token, clave o secreto sale a la vista (la respuesta del panel
/// de pinggy podría traer el token del túnel).
void taparSecretos(json& j) {
    if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it) {
            std::string k = it.key();
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return std::tolower(c); });
            if (k.find("token") != std::string::npos || k.find("key") != std::string::npos ||
                k.find("secret") != std::string::npos || k.find("pass") != std::string::npos)
                it.value() = "(oculto)";
            else
                taparSecretos(it.value());
        }
    } else if (j.is_array()) {
        for (auto& e : j) taparSecretos(e);
    }
}

} // namespace

AccesoRemoto::AccesoRemoto(VentanillaMotor& ventanilla, ConferenceClient& cli, QObject* parent)
    : QObject(parent), ventanilla_(ventanilla), cli_(cli) {
    poll_.setInterval(5000);
    connect(&poll_, &QTimer::timeout, this, &AccesoRemoto::refrescar);
    estado_ = {{"disponible", false}, {"sala", false}, {"texto", tr("Sin consultar todavía.")}};
    // Se prendió o apagó un túnel (desde acá, Configuración o el MCP): la conexión cambió.
    ventanilla_.escuchar(this, [this](unsigned partes) {
        if ((partes & FotoMotor::Sala) == 0) return;
        emit estadoChanged();
        emit credencialesChanged();
        refrescar();
    });
}

QVariantMap AccesoRemoto::conexion() const {
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    if (g.pinggyActivo) {
        const QVariantMap p = estado_.value("pinggy").toMap();
        const QString url = p.value("urlPublica").toString();
        const QString est = p.value("estado").toString();
        const QString error = p.value("error").toString();
        const QString estado = !error.isEmpty() ? "error" : (!url.isEmpty() && est == "listo") ? "listo" : "conectando";
        // Sin un dominio elegido la dirección es otra cada vez; sin cuenta, además, dura una hora.
        const bool fija = direccionFija();
        const QString aviso = fija ? QString()
                              : tokenGuardado()
                                  ? tr("Esta dirección es provisoria: cambia cada vez que se conecta. No la imprimas ni la mandes con días de anticipación.")
                                  : tr("Esta dirección es provisoria: se corta a los 60 minutos y la siguiente es otra. No la imprimas ni la mandes con días de anticipación.");
        return {{"activo", true}, {"via", "pinggy"}, {"estado", estado}, {"url", url}, {"fija", fija}, {"provisorio", !fija}, {"aviso", aviso},
                {"texto", estado == "listo" ? tr("Por internet (pinggy): %1").arg(url)
                          : estado == "error" ? tr("Pinggy no conecta: %1").arg(error)
                                              : tr("Conectando por pinggy…")}};
    }
    if (g.tunel) {
        const QString host = QString::fromStdString(g.tunelHost);
        const QString url = host.isEmpty() ? QString() : "https://" + host;
        return {{"activo", true}, {"via", "cloudflare"}, {"estado", url.isEmpty() ? "conectando" : "listo"}, {"url", url},
                {"fija", true}, {"provisorio", false}, {"aviso", ""},
                {"texto", url.isEmpty() ? tr("Por internet (Cloudflare)") : tr("Por internet (Cloudflare): %1").arg(url)}};
    }
    return {{"activo", false}, {"via", ""}, {"estado", "apagado"}, {"url", ""}, {"fija", direccionFija()}, {"provisorio", false}, {"aviso", ""},
            {"texto", tr("Solo en la red local: nadie de afuera puede entrar")}};
}

bool AccesoRemoto::direccionFija() const {
    // Lo mismo que elige el botón de conectar: la primera de formasDeConectar().
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    if (g.pinggyActivo || (!g.tunel && tokenGuardado()))
        return tokenGuardado() && g.pinggyDominioTipo != "azar" && !g.pinggyHost.empty();
    if (!g.tunel && apiKeyGuardada()) return false; // la fija se arma al conectar
    return tokenCloudflareGuardado() && !g.tunelHost.empty();
}

QVariantList AccesoRemoto::formasDeConectar() const {
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    QVariantList out;
    if (tokenGuardado()) {
        const QString host = QString::fromStdString(g.pinggyHost);
        out << QVariantMap{{"id", "pinggy"}, {"nombre", "Pinggy"},
                           {"detalle", g.pinggyDominioTipo == "azar" || host.isEmpty() ? tr("con tu cuenta (dirección al azar)")
                                                                                       : tr("con tu cuenta: %1").arg(host)}};
    } else if (apiKeyGuardada()) {
        out << QVariantMap{{"id", "pinggy-cuenta"}, {"nombre", "Pinggy"},
                           {"detalle", tr("con tu API key: arma el túnel y la dirección fija de la cuenta")}};
    }
    if (tokenCloudflareGuardado()) {
        const QString host = QString::fromStdString(g.tunelHost);
        out << QVariantMap{{"id", "cloudflare"}, {"nombre", "Cloudflare"},
                           {"detalle", host.isEmpty() ? tr("con tu token") : tr("con tu token: %1").arg(host)}};
    }
    // Sin cuenta de pinggy: igual se puede, con una dirección al azar que dura 60 minutos.
    if (!tokenGuardado() && !apiKeyGuardada())
        out << QVariantMap{{"id", "pinggy-gratis"}, {"nombre", tr("Pinggy gratis")},
                           {"detalle", tr("sin cuenta: dirección al azar, se corta a los 60 minutos")}};
    return out;
}

bool AccesoRemoto::conectar(const QString& id) {
    if (!aplicarPinggy_) return sinError(tr("no disponible"));
    if (enVivo_ && enVivo_())
        return sinError(tr("Se está transmitiendo o grabando: el túnel no se toca hasta que termine (reinicia la conferencia)."));
    if (id == "pinggy-cuenta") {
        if (!apiKeyGuardada()) return sinError(tr("No hay API key de pinggy guardada (Configuración → Pinggy)."));
        if (ventanilla_.foto().sala.tunel)
            if (const QString e = aplicarPinggy_({{"gateway.tunnel", false}}); !e.isEmpty()) return sinError(e);
        configurarConApiKey(); // asíncrono: el resultado en `cuenta`
        avisarConectando();
        return true;
    }
    QVariantMap cambios;
    if (id == "pinggy") {
        if (!tokenGuardado()) return sinError(tr("No hay token de pinggy guardado (Configuración → Pinggy)."));
        cambios = {{"pinggy.activo", true}, {"gateway.tunnel", false}};
    } else if (id == "pinggy-gratis") {
        cambios = {{"pinggy.activo", true}, {"pinggy.dominioTipo", "azar"}, {"gateway.tunnel", false}};
    } else if (id == "cloudflare") {
        if (!tokenCloudflareGuardado()) return sinError(tr("No hay token de Cloudflare guardado (Configuración → Cloudflare)."));
        cambios = {{"gateway.tunnel", true}, {"pinggy.activo", false}};
    } else {
        return sinError(tr("No conozco esa forma de conectar: «%1».").arg(id));
    }
    if (const QString e = aplicarPinggy_(cambios); !e.isEmpty())
        avisarError(e);
    else
        avisarConectando();
    return true;
}

// Lo que se avisa al conectar y al desconectar (la vista no mira lo que devuelven: en el
// tablero web no vuelve nada). Los textos eran de la tarjeta Invitados: con su contexto
// conservan la traducción.
void AccesoRemoto::avisarConectando() {
    emit notify(QCoreApplication::translate("GuestsContent", "Conectando la conferencia a internet… (la conferencia se "
                                                             "reinicia: los invitados se reconectan solos)"),
                "info");
}

void AccesoRemoto::avisarDesconectado() {
    emit notify(QCoreApplication::translate("GuestsContent", "La conferencia vuelve a ser solo de la red local (se reinicia)"),
                "info");
}

bool AccesoRemoto::desconectar() {
    if (!aplicarPinggy_) return sinError(tr("no disponible"));
    if (enVivo_ && enVivo_())
        return sinError(tr("Se está transmitiendo o grabando: el túnel no se toca hasta que termine (reinicia la conferencia)."));
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    if (!g.pinggyActivo && !g.tunel) {
        avisarDesconectado();
        return true;
    }
    if (const QString e = aplicarPinggy_({{"pinggy.activo", false}, {"gateway.tunnel", false}}); !e.isEmpty())
        avisarError(e);
    else
        avisarDesconectado();
    return true;
}

bool AccesoRemoto::tokenGuardado() const { return ba::security::CredentialStore::bundle().exists(kToken); }
bool AccesoRemoto::apiKeyGuardada() const { return ba::security::CredentialStore::bundle().exists(kApiKey); }
bool AccesoRemoto::clavesIguales() const {
    std::string t, k;
    const auto almacen = ba::security::CredentialStore::bundle();
    return almacen.read(kToken, t) && almacen.read(kApiKey, k) && !t.empty() && t == k;
}

void AccesoRemoto::alCambiarSiguiendo() {
    if (siguiendo()) {
        refrescar();
        poll_.start();
    } else {
        poll_.stop();
    }
    emit siguiendoChanged();
}

void AccesoRemoto::pedirEstado(std::function<void(bool, const QVariantMap&)> done) {
    if (!cli_.online()) return done(false, {});
    // getRaw: un 404 (gateway viejo) no es un error para avisarle al operador.
    QPointer<AccesoRemoto> self(this);
    cli_.getRaw(ruta_, [self, done](bool ok, const QByteArray& body) {
        if (!self) return;
        if (ok) return done(true, QJsonDocument::fromJson(body).object().toVariantMap());
        // Por si la ruta quedó con la versión en el camino, como las demás de la API.
        const QString otra = self->ruta_ == "/api/remoto" ? "/api/v1/remoto" : "/api/remoto";
        self->cli_.getRaw(otra, [self, done, otra](bool ok2, const QByteArray& body2) {
            if (!self) return;
            if (ok2) self->ruta_ = otra;
            done(ok2, ok2 ? QJsonDocument::fromJson(body2).object().toVariantMap() : QVariantMap{});
        });
    });
}

void AccesoRemoto::refrescar() {
    QPointer<AccesoRemoto> self(this);
    pedirEstado([self](bool ok, const QVariantMap& r) {
        if (self) self->aplicarEstado(ok, r);
    });
}

void AccesoRemoto::aplicarEstado(bool ok, const QVariantMap& r) {
    QVariantMap m;
    m["sala"] = cli_.online();
    m["disponible"] = ok;
    if (!cli_.online())
        m["texto"] = tr("La conferencia no está andando: el estado del túnel se ve cuando arranca.");
    else if (!ok)
        m["texto"] = tr("La conferencia no informa el estado del túnel (el gateway es de una versión anterior).");
    const QVariantMap p = r.value("pinggy").toMap();
    m["pinggy"] = p;

    const QVariantList enl = enlacesDeAfuera();
    const bool cambio = m != estado_ || enl != enlaces_;
    estado_ = m;
    enlaces_ = enl;
    if (cambio) emit estadoChanged();
}

QString AccesoRemoto::guardarToken(const QString& token) {
    QString limpio;
    if (const QString e = validarSecreto(token, limpio); !e.isEmpty()) return e;
    if (!ba::security::CredentialStore::bundle().write(kToken, limpio.toStdString()))
        return tr("No se pudo guardar en Credenciales/ (¿el disco está lleno o es de solo lectura?).");
    emit credencialesChanged();
    return {};
}

QVariantMap AccesoRemoto::guardarTokenTunel(const QString& token, bool hayCambiosSinAplicar) {
    if (const QString e = guardarToken(token); !e.isEmpty())
        return {{"error", e}, {"reiniciarAhora", false}};
    // Lo que rige es lo guardado (la foto del motor), no lo que está a medio editar.
    const bool reiniciar = cli_.online() && ventanilla_.foto().sala.pinggyActivo && !hayCambiosSinAplicar;
    return {{"error", QString()}, {"reiniciarAhora", reiniciar}};
}

QString AccesoRemoto::borrarToken() {
    if (!ba::security::CredentialStore::bundle().remove(kToken) && tokenGuardado())
        return tr("No se pudo borrar de Credenciales/.");
    emit credencialesChanged();
    return {};
}

bool AccesoRemoto::tokenCloudflareGuardado() const {
    return ba::security::CredentialStore::bundle().exists(kTokenCloudflare);
}

QString AccesoRemoto::guardarTokenCloudflare(const QString& token) {
    QString limpio;
    if (const QString e = validarSecreto(token, limpio); !e.isEmpty()) return e;
    if (!ba::security::CredentialStore::bundle().write(kTokenCloudflare, limpio.toStdString()))
        return tr("No se pudo guardar en Credenciales/ (¿el disco está lleno o es de solo lectura?).");
    emit credencialesChanged();
    return {};
}

QString AccesoRemoto::borrarTokenCloudflare() {
    if (!ba::security::CredentialStore::bundle().remove(kTokenCloudflare) && tokenCloudflareGuardado())
        return tr("No se pudo borrar de Credenciales/.");
    emit credencialesChanged();
    return {};
}

bool AccesoRemoto::guardarApiKey(const QString& clave) {
    QString limpio;
    if (const QString e = validarSecreto(clave, limpio); !e.isEmpty()) return sinError(e);
    if (!ba::security::CredentialStore::bundle().write(kApiKey, limpio.toStdString()))
        return sinError(tr("No se pudo guardar en Credenciales/."));
    emit credencialesChanged();
    return true;
}

QString AccesoRemoto::borrarApiKey() {
    if (!ba::security::CredentialStore::bundle().remove(kApiKey) && apiKeyGuardada())
        return tr("No se pudo borrar de Credenciales/.");
    panel_ = {};
    emit panelChanged();
    emit credencialesChanged();
    return {};
}

InstruccionesDns::InstruccionesDns(QObject* parent) : QObject(parent) { armar(); }

void InstruccionesDns::setHost(const QString& h) {
    if (h == host_) return;
    host_ = h;
    armar();
}

void InstruccionesDns::setDestino(const QString& d) {
    if (d == destino_) return;
    destino_ = d;
    armar();
}

void InstruccionesDns::armar() {
    texto_ = AccesoRemoto::instruccionesDns(host_, destino_);
    emit cambio();
}

QString AccesoRemoto::instruccionesDns(const QString& hostCrudo, const QString& destinoCrudo) {
    const QString host = normalHost(hostCrudo);
    const QString destino = normalHost(destinoCrudo);
    const QString h = host.isEmpty() ? "sala.miorganismo.gob.ar" : host;
    const QString d = destino.isEmpty() ? tr("<el destino que muestra el panel de pinggy>") : destino;
    const QString primero = h.section('.', 0, 0);
    const QString zona = h.section('.', 1);
    QStringList t;
    const QString z = zona.isEmpty() ? h : zona;
    t << tr("Para que %1 lleve a la conferencia por pinggy:").arg(h)
      << ""
      << tr("1) En el DNS de %1 (lo hace quien administra el dominio), crear este registro:").arg(z)
      << tr("     Tipo:     CNAME")
      << tr("     Nombre:   %1   (si el panel pide solo la parte de adelante: %2)").arg(h, primero)
      << tr("     Destino:  %1.").arg(d)
      << tr("     TTL:      300 (5 minutos)")
      << tr("   Si el DNS está en Cloudflare: con la nube GRIS («solo DNS», sin proxy). Con la nube naranja no anda.")
      << ""
      << tr("2) En el panel de pinggy (dashboard.pinggy.io, cuenta Pro):")
      << tr("   a. Domains → agregar el dominio %1.").arg(h)
      << tr("   b. Asignarlo al token de túnel que usa este equipo.")
      << tr("   c. Con el túnel APAGADO (en este equipo: Configuración → Pinggy → «Túnel de pinggy» apagado),")
      << tr("      validar el dominio y emitir el certificado.")
      << tr("   d. Recién después prender el túnel.")
      << tr("   Guía de pinggy: %1").arg("https://pinggy.io/docs/custom_domain/")
      << ""
      << tr("3) Opcional, para más adelante (todavía no se usa): un nombre por servicio")
      << tr("   (sesion.%1, botonera.%1…) con un comodín:").arg(h)
      << "     CNAME   *." + h + "   →   " + d + "."
      << ""
      << tr("4) El dominio raíz (%1, sin «%2.» adelante) no se puede apuntar con CNAME.").arg(z, primero)
      << tr("   Para eso pinggy usa «relays» (registros TXT más A/AAAA de la región): %1")
             .arg("https://pinggy.io/docs/relays/")
      << tr("   Ojo: por un relay no pasa UDP (el video de los invitados iría solo por TCP).");
    return t.join('\n');
}

void AccesoRemoto::verificarDns(const QString& hostCrudo, const QString& destinoCrudo) {
    const QString host = normalHost(hostCrudo);
    const QString destino = normalHost(destinoCrudo);
    if (host.isEmpty() || !host.contains('.')) {
        dns_ = {{"estado", "error"}, {"texto", tr("Falta el dominio (p. ej. sala.miorganismo.gob.ar).")}};
        emit dnsChanged();
        return;
    }
    dns_ = {{"estado", "verificando"}, {"texto", tr("Consultando el DNS de %1…").arg(host)}};
    emit dnsChanged();
    // QDnsLookup es asincrónico (no cuelga la interfaz) y no usa programas del sistema.
    auto* q = new QDnsLookup(QDnsLookup::CNAME, host, this);
    QPointer<AccesoRemoto> self(this);
    connect(q, &QDnsLookup::finished, this, [self, q, host, destino]() {
        q->deleteLater();
        if (!self) return;
        QString cname;
        for (const QDnsDomainNameRecord& r : q->canonicalNameRecords()) {
            cname = normalHost(r.value());
            if (!cname.isEmpty()) break;
        }
        const bool fallo = q->error() != QDnsLookup::NoError && q->error() != QDnsLookup::NotFoundError;
        const QString errDns = q->errorString();
        // Y a qué direcciones llega, para decir algo útil aunque no haya CNAME.
        QHostInfo::lookupHost(host, self.data(), [self, host, destino, cname, fallo, errDns](const QHostInfo& hi) {
            if (!self) return;
            QStringList ips;
            for (const QHostAddress& a : hi.addresses()) ips << a.toString();
            const QString llega = ips.isEmpty() ? tr("no resuelve a ninguna dirección")
                                                : tr("resuelve a %1").arg(ips.mid(0, 4).join(", "));
            QString estado, texto;
            if (!cname.isEmpty() && !destino.isEmpty() && cname == destino) {
                estado = "ok";
                texto = tr("Bien: %1 apunta a %2 (%3). Si recién se cargó en pinggy, falta validar el dominio y "
                           "emitir el certificado con el túnel apagado.")
                            .arg(host, cname, llega);
            } else if (!cname.isEmpty()) {
                estado = "mal";
                texto = destino.isEmpty()
                            ? tr("%1 apunta a %2. Cargá el «Destino del CNAME» para comparar.").arg(host, cname)
                            : tr("%1 apunta a %2, pero tendría que apuntar a %3. Hay que corregir el registro CNAME.")
                                  .arg(host, cname, destino);
            } else if (fallo) {
                estado = "error";
                texto = tr("No se pudo consultar el DNS (%1). ¿Hay internet en este equipo?").arg(errDns);
            } else {
                estado = "mal";
                texto = tr("%1 no tiene un registro CNAME (%2). Falta crear el registro, o todavía no se propagó "
                           "(con TTL 300, unos minutos).")
                            .arg(host, llega);
                if (!ips.isEmpty())
                    texto += " " + tr("Si el DNS está en Cloudflare con la nube naranja, pasala a gris: así se ve "
                                      "como direcciones de Cloudflare y no como CNAME.");
            }
            self->dns_ = {{"estado", estado}, {"texto", texto}};
            emit self->dnsChanged();
        });
    });
    q->lookup();
}

void AccesoRemoto::verEnPinggy() {
    std::string clave;
    if (!ba::security::CredentialStore::bundle().read(kApiKey, clave) || clave.empty()) {
        panel_ = {{"estado", "error"}, {"texto", tr("Falta la API key de pinggy (guardala acá arriba).")}};
        emit panelChanged();
        return;
    }
    panel_ = {{"estado", "consultando"}, {"texto", tr("Consultando el panel de pinggy…")}};
    emit panelChanged();
    net::HttpRequest req;
    req.url = kSesionesActivas;
    req.headers = {{"Authorization", "Bearer " + clave}, {"Accept", "application/json"}};
    req.timeoutMs = 15000;
    QPointer<AccesoRemoto> self(this);
    net::asyncRequest(this, std::move(req), [self](const net::HttpResponse& res) {
        if (!self) return;
        QString estado = "ok", texto;
        if (res.status == 0) {
            estado = "error";
            texto = tr("No se pudo llegar a pinggy: %1").arg(QString::fromStdString(res.error));
        } else if (res.status == 401 || res.status == 403) {
            estado = "error";
            texto = tr("Pinggy no aceptó la API key (¿es la del plan Pro? ¿la copiaste entera?).");
        } else if (res.status < 200 || res.status >= 300) {
            estado = "error";
            texto = tr("Pinggy contestó %1.").arg(res.status);
        } else {
            json j = json::parse(res.body, nullptr, false);
            if (j.is_discarded()) {
                texto = tr("Pinggy contestó algo que no es JSON.");
            } else {
                taparSecretos(j);
                const bool vacio = (j.is_array() && j.empty()) || (j.is_object() && j.empty());
                texto = vacio ? tr("Pinggy no tiene ningún túnel activo con esta cuenta.")
                              : QString::fromStdString(j.dump(2, ' ', false, json::error_handler_t::replace)).left(4000);
            }
        }
        self->panel_ = {{"estado", estado}, {"texto", texto}};
        emit self->panelChanged();
    });
}

QVariantMap AccesoRemoto::configuracion() const {
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    return {{"activo", g.pinggyActivo},
            {"region", QString::fromStdString(g.pinggyRegion)},
            {"dominioTipo", QString::fromStdString(g.pinggyDominioTipo)},
            {"host", QString::fromStdString(g.pinggyHost)},
            {"cnameDestino", QString::fromStdString(g.pinggyCnameDestino)},
            {"turn", g.pinggyTurn},
            {"turnUdp", g.pinggyTurnUdp},
            {"listaBlanca", QString::fromStdString(g.pinggyListaBlanca)}};
}

void AccesoRemoto::consultar(std::function<void(json)> done) {
    QPointer<AccesoRemoto> self(this);
    pedirEstado([self, done](bool ok, const QVariantMap& r) {
        if (!self) return done(json{{"error", tr("no disponible").toStdString()}});
        self->aplicarEstado(ok, r);
        const auto aJson = [](const QVariant& v) {
            return json::parse(QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact).toStdString(), nullptr,
                               false);
        };
        json out = aJson(self->estado_);
        if (out.is_discarded() || !out.is_object()) out = json::object();
        json enl = aJson(self->enlaces_);
        out["enlaces"] = enl.is_discarded() ? json::array() : enl;
        json cfg = aJson(self->configuracion());
        out["configuracion"] = cfg.is_discarded() ? json::object() : cfg;
        // Solo si está o falta: el token nunca pasa por el asistente.
        out["token_tunel"] = self->tokenGuardado() ? "guardado" : "falta";
        out["api_key"] = self->apiKeyGuardada() ? "guardada" : "falta";
        if (self->ventanilla_.foto().sala.pinggyDominioTipo == "propio")
            out["instrucciones_dns"] = self->instruccionesDns(QString::fromStdString(self->ventanilla_.foto().sala.pinggyHost),
                                                              QString::fromStdString(self->ventanilla_.foto().sala.pinggyCnameDestino))
                                           .toStdString();
        done(out);
    });
}

} // namespace ba::app

// --- Probar una dirección -------------------------------------------------------------------

namespace ba::app {

void AccesoRemoto::ponerPrueba(const QString& estado, const QString& texto) {
    prueba_ = {{"estado", estado}, {"texto", texto}};
    emit pruebaChanged();
}

void AccesoRemoto::probarDireccion(const QString& tipo, const QString& hostCrudo) {
    QString host = hostCrudo.trimmed().toLower();
    host.remove(QRegularExpression("^https?://"));
    host = host.section('/', 0, 0);
    while (host.endsWith('.')) host.chop(1);
    if (tipo == "azar")
        return ponerPrueba("ok", tr("Al azar no hay nada que probar: la da pinggy cada vez que arranca el túnel."));
    if (host.isEmpty()) return ponerPrueba("error", tr("Escribí primero el subdominio o el dominio."));
    if (!tokenGuardado())
        return ponerPrueba("error", tr("Falta el token de túnel: sin él pinggy no puede dar una dirección fija."));
    // El túnel de este equipo usa el mismo token: pinggy deja uno por token.
    const QVariantMap p = estado_.value("pinggy").toMap();
    const QString est = p.value("estado").toString();
    if (est == "listo" || est == "conectando" || est == "reconectando") {
        if (est == "listo" && p.value("urlPublica").toString().contains(host))
            return ponerPrueba("ok", tr("Ya anda: el túnel de este equipo está saliendo por %1.").arg(host));
        return ponerPrueba("error", tr("El túnel de este equipo está prendido y pinggy deja un solo túnel por token: "
                                       "apagalo (y aplicá) para probar otra dirección."));
    }
    ponerPrueba("probando", tr("Probando %1 en pinggy…").arg(host));
    // Con la API key: ¿ya la usa un túnel activo de la cuenta (otro equipo)?
    std::string clave;
    if (!ba::security::CredentialStore::bundle().read(kApiKey, clave) || clave.empty()) return probarConTunel(host);
    net::HttpRequest req;
    req.url = kSesionesActivas;
    req.headers = {{"Authorization", "Bearer " + clave}, {"Accept", "application/json"}};
    req.timeoutMs = 15000;
    QPointer<AccesoRemoto> self(this);
    net::asyncRequest(this, std::move(req), [self, host](const net::HttpResponse& res) {
        if (!self) return;
        if (res.status >= 200 && res.status < 300 && QString::fromStdString(res.body).toLower().contains(host))
            return self->ponerPrueba("mal", tr("Esa dirección la está usando ahora un túnel de tu cuenta (¿otro "
                                               "equipo con el mismo token?). Apagalo allá o usá otra."));
        self->probarConTunel(host);
    });
}

void AccesoRemoto::probarConTunel(const QString& host) {
    std::string token;
    ba::security::CredentialStore::bundle().read(kToken, token);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("BA_PINGGY_TOKEN", QString::fromStdString(token).trimmed());
#ifdef _WIN32
    const QString exe = QCoreApplication::applicationDirPath() + "/ba-pinggy.exe";
#else
    const QString exe = QCoreApplication::applicationDirPath() + "/ba-pinggy";
#endif
    const FotoMotor::SalaYEvento& g = ventanilla_.foto().sala;
    // Hacia el puerto del túnel (nadie lo atiende si el túnel está apagado: no importa,
    // solo se mira qué dirección da pinggy).
    const QStringList args{"--forward", QString("http=127.0.0.1:%1").arg(g.pinggyPuertoTunel > 0 ? g.pinggyPuertoTunel : 8786),
                           "--host", host, "--region", QString::fromStdString(g.pinggyRegion.empty() ? "auto" : g.pinggyRegion),
                           "--haproxy", "no", "--probar"};
    QPointer<AccesoRemoto> self(this);
    plugins::Hijo::correr(this, exe, args, env, 30000, [self, host](int codigo, QByteArray out, QByteArray) {
        if (!self) return;
        QStringList urls;
        QString error;
        for (const QByteArray& l : out.split('\n')) {
            const json j = json::parse(l.toStdString(), nullptr, false);
            if (!j.is_object()) continue;
            const std::string ev = j.value("ev", std::string());
            if (ev == "listo" || ev == "reconectado")
                for (const auto& u : j.value("urls", json::array()))
                    if (u.is_string()) urls << QString::fromStdString(u.get<std::string>());
            if (ev == "error") error = QString::fromStdString(j.value("error", std::string()));
        }
        const QString err = error.toLower();
        if (!urls.isEmpty()) {
            for (const QString& u : urls)
                if (u.toLower().contains(host))
                    return self->ponerPrueba(
                        "ok", tr("Pinggy dio %1: está asignada a tu token y libre. Prendé el túnel y aplicá.").arg(host));
            return self->ponerPrueba("mal", tr("Pinggy NO dio %1 (dio otra al azar: %2): no está asignada a tu token. "
                                               "En dashboard.pinggy.io → Domains, cargala y asignala a este token.")
                                                .arg(host, urls.first()));
        }
        if (err.contains("already") || err.contains("in use") || err.contains("bound") || err.contains("en uso"))
            return self->ponerPrueba(
                "mal", tr("Esa dirección está en uso por otro túnel (¿otro equipo con el mismo token?): %1").arg(error));
        if (err.contains("token"))
            return self->ponerPrueba("error", tr("Pinggy no aceptó el token guardado: %1").arg(error));
        if (codigo == -1 && error.isEmpty())
            return self->ponerPrueba("error", tr("No arrancó la prueba (¿falta ba-pinggy en el programa?) o pinggy "
                                                 "no contestó en 30 s."));
        self->ponerPrueba("error", error.isEmpty() ? tr("Pinggy no contestó como se esperaba.") : error);
    });
}

// --- Todo con la API key ----------------------------------------------------------------

namespace {
/// El primer mensaje de error que manda pinggy ({"errors": ["…"]} o {"error": "…"}).
QString errorDePinggy(const net::HttpResponse& res) {
    const json j = json::parse(res.body, nullptr, false);
    if (j.is_object()) {
        if (j.contains("errors") && j["errors"].is_array() && !j["errors"].empty() && j["errors"][0].is_string())
            return QString::fromStdString(j["errors"][0].get<std::string>());
        if (j.contains("error") && j["error"].is_string()) return QString::fromStdString(j["error"].get<std::string>());
    }
    if (res.status == 401 || res.status == 403) return QCoreApplication::translate("acceso", "pinggy no aceptó la API key");
    if (res.status == 0)
        return QCoreApplication::translate("acceso", "no se pudo llegar a pinggy: %1").arg(QString::fromStdString(res.error));
    return QCoreApplication::translate("acceso", "pinggy contestó %1").arg(res.status);
}

net::HttpRequest pedidoPinggy(const std::string& clave, const std::string& ruta, const json* cuerpo = nullptr) {
    net::HttpRequest req;
    req.url = std::string(kApiPinggy) + ruta;
    req.headers = {{"Authorization", "Bearer " + clave}, {"Accept", "application/json"}};
    if (cuerpo) {
        req.method = "POST";
        req.headers.emplace_back("Content-Type", "application/json");
        req.body = cuerpo->dump();
    }
    req.timeoutMs = 20000;
    return req;
}
} // namespace

void AccesoRemoto::ponerCuenta(const QString& estado, const QString& texto, const QVariantMap& extra) {
    QVariantMap m = extra;
    m["estado"] = estado;
    m["texto"] = texto;
    cuenta_ = m;
    emit cuentaChanged();
}

void AccesoRemoto::configurarConApiKey(const QString& pedido) {
    std::string clave;
    if (!ba::security::CredentialStore::bundle().read(kApiKey, clave) || clave.empty())
        return ponerCuenta("error", tr("Falta la API key: pegala en «API key» y guardala."));
    // Solo el nombre: «SalaConcejo.a.pinggy.link» → «salaconcejo». Pinggy acepta solo minúsculas y
    // números: lo que traiga otra cosa se limpia igual que el del evento (evento::subdominioDe).
    QString pedidoLimpio = pedido.trimmed();
    pedidoLimpio.remove(QRegularExpression("^https?://", QRegularExpression::CaseInsensitiveOption));
    const QString sub = QString::fromStdString(evento::subdominioDe(pedidoLimpio.section('.', 0, 0).toStdString()));
    if (sub.isEmpty() && !pedidoLimpio.isEmpty())
        return ponerCuenta("error", tr("El subdominio va solo con letras minúsculas y números (sin guiones, espacios "
                                       "ni acentos), p. ej. salaconcejo."));
    ponerCuenta("trabajando", tr("Pidiendo los datos a tu cuenta de pinggy…"));
    if (sub.isEmpty()) return seguirConToken(clave, {});
    QPointer<AccesoRemoto> self(this);
    net::asyncRequest(this, pedidoPinggy(clave, "/subdomain/list"), [self, clave, sub](const net::HttpResponse& res) {
        if (!self) return;
        const json l = json::parse(res.body, nullptr, false);
        if (res.status < 200 || res.status >= 300 || !l.is_array() || l.empty() || !l[0].is_object())
            return self->ponerCuenta("error", tr("No pude leer los subdominios de la cuenta: %1.").arg(errorDePinggy(res)));
        const json& s0 = l[0];
        const std::string actual = s0.value("subdomain", std::string());
        if (QString::fromStdString(actual).section('.', 0, 0) == sub) return self->seguirConToken(clave, sub); // ya es ese
        const json cuerpo{{"subdomain_id", s0.value("subdomain_id", 0)}, {"subdomain_substring", sub.toStdString()}};
        self->ponerCuenta("trabajando", tr("Pidiendo «%1» en pinggy…").arg(sub));
        net::asyncRequest(self, pedidoPinggy(clave, "/subdomain/update", &cuerpo), [self, clave, sub](const net::HttpResponse& r) {
            if (!self) return;
            if (r.status < 200 || r.status >= 300)
                return self->ponerCuenta("error", tr("Pinggy no dio «%1»: %2. Probá con otro nombre (o dejalo vacío "
                                                     "para usar el que ya tenés).")
                                                      .arg(sub, errorDePinggy(r)));
            self->seguirConToken(clave, sub);
        });
    });
}

void AccesoRemoto::seguirConToken(const std::string& clave, const QString& sub) {
    QPointer<AccesoRemoto> self(this);
    net::asyncRequest(this, pedidoPinggy(clave, "/token/active"), [self, sub](const net::HttpResponse& res) {
        if (!self) return;
        const json l = json::parse(res.body, nullptr, false);
        if (res.status < 200 || res.status >= 300 || !l.is_array())
            return self->ponerCuenta("error", tr("No pude pedir el token: %1.").arg(errorDePinggy(res)));
        const json* tok = nullptr;
        for (const auto& t : l)
            if (t.is_object() && t.value("enabled", true) && !t.value("token", std::string()).empty()) { tok = &t; break; }
        if (!tok) return self->ponerCuenta("error", tr("Tu cuenta de pinggy no tiene ningún token activo (¿el plan Pro está "
                                                         "vencido?)."));
        // El token: directo a la bóveda; no pasa por la interfaz ni por el registro.
        if (!ba::security::CredentialStore::bundle().write(kToken, tok->value("token", std::string())))
            return self->ponerCuenta("error", tr("No se pudo guardar el token en Credenciales/."));
        emit self->credencialesChanged();
        // Su dirección: la preferencia del token (subdominio o dominio propio) y el puerto TCP fijo.
        std::string host, propio;
        int puerto = 0;
        if (tok->contains("preferences") && (*tok)["preferences"].is_array() && !(*tok)["preferences"].empty()) {
            const json& p = (*tok)["preferences"][0];
            host = p.value("subdomain", std::string());
            if (p.contains("customdomain") && p["customdomain"].is_string()) propio = p["customdomain"].get<std::string>();
            if (p.contains("tcp_persistent_port") && p["tcp_persistent_port"].is_number_integer()) puerto = p["tcp_persistent_port"].get<int>();
        }
        if (!sub.isEmpty() && QString::fromStdString(host).section('.', 0, 0) != sub && propio.empty())
            host = (sub + ".a.pinggy.link").toStdString(); // recién cambiado: la lista puede tardar
        QVariantMap cambios{{"pinggy.activo", true}};
        if (!propio.empty()) { cambios["pinggy.dominioTipo"] = "propio"; cambios["pinggy.host"] = QString::fromStdString(propio); }
        else if (!host.empty()) { cambios["pinggy.dominioTipo"] = "pinggy"; cambios["pinggy.host"] = QString::fromStdString(host); }
        if (puerto > 0) cambios["pinggy.turnTcpPuerto"] = puerto;
        const QString dir = QString::fromStdString(propio.empty() ? host : propio);
        const QVariantMap extra{{"host", dir}, {"puerto_tcp", puerto}};
        if (!self->aplicarPinggy_)
            return self->ponerCuenta("ok", tr("Token guardado. Dirección: %1. Prendé el túnel y aplicá.").arg(dir), extra);
        const QString e = self->aplicarPinggy_(cambios);
        if (!e.isEmpty())
            return self->ponerCuenta("error", tr("Token guardado, pero no se pudo prender el túnel: %1").arg(e), extra);
        self->ponerCuenta("ok",
                          puerto > 0 ? tr("Listo: el túnel sale con tu plan Pro por https://%1 (video de los de afuera "
                                          "por el puerto %2). La conferencia se reinicia sola con eso.")
                                           .arg(dir)
                                           .arg(puerto)
                                     : tr("Listo: el túnel sale con tu plan Pro por https://%1. La conferencia se "
                                          "reinicia sola con eso.")
                                           .arg(dir),
                          extra);
    });
}

void AccesoRemoto::cortarTunelesDeLaCuenta() {
    std::string clave;
    if (!ba::security::CredentialStore::bundle().read(kApiKey, clave) || clave.empty())
        return ponerCuenta("error", tr("Falta la API key."));
    ponerCuenta("trabajando", tr("Cortando los túneles activos de la cuenta…"));
    QPointer<AccesoRemoto> self(this);
    net::asyncRequest(this, pedidoPinggy(clave, "/session/active"), [self, clave](const net::HttpResponse& res) {
        if (!self) return;
        const json l = json::parse(res.body, nullptr, false);
        if (res.status < 200 || res.status >= 300 || !l.is_array())
            return self->ponerCuenta("error", tr("No pude ver los túneles activos: %1.").arg(errorDePinggy(res)));
        if (l.empty()) return self->ponerCuenta("ok", tr("La cuenta no tenía ningún túnel activo."));
        int n = 0;
        for (const auto& s : l) {
            if (!s.is_object() || !s.contains("id")) continue;
            const json cuerpo{{"session-id", s["id"]}};
            ++n;
            net::asyncRequest(self, pedidoPinggy(clave, "/session/kill", &cuerpo), [](const net::HttpResponse&) {});
        }
        self->ponerCuenta("ok", tr("Pedí cortar %n túnel de la cuenta (el de este equipo vuelve a conectarse solo si "
                                   "está prendido).",
                                   "", n));
    });
}

void AccesoRemoto::setDirecciones(const sala::Direcciones* d) {
    dir_ = d;
    if (d == nullptr) return;
    connect(d, &sala::Direcciones::cambio, this, [this]() {
        const QVariantList enl = enlacesDeAfuera();
        if (enl == enlaces_) return;
        enlaces_ = enl;
        emit estadoChanged();
    });
}

QVariantList AccesoRemoto::enlacesDeAfuera() const {
    // Los de afuera los decide la sala (sala/Direcciones): solo los servicios que se
    // atienden por el túnel (la botonera nunca) y solo con el túnel listo de verdad.
    QVariantList enl;
    if (dir_ == nullptr) return enl;
    const QString sala = QString::fromStdString(ventanilla_.foto().sala.sala);
    for (const auto& s : dir_->catalogo().value("servicios", nlohmann::json::array())) {
        const nlohmann::json& u = s["remoto"];
        if (!u.is_string()) continue;
        QString url = QString::fromStdString(u.get<std::string>());
        if (s.value("id", std::string()) == "invitados") url += "#room=" + sala;
        enl << QVariantMap{{"nombre", QString::fromStdString(s.value("nombre", std::string()))}, {"url", url}};
    }
    return enl;
}

} // namespace ba::app
