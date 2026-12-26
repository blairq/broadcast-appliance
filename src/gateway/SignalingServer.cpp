// ============================================================================
// src/gateway/SignalingServer.cpp — superficie de invitados (ver el header)
//
// Capas:
//   - conexiones: accept por socket de escucha, un thread por conexion,
//     cierre ordenado (shutdown de los fds vivos + drenaje acotado);
//   - HTTP de invitados: estatico, join/verify, subida de archivos;
//   - WebSocket de sala: alta en el lobby / reenganche, mensajes de sala y
//     senalizacion WebRTC (solo una vez admitido).
// La API de control del operador esta en AdminApi.cpp.
// ============================================================================

#include "diag/Frontera.hpp"
#include "diag/Metricas.hpp"
#include "i18n/I18nIdioma.hpp"
#include "i18n/I18nPerfiles.hpp"
#include "platform/Paths.hpp"
#include "programa/Programa.hpp"
#include "SignalingServer.hpp"
#include "RetornoCompartido.hpp"
#include "Canal.hpp"
#include "security/Comparar.hpp"
#include "ajustes/Ajustes.hpp"
#include "ajustes/Registro.hpp"
#include "platform/Hilo.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

#include "Borde.hpp"
#include "IpCliente.hpp"
#include "HttpIo.hpp"
#include "ipc/CanalesEscena.hpp"
#include "ipc/CanalesSalida.hpp"
#include "ipc/ControlProtocol.hpp"
#include "ipc/ProtocoloSala.hpp"
#include "ipc/LugaresSala.hpp"
#include "crypto/HmacSha256.hpp"
#include "crypto/Sha256.hpp"
#include "Log.hpp"
#include "DestinoCamara.hpp"
#include "Grillas.hpp"
#include "MediaPump.hpp"
#include "qr/Qr.hpp"
#include "Room.hpp"
#include "Salidas.hpp"
#include "tema/TemaWeb.hpp"
#include "security/CredentialStore.hpp"
#include "security/SecretsStore.hpp" // randomSecretHex (ids de participante)
#include "security/TokenService.hpp" // nowUnix() para el rate-limit por IP
#include "ShareStore.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#endif

// Los textos que van a una página (pantalla, público) se marcan para que los
// traduzca la página con t(), en su idioma; acá el valor no cambia.
#ifndef QT_TRANSLATE_NOOP
#define QT_TRANSLATE_NOOP(scope, x) x
#endif

namespace ba::gateway {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {

/// Si en los teléfonos se lee quién hizo cada pregunta. En una clase son menores: no.
bool conNombres() { return ba::ajustes::siNoDeLaVersion("evento.nombresEnPreguntas"); }

/// Un QR como SVG, para la pagina que se manda a un televisor. En SVG y no en
/// PNG porque un QR son cuadraditos: escala sin verse borroso en una pantalla
/// de 55 pulgadas y pesa menos que la imagen.
/// El QR de una pantalla, con el estilo que venga en la direccion.
///
/// ANTES ESTO DIBUJABA SU PROPIO QR: negro sobre blanco, esquinas cuadradas,
/// correccion fija. O sea que un codigo guardado con su icono y sus esquinas
/// redondeadas se veia de una manera en la biblioteca y salia de otra en el
/// televisor. El generador con estilo vive en el nucleo justamente para que
/// eso no pase (ver qr/Qr.hpp), y este era el unico lugar que no lo usaba.
/// `logoEvento`: el logo del tema del evento ya como data URL, para el QR que lo pide.
std::string qrSvg(const std::string& texto, const std::string& query, const std::function<std::string()>& logoEvento) {
    ba::qr::Estilo e = ba::qr::desdeConsulta(query);
    if (e.logoDelEvento && e.logoIcono.empty() && e.logoSrc.empty()) {
        e.logoSrc = logoEvento();
        if (!e.logoSrc.empty() && e.logo <= 0) e.logo = 0.22;
    }
    return ba::qr::svg(texto, e);
}

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string ipText(std::uint32_t ipNetOrder) {
    char buf[INET_ADDRSTRLEN] = {0};
    in_addr a{};
    a.s_addr = ipNetOrder;
    inet_ntop(AF_INET, &a, buf, sizeof(buf));
    return buf;
}


} // namespace

SignalingServer::SignalingServer(const Cfg& cfg, TokenAuth& auth, WebrtcHub& hub, Room& room,
                                 ShareStore& shares, Log& log)
    : cfg_(cfg), auth_(auth), hub_(hub), room_(room), shares_(shares), log_(log) {
    pinIntentos_ = cfg_.pinIntentos;
    pinBloqueoS_ = cfg_.pinBloqueoS;
    Room::Sinks sinks;
    sinks.toGuest = [this](const std::string& pid, const json& msg) { sendToGuest(pid, msg); };
    sinks.toHosts = [this](const std::string& ev, const json& data) {
        broadcastToHosts(ev, data);
        // El tablero de oradores es la sala vista desde el atril: cambia con ella.
        if (ev == "room") empujarASuperficies("tablero");
    };
    botonera_ = std::make_unique<BotoneraBorde>(cfg_.botoneraWebroot, log_,
                                                [this](const json& d) { broadcastToHosts("botonera", d); });
    botonera_->setCaras(cfg_.carasBotonera);
    sesion_ = std::make_unique<SesionBorde>(cfg_.sesionWebroot, log_,
                                            [this](const json& d) { broadcastToHosts("sesion", d); });
    registro_ = std::make_unique<RegistroBorde>(cfg_.registroWebroot, log_,
                                                [this](const json& d) { broadcastToHosts("registro", d); });
    // El audio de cada conversación de registro: una sesión del pool por conexión que
    // tiene canal (ruta Registro(k)), como la atención hablada.
    {
        RegistroBorde::Medios m;
        m.oferta = [this](const std::string& conn, int canal, const std::string& sdp,
                          std::function<void(const json&)> enviar) {
            return ofertaRegistro(conn, canal, sdp, std::move(enviar));
        };
        m.ice = [this](const std::string& conn, const std::string& cand) {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find("registro:" + conn);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr) s->addRemoteIce(cand);
        };
        m.cerrar = [this](const std::string& conn, int canal) {
            releaseSession("registro:" + conn, 0, true);
            // Que su cara no quede congelada en un monitor (ni la reconozca el próximo).
            if (pump_ != nullptr) pump_->apagarRegistro(canal);
        };
        registro_->setMedios(std::move(m));
        // La atención remota: una sesión por página de atención (ruta RegistroAtiende).
        RegistroBorde::MediosAtiende ma;
        ma.oferta = [this](const std::string& aconn, int canal, bool habla, const std::string& sdp,
                           std::function<void(const json&)> enviar) {
            return ofertaRegistroAtiende(aconn, canal, habla, sdp, std::move(enviar));
        };
        const auto sesionDe = [this](const std::string& aconn) {
            std::lock_guard<std::mutex> lock(sessLock_);
            const auto it = sessionOf_.find("registro-atiende:" + aconn);
            return it == sessionOf_.end() ? 0 : it->second;
        };
        ma.ice = [this, sesionDe](const std::string& aconn, const std::string& cand) {
            const int idx = sesionDe(aconn);
            if (WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr) s->addRemoteIce(cand);
        };
        ma.ruta = [this, sesionDe](const std::string& aconn, int canal, bool habla) {
            const int idx = sesionDe(aconn);
            if (idx > 0 && pump_ != nullptr) pump_->setRoute(idx, MediaRoute::registroAtiende(canal, habla));
        };
        ma.cerrar = [this](const std::string& aconn) { releaseSession("registro-atiende:" + aconn, 0, true); };
        registro_->setMediosAtiende(std::move(ma));
    }
    controlWeb_ = std::make_unique<ControlWebBorde>(cfg_.controlWebroot, log_,
                                                    [this](const json& d) { broadcastToHosts("control", d); });
    // R3: el micrófono y la cámara del remoto con la palabra van a la app por el
    // mismo WebRTC que los invitados (una sesión del pool, ruta «Remoto»).
    {
        SesionBorde::Medios m;
        m.oferta = [this](const std::string& id, int canal, const std::string& sdp, std::function<void(const json&)> enviar,
                          const json& capas) { return ofertaRemoto(id, canal, sdp, std::move(enviar), capas); };
        m.ruta = [this](const std::string& id, int canal) { rutaRemoto(id, canal); };
        m.ice = [this](const std::string& id, const std::string& cand) {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find("remoto:" + id);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr) s->addRemoteIce(cand);
        };
        m.vistaOferta = [this](const std::string& id, const std::string& sdp, const SesionBorde::Vista& vista,
                               bool hablar, std::function<void(const json&)> enviar) {
            return ofertaVista(id, sdp, vista, hablar, std::move(enviar));
        };
        m.vistaIce = [this](const std::string& id, const std::string& cand) {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find("vista:" + id);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr) s->addRemoteIce(cand);
        };
        m.vistaRuta = [this](const std::string& id, const SesionBorde::Vista& vista, bool hablar) {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find("vista:" + id);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (idx > 0 && pump_ != nullptr) pump_->setRoute(idx, rutaDeVista(vista, hablar));
        };
        m.vistaCerrar = [this](const std::string& id) { releaseSession("vista:" + id, 0, true); };
        m.atiendeOferta = [this](const std::string& id, const std::string& sdp, std::function<void(const json&)> enviar) {
            return ofertaAtencion(id, sdp, std::move(enviar));
        };
        m.atiendeIce = [this](const std::string& id, const std::string& cand) {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find("atiende:" + id);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr) s->addRemoteIce(cand);
        };
        m.atiendeCerrar = [this](const std::string& id) { releaseSession("atiende:" + id, 0, true); };
        m.cerrar = [this](const std::string& id, int canal) {
            releaseSession("remoto:" + id, 0, true);
            if (pump_ != nullptr) pump_->apagarRemoto(canal); // que no quede su último cuadro
        };
        sesion_->setMedios(std::move(m));
    }
    sinks.dropGuest = [this](const std::string& pid) { dropGuest(pid); };
    // Los archivos de quien se fue quedan (el operador puede estar usandolos):
    // se borran a mano o al reiniciar B. La sesion WebRTC la cierra la ruta
    // None que la sala emite al sacarlo.
    sinks.route = [this](const std::string& pid, const MediaRoute& r) { applyRoute(pid, r); };
    room_.setSinks(std::move(sinks));
    // Sin entropia queda vacia y el tablero no abre (401), nunca con clave predecible.
    if (!ba::security::randomSecretHex(16, claves_.tablero)) claves_.tablero.clear();
    claves_.prompter = cfg_.prompterKey;
    claves_.correccion = cfg_.correccionKey;
    claves_.rotulos = cfg_.rotulosKey;
    claves_.publico = cfg_.publicoKey;
    // Las marcas de los códigos de votante (Votacion.hpp): con la clave del almacén, la misma
    // en todos los arranques (una urna restaurada tiene que reconocer los códigos de antes).
    votacion_.setClaveCodigos(claveCodigosVotante());
    // Las del evento en curso, si A las dejó (ver ba::ipc::kClavesEnCurso): un QR que
    // llega antes de que A reconecte ya vale. Si están mal, quedan las de arriba.
    if (const json enCurso = clavesEnCurso(); enCurso.is_object()) ponerClaves(enCurso);
    rotulador_.setAppConectada([this]() {
        std::lock_guard<std::mutex> l(sseLock_);
        return !sse_.empty();
    });
    // El arranque (ver epoch_): sin entropía, la hora alcanza (solo tiene que no repetirse).
    if (!ba::security::randomSecretHex(8, epoch_))
        epoch_ = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
}

SignalingServer::~SignalingServer() { stop(); }

// ============================================================================
// Arranque / parada
// ============================================================================

bool SignalingServer::start() {
    if (!http::socketInit()) {
        log_.error(traducir("gateway", "señalización: falló la inicialización de sockets"), -1);
        return false;
    }
    listenFd_ = http::makeListen(cfg_.bindAddress, cfg_.port);
    if (listenFd_ < 0) {
        log_.error(llenar(traducir("gateway", "señalización: no se pudo bind %1:%2 (¿puerto en uso o dirección inválida?)"),
                          {cfg_.bindAddress, std::to_string(cfg_.port)}),
                   -1);
        http::socketCleanup();
        return false;
    }
    stop_.store(false);
    guestBoundPort_ = http::localPort(listenFd_);
    acceptThread_ = std::thread(&SignalingServer::acceptLoop, this, listenFd_, Escucha::Invitados);
    // La calidad de la conexion de cada invitado (bitrate, perdida, jitter, RTT).
    statsThread_ = std::thread([this] {
        std::map<std::string, int64_t> anotada; // pantalla -> la última vez que su salida fue al log
        int miranAntes = -1;
        json salidasAntes = json::object();
        int vueltasRed = 0;
        json redAntes;
        while (!stop_.load()) {
            for (int i = 0; i < 20 && !stop_.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            recalcularDirecciones(); // la IP de la máquina, el túnel, las puertas: ¿cambió algo?
            // El estado de red, a la app cuando cambia (cada 6 s se mira; antes la app
            // preguntaba cada 5).
            if (networkStatus_ && ++vueltasRed >= 3) {
                vueltasRed = 0;
                json red = networkStatus_();
                if (red != redAntes) {
                    redAntes = red;
                    broadcastToHosts("red", red);
                }
            }
            // Cuántos reciben el programa: a la app, al cambiar (una app que se reconecta
            // recibe el último: es un evento de estado). Sin nadie, deja de bajarlo y descansa.
            // Lo mismo por cada otra salida que alguien mira ({id: cuántos}): la app
            // publica BA.Salida.<id> solo mientras figura acá.
            if (pump_ != nullptr) {
                const int miran = pump_->miranPrograma();
                json salidas = json::object();
                for (const auto& [id, n] : pump_->miranSalidas()) salidas[id] = n;
                if (miran != miranAntes || salidas != salidasAntes) {
                    miranAntes = miran;
                    salidasAntes = salidas;
                    broadcastToHosts("programa", json{{"mirando", miran}, {"salidas", salidas}});
                }
            }
            std::vector<std::pair<std::string, int>> sesiones;
            {
                std::lock_guard<std::mutex> l(sessLock_);
                for (const auto& [pid, idx] : sessionOf_) sesiones.emplace_back(pid, idx);
            }
            const int64_t ahora = std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now().time_since_epoch())
                                      .count();
            for (const auto& [pid, idx] : sesiones) revisarCapas(pid); // p. ej. un espectador que se fue sin avisar
            // Cada GetStats pasa por el hilo de señalización de libwebrtc (el mismo de las
            // ofertas y de los «conectados»), que espera a los de trabajo y de red: lo que tarda
            // cada uno va a la frontera «rtc.estadisticas».
            static ba::diag::Frontera& fEst = ba::diag::frontera(
                "rtc.estadisticas", 0, "estadísticas de cada conexión (GetStats, por el hilo de señalización), cada 2 s");
            for (const auto& [pid, idx] : sesiones)
                if (WebrtcSession* s = hub_.session(idx)) {
                    nlohmann::json j;
                    {
                        ba::diag::MedirPase medir(fEst);
                        j = nlohmann::json::parse(s->estadisticas(), nullptr, false);
                    }
                    if (j.is_object() && !j.empty()) room_.setRed(pid, j, ahora);
                    // Lo que le sale a una pantalla (codificador, capas, qué lo limita), cada
                    // 30 s: junto con lo que ella dice que recibe, se ve dónde se traba.
                    if (esPantalla(pid) && j.is_object() && j.contains("salida") && ahora - anotada[pid] >= 30000) {
                        anotada[pid] = ahora;
                        // Código 102 (docs/desarrollo/I18N.md, «Códigos de log»): se busca por código, no por texto.
                        ba::diag::registro().linea(ba::diag::Nivel::Info, kLogComponent, 102,
                                                   llenar(traducir("gateway", "pantalla %1 sale: %2"), {pid, j["salida"].dump()}));
                    }
                }
        }
    });
    // El tope del retorno, ya en la primera foto de la sala (sin esto, la primera vuelta del
    // regulador cambiaba la foto un segundo después de arrancar: un «room» de más).
    ajustarTopeRetorno();
    // F3: quién se decodifica (según lo que se ve) y los cps de la capa baja (según la carga).
    cargaThread_ = std::thread(&SignalingServer::bucleCarga, this);
    log_.info(llenar(traducir("gateway", "señalización: escuchando en %1:%2 (webroot=%3)"),
                     {cfg_.bindAddress, std::to_string(guestBoundPort_), cfg_.webroot}));

    // API de control: SIEMPRE loopback. Exponerla por el tunel o la red local
    // daria el mando de la sala a cualquiera que adivine el token.
    if (!cfg_.adminToken.empty()) {
        adminListenFd_ = http::makeListen("127.0.0.1", cfg_.adminPort);
        if (adminListenFd_ < 0) {
            log_.error(llenar(traducir("gateway", "control: no se pudo abrir 127.0.0.1:%1 (la sala queda sin API de control)"),
                              {std::to_string(cfg_.adminPort)}),
                       -1);
        } else {
            adminBoundPort_ = http::localPort(adminListenFd_);
            adminAcceptThread_ = std::thread(&SignalingServer::acceptLoop, this, adminListenFd_, Escucha::Admin);
            log_.info(llenar(traducir("gateway", "control: API del operador en 127.0.0.1:%1"), {std::to_string(adminBoundPort_)}));
        }
    }
    // Los aparatos de control de la red local (ver 1c en el header): SIEMPRE loopback;
    // la red llega por el HTTPS de adelante, que pasa la IP real en PROXY v1.
    if (cfg_.controlLan) {
        controlListenFd_ = http::makeListen("127.0.0.1", cfg_.controlPort);
        if (controlListenFd_ < 0) {
            log_.error(llenar(traducir("gateway", "aparatos: no se pudo abrir 127.0.0.1:%1 (la botonera y el control web no "
                                                  "llegan desde la red)"),
                              {std::to_string(cfg_.controlPort)}),
                       -1);
        } else {
            controlBoundPort_ = http::localPort(controlListenFd_);
            controlAcceptThread_ =
                std::thread(&SignalingServer::acceptLoop, this, controlListenFd_, Escucha::Puerta);
            log_.info(llenar(traducir("gateway", "puerta de la sala: 127.0.0.1:%1 (detrás del HTTPS)"),
                             {std::to_string(controlBoundPort_)}));
        }
        if (cfg_.puertaHttpPort != 0) {
            puertaHttpFd_ = http::makeListen(cfg_.puertaHttpBind, cfg_.puertaHttpPort);
            if (puertaHttpFd_ < 0) {
                log_.error(llenar(traducir("gateway", "puerta de la sala: no se pudo abrir %1:%2 (los televisores y "
                                                      "Companion no llegan)"),
                                  {cfg_.puertaHttpBind, std::to_string(cfg_.puertaHttpPort)}),
                           -1);
            } else {
                puertaHttpBoundPort_ = http::localPort(puertaHttpFd_);
                puertaHttpThread_ = std::thread(&SignalingServer::acceptLoop, this, puertaHttpFd_, Escucha::PuertaHttp);
                log_.info(llenar(traducir("gateway", "puerta de la sala: http en %1:%2"),
                                 {cfg_.puertaHttpBind, std::to_string(puertaHttpBoundPort_)}));
            }
        }
    }
    // La escucha del tunel de pinggy: SIEMPRE loopback (solo ba-pinggy llega
    // aca) y todo lo que entra es externo (ver el header).
    if (cfg_.tunel) {
        tunnelListenFd_ = http::makeListen("127.0.0.1", cfg_.tunnelPort);
        if (tunnelListenFd_ < 0) {
            log_.error(llenar(traducir("gateway", "túnel: no se pudo abrir 127.0.0.1:%1 (pinggy queda sin destino)"),
                              {std::to_string(cfg_.tunnelPort)}),
                       -1);
        } else {
            tunnelBoundPort_ = http::localPort(tunnelListenFd_);
            tunnelAcceptThread_ = std::thread(&SignalingServer::acceptLoop, this, tunnelListenFd_, Escucha::Tunel);
            log_.info(llenar(traducir("gateway", "túnel: escucha de pinggy en 127.0.0.1:%1 (todo externo)"),
                             {std::to_string(tunnelBoundPort_)}));
        }
    }
    return true;
}

// La regla de la IP del cliente vive en IpCliente (una sola para todo el gateway).
bool SignalingServer::ipDeTexto(const std::string& texto, std::uint32_t& ipRed) {
    return ipcliente::ipDeTexto(texto, ipRed);
}

bool SignalingServer::ipDeProxyV1(const std::string& linea, std::uint32_t& ipRed) {
    return ipcliente::ipDeProxyV1(linea, ipRed);
}

bool SignalingServer::ipDeXff(const std::string& valor, std::uint32_t& ipRed) { return ipcliente::ipDeXff(valor, ipRed); }

std::vector<std::string> SignalingServer::tomarAcreditaciones() {
    std::lock_guard<std::mutex> g(publicoM_);
    std::vector<std::string> out;
    out.swap(acreditaciones_);
    return out;
}

void SignalingServer::conocerCodigos(std::set<std::string> codigos) {
    std::lock_guard<std::mutex> g(publicoM_);
    codigosDelPadron_ = std::move(codigos);
}

bool SignalingServer::codigoDelPadron(const std::string& codigo) {
    std::lock_guard<std::mutex> g(publicoM_);
    return codigosDelPadron_.count(codigo) > 0;
}

nlohmann::json SignalingServer::tomarInscripciones() {
    std::lock_guard<std::mutex> g(publicoM_);
    json out = json::array();
    for (json& i : inscripciones_) out.push_back(std::move(i));
    inscripciones_.clear();
    return out;
}

void SignalingServer::setPublicoInfo(const nlohmann::json& info) {
    std::lock_guard<std::mutex> g(publicoM_);
    publicoInfo_ = info.is_object() ? info : nlohmann::json::object();
}

nlohmann::json SignalingServer::publicoInfo() const {
    std::lock_guard<std::mutex> g(publicoM_);
    return publicoInfo_;
}

void SignalingServer::setEventoWeb(const nlohmann::json& e) {
    {
        std::lock_guard<std::mutex> g(eventoWebM_);
        eventoWeb_ = e.is_object() ? e : nlohmann::json::object();
    }
    // El idioma del evento abierto: lo que el gateway le dice al público y a los invitados.
    {
        const auto est = e.is_object() ? e.find("estado") : e.end();
        ba::i18n::usarEnEvento(est != e.end() && est->is_object() ? est->value("idioma", std::string()) : std::string());
    }
    // ba-web sirve la carpeta Web/ del evento: se le avisa (escribe un archivo solo si cambió).
    if (alCambiarEventoDir_) {
        std::string dir;
        if (!eventoWebActivo(&dir)) dir.clear();
        alCambiarEventoDir_(dir);
    }
    // Dato nuevo de la app (el guion avanzó, cambió el sitio): el caché se tira ya.
    std::lock_guard<std::mutex> g(eventoCacheM_);
    eventoCacheMs_ = 0;
}

bool SignalingServer::eventoTieneReservado(const nlohmann::json& e) {
    const auto r = e.find("reservado");
    return r != e.end() && r->is_object() && !r->empty();
}

bool SignalingServer::eventoReservaParte(const nlohmann::json& e) { return eventoTieneReservado(e) && e.value("parte", false); }

std::string SignalingServer::claveDePagina(const nlohmann::json& e) const {
    const std::string kp = claves().publico;
    if (kp.empty() || !eventoReservaParte(e)) return kp;
    return ba::crypto::hmacSha256Hex(kp, "pagina:parte").substr(0, 32);
}

bool SignalingServer::claveDePaginaVale(const nlohmann::json& e, const std::string& k) const {
    const std::string kp = claveDePagina(e);
    return !kp.empty() && ba::security::igualesEnTiempoConstante(k, kp);
}

