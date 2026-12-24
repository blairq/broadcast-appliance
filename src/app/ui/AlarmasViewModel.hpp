// ============================================================================
// src/app/ui/AlarmasViewModel.hpp — el área de las alarmas, ligada a su modelo (F3-03, M2)
//
// Primera área que sale de StudioViewModel (la partición por áreas del plan: cada
// ViewModel ligado a su modelo). El modelo es el vigía de los disparadores
// (agent::AlertEngine, que corre en el hilo del plano de control); esto es lo que la
// vista ve de él y lo que lo rodea en la interfaz:
//
//   - `activas` y `critica` son PROPIEDADES con su aviso, que sale del modelo
//     (alarmasCambio): la vista se entera sola, venga el cambio de un disparo, del MCP o
//     de un reconocimiento. Antes la franja y la tarjeta Sistema llamaban a un
//     Q_INVOKABLE cada vez que algo les decía que releyeran.
//   - Lo que el vigía lee: de dónde sale cada entrada (las de la interfaz, como foto
//     que se copia cuando lo que la da avisa que cambió —la sala, los chats, las salidas
//     de texto: `fotoCambio`—; las directas, seguras entre hilos, siguen con la interfaz
//     trabada; con la interfaz trabada, según su latido, el respaldo:
//     agent/EntradasAlarmas). La señal de
//     cada entrada de video y la superresolución son directas: el grafo de video es del
//     dueño del motor, el mismo hilo que el vigía (con el turno, sin esperar).
//   - Cada disparo: los notificadores desde el hilo del vigía (AvisoFueraDeUi, sale
//     aunque la interfaz no ande) y, en la interfaz, el bus de eventos (control web),
//     el aviso en pantalla y el sonido.
// ============================================================================
#pragma once

#include <QObject>
#include <QVariantList>

#include <nlohmann/json.hpp>

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include "agent/AlertEngine.hpp"

namespace ba::app {
class AppRuntime;
class AvisoFueraDeUi;
class VentanillaMotor;
class ChatOverlayRenderer;
class ConferenceViewModel;
class EnergiaAire;
class RecursosViewModel;
} // namespace ba::app
namespace ba::app::video {
class VideoGrafos;
}

namespace ba::app::agent {
class AlarmaSonora;
class EntradasAlarmas;
class FlujosTexto;
} // namespace ba::app::agent

namespace ba::app {

class AlarmasViewModel : public QObject {
    Q_OBJECT
    /// Las alarmas que esperan que alguien las reconozca (los eventos con `reconocer`).
    Q_PROPERTY(QVariantList activas READ activas NOTIFY cambio)
    /// Hay una crítica sin reconocer ni silenciar (suena).
    Q_PROPERTY(bool critica READ critica NOTIFY cambio)
    /// Hay una crítica sin reconocer, suene o no (la franja roja de arriba: silenciar corta
    /// el sonido, no la franja). La regla es del vigía (AlertEngine::criticas).
    Q_PROPERTY(bool hayCritica READ hayCritica NOTIFY cambio)
    /// Las críticas por reconocer están todas silenciadas.
    Q_PROPERTY(bool criticasSilenciadas READ criticasSilenciadas NOTIFY cambio)
    /// La última alarma que se bajó sola, mientras se muestra («Volvió el sonido en
    /// 'Programa': estuvo en silencio 18 s»); vacío si no hay.
    Q_PROPERTY(QString volvio READ volvio NOTIFY cambio)
    /// El sonido de las alarmas (volumen, dispositivo, probar).
    Q_PROPERTY(QObject* sonido READ sonido CONSTANT)
   public:
    /// De dónde lee el vigía. Los que se arman después de las alarmas (o se van antes)
    /// se piden cada vez.
    struct Fuentes {
        AppRuntime& rt;            ///< el motor, el disco, la persistencia; Config/alertas.json y el sonido
        VentanillaMotor& ventanilla; ///< el audio y los medios, de la foto del motor (F3-03)
        EnergiaAire& energia;      ///< la alarma «en batería» (su estado, desde el vigía)
        ConferenceViewModel& sala; ///< la foto de la sala y su chat
        ChatOverlayRenderer& chat; ///< el chat de las plataformas
        std::function<RecursosViewModel*()> recursos; ///< lo lee el hilo del vigía
        std::function<agent::FlujosTexto*()> flujos;  ///< las salidas de texto
        /// La señal de cada entrada, la superresolución: lo llama el hilo del vigía (el
        /// grafo vive ahí); nulo mientras no está.
        std::function<video::VideoGrafos*()> video;
    };
    explicit AlarmasViewModel(Fuentes f, QObject* parent = nullptr);
    ~AlarmasViewModel() override;

