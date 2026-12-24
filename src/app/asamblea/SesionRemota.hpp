// SPDX-License-Identifier: GPL-2.0-or-later
//
// SesionRemota: la banca virtual de cada integrante (docs/funciones/SESION-REMOTA.md).
// Un integrante entra desde el navegador (en la sala o afuera, da lo mismo) con
// su link personal y su PIN; la presidencia o el operador lo ve por la cámara y
// lo habilita; habilitado, cuenta como presente (y en las fases siguientes pide
// la palabra, habla y vota).
//
// Esta clase es la fuente de verdad del lado de la app:
//   * las credenciales: link + PIN por integrante, guardados SOLO como hash con
//     sal (Config/sesion-remota.json). El link y el PIN se muestran una vez, al
//     generarlos;
//   * el estado de cada uno: conectado, habilitado (por quién), dónde está
//     (sala/afuera), desde cuándo;
//   * el registro de la sesión (quién entró, quién lo habilitó, intentos
//     fallidos, bloqueos), que va anexado al acta;
//   * los APARATOS REGISTRADOS (gateway/Sesion.hpp): el celular de un integrante o la
//     tablet de una consola que ya dijo el PIN una vez y entra con su token guardado en
//     el navegador. Se guardan como hash con sal junto a su credencial (nunca el token),
//     viajan al gateway con ella y se revocan de a uno o todos. No son del evento: un
//     integrante y su celular siguen siendo los mismos de un evento a otro. Renovar el
//     link (generar) los da de baja: la URL que tenían ya no es la correcta.
//
// El borde de red es el gateway (src/gateway/Sesion.hpp): esta clase no habla
// con él directamente; pide lo que hace falta por las señales (`enviar`,
// `cortar`, `credencialesCambio`) y recibe sus avisos por `evento()`.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <QStringList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"

namespace ba::app {
class UsoPorVistas;
}