std::pair<std::string, std::string> SignalingServer::eventoPublicoCacheado() {
    // EL CACHÉ DE /api/v1/evento. Con cientos de navegadores preguntando cada 2 s, armar la
    // respuesta cada vez es consultar cientos de veces por segundo la sala (la lista de
    // invitados), las conexiones de la sesión remota y la urna. Se arma como mucho una vez
    // por `evento.cacheMs` (1 s) y se reparte la misma a todos; setEventoWeb la invalida.
    const std::int64_t ahora = nowMs();
    std::lock_guard<std::mutex> g(eventoCacheM_);
    if (eventoCacheMs_ > 0 && ahora - eventoCacheMs_ < ba::ajustes::entero("evento.cacheMs", 1000))
        return {eventoCache_, eventoCacheVivos_};
    const json e = eventoWeb();
    json out = e.value("estado", json::object());
    out["activo"] = eventoWebActivo();
    out["ahoraMs"] = ahora; // la hora de la sala, para los relojes de la página
    // Cuánta gente: los que miran (vistos en los últimos 15 s) y los que están en la sala
    // (invitados adentro e integrantes conectados desde el navegador). Solo números.
    {
        std::lock_guard<std::mutex> g2(eventoWebM_);
        for (auto it = mirando_.begin(); it != mirando_.end();) it = ahora - it->second > 15000 ? mirando_.erase(it) : std::next(it);
        out["mirando"] = static_cast<int>(mirando_.size());
    }
    int enSala = 0;
    const json snap = room_.snapshot();
    for (const auto& p : snap.value("participants", json::array()))
        if (p.value("state", std::string()) == "admitted") ++enSala;
    if (sesion_) enSala += sesion_->conectados();
    out["enLaSala"] = enSala;
    // Lo que esta página muestra solo con la clave del enlace (lo decide la versión, ver
    // evento/PaginaPropia.hpp): acá va que lo hay, no qué es. Se pide en /api/v1/evento/reservado.
    // Si es solo una parte de una página pública (`parte`), la página vale también sin la clave.
    const bool conClave = eventoTieneReservado(e) && !eventoReservaParte(e);
    out["conClave"] = conClave;
    out["parteConClave"] = eventoTieneReservado(e) && !conClave;
    // Participar (preguntar y votar en /publico/): solo si el evento lo prendió
    // (sitio.json → participacion). La clave del público va en el enlace, como en su QR; con
    // algo reservado es la misma que lo abre, así que ese enlace también va en lo reservado.
    if (const std::string kp = claves().publico; out.value("participacion", false) && !kp.empty()) {
        if (!conClave) out["publicoUrl"] = "/publico/#k=" + kp;
        out["votacionAbierta"] = votacion_.hayAbierta();
    } else {
        out.erase("publicoUrl");
        out["votacionAbierta"] = false;
    }
    eventoCache_ = out.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    eventoCacheVivos_ = json{{"activo", out["activo"]}, {"vivos", out.value("vivos", json::array())}}
                            .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    eventoCacheMs_ = ahora;
    return {eventoCache_, eventoCacheVivos_};
}

nlohmann::json SignalingServer::eventoWeb() const {
    std::lock_guard<std::mutex> g(eventoWebM_);
    return eventoWeb_;
}

bool SignalingServer::eventoWebActivo(std::string* dir) const {
    std::lock_guard<std::mutex> g(eventoWebM_);
    if (!eventoWeb_.value("activo", false)) return false;
    const std::string d = eventoWeb_.value("dir", std::string());
    std::error_code ec;
    if (d.empty() || !std::filesystem::is_directory(d, ec)) return false;
    if (dir != nullptr) *dir = d;
    return true;
}

void SignalingServer::setPublicoFondo(std::string bytes, std::string tipo) {
    std::lock_guard<std::mutex> g(publicoM_);
    fondoBytes_ = std::move(bytes);
    fondoTipo_ = std::move(tipo);
}

void SignalingServer::recalcularDirecciones() {
    if (!direccionesEntradas_) return;
    json nuevo = direcciones::armar(direccionesEntradas_());
    json enviar;
    {
        std::lock_guard<std::mutex> l(direccionesLock_);
        json viejo = direcciones_;
        viejo.erase("seq");
        if (viejo == nuevo) return;
        nuevo["seq"] = ++direccionesSeq_;
        direcciones_ = nuevo;
        enviar = nuevo;
    }
    log_.info(llenar(traducir("gateway", "direcciones: red %1, afuera %2"),
                     {enviar["local"].is_object() ? enviar["local"].value("ip", std::string())
                                                  : traducir("gateway", "(ninguna)"),
                      enviar["remoto"].is_object() ? enviar["remoto"].value("url", std::string())
                                                   : traducir("gateway", "(no)")}));
    // El enlace de invitados que muestra la sala (room.guestUrl): el de la red, o el de afuera.
    {
        const json loc = direcciones::origenDe(enviar, "invitados", "local");
        const json rem = direcciones::origenDe(enviar, "invitados", "remote");
        const json& u = loc.contains("url") ? loc["url"] : rem.contains("url") ? rem["url"] : json();
        room_.setGuestUrl(u.is_string() ? u.get<std::string>() + "#room=" + cfg_.room : std::string());
    }
    if (alCambiarDirecciones_) alCambiarDirecciones_(enviar);
    broadcastToHosts("direcciones", enviar);
}

bool SignalingServer::controlWebDesdeAfuera() const { return controlWeb_ && controlWeb_->tunelHabilitado(); }

json SignalingServer::direcciones() const {
    std::lock_guard<std::mutex> l(direccionesLock_);
    return direcciones_;
}

json SignalingServer::origenDe(const std::string& servicio, const std::string& donde) const {
    return direcciones::origenDe(direcciones(), servicio, donde);
}

bool SignalingServer::setTemaWeb(const std::string& id) {
    if (id.empty() || id.size() > 40) return false;
    for (const char ch : id)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-')) return false;
    std::lock_guard<std::mutex> l(temaLock_);
    temaWeb_ = id;
    return true;
}

std::string SignalingServer::temaWeb() const {
    std::lock_guard<std::mutex> l(temaLock_);
    return temaWeb_;
}

json SignalingServer::setTemaEvento(const json& cuerpo) {
    const json crudo = cuerpo.is_object() ? cuerpo.value("tema", json()) : json();
    std::lock_guard<std::mutex> l(temaLock_);
    if (!crudo.is_object() || crudo.empty()) {
        temaEventoPublico_ = nullptr;
        temaEventoCss_.clear();
        temaEventoVersion_.clear();
        temaEventoCarpeta_.clear();
        temaEventoLogo_.clear();
        return json{{"v", ""}, {"avisos", json::array()}};
    }
    // Todo se calcula una vez acá (contraste, lo que falta): cada página pide una hoja hecha.
    const json r = ba::tema::resolver(crudo);
    const std::string v = ba::tema::huella(r.dump());
    temaEventoCarpeta_ = cuerpo.value("carpeta", std::string());
    temaEventoVersion_ = v;
    temaEventoCss_ = ba::tema::hojaCss(r, "/comun/tema/", v);
    const json& m = r["marca"];
    temaEventoLogo_ = m.value("logo", std::string());
    const auto url = [&v](const std::string& a) { return a.empty() ? std::string() : "/comun/tema/" + a + "?v=" + v; };
    const json& col = r["colores"];
    temaEventoPublico_ = {{"v", v},
                          {"css", "/comun/tema.css?v=" + v},
                          {"nombre", m.value("nombre", std::string())},
                          {"modo", r.value("modo", std::string())},
                          {"acento", col.value("acento", std::string())},
                          {"acentoTexto", col.value("acentoTexto", std::string())},
                          {"fondo", col.value("fondo", std::string())},
                          {"texto", col.value("texto", std::string())},
                          {"logo", url(m.value("logo", std::string()))},
                          {"logoClaro", url(m.value("logoClaro", std::string()))},
                          {"favicon", url(m.value("favicon", std::string()))},
                          {"alcance", r["alcance"]}};
    return json{{"v", v}, {"avisos", r["avisos"]}, {"contraste", r["contraste"]}};
}

