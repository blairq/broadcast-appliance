// ============================================================================
// src/app/net/AccesoRemoto.hpp — El túnel de pinggy visto desde la interfaz
//
// Capa de SERVICIO para Configuración → Acceso remoto (y la herramienta MCP
// acceso_remoto_estado). Ver docs/planes/PINGGY.md.
//   - Estado: GET /api/remoto de la API de control de la sala (B), cada 5 s
//     mientras alguna vista lo usa (`usar`, cuenta por vista), o a pedido. Un gateway viejo sin esa
//     ruta (404) se muestra como «la sala no informa», sin avisos de error.
//   - Token de túnel: SOLO en Credenciales/ cifrado («pinggy-token»). Se guarda
//     o se borra; nunca se devuelve, ni se escribe en JSON ni en el registro.
//     La vista solo sabe si está guardado o falta. El asistente no lo toca.
//   - API key de pinggy (monitoreo, plan Pro): igual, «pinggy-api-key». Con
//     ella, «Ver en pinggy» consulta /session/active del panel de pinggy.
//   - DNS de un dominio propio: las instrucciones para el que administra el DNS
//     (texto copiable) y una verificación del CNAME (QDnsLookup, sin
//     herramientas del sistema).
//   - Lo guardado (gateway.json: pinggy, Cloudflare, la sala) es del dueño del motor: se
//     lee de su foto (FotoMotor::sala, F3-03) y cuando cambia, avisa.
// ============================================================================
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include "comun/UsoPorVistas.hpp"

#include <functional>
#include "ui/CapturaError.hpp"

namespace ba::app {

class ConferenceClient;
class VentanillaMotor;
namespace sala {
class Direcciones;
}

class AccesoRemoto : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    /// Para las acciones que dicen si se hicieron: el error a quien mira y true si no hubo.
    bool sinError(const QString& e) {
        avisarError(e);
        return e.isEmpty();
    }
    bool sinError(const std::string& e) { return sinError(QString::fromStdString(e)); }
    void avisarConectando();
    void avisarDesconectado();
    /// {disponible, sala, pinggy:{activo, estado, urls, urlPublica, error, turn:{...}}, texto}
    Q_PROPERTY(QVariantMap estado READ estado NOTIFY estadoChanged)
    /// [{nombre, url}]: la dirección de cada página (invitados, sesión remota, público…)
    Q_PROPERTY(QVariantList enlaces READ enlaces NOTIFY estadoChanged)
    Q_PROPERTY(bool tokenGuardado READ tokenGuardado NOTIFY credencialesChanged)
    Q_PROPERTY(bool apiKeyGuardada READ apiKeyGuardada NOTIFY credencialesChanged)
    /// El token de túnel y la API key son la MISMA clave: casi seguro se pegó la API
    /// key donde va el token (y así el túnel no abre).
    Q_PROPERTY(bool clavesIguales READ clavesIguales NOTIFY credencialesChanged)
    /// El token del túnel de Cloudflare (Configuración → Cloudflare), cifrado en Credenciales/.
    Q_PROPERTY(bool tokenCloudflareGuardado READ tokenCloudflareGuardado NOTIFY credencialesChanged)
    /// Mientras sea true, consulta el estado cada 5 s: alguna vista lo usa (usar).
    Q_PROPERTY(bool siguiendo READ siguiendo NOTIFY siguiendoChanged)
    /// {estado: ""|"verificando"|"ok"|"mal"|"error", texto}
    Q_PROPERTY(QVariantMap dns READ dns NOTIFY dnsChanged)
    /// {estado: ""|"consultando"|"ok"|"error", texto}
    Q_PROPERTY(QVariantMap panel READ panel NOTIFY panelChanged)
    /// «Probar dirección»: {estado: probando|ok|mal|error, texto}.
    Q_PROPERTY(QVariantMap prueba READ prueba NOTIFY pruebaChanged)
    /// «Configurar todo con la API key»: {estado: ""|trabajando|ok|error, texto, host, puerto_tcp, subdominio}
    Q_PROPERTY(QVariantMap cuenta READ cuenta NOTIFY cuentaChanged)
    /// Cómo está saliendo la sala a internet ahora: {activo, via ("pinggy"|"cloudflare"|""),
    /// estado ("listo"|"conectando"|"error"|"apagado"), url (la pública), texto (para mostrar),
    /// provisorio (la dirección anda pero no dura: no sirve para mandarla antes ni imprimirla),
    /// aviso (por qué, para mostrar; "" si es fija), fija (direccionFija)}.
    Q_PROPERTY(QVariantMap conexion READ conexion NOTIFY estadoChanged)
    /// Las formas de conectar con lo que hay guardado, en el orden en que conviene:
    /// [{id, nombre, detalle}] (ver conectar).
    Q_PROPERTY(QVariantList formasDeConectar READ formasDeConectar NOTIFY credencialesChanged)
   public:
    AccesoRemoto(VentanillaMotor& ventanilla, ConferenceClient& cli, QObject* parent = nullptr);

