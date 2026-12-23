// ============================================================================
// src/app/agent/AgentViewModel.hpp — Pestaña Asistente: chat con el LLM que
// maneja la app por MCP
//
// La pestaña corre, en una terminal propia (TerminalSession + TerminalView),
// la interfaz OFICIAL del agente elegido, ya conectada al servidor MCP de la
// app (puente stdio ba-mcp: sin token en ningun archivo) y con el prompt del
// sistema de Broadcast Appliance:
//
//   claude-cuenta   Claude Code con la suscripcion Pro/Max (login en la TUI)
//   claude-api      Claude Code con clave de API de Anthropic
//   gemini-cuenta   Antigravity CLI con la cuenta de Google (login en la TUI)
//   gemini-api      Antigravity CLI con clave de API de Google AI Studio
//   opencode-go     opencode con la suscripcion OpenCode Go (/connect)
//   openrouter      opencode con clave de OpenRouter
//
// Los agentes se instalan desde la pestaña (version FIJADA y SHA-256, ver
// agentes.json) en <sistema>/Agentes/, y todo lo que guardan (sesiones,
// logins, historial) va a Credenciales/agentes/: portable, fuera del perfil
// del usuario, y a salvo de las actualizaciones. Las claves de API, cifradas
// en Credenciales/ y solo en el entorno del proceso del agente.
//
// Alertas: cada disparo de un disparador (AlertEngine) con "llm" le llega al
// agente (agrupadas si llegan juntas) y lo despierta... salvo que un ROL activo
// lo reclame (ver Roles/Despachador): entonces lo atiende un agente de un solo
// tiro (con OpenCode, en esta misma conversación; ver Rol::aparte).
//
// UNA CONVERSACIÓN POR EVENTO (SesionesEvento): cada asistente retoma la del
// evento abierto al arrancar (opencode --session, claude --resume) y lo
// automático cae ahí. Con OpenCode, además, lo automático no se escribe en la
// terminal: va por la API del servidor compartido, en cola (EnvioOpencode).
//
// Esta clase tambien sabe LANZAR agentes: el interactivo (una terminal) y los
// de un tiro (`launchOptionsHeadless`: -p, salida en JSON, sin consola), con
// el mismo motor instalado, las mismas credenciales y el puente ba-mcp con
// `--rol`. Es el unico lugar que conoce a cada motor.
// ============================================================================
#pragma once

#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <QVariantList>
#include <QVariantMap>

#include "comun/JsonSignals.hpp"

#include <atomic>
#include <QTimer>

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <thread>

#include "agent/DiscoAgentes.hpp"
#include "agent/Lanzamiento.hpp"
#include "agent/SesionesEvento.hpp"
#include "term/TerminalSession.hpp"
#include "ui/CapturaError.hpp"

class QProcess;

namespace ba::app {
class AppRuntime;
class VentanillaMotor;
}