bool SignalingServer::servirTema(long long fd, const std::string& method, const std::string& path, const std::string& query) {
    if (method != "GET" || path.rfind("/comun/tema", 0) != 0) return false;
    // Lo que dice qué tema va: el de las consolas (neuro) y el del evento (null sin evento).
    // Lo leen /comun/tema.js y neuro.js al abrir, cada 15 s y al volver a la pestaña.
    if (path == "/comun/tema.json") {
        json out;
        {
            std::lock_guard<std::mutex> l(temaLock_);
            out = {{"tema", temaWeb_}, {"evento", temaEventoPublico_}};
        }
        // La marca suele llevar el título del evento: si la página lo reserva para quien tiene la
        // clave, acá tampoco sale.
        const json e = eventoWeb();
        if (out["evento"].is_object() && eventoTieneReservado(e) && e["reservado"].contains("nombre")) out["evento"]["nombre"] = "";
        http::sendResponse(fd, 200, "application/json", out.dump(), "Cache-Control: no-store\r\n");
        return true;
    }
    // La hoja: siempre responde (sin tema, una hoja sin reglas), así ninguna página ve un 404.
    // Con la versión en la URL (la pone tema.js) se puede guardar: otra versión es otra URL.
    if (path == "/comun/tema.css") {
        std::string css, v;
        {
            std::lock_guard<std::mutex> l(temaLock_);
            css = temaEventoCss_.empty() ? ba::tema::hojaCss(json::object(), "", "") : temaEventoCss_;
            v = temaEventoVersion_;
        }
        const bool versionada = !v.empty() && query == "v=" + v;
        http::sendResponse(fd, 200, "text/css; charset=utf-8", css,
                           versionada ? "Cache-Control: public, max-age=86400\r\n" : "Cache-Control: no-cache\r\n");
        return true;
    }
    // El logo y las fuentes, de la carpeta Tema/ del evento. Solo nombres planos con la
    // extensión de lo que puede ser (nada de rutas), con tope de peso; el SVG con
    // «CSP: sandbox» por si alguien lo abre suelto (en un <img> no corre nada igual).
    if (path.rfind("/comun/tema/", 0) != 0) return false;
    const std::string rel = path.substr(12);
    std::string carpeta;
    {
        std::lock_guard<std::mutex> l(temaLock_);
        carpeta = temaEventoCarpeta_;
    }
    if (carpeta.empty() || !(ba::tema::esImagenDeMarca(rel) || ba::tema::esFuente(rel))) {
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return true;
    }
    // La carpeta viene en UTF-8 (la manda la app): en Windows, path(std::string) la leería en ANSI.
    const std::filesystem::path archivo = std::filesystem::path(std::u8string(carpeta.begin(), carpeta.end())) / rel;
    std::error_code ec;
    const std::uintmax_t peso = std::filesystem::file_size(archivo, ec);
    std::ifstream f(archivo, std::ios::binary);
    if (ec || !f || peso > 4u * 1024 * 1024) {
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return true;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    const bool svg = rel.size() > 4 && rel.compare(rel.size() - 4, 4, ".svg") == 0;
    // El nombre cambia con el contenido (logo-<huella>.svg): se puede guardar un día.
    http::sendResponse(fd, 200, borde::tipoDe(rel), ss.str(),
                       std::string("Cache-Control: public, max-age=86400\r\nX-Content-Type-Options: nosniff\r\n") +
                           (svg ? "Content-Security-Policy: sandbox\r\n" : ""));
    return true;
}

void SignalingServer::stop() {
    // Idempotente: el destructor llama a stop() y main() tambien.
    if (listenFd_ < 0 && adminListenFd_ < 0 && tunnelListenFd_ < 0 && controlListenFd_ < 0 && puertaHttpFd_ < 0 &&
        activeConns_.load() == 0 && !acceptThread_.joinable() && !adminAcceptThread_.joinable() &&
        !tunnelAcceptThread_.joinable() && !controlAcceptThread_.joinable() && !puertaHttpThread_.joinable() &&
        !statsThread_.joinable() && !cargaThread_.joinable()) {
        return;
    }
    stop_.store(true);

    // 1) Los threads de accept salen por `stop_` (su espera es acotada).
    if (acceptThread_.joinable()) acceptThread_.join();
    if (statsThread_.joinable()) statsThread_.join();
    if (cargaThread_.joinable()) cargaThread_.join();
    if (adminAcceptThread_.joinable()) adminAcceptThread_.join();
    if (tunnelAcceptThread_.joinable()) tunnelAcceptThread_.join();
    if (controlAcceptThread_.joinable()) controlAcceptThread_.join();
    if (puertaHttpThread_.joinable()) puertaHttpThread_.join();
    http::closeFd(puertaHttpFd_);
    puertaHttpFd_ = -1;
    puertaHttpBoundPort_ = 0;
    http::closeFd(controlListenFd_);
    controlListenFd_ = -1;
    controlBoundPort_ = 0;
    http::closeFd(listenFd_);
    listenFd_ = -1;
    http::closeFd(adminListenFd_);
    adminListenFd_ = -1;
    adminBoundPort_ = 0;
    http::closeFd(tunnelListenFd_);
    tunnelListenFd_ = -1;
    tunnelBoundPort_ = 0;

    // 2) WS y SSE pueden estar en un recv sin timeout: shutdown de todos.
    closeActiveConns();

    // 3) Espera acotada a que los threads detachados terminen.
    constexpr int kDrainTimeoutMs = 3000;
    constexpr int kDrainStepMs = 20;
    int waited = 0;
    while (activeConns_.load(std::memory_order_relaxed) > 0 && waited < kDrainTimeoutMs) {
        std::this_thread::sleep_for(std::chrono::milliseconds(kDrainStepMs));
        waited += kDrainStepMs;
    }
    const int leftover = activeConns_.load(std::memory_order_relaxed);
    if (leftover > 0) {
        log_.warn(llenar(traducir("gateway", "señalización: %1 conexiones sin cerrar tras %2 ms"),
                         {std::to_string(leftover), std::to_string(kDrainTimeoutMs)}),
                  -1);
    }
    http::socketCleanup();
    log_.info(traducir("gateway", "señalización: detenida"));
}

bool SignalingServer::running() const { return listenFd_ >= 0; }

void SignalingServer::trackFd(long long fd) {
    std::lock_guard<std::mutex> lock(activeFdsLock_);
    activeFds_.insert(fd);
}

void SignalingServer::untrackFd(long long fd) {
    std::lock_guard<std::mutex> lock(activeFdsLock_);
    activeFds_.erase(fd);
}

void SignalingServer::closeActiveConns() {
    // shutdown(), no close(): el descriptor es del thread de conexion, que lo
    // cierra al salir. Cerrarlo aca abriria una ventana en la que el numero se
    // reutiliza y ese thread opera sobre un socket ajeno.
    std::lock_guard<std::mutex> lock(activeFdsLock_);
    for (long long fd : activeFds_)
        http::shutdownFd(fd);
}

// ============================================================================
// Accept + despacho
// ============================================================================

bool SignalingServer::tomarIp(std::uint32_t ip) {
    std::lock_guard<std::mutex> l(porIpLock_);
    int& n = porIp_[ip];
    // La máquina que genera los invitados de una prueba (entró con la credencial): todos
    // salen de su IP, así que mientras dura la prueba no la frena el tope por IP.
    const int tope = prueba_.ipDePrueba(ip, nowMs()) ? std::max(kMaxPorIp(), 4 * ba::ipc::kMaxInvitados) : kMaxPorIp();
    if (n >= tope) {
        if (n == 0) porIp_.erase(ip);
        return false;
    }
    ++n;
    return true;
}

void SignalingServer::soltarIp(std::uint32_t ip) {
    std::lock_guard<std::mutex> l(porIpLock_);
    const auto it = porIp_.find(ip);
    if (it != porIp_.end() && --it->second <= 0) porIp_.erase(it);
}

void SignalingServer::avisarRechazo(Escucha escucha, bool porIp) {
    static const char* const kNombres[] = {"invitados", "control", "tunel", "puerta", "puerta-http"};
    const int e = static_cast<int>(escucha);
    const std::int64_t ahora = nowMs();
    std::int64_t antes = ultimoAviso_[e].load(std::memory_order_relaxed);
    if (ahora - antes < 10000 || !ultimoAviso_[e].compare_exchange_strong(antes, ahora)) {
        rechazosCallados_[e].fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const int callados = rechazosCallados_[e].exchange(0, std::memory_order_relaxed);
    const std::string texto =
        porIp ? traducir("gateway", "señalización: conexión rechazada en %1, esa IP ya tiene %2 (y %3 rechazos más sin anotar)")
              : traducir("gateway", "señalización: conexión rechazada en %1, tope de %2 conexiones (y %3 rechazos más sin anotar)");
    log_.warn(llenar(texto, {kNombres[e], std::to_string(porIp ? kMaxPorIp() : cupoDe(escucha)), std::to_string(callados)}),
              -1);
}

void SignalingServer::acceptLoop(long long listenFd, Escucha escucha) {
    constexpr int kAcceptPollMs = 200;
    std::atomic<int>& enEsta = porEscucha_[static_cast<int>(escucha)];
    // Las rechazadas (503) no se cierran en el acto: a esa altura su peticion todavia
    // llega o quedo sin leer, y cerrar asi manda RST en vez de FIN; en Windows el RST
    // hace que el cliente tire lo recibido y no vea el 503 (test_cupos en la PC). Se
    // corta el envio (FIN tras el 503), se espera a que el otro cierre (o kGraciaMs)
    // leyendo y tirando lo que llegue, y recien ahi se cierra. A lo sumo kMaxPorCerrar
    // esperando: con mas (una inundacion), la mas vieja se cierra ya, drenada.
    constexpr std::int64_t kGraciaMs = 2000;
    constexpr std::size_t kMaxPorCerrar = 256;
    struct PorCerrar {
        long long fd;
        std::int64_t hasta;
    };
    std::deque<PorCerrar> porCerrar;
    const auto cerrarDrenado = [](long long fd) {
        http::drenar(fd);
        http::closeFd(fd);
    };
    const auto rechazar = [&](long long fd) {
        http::sendResponse(fd, 503, "text/plain", traducir("gateway", "servidor saturado") + "\n");
        http::terminarEnvio(fd);
        if (porCerrar.size() >= kMaxPorCerrar) {
            cerrarDrenado(porCerrar.front().fd);
            porCerrar.pop_front();
        }
        porCerrar.push_back({fd, nowMs() + kGraciaMs});
    };
    const auto barrer = [&](bool todas) {
        const std::int64_t ahora = nowMs();
        for (auto it = porCerrar.begin(); it != porCerrar.end();) {
            if (http::drenar(it->fd) || todas || ahora >= it->hasta) {
                cerrarDrenado(it->fd);
                it = porCerrar.erase(it);
            } else {
                ++it;
            }
        }
    };
    std::int64_t proximoBarrido = 0; // de a 100 ms: en una inundacion no se las mira en cada accept
    while (!stop_.load(std::memory_order_relaxed)) {
        if (!porCerrar.empty() && nowMs() >= proximoBarrido) {
            barrer(false);
            proximoBarrido = nowMs() + 100;
        }
        const int ready = http::waitReadable(listenFd, kAcceptPollMs);
        if (ready == 0) continue;
        if (ready < 0) {
            if (stop_.load(std::memory_order_relaxed)) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(kAcceptPollMs));
            continue;
        }
        sockaddr_in cli{};
        socklen_t len = sizeof(cli);
        const auto c =
            accept(static_cast<decltype(socket(0, 0, 0))>(listenFd), reinterpret_cast<sockaddr*>(&cli), &len);
#ifdef _WIN32
        if (c == INVALID_SOCKET) continue;
        const std::uint32_t clientIp = static_cast<std::uint32_t>(cli.sin_addr.S_un.S_addr);
#else
        if (c < 0) continue;
        const std::uint32_t clientIp = static_cast<std::uint32_t>(cli.sin_addr.s_addr);
#endif
        const long long fd = static_cast<long long>(c);

        // Cupo de la escucha: por encima se responde 503 y se cierra, en vez de lanzar
        // threads sin limite. La API de control no rechaza: con sus lugares llenos la
        // conexion entra «de sobrecupo» y se queda solo si trae el token (la app).
        const bool sobrecupo = enEsta.load(std::memory_order_relaxed) >= cupoDe(escucha);
        if (sobrecupo && escucha != Escucha::Admin) {
            rechazar(fd);
            avisarRechazo(escucha, false);
            continue;
        }
        // Cupo por IP, ya, si la conexion es directa (la red local). Lo que llega por
        // loopback se cuenta cuando diga de quien es (PROXY v1 / X-Forwarded-For).
        const bool directa = ntohl(clientIp) != INADDR_LOOPBACK;
        if (directa && !tomarIp(clientIp)) {
            rechazar(fd);
            avisarRechazo(escucha, true);
            continue;
        }
        http::setNoDelay(fd);
        http::setSocketTimeout(fd, kHandshakeTimeoutMs());
        activeConns_.fetch_add(1, std::memory_order_relaxed);
        enEsta.fetch_add(1, std::memory_order_relaxed);
        trackFd(fd);
        // Ultima red: un JSON con tipos inesperados (nlohmann lanza) no debe
        // tumbar el proceso desde un thread detachado.
        std::thread([this, fd, clientIp, escucha, directa, sobrecupo] {
            try {
                handleConnection(fd, clientIp, escucha, directa ? clientIp : 0, sobrecupo);
            } catch (const std::exception& e) {
                log_.warn(llenar(traducir("gateway", "conexión: excepción %1"), {e.what()}), -1);
            }
        }).detach();
    }
    barrer(true);
}

void SignalingServer::handleConnection(long long fd, std::uint32_t clientIp, Escucha escucha, std::uint32_t ipCupo,
                                       bool sobrecupo) {
    const bool admin = escucha == Escucha::Admin;
    const bool externo = escucha == Escucha::Tunel;
    const bool soloControl = escucha == Escucha::Puerta || escucha == Escucha::PuertaHttp;
    // El thread esta detachado: los contadores DEBEN bajar por cualquier salida.
    struct ConnGuard {
        SignalingServer* self;
        long long fd;
        Escucha escucha;
        std::uint32_t ipCupo;
        ~ConnGuard() {
            self->untrackFd(fd);
            http::closeFd(fd);
            if (ipCupo != 0) self->soltarIp(ipCupo);
            self->porEscucha_[static_cast<int>(escucha)].fetch_sub(1, std::memory_order_relaxed);
            self->activeConns_.fetch_sub(1, std::memory_order_relaxed);
        }
    } guard{this, fd, escucha, ipCupo};

    // La cabecera (y el cuerpo chico de abajo) con plazo total: la app por la API de
    // control tiene el de siempre; lo demas, uno corto (slowloris). El de sobrecupo
    // de la API de control tambien el corto: solo esta de paso hasta mostrar el token.
    const auto plazo = std::chrono::steady_clock::now() +
                       std::chrono::milliseconds(admin && !sobrecupo ? kHandshakeTimeoutMs() : kCabeceraMs());
    std::string headers;
    if (!http::readHeaders(fd, headers, plazo)) return;

    // PROXY v1 (del puente del tunel WireGuard, del terminador HTTPS, del proxy
    // por nombre o de ba-pinggy, todos locales): la conexion llega desde
    // 127.0.0.1 pero la IP que cuenta (rate-limit, registro) es la del
    // invitado. Solo se acepta desde loopback. En la escucha del tunel la IP
    // que venga NO cambia que la conexion sea externa.
    ipcliente::Entrada entrada;
    entrada.ipSocket = clientIp;
    entrada.escuchaTunel = externo;
    entrada.cabeceras = &headers;
    if (headers.rfind("PROXY ", 0) == 0) {
        const size_t eol = headers.find("\r\n");
        const bool fromLoopback = ntohl(clientIp) == INADDR_LOOPBACK;
        if (eol == std::string::npos || !fromLoopback) return;
        entrada.conProxyV1 = ipDeProxyV1(headers.substr(0, eol), entrada.ipProxyV1);
        headers.erase(0, eol + 2);
        // La cabecera PROXY puede haber llegado sola: se completa la peticion.
        if (headers.find("\r\n\r\n") == std::string::npos) {
            std::string rest;
            if (!http::readHeaders(fd, rest, plazo)) return;
            headers += rest;
        }
    }

    // LA IP del cliente y si llegó por un túnel: una sola regla (IpCliente.hpp). PROXY v1
    // solo desde 127.0.0.1; X-Forwarded-For solo en la escucha de pinggy; las de
    // Cloudflare solo en la común y desde 127.0.0.1. Desde la red local, el socket.
    const ipcliente::Origen origen = ipcliente::resolver(entrada);
    clientIp = origen.ip;

    // El cupo por IP de lo que llego por un proceso local y ahora se sabe de quien es.
    if (ipCupo == 0 && ntohl(clientIp) != INADDR_LOOPBACK) {
        if (!tomarIp(clientIp)) {
            http::sendResponse(fd, 503, "text/plain", traducir("gateway", "servidor saturado") + "\n");
            avisarRechazo(escucha, true);
            return;
        }
        guard.ipCupo = clientIp;
    }
    // De sobrecupo en la API de control: solo la app (con su token) se queda.
    if (sobrecupo && !adminAuthorized(headers, "")) {
        http::sendResponse(fd, 503, "text/plain", traducir("gateway", "servidor saturado") + "\n");
        avisarRechazo(escucha, false);
        return;
    }

    // Linea de peticion: METHOD TARGET HTTP/1.1
    const std::string line = headers.substr(0, headers.find("\r\n"));
    const size_t sp1 = line.find(' ');
    const size_t sp2 = line.rfind(' ');
    const std::string method = line.substr(0, sp1);
    const std::string target = (sp1 == std::string::npos || sp2 == std::string::npos || sp2 <= sp1)
                                   ? ""
                                   : line.substr(sp1 + 1, sp2 - sp1 - 1);
    std::string path = target;
    std::string query;
    if (const size_t q = target.find('?'); q != std::string::npos) {
        path = target.substr(0, q);
        query = target.substr(q + 1);
    }

    // Subida de archivo: el cuerpo va en streaming a disco, NO a memoria.
    if (!admin && !soloControl && method == "POST" && path == "/api/v1/files") {
        apiUpload(fd, headers, query);
        return;
    }

    // Cuerpo acotado (POST de API). Un Content-Length hostil se descarta.
    std::string body;
    const long long n = http::parseLong(http::getHeader(headers, "Content-Length"), 0);
    if (n > 0) {
        if (n >= static_cast<long long>(http::kMaxBodyBytes)) {
            http::sendResponse(fd, 413, "application/json", R"({"ok":false,"error":"too_large"})");
            return;
        }
        body.resize(static_cast<size_t>(n));
        // El cuerpo, con su propio plazo (un POST que gotea tampoco retiene la conexion).
        const auto plazoCuerpo = std::chrono::steady_clock::now() + std::chrono::milliseconds(kHandshakeTimeoutMs());
        if (!http::readExact(fd, reinterpret_cast<uint8_t*>(&body[0]), body.size(), plazoCuerpo)) return;
    }

    if (admin) {
        handleAdmin(fd, method, path, query, headers, body);
        return;
    }
    if (servirTema(fd, method, path, query)) return;
    // La puerta de la sala (1c): todo menos ENTRAR A LA SALA COMO INVITADO (eso sigue
    // lo que diga «Acceso»). La raíz lleva al control web.
    if (soloControl) {
        const bool deInvitados = path == "/invitados" || path.rfind("/invitados/", 0) == 0 || path == "/api/join" ||
                                 path == "/api/v1/files" || path == "/api/v1/avatar";
        // La raíz: la página del evento si hay una publicada; si no, el control web.
        if (method == "GET" && (path == "/" || path == "/index.html") && !(eventoWebActivo() && !cfg_.eventoWebroot.empty())) {
            http::sendResponse(fd, 302, "text/plain", "", "Location: /control/\r\n");
            return;
        }
        if (deInvitados) {
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
            return;
        }
    }
    if (method == "POST" && path == "/api/v1/avatar") {
        apiAvatarUpload(fd, headers, body);
        return;
    }
    if (path.rfind("/api/v1/board", 0) == 0) {
        apiBoard(fd, method, path, query, headers, body);
        return;
    }

    // La botonera (página, emparejamiento y su WebSocket) antes que la sala.
    if (botonera_->atender(fd, method, path, query, headers, body, clientIp, origen.porTunel)) return;
    // La sesión remota (página y su WebSocket), también antes que la sala.
    if (sesion_->atender(fd, method, path, query, headers, clientIp, origen.porTunel)) return;
    // El registro de personas por tótem (página y su WebSocket), también antes que la sala.
    if (registro_->atender(fd, method, path, query, headers, clientIp, origen.porTunel)) return;
    // El control web (dashboard /control/, emparejar y /ws?control), también antes que la sala.
    if (controlWeb_->atender(fd, method, path, query, headers, body, clientIp, origen.porTunel)) return;
    if (path == "/api/ice" && method == "GET" && !admin) {
        // Los servidores ICE (TURN de la caja) para el RTCPeerConnection del
        // navegador. Sin servidor TURN (o sin setIce): lo de siempre, sin ICE.
        const std::string cuerpo =
            ice_ ? ice_(externo) : std::string(R"({"iceServers":[],"politica":"all","ttl":0})");
        http::sendResponse(fd, 200, "application/json", cuerpo, "Cache-Control: no-store\r\n");
        return;
    }
    std::string upgrade = http::getHeader(headers, "Upgrade");
    for (auto& ch : upgrade)
        ch = static_cast<char>(::tolower(static_cast<unsigned char>(ch)));
    if (upgrade == "websocket" && path == "/ws") {
        // El canal web (docs/arquitectura/06-canal-web.md): el 101 y, a los 15 s como mucho, el primer
        // mensaje con lo que el rol necesita para entrar.
        if (!canal::aceptar(fd, headers)) return;
        const json primero = canal::primerMensaje(fd, 15000);
        if (primero.is_null()) return;
        const std::string pid = wsOpen(fd, query, primero, clientIp);
        if (pid.empty()) return;
        const uint64_t gen = registerConn(pid, fd);
        // Una superficie que entra recibe enseguida lo que muestra (el tally, el texto
        // del teleprompter): no pregunta, se le avisa (ver saludarSuperficie).
        if (pid.rfind("superficie:", 0) == 0) saludarSuperficie(pid);
        // La pantalla no espera nada de la sala: se le dice ya que arme su
        // PeerConnection (un invitado espera a tener lugar).
        if (esPantalla(pid))
            sendToGuest(pid, json{{"type", "hello"},
                                  {"pantalla", true},
                                  {"id", pid},
                                  // Con esto vuelve sola si se le corta el WS:
                                  // el token de ingreso ya se gasto.
                                  {"key", claveDePantalla(pid)}});
        wsLoop(fd, pid, gen);
        const bool current = unregisterConn(pid, gen);
        releaseSession(pid, gen, false);
        if (pid.rfind("superficie:", 0) == 0) {
            std::string prompter;
            bool eraPrompter = false;
            for (const Superficies::Conectada& c : superficies_.conectadas("prompter"))
                if (c.pid == pid) {
                    eraPrompter = true;
                    prompter = c.extra.value("p", std::string());
                }
            superficies_.desconectar(pid);
            if (eraPrompter) avisarPrompter(prompter, false, false); // A ve que se fue
            return;
        }
        if (esPantalla(pid)) {
            bajaPantalla(pid);
            return;
        }
        // Solo la conexion VIGENTE informa la desconexion: una vieja que cierra
        // tarde no debe marcar como caido a quien ya se reengancho.
        if (current) room_.disconnect(pid, nowMs());
        return;
    }
    handleGuestHttp(fd, method, path, query, headers, body, clientIp);
}

// ============================================================================
// HTTP de invitados
// ============================================================================

void SignalingServer::handleGuestHttp(long long fd, const std::string& method, const std::string& path,
                                      const std::string& query, const std::string& headers,
                                      const std::string& body, std::uint32_t clientIp) {
    // --- La página del evento en vivo (y los invitados en /invitados/) ---------
    // Con un evento con sitio, la raíz es el marco del evento: muestra la página de
    // la sección que se trata y la cambia sola. Los enlaces viejos de invitados
    // («/#room=…») los manda el marco a /invitados/ (el fragmento no llega acá).
    if (path == "/" || path == "/index.html") {
        if (eventoWebActivo() && !cfg_.eventoWebroot.empty()) serveStatic(fd, cfg_.eventoWebroot, "index.html");
        else serveStatic(fd, cfg_.webroot, "index.html");
        return;
    }
    if (servirCarpeta(fd, method, path, "/invitados", cfg_.webroot)) return;
    if (method == "GET" && path.rfind("/evento/docs/", 0) == 0) {
        // La documentación pública del evento abierto: /evento/docs/<id>.pdf (el documento)
        // y <id>.jpg (su carátula, ya hecha). Solo lo que el evento publicó.
        const std::string nombre = path.substr(13);
        const auto punto = nombre.rfind('.');
        const std::string id = punto == std::string::npos ? std::string() : nombre.substr(0, punto);
        const std::string ext = punto == std::string::npos ? std::string() : nombre.substr(punto + 1);
        const json e = eventoWeb();
        const json arch = e.value("docs_archivos", json::object());
        const std::string docs = e.value("docs_dir", std::string());
        if (id.empty() || id.find_first_not_of("0123456789abcdef") != std::string::npos || !arch.contains(id) || docs.empty() ||
            !eventoWebActivo()) {
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
            return;
        }
        // Si los documentos van con la clave del enlace, el archivo también (?k=): un 404, igual
        // que si no estuviera.
        if (eventoTieneReservado(e) && e["reservado"].contains("documentos")) {
            const auto q = http::parseQuery(query);
            if (!q.count("k") || !claveDePaginaVale(e, http::urlDecode(q.at("k")))) {
                http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
                return;
            }
        }
        if (ext == "jpg") {
            if (!serveStatic(fd, docs, "miniaturas/" + id + ".jpg")) http::sendResponse(fd, 404, "text/plain", traducir("gateway", "sin carátula") + "\n");
            return;
        }
        if (ext == "pdf") {
            const std::string a = arch.value(id, std::string());
            if (a.empty() || a.find('/') != std::string::npos || a.find('\\') != std::string::npos || a.find("..") != std::string::npos ||
                !serveStatic(fd, docs, "archivos/" + a))
                http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
            return;
        }
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return;
    }
    if (path == "/api/v1/evento/reservado" && method == "GET") {
        // Lo que la página muestra solo a quien tiene el enlace con la clave (/#k=…). La clave
        // viaja en una cabecera: en la dirección quedaría en los registros del camino.
        const json e = eventoWeb();
        if (!eventoWebActivo() || !eventoTieneReservado(e) || !claveDePaginaVale(e, http::getHeader(headers, "X-BA-Pagina"))) {
            http::sendResponse(fd, 403, "application/json", json{{"ok", false}}.dump(), "Cache-Control: no-store\r\n");
            return;
        }
        json r = e["reservado"];
        r["ok"] = true;
        if (e.value("estado", json::object()).value("participacion", false)) r["publicoUrl"] = "/publico/#k=" + claves().publico;
        http::sendResponse(fd, 200, "application/json", r.dump(-1, ' ', false, json::error_handler_t::replace),
                           "Cache-Control: no-store\r\n");
        return;
    }
    if (path == "/api/v1/evento/documentos" && method == "GET") {
        // Los documentos públicos del evento abierto; ?seccion=<id> o ?punto=<n> filtra.
        const json e = eventoWeb();
        json docs = e.value("estado", json::object()).value("documentos", json::array());
        const auto q = http::parseQuery(query);
        if (q.count("seccion") || q.count("punto")) {
            json f = json::array();
            const std::string sec = q.count("seccion") ? http::urlDecode(q.at("seccion")) : std::string();
            const int pun = q.count("punto") ? std::atoi(q.at("punto").c_str()) : 0;
            for (const auto& d : docs) {
                bool va = false;
                for (const auto& x : d.value("secciones", json::array())) va = va || (x.is_string() && x.get<std::string>() == sec);
                for (const auto& x : d.value("puntos", json::array())) va = va || (x.is_number_integer() && x.get<int>() == pun);
                if (va) f.push_back(d);
            }
            docs = f;
        }
        http::sendResponse(fd, 200, "application/json", json{{"documentos", docs}}.dump(), "Cache-Control: no-cache\r\n");
        return;
    }
    if (method == "GET" && path.rfind("/evento/", 0) == 0) {
        // /evento/_/… lo del programa (vivo.js); el resto, la carpeta Web/ del evento.
        if (path.rfind("/evento/_/", 0) == 0) {
            if (!cfg_.eventoWebroot.empty() && serveStatic(fd, cfg_.eventoWebroot, path.substr(10))) return;
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
            return;
        }
        std::string dir;
        if (!eventoWebActivo(&dir)) {
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no hay evento") + "\n");
            return;
        }
        std::string rel = path.substr(8);
        if (rel.empty()) rel = "portada.html";
        // La configuración del sitio no es una página (en mayúsculas tampoco: hay discos que no distinguen).
        std::string enMinuscula = rel;
        for (char& c : enMinuscula) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (enMinuscula.find("sitio.json") != std::string::npos) {
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
            return;
        }
        // Una sección recién agregada al guion todavía no tiene su página en el disco (se
        // escribe al guardar): se sirve la plantilla con su id, y vivo.js la completa.
        {
            std::error_code ec;
            const std::string sinQuery = rel.substr(0, rel.find('?'));
            if (sinQuery.rfind("seccion-", 0) == 0 && sinQuery.size() > 13 && sinQuery.ends_with(".html") &&
                sinQuery.find('/') == std::string::npos && sinQuery.find("..") == std::string::npos &&
                !std::filesystem::exists(std::filesystem::path(dir) / sinQuery, ec) && !cfg_.eventoWebroot.empty()) {
                std::ifstream f(std::filesystem::path(cfg_.eventoWebroot) / "plantilla" / "seccion.html", std::ios::binary);
                if (f) {
                    std::ostringstream ss;
                    ss << f.rdbuf();
                    std::string html = ss.str(), id = sinQuery.substr(8, sinQuery.size() - 13);
                    std::string seguro;
                    for (char c : id)
                        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') seguro += c;
                    const auto poner = [&html](const std::string& de, const std::string& a) {
                        for (std::size_t p = html.find(de); p != std::string::npos; p = html.find(de, p + a.size())) html.replace(p, de.size(), a);
                    };
                    poner("{{seccion}}", seguro);
                    poner("{{titulo}}", "");
                    poner("{{evento}}", "");
                    poner("{{descripcion}}", "");
                    http::sendResponse(fd, 200, "text/html; charset=utf-8", html, "Cache-Control: no-cache\r\n");
                    return;
                }
            }
        }
        serveStatic(fd, dir, rel);
        return;
    }
    if ((path == "/api/v1/evento" || path == "/api/v1/evento/vivos") && method == "GET") {
        // Cada navegador manda su id al preguntar: así se cuenta cuántos miran (los de
        // los últimos 15 s). Anotarlo es barato; lo caro va en el caché de abajo.
        {
            const auto q = http::parseQuery(query);
            // El mismo nombre que le da ba-web cuando lo atiende su caché («h:» + FNV-1a de 32
            // bits del valor tal cual viene en la dirección): un navegador que a veces llega
            // directo y a veces por el caché es UNO (antes contaba dos).
            if (q.count("v") && !q.at("v").empty() && q.at("v").size() <= 64) {
                std::uint32_t h = 2166136261u;
                for (const unsigned char c : q.at("v")) h = (h ^ c) * 16777619u;
                if (h == 0) h = 1;
                char hex[9];
                std::snprintf(hex, sizeof hex, "%08x", h);
                const std::string v = std::string("h:") + hex;
                std::lock_guard<std::mutex> g(eventoWebM_);
                if (mirando_.size() < 20000 || mirando_.count(v)) mirando_[v] = nowMs();
            }
            // Los que atendió el caché de ba-web: los manda él, con su clave, como hashes de
            // 8 cifras hex («h:» adelante, para no mezclarse con los ids que llegan directo).
            if (ba::security::igualesEnTiempoConstante(http::getHeader(headers, "X-BA-Clave"), cfg_.webClave)) {
                const std::string vistos = http::getHeader(headers, "X-BA-Vistos");
                const std::int64_t ahora = nowMs();
                std::lock_guard<std::mutex> g(eventoWebM_);
                std::size_t ini = 0;
                while (ini < vistos.size()) {
                    std::size_t fin = vistos.find(',', ini);
                    if (fin == std::string::npos) fin = vistos.size();
                    const std::string id = vistos.substr(ini, fin - ini);
                    if (id.size() == 8 && id.find_first_not_of("0123456789abcdef") == std::string::npos &&
                        (mirando_.size() < 20000 || mirando_.count("h:" + id)))
                        mirando_["h:" + id] = ahora;
                    ini = fin + 1;
                }
            }
        }
        const auto [cuerpo, vivos] = eventoPublicoCacheado();
        http::sendResponse(fd, 200, "application/json", path == "/api/v1/evento" ? cuerpo : vivos,
                           "Cache-Control: no-cache\r\n");
        return;
    }
    if (path == "/healthz") {
        http::sendResponse(fd, 200, "text/plain", "ok\n");
        return;
    }
    if (path == "/api/join" && method == "POST") {
        apiJoin(fd, body, clientIp);
        return;
    }
    if (atenderCapacidad(fd, method, path, query, headers, clientIp)) return;
    if (path == "/api/verify") {
        apiVerify(fd, query);
        return;
    }
    if (path == "/api/sala" && method == "GET") {
        // Lo poco que la pantalla de ingreso necesita saber ANTES de entrar.
        // Nada de esto es secreto: el nombre de la sala ya viaja en el enlace
        // y lo otro es si el asistente esta atendiendo, para no pedirle al
        // invitado datos que le va a preguntar el asistente por chat.
        http::sendResponse(fd, 200, "application/json",
                           json{{"ok", true}, {"room", cfg_.room}, {"pedirDatos", !room_.intake()}, {"version", ba::programa::id()}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
        return;
    }
    // --- Teleprompter -------------------------------------------------------
    // La tablet del orador (/prompter) y el control del celular
    // (/prompter/control) son la misma pagina con distinta vista.
    if (method == "GET" && (path == "/prompter" || path.rfind("/prompter/", 0) == 0)) {
        // Sin la barra final, el navegador resuelve "app.js" y "style.css"
        // contra la RAIZ, y ahi vive la app del invitado: la pagina sale con
        // el codigo equivocado y sin decir nada. Se redirige, como hace
        // cualquier servidor con un directorio.
        if (path == "/prompter") {
            http::sendResponse(fd, 301, "text/plain", "", "Location: /prompter/\r\n");
            return;
        }
        std::string rel = path.size() > 10 ? path.substr(10) : std::string("index.html");
        // Cada teleprompter tiene su página: /prompter/<id>/ es la misma, y ella
        // lee de la dirección cuál es (Prompters). /prompter/<id> sin la barra se
        // redirige, por lo mismo de arriba.
        if (const auto barra = rel.find('/'); barra != std::string::npos) {
            if (!Prompters::idValido(rel.substr(0, barra)).empty()) rel = rel.substr(barra + 1);
        } else if (!rel.empty() && rel.find('.') == std::string::npos && rel != "control" &&
                   !Prompters::idValido(rel).empty()) {
            http::sendResponse(fd, 301, "text/plain", "", "Location: /prompter/" + rel + "/\r\n");
            return;
        }
        if (rel.empty() || rel == "control") rel = "index.html";
        if (!cfg_.prompterWebroot.empty() && serveStatic(fd, cfg_.prompterWebroot, rel)) return;
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return;
    }
    if (path == "/api/prompter") {
        if (method == "GET") {
            // Quien pregunta queda anotado: la pagina manda su id, su vista y
            // (si alguien lo escribio) su nombre. Es lo que le muestra al
            // operador que la tablet del atril esta prendida.
            const auto q = http::parseQuery(query);
            const auto campo = [&q](const char* k) {
                return q.count(k) ? http::urlDecode(q.at(k)) : std::string();
            };
            // Cuál (`p`; sin eso, el principal). Abrir la página de uno que no
            // existe lo crea vacío: la tablet espera ahí a que le carguen el discurso.
            const auto prompter = prompters_.de(campo("p"));
            if (!prompter) {
                http::sendResponse(fd, 404, "application/json", R"({"ok":false,"error":"prompter"})");
                return;
            }
            prompter->visto(campo("id"), campo("vista"), campo("nombre"), clientIp);
            // Publico: es el texto que el orador va a decir en voz alta en un
            // rato. Lo que se protege es CAMBIARLO, no verlo.
            http::sendResponse(fd, 200, "application/json", prompter->estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        if (method == "POST") {
            const json req = json::parse(body, nullptr, false);
            if (!req.is_object()) {
                http::sendResponse(fd, 400, "application/json", R"({"ok":false,"error":"json"})");
                return;
            }
            // Sin clave no se comanda: frenarle el texto a alguien en medio de
            // un discurso, desde cualquier telefono de la LAN, seria un chiste
            // caro. La clave viaja en el enlace que le pasa el operador.
            if (!claveValida(headers, req.value("clave", std::string()), claves().prompter)) {
                http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
                return;
            }
            const auto prompter = prompters_.de(req.value("prompter", std::string()));
            if (!prompter) {
                http::sendResponse(fd, 404, "application/json", R"({"ok":false,"error":"prompter"})");
                return;
            }
            prompter->comandar(req);
            avisarPrompter(req.value("prompter", std::string()), false, true);
            http::sendResponse(fd, 200, "application/json", prompter->estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
    }

    // --- Puesto de corrección de subtítulos (T44) ------------------------------
    // La página del corrector (/correccion/#k=<clave>) pide cada medio segundo
    // las frases que esperan y manda las correcciones. Con clave (del evento):
    // corregir lo que sale al aire es poder escribir en pantalla.
    if (servirCarpeta(fd, method, path, "/correccion", cfg_.correccionWebroot)) return;
    if (path == "/api/correccion") {
        const auto q = http::parseQuery(query);
        const json req = method == "POST" ? json::parse(body, nullptr, false) : json::object();
        const std::string clave = method == "POST" ? (req.is_object() ? req.value("k", std::string()) : std::string())
                                                   : (q.count("k") ? http::urlDecode(q.at("k")) : std::string());
        if (!claveValida(headers, clave, claves().correccion)) {
            ipRecordFailure(clientIp);
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        if (method == "GET") {
            std::lock_guard<std::mutex> l(correccionMu_);
            const auto ahora = std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch()).count();
            http::sendResponse(fd, 200, "application/json",
                               json{{"pendientes", correccionPend_}, {"edad_ms", correccionMs_ ? ahora - correccionMs_ : 0}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                               "Cache-Control: no-store\r\n");
            return;
        }
        if (method == "POST" && req.is_object() && req.contains("id")) {
            // A la app (la fuente de verdad): ella decide si la frase todavía está.
            json ev{{"id", req["id"]}, {"descartar", req.value("descartar", false)}};
            if (req.contains("texto") && req["texto"].is_string()) {
                std::string t = req["texto"].get<std::string>();
                if (t.size() > 2000) t.resize(2000);
                ev["texto"] = t;
            }
            broadcastToHosts("correccion", ev);
            http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
            return;
        }
        http::sendResponse(fd, 400, "application/json", R"({"ok":false,"error":"pedido"})");
        return;
    }

    // --- El latido de las superficies web -----------------------------------
    // Cada pagina del aparato avisa que esta viva y que muestra. Sin esto, que
    // el comando de mostrar salga bien no dice nada sobre si la pagina cargo.
    if (path == "/api/superficie" && method == "POST") {
        const json r = json::parse(body, nullptr, false);
        if (!r.is_object()) {
            http::sendResponse(fd, 400, "application/json", R"({"ok":false})");
            return;
        }
        // Conocida si dice la clave de la página del evento (la tele la tiene en su dirección).
        std::string k = http::getHeader(headers, "X-BA-Clave");
        if (k.empty() && r.contains("k") && r["k"].is_string()) k = r["k"].get<std::string>();
        const bool conocida = !k.empty() && claveDePaginaVale(eventoWeb(), k);
        superficies_.latido(r.value("tipo", ""), r.value("id", ""), r.value("que", ""), clientIp, conocida);
        http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
        return;
    }

    // --- Lo que comparten TODAS las superficies ------------------------------
    // El canal de control (canal.js). Publico y estatico: es codigo, no datos.
    if (method == "GET" && path.rfind("/comun/", 0) == 0) {
        const std::string rel = path.substr(7);
        // Los idiomas (ba::i18n, los mismos catálogos que la app): la lista de perfiles y
        // el catálogo de cada uno. Los usa comun/i18n.js.
        if (rel == "i18n/idiomas.json") {
            nlohmann::json l = nlohmann::json::array();
            for (const auto& p : ba::i18n::idiomas())
                l.push_back({{"codigo", p.codigo},
                             {"nombre", p.nombre},
                             {"rtl", p.derechaAIzquierda},
                             {"plural", p.plural},
                             {"respaldo", p.respaldo},
                             {"fuente", p.fuente},
                             {"pseudo", p.pseudo},
                             {"cobertura", ba::i18n::cobertura(p.codigo).fraccion()}});
            // El idioma del evento abierto (lo manda la app con el estado de la página del
            // evento): las páginas que no lo reciben por otro lado lo toman de acá.
            std::string evento;
            {
                std::lock_guard<std::mutex> g(eventoWebM_);
                const auto e = eventoWeb_.find("estado");
                if (e != eventoWeb_.end() && e->is_object()) evento = e->value("idioma", std::string());
            }
            // El de la interfaz de la app (Configuración → Idioma, launcher.json): lo usa el
            // tablero web, que es la misma interfaz. Se lee cada vez (no el de cuando arrancó
            // el gateway): cambiarlo en la app vale en la próxima carga de la página.
            const std::string app = ba::i18n::idiomaDeLaMaquina(ba::platform::dataRoot());
            http::sendResponse(fd, 200, "application/json",
                               nlohmann::json{{"idiomas", l}, {"evento", evento}, {"app", app}}.dump());
            return;
        }
        if (rel.rfind("i18n/", 0) == 0) {
            const std::filesystem::path dir = ba::i18n::carpetaCatalogos();
            std::error_code ec;
            // Un idioma que existe pero no tiene catálogo (el pseudo): vacío, no un error.
            const std::string archivo = rel.substr(5);
            const std::string codigo = archivo.size() > 5 ? archivo.substr(0, archivo.size() - 5) : "";
            if (!std::filesystem::exists(dir / archivo, ec) && !ba::i18n::perfil(codigo).codigo.empty()) {
                http::sendResponse(fd, 200, "application/json", R"({"mensajes":{}})");
                return;
            }
            serveStatic(fd, dir.string(), archivo);
            return;
        }
        if (!rel.empty() && !cfg_.comunWebroot.empty() && serveStatic(fd, cfg_.comunWebroot, rel)) return;
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return;
    }

    // --- El programa en vivo, para un televisor ------------------------------
    // Es la pagina del invitado sin las partes de invitado: entra por /ws con
    // un token, no publica nada y muestra lo que le baja. Estatica y sin
    // clave: el token va en la URL que le pasa la app.
    if (servirCarpeta(fd, method, path, "/cast", cfg_.castWebroot)) return;

    // --- Lo que se manda a un televisor -------------------------------------
    // Publico y de solo lectura: es una pagina que MUESTRA lo que dice la URL.
    // No lleva clave porque no hay nada que proteger (quien la abre ve lo que
    // ya se esta viendo en una pantalla de la sala) y porque el televisor no
    // tiene donde guardar una.
    if (method == "GET" && (path == "/pantalla" || path.rfind("/pantalla/", 0) == 0)) {
        if (path == "/pantalla") {
            http::sendResponse(fd, 301, "text/plain", "", "Location: /pantalla/\r\n");
            return;
        }
        std::string rel = path.size() > 10 ? path.substr(10) : std::string("index.html");
        // Una subcarpeta con barra final ("carrusel/") es su index, no un
        // directorio: sin esto, /pantalla/carrusel/ daba 404.
        if (rel.empty() || rel.back() == '/') rel += "index.html";
        // La lista de un carrusel, para la pagina que lo rota. Publica y de
        // solo lectura, como el resto de /pantalla/: es lo que ya se esta
        // viendo en una pantalla de la sala.
        // El tally: lo que A publico (ver /api/v1/tally). Publico y de solo
        // lectura, como el resto de /pantalla/.
        if (rel == "tally.json") {
            std::lock_guard<std::mutex> lock(tallyLock_);
            http::sendResponse(fd, 200, "application/json", tally_.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        if (rel == "carrusel.json") {
            const auto q = http::parseQuery(query);
            const std::string id = q.count("id") ? http::urlDecode(q.at("id")) : std::string();
            const json c = carruseles_.uno(id);
            if (c.is_null()) {
                http::sendResponse(fd, 404, "application/json",
                                   json{{"error", QT_TRANSLATE_NOOP("web/comun", "no existe ese carrusel")}}.dump());
                return;
            }
            http::sendResponse(fd, 200, "application/json", c.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        // El QR lo dibuja el servidor: asi la pagina no arrastra una
        // biblioteca de QR y anda igual en un televisor viejo.
        if (rel == "qr.svg") {
            const auto q = http::parseQuery(query);
            const std::string texto = q.count("texto") ? http::urlDecode(q.at("texto")) : std::string();
            if (texto.empty() || texto.size() > 1200) {
                http::sendResponse(fd, 400, "text/plain", traducir("gateway", "falta `texto` (o es demasiado largo)") + "\n");
                return;
            }
            http::sendResponse(fd, 200, "image/svg+xml", qrSvg(texto, query, [this]() {
                                   std::lock_guard<std::mutex> l(temaLock_);
                                   if (temaEventoCarpeta_.empty() || temaEventoLogo_.empty()) return std::string();
                                   return ba::tema::logoParaQr(
                                       std::filesystem::path(std::u8string(temaEventoCarpeta_.begin(), temaEventoCarpeta_.end())),
                                       temaEventoLogo_);
                               }));
            return;
        }
        if (!cfg_.pantallaWebroot.empty() && serveStatic(fd, cfg_.pantallaWebroot, rel)) return;
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
        return;
    }

    // --- Rotulos desde el celular -------------------------------------------
    // La pagina es estatica y no lleva datos: se sirve sin clave. Los datos
    // (que es /api/rotulos) SI la piden, para mirar y para cambiar.
    if (servirCarpeta(fd, method, path, "/rotulos", cfg_.rotulosWebroot)) return;
    if (path == "/api/rotulos") {
        // La clave hace falta para las dos cosas. Sin clave configurada, la
        // superficie no existe: es preferible que no ande a que ande abierta.
        const json req = method == "POST" ? json::parse(body, nullptr, false) : json::object();
        std::string clave;
        if (method == "GET") {
            const auto q = http::parseQuery(query);
            if (q.count("k")) clave = http::urlDecode(q.at("k"));
        } else if (req.is_object()) {
            clave = req.value("clave", std::string());
        }
        if (!claveValida(headers, clave, claves().rotulos)) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        if (method == "GET") {
            http::sendResponse(fd, 200, "application/json", rotulador_.estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        if (method == "POST") {
            if (!req.is_object() || !rotulador_.encargar(req)) {
                http::sendResponse(fd, 400, "application/json",
                                   json{{"ok", false}, {"error", QT_TRANSLATE_NOOP("web/comun", "falta id de fuente")}}.dump());
                return;
            }
            // A se los viene a llevar cuando se entera (nadie pregunta cada segundo); los
            // otros celulares ven el «pendiente».
            broadcastToHosts("rotulos", json{{"pendientes", rotulador_.pendientes()}});
            empujarASuperficies("rotulos");
            http::sendResponse(fd, 200, "application/json", rotulador_.estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
    }

    // --- La pagina del publico ----------------------------------------------
    // El que esta en la butaca, con su telefono. NO entra a la sala: no pide
    // camara ni microfono y no hay una conexion de video por persona. En un
    // salon con doscientas personas, entrar como participante seria un acople
    // garantizado y el ancho de banda tirado.
    //
    // La pagina es estatica y se sirve sin clave; los datos (/api/preguntas) SI
    // la piden.
    if (servirCarpeta(fd, method, path, "/publico", cfg_.publicoWebroot)) return;
    // El fondo del evento. Va aparte del JSON a proposito: son doscientos
    // telefonos pidiendo cada tres segundos, y una imagen repetida en cada
    // respuesta es el mismo fondo mandado mil veces. Asi va una vez y el
    // navegador la cachea.
    if (method == "GET" && path == "/api/publico-fondo") {
        std::string bytes, tipo;
        {
            std::lock_guard<std::mutex> g(publicoM_);
            bytes = fondoBytes_;
            tipo = fondoTipo_;
        }
        if (bytes.empty()) {
            http::sendResponse(fd, 404, "text/plain", traducir("gateway", "sin fondo") + "\n");
            return;
        }
        http::sendResponse(fd, 200, tipo.empty() ? "image/jpeg" : tipo, bytes,
                           "Cache-Control: max-age=300\r\n");
        return;
    }
    if (method == "GET" && path == "/api/publico-info") {
        const auto q = http::parseQuery(query);
        const std::string clave = q.count("k") ? http::urlDecode(q.at("k")) : std::string();
        if (!claveValida(headers, clave, claves().publico)) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        json info;
        bool hayFondo = false;
        {
            std::lock_guard<std::mutex> g(publicoM_);
            info = publicoInfo_;
            hayFondo = !fondoBytes_.empty();
        }
        info["ok"] = true;
        info["lectura"] = lecturaPublico(); // para /api/publico/estado (ver allí)
        if (hayFondo) info["fondo"] = "/api/publico-fondo";
        http::sendResponse(fd, 200, "application/json", info.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
        return;
    }
    // Lo que ven TODOS los teléfonos del público, igual para todos: la urna sin «mi voto» y
    // las preguntas sin las de cada uno (Preguntas::listaComun). Los teléfonos lo piden cada
    // 3 s; como no depende de quién pregunta, ba-web lo reparte de su microcaché (ver
    // BaWeb.cpp) y acá llega uno por segundo, no doscientos. Va con la LECTURA (`l`, un
    // derivado de la clave del público que da /api/publico-info) en la dirección: el
    // microcaché arma la clave con la dirección, y la clave verdadera no tiene que quedar en
    // ningún registro. La lectura solo deja leer esto; escribir sigue pidiendo la clave.
    if (method == "GET" && path == "/api/publico/estado") {
        const auto q = http::parseQuery(query);
        const std::string l = q.count("l") ? http::urlDecode(q.at("l")) : std::string();
        if (!ba::security::igualesEnTiempoConstante(l, lecturaPublico())) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        std::string cuerpo;
        {
            // Armada una vez por cambio (avisarVotacion/avisarPreguntas suben la versión).
            std::lock_guard<std::mutex> g(publicoCacheM_);
            const std::uint64_t v = publicoVersion_.load();
            if (publicoCache_.empty() || publicoCacheVersion_ != v) {
                publicoCache_ = json{{"ok", true}, {"version", v}, {"votacion", votacion_.estadoPublico("", "")},
                                     {"preguntas", preguntas_.listaComun(conNombres())}}
                                    .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
                publicoCacheVersion_ = v;
            }
            cuerpo = publicoCache_;
        }
        http::sendResponse(fd, 200, "application/json", cuerpo, "Cache-Control: no-cache\r\n");
        return;
    }
    // La urna, del lado del telefono. El `codigo` solo lo manda el que esta en
    // una votacion formal: en una encuesta no existe.
    if (path == "/api/votacion") {
        const json req = method == "POST" ? json::parse(body, nullptr, false) : json::object();
        std::string clave, quien, codigo;
        if (method == "GET") {
            const auto q = http::parseQuery(query);
            if (q.count("k")) clave = http::urlDecode(q.at("k"));
            if (q.count("yo")) quien = http::urlDecode(q.at("yo"));
            // El código de votante va en una cabecera (no en la dirección: queda en los
            // registros de cualquier servidor del camino); por la dirección, lo de antes.
            codigo = http::getHeader(headers, "X-BA-Codigo");
            if (codigo.empty() && q.count("codigo")) codigo = http::urlDecode(q.at("codigo"));
        } else if (req.is_object()) {
            clave = req.value("clave", std::string());
            quien = req.value("yo", std::string());
            codigo = req.value("codigo", std::string());
        }
        if (!claveValida(headers, clave, claves().publico)) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        if (quien.size() > 64) quien.resize(64);
        // El codigo viene de afuera y se compara contra una tabla: se recorta y
        // se pasa a mayusculas, porque el que lo tipea en el telefono lo
        // escribe como le sale.
        if (codigo.size() > 16) codigo.resize(16);
        for (char& c : codigo)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        // Sin un tope, los códigos se prueban de a miles hasta dar con el de otro.
        const bool probo = codigo.empty() || codigosProbados_.deja(clientIp, codigo, nowMs());
        if (method == "GET") {
            json e = votacion_.estadoPublico(quien, probo ? codigo : std::string());
            // Que el teléfono no diga «fijate que esté bien escrito»: el código no se miró.
            if (!probo && e.is_object()) e["demasiados"] = true;
            // Solo gasta el que no es de nadie: quien ya votó, o no puede votar esto, no está probando.
            if (!codigo.empty() && probo && e.contains("puedeVotar") && e["puedeVotar"] == false && !votacion_.conoce(codigo) && !codigoDelPadron(codigo))
                codigosProbados_.anotar(clientIp, codigo, nowMs());
            http::sendResponse(
                fd, 200, "application/json",
                json{{"ok", true}, {"votacion", e}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        if (method == "POST") {
            const int opcion = req.is_object() && req.contains("opcion") && req["opcion"].is_number_integer()
                                   ? req["opcion"].get<int>()
                                   : -1;
            // Cuál de sus boletas, si trae poderes; sin decirlo, todas iguales.
            const int boleta = req.is_object() && req.contains("boleta") && req["boleta"].is_number_integer()
                                   ? req["boleta"].get<int>()
                                   : -1;
            // Mejor por su id que por su lugar en la lista: si llegó alguien, la lista se corre.
            std::string boletaId = req.is_object() && req.contains("boletaId") && req["boletaId"].is_string()
                                       ? req["boletaId"].get<std::string>()
                                       : std::string();
            if (boletaId.size() > 80) boletaId.clear();
            const std::string motivo = probo ? votacion_.votar(quien, codigo, opcion, boleta, boletaId)
                                             : std::string(QT_TRANSLATE_NOOP("web/comun", "Desde esta red se probaron demasiados códigos. Probá de nuevo en unos segundos; si sigue, pedile ayuda a la mesa."));
            if (probo && std::string(Votacion::codigoDeMotivo(motivo)) == "codigo_invalido" && !codigoDelPadron(codigo)) codigosProbados_.anotar(clientIp, codigo, nowMs());
            if (motivo.empty()) avisarVotacion(); // a A, que guarda la urna
            http::sendResponse(fd, 200, "application/json",
                               json{{"ok", motivo.empty()},
                                    {"error", motivo},
                                    {"error_codigo", probo ? Votacion::codigoDeMotivo(motivo) : "despues"},
                                    {"votacion", votacion_.estadoPublico(quien, codigo)}}
                                   .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
    }
    // Escanear la invitacion acredita. El QR lleva el codigo de la persona, y
    // el que llega no tiene que hacer nada mas que mirarlo con el telefono.
    if (method == "POST" && path == "/api/acreditar") {
        const json req = json::parse(body, nullptr, false);
        const std::string clave = req.is_object() ? req.value("clave", std::string()) : "";
        if (!claveValida(headers, clave, claves().publico)) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        std::string codigo = req.value("codigo", std::string());
        if (codigo.size() > 16) codigo.resize(16);
        for (char& c : codigo)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (codigo.empty()) {
            http::sendResponse(fd, 400, "application/json",
                               json{{"ok", false}, {"error", QT_TRANSLATE_NOOP("web/comun", "sin código")}}.dump());
            return;
        }
        // Donde la llegada la anota la mesa, el QR no acredita: sirve para entrar y para votar.
        if (!ba::ajustes::siNoDeLaVersion("evento.acreditarseSolo")) {
            http::sendResponse(fd, 200, "application/json", R"({"ok":false,"error_codigo":"mesa"})");
            return;
        }
        if (!acreditadosPorIp_.deja(clientIp, codigo, nowMs())) {
            http::sendResponse(fd, 429, "application/json", R"({"ok":false,"error_codigo":"despues"})");
            return;
        }
        if (!codigoDelPadron(codigo)) acreditadosPorIp_.anotar(clientIp, codigo, nowMs());
        {
            std::lock_guard<std::mutex> g(publicoM_);
            // Tope: el buzon no puede crecer sin fin si A no viene a vaciarlo.
            // Repetido no molesta —acreditar dos veces no mueve la hora— pero
            // tampoco hace falta guardarlo dos veces.
            if (acreditaciones_.size() < 500 &&
                std::find(acreditaciones_.begin(), acreditaciones_.end(), codigo) == acreditaciones_.end())
                acreditaciones_.push_back(codigo);
        }
        // A se las viene a llevar cuando se entera (nadie pregunta cada dos segundos).
        broadcastToHosts("acreditacion", json::object());
        // Se contesta que si SIEMPRE: decirle «no se» al que acaba de llegar no le sirve, y al que
        // prueba codigos le diria cuales existen.
        // Si el codigo no esta en el padron, A lo avisa del lado del operador.
        http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
        return;
    }
    // Inscribirse desde la página del evento. Los datos van al buzón que vacía A (el padrón es de
    // A) y no se devuelven nunca: tampoco se dice si alguien ya estaba anotado.
    if (method == "POST" && path == "/api/v1/evento/inscripcion") {
        const json req = json::parse(body, nullptr, false);
        const json e = eventoWeb();
        const json ins = e.value("estado", json::object()).value("inscripcion", json());
        const auto no = [&](int codigo, const char* cual) {
            http::sendResponse(fd, codigo, "application/json", json{{"ok", false}, {"error_codigo", cual}}.dump(), "Cache-Control: no-store\r\n");
        };
        if (!eventoWebActivo() || !ins.is_object() || !ins.value("abierta", false)) return no(409, "cerrada");
        if (eventoTieneReservado(e) && !eventoReservaParte(e) && !claveDePaginaVale(e, http::getHeader(headers, "X-BA-Pagina"))) return no(403, "clave");
        const auto campo = [&req](const char* k, std::size_t tope) {
            std::string v = req.is_object() && req.contains(k) && req[k].is_string() ? req[k].get<std::string>() : std::string();
            for (char& c : v)
                if (static_cast<unsigned char>(c) < 0x20) c = ' ';
            const auto a = v.find_first_not_of(' '), b = v.find_last_not_of(' ');
            v = a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
            return v.size() > tope ? std::string() : v;
        };
        const std::string nombre = campo("nombre", 160), correo = campo("correo", 200);
        const auto arroba = correo.find('@');
        if (nombre.empty()) return no(400, "nombre");
        if (arroba == std::string::npos || arroba == 0 || correo.find('.', arroba) == std::string::npos || correo.find(' ') != std::string::npos)
            return no(400, "correo");
        {
            std::lock_guard<std::mutex> g(publicoM_);
            // Un tope por dirección (una escuela entera sale por una sola, así que es holgado) y
            // otro del buzón, por si A no viene a vaciarlo.
            const std::int64_t ahora = nowMs();
            for (auto it = inscripcionesPorIp_.begin(); it != inscripcionesPorIp_.end();)
                it = ahora - it->second.second > 600000 ? inscripcionesPorIp_.erase(it) : std::next(it);
            auto& [cuantas, desde] = inscripcionesPorIp_[clientIp];
            if (cuantas == 0) desde = ahora;
            if (cuantas >= 60 || inscripciones_.size() >= 500) return no(429, "despues");
            ++cuantas;
            inscripciones_.push_back({{"nombre", nombre}, {"correo", correo}});
        }
        broadcastToHosts("inscripcion", json::object());
        http::sendResponse(fd, 200, "application/json", R"({"ok":true})", "Cache-Control: no-store\r\n");
        return;
    }
    if (path == "/api/preguntas") {
        const json req = method == "POST" ? json::parse(body, nullptr, false) : json::object();
        std::string clave;
        std::string quien;
        if (method == "GET") {
            const auto q = http::parseQuery(query);
            if (q.count("k")) clave = http::urlDecode(q.at("k"));
            if (q.count("yo")) quien = http::urlDecode(q.at("yo"));
        } else if (req.is_object()) {
            clave = req.value("clave", std::string());
            quien = req.value("yo", std::string());
        }
        if (!claveValida(headers, clave, claves().publico)) {
            http::sendResponse(fd, 403, "application/json", R"({"ok":false,"error":"clave"})");
            return;
        }
        // `yo` lo inventa el navegador y se guarda en el telefono. NO es
        // identidad: sirve para que cada uno vea las suyas y para que un toque
        // repetido no sume diez votos. Se recorta porque viene de afuera.
        if (quien.size() > 64) quien.resize(64);
        if (method == "GET") {
            http::sendResponse(fd, 200, "application/json",
                               json{{"ok", true},
                                    {"preguntas", preguntas_.listaPublica(quien, conNombres())},
                                    {"recuento", preguntas_.recuento()}}
                                   .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
        if (method == "POST") {
            if (!req.is_object()) {
                http::sendResponse(fd, 400, "application/json", R"({"ok":false,"error":"json"})");
                return;
            }
            if (req.contains("votar")) {
                const bool sumo = preguntas_.votar(req["votar"].get<std::string>(), quien);
                if (sumo) avisarPreguntas();
                http::sendResponse(fd, 200, "application/json",
                                   json{{"ok", sumo}, {"preguntas", preguntas_.listaPublica(quien, conNombres())}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
                return;
            }
            const std::string id =
                preguntas_.preguntar(req.value("nombre", std::string()), req.value("texto", std::string()),
                                     "publico", quien, nowMs());
            if (id.empty()) {
                http::sendResponse(fd, 400, "application/json",
                                   json{{"ok", false},
                                        {"error", QT_TRANSLATE_NOOP("web/comun", "la pregunta está vacía")},
                                        {"error_codigo", "vacia"}}
                                       .dump());
                return;
            }
            avisarPreguntas();
            http::sendResponse(
                fd, 200, "application/json",
                json{{"ok", true}, {"id", id}, {"preguntas", preguntas_.listaPublica(quien, conNombres())}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            return;
        }
    }

    if (servirCarpeta(fd, method, path, "/board", cfg_.boardWebroot)) return;
    if (!path.empty() && path[0] == '/' && method == "GET") {
        if (serveStatic(fd, cfg_.webroot, path.substr(1))) return;
    }
    http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
}

bool SignalingServer::servirCarpeta(long long fd, const std::string& method, const std::string& path,
                                    const std::string& prefijo, const std::string& webroot) {
    if (method != "GET" || (path != prefijo && path.rfind(prefijo + "/", 0) != 0)) return false;
    // Sin la barra final, el navegador resuelve "app.js" y "style.css" contra la RAIZ, y
    // ahi vive la app del invitado: la pagina sale con el codigo equivocado y sin decir
    // nada. Se redirige, como hace cualquier servidor con un directorio.
    if (path == prefijo) {
        http::sendResponse(fd, 301, "text/plain", "", "Location: " + prefijo + "/\r\n");
        return true;
    }
    std::string rel = path.substr(prefijo.size() + 1);
    if (rel.empty()) rel = "index.html";
    if (!webroot.empty() && serveStatic(fd, webroot, rel)) return true;
    http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
    return true;
}

bool SignalingServer::serveStatic(long long fd, const std::string& root, const std::string& relPath) {
    // El mismo servidor de archivos que los bordes (borde::servir: sin salirse de la carpeta,
    // por canonicalización). `no-cache` NO quiere decir «no guardes»: quiere decir «preguntá
    // antes de usar lo guardado». Sin esto el navegador decide solo cuanto se queda con un
    // archivo, y como los nombres no llevan version, un telefono se queda con el app.js de la
    // actualizacion anterior y lo arreglado no aparece.
    return borde::servir(fd, root, relPath, "Cache-Control: no-cache\r\n");
}

void SignalingServer::apiJoin(long long fd, const std::string& body, std::uint32_t clientIp) {
    const json req = json::parse(body, nullptr, false);
    // La credencial de la prueba de sala (PruebaSala.hpp): muchos participantes desde
    // pocas IP (el probador), así que no pasa por el tope de intentos por IP. Es larga y
    // aleatoria y vence sola: no hay qué adivinar.
    const bool deUnaPrueba = req.is_object() && req.value("pin", std::string()).size() >= 16 &&
                             prueba_.credencialValida(req.value("pin", std::string()), nowMs());
    // Rate-limit por IP ANTES de tocar el validador de PIN.
    if (!deUnaPrueba && !ipAttemptAllowed(clientIp)) {
        http::sendResponse(fd, 429, "application/json", R"({"ok":false,"error":"rate"})");
        return;
    }
    if (!req.is_object()) {
        http::sendResponse(fd, 400, "application/json", R"({"ok":false,"error":"json"})");
        return;
    }
    const std::string room = req.value("room", cfg_.room);
    const std::string pin = req.value("pin", "");
    if (room_.snapshot().value("locked", false)) {
        http::sendResponse(fd, 423, "application/json", R"({"ok":false,"error":"locked"})");
        return;
    }
    if (deUnaPrueba) {
        const std::string token = auth_.issueConfiado(room);
        if (token.empty()) {
            http::sendResponse(fd, 503, "application/json", R"({"ok":false,"error":"pin"})");
            return;
        }
        // Así el /ws lo reconoce: entra sin lobby y marcado «prueba».
        prueba_.anotarToken(token, nowMs(), nowMs() + static_cast<int64_t>(auth_.ttlSec()) * 1000);
        // Y la máquina que los genera no queda frenada por el tope de conexiones por IP.
        prueba_.anotarIp(clientIp);
        const json resp{{"ok", true},
                        {"token", token},
                        {"room", room},
                        {"maxGuests", cfg_.maxGuests},
                        {"ttlSec", auth_.ttlSec()},
                        {"maxUploadBytes", shares_.maxBytes()},
                        {"prueba", true}};
        http::sendResponse(fd, 200, "application/json", resp.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
        return;
    }
    const std::string token = auth_.issue(room, pin);
    if (token.empty()) {
        ipRecordFailure(clientIp);
        http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"pin"})");
        return;
    }
    ipRecordSuccess(clientIp);
    // El slot ya no se reserva aca: se asigna al ADMITIR (el lobby decide).
    const json resp{{"ok", true},
                    {"token", token},
                    {"room", room},
                    {"maxGuests", cfg_.maxGuests},
                    {"ttlSec", auth_.ttlSec()},
                    {"maxUploadBytes", shares_.maxBytes()}};
    http::sendResponse(fd, 200, "application/json", resp.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

void SignalingServer::apiVerify(long long fd, const std::string& query) {
    const auto q = http::parseQuery(query);
    const std::string token = q.count("token") ? http::urlDecode(q.at("token")) : "";
    const std::string room = q.count("room") ? http::urlDecode(q.at("room")) : cfg_.room;
    const int code = auth_.verify(token, room);
    if (code == 0) {
        http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
    } else {
        http::sendResponse(fd, 401, "application/json", json{{"ok", false}, {"code", code}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    }
}

void SignalingServer::apiUpload(long long fd, const std::string& headers, const std::string& query) {
    Room::Participant who;
    if (!room_.admittedByKey(http::getHeader(headers, "X-BA-Key"), who)) {
        http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"auth"})");
        return;
    }
    if (static_cast<int>(room_.sharesOf(who.id).size()) >= cfg_.maxSharesPerGuest) {
        http::sendResponse(fd, 429, "application/json", R"({"ok":false,"error":"quota"})");
        return;
    }
    const long long total = http::parseLong(http::getHeader(headers, "Content-Length"), -1);
    if (total <= 0) {
        http::sendResponse(fd, 411, "application/json", R"({"ok":false,"error":"length"})");
        return;
    }
    if (static_cast<uint64_t>(total) > shares_.maxBytes()) {
        http::sendResponse(fd, 413, "application/json", R"({"ok":false,"error":"too_large"})");
        return;
    }
    // Una subida grande tarda: el timeout es por recv (sin datos 60 s = cortar).
    http::setSocketTimeout(fd, ba::ajustes::sAMs("room.subidaTimeoutS", 60));
    const auto res = shares_.save(static_cast<uint64_t>(total),
                                  [fd](uint8_t* buf, size_t n) { return http::recvSome(fd, buf, n); });
    if (res.err == ShareStore::kUnsupported) {
        http::sendResponse(fd, 415, "application/json", R"({"ok":false,"error":"type"})");
        return;
    }
    if (res.err != ShareStore::kOk) {
        log_.warn(llenar(traducir("gateway", "archivos: subida fallida de %1 (código %2)"), {who.id, std::to_string(res.err)}),
                  -1);
        http::sendResponse(fd, res.err == ShareStore::kTooLarge ? 413 : 400, "application/json",
                           R"({"ok":false,"error":"io"})");
        return;
    }
    const auto q = http::parseQuery(query);
    Room::Share s;
    s.participantId = who.id;
    s.name = Room::cleanName(q.count("name") ? http::urlDecode(q.at("name")) : std::string("archivo"));
    s.kind = res.kind.kind;
    s.mime = res.kind.mime;
    {
        const std::u8string u = res.path.u8string();
        s.path.assign(u.begin(), u.end());
    }
    s.bytes = res.bytes;
    const std::string id = room_.addShare(s, nowMs());
    log_.info(llenar(traducir("gateway", "archivos: %1 compartio '%2' (%3, %4 bytes)"),
                     {who.name, s.name, s.mime, std::to_string(res.bytes)}));
    http::sendResponse(fd, 201, "application/json", json{{"ok", true}, {"id", id}, {"kind", s.kind}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

// ============================================================================
// Oradores: fotos de las tarjetas y tablero de solo lectura
// ============================================================================

void SignalingServer::apiAvatarUpload(long long fd, const std::string& headers, const std::string& body) {
    // Cualquiera de la sala (tambien el lobby): la tarjeta lo muestra antes de
    // que hable. Solo JPEG chico: lo arma el navegador con un canvas.
    Room::Participant who;
    if (!room_.byKey(http::getHeader(headers, "X-BA-Key"), who)) {
        http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"auth"})");
        return;
    }
    constexpr size_t kMaxAvatar = 64 * 1024;
    const bool jpeg = body.size() >= 4 && static_cast<uint8_t>(body[0]) == 0xFF &&
                      static_cast<uint8_t>(body[1]) == 0xD8 && static_cast<uint8_t>(body[2]) == 0xFF;
    if (!jpeg || body.size() > kMaxAvatar) {
        http::sendResponse(fd, body.size() > kMaxAvatar ? 413 : 415, "application/json",
                           R"({"ok":false,"error":"type"})");
        return;
    }
    bool nueva = false;
    {
        std::lock_guard<std::mutex> lock(avatarsLock_);
        nueva = avatars_[who.id] != body;
        avatars_[who.id] = body;
        // Limpieza perezosa: las fotos de quien ya no esta en la sala.
        for (auto it = avatars_.begin(); it != avatars_.end();) {
            Room::Participant p;
            it = room_.participant(it->first, p) ? std::next(it) : avatars_.erase(it);
        }
    }
    room_.setHasAvatar(who.id);
    // La app la va a buscar cuando cambió (el navegador la renueva cada tanto, igual).
    if (nueva) broadcastToHosts("avatar", json{{"id", who.id}});
    http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
}

std::string SignalingServer::avatarOf(const std::string& id) {
    std::lock_guard<std::mutex> lock(avatarsLock_);
    const auto it = avatars_.find(id);
    if (it == avatars_.end()) return {};
    Room::Participant p;
    if (!room_.participant(id, p)) {
        avatars_.erase(it);
        return {};
    }
    return it->second;
}

void SignalingServer::sendAvatar(long long fd, const std::string& id) {
    const std::string img = avatarOf(id);
    if (img.empty()) {
        http::sendResponse(fd, 404, "text/plain", traducir("gateway", "sin foto") + "\n");
        return;
    }
    http::sendResponse(fd, 200, "image/jpeg", img, "Cache-Control: private, max-age=10\r\n");
}

void SignalingServer::apiBoard(long long fd, const std::string& method, const std::string& path,
                               const std::string& query, const std::string& headers,
                               const std::string& body) {
    // Clave del evento (ver Claves): la muestra la consola del operador (enlace/QR
    // del tablero). Comparacion en tiempo constante.
    const auto q = http::parseQuery(query);
    std::string key = http::getHeader(headers, "X-BA-Board");
    if (key.empty() && q.count("k")) key = http::urlDecode(q.at("k"));
    if (!claveValida(headers, key, claves().tablero)) {
        http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"auth"})");
        return;
    }
    if (path == "/api/v1/board/view" && method == "POST") {
        apiView(fd, body, true);
        return;
    }
    static const std::string kView = "/api/v1/board/view/";
    if (path.rfind(kView, 0) == 0) {
        apiViewAction(fd, method, path.substr(kView.size()), true);
        return;
    }
    if (method != "GET") {
        http::sendResponse(fd, 405, "application/json", R"({"ok":false,"error":"method"})");
        return;
    }
    if (path == "/api/v1/board") {
        http::sendResponse(fd, 200, "application/json", room_.boardSnapshot(nowMs()).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                           "Cache-Control: no-store\r\n");
        return;
    }
    static const std::string kAv = "/api/v1/board/avatar/";
    if (path.rfind(kAv, 0) == 0) {
        sendAvatar(fd, path.substr(kAv.size()));
        return;
    }
    http::sendResponse(fd, 404, "text/plain", traducir("gateway", "no encontrado") + "\n");
}

// ============================================================================
// Espectadores: video en vivo de los participantes para las vistas web
// ============================================================================

std::string SignalingServer::publicSdp(const std::string& sdp) const {
    std::string out;
    size_t pos = 0;
    while (pos < sdp.size()) {
        size_t eol = sdp.find('\n', pos);
        if (eol == std::string::npos) eol = sdp.size();
        std::string line = sdp.substr(pos, eol - pos + (eol < sdp.size() ? 1 : 0));
        pos = eol + 1;
        if (line.rfind("a=candidate:", 0) == 0) {
            std::string cand = line.substr(2);
            while (!cand.empty() && (cand.back() == '\n' || cand.back() == '\r'))
                cand.pop_back();
            const std::string rewritten = publicCandidate(cand);
            if (rewritten.empty()) continue; // loopback sin tunel: no le sirve a nadie
            line = "a=" + rewritten + "\r\n";
        }
        out += line;
    }
    return out;
}

void SignalingServer::apiView(long long fd, const std::string& body, bool board) {
    const json req = json::parse(body, nullptr, false);
    if (!req.is_object() || !req.contains("participant") || !req["participant"].is_string() ||
        !req.contains("sdp") || !req["sdp"].is_string()) {
        http::sendResponse(fd, 400, "application/json", R"({"ok":false,"error":"json"})");
        return;
    }
    const std::string pid = req["participant"].get<std::string>();
    const bool screen = req.contains("kind") && req["kind"] == "screen";
    if (board) {
        // El tablero solo ve a los oradores de la fila: nunca el lobby.
        const json order = room_.snapshot().value("order", json::array());
        if (std::find(order.begin(), order.end(), json(pid)) == order.end()) {
            http::sendResponse(fd, 404, "application/json", R"({"ok":false,"error":"not_found"})");
            return;
        }
    }
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it != sessionOf_.end()) idx = it->second;
    }
    if (idx == 0) {
        // Todavia sin medios (o sin lugar para publicar): la vista reintenta.
        http::sendResponse(fd, 409, "application/json", R"({"ok":false,"error":"no_media"})");
        return;
    }
    std::string answer;
    const int viewer = hub_.openViewer(idx, screen, req["sdp"].get<std::string>(), answer);
    if (viewer <= 0) {
        http::sendResponse(fd, 503, "application/json", R"({"ok":false,"error":"unavailable"})");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(viewersLock_);
        viewerOwners_[viewer] = board;
    }
    if (!screen) revisarCapas(pid); // se le reenvía la alta: que llegue
    http::sendResponse(fd, 200, "application/json",
                       json{{"ok", true}, {"viewer", viewer}, {"sdp", publicSdp(answer)}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

void SignalingServer::apiViewAction(long long fd, const std::string& method, const std::string& rest,
                                    bool board) {
    const size_t slash = rest.find('/');
    const int viewer = std::atoi(rest.substr(0, slash).c_str());
    const std::string action = slash == std::string::npos ? "" : rest.substr(slash + 1);
    bool owned = false;
    {
        std::lock_guard<std::mutex> lock(viewersLock_);
        const auto it = viewerOwners_.find(viewer);
        // El tablero solo toca sus propios espectadores; el operador, todos.
        owned = it != viewerOwners_.end() && (!board || it->second);
        if (owned && method == "DELETE" && action.empty()) viewerOwners_.erase(it);
    }
    if (!owned) {
        http::sendResponse(fd, 404, "application/json", R"({"ok":false,"error":"not_found"})");
        return;
    }
    if (method == "DELETE" && action.empty()) {
        hub_.closeViewer(viewer);
        revisarCapasTodas(); // sin ese espectador quizá ya no hace falta la alta
    } else if (method == "POST" && action == "keyframe") {
        hub_.requestKeyFrame(viewer);
    } else {
        http::sendResponse(fd, 404, "application/json", R"({"ok":false,"error":"route"})");
        return;
    }
    http::sendResponse(fd, 200, "application/json", R"({"ok":true})");
}

// ============================================================================
// WebSocket de sala
// ============================================================================

bool SignalingServer::esPantalla(const std::string& pid) const {
    std::lock_guard<std::mutex> lock(pantallasLock_);
    return pantallas_.find(pid) != pantallas_.end();
}

std::string SignalingServer::altaPantalla(std::string& claveOut, int canal, const std::string& salida) {
    std::string hex, clave;
    if (!ba::security::randomSecretHex(16, hex)) return {};
    if (!ba::security::randomSecretHex(16, clave)) return {};
    // Prefijo propio: los participantes de la sala son "p"+hex, asi que un id
    // de pantalla no puede chocar con uno de invitado ni pasar por tal.
    const std::string id = "pantalla-" + hex.substr(0, 12);
    std::lock_guard<std::mutex> lock(pantallasLock_);
    // Se limpian las que hace rato que no vuelven. Se hace aca (y no con un
    // temporizador) porque es el unico momento en que la tabla crece.
    const std::int64_t ahora = nowMs();
    for (auto it = pantallas_.begin(); it != pantallas_.end();)
        it = (it->second.sueltaMs != 0 && ahora - it->second.sueltaMs > kPantallaTtlMs()) ? pantallas_.erase(it)
                                                                                        : std::next(it);
    // Con la tabla llena, se desaloja a la que hace mas que esta suelta. Una
    // conectada no se toca: esa esta mostrando algo ahora mismo.
    while (pantallas_.size() >= kMaxPantallas()) {
        auto peor = pantallas_.end();
        for (auto it = pantallas_.begin(); it != pantallas_.end(); ++it)
            if (it->second.sueltaMs != 0 &&
                (peor == pantallas_.end() || it->second.sueltaMs < peor->second.sueltaMs))
                peor = it;
        if (peor == pantallas_.end()) return {}; // todas conectadas: no hay lugar
        pantallas_.erase(peor);
    }
    pantallas_[id] = Pantalla{clave, canal, salida, 0};
    claveOut = clave;
    return id;
}

std::string SignalingServer::claveDePantalla(const std::string& pid) const {
    std::lock_guard<std::mutex> lock(pantallasLock_);
    const auto it = pantallas_.find(pid);
    return it == pantallas_.end() ? std::string() : it->second.clave;
}

MediaRoute SignalingServer::rutaDePantalla(const std::string& pid) const {
    std::lock_guard<std::mutex> lock(pantallasLock_);
    const auto it = pantallas_.find(pid);
    if (it == pantallas_.end()) return MediaRoute::deSalida({});
    return it->second.canal >= 0 ? MediaRoute::escena(it->second.canal) : MediaRoute::deSalida(it->second.salida);
}

bool SignalingServer::reengancharPantalla(const std::string& pid, const std::string& clave, int canal,
                                          const std::string& salida) {
    if (pid.empty() || clave.empty()) return false;
    std::lock_guard<std::mutex> lock(pantallasLock_);
    const auto it = pantallas_.find(pid);
    if (it == pantallas_.end()) return false;
    if (!ba::security::igualesEnTiempoConstante(clave, it->second.clave)) return false;
    it->second.sueltaMs = 0;
    it->second.canal = canal;
    it->second.salida = salida;
    return true;
}

void SignalingServer::bajaPantalla(const std::string& pid) {
    std::lock_guard<std::mutex> lock(pantallasLock_);
    const auto it = pantallas_.find(pid);
    // No se borra: se marca suelta, para que pueda volver con su clave.
    if (it != pantallas_.end()) it->second.sueltaMs = nowMs();
}

/// Un offer es de solo recepcion si NINGUNA de sus pistas sube. En SDP eso se
/// lee en cada seccion "m=": recvonly o inactive esta bien; sendonly, sendrecv
/// o que no diga nada (el valor por omision es sendrecv) NO.
///
/// Se mira el SDP y no lo que prometa el cliente porque el token de ingreso lo
/// puede tener cualquiera: alcanza con abrir la URL del televisor en otra
/// maquina. Lo que garantiza que una pantalla no sea un microfono abierto en
/// la sala es esto.
bool SignalingServer::soloRecibe(const std::string& sdp) {
    bool enSeccion = false;
    bool direccionVista = false;
    bool hayMedios = false;
    size_t pos = 0;
    while (pos < sdp.size()) {
        size_t fin = sdp.find('\n', pos);
        std::string linea = sdp.substr(pos, fin == std::string::npos ? std::string::npos : fin - pos);
        pos = fin == std::string::npos ? sdp.size() : fin + 1;
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        if (linea.rfind("m=", 0) == 0) {
            // La seccion anterior tenia que haber declarado su direccion.
            if (enSeccion && !direccionVista) return false;
            enSeccion = true;
            direccionVista = false;
            // Solo importan audio y video: los canales de datos no llevan medios.
            hayMedios = linea.rfind("m=audio", 0) == 0 || linea.rfind("m=video", 0) == 0;
            if (!hayMedios) direccionVista = true; // no se le exige direccion
            continue;
        }
        if (!enSeccion || !hayMedios) continue;
        if (linea == "a=recvonly" || linea == "a=inactive") {
            direccionVista = true;
        } else if (linea == "a=sendrecv" || linea == "a=sendonly") {
            return false;
        }
    }
    return !enSeccion || direccionVista;
}

std::string SignalingServer::wsOpen(long long fd, const std::string& query, const json& primero, std::uint32_t clientIp) {
    // El rol va en la dirección (?superficie, ?pantalla; sin nada, un invitado); todo lo
    // demás (el token, la clave, el id) en el primer mensaje: nada secreto en la dirección,
    // que queda en los registros (docs/arquitectura/06-canal-web.md).
    const auto q = http::parseQuery(query);
    const auto arg = [&](const char* k) -> std::string {
        if (!primero.contains(k)) return {};
        const json& v = primero[k];
        if (v.is_string()) return v.get<std::string>();
        if (v.is_number_integer()) return std::to_string(v.get<long long>());
        return {};
    };
    const auto bien = [&] { http::writeWsFrame(fd, 0x1, canal::texto(json{{"type", "auth"}, {"ok", true}})); };

    // UNA SUPERFICIE del aparato (una pantalla, un carrusel, el teleprompter,
    // los rotulos). Lo que hace por este canal es DECIR que esta viva y que
    // muestra, y recibir ordenes de que mostrar. No lee ni toca nada de la sala.
    // Las que muestran algo reservado (los rótulos, la corrección, el tablero)
    // dicen la clave del evento (`k`).
    if (q.count("superficie")) {
        const std::string tipo = arg("tipo");
        if (tipo.empty() || tipo.size() > 32) {
            canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "Mensaje inválido."), "mensaje");
            return {};
        }
        if (const std::string k = claveDeSuperficie(tipo); !k.empty() && !ba::security::igualesEnTiempoConstante(arg("k"), k)) {
            // Se cambió de evento (esta página ya no vale) o la sala todavía no tiene las
            // claves del evento: la página vuelve a probar sola, con espera creciente.
            canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "La clave de esta página no es la del evento abierto."), "clave_mal");
            return {};
        }
        // El id lo elige la pagina y lo guarda: asi recargarse no la hace
        // aparecer como una superficie nueva.
        std::string id = arg("id");
        if (id.empty() || id.size() > 64) {
            std::string hex;
            if (!ba::security::randomSecretHex(8, hex)) return {};
            id = "sup-" + hex;
        }
        const std::string pid = "superficie:" + id;
        // Lo que la página dice de sí (el teleprompter: cuál, qué vista y su nombre).
        json extra = json::object();
        for (const char* k : {"p", "vista", "nombre"})
            if (!arg(k).empty()) extra[k] = arg(k).substr(0, 64);
        // Conocida: dijo una clave del evento (la de su tipo, o la de la página, que es la que
        // tienen las teles en su dirección). Una desconocida no se hace pasar por ella.
        const std::string kDicha = arg("k");
        const bool conocida = !kDicha.empty() && (!claveDeSuperficie(tipo).empty() || claveDePaginaVale(eventoWeb(), kDicha));
        bien();
        superficies_.conectar(pid, tipo, id, clientIp, extra, conocida);
        log_.info(llenar(traducir("gateway", "ws: superficie %1 (%2) conectada"), {tipo, id}));
        return pid;
    }

    // Una PANTALLA entra por su propia puerta: mismo token, pero no se
    // conecta a la sala. Se resuelve antes que nada para que ninguna de las
    // ramas de invitado la toque.
    if (q.count("pantalla")) {
        // Dos formas de entrar: token de ingreso (la primera vez) o reenganche
        // con la clave que se le dio en el "hello". El token es de UN SOLO
        // USO, asi que sin el reenganche una pantalla que pierde la conexion
        // no podria volver jamas.
        const bool vuelve = !arg("resume").empty();
        // `canal`: la escena que muestra (BA.Escena.<k>, la elige la app al
        // pedir el enlace); sin él, el programa. `salida`: de qué salida es ese
        // programa (sin ella, o si no existe, la por omisión).
        int canal = -1;
        if (!arg("canal").empty()) {
            try {
                canal = std::stoi(arg("canal"));
            } catch (...) {
                canal = -1;
            }
            if (canal < 0 || canal >= ba::ipc::kCanalesEscena) canal = -1;
        }
        const std::string salida = canal < 0 && ba::ipc::idDeSalidaValido(arg("salida")) ? arg("salida") : std::string();
        if (vuelve) {
            if (!reengancharPantalla(arg("resume"), arg("key"), canal, salida)) {
                canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "Esta pantalla ya no tiene lugar: se vuelve a abrir desde la app."),
                                "sesion");
                return {};
            }
        } else {
            const std::string room = arg("room").empty() ? cfg_.room : arg("room");
            if (auth_.redeem(arg("token"), room) != 0) {
                canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "El enlace de esta pantalla ya se usó o venció."), "token");
                return {};
            }
        }
        std::string id = arg("resume"), clave;
        if (!vuelve) {
            id = altaPantalla(clave, canal, salida);
            if (id.empty()) {
                canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "No hay lugar para otra pantalla."), "lleno");
                return {};
            }
        }
        bien();
        if (canal >= 0)
            log_.info(llenar(vuelve ? traducir("gateway", "ws: pantalla %1 volvio (solo mira, escena del canal %2)")
                                    : traducir("gateway", "ws: pantalla %1 conectada (solo mira, escena del canal %2)"),
                             {id, std::to_string(canal)}));
        else if (!salida.empty())
            log_.info(llenar(vuelve ? traducir("gateway", "ws: pantalla %1 volvio (solo mira, salida %2)")
                                    : traducir("gateway", "ws: pantalla %1 conectada (solo mira, salida %2)"),
                             {id, salida}));
        else
            log_.info(llenar(vuelve ? traducir("gateway", "ws: pantalla %1 volvio (solo mira)")
                                    : traducir("gateway", "ws: pantalla %1 conectada (solo mira)"),
                             {id}));
        return id;
    }

    // Un INVITADO. Dos formas de entrar: token nuevo (entra al lobby) o reenganche
    // con la clave que la sala le dio al participante en su "hello".
    if (!arg("resume").empty()) {
        const std::string pid = arg("resume");
        Room::Participant p;
        if (!room_.participant(pid, p) || !ba::security::igualesEnTiempoConstante(arg("key"), p.key)) {
            canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "Pasó demasiado tiempo desconectado. Volvé a entrar."), "sesion");
            return {};
        }
        // Se registra ANTES de reenganchar para que el "hello" le llegue.
        const uint64_t gen = registerConn(pid, fd);
        sendToGuest(pid, json{{"type", "auth"}, {"ok", true}});
        if (room_.resume(pid, arg("key"), nowMs()) != Room::kOk) {
            unregisterConn(pid, gen);
            http::writeWsFrame(fd, 0x8, "");
            return {};
        }
        log_.info(llenar(traducir("gateway", "ws: %1 reenganchado"), {pid}));
        static ba::diag::Contador& reconexiones = ba::diag::Metricas::proceso().contador(
            "ba_invitados_reconexiones_total", QT_TRANSLATE_NOOP("metricas", "Invitados que se cortaron y volvieron a su lugar")); // F4-01
        reconexiones.sumar();
        return pid;
    }
    const std::string room = arg("room").empty() ? cfg_.room : arg("room");
    // Se CANJEA el token (un solo uso): un replay dentro del TTL se rechaza.
    if (const int vcode = auth_.redeem(arg("token"), room); vcode != 0) {
        log_.warn(llenar(traducir("gateway", "ws: token inválido (code=%1)"), {std::to_string(vcode)}), vcode);
        canal::rechazar(fd, QT_TRANSLATE_NOOP("web/comun", "El ingreso venció. Volvé a intentarlo."), "token");
        return {};
    }

    // Alta: el id se elige ACA para registrar la conexion antes de entrar a
    // la sala; asi el "hello" (y un "admitted" inmediato si el lobby esta
    // apagado) ya encuentran por donde salir.
    std::string hex;
    if (!ba::security::randomSecretHex(16, hex)) {
        http::writeWsFrame(fd, 0x8, "");
        return {};
    }
    const std::string newId = "p" + hex.substr(0, 12);
    // ¿Su token salió de la credencial de la prueba de sala? Entonces es «de prueba».
    const bool dePrueba = prueba_.tomarToken(arg("token"), nowMs());
    if (dePrueba) prueba_.anotarParticipante(newId);
    const uint64_t gen = registerConn(newId, fd);
    sendToGuest(newId, json{{"type", "auth"}, {"ok", true}});
    const Room::Joined j =
        room_.connect(arg("name"), ipText(clientIp), nowMs(), newId, arg("info"), arg("contact"), dePrueba, arg("marca"));
    if (j.err != Room::kOk) {
        if (dePrueba) prueba_.olvidarParticipante(newId);
        unregisterConn(newId, gen);
        const char* why = j.err == Room::kLocked      ? "locked"
                          : j.err == Room::kLobbyFull ? "lobby_full"
                                                      : "error";
        http::writeWsFrame(fd, 0x1, canal::texto(json{{"type", "rejected"}, {"reason", why}}));
        http::writeWsFrame(fd, 0x8, "");
        return {};
    }
    // Sin el nombre: este registro se copia a la carpeta del evento, que se comparte.
    log_.info(llenar(traducir("gateway", "ws: alguien entro a la conferencia (%1)"), {j.id}));
    return j.id;
}

uint64_t SignalingServer::registerConn(const std::string& pid, long long fd) {
    std::lock_guard<std::mutex> lock(connsLock_);
    auto it = conns_.find(pid);
    if (it != conns_.end() && it->second->fd == fd) return it->second->gen; // ya registrada
    auto conn = std::make_shared<WsConn>();
    conn->fd = fd;
    conn->gen = ++nextGen_;
    canal::anotar(conn);
    if (it != conns_.end()) {
        // Reenganche con una conexion vieja todavia abierta: se la corta.
        http::shutdownFd(it->second->fd);
    }
    conns_[pid] = conn;
    return conn->gen;
}

bool SignalingServer::unregisterConn(const std::string& pid, uint64_t gen) {
    std::shared_ptr<WsConn> conn;
    {
        std::lock_guard<std::mutex> lock(connsLock_);
        const auto it = conns_.find(pid);
        if (it == conns_.end() || it->second->gen != gen) return false;
        conn = it->second;
        conns_.erase(it);
    }
    // Nadie mas escribe en este fd: el thread de conexion lo va a cerrar.
    conn->soltar();
    return true;
}

std::shared_ptr<SignalingServer::WsConn> SignalingServer::connFor(const std::string& pid) {
    std::lock_guard<std::mutex> lock(connsLock_);
    const auto it = conns_.find(pid);
    return it == conns_.end() ? nullptr : it->second;
}

void SignalingServer::sendToGuest(const std::string& pid, const json& msg) {
    if (const auto conn = connFor(pid)) conn->enviar(msg);
}

void SignalingServer::dropGuest(const std::string& pid) {
    if (const auto conn = connFor(pid)) conn->cortar();
}

void SignalingServer::releaseSession(const std::string& pid, uint64_t gen, bool anyGen) {
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it == sessionOf_.end()) return;
        const auto own = sessionOwner_.find(it->second);
        if (own != sessionOwner_.end() && !anyGen && own->second.gen != gen) return;
        idx = it->second;
        sessionOwner_.erase(it->second);
        sessionOf_.erase(it);
    }
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute{});
    hub_.closeViewersOf(idx); // quien lo miraba deja de verlo (la sesion se reusa)
    if (WebrtcSession* s = hub_.session(idx)) s->close();
}

std::function<void()> SignalingServer::avisoSinPuerto(const std::string& pid, std::function<void(const json&)> enviar) {
    return [this, pid, enviar = std::move(enviar)]() {
        const int n = ++sinPuerto_;
        log_.warn(llenar(traducir("gateway", "ws: %1 no consiguió ningún puerto UDP de WebRTC libre (van %2): el rango de "
                                             "Configuración → Red de la conferencia no alcanza; no va a conectar"),
                         {pid, std::to_string(n)}),
                  -1);
        if (enviar) enviar(json{{"type", "sinpuerto"}});
    };
}

void SignalingServer::applyRoute(const std::string& pid, const MediaRoute& route) {
    if (route.kind == MediaRoute::Kind::None) {
        releaseSession(pid, 0, true);
        return;
    }
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it != sessionOf_.end()) idx = it->second;
    }
    if (idx > 0) {
        if (pump_ != nullptr) pump_->setRoute(idx, route);
        enviarCalidadGrilla(pid); // al aire, la calidad de siempre; en la fila, la de su lugar en la grilla
        revisarCapas(pid);        // y la capa: alta si va al aire, baja en un cuadrito
        return;
    }
    // Todavia sin sesion: ya puede publicar (entro al lobby con lugar de
    // preview, o fue admitido). El navegador arma su PeerConnection al recibir
    // esto; antes no, para no ocupar una sesion que no se va a rutear.
    sendToGuest(pid, json{{"type", "publish"}});
}

std::string SignalingServer::publicCandidate(const std::string& line) const {
    // "candidate:<fundacion> <comp> <proto> <prio> <ip> <puerto> typ ..."
    const std::string loop = " 127.0.0.1 ";
    const size_t at = line.find(loop);
    if (at == std::string::npos) return line;
    if (publicAddress_.empty()) return {};
    // El puente del tunel entrega en 127.0.0.1:P lo que llega a IPpublica:P.
    return line.substr(0, at) + " " + publicAddress_ + " " + line.substr(at + loop.size());
}

namespace {
/// Los mids de las dos capas que declaró el navegador ({alta, baja}); vacíos si no hay.
std::pair<std::string, std::string> midsDeCapas(const json& capas) {
    if (!capas.is_object()) return {};
    const auto mid = [&](const char* k) {
        const json& v = capas.contains(k) ? capas[k] : json();
        return v.is_string() && v.get<std::string>().size() <= 16 ? v.get<std::string>() : std::string();
    };
    std::string a = mid("alta"), b = mid("baja");
    if (a.empty() || b.empty() || a == b) return {};
    return {a, b};
}
} // namespace

void SignalingServer::handleOffer(const std::string& pid, uint64_t gen, const std::string& sdp, const json& capas) {
    // Una pantalla no tiene ruta en la sala: la suya es backstage SIN preview,
    // o sea que recibe el programa y lo que mandara no va a ningun lado.
    const bool pantalla = esPantalla(pid);
    if (pantalla && !soloRecibe(sdp)) {
        log_.warn(llenar(traducir("gateway", "ws: la pantalla %1 ofrecio mandar medios; se corta"), {pid}), -1);
        sendToGuest(pid, json{{"type", "rejected"}, {"reason", "solo_mirar"}});
        dropGuest(pid);
        return;
    }
    MediaRoute route = pantalla ? rutaDePantalla(pid) : room_.routeOf(pid);
    if (route.kind == MediaRoute::Kind::None) {
        log_.warn(llenar(traducir("gateway", "ws: offer de %1 sin ruta de medios (sin lugar); se ignora"), {pid}), -1);
        return;
    }
    int idx = 0;
    bool fresh = false;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it != sessionOf_.end()) {
            idx = it->second;
            fresh = sessionOwner_[idx].gen != gen; // reenganche: PC nueva
        } else {
            for (int s = 1; s <= hub_.sessions() && idx == 0; ++s) {
                if (sessionOwner_.count(s) == 0) idx = s;
            }
            fresh = idx > 0;
        }
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, gen};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "ws: sin sesiones WebRTC libres para %1"), {pid}), -1);
        sendToGuest(pid, json{{"type", "busy"}});
        return;
    }
    if (fresh) {
        SessionCallbacks cb;
        cb.onLocalAnswer = [this, pid](const std::string& s) {
            // Los candidatos que ya vengan en el answer tambien se reescriben.
            std::string sdp;
            size_t pos = 0;
            while (pos < s.size()) {
                const size_t eol = s.find('\n', pos);
                const std::string line =
                    s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
                if (line.rfind("a=candidate:", 0) == 0) {
                    const std::string pub = publicCandidate(line.substr(2));
                    if (!pub.empty()) sdp += "a=" + pub; // loopback sin tunel: afuera
                } else {
                    sdp += line;
                }
                if (eol == std::string::npos) break;
                pos = eol + 1;
            }
            sendToGuest(pid, json{{"type", "answer"}, {"sdp", sdp}});
        };
        cb.onLocalIce = [this, pid](const std::string& c) {
            json cand = json::parse(c, nullptr, false);
            if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
                const std::string line = cand["candidate"].get<std::string>();
                const std::string pub = publicCandidate(line);
                if (pub.empty()) return; // loopback sin tunel: no le sirve a nadie
                cand["candidate"] = pub;
            }
            sendToGuest(pid, json{{"type", "ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
        };
        cb.onStateChange = [this, pid, idx](bool up) {
            log_.info(llenar(up ? traducir("gateway", "ws: medios de %1 (sesión %2) conectados")
                                : traducir("gateway", "ws: medios de %1 (sesión %2) cerrados"),
                             {pid, std::to_string(idx)}));
            room_.setMediaUp(pid, up);
        };
        if (pump_ != nullptr) {
            // La grilla de personas también los toma (si está en alguna, y para saber quién habla).
            cb.onRemoteAudio = [this, idx, persona = "sala:" + pid](const float* s, size_t n, int rate) {
                pump_->forwardAudio(idx, s, n, rate);
                if (grillas_ != nullptr) grillas_->audio(persona, s, n, 2, Grillas::reloj());
            };
            cb.onRemoteVideo = [this, idx](const uint8_t* p, size_t b, int w, int h) { pump_->forwardVideo(idx, p, b, w, h); };
            // La grilla lo achica desde el I420 del decodificador (PlanosYuv.hpp).
            cb.onRemoteVideoYuv = [this, persona = "sala:" + pid](const PlanosYuv& c) {
                if (grillas_ != nullptr) grillas_->cuadro(persona, c, Grillas::reloj());
            };
            // F3 (#6 y #8 verticales): con esto el sink no usa los dos de arriba para la cámara:
            // pregunta antes de convertir y a la grilla le da solo la celda (DestinoCamara.hpp).
            cb.camara = std::make_shared<DestinoCamara>(pump_, idx, grillas_, "sala:" + pid);
            // De la baja a la HD (Fundido.hpp): su canal y su retrato funden.
            cb.onFundido = [this, idx, pid, persona = "sala:" + pid](int ms) { alLlegarHd(pid, persona, idx, ms); };
            cb.onRemoteVideoAnterior = [this, idx, persona = "sala:" + pid](const uint8_t* p, size_t b, int w, int h) {
                pump_->forwardVideoAnterior(idx, p, b, w, h);
                if (grillas_ != nullptr) grillas_->cuadroAnterior(persona, p, w, h);
            };
            cb.onRemoteScreen = [this, idx](const uint8_t* p, size_t b, int w, int h) {
                pump_->forwardScreen(idx, p, b, w, h);
            };
        }
        // Las dos capas de su cámara: la sala le dice cuál prender (Capas.hpp).
        cb.onCapas = [this, pid](bool alta, bool baja) {
            sendToGuest(pid, json{{"type", "capas"}, {"alta", alta}, {"baja", baja}});
        };
        cb.onSinPuerto = avisoSinPuerto(pid, [this, pid](const json& m) { sendToGuest(pid, m); });
        sess->configure(cb, hub_.rtcFactory());
        // Conexión nueva (quizá una página recargada, que arranca en 15 cps): los cps de su
        // capa baja se le vuelven a decir en la próxima vuelta del controlador.
        {
            std::lock_guard<std::mutex> lc(cpsMu_);
            cpsEnviado_.erase(pid);
        }
        // El tope de su video de retorno, si el operador le puso uno (sobrevive a reconectar).
        std::lock_guard<std::mutex> l(sessLock_);
        const auto t = topeRetorno_.find(pid);
        if (t != topeRetorno_.end()) sess->setTopeRetorno(t->second);
    }
    // La ruta se vuelve a leer con la sesión ya anotada: si lo admitieron mientras su oferta
    // venía en camino, applyRoute no encontró sesión (solo le dijo «publish») y la ruta
    // leída arriba es la vieja (el lobby): sus medios quedaban en BA.Lobby.<k> estando adentro.
    if (!pantalla) {
        const MediaRoute ahora = room_.routeOf(pid);
        if (ahora.kind != MediaRoute::Kind::None) route = ahora;
    }
    if (pump_ != nullptr) pump_->setRoute(idx, route);
    if (!pantalla) {
        const auto [midAlta, midBaja] = midsDeCapas(capas);
        sess->setCapas(midAlta, midBaja);
    }
    // Un re-offer (p. ej. al sumar la pantalla compartida) reusa la sesion.
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "ws: setRemoteOffer falló (sesión %1)"), {std::to_string(idx)}), -1);
        return;
    }
    // Se anota TAMBIEN cuando sale bien. Antes solo se anotaba el fracaso, asi
    // que un offer que nunca llegaba al servidor y uno aceptado se veian
    // igual en el registro: nada. Un televisor en "conectando" no se podia
    // distinguir de uno al que no se le leyo el mensaje.
    if (fresh)
        log_.info(llenar(pantalla ? traducir("gateway", "ws: offer de %1 aceptado (sesión %2, pantalla, sesión nueva)")
                                  : traducir("gateway", "ws: offer de %1 aceptado (sesión %2, invitado, sesión nueva)"),
                         {pid, std::to_string(idx)}));
    else
        log_.info(llenar(pantalla ? traducir("gateway", "ws: offer de %1 aceptado (sesión %2, pantalla)")
                                  : traducir("gateway", "ws: offer de %1 aceptado (sesión %2, invitado)"),
                         {pid, std::to_string(idx)}));
    // Conexión nueva = codificador nuevo en su navegador: la calidad de la grilla se le vuelve a decir.
    if (fresh && !pantalla) enviarCalidadGrilla(pid, true);
    if (!pantalla) revisarCapas(pid);
}

void SignalingServer::aplicarTopeRetorno(const std::string& pid, const std::string& pedido) {
    const int tope = topeDePedido(pedido);
    if (tope < 0) return;
    std::lock_guard<std::mutex> l(sessLock_);
    if (tope == 0) topeRetorno_.erase(pid);
    else topeRetorno_[pid] = tope;
    const auto it = sessionOf_.find(pid);
    if (it == sessionOf_.end()) return;
    if (WebrtcSession* s = hub_.session(it->second)) s->setTopeRetorno(tope);
}

void SignalingServer::rutaRemoto(const std::string& id, int canal) {
    const std::string pid = "remoto:" + id;
    int idx = 0;
    int otraSesion = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it == sessionOf_.end()) return; // todavía sin WebRTC: entra con su oferta
        idx = it->second;
        // Un remoto por canal: si otro tenía este canal, se le saca la sesión.
        std::string otro;
        for (const auto& [p, i] : sessionOf_)
            if (canal >= 1 && p.rfind("remoto:", 0) == 0 && p != pid && pump_ != nullptr &&
                pump_->route(i).kind == MediaRoute::Kind::Remoto && pump_->route(i).index == canal)
                otro = p;
        if (!otro.empty()) {
            otraSesion = sessionOf_[otro];
            sessionOwner_.erase(otraSesion);
            sessionOf_.erase(otro);
        }
    }
    if (otraSesion > 0) {
        if (pump_ != nullptr) pump_->setRoute(otraSesion, MediaRoute{});
        if (WebrtcSession* s = hub_.session(otraSesion)) s->close();
    }
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute::remoto(canal));
    log_.info(llenar(traducir("gateway", "sesión: el remoto %1 pasa al canal %2 sin reconectar"), {id, std::to_string(canal)}));
    revisarCapas(pid);
}

bool SignalingServer::ofertaRemoto(const std::string& id, int canal, const std::string& sdp,
                                   std::function<void(const json&)> enviar, const json& capas) {
    const std::string pid = "remoto:" + id;
    int idx = 0;
    bool fresh = false;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        // Un remoto por canal: si otro tenía este canal, se le saca la sesión (el canal 0,
        // el del siguiente, no es un canal: no saca a nadie).
        std::string otro;
        for (const auto& [p, i] : sessionOf_)
            if (canal >= 1 && p.rfind("remoto:", 0) == 0 && p != pid && pump_ != nullptr &&
                pump_->route(i).kind == MediaRoute::Kind::Remoto && pump_->route(i).index == canal)
                otro = p;
        if (!otro.empty()) {
            const int vi = sessionOf_[otro];
            sessionOwner_.erase(vi);
            sessionOf_.erase(otro);
            if (pump_ != nullptr) {
                pump_->setRoute(vi, MediaRoute{});
                pump_->apagarRemoto(canal); // el nuevo no arranca con la cara del anterior
            }
            if (WebrtcSession* s = hub_.session(vi)) s->close();
        }
        const auto it = sessionOf_.find(pid);
        if (it != sessionOf_.end()) {
            idx = it->second;
        } else {
            for (int s = 1; s <= hub_.sessions() && idx == 0; ++s)
                if (sessionOwner_.count(s) == 0) idx = s;
            fresh = idx > 0;
        }
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, 0};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "sesión: sin sesiones WebRTC libres para el remoto %1"), {id}), -1);
        return false;
    }
    if (fresh) {
        SessionCallbacks cb;
        cb.onLocalAnswer = [this, enviar](const std::string& s) {
            std::string out;
            size_t pos = 0;
            while (pos < s.size()) {
                const size_t eol = s.find('\n', pos);
                const std::string line = s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
                if (line.rfind("a=candidate:", 0) == 0) {
                    const std::string pub = publicCandidate(line.substr(2));
                    if (!pub.empty()) out += "a=" + pub;
                } else {
                    out += line;
                }
                if (eol == std::string::npos) break;
                pos = eol + 1;
            }
            enviar(json{{"type", "medios-respuesta"}, {"sdp", out}});
        };
        cb.onLocalIce = [this, enviar](const std::string& c) {
            json cand = json::parse(c, nullptr, false);
            if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
                const std::string pub = publicCandidate(cand["candidate"].get<std::string>());
                if (pub.empty()) return;
                cand["candidate"] = pub;
            }
            enviar(json{{"type", "medios-ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
        };
        cb.onStateChange = [this, id, idx](bool up) {
            log_.info(llenar(up ? traducir("gateway", "sesión: medios del remoto %1 (sesión %2) conectados")
                                : traducir("gateway", "sesión: medios del remoto %1 (sesión %2) cerrados"),
                             {id, std::to_string(idx)}));
            broadcastToHosts("sesion", json{{"tipo", "medios"}, {"id", id}, {"conectado", up}});
        };
        if (pump_ != nullptr) {
            // El integrante con la palabra: su video en vivo le gana a su foto en la grilla.
            cb.onRemoteAudio = [this, idx, persona = "asamblea:" + id](const float* s, size_t n, int rate) {
                pump_->forwardAudio(idx, s, n, rate);
                if (grillas_ != nullptr) grillas_->audio(persona, s, n, 2, Grillas::reloj());
            };
            cb.onRemoteVideo = [this, idx](const uint8_t* p, size_t b, int w, int h) { pump_->forwardVideo(idx, p, b, w, h); };
            // La grilla lo achica desde el I420 del decodificador (PlanosYuv.hpp).
            cb.onRemoteVideoYuv = [this, persona = "asamblea:" + id](const PlanosYuv& c) {
                if (grillas_ != nullptr) grillas_->cuadro(persona, c, Grillas::reloj());
            };
            cb.camara = std::make_shared<DestinoCamara>(pump_, idx, grillas_, "asamblea:" + id); // F3 (DestinoCamara.hpp)
            // Se le dio la palabra: la HD llega después de la baja y entra con un fundido.
            cb.onFundido = [this, idx, pid, persona = "asamblea:" + id](int ms) { alLlegarHd(pid, persona, idx, ms); };
            cb.onRemoteVideoAnterior = [this, idx, persona = "asamblea:" + id](const uint8_t* p, size_t b, int w, int h) {
                pump_->forwardVideoAnterior(idx, p, b, w, h);
                if (grillas_ != nullptr) grillas_->cuadroAnterior(persona, p, w, h);
            };
            // Lo que comparte (pantalla u otra cámara): el segundo video de la misma conexión.
            cb.onRemoteScreen = [this, idx](const uint8_t* p, size_t b, int w, int h) { pump_->forwardScreen(idx, p, b, w, h); };
        }
        // Las dos capas de su cámara (Capas.hpp), por el canal de la sesión.
        cb.onCapas = [enviar](bool alta, bool baja) { enviar(json{{"type", "capas"}, {"alta", alta}, {"baja", baja}}); };
        cb.onSinPuerto = avisoSinPuerto(pid, enviar);
        sess->configure(cb, hub_.rtcFactory());
    }
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute::remoto(canal));
    {
        const auto [midAlta, midBaja] = midsDeCapas(capas);
        sess->setCapas(midAlta, midBaja);
    }
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "sesión: setRemoteOffer del remoto %1 falló"), {id}), -1);
        return false;
    }
    log_.info(llenar(traducir("gateway", "sesión: oferta del remoto %1 aceptada (sesión %2)"), {id, std::to_string(idx)}));
    revisarCapas(pid);
    return true;
}