    QVariantMap estado() const { return estado_; }
    QVariantList enlaces() const { return enlaces_; }
    /// De dónde salen los enlaces de afuera (sala/Direcciones): la única fuente.
    void setDirecciones(const sala::Direcciones* d);
    bool tokenGuardado() const;
    bool apiKeyGuardada() const;
    bool clavesIguales() const;
    bool tokenCloudflareGuardado() const;
    bool siguiendo() const { return vistas_.alguien(); }
    /// Una vista (la tarjeta de invitados, Configuración) empieza o deja de mirar el
    /// estado: se consulta mientras haya alguna (cerrar una no le apaga a la otra).
    Q_INVOKABLE void usar(QObject* vista, bool si, const QString& que = {}) { vistas_.usar(vista, si, que); }
    QVariantMap dns() const { return dns_; }
    QVariantMap panel() const { return panel_; }
    QVariantMap prueba() const { return prueba_; }

    Q_INVOKABLE void refrescar();
    QVariantMap conexion() const;
    /// ¿Hay una dirección propia elegida, que es la misma cada vez? (también con el acceso apagado)
    bool direccionFija() const;
    QVariantList formasDeConectar() const;
    /// Saca la sala a internet por `id` (uno de formasDeConectar): "pinggy" (el túnel de
    /// la cuenta con su dirección), "pinggy-cuenta" (solo la API key: lo arma todo),
    /// "cloudflare" (el token de Cloudflare) o "pinggy-gratis" (sin cuenta, dirección
    /// al azar, se corta a los 60 min). Apaga la otra. "" si arrancó; si no, el motivo.
    /// Reinicia la sala (en el fondo): los invitados conectados se reconectan. El error y el
    /// «conectando» van por `notify` (la vista no usa lo que devuelve).
    Q_INVOKABLE bool conectar(const QString& id);
    /// Apaga pinggy y Cloudflare. "" si salió; si no, el motivo. Lo mismo que conectar.
    Q_INVOKABLE bool desconectar();
    /// Guarda el token de túnel (cifrado). "" si salió bien, si no el motivo.
    Q_INVOKABLE QString guardarToken(const QString& token);
    /// Guarda el token de túnel y dice si hay que reiniciar la sala para que
    /// rija: {error, reiniciarAhora}. La sala lo lee al arrancar, así que con
    /// la sala andando y el túnel prendido hay que reiniciarla; salvo que haya
    /// cambios de Configuración sin aplicar (`hayCambiosSinAplicar`): aplicarlos
    /// ya la reinicia. La GUI y el MCP siguen esta misma regla.
    Q_INVOKABLE QVariantMap guardarTokenTunel(const QString& token, bool hayCambiosSinAplicar);
    Q_INVOKABLE QString borrarToken();
    Q_INVOKABLE QString guardarTokenCloudflare(const QString& token);
    Q_INVOKABLE QString borrarTokenCloudflare();
    Q_INVOKABLE bool guardarApiKey(const QString& clave);
    Q_INVOKABLE QString borrarApiKey();
    /// Las instrucciones para el que administra el DNS (dominio propio). La página las
    /// lee de un InstruccionesDns (abajo), con lo que está escrito en el borrador; el MCP,
    /// de acá.
    static QString instruccionesDns(const QString& host, const QString& destino);
    /// Resuelve el CNAME de `host` y dice si apunta a `destino` (resultado en `dns`).
    Q_INVOKABLE void verificarDns(const QString& host, const QString& destino);
    /// Consulta los túneles activos en el panel de pinggy con la API key (resultado en `panel`).
    Q_INVOKABLE void verEnPinggy();
    /// Con SOLO la API key arma todo: le pide a la cuenta de pinggy el token del túnel
    /// (lo guarda cifrado), su subdominio fijo y su puerto TCP fijo; si se pide
    /// `subdominio` (solo el nombre, p. ej. «salaconcejo»: minúsculas y números) lo cambia en la cuenta; y
    /// prende el túnel con eso (por `aplicarPinggy`). Asíncrono: el resultado en `cuenta`.
    Q_INVOKABLE void configurarConApiKey(const QString& subdominio = QString());
    /// Corta los túneles activos de la cuenta (otro equipo con el mismo token).
    Q_INVOKABLE void cortarTunelesDeLaCuenta();
    QVariantMap cuenta() const { return cuenta_; }
    /// Lo pone StudioViewModel: aplica cambios de Configuración → Pinggy
    /// ({"pinggy.activo": true, …}) y devuelve el resumen (o el error).
    void setAplicarPinggy(std::function<QString(const QVariantMap&)> f) { aplicarPinggy_ = std::move(f); }
    /// Lo pone StudioViewModel: si el evento está corriendo (conectar o desconectar
    /// reinicia la sala: no se toca hasta que termine, la misma regla que el MCP).
    void setEnVivo(std::function<bool()> f) { enVivo_ = std::move(f); }
    /// Prueba si pinggy da esa dirección con el token guardado: abre un túnel de
    /// prueba corto (sin desplazar a otro) y compara la dirección que devuelve.
    /// Con la API key, mira antes si ya la usa un túnel activo de la cuenta.
    /// Resultado en `prueba`. `tipo`: azar|pinggy|propio.
    Q_INVOKABLE void probarDireccion(const QString& tipo, const QString& host);