namespace ba::app::asamblea {

class Cuerpo;

class SesionRemota : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit aviso(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    /// [{id, nombre, banca, credencial, conectado, estado, lugar, ip, desde_ms, habilitado_por, bloqueado}]
    Q_PROPERTY(QVariantList participantes READ participantesUi NOTIFY cambio)
    /// Habilitados y conectados: los que cuentan como presentes por acá.
    Q_PROPERTY(int presentes READ presentes NOTIFY cambio)
    /// Quiénes sesionan desde el navegador ahora (los ids: la regla de presente()).
    Q_PROPERTY(QStringList presentesLista READ presentesLista NOTIFY cambio)
    Q_PROPERTY(int conectados READ conectados NOTIFY cambio)
    /// El origen público para los links (lo da el gateway): "https://…".
    Q_PROPERTY(QString origen READ origenUi NOTIFY cambio)
    /// La votación en los celulares (ver votacion()).
    Q_PROPERTY(QVariantMap votacionActual READ votacionUi NOTIFY cambio)
    Q_PROPERTY(int votoSegundos READ votoSegundos WRITE setVotoSegundos NOTIFY cambio)
    /// El PIN va adentro del QR (y en «link_con_pin»): escanear y entrar, sin tipear nada.
    Q_PROPERTY(bool pinEnQr READ pinEnQr WRITE setPinEnQr NOTIFY cambio)
    /// Acceso fijo: el link y el PIN de cada integrante se guardan (cifrados, en
    /// Credenciales/) y se pueden volver a mostrar; «Dar acceso» no los cambia. Solo
    /// cambian si se pide renovar (generar con forzar).
    Q_PROPERTY(bool accesoFijo READ accesoFijo WRITE setAccesoFijo NOTIFY cambio)

   public:
    using json = nlohmann::json;
    SesionRemota(const Cuerpo& cuerpo, std::filesystem::path datos, QObject* parent = nullptr);
    ~SesionRemota() override;

    // --- Credenciales -------------------------------------------------------------
    /// Genera (o regenera: el link anterior deja de andar) el link y el PIN de un
    /// integrante. Devuelve {link, pin, id} UNA vez, o {error}.
    /// Con el acceso fijo y uno ya guardado, devuelve ESE (mismo link y PIN) salvo
    /// `forzar` (renovar de prepo).
    json generar(const std::string& integrante, bool forzar = false);
    bool pinEnQr() const { return pinEnQr_; }
    void setPinEnQr(bool si);
    bool accesoFijo() const { return accesoFijo_; }
    void setAccesoFijo(bool si);
    /// Tiene su link y PIN guardados (se pueden volver a mostrar).
    bool accesoGuardado(const std::string& integrante) const;
    bool revocar(const std::string& integrante);
    /// Usuario y contraseña (para entrar sin el link, tipeando): la contraseña se
    /// genera (12 caracteres fáciles de dictar) y se muestra UNA vez. {usuario, clave} o {error}.
    json generarClave(const std::string& integrante, const std::string& usuario = {});
    /// Los datos de la conexión: {usuario?, email?, telefono?, nota?}. "" o el error.
    std::string setDatos(const std::string& integrante, const json& datos);
    bool tieneCredencial(const std::string& integrante) const;
    /// La lista que va al gateway: [{id, nombre, banca, sal, hash_token, hash_pin}].
    json paraGateway() const;
    /// Los orígenes de los links (sala/Direcciones): el de la red local (el que va en el
    /// link y el QR) y, aparte, el de afuera (el túnel). `motivo`: por qué no hay ninguno.
    void setOrigenes(const std::string& local, const std::string& remoto, const std::string& motivo = {});
    /// El que se usa: el de la red local; sin él, el de afuera.
    std::string origen() const { return origenLocal_.empty() ? origenRemoto_ : origenLocal_; }
    std::string origenRemoto() const { return origenRemoto_; }

    /// Muchos cambios juntos (dar o revocar los accesos de la «Prueba de asamblea»): el
    /// gateway y las vistas se enteran una sola vez, al final.
    void enLote(const std::function<void()>& f);

    // --- Estado ---------------------------------------------------------------------
    /// Un aviso del gateway (evento SSE "sesion"): conexion, entrada, intento, bloqueo.
    void evento(const json& ev);
    /// Habilita (cuenta como presente) o deshabilita. `quien`: operador, presidencia, mcp…
    std::string habilitar(const std::string& integrante, bool si, const std::string& quien);
    /// Lo saca de la sesión (corta su conexión). No revoca el link.
    std::string expulsar(const std::string& integrante, const std::string& quien, const std::string& motivo);
    json participantes() const;
    int presentes() const;
    int conectados() const;
    /// Los integrantes habilitados y conectados (para no contarlos dos veces).
    std::vector<std::string> presentesIds() const;
    /// Está sesionando desde el navegador: conectado y habilitado (cuenta como presente por acá).
    bool presente(const std::string& integrante) const;
    /// Las bancas de los habilitados y conectados.
    std::vector<std::string> presentesBancas() const;

    // --- La palabra (fase R2) ------------------------------------------------------------
    /// Darle o quitarle la palabra (lo llama la fila de oradores, asamblea/Bancas):
    /// le avisa al celular, con su tiempo; en la fase R3 también abre su audio.
    void darPalabra(const std::string& integrante, bool palabra, int segundos);
    /// La fila cambió: a cada remoto que está en la fila le dice su turno; a todos, quién habla.
    void fila(const std::vector<std::string>& cola, const std::string& alAire);
    /// «ultimo_minuto» | «terminado»: aviso en su celular.
    void avisoTiempo(const std::string& integrante, const std::string& aviso);
    /// Un mensaje cualquiera a su celular (el debate, por ejemplo).
    void mandar(const std::string& integrante, const json& msg) { emit enviar(QString::fromStdString(integrante), msg); }
    /// El primero que tiene la palabra ("" si nadie); en un debate entre remotos son dos.
    std::string conPalabra() const { return palabras_.empty() ? std::string() : palabras_.front().id; }
    bool tienePalabra(const std::string& id) const;
    /// Los que tienen la palabra, en orden: el primero va al canal 1 (BA.Remoto.1), el segundo al 2.
    std::vector<std::string> conPalabraTodos() const;
    /// El próximo remoto de la fila que no tiene la palabra ("" = ninguno): ver mediosA.
    std::string siguiente() const;
    /// «Apretar para hablar» desde la consola: le avisa al integrante que la presidencia
    /// le habla (su navegador contesta la conexión directa de la consola).
    void ptt(const std::string& integrante, bool activo, const std::string& consola);

    // --- Lo que ve el remoto en su celular -------------------------------------------------
    /// Además de su propia cámara, hasta dos canales por WebRTC que elige en el celular:
    /// [{id: "a"|"b", nombre, fuente: "programa" | <nombre de escena>}]. Vacío = solo el
    /// programa. Queda guardado. "" o el error.
    std::string setVistas(const json& vistas);
    json vistas() const;
    /// Mandarle algo a todos los conectados (el punto del orden del día, por ejemplo).
    void info(const json& campos);

    // --- La votación (fase R4) ------------------------------------------------------------
    /// Abre la votación en los celulares de los habilitados: cartel rojo con el tema,
    /// las opciones [{id, texto}] y la cuenta regresiva (`segundos` 0 = sin tiempo).
    /// `origen`: "central" (la abrió la CCU) o "app" (sin central). "" o el error.
    std::string abrirVotacion(int numero, const std::string& tema, const json& opciones, int segundos,
                              const std::string& origen);
    void pausarVotacion(bool pausa);
    /// Cierra: nadie más vota. Devuelve los votos remotos.
    json cerrarVotacion();
    /// {estado: sin|abierta|pausada|cerrada, numero, tema, opciones, hasta_ms, origen,
    ///  votos: [{id, nombre, banca, opcion, ms}], totales: {opcion: n}}.
    json votacion() const;
    /// El resultado de la sala: el voto nominal de la central (por banca, como lo da
    /// ConferenciaDcn) más los votos remotos, UN voto por integrante (vale el
    /// último; si la central no trae hora, el remoto pisa al de la central solo si
    /// votó después de que la central lo mostró). Cada voto con su origen.
    json resultadoCombinado(const json& nominalCentral) const;
    /// Le avisa a los celulares el resultado (al cerrar).
    void mostrarResultado(const json& totales);
    /// Los próximos temas (del orden del día), para la pantalla del celular.
    void setProximos(const json& lista);
    /// El tiempo para votar en el celular (segundos; 0 = sin cuenta regresiva). Se guarda.
    int votoSegundos() const { return votoSegundos_; }
    void setVotoSegundos(int s);
    /// Las opciones de un menú de votación de la central (si_no, si_no_abstencion…).
    static json opcionesDeMenu(const std::string& menu);

    // --- La consola web de la presidencia -------------------------------------------------
    /// Un acceso para la consola (/presidencia/): {link, pin, id} UNA vez, o {error}.
    json generarConsola(const std::string& nombre);
    bool revocarConsola(const std::string& id);
    /// [{id, nombre, conectada, creado_ms}]
    json consolas() const;

    // --- Los aparatos registrados (ver arriba) ------------------------------------------
    /// Los que registró el gateway y A todavía no tenía ([{de, id, sal, hash, nombre,
    /// creado_ms}], GET /api/v1/sesion/aparatos): se guardan. Devuelve los ids recibidos
    /// (para confirmárselos al gateway), también los de una credencial que ya no está.
    json incorporarAparatos(const json& pendientes);
    /// [{de, de_nombre, tipo: integrante|consola, id, nombre, creado_ms, uso_ms, conectado}]
    json aparatos() const;
    /// Revoca un aparato por su id, todos los de una credencial (`de`) o "todos". Cuántos.
    int revocarAparato(const std::string& cual);
    bool hayConsolas() const { return !consolasConectadas_.empty(); }

    // --- Registro (va al acta) ---------------------------------------------------------
    /// Si la sesión está en reserva: lo que se vota, sobre qué y quién habla no se anotan (el registro va
    /// al acta y a la carpeta del evento). Quién entra y sale, sí.
    void setReservada(std::function<bool()> f) { reservada_ = std::move(f); }
    json registro() const { return registro_; }
    std::string anexoActa() const;
    void limpiarRegistro();
    /// Segundos que se guarda la habilitación de alguien que se cayó (una recarga,
    /// un corte de red): si vuelve antes, no hay que habilitarlo de nuevo.
    int graciaS() const { return graciaS_; }

    // --- Para la interfaz --------------------------------------------------------------
    QVariantList participantesUi() const;
    QString origenUi() const { return QString::fromStdString(origen()); }
    Q_INVOKABLE QVariantMap generarUi(const QString& integrante, bool forzar = false);
    Q_INVOKABLE bool revocarUi(const QString& integrante);
    Q_INVOKABLE QVariantMap generarClaveUi(const QString& integrante, const QString& usuario);
    Q_INVOKABLE void setDatosUi(const QString& integrante, const QVariantMap& datos);
    Q_INVOKABLE QString habilitarUi(const QString& integrante, bool si);
    Q_INVOKABLE QString expulsarUi(const QString& integrante, const QString& motivo);
    QStringList presentesLista() const {
        QStringList out;
        for (const auto& id : presentesIds()) out << QString::fromStdString(id);
        return out;
    }
    /// La foto de su cámara (la última que mandó): se le pide al gateway (`fotoPedida`) cuando
    /// avisa que hay una nueva (fotoNueva), mientras alguna vista las usa (usar(vista, si,
    /// "fotos")); llega con ponerFoto y queda en ui/FotosPersonas («integrante:<id>»: en QML,
    /// Fotos.urls).
    Q_INVOKABLE void usar(QObject* vista, bool si, const QString& que = {});
    /// Una sola, ya (la atención, para comparar la cara): llega igual, con ponerFoto.
    void pedirFoto(const QString& integrante) { emit fotoPedida(integrante); }
    /// El gateway avisa que hay una foto nueva de `integrante`: se pide si alguna vista mira.
    void fotoNueva(const QString& integrante);
    QVariantMap votacionUi() const;
    /// Sin la central: abrir con un menú (si_no, si_no_abstencion…) o cerrar.
    Q_PROPERTY(QVariantList consolasUi READ consolasUi NOTIFY cambio)
    QVariantList consolasUi() const;
    Q_INVOKABLE QVariantMap generarConsolaUi(const QString& nombre);
    Q_INVOKABLE bool revocarConsolaUi(const QString& id) { return revocarConsola(id.toStdString()); }
    /// Los aparatos registrados (ver aparatos()).
    Q_PROPERTY(QVariantList aparatosUi READ aparatosUi NOTIFY cambio)
    QVariantList aparatosUi() const;
    Q_INVOKABLE int revocarAparatoUi(const QString& cual) { return revocarAparato(cual.toStdString()); }
    /// La misma foto, en bytes (JPEG; vacía si no llegó): para compararle la
    /// cara con su ficha (ui/AtencionViewModel).
    QByteArray fotoJpeg(const QString& integrante) const;
    /// La URL de esa foto para las vistas (image://personas/…, cambia con cada foto
    /// nueva); "" si no llegó ninguna.
    QString fotoUrl(const QString& integrante) const;
    /// Los canales que el remoto puede mirar en su celular (ver setVistas), con el nombre
    /// que escribió el operador ("" = el automático, que va en `nombreAuto`): si el panel
    /// mostrara el automático como texto, al guardar quedaría fijo y no seguiría a la escena.
    Q_PROPERTY(QVariantList vistasUi READ vistasUi NOTIFY cambio)
    QVariantList vistasUi() const;
    Q_INVOKABLE void setVistasUi(const QVariantList& vistas);
    void ponerFoto(const QString& integrante, const QByteArray& jpeg);

   signals:
    void cambio();
    /// Hay que reenviarle al gateway la lista de credenciales.
    void credencialesCambio();
    /// Mandarle un mensaje a un participante ("*" = a todos).
    void enviar(const QString& integrante, const nlohmann::json& msg);
    void cortar(const QString& integrante, const QString& motivo);
    void fotoPedida(const QString& integrante);
    /// El gateway registró aparatos nuevos: hay que ir a buscarlos (incorporarAparatos).
    void aparatosPorBuscar();
    void fotoLista(const QString& integrante);
    /// Algo para avisarle al operador (un bloqueo, alguien que espera).
    void aviso(const QString& texto, const QString& nivel);
    /// Un remoto pidió la palabra (o canceló su pedido) desde el celular.
    void pedidoPalabra(const QString& integrante, bool pedir);
    /// La consola de la presidencia pide algo (habilitar, dar la palabra, votar…).
    void accionConsola(const QString& consola, const nlohmann::json& msg);
    /// Se conectó o se fue una consola (para mandarle el estado).
    void consolaConexion(const QString& consola, bool conectada);
    /// R3: quién manda audio y video a la sala (el remoto con la palabra; "" = nadie).
    /// Quiénes mandan audio y video a la sala (hasta dos), en orden de canal. `siguiente`: el
    /// próximo remoto de la fila (conectado, habilitado, sin la palabra): su cámara se
    /// precarga en la sala (la capa alta, src/gateway/Capas.hpp) sin ir al aire ("" = nadie).
    void mediosA(const QStringList& integrantes, const QString& siguiente);
    /// Volvió a entrar (o recargó la página): lo que no es de acá (el debate) se le reenvía.
    void volvio(const QString& integrante);

   private:
    struct Estado {
        bool conectado = false;
        bool habilitado = false;
        std::string habilitadoPor, lugar, ip;
        std::int64_t desdeMs = 0;      // conectado desde
        std::int64_t cayoMs = 0;       // se desconectó (para la gracia)
        std::int64_t bloqueadoHasta = 0;
    };
    void cargar();
    void guardar() const;
    void anotar(const std::string& que, const std::string& integrante, const json& extra = {});
    json integrante(const std::string& id) const; ///< null si ya no está en el Cuerpo
    /// Lo creó la «Prueba de asamblea» (Cuerpo::esDePrueba): sin avisos sueltos al operador.
    bool dePrueba(const std::string& id) const;
    int lote_ = 0; ///< enLote: dentro de un lote los avisos esperan al final
    bool pendienteCred_ = false, pendienteCambio_ = false;
    void avisarCredenciales() {
        if (lote_ > 0) pendienteCred_ = true;
        else emit credencialesCambio();
    }
    void avisarCambio() {
        if (lote_ > 0) pendienteCambio_ = true;
        else emit cambio();
    }
    /// Su nombre y su banca, o `siNo` / "" si lo borraron del Cuerpo (un voto, un aviso o
    /// un evento suyo pueden llegar después: no hay que tirar con json().value()).
    std::string nombreDe(const std::string& id, const std::string& siNo) const;
    std::string bancaDe(const std::string& id) const;
    void mandarEstado(const std::string& id);

    const Cuerpo& cuerpo_;
    std::filesystem::path archivo_;
    std::filesystem::path archivoRegistro_;
    json credenciales_ = json::object(); // id -> {sal, hash_token, hash_pin, creado_ms}
    std::map<std::string, Estado> estado_;
    json registro_ = json::array();
    std::function<bool()> reservada_;
    std::set<std::string> hablaronEnReserva_;
    bool esReservado(const std::string& que, const std::string& id);
    std::string origenLocal_, origenRemoto_, motivoOrigen_;
    /// El link (`frag` sobre el origen que corresponde) y, si hay túnel, el de afuera aparte.
    void ponerLinks(json& out, const std::string& frag) const;
    int graciaS_ = 120;
    int votoSegundos_ = 60;
    std::unique_ptr<UsoPorVistas> usos_;
    void pedirFotos();
    struct Palabra {
        std::string id;
        int segundos = 0;       ///< lo que se le dio (para reenviárselo si vuelve)
        long long desdeMs = 0;
    };
    std::vector<Palabra> palabras_; ///< hasta dos (un debate); el resto, uno
    std::string siguiente_;         ///< el primero de la fila que es remoto (habilitado y conectado)
    void emitirMedios();
    json vistas_ = json::array();
    json consolas_ = json::object();          // id -> {nombre, sal, hash_token, hash_pin, creado_ms}
    std::set<std::string> consolasConectadas_;
    std::map<std::string, int> turnos_; // lo último que se le dijo a cada uno
    json ultimaInfo_ = json::object();
    struct Votacion {
        std::string estado = "sin";  // sin | abierta | pausada | cerrada
        int numero = 0;
        bool reservada = false; ///< se abrió en reserva
        std::string tema, origen;
        json opciones = json::array();
        std::int64_t hastaMs = 0, abiertaMs = 0;
        std::map<std::string, std::pair<std::string, std::int64_t>> votos; // id -> (opcion, ms)
    } vot_;
    json mensajeVotacion(const std::string& id) const;
    /// La credencial (integrante o «consola:<c>») donde viven sus aparatos, o null.
    json* credencialDe(const std::string& de);
    /// Los aparatos de una credencial para el gateway: [{id, sal, hash}].
    static json aparatosParaGateway(const json& credencial);
    bool pinEnQr_ = false;
    bool accesoFijo_ = false;
    /// Nombre en el CredentialStore del link y PIN guardados de un integrante.
    std::string nombreSecreto(const std::string& id) const;
    /// {link, link_con_pin?, qr, aviso?} de un token y un PIN.
    json armarAcceso(const json& integrante, const std::string& token, const std::string& pin) const;
    void mandarVotacion();
};

} // namespace ba::app::asamblea