MediaRoute SignalingServer::rutaDeVista(const SesionBorde::Vista& vista, bool hablar) {
    // El programa (de su salida) como lo ve la fila de oradores (backstage sin preview:
    // no sube nada); una escena por su canal; «nada» es un canal de escena que no
    // existe: llega el sonido (y la voz del operador si le habla) pero ninguna imagen.
    if (vista.canal == -1) return MediaRoute::deSalida(vista.salida, hablar);
    MediaRoute r = MediaRoute::escena(vista.canal >= 0 ? vista.canal : 1000);
    r.talk = hablar;
    return r;
}

void SignalingServer::ponerSalidas(const json& lista) {
    const json saneada = salidas::sanear(lista);
    {
        std::lock_guard<std::mutex> l(salidasMu_);
        salidas_ = saneada;
    }
    if (pump_ != nullptr) pump_->ponerSalidas(salidas::conocidas(saneada));
    if (sesion_) sesion_->ponerSalidas(saneada);
    log_.info(llenar(traducir("gateway", "salidas: %1"), {std::to_string(saneada.size())}));
}

bool SignalingServer::ofertaVista(const std::string& id, const std::string& sdp, const SesionBorde::Vista& vista,
                                  bool hablar, std::function<void(const json&)> enviar) {
    if (!soloRecibe(sdp)) {
        log_.warn(llenar(traducir("gateway", "sesión: la vista de %1 quiso mandar medios; se ignora"), {id}), -1);
        return false;
    }
    const std::string pid = "vista:" + id;
    // Una vista por integrante: la oferta nueva (otra página, o la PC que se rearmó)
    // reemplaza a la anterior, con callbacks que le contestan a ESTA conexión.
    releaseSession(pid, 0, true);
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (int s = 1; s <= hub_.sessions() && idx == 0; ++s)
            if (sessionOwner_.count(s) == 0) idx = s;
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, 0};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "sesión: sin sesiones WebRTC libres para la vista de %1 (vistasRemotas)"), {id}),
                  -1);
        return false;
    }
    SessionCallbacks cb;
    cb.onLocalAnswer = [this, enviar](const std::string& s) {
        std::string out;
        size_t pos = 0;
        while (pos < s.size()) {
            const size_t eol = s.find('\n', pos);
            const std::string line = s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
            if (line.rfind("a=candidate:", 0) == 0) {
                const std::string pub = publicCandidate(line.substr(2));
                if (!pub.empty()) out += "a=" + pub;
            } else {
                out += line;
            }
            if (eol == std::string::npos) break;
            pos = eol + 1;
        }
        enviar(json{{"type", "vista-respuesta"}, {"sdp", out}});
    };
    cb.onLocalIce = [this, enviar](const std::string& c) {
        json cand = json::parse(c, nullptr, false);
        if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
            const std::string pub = publicCandidate(cand["candidate"].get<std::string>());
            if (pub.empty()) return;
            cand["candidate"] = pub;
        }
        enviar(json{{"type", "vista-ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
    };
    cb.onStateChange = [this, id, idx](bool up) {
        log_.info(llenar(up ? traducir("gateway", "sesión: vista de %1 (sesión %2) conectada")
                            : traducir("gateway", "sesión: vista de %1 (sesión %2) cerrada"),
                         {id, std::to_string(idx)}));
    };
    cb.onSinPuerto = avisoSinPuerto(pid, enviar);
    sess->configure(cb, hub_.rtcFactory());
    if (pump_ != nullptr) pump_->setRoute(idx, rutaDeVista(vista, hablar));
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "sesión: setRemoteOffer de la vista de %1 falló"), {id}), -1);
        releaseSession(pid, 0, true);
        return false;
    }
    return true;
}