    /// Para el MCP: el estado de la sala más la configuración (nunca el token).
    void consultar(std::function<void(nlohmann::json)> done);

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void estadoChanged();
    void credencialesChanged();
    void siguiendoChanged();
    void dnsChanged();
    void panelChanged();
    void pruebaChanged();
    void cuentaChanged();

   private:
    void pedirEstado(std::function<void(bool ok, const QVariantMap& r)> done);
    void aplicarEstado(bool ok, const QVariantMap& r);
    QVariantMap configuracion() const;

    VentanillaMotor& ventanilla_;
    ConferenceClient& cli_;
    QTimer poll_;
    UsoPorVistas vistas_{this, [this](const QString&) { alCambiarSiguiendo(); }};
    void alCambiarSiguiendo();
    QString ruta_ = "/api/remoto"; ///< la que contestó (o la primera a probar)
    QVariantMap estado_;
    QVariantList enlaces_;
    const sala::Direcciones* dir_ = nullptr;
    QVariantList enlacesDeAfuera() const;
    QVariantMap dns_;
    QVariantMap panel_;
    QVariantMap prueba_;
    void ponerPrueba(const QString& estado, const QString& texto);
    void probarConTunel(const QString& host);
    QVariantMap cuenta_;
    std::function<QString(const QVariantMap&)> aplicarPinggy_;
    std::function<bool()> enVivo_;
    void ponerCuenta(const QString& estado, const QString& texto, const QVariantMap& extra = {});
    void seguirConToken(const std::string& clave, const QString& subdominio);
};

/// Las instrucciones del DNS de lo que se está escribiendo (la página de Pinggy): `host` y
/// `destino` vienen del borrador de la configuración; `texto` se rearma cuando cambian.
/// En QML: InstruccionesDns { host: …; destino: … }.
class InstruccionesDns : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString host READ host WRITE setHost NOTIFY cambio)
    Q_PROPERTY(QString destino READ destino WRITE setDestino NOTIFY cambio)
    Q_PROPERTY(QString texto READ texto NOTIFY cambio)
   public:
    explicit InstruccionesDns(QObject* parent = nullptr);
    QString host() const { return host_; }
    QString destino() const { return destino_; }
    QString texto() const { return texto_; }
    void setHost(const QString& h);
    void setDestino(const QString& d);

   signals:
    void cambio();

   private:
    void armar();
    QString host_, destino_, texto_;
};

} // namespace ba::app