    /// El vigía (el MCP, los asistentes, el plano de control que lo adopta).
    agent::AlertEngine& motor() { return *motor_; }
    /// Algo de lo que el vigía lee de la interfaz cambió: la foto se copia (una vez por
    /// vuelta del bucle, aunque avisen varios). La sala y los chats se conectan solos; lo
    /// que se arma después (las salidas de texto) lo conecta quien lo arma.
    void fotoCambio();
    /// Quién lleva los notificadores afuera sin la interfaz (se crea después).
    void setAvisoFueraDeUi(AvisoFueraDeUi* a) { aviso_.store(a); }
    /// Cómo se publica un disparo en el bus de eventos (tema, datos): lo ve el control web.
    void setPublicar(std::function<void(const std::string& tema, const nlohmann::json& datos)> f) { publicar_ = std::move(f); }

    QVariantList activas() const { return activas_; }
    bool critica() const { return criticas_.sonando; }
    bool hayCritica() const { return criticas_.hay; }
    bool criticasSilenciadas() const { return criticas_.silenciadas; }
    QString volvio() const { return volvio_; }
    QObject* sonido() const;

    /// Reconoce una (por id de evento) o todas (0). Cuántas.
    Q_INVOKABLE int reconocer(qint64 id);
    /// Le saca (o le devuelve) el sonido a un disparador: sus alarmas siguen, sin sonar.
    Q_INVOKABLE bool silenciar(const QString& disparador, bool silenciar);
    /// Silencia (o les devuelve el sonido a) todas las críticas por reconocer.
    Q_INVOKABLE void silenciarCriticas(bool silenciar);
    /// La imagen queda quieta a propósito (`porque`: «pausa», «cafe», «espera»…): sin alarma de negro,
    /// de congelado ni de silencio hasta que se suelta. Ver agent::QuietoAProposito.
    Q_INVOKABLE void quietoAProposito(const QString& porque, bool si);

   signals:
    void cambio();
    /// Para el operador (ya traducido).
    void notify(const QString& texto, const QString& tipo);

   private:
    /// Lo relee del modelo y avisa (en el hilo de la interfaz).
    void releer();
    void enHiloDelVigia(const nlohmann::json& ev); ///< los notificadores
    void enLaInterfaz(const nlohmann::json& ev);   ///< bus, aviso, sonido
    /// Una alarma que se bajó sola: a los notificadores (que no quede colgada) y al bus.
    void resueltaEnHiloDelVigia(const nlohmann::json& ev);
    void resueltaEnLaInterfaz(const nlohmann::json& ev);
    /// Las entradas que se leen en el hilo de la interfaz (van como foto).
    static agent::AlertInputs deLaInterfaz(const Fuentes& f);
    /// Las seguras entre hilos (el motor, la foto de las salidas, la persistencia, los recursos).
    static agent::AlertInputs directas(const Fuentes& f, std::shared_ptr<agent::QuietoAProposito> quieto);
    /// Lo de la interfaz que también se le puede preguntar a su dueño (la sala, a B): el
    /// vigía lo usa solo si la interfaz está trabada (su latido, EntradasAlarmas).
    static agent::AlertInputs sinLaInterfaz();

    /// Antes que las entradas: el programa en imagen lo lee.
    std::shared_ptr<agent::QuietoAProposito> quieto_ = std::make_shared<agent::QuietoAProposito>();
    std::unique_ptr<agent::EntradasAlarmas> entradas_;
    std::unique_ptr<agent::AlertEngine> motor_;
    std::unique_ptr<agent::AlarmaSonora> sonido_;
    std::atomic<AvisoFueraDeUi*> aviso_{nullptr}; ///< lo lee el hilo del vigía
    std::function<void(const std::string&, const nlohmann::json&)> publicar_;
    bool fotoPendiente_ = false; ///< ver fotoCambio
    QVariantList activas_;
    QString volvio_;
    agent::AlertEngine::Criticas criticas_;
};

} // namespace ba::app