bool SignalingServer::ofertaAtencion(const std::string& id, const std::string& sdp,
                                     std::function<void(const json&)> enviar) {
    // La forma de ofertaVista, con la ruta Atencion: una sesión por integrante (la
    // oferta nueva reemplaza a la anterior) y, como hay una sola voz del que atiende,
    // una sola atención a la vez: si había otra (el borde ya la apagó), se suelta.
    const std::string pid = "atiende:" + id;
    std::vector<std::string> otras;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (const auto& [p, i] : sessionOf_)
            if (p.rfind("atiende:", 0) == 0) otras.push_back(p);
    }
    for (const auto& p : otras) releaseSession(p, 0, true);
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (int s = 1; s <= hub_.sessions() && idx == 0; ++s)
            if (sessionOwner_.count(s) == 0) idx = s;
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, 0};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "sesión: sin sesiones WebRTC libres para atender hablando a %1"), {id}), -1);
        return false;
    }
    SessionCallbacks cb;
    cb.onLocalAnswer = [this, enviar](const std::string& s) {
        std::string out;
        size_t pos = 0;
        while (pos < s.size()) {
            const size_t eol = s.find('\n', pos);
            const std::string line = s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
            if (line.rfind("a=candidate:", 0) == 0) {
                const std::string pub = publicCandidate(line.substr(2));
                if (!pub.empty()) out += "a=" + pub;
            } else {
                out += line;
            }
            if (eol == std::string::npos) break;
            pos = eol + 1;
        }
        enviar(json{{"type", "atiende-respuesta"}, {"sdp", out}});
    };
    cb.onLocalIce = [this, enviar](const std::string& c) {
        json cand = json::parse(c, nullptr, false);
        if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
            const std::string pub = publicCandidate(cand["candidate"].get<std::string>());
            if (pub.empty()) return;
            cand["candidate"] = pub;
        }
        enviar(json{{"type", "atiende-ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
    };
    cb.onStateChange = [this, id, idx](bool up) {
        log_.info(llenar(up ? traducir("gateway", "sesión: atención hablada de %1 (sesión %2) conectada")
                            : traducir("gateway", "sesión: atención hablada de %1 (sesión %2) cerrada"),
                         {id, std::to_string(idx)}));
    };
    if (pump_ != nullptr)
        cb.onRemoteAudio = [this, idx](const float* s, size_t n, int rate) { pump_->forwardAudio(idx, s, n, rate); };
    cb.onSinPuerto = avisoSinPuerto(pid, enviar);
    sess->configure(cb, hub_.rtcFactory());
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute::atencion());
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "sesión: setRemoteOffer de la atención de %1 falló"), {id}), -1);
        releaseSession(pid, 0, true);
        return false;
    }
    return true;
}