namespace ba::app::agent {

class AlertEngine;
class EnvioOpencode;

class AgentViewModel : public QObject {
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
    /// Control del sistema (ver controlSistema()).
    Q_PROPERTY(QVariantMap controlSistema READ controlSistema NOTIFY controlSistemaCambio)
    /// La seguridad en vivo: {hay_aire, herramientas: [las de aire]}. Cambia con lo que sale
    /// (lo avisa quien la arma: setAireInfo y aireCambio).
    Q_PROPERTY(QVariantMap aire READ aireUi NOTIFY aireCambio)
    Q_PROPERTY(QObject* session READ session CONSTANT)
    Q_PROPERTY(QVariantList providers READ providers CONSTANT)
    Q_PROPERTY(QString provider READ provider NOTIFY configChanged)
    Q_PROPERTY(QVariantMap current READ current NOTIFY configChanged)
    Q_PROPERTY(QString model READ model NOTIFY configChanged)
    Q_PROPERTY(bool hasKey READ hasKey NOTIFY configChanged)
    /// Todavía no se eligió con qué anda (version.json: «asistente»: «elegir»).
    Q_PROPERTY(bool porElegir READ porElegir NOTIFY configChanged)
    Q_PROPERTY(bool alertsToChat READ alertsToChat NOTIFY configChanged)
    Q_PROPERTY(bool autoStart READ autoStart NOTIFY configChanged)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY configChanged)
    Q_PROPERTY(bool installed READ installed NOTIFY installChanged)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY installChanged)
    Q_PROPERTY(QString installedVersion READ installedVersion NOTIFY installChanged)
    Q_PROPERTY(bool installing READ installing NOTIFY installChanged)
    Q_PROPERTY(double installProgress READ installProgress NOTIFY installChanged)
    Q_PROPERTY(QString installText READ installText NOTIFY installChanged)
    // Actualizar desde la fuente oficial (sin esperar una version nueva del
    // sistema). Ver checkUpdate().
    Q_PROPERTY(bool checkingUpdate READ checkingUpdate NOTIFY latestChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY latestChanged)
    Q_PROPERTY(bool newerAvailable READ newerAvailable NOTIFY latestChanged)
    Q_PROPERTY(bool usingChosenVersion READ usingChosenVersion NOTIFY configChanged)
    Q_PROPERTY(QString pinnedVersion READ pinnedVersion NOTIFY configChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    /// Lo que se ve ahora en la terminal del asistente (sus últimas líneas, sin el historial):
    /// para quien lo mira desde otro lado (el tablero web, la barra del asistente). Avisa como
    /// mucho dos veces por segundo.
    Q_PROPERTY(QString pantalla READ pantalla NOTIFY pantallaCambio)
    /// OJO CON LA SEÑAL. Esto avisaba por `runningChanged`, que es de otra
    /// cosa: el servidor MCP arranca DESPUES de que la interfaz se dibuja, asi
    /// que el enlace de QML se evaluaba en false y se quedaba ahi hasta que el
    /// agente arrancara o parara. Si nunca arrancaba —porque falta la clave,
    /// por ejemplo— el cartel de «el servidor MCP esta apagado» quedaba puesto
    /// con el MCP andando. Un estado pegado se ve exactamente igual que uno
    /// real, y manda a buscar donde no es.
    Q_PROPERTY(bool mcpReady READ mcpReady NOTIFY mcpReadyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)
    Q_PROPERTY(QVariantList alerts READ alerts NOTIFY alertsChanged)
    Q_PROPERTY(QVariantList events READ events NOTIFY alertsChanged)
    /// LIMPIEZA: por cada motor de agente (claude, antigravity, opencode, pi) lo que ocupa
    /// en el disco: [{runtime, versiones: [{version, bytes, enUso}], bytesPrograma,
    /// bytesChats, bytesPerfil, enUso}]. Los chats se acumulan en su perfil
    /// (Credenciales/agentes/<motor>), al lado del login. Se recalcula con
    /// `revisarLimpieza`.
    Q_PROPERTY(QVariantList limpieza READ limpieza NOTIFY limpiezaChanged)
    /// Cuál de los asistentes es: "evento" (con el que se arma y se trabaja el evento)
    /// o "automatizacion" (el que atiende las alertas del sistema, siempre levantado,
    /// para que no caigan en la charla del otro). Cada uno con su motor, su terminal,
    /// su conversación y su configuración.
    Q_PROPERTY(QString instancia READ instancia CONSTANT)
    /// La conversación DEL EVENTO que usa este asistente (su id: «ses_…» de OpenCode, el
    /// uuid de Claude; "" si todavía no hay o el motor no la guarda). Una por evento y por
    /// asistente: se retoma al reiniciar la app o al volver a abrir el evento, y lo
    /// automático (avisos, novedades, encargos de roles) cae ahí. Ver SesionesEvento.
    Q_PROPERTY(QString sesionEvento READ sesionEvento NOTIFY sesionEventoChanged)
   public:
    /// `ventanilla`: lo de la configuración (el modelo local: contexto, capas en la GPU) se
    /// lee de la foto del motor (F3-03).
    AgentViewModel(AppRuntime& rt, VentanillaMotor& ventanilla, AlertEngine& alerts, const QString& instancia = "evento",
                   QObject* parent = nullptr);
    QString instancia() const { return instancia_; }
    ~AgentViewModel() override;
    QString sesionEvento() const;
    /// Empieza otra conversación para este evento (la guardada se olvida; si el asistente
    /// corre, se relanza con la nueva). Lo que había queda en el historial del motor.
    Q_INVOKABLE void nuevaConversacion();
    /// La conversación del evento en el servidor compartido de OpenCode, para que un
    /// encargo de rol caiga ahí (`opencode run --server … --session …`). Vacía si este
    /// asistente no es OpenCode, no corre o no tiene sesión.
    struct SesionCompartida {
        QString url, clave, sesion, proveedor, carpeta;
    };
    SesionCompartida sesionCompartida() const;
    /// De dónde saca los encargos de roles la conversación del evento (la del asistente
    /// de automatización: lo pone AsistenteViewModel).
    void setSesionDeEncargos(std::function<SesionCompartida()> fn) { sesionDeEncargos_ = std::move(fn); }

    QObject* session() const { return session_.get(); }
    QString pantalla() const;
    /// Un aviso automático para la conversación del evento (como las alertas y las novedades,
    /// en cola: no corta una respuesta ni lo que escribe el operador). Nada si no corre.
    void avisoAutomatico(const QString& texto) {
        if (running()) entregarAutomatico(texto);
    }
    QVariantList providers() const;
    QString provider() const { return provider_; }
    QVariantMap current() const;
    QString model() const { return model_; }
    bool hasKey() const;
    bool porElegir() const { return porElegir_; }
    bool alertsToChat() const { return alertsToChat_; }
    bool autoStart() const { return autoStart_; }
    int fontSize() const { return fontSize_; }
    bool installed() const;
    /// Hay un agente usable pero de una version distinta a la que fija esta
    /// version del sistema: se puede seguir usando y se ofrece actualizarlo.
    bool updateAvailable() const;
    /// Version instalada que se va a usar ("" si no hay ninguna).
    QString installedVersion() const;
    bool installing() const { return installing_; }
    double installProgress() const { return installProgress_; }
    QString installText() const { return installText_; }
    bool checkingUpdate() const { return checking_; }
    /// La ultima version publicada del agente actual, si ya se consulto ("" si no).
    QString latestVersion() const;
    /// La publicada es mas nueva que la que se usa.
    bool newerAvailable() const;
    /// Se usa una version elegida desde la pestaña (Agentes/versiones.json) y
    /// no la que fija esta version del sistema.
    bool usingChosenVersion() const;
    /// La que fija esta version del sistema (agentes.json, compilado).
    QString pinnedVersion() const;
    bool running() const { return localActivo_ || session_->running(); }
    /// Un asistente GRANDE andando (no el modelo local): a quien derivar.
    bool asistenteGrande() const { return !localActivo_ && session_->running(); }
    /// El asistente es el modelo local y está «andando» (lo que le llega va a Voz).
    bool asistenteLocal() const { return localActivo_; }
    /// El MODELO LOCAL como motor (proveedor «local»): lo engancha StudioViewModel
    /// con agent/Voz. `rol`: quién pide ("asistente" o un rol); `disparador`:
    /// viene de un disparador (se dice en voz alta y nunca se hace solo).
    using Local = std::function<void(const QString& rol, const QString& texto, bool disparador)>;
    void setLocal(Local l) { local_ = std::move(l); }
    /// Terminó de bajarse un modelo local: si lo estaba esperando para prenderse, se prende.
    void modeloBajado();
    /// El chat del modelo local (pi): qué .gguf cargar en llama-server
    /// (ModelosLocales::ggufParaChat) y cómo pedir que se baje el que falta.
    void setModeloChat(std::function<QString(const QString& repo, QString* falta, QString* repoParaBajar)> gguf,
                       std::function<void(const QString& repo)> bajar) {
        ggufChat_ = std::move(gguf);
        bajarModelo_ = std::move(bajar);
    }
    bool mcpReady() const { return mcpReady_ ? mcpReady_() : false; }
    QString lastError() const { return lastError_; }
    QVariantList alerts() const;
    QVariantList events() const;

    Q_INVOKABLE void setProvider(const QString& id);
    /// La elección de la primera vez en una versión de un oficio: queda para todos los eventos
    /// de la instalación, se instala lo que falte y se prende. "" o por qué no se pudo.
    Q_INVOKABLE QString elegir(const QString& id, const QString& clave = {});
    Q_INVOKABLE void setModel(const QString& model);
    Q_INVOKABLE QString saveKey(const QString& key);

    /// La configuración del modelo propio, para editarla desde la pestaña:
    /// {url, modelo, canal, nombre, extra (texto JSON), instrucciones, piensa}.
    /// Vacía si no hay ninguno configurado todavía.
    Q_INVOKABLE QVariantMap modeloPropio() const;
    /// La guarda. Devuelve "" si salió bien, o el motivo —por ejemplo que los
    /// parámetros extra no sean un JSON válido—.
    /// Le pregunta al servidor propio si está ahí y si la clave sirve.
    ///
    /// Contesta por `notify` y no devolviendo: sale por la red, y bloquear la
    /// interfaz hasta que un servidor que puede no existir conteste es
    /// exactamente lo que no hay que hacer en un aparato que está al aire.
    Q_INVOKABLE void probarModeloPropio();

    Q_INVOKABLE QString guardarModeloPropio(const QString& url, const QString& modelo, const QString& nombre,
                                            const QString& extraJson, const QString& instrucciones,
                                            bool piensa);
    Q_INVOKABLE void clearKey();
    Q_INVOKABLE void setAlertsToChat(bool on);
    Q_INVOKABLE void setAutoStart(bool on);
    Q_INVOKABLE void setFontSize(int px);
    Q_INVOKABLE void install();
    /// La primera instalacion: busca la ultima version publicada (con hash para
    /// esta plataforma) y instala esa; si no se puede saber, la fijada.
    Q_INVOKABLE void installNewest();
    Q_INVOKABLE void cancelInstall();
    /// Pregunta a la fuente OFICIAL del agente actual cual es su ultima
    /// version, con la URL y el SHA-256 (o SHA-512 de npm) que publica para
    /// cada plataforma. No instala nada.
    Q_INVOKABLE void checkUpdate();
    /// Instala la version que trajo checkUpdate(): queda elegida en
    /// Agentes/versiones.json (dentro del bundle) y se verifica igual que la
    /// fijada. La instalacion anterior sigue andando hasta que la nueva esta.
    Q_INVOKABLE void installLatest();
    /// Vuelve a la version que fija esta version del sistema.
    Q_INVOKABLE void revertToPinned();
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void restart();
    /// La conversación que se puede retomar (su id; Claude o Antigravity), o "" si no hay:
    /// la sesión interactiva andando y con algo ya guardado. La app la pasa al reiniciarse
    /// (--reanudar-asistente=<id>|<proveedor>|<modelo>) para no perderla.
    QString sesionParaReanudar() const;
    /// Al arrancar con --reanudar-asistente: lanza el asistente retomando esa
    /// conversación (claude --resume, antigravity --conversation) y pide que se lo muestre.
    /// Con el proveedor y el modelo de la conversación: el evento que se abrió puede
    /// tener otro (uno nuevo trae el de fábrica) y un motor no retoma la de otro.
    /// :param seguir: el primer mensaje que recibe al retomarla (para que siga trabajando).
    void reanudarAlArrancar(const QString& id, const QString& proveedor = {}, const QString& modelo = {},
                            const QString& seguir = {});
    /// Guardas de aire: con la transmisión o la grabación andando, el asistente
    /// interactivo corre SIN consola (Bash/PowerShell); si estaba con consola,
    /// se relanza sin ella.
    void setHayAire(std::function<bool()> fn);
    /// La consola del asistente está apagada por el aire (para el candado de la barra).
    Q_INVOKABLE bool consolaApagadaPorAire() const { return hayAire_ && hayAire_(); }
    /// Las herramientas de aire (para la sección Seguridad): {hay_aire, herramientas}.
    void setAireInfo(std::function<QVariantMap()> fn) {
        aireInfo_ = std::move(fn);
        emit aireCambio();
    }
    QVariantMap aireUi() const { return aireInfo_ ? aireInfo_() : QVariantMap{}; }
    /// Escribe un pedido en el prompt del agente y lo manda.
    Q_INVOKABLE void send(const QString& text);
    /// Le encarga algo al asistente aunque no esté corriendo: lo arranca, espera a que
    /// esté listo y le manda `texto`; pide que se lo muestre (`pideVerse`). Lo usa
    /// «Evento nuevo → con el asistente» (la guía del tipo de evento).
    Q_INVOKABLE void encargar(const QString& texto);
    /// Qué le falta para tomar un encargo: "" si está configurado (proveedor, instalado, con
    /// su clave y el servidor MCP prendido); si no, qué hacer. Que no esté corriendo no falta:
    /// `encargar` lo arranca.
    Q_INVOKABLE QString faltaParaEncargo() const;
    Q_INVOKABLE void setAlertEnabled(const QString& id, bool on);
    Q_INVOKABLE void deleteAlert(const QString& id);
    /// Sin sonido (sus alarmas siguen apareciendo).
    Q_INVOKABLE void setAlertSilenciada(const QString& id, bool silenciada);
    /// Los tipos de disparador con sus parámetros (para el editor).
    Q_INVOKABLE QVariantList alertTypesUi() const;
    /// Crea un disparador desde el editor ({type, name, params, sonido, reconocer, notificar,
    /// accion: {herramienta, argumentos}}), con los parámetros y los argumentos como los
    /// escribió el operador (acá se convierten y se valida el JSON). El error va por la señal
    /// del modelo (y dice si anduvo).
    Q_INVOKABLE bool createAlertUi(const QVariantMap& spec);
    Q_INVOKABLE void openAgentsFolder() const;
    /// Control del sistema (agent/ControlSistema::estado): {habilitado, preguntar, permisos{},
    /// capacidades[], sistema, soportado}. Cambia al configurarlo (desde acá o el MCP).
    QVariantMap controlSistema() const;
    /// Lo mismo que setControlSistema, para el MCP (control_configurar). "" o el error.
    std::string configurarControlSistema(const nlohmann::json& cambios, nlohmann::json* resultado = nullptr);
    /// Aplica {habilitado?, preguntar?, permisos?{}} y guarda. El error va por la señal del modelo.
    Q_INVOKABLE void setControlSistema(const QVariantMap& cambios);

    // --- Limpieza -----------------------------------------------------------------
    QVariantList limpieza() const { return limpieza_; }
    /// Mide lo que ocupa cada motor (en el fondo): llega en `limpieza`.
    Q_INVOKABLE void revisarLimpieza() { medirLimpieza({}); }
    /// Lo mismo, y `listo` en la interfaz cuando `limpieza` ya tiene lo medido.
    void medirLimpieza(std::function<void()> listo);
    /// Borra los chats guardados de un motor ("" = de todos, y los espacios de
    /// trabajo de Runtime/agente*). El login y los ajustes quedan. En el fondo:
    /// `listo` recibe {ok, bytes, error} en el hilo de la interfaz. No con un agente corriendo.
    void borrarChats(const QString& runtime, std::function<void(QVariantMap)> listo);
    /// Borra las versiones del programa que no se usan (quedan de actualizaciones).
    void borrarVersionesViejas(const QString& runtime, std::function<void(QVariantMap)> listo);
    /// Lo mismo desde la vista: el resultado llega en limpiezaHecha.
    Q_INVOKABLE void borrarChatsUi(const QString& runtime);
    Q_INVOKABLE void borrarVersionesViejasUi(const QString& runtime);
    /// Si algo falla: borra el programa del motor y lo vuelve a bajar. Con
    /// `deCero`, además el perfil entero (chats, ajustes y el LOGIN: hay que volver
    /// a entrar; las claves de API pegadas quedan). "" si arrancó, o el motivo.
    Q_INVOKABLE void reinstalar(const QString& runtime, bool deCero);
    /// Cuántos encargos de roles corren (para no borrar debajo de ellos). Lo pone la app.
    void setCorridasEnCurso(std::function<int()> fn) { corridasEnCurso_ = std::move(fn); }

    /// Nota del sistema al agente (respuesta del operador, etc.): va a su chat.
    void deliverNote(const QString& text);

    /// Lo conecta GuiMode: prompt del sistema y si el servidor MCP esta arriba.
    void setSystemPrompt(std::function<QString()> fn) { systemPrompt_ = std::move(fn); }
    void setMcpReady(std::function<bool()> fn) {
        mcpReady_ = std::move(fn);
        emit mcpReadyChanged();
    }
    /// Lo llama quien prende o apaga el servidor MCP.
    void avisarMcpCambio() { emit mcpReadyChanged(); }
    /// Ruta del puente ba-mcp (junto a ba-app).
    QString bridgePath() const;
    /// ba-control: el servidor MCP del escritorio de Windows (src/app/escritorio).
    QString controlPath() const;
    /// Carpeta de trabajo del agente con su configuracion (para los tests).
    QString prepareWorkspace(QString* error);
    /// Programa, argumentos y entorno con los que se lanza (para los tests).
    term::Pty::Options launchOptions(QString* error);

    /// Un agente de UN SOLO TIRO para un rol: recibe el encargo como
    /// argumento, escribe eventos JSON por stdout (uno por linea) y termina.
    /// Sin consola ni edicion de archivos: solo el MCP, con `--rol`.
    term::Pty::Options launchOptionsHeadless(const Lanzamiento& l, QString* error);
    /// Lo que el Despachador necesita de esta clase.
    Motores motores();
    /// "claude" | "antigravity" | "opencode" | "pi" | "" (proveedor desconocido).
    static QString runtimeDe(const QString& proveedor);
    /// Los modelos que ofrece un proveedor (vacio: se escribe a mano).
    static QStringList modelosDe(const QString& proveedor);
    /// El Despachador decide si un evento lo atiende un rol: si dice que si,
    /// esta conversacion no lo recibe.
    void setReclamado(std::function<bool(const nlohmann::json&)> fn) { reclamado_ = std::move(fn); }

   signals:
    void controlSistemaCambio();
    void aireCambio();
    /// Se retomó una conversación al arrancar: la interfaz muestra el asistente.
    void mostrarseAlReanudar();
    /// Se le encargó algo (encargar): la interfaz muestra el asistente.
    void pideVerse();
    void configChanged();
    void installChanged();
    void latestChanged();
    void runningChanged();
    void pantallaCambio();
    void mcpReadyChanged();
    void errorChanged();
    void alertsChanged();
    void limpiezaChanged();
    /// Terminó un borrado pedido desde la vista: {ok, bytes, error}; `que`: chats | versiones.
    void limpiezaHecha(const QVariantMap& resultado, const QString& que);
    void sesionEventoChanged();
    void notify(const QString& message, const QString& level);

   private:
    QVariantList limpieza_;
    std::function<int()> corridasEnCurso_;
    /// "" si se puede tocar el disco de los agentes; si no, por qué no.
    QString ocupadoParaLimpiar() const;
    void loadConfig();
    void saveConfig() const;
    void setError(const QString& e);
    void onAlert(const nlohmann::json& ev);
    void flushAlerts();
    /// Manda en un mensaje las novedades juntadas: al del evento, solo para que las tenga en
    /// contexto (no reacciona); al de automatización, por si hay que hacer algo.
    void mandarNovedades();
    /// Un mensaje automático (aviso, nota, novedades) a la conversación: con OpenCode por la
    /// API del servidor, a la sesión del evento y en cola (EnvioOpencode); si no, escrito en
    /// la terminal como antes.
    void entregarAutomatico(const QString& texto);
    QTimer* pantallaTanda_ = nullptr; ///< junta los cambios de la terminal (pantallaCambio)
    /// Las conversaciones guardadas del evento abierto.
    SesionesEvento sesiones() const;
    /// El título de la sesión del evento en OpenCode («<evento> · Evento»).
    QString tituloSesion() const;
    /// La carpeta de trabajo de este asistente (Runtime/agente o Runtime/agente-automatizacion).
    QString carpetaDeTrabajo() const;
    // --- El disco, en el fondo (DiscoAgentes): la interfaz lee lo último leído ---------
    QThreadPool fondo_; ///< un hilo, de a una cosa (lecturas, mediciones, borrados)
    /// Relee lo instalado, las versiones elegidas y si la conversación del evento está
    /// guardada; al tenerlo avisa (configChanged, installChanged) y sigue con `despues`.
    void refrescarDisco(std::function<void()> despues = {});
    /// Las versiones elegidas desde la pestaña: en memoria ya y al disco por la cola.
    void guardarElegidas(const nlohmann::json& elegidas);
    /// Mira (en el fondo) qué guardó la conversación que corre y sigue con `despues`.
    void mirarConversacion(std::function<void()> despues = {});
    /// Motor → la carpeta de la instalación en uso (para la limpieza).
    std::map<QString, QString> enUsoPorMotor() const;
    nlohmann::json elegidas_ = nlohmann::json::object();
    std::map<QString, disco::Usable> usables_;
    bool discoLeido_ = false;
    QString delEventoClaude_;         ///< la conversación del evento que se miró al leer el disco
    bool delEventoGuardada_ = false;  ///< …y si Claude guardó algo de ella
    QString conversacionGuardada_;    ///< la que corre, si ya guardó algo (mirarConversacion)
    QTimer* vigiaConversacion_ = nullptr;
    /// OpenCode: busca (o crea) la sesión del evento en el servidor compartido y sigue.
    void conSesionDelEvento(const QString& ws, std::function<void()> seguir);
    QString runtimeOf(const QString& provider) const;
    /// Espacio de trabajo en `ws` para ese proveedor: instrucciones y la
    /// configuracion del MCP (con los argumentos del puente).
    QString prepareWorkspaceEn(const QString& ws, const QString& proveedor, const QString& modelo,
                               const QStringList& bridgeArgs, const QString& prompt, QString* error,
                               bool consola, bool conControl = false);
    /// Programa, entorno y credenciales de un proveedor, sin los argumentos
    /// del modo (interactivo o de un tiro): eso lo agrega quien la llama.
    /// HOME, XDG, AppData y llavero: todo lo del agente adentro de la carpeta de datos.
    static void aislarEnLaCarpetaDeDatos(term::Pty::Options& o, const QString& runtime, const QString& profile,
                                         const QString& root);
    term::Pty::Options baseLaunch(const QString& proveedor, const QString& modelo, const QString& ws,
                                  QString* error);
    /// Carpeta DESTINO de una instalacion nueva: la version que fija esta
    /// version del sistema.
    QString installDir(const QString& runtime) const;
    /// Carpeta de la instalacion que se va a USAR: la fijada si esta, si no la
    /// mas nueva que haya quedado de antes. Vacia si no hay ninguna con `.ok`.
    /// En `exeOut` deja el ejecutable que registro esa instalacion.
    QString usableDir(const QString& runtime, QString* exeOut = nullptr) const;
    QString platformKey() const;
    /// La entrada de `plataformas` para esta maquina: la variante "-baseline"
    /// si el procesador no tiene AVX2 y el agente la publica.
    nlohmann::json platformPin(const nlohmann::json& pin) const;
    /// Las versiones de agentes.json, con las elegidas desde la pestaña
    /// (Agentes/versiones.json) encima.
    nlohmann::json pins() const;
    /// Solo las de agentes.json, compiladas.
    nlohmann::json pinnedPins() const;
    QString chosenFile() const;
    /// La entrada nueva de `runtime` armada con lo que publica su fuente
    /// oficial. Corre en otro hilo (bloquea en la red). Vacia + `err` si falla.
    static nlohmann::json fetchLatest(const QString& runtime, const nlohmann::json& base, QString* err);

    AppRuntime& rt_;
    VentanillaMotor& ventanilla_;
    AlertEngine& alerts_;
    std::unique_ptr<term::TerminalSession> session_;
    Local local_;
    std::function<QString(const QString&, QString*, QString*)> ggufChat_;
    std::function<void(const QString&)> bajarModelo_;
    // El llama-server del chat del modelo local (pi): lo levanta start(), lo baja stop().
    quint16 puertoServidor_ = 0; ///< el del llama-server compartido (ServidorModeloLocal)
    QString urlOpencode_, claveOpencode_; ///< el servidor de OpenCode compartido (ServidorOpencode)
    QString sesionOpencode_;              ///< la sesión del evento en ese servidor (--session)
    std::unique_ptr<EnvioOpencode> envio_; ///< lo automático a esa sesión, por la API
    std::function<SesionCompartida()> sesionDeEncargos_;
    QString ggufActual_; ///< el .gguf que cargó el servidor (su carpeta trae el prompt.json)
    QString rutaServidorLocal() const;
    void arrancarServidorLocal(std::function<void()> listo);
    void pararServidorLocal();
    void lanzarSesion();
    bool localActivo_ = false; ///< el asistente es el modelo local y está «andando»
    QString provider_ = "claude-cuenta";
    QString model_;
    bool alertsToChat_ = true;
    QString instancia_ = "evento";
    /// Config/asistente.json (evento, el de siempre) o Config/asistente-<instancia>.json.
    std::filesystem::path archivoConfig() const;
    /// Lo elegido para toda la instalación (Config/asistente-equipo.json, en la raíz).
    std::filesystem::path archivoDelEquipo() const;
    bool autoStart_ = false;
    bool porElegir_ = false;
    /// Se está preparando para prenderse apenas pueda: instalándose o bajando su modelo.
    bool prenderAlTener_ = false;
    int fontSize_ = 15;
    bool installing_ = false;
    double installProgress_ = 0;
    QString installText_;
    std::set<std::string> instalando_; ///< ids en la cola de descargas
    void seguirInstalacion();
    void registrarActualizaciones();
    bool checking_ = false;
    bool buscandoParaInstalar_ = false; ///< installNewest() esperando a la fuente
    std::thread checkThread_;
    std::map<QString, nlohmann::json> latest_; ///< runtime -> entrada nueva
    QString lastError_;
    std::function<QString()> systemPrompt_;
    std::function<bool()> mcpReady_;
    QStringList pendingAlerts_;
    bool flushScheduled_ = false;
    QStringList novedades_; ///< lo que pasó en el evento, para mandar en tanda (AlertEngine::novedad)
    QTimer* tandaNovedades_ = nullptr;
    bool expectedStop_ = false; ///< lo detuvimos nosotros: no es un error
    QString sesion_;    ///< el id de la conversación que corre (Claude: --session-id / --resume; Antigravity: --conversation)
    QString reanudar_;  ///< la que el próximo arranque retoma (una vez)
    QString seguir_;    ///< el mensaje con que arranca al retomarla (una vez)
    qint64 inicioMs_ = 0; ///< cuándo arrancó la sesión (Antigravity: lo escrito desde ahí en su historial)
    QString encargoPendiente_; ///< lo que se manda apenas el asistente está listo (encargar)
    std::function<bool(const nlohmann::json&)> reclamado_;
    std::function<bool()> hayAire_;
    bool conConsola_ = false; ///< el interactivo arrancó con Bash/PowerShell
    QTimer* vigiaAire_ = nullptr;
    std::function<QVariantMap()> aireInfo_;
};

} // namespace ba::app::agent