bool SignalingServer::ofertaRegistroAtiende(const std::string& aconn, int canal, bool habla, const std::string& sdp,
                                            std::function<void(const json&)> enviar) {
    // La forma de ofertaRegistro, con la ruta RegistroAtiende: una sesión por página de
    // atención (la oferta nueva reemplaza a la anterior). Lo que mira se cambia con la ruta,
    // sin renegociar (MediaPump le empuja la cámara y el sonido del canal que toque).
    if (canal < 0 || canal > kMaxTotems) return false;
    const std::string pid = "registro-atiende:" + aconn;
    releaseSession(pid, 0, true);
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (int s = 1; s <= hub_.sessions() && idx == 0; ++s)
            if (sessionOwner_.count(s) == 0) idx = s;
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, 0};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "registro: sin sesiones WebRTC libres para la atención remota %1"), {aconn}), -1);
        return false;
    }
    SessionCallbacks cb;
    cb.onLocalAnswer = [this, enviar](const std::string& s) {
        std::string out;
        size_t pos = 0;
        while (pos < s.size()) {
            const size_t eol = s.find('\n', pos);
            const std::string line = s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
            if (line.rfind("a=candidate:", 0) == 0) {
                const std::string pub = publicCandidate(line.substr(2));
                if (!pub.empty()) out += "a=" + pub;
            } else {
                out += line;
            }
            if (eol == std::string::npos) break;
            pos = eol + 1;
        }
        enviar(json{{"type", "respuesta"}, {"sdp", out}});
    };
    cb.onLocalIce = [this, enviar](const std::string& c) {
        json cand = json::parse(c, nullptr, false);
        if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
            const std::string pub = publicCandidate(cand["candidate"].get<std::string>());
            if (pub.empty()) return;
            cand["candidate"] = pub;
        }
        enviar(json{{"type", "ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
    };
    cb.onStateChange = [this, aconn, idx](bool up) {
        log_.info(llenar(up ? traducir("gateway", "registro: atención remota %1 (sesión %2) conectada")
                            : traducir("gateway", "registro: atención remota %1 (sesión %2) cerrada"),
                         {aconn, std::to_string(idx)}));
    };
    // Su micrófono: MediaPump lo usa solo con `habla` (lo baja a ese tótem; nunca a la mezcla).
    if (pump_ != nullptr)
        cb.onRemoteAudio = [this, idx](const float* s, size_t n, int rate) { pump_->forwardAudio(idx, s, n, rate); };
    cb.onSinPuerto = avisoSinPuerto(pid, enviar);
    sess->configure(cb, hub_.rtcFactory());
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute::registroAtiende(canal, habla));
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "registro: setRemoteOffer de la atención remota %1 falló"), {aconn}), -1);
        releaseSession(pid, 0, true);
        return false;
    }
    return true;
}

bool SignalingServer::ofertaRegistro(const std::string& conn, int canal, const std::string& sdp,
                                     std::function<void(const json&)> enviar) {
    // La forma de ofertaAtencion, con la ruta Registro(canal): una sesión por conexión (la
    // oferta nueva reemplaza a la anterior). El borde ya garantizó que el canal es suyo y
    // que sube solo audio.
    if (canal < 1 || canal > kMaxTotems) return false;
    const std::string pid = "registro:" + conn;
    releaseSession(pid, 0, true);
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (int s = 1; s <= hub_.sessions() && idx == 0; ++s)
            if (sessionOwner_.count(s) == 0) idx = s;
        if (idx > 0) {
            sessionOwner_[idx] = SessionOwner{pid, 0};
            sessionOf_[pid] = idx;
        }
    }
    WebrtcSession* sess = hub_.session(idx);
    if (sess == nullptr) {
        log_.warn(llenar(traducir("gateway", "registro: sin sesiones WebRTC libres para %1"), {conn}), -1);
        return false;
    }
    SessionCallbacks cb;
    cb.onLocalAnswer = [this, enviar](const std::string& s) {
        std::string out;
        size_t pos = 0;
        while (pos < s.size()) {
            const size_t eol = s.find('\n', pos);
            const std::string line = s.substr(pos, eol == std::string::npos ? std::string::npos : eol - pos + 1);
            if (line.rfind("a=candidate:", 0) == 0) {
                const std::string pub = publicCandidate(line.substr(2));
                if (!pub.empty()) out += "a=" + pub;
            } else {
                out += line;
            }
            if (eol == std::string::npos) break;
            pos = eol + 1;
        }
        enviar(json{{"type", "respuesta"}, {"sdp", out}});
    };
    cb.onLocalIce = [this, enviar](const std::string& c) {
        json cand = json::parse(c, nullptr, false);
        if (cand.is_object() && cand.contains("candidate") && cand["candidate"].is_string()) {
            const std::string pub = publicCandidate(cand["candidate"].get<std::string>());
            if (pub.empty()) return;
            cand["candidate"] = pub;
        }
        enviar(json{{"type", "ice"}, {"candidate", cand.is_object() ? cand : json(c)}});
    };
    cb.onStateChange = [this, conn, idx, pid](bool up) {
        log_.info(llenar(up ? traducir("gateway", "registro: audio de %1 (sesión %2) conectado")
                            : traducir("gateway", "registro: audio de %1 (sesión %2) cerrado"),
                         {conn, std::to_string(idx)}));
        // Solo si la sesión sigue siendo de esta conversación: la de una oferta vieja (o
        // la que se soltó con el canal, que el borde ya dio por caída) no avisa nada.
        bool suya = false;
        {
            std::lock_guard<std::mutex> lock(sessLock_);
            const auto it = sessionOf_.find(pid);
            suya = it != sessionOf_.end() && it->second == idx;
        }
        if (suya && registro_) registro_->audioListo(conn, up);
    };
    if (pump_ != nullptr) {
        cb.onRemoteAudio = [this, idx](const float* s, size_t n, int rate) { pump_->forwardAudio(idx, s, n, rate); };
        cb.onRemoteVideo = [this, idx](const uint8_t* p, size_t b, int w, int h) { pump_->forwardVideo(idx, p, b, w, h); };
    }
    cb.onSinPuerto = avisoSinPuerto(pid, enviar);
    sess->configure(cb, hub_.rtcFactory());
    if (pump_ != nullptr) pump_->setRoute(idx, MediaRoute::registro(canal));
    if (!sess->setRemoteOffer(sdp)) {
        log_.warn(llenar(traducir("gateway", "registro: setRemoteOffer de %1 falló"), {conn}), -1);
        releaseSession(pid, 0, true);
        return false;
    }
    return true;
}

void SignalingServer::wsLoop(long long fd, const std::string& pid, uint64_t gen) {
    const auto conn = connFor(pid);
    if (!conn || conn->fd != fd) return;
    // Un invitado callado mucho tiempo (la pestaña escondida late una vez por minuto) no
    // es uno caído: dos minutos sin nada, sí (TCP medio abierto tras un cambio de red).
    canal::leer(*conn, {120000, 1 << 20, 0}, [&](const json& msg) {
        if (stop_.load(std::memory_order_relaxed)) return false;
        try {
            handleWsMessage(pid, gen, msg);
        } catch (const std::exception& e) {
            log_.warn(llenar(traducir("gateway", "ws: mensaje inválido de %1 (%2)"), {pid, e.what()}), -1);
            return true;
        }
        return msg.value("type", json()) != "bye";
    });
}

bool SignalingServer::claveValida(const std::string& headers, const std::string& comoAntes, const std::string& esperada) {
    // Una sola forma para todas las superficies: la cabecera X-BA-Clave. Lo de antes (?k=,
    // la clave en el cuerpo, X-BA-Board) sigue valiendo: páginas viejas abiertas.
    const std::string h = http::getHeader(headers, "X-BA-Clave");
    return ba::security::igualesEnTiempoConstante(h.empty() ? comoAntes : h, esperada);
}

SignalingServer::Claves SignalingServer::claves() const {
    std::lock_guard<std::mutex> l(clavesM_);
    return claves_;
}

std::string SignalingServer::ponerClaves(const json& c) {
    if (!c.is_object()) return "claves";
    // Sin evento abierto (A lo dice al cerrarlo): claves nuevas de este arranque y nada del
    // evento anterior (la urna, las preguntas, cómo se ve la página del público).
    const bool sinEvento = c.value("sinEvento", false);
    const auto valida = [](const json& v) {
        if (!v.is_string()) return false;
        const std::string& s = v.get_ref<const std::string&>();
        return s.size() >= 16 && s.size() <= 128 &&
               std::all_of(s.begin(), s.end(), [](char ch) { return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'); });
    };
    Claves n = claves();
    const std::pair<const char*, std::string*> campos[] = {{"prompter", &n.prompter},
                                                           {"correccion", &n.correccion},
                                                           {"rotulos", &n.rotulos},
                                                           {"publico", &n.publico},
                                                           {"tablero", &n.tablero}};
    std::vector<std::string> cambiaron;
    for (const auto& [k, destino] : campos) {
        std::string nueva;
        if (sinEvento) {
            // Sin entropía queda vacía: esa superficie no abre (nunca una predecible).
            if (!ba::security::randomSecretHex(16, nueva)) nueva.clear();
        } else {
            if (!c.contains(k)) continue;
            if (!valida(c[k])) return k;
            nueva = c[k].get<std::string>();
        }
        if (nueva != *destino) cambiaron.emplace_back(k);
        *destino = std::move(nueva);
    }
    {
        std::lock_guard<std::mutex> l(clavesM_);
        claves_ = n;
    }
    // Las que entraron con la clave de antes (un celular del evento anterior) dejan de
    // valer: se les corta el canal y, al volver, tienen que decir la nueva (la página
    // vuelve a probar sola con la que tiene, con espera creciente).
    for (const std::string& tipo : cambiaron)
        for (const std::string& pid : superficies_.conexionesDe(tipo)) dropGuest(pid);
    if (sinEvento) {
        votacion_.restaurar(json());
        preguntas_.restaurar(json());
        {
            std::lock_guard<std::mutex> l(publicoM_);
            eventoVotacion_.clear();
            eventoPreguntas_.clear();
            publicoInfo_ = json::object();
            fondoBytes_.clear();
            fondoTipo_.clear();
        }
        avisarVotacion();
        avisarPreguntas();
    }
    return {};
}

std::string SignalingServer::claveCodigosVotante() {
    constexpr const char* kNombre = "sala-codigos-votante";
    const auto almacen = ba::security::CredentialStore::bundle();
    std::string clave;
    if (almacen.read(kNombre, clave) && clave.size() == 64) return clave;
    // Sin almacén (o sin entropía) queda una de este arranque: los códigos igual no van en claro.
    if (!ba::security::randomSecretHex(32, clave)) return "sin-entropia";
    almacen.write(kNombre, clave);
    return clave;
}

json SignalingServer::clavesEnCurso() {
    std::string datos;
    if (!ba::security::CredentialStore::bundle().read(ba::ipc::kClavesEnCurso, datos)) return {};
    const json j = json::parse(datos, nullptr, false);
    return j.is_object() ? j : json();
}

json SignalingServer::clientesPrompter(const std::string& id, const Prompter& p) const {
    // Los que están por el canal (las páginas de ahora) y los que preguntan por HTTP
    // (una página vieja todavía abierta): los mismos campos, los oradores primero.
    json out = json::array();
    for (const Superficies::Conectada& c : superficies_.conectadas("prompter")) {
        if (Prompters::idValido(c.extra.value("p", std::string())) != id) continue;
        out.push_back(json{{"id", c.pid.substr(11)},
                           {"vista", c.extra.value("vista", std::string()) == "control" ? "control" : "orador"},
                           {"nombre", c.extra.value("nombre", std::string())},
                           {"ip", c.ip},
                           {"haceMs", 0},
                           {"desdeMs", c.desdeMs},
                           {"canal", true}});
    }
    for (const json& c : p.clientes()) out.push_back(c);
    std::stable_sort(out.begin(), out.end(), [](const json& a, const json& b) {
        return (a.value("vista", "") == "orador") > (b.value("vista", "") == "orador");
    });
    return out;
}

void SignalingServer::avisarPrompter(const std::string& pedido, bool conTexto, bool aPaginas) {
    const std::string id = Prompters::idValido(pedido);
    if (id.empty()) return;
    const auto p = prompters_.de(id);
    if (!p) return;
    json e = p->estado();
    // A ve la lista de los conectados (la tablet del atril, el control en la mano).
    json alApp{{"prompter", id}, {"clientes", clientesPrompter(id, *p)}};
    if (!conTexto) e.erase("texto");
    alApp["estado"] = e;
    broadcastToHosts("prompter", alApp);
    if (!aPaginas) return;
    const json msg{{"type", "prompter"}, {"estado", e}};
    for (const Superficies::Conectada& c : superficies_.conectadas("prompter"))
        if (Prompters::idValido(c.extra.value("p", std::string())) == id) sendToGuest(c.pid, msg);
    // El principal lo ven también los invitados en modo oradores (su panel del orador).
    if (id != Prompters::kPrincipal) return;
    std::vector<std::string> invitados;
    {
        std::lock_guard<std::mutex> l(connsLock_);
        for (const auto& [pid, c] : conns_)
            if (pid.rfind("superficie:", 0) != 0) invitados.push_back(pid);
    }
    for (const std::string& pid : invitados)
        if (!esPantalla(pid)) sendToGuest(pid, msg);
}

std::string SignalingServer::lecturaPublico() const {
    const std::string k = claves().publico;
    if (k.empty()) return {};
    const std::string base = "lectura:" + k;
    return ba::crypto::sha256Hex(base.data(), base.size()).substr(0, 32);
}

std::string SignalingServer::claveDeSuperficie(const std::string& tipo) const {
    if (tipo == "rotulos") return claves().rotulos;
    if (tipo == "correccion") return claves().correccion;
    if (tipo == "tablero") return claves().tablero;
    return {};
}

json SignalingServer::mensajeDeSuperficie(const std::string& que) {
    if (que == "rotulos") return json{{"type", "rotulos"}, {"estado", rotulador_.estado()}};
    if (que == "correccion") {
        std::lock_guard<std::mutex> l(correccionMu_);
        const auto ahora = nowMs();
        return json{{"type", "correccion"}, {"pendientes", correccionPend_}, {"edad_ms", correccionMs_ ? ahora - correccionMs_ : 0}};
    }
    if (que == "votacion") return json{{"type", "votacion"}, {"votacion", votacion_.estadoPublico("", "")}};
    if (que == "tablero") return json{{"type", "tablero"}, {"board", room_.boardSnapshot(nowMs())}};
    return {};
}

void SignalingServer::empujarASuperficies(const std::string& que) {
    const json msg = mensajeDeSuperficie(que);
    if (msg.is_null()) return;
    // La pantalla de la votación es una «pantalla» con vista=votacion.
    if (que == "votacion") {
        for (const Superficies::Conectada& c : superficies_.conectadas("pantalla"))
            if (c.extra.value("vista", std::string()) == "votacion") sendToGuest(c.pid, msg);
        return;
    }
    for (const std::string& pid : superficies_.conexionesDe(que)) sendToGuest(pid, msg);
}

void SignalingServer::saludarSuperficie(const std::string& pid) {
    const std::string tipo = superficies_.tipoDe(pid);
    if (tipo == "rotulos" || tipo == "correccion" || tipo == "tablero") {
        sendToGuest(pid, mensajeDeSuperficie(tipo));
        return;
    }
    if (tipo == "pantalla") {
        for (const Superficies::Conectada& c : superficies_.conectadas("pantalla"))
            if (c.pid == pid && c.extra.value("vista", std::string()) == "votacion") sendToGuest(pid, mensajeDeSuperficie("votacion"));
        return;
    }
    if (tipo == "prompter") {
        // Lo que tiene cargado, entero (con el texto), y a A que hay uno más.
        std::string p;
        for (const Superficies::Conectada& c : superficies_.conectadas("prompter"))
            if (c.pid == pid) p = c.extra.value("p", std::string());
        if (const auto pr = prompters_.de(p)) sendToGuest(pid, json{{"type", "prompter"}, {"estado", pr->estado()}});
        avisarPrompter(p, false, false);
        return;
    }
    if (tipo == "tally") {
        json t;
        {
            std::lock_guard<std::mutex> lock(tallyLock_);
            t = tally_;
        }
        // Vacío: la app todavía no lo dijo (la página sigue en «no sé»).
        if (!t.empty()) sendToGuest(pid, json{{"type", "tally"}, {"tally", t}});
    }
}

void SignalingServer::handleWsMessage(const std::string& pid, uint64_t gen, const json& msg) {
    {
        const std::string type = msg.value("type", "");
        // Una superficie solo dice que esta viva y que muestra. Nada mas: lo
        // que llega de un televisor es informacion, no ordenes.
        if (pid.rfind("superficie:", 0) == 0) {
            if (type == "late") {
                if (superficies_.latido(msg.value("tipo", ""), pid.substr(11), msg.value("que", ""), 0, superficies_.conocida(pid)))
                    // Código 101 (docs/desarrollo/I18N.md, «Códigos de log»): lo lee quien diagnostica el retardo de la TV.
                    ba::diag::registro().linea(ba::diag::Nivel::Info, kLogComponent, 101,
                                               llenar(traducir("gateway", "pantalla %1: %2"), {pid.substr(11), msg.value("que", "").substr(0, 200)}));
                superficies_.dice(pid, msg.value("que", ""));
            } else if (type == "nombre" && superficies_.tipoDe(pid) == "prompter") {
                // El nombre del aparato («Atril 1»), escrito en la página.
                superficies_.ponerExtra(pid, "nombre", msg.value("nombre", ""));
                for (const Superficies::Conectada& c : superficies_.conectadas("prompter"))
                    if (c.pid == pid) avisarPrompter(c.extra.value("p", std::string()), false, false);
            }
            return;
        }
        // Una pantalla solo negocia su video y late. Nada de chat, ni ficha,
        // ni estado de medios, ni mano levantada: esas cosas ni se miran.
        if (esPantalla(pid) && type != "offer" && type != "ice") {
            log_.warn(llenar(traducir("gateway", "ws: la pantalla %1 mando '%2'; se descarta"), {pid, type}), -1);
            return;
        }
        if (type == "offer") {
            // El navegador manda la descripcion entera ({type, sdp}) o solo el sdp.
            const json& s = msg.contains("sdp") ? msg["sdp"] : json();
            std::string sdp;
            if (s.is_string()) {
                sdp = s.get<std::string>();
            } else if (s.is_object()) {
                sdp = s.value("sdp", "");
            }
            handleOffer(pid, gen, sdp, msg.contains("capas") ? msg["capas"] : json());
        } else if (type == "ice") {
            int idx = 0;
            {
                std::lock_guard<std::mutex> lock(sessLock_);
                const auto it = sessionOf_.find(pid);
                if (it != sessionOf_.end()) idx = it->second;
            }
            if (WebrtcSession* sess = idx > 0 ? hub_.session(idx) : nullptr) {
                const json& c = msg.contains("candidate") ? msg["candidate"] : json();
                sess->addRemoteIce(c.is_string() ? c.get<std::string>() : c.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
            }
        } else if (type == "media") {
            room_.guestMedia(pid, msg);
        } else if (type == "chat") {
            room_.chatFromGuest(pid, msg.value("text", ""), nowMs());
        } else if (type == "profile") {
            // El invitado solo corrige su info y contacto; el nombre lo cambia el operador.
            json f = json::object();
            if (msg.contains("info") && msg["info"].is_string()) f["info"] = msg["info"];
            if (msg.contains("contact") && msg["contact"].is_string()) f["contact"] = msg["contact"];
            room_.setProfile(pid, f);
        } else if (type == "bye") {
            room_.leave(pid);
        }
    }
}

// ============================================================================
// Rate-limit de PIN por IP
// ============================================================================

bool SignalingServer::ipAttemptAllowed(std::uint32_t ip) {
    const int now = static_cast<int>(ba::security::nowUnix());
    std::lock_guard<std::mutex> lock(ipAttemptsLock_);
    auto it = ipAttempts_.find(ip);
    if (it == ipAttempts_.end()) return true;
    if (it->second.lockedUntilUnix != 0) {
        if (now < it->second.lockedUntilUnix) return false;
        ipAttempts_.erase(it); // vencio la ventana: presupuesto fresco
    }
    return true;
}

void SignalingServer::ipRecordFailure(std::uint32_t ip) {
    const int now = static_cast<int>(ba::security::nowUnix());
    std::lock_guard<std::mutex> lock(ipAttemptsLock_);
    // Poda oportunista: el mapa no debe crecer a voluntad de un atacante.
    for (auto it = ipAttempts_.begin(); it != ipAttempts_.end();) {
        if (it->second.lockedUntilUnix != 0 && now >= it->second.lockedUntilUnix) {
            it = ipAttempts_.erase(it);
        } else {
            ++it;
        }
    }
    auto& a = ipAttempts_[ip];
    ++a.failures;
    if (a.failures >= pinIntentos_) a.lockedUntilUnix = now + pinBloqueoS_;
}

void SignalingServer::ipRecordSuccess(std::uint32_t ip) {
    std::lock_guard<std::mutex> lock(ipAttemptsLock_);
    ipAttempts_.erase(ip);
}

nlohmann::json SignalingServer::bloqueosPin() const {
    const int now = static_cast<int>(ba::security::nowUnix());
    json ips = json::array();
    int intentos = 0, bloqueoS = 0;
    {
        std::lock_guard<std::mutex> lock(ipAttemptsLock_);
        intentos = pinIntentos_;
        bloqueoS = pinBloqueoS_;
        for (const auto& [ip, a] : ipAttempts_) {
            in_addr in{};
            in.s_addr = ip;
            char txt[INET_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET, &in, txt, sizeof txt);
            const bool bloqueada = a.lockedUntilUnix != 0 && now < a.lockedUntilUnix;
            if (a.lockedUntilUnix != 0 && !bloqueada) continue; // ya venció
            ips.push_back({{"ip", txt}, {"fallos", a.failures}, {"bloqueada", bloqueada},
                           {"quedanS", bloqueada ? a.lockedUntilUnix - now : 0}});
        }
    }
    int fallos = 0, hasta = 0;
    auth_.bloqueoGlobal(fallos, hasta);
    const bool global = hasta != 0 && now < hasta;
    return json{{"global", {{"fallos", fallos}, {"bloqueado", global}, {"quedanS", global ? hasta - now : 0}}},
                {"ips", ips},
                {"intentosPorIp", intentos},
                {"bloqueoS", bloqueoS}};
}

int SignalingServer::desbloquearPin(const std::string& ip) {
    int n = 0;
    {
        std::lock_guard<std::mutex> lock(ipAttemptsLock_);
        if (ip.empty()) {
            n = static_cast<int>(ipAttempts_.size());
            ipAttempts_.clear();
        } else {
            in_addr in{};
            if (inet_pton(AF_INET, ip.c_str(), &in) == 1) n = static_cast<int>(ipAttempts_.erase(in.s_addr));
        }
    }
    if (ip.empty()) auth_.desbloquear(); // el global también: si no, /api/join seguiría cerrado
    log_.info(llenar(traducir("gateway", "pin: bloqueos levantados por el operador (%1, %2 IP)"),
                     {ip.empty() ? traducir("gateway", "todos") : ip, std::to_string(n)}));
    return n;
}

// ---------------------------------------------------------------------------
// Grilla de personas
// ---------------------------------------------------------------------------

void SignalingServer::setGrillas(Grillas* g) {
    grillas_ = g;
    if (g == nullptr) return;
    // Quién habla: a la app, que ordena y resalta (evento SSE «hablan», la lista entera).
    g->setAlCambiarHablan([this](const std::vector<std::string>& ids) { broadcastToHosts("hablan", json{{"ids", ids}}); });
    // El lugar más grande de cada participante: a esa calidad se le pide la cámara.
    g->setAlCambiarCalidad([this](const std::string& persona, int alto) {
        if (persona.rfind("sala:", 0) != 0) return; // la asamblea manda fotos: nada que pedir
        const std::string pid = persona.substr(5);
        {
            std::lock_guard<std::mutex> l(calidadMu_);
            if (alto > 0)
                altoGrilla_[pid] = alto;
            else
                altoGrilla_.erase(pid);
        }
        enviarCalidadGrilla(pid);
        revisarCapas(pid);
    });
    // La capa que pide la grilla (con histéresis: solo el que pasa a grande sube) y los
    // precargados (el siguiente orador): se le vuelve a decidir la capa.
    g->setAlCambiarCapa([this](const std::string& persona) {
        if (persona.rfind("sala:", 0) == 0) revisarCapas(persona.substr(5));
        else if (persona.rfind("asamblea:", 0) == 0) revisarCapas("remoto:" + persona.substr(9));
    });
    // Las fotos de la asamblea (una cada 1-3 s): las que están en una grilla se abren allá.
    sesion_->setAlFoto([this](const std::string& id, const std::string& jpeg) {
        if (grillas_ != nullptr) grillas_->foto("asamblea:" + id, jpeg, Grillas::reloj());
    });
    // Y a la app, que la pide solo si alguna vista la muestra (evento de estado: uno por integrante).
    sesion_->setAlFotoNueva([this](const std::string& id) { broadcastToHosts("foto", json{{"id", id}}); });
}

void SignalingServer::revisarCapas(const std::string& pid) {
    int idx = 0;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        const auto it = sessionOf_.find(pid);
        if (it != sessionOf_.end()) idx = it->second;
    }
    WebrtcSession* s = idx > 0 ? hub_.session(idx) : nullptr;
    if (s == nullptr || pump_ == nullptr || !s->conCapas()) return; // un navegador de antes: una sola cámara
    NecesidadCapa n;
    n.ruta = pump_->route(idx);
    // Lo que dicen las grillas de esta persona: su capa (con histéresis) y si la precargan.
    if (grillas_ != nullptr) {
        const std::string persona = pid.rfind("remoto:", 0) == 0 ? "asamblea:" + pid.substr(7) : "sala:" + pid;
        n.capaGrilla = grillas_->capaDe(persona);
        n.precarga = grillas_->precargada(persona);
        s->setFundidoMs(grillas_->fundidoMs());
    } else {
        s->setFundidoMs(kFundidoMsDefecto);
    }
    // Su entrada en la app: el invitado del lugar n del programa, o el canal k de los remotos.
    const std::string entrada = n.ruta.kind == MediaRoute::Kind::Program  ? "guest:" + std::to_string(n.ruta.index)
                                : n.ruta.kind == MediaRoute::Kind::Remoto ? "remoto:" + std::to_string(n.ruta.index)
                                                                          : std::string();
    {
        std::lock_guard<std::mutex> l(capasMu_);
        n.appDijo = capasApp_;
        n.alAire = !entrada.empty() && capasAire_.count(entrada) > 0;
        n.siguiente = !entrada.empty() && capasSiguiente_.count(entrada) > 0;
        n.enVista = !entrada.empty() && capasVisibles_.count(entrada) > 0;
    }
    n.espectadores = hub_.espectadoresDe(idx);
    // F3: la tarjeta de la interfaz, si se ve. Apagado, como antes: baja para todos.
    if (ba::ajustes::siNo("gateway.pausarSinVer", true)) n.vista = pump_->vistaDe(idx);
    const Capa c = capaNecesaria(n);
    // Nadie lo ve: sin placa «sin señal» en su lugar (queda la última imagen).
    pump_->pausarCamara(idx, c == Capa::Nada && n.ruta.kind == MediaRoute::Kind::Program);
    // La media es la alta topada a 360p: el tope va ANTES del pedido (que arranque chica).
    bool cambioMedia = false;
    {
        std::lock_guard<std::mutex> l(calidadMu_);
        const bool media = c == Capa::Media;
        if (media != (mediaDe_.count(pid) > 0)) {
            cambioMedia = true;
            if (media)
                mediaDe_.insert(pid);
            else
                mediaDe_.erase(pid);
        }
    }
    if (cambioMedia) enviarCalidadGrilla(pid);
    if (transceptorDe(c) != s->capaPedida() || cambioMedia) {
        if (c == Capa::Nada && n.ruta.kind == MediaRoute::Kind::Program)
            log_.info(llenar(traducir("gateway", "capas: a %1 no lo ve nadie (tarjeta: %2): se pausa su cámara"),
                             {pid, nombreMirada(n.vista)}));
        else
            log_.info(llenar(traducir("gateway", "capas: a %1 se le pide la %2"), {pid, nombreCapa(c)}));
        // Desde cuándo se espera la HD (para medir cuánto tarda en llegar: alLlegarHd). Solo
        // al cambiar de transceptor (entre la media y la alta no hay fundido: es el mismo).
        std::lock_guard<std::mutex> l(capasMu_);
        if (transceptorDe(c) != Capa::Alta)
            pedidoAltaMs_.erase(pid);
        else if (s->capaPedida() != Capa::Alta)
            pedidoAltaMs_[pid] = Grillas::reloj();
    }
    s->pedirCapa(c);
}

void SignalingServer::alLlegarHd(const std::string& pid, const std::string& persona, int idx, int ms) {
    if (pump_ != nullptr) pump_->fundirVideo(idx, ms);
    if (grillas_ != nullptr) grillas_->fundir(persona, ms);
    // La medida de la prueba final: cuánto tardó la HD desde que se la pidió.
    long long espera = -1;
    {
        std::lock_guard<std::mutex> l(capasMu_);
        if (const auto it = pedidoAltaMs_.find(pid); it != pedidoAltaMs_.end()) {
            espera = Grillas::reloj() - it->second;
            pedidoAltaMs_.erase(it);
        }
    }
    log_.info(llenar(traducir("gateway", "capas: llegó la HD de %1 (%2 ms desde el pedido); fundido de %3 ms"),
                     {pid, espera >= 0 ? std::to_string(espera) : std::string("?"), std::to_string(ms)}));
    // La prueba de sala mide cuánto tarda la HD de cada uno (su informe).
    if (espera >= 0 && prueba_.esDePrueba(pid))
        broadcastToHosts("prueba-sala-hd", json{{"id", pid}, {"ms", espera}});
}

// --- La prueba de sala --------------------------------------------------------------------

json SignalingServer::estadoPruebaSala() const {
    json j = prueba_.estado(nowMs(), true);
    j["ok"] = true;
    return j;
}

json SignalingServer::abrirPruebaSala(int64_t duracionMs, std::optional<bool> directa) {
    std::string hex;
    if (!ba::security::randomSecretHex(16, hex)) return json{{"ok", false}, {"error", "entropy"}};
    const int64_t ahora = nowMs();
    // Renovar conserva la credencial que ya tienen los participantes.
    const json antes = prueba_.estado(ahora, true);
    const bool yaEstaba = antes.value("activa", false);
    const std::string credencial = yaEstaba ? antes.value("credencial", hex) : hex;
    if (!prueba_.abrir(credencial, ahora, ahora + duracionMs)) return json{{"ok", false}, {"error", "duracion"}};
    if (!yaEstaba)
        log_.info(llenar(traducir("gateway", "prueba de sala: abierta por %1 s (credencial de prueba emitida)"),
                         {std::to_string(duracionMs / 1000)}));
    if (directa) {
        prueba_.setDirecta(*directa, ahora);
        room_.setDirecta(prueba_.directa(), ahora);
    }
    broadcastToHosts("prueba-sala", prueba_.estado(ahora, false));
    return estadoPruebaSala();
}

json SignalingServer::directaPruebaSala(bool on) {
    const int64_t ahora = nowMs();
    if (!prueba_.setDirecta(on, ahora)) return json{{"ok", false}, {"error", "sin_prueba"}};
    room_.setDirecta(on, ahora);
    if (on)
        log_.warn(traducir("gateway", "prueba de sala: ENTRADA DIRECTA PARA TODOS prendida (cualquiera entra sin lobby)"), 0);
    else
        log_.info(traducir("gateway", "prueba de sala: entrada directa apagada (vuelve el lobby)"));
    broadcastToHosts("prueba-sala", prueba_.estado(ahora, false));
    return estadoPruebaSala();
}

json SignalingServer::cerrarPruebaSala(const std::string& motivo) {
    // Los de prueba que siguen en la sala (la sala manda: los marcados), más los que
    // la prueba anotó y todavía no terminaron de entrar.
    std::set<std::string> ids;
    for (const std::string& id : prueba_.cerrar()) ids.insert(id);
    for (const std::string& id : room_.idsDePrueba()) ids.insert(id);
    room_.setDirecta(false, nowMs());
    int echados = 0;
    for (const std::string& id : ids)
        if (room_.kick(id) == Room::kOk) ++echados;
    log_.info(llenar(traducir("gateway", "prueba de sala: terminada (%1); credencial revocada, %2 participantes de prueba fuera"),
                     {motivo, std::to_string(echados)}));
    json j{{"ok", true}, {"activa", false}, {"directa", false}, {"echados", echados}, {"motivo", motivo}};
    broadcastToHosts("prueba-sala", j);
    return j;
}

void SignalingServer::tickPruebaSala(int64_t ahora) {
    if (prueba_.vencida(ahora)) cerrarPruebaSala("vencida");
    // El secreto de medir la conexión, vencido, se olvida.
    std::lock_guard<std::mutex> l(medirRedMu_);
    if (!medirRedSecreto_.empty() && ahora >= medirRedVenceMs_) {
        medirRedSecreto_.clear();
        medirRedVenceMs_ = 0;
    }
}

json SignalingServer::medidaPruebaSala(const json& medida) {
    prueba_.ponerMedida(medida, nowMs());
    // De vuelta, lo que mandan las máquinas que generan contra esta (para su informe).
    return prueba_.generadores(nowMs());
}

// --- La prueba de capacidad (docs/funciones/CAPACIDAD.md) -----------------------------------

json SignalingServer::abrirMedirRed(int64_t duracionMs) {
    if (duracionMs <= 0 || duracionMs > 180000) return json{{"ok", false}, {"error", "duracion"}};
    std::string hex;
    if (!ba::security::randomSecretHex(16, hex)) return json{{"ok", false}, {"error", "entropy"}};
    std::lock_guard<std::mutex> l(medirRedMu_);
    medirRedSecreto_ = hex;
    medirRedVenceMs_ = nowMs() + duracionMs;
    return json{{"ok", true}, {"secreto", hex}, {"venceMs", medirRedVenceMs_}};
}

void SignalingServer::cerrarMedirRed() {
    std::lock_guard<std::mutex> l(medirRedMu_);
    medirRedSecreto_.clear();
    medirRedVenceMs_ = 0;
}

bool SignalingServer::atenderCapacidad(long long fd, const std::string& method, const std::string& path, const std::string& query,
                                       const std::string& headers, std::uint32_t clientIp) {
    // La medida de esta máquina para el probador de otro equipo: con la credencial de la
    // prueba en una cabecera (nunca en la URL: queda en registros y en el historial).
    if (path == "/api/prueba-sala/medida" && method == "GET") {
        if (!ipAttemptAllowed(clientIp)) {
            http::sendResponse(fd, 429, "application/json", R"({"ok":false,"error":"rate"})");
            return true;
        }
        const std::string cred = http::getHeader(headers, "X-BA-Prueba");
        if (cred.size() < 16 || !prueba_.credencialValida(cred, nowMs())) {
            ipRecordFailure(clientIp);
            http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"credencial"})");
            return true;
        }
        // La que genera manda lo suyo (su CPU, su red, su ficha) en una cabecera.
        if (const std::string g = http::getHeader(headers, "X-BA-Generador"); !g.empty() && g.size() <= PruebaSala::kMaxGeneradorBytes)
            prueba_.ponerGenerador(json::parse(g, nullptr, false), nowMs());
        json r = prueba_.medida(nowMs());
        if (r.is_null()) r = json{{"medida", nullptr}};
        r["ok"] = true;
        r["participantes"] = prueba_.estado(nowMs(), false).value("participantes", 0);
        http::sendResponse(fd, 200, "application/json", r.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace),
                           "Cache-Control: no-store\r\n");
        return true;
    }
    // Relleno para medir la conexión «ida y vuelta» por el túnel (lo pide esta misma app a
    // su dirección pública). Con el secreto de abrirMedirRed; sin él, nada.
    if (path == "/api/capacidad/relleno" && method == "GET") {
        if (!ipAttemptAllowed(clientIp)) {
            http::sendResponse(fd, 429, "application/json", R"({"ok":false,"error":"rate"})");
            return true;
        }
        const std::string sec = http::getHeader(headers, "X-BA-Medir");
        bool vale = false;
        {
            std::lock_guard<std::mutex> l(medirRedMu_);
            vale = !medirRedSecreto_.empty() && nowMs() < medirRedVenceMs_ && sec.size() == medirRedSecreto_.size() &&
                   ba::security::igualesEnTiempoConstante(sec, medirRedSecreto_);
        }
        if (!vale) {
            ipRecordFailure(clientIp);
            http::sendResponse(fd, 401, "application/json", R"({"ok":false,"error":"secreto"})");
            return true;
        }
        const auto q = http::parseQuery(query);
        long long kb = q.count("kb") ? http::parseLong(q.at("kb"), 256) : 256;
        kb = std::clamp(kb, 1LL, 4096LL);
        // Bytes que no se comprimen (si algo del camino comprime, la medida no miente).
        static const std::string kAzar = [] {
            std::string b(1 << 16, '\0');
            std::uint32_t x = 0x9e3779b9u;
            for (char& c : b) {
                x ^= x << 13;
                x ^= x >> 17;
                x ^= x << 5;
                c = static_cast<char>(x & 0xff);
            }
            return b;
        }();
        const std::size_t total = static_cast<std::size_t>(kb) * 1024;
        std::string cuerpo;
        cuerpo.reserve(total);
        while (cuerpo.size() < total) cuerpo.append(kAzar, 0, std::min(kAzar.size(), total - cuerpo.size()));
        http::sendResponse(fd, 200, "application/octet-stream", cuerpo, "Cache-Control: no-store\r\n");
        return true;
    }
    return false;
}

void SignalingServer::revisarCapasTodas() {
    std::vector<std::string> pids;
    {
        std::lock_guard<std::mutex> lock(sessLock_);
        for (const auto& [pid, idx] : sessionOf_) pids.push_back(pid);
    }
    for (const std::string& pid : pids) revisarCapas(pid);
}

// --- F3: lo que cuesta decodificar ---------------------------------------------------------

void SignalingServer::bucleCarga() {
    ba::platform::nombrarHilo("ba-gw-carga");
    cargavideo::Medidor medidor;
    int vuelta = 0;
    while (!stop_.load()) {
        for (int i = 0; i < 5 && !stop_.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (stop_.load()) break;
        // Cada 250 ms: ¿cambió cómo mira la interfaz la tarjeta de alguien? (una tarjeta que
        // aparece en pantalla vuelve a pedir su cámara enseguida, no a los 2 s del otro hilo).
        if (pump_ != nullptr) {
            std::vector<std::pair<std::string, int>> sesiones;
            {
                std::lock_guard<std::mutex> l(sessLock_);
                for (const auto& [pid, idx] : sessionOf_) sesiones.emplace_back(pid, idx);
            }
            std::map<int, Mirada> ahora;
            for (const auto& [pid, idx] : sesiones) {
                const Mirada m = pump_->vistaDe(idx);
                ahora[idx] = m;
                const auto it = vistas_.find(idx);
                if (it == vistas_.end() || it->second != m) revisarCapas(pid);
            }
            vistas_ = std::move(ahora);
        }
        hub_.sondearSenal(); // cada 250 ms: ¿el hilo de señalización de libwebrtc atiende?
        // Cada segundo: la carga y los cps de la capa baja.
        if (++vuelta >= 4) {
            vuelta = 0;
            ajustarCps(medidor);
            ajustarTopeRetorno();
        }
    }
}

void SignalingServer::ajustarCps(cargavideo::Medidor& medidor) {
    AjustesCps a;
    a.activo = ba::ajustes::siNo("gateway.cps.segunCarga", true);
    a.subir = ba::ajustes::numero("gateway.cps.subirPct", 85);
    a.bajar = std::min(a.subir - 1, ba::ajustes::numero("gateway.cps.bajarPct", 70));
    a.sostenerBajarMs = ba::ajustes::sAMs("gateway.cps.recuperarS", 10);
    a.perdidosTope = ba::ajustes::numero("gateway.cps.perdidosPct", 5);
    const double minimo = std::clamp(ba::ajustes::numero("gateway.cps.minimo", 7.5), 1.0, 15.0);
    a.niveles = minimo < 10 ? std::vector<double>{15, 10, minimo} : std::vector<double>{15, minimo};
    if (minimo >= 15) a.niveles = {15};

    const MedidaCarga m = medidor.medir();
    const std::int64_t ahora = Grillas::reloj();

    // Los que mandan la baja ahora (los de la alta no se tocan; los pausados no mandan nada).
    std::vector<CandidatoCps> candidatos;
    int pausados = 0, enBaja = 0, enAlta = 0;
    std::vector<std::pair<std::string, int>> sesiones;
    {
        std::lock_guard<std::mutex> l(sessLock_);
        for (const auto& [pid, idx] : sessionOf_) sesiones.emplace_back(pid, idx);
    }
    std::set<std::string> media;
    {
        std::lock_guard<std::mutex> l(calidadMu_);
        media = mediaDe_;
    }
    std::set<std::string> presentes;
    // Por invitado: qué capas manda (las que se le pidió prender) y cuánto entra de cada una.
    // Fuera del instante de un cambio, nadie tendría que mandar las dos.
    json invitados = json::array();
    int mandanDos = 0, enMedia = 0;
    double kbpsAlta = 0, kbpsBaja = 0;
    std::map<int, std::pair<WebrtcHub::EntradaCamara, std::int64_t>> entrada;
    {
        for (const auto& [pid, idx] : sesiones) {
            presentes.insert(pid);
            WebrtcSession* s = hub_.session(idx);
            if (s == nullptr) continue;
            const WebrtcHub::EntradaCamara e = hub_.entradaCamara(idx);
            double ka = 0, kb = 0;
            if (const auto it = entradaAntes_.find(idx); it != entradaAntes_.end() && ahora > it->second.second) {
                const double seg = static_cast<double>(ahora - it->second.second) / 1000.0;
                if (e.alta >= it->second.first.alta) ka = static_cast<double>(e.alta - it->second.first.alta) * 8 / 1000 / seg;
                if (e.baja >= it->second.first.baja) kb = static_cast<double>(e.baja - it->second.first.baja) * 8 / 1000 / seg;
            }
            entrada[idx] = {e, ahora};
            kbpsAlta += ka;
            kbpsBaja += kb;
            if (!s->conCapas()) continue;
            const CapasActivas act = s->capasActivas();
            if (act.alta && act.baja) ++mandanDos;
            const bool esMedia = media.count(pid) > 0;
            if (esMedia) ++enMedia;
            invitados.push_back({{"id", pid},
                                 {"capa", esMedia ? "media" : nombreCapa(s->capaPedida())},
                                 {"activas", act.alta && act.baja ? "alta+baja" : act.alta ? "alta" : act.baja ? "baja" : "nada"},
                                 {"kbps_alta", std::lround(ka)},
                                 {"kbps_baja", std::lround(kb)}});
            const Capa c = s->capaPedida();
            if (c == Capa::Nada) ++pausados;
            if (c == Capa::Alta) ++enAlta;
            if (c != Capa::Baja) continue;
            ++enBaja;
            if (pid.rfind("remoto:", 0) == 0) continue; // la asamblea: con la palabra va en alta
            CandidatoCps k;
            k.id = pid;
            k.alto = grillas_ != nullptr ? grillas_->altoDe("sala:" + pid) : 0;
            candidatos.push_back(std::move(k));
        }
    }
    entradaAntes_ = std::move(entrada);

    std::vector<std::pair<std::string, double>> enviar;
    {
        std::lock_guard<std::mutex> l(cpsMu_);
        cps_.ajustes(a);
        const int antes = cps_.escalon();
        const double carga = ControlCps::carga(m, a.presupuestoMs, a.perdidosTope);
        if (cps_.medir(carga, m, ahora))
            log_.info(llenar(traducir("gateway", "video: carga del motor de video %1; los cps de la capa baja pasan del escalón %2 al %3 (de %4)"),
                             {carga < 0 ? std::string("?") : std::to_string(static_cast<int>(carga)), std::to_string(antes),
                              std::to_string(cps_.escalon()), std::to_string(cps_.escalonMax())}));
        const std::map<std::string, double> reparto = cps_.repartir(candidatos);
        std::map<std::string, int> porCps;
        for (const auto& [pid, cps] : reparto) {
            const auto it = cpsEnviado_.find(pid);
            const double tenia = it != cpsEnviado_.end() ? it->second : 15.0; // la página arranca en 15
            if (std::abs(tenia - cps) > 0.01) {
                cpsEnviado_[pid] = cps;
                enviar.emplace_back(pid, cps);
            }
            char k[16];
            std::snprintf(k, sizeof(k), "%g", cps);
            ++porCps[k];
        }
        // Los que se fueron, fuera de la cuenta.
        for (auto it = cpsEnviado_.begin(); it != cpsEnviado_.end();)
            it = presentes.count(it->first) > 0 ? std::next(it) : cpsEnviado_.erase(it);
        const cargavideo::Decodificadores dec = cargavideo::decodificadores();
        estadoCarga_ = {{"pausarSinVer", ba::ajustes::siNo("gateway.pausarSinVer", true)},
                        // `alta` cuenta también a los de la media (mismo transceptor, topado a 360p).
                        {"capas", {{"nada", pausados}, {"baja", enBaja}, {"media", enMedia}, {"alta", enAlta},
                                   {"mandan_dos", mandanDos}}},
                        {"entra_kbps", {{"alta", std::lround(kbpsAlta)}, {"baja", std::lround(kbpsBaja)}}},
                        {"invitados", std::move(invitados)},
                        {"decodificadores", {{"trabajando", dec.trabajando}, {"en_pausa", dec.enPausa}}},
                        {"cpsBaja", porCps},
                        {"control", cps_.estado()},
                        {"medidor", medidor.estado()}};
    }
    for (const auto& [pid, cps] : enviar) sendToGuest(pid, json{{"type", "cps-baja"}, {"cps", cps}});
}

json SignalingServer::estadoCargaVideo() const {
    std::lock_guard<std::mutex> l(cpsMu_);
    return estadoCarga_;
}

void SignalingServer::ajustarTopeRetorno() {
    const std::int64_t ahora = Grillas::reloj();
    const CpuMaquina::Lectura cpu = cpuTope_.medir();
    MedidaRetorno m;
    m.cpuMaquina = cpu.maquinaPct;
    m.cpuGateway = cpu.procesoPct;

    // Los cps del retorno: a cada sesión, lo que la fuente le dio (localVideoFrames) y lo que
    // le salió de verdad (retornoCuadros). Cuentan las que ya recibieron algo antes de esta
    // vuelta: la que recién entra espera su primer cuadro clave, eso no es «no llega».
    std::map<int, std::pair<std::uint64_t, std::uint64_t>> contadores;
    std::uint64_t dados = 0, salidos = 0;
    int oyentes = 0, estables = 0;
    for (int idx = 1; idx <= hub_.sessions(); ++idx) {
        WebrtcSession* s = hub_.session(idx);
        if (s == nullptr || !s->connected()) continue;
        const std::uint64_t dado = s->localVideoFrames(), salido = s->retornoCuadros();
        contadores[idx] = {dado, salido};
        const auto it = retornoAntes_.find(idx);
        if (it == retornoAntes_.end() || dado <= it->second.first) continue;
        ++oyentes;
        if (it->second.second == 0 || salido < it->second.second) continue;
        dados += dado - it->second.first;
        salidos += salido - it->second.second;
        ++estables;
    }
    const double seg = retornoAntesMs_ > 0 ? static_cast<double>(ahora - retornoAntesMs_) / 1000.0 : 0;
    if (estables > 0 && seg > 0.2) {
        m.cpsDebido = static_cast<double>(dados) / seg / estables;
        m.cpsLogrado = static_cast<double>(salidos) / seg / estables;
    }
    m.oyentes = oyentes;
    retornoAntes_ = std::move(contadores);
    retornoAntesMs_ = ahora;

    // El codificador del retorno: lo que descartó (cola llena, sin respuesta) contra lo que
    // codificó, sumando todas las calidades de todos los flujos.
    std::uint64_t codif = 0, desc = 0;
    for (const json& f : hub_.retornoCompartido())
        for (const json& c : f.value("capas", json::array())) {
            codif += c.value("cuadros", std::uint64_t{0});
            desc += c.value("descartados", std::uint64_t{0});
        }
    if (codif >= codifAntes_ && desc >= descAntes_ && (codif - codifAntes_) + (desc - descAntes_) > 0)
        m.descartesPct = 100.0 * static_cast<double>(desc - descAntes_) /
                         static_cast<double>((codif - codifAntes_) + (desc - descAntes_));
    codifAntes_ = codif;
    descAntes_ = desc;

    AjustesTope a;
    a.fijo = altoDeAjusteTope(ba::ajustes::texto("retorno.tope", "auto"));
    const std::vector<CapaRetorno> capas = capasRetorno();
    a.escalones = escalonesDesde(capas.empty() ? 720 : capas.front().alto);
    json estado;
    std::uint64_t cambios = 0;
    {
        std::lock_guard<std::mutex> l(cpsMu_);
        reguladorTope_.ajustes(a);
        if (reguladorTope_.medir(m, ahora)) log_.info(reguladorTope_.motivo());
        ponerTopeSala(reguladorTope_.tope());
        estado = reguladorTope_.estado(false);
        cambios = reguladorTope_.cambios();
    }
    // A la sala: un cambio (tope, modo o causa) se espera; la medida de cada segundo, no (si la
    // sala está ocupada, va la del segundo que viene). Este hilo no se queda esperando el
    // candado de la sala (Room::setRetornoTope).
    const bool cambio = cambios != cambiosEnSala_;
    if (room_.setRetornoTope(estado, cambio)) cambiosEnSala_ = cambios;
}

json SignalingServer::estadoTopeRetorno() const {
    std::lock_guard<std::mutex> l(cpsMu_);
    return reguladorTope_.estado(true);
}

void SignalingServer::enviarCalidadGrilla(const std::string& pid, bool forzar) {
    if (grillas_ == nullptr) return;
    // Qué calidad según dónde se lo ve (al aire, en una grilla, en la fila sin grilla:
    // ver nivelCalidad). El navegador se queda con la MENOR entre esta y la que haya
    // puesto el operador por la red.
    const MediaRoute r = room_.routeOf(pid);
    std::lock_guard<std::mutex> l(calidadMu_);
    const auto it = altoGrilla_.find(pid);
    std::string nivel = nivelCalidad(r, it != altoGrilla_.end() ? it->second : 0);
    // La capa MEDIA (Capas.hpp): la alta topada a 360p, también en el programa.
    if (mediaDe_.count(pid) > 0 && nivel == "libre") nivel = "360p";
    std::string& antes = calidadPedida_[pid];
    if (!forzar && antes == nivel) return;
    if (antes.empty() && nivel == "libre") {
        antes = nivel; // nunca se le pidió nada: no hay calidad que «devolverle»
        return;
    }
    antes = nivel;
    sendToGuest(pid, json{{"type", "request"}, {"what", "calidad-grilla-" + nivel}});
}

} // namespace ba::gateway
