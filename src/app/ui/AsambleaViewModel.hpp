// ============================================================================
// src/app/ui/AsambleaViewModel.hpp — el área de la asamblea (F3-03, partición)
//
// Sale de StudioViewModel: el cuerpo deliberativo y lo que se arma alrededor de él,
// cada pieza su modelo (src/app/asamblea/):
//
//   CuerpoViewModel  los integrantes, sus bancas y sus fotos
//   Bancas           la fila de oradores presenciales (y los remotos, en la misma fila)
//   Debate           el debate entre dos (de la sala o remotos)
//   ConferenciaDcn   la central de conferencia (plugin bosch-dcn, por el bus)
//   SesionRemota     la banca virtual (integrantes desde el navegador)
//   Quorum           presentes, mayorías y resultados oficiales
//   OrdenDelDia      los puntos de la sesión y el uso de la palabra
//   SeguirMicrofono  la banca que pidió la palabra por la central
//   MicrofonosSala   los micrófonos de mesa para quien no sabe de equipos (la vista de cuatro sistemas)
//   InformesResultado el resultado de la sesión en PDF
//   Votaciones       las votaciones (central, celulares, Quórum)
//   Presidencia      la consola de la presidencia (y el operador hablándole a un remoto)
//
// Acá se cablean entre ellos y con el resto (cámaras, escenas, motor, sala, bus), y se
// arma lo que de la asamblea ven otros: la página web del evento, los vínculos de los
// rótulos, el anexo del acta y el informe. El reloj del orador (los avisos de tiempo) y
// las ranuras de la fuente «Banca con la palabra» también son de acá.
//
// El motor y los conmutadores son del plano de control (F3-03): lo que la asamblea les hace
// (armar y cortar, abrir un micrófono, las ranuras de la banca, los canales de la sesión
// remota, capturar una foto) se pide por la ventanilla, y lo que lee (qué escena muestra una
// cámara, la fuente de la banca) sale de la foto del motor.
//
// En QML los modelos siguen en Studio (Studio.cuerpo, Studio.bancas…); lo propio del
// área en Studio.asamblea (presidenciaHabla y los mandos del operador).
// ============================================================================
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"

namespace ba::app {
class AppRuntime;
class ConferenceViewModel;
class EventoViewModel;
class VentanillaMotor;
}
namespace ba::app::control {
class BusEventos;
}
namespace ba::app::escenas {
class Conmutador;
}
namespace ba::app::ptz {
class ControlCamaras;
}
namespace ba::app::plugins {
class Plugins;
}
namespace ba::app::sala {
class Direcciones;
}
namespace ba::app::asamblea {
class CuerpoViewModel;
class Decisiones;
class Bancas;
class Debate;
class ConferenciaDcn;
class SesionRemota;
class Votaciones;
class Presidencia;
class SeguirMicrofono;
class MicrofonosSala;
class OrdenDelDia;
class InformesResultado;
class Quorum;
class Sesion;
class RecintoModel;
} // namespace ba::app::asamblea

namespace ba::app {

class AsambleaViewModel : public QObject {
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
    /// La presidencia tiene el micrófono abierto en la central («Hablo yo»).
    Q_PROPERTY(bool presidenciaHabla READ presidenciaHabla NOTIFY presidenciaHablaChanged)
    /// El recinto, una fila por banca con todo lo que muestra ya cruzado (asamblea/RecintoModel).
    Q_PROPERTY(QObject* recinto READ recintoQml CONSTANT)
    /// La sesión del cuerpo: abierta, en cuarto intermedio, reservada; asistencia y votación (asamblea/Sesion).
    Q_PROPERTY(QObject* sesion READ sesionQml CONSTANT)
    /// ¿Lo decidido en esta sesión está publicado para buscarlo en la página?
    Q_PROPERTY(bool decisionesPublicadas READ decisionesPublicadas NOTIFY decisionesCambio)
   public:
    /// Lo que el área usa del resto de la app.
    struct Partes {
        AppRuntime& rt;
        VentanillaMotor& ventanilla;        ///< el motor: se le pide y se lee su foto
        control::BusEventos& bus;
        ConferenceViewModel& sala;          ///< el cliente del gateway, el micrófono del operador
        sala::Direcciones& direcciones;     ///< de dónde salen los links de la banca virtual
        escenas::Conmutador& conmutador;    ///< el de la salida por omisión (la fila arma y corta ahí)
        ptz::ControlCamaras& camaras;       ///< posiciones, interlock y miniaturas
        std::function<plugins::Plugins*()> plugins; ///< la central es un plugin
        EventoViewModel* evento = nullptr;  ///< el padrón, el acta y la carpeta del evento
        /// Los archivos de la transcripción de la sesión (para el anexo del acta).
        std::function<QStringList()> archivosDeSesion;
        /// Deja de transcribir (nada queda escrito ni sale como subtítulo) o vuelve a hacerlo.
        std::function<void(bool pausar)> pausarTranscripcion;
        /// El vivo de YouTube por el que se sale: {id, desde_ms}, o vacío.
        std::function<nlohmann::json()> video;
        /// La carpeta de la página del evento abierto; vacía si no tiene.
        std::function<QString()> carpetaWeb;
    };
    explicit AsambleaViewModel(Partes p, QObject* parent = nullptr);
    ~AsambleaViewModel() override;

    asamblea::CuerpoViewModel& cuerpo() { return *cuerpo_; }
    asamblea::Bancas& bancas() { return *bancas_; }
    asamblea::Debate* debate() { return debate_.get(); }
    asamblea::ConferenciaDcn& dcn() { return *dcn_; }
    asamblea::SesionRemota* sesionRemota() { return sesionRemota_.get(); }
    asamblea::Votaciones* votaciones() { return votaciones_.get(); }
    asamblea::Presidencia* presidencia() { return presidencia_.get(); }
    asamblea::SeguirMicrofono& seguirMicrofono() { return *seguirMic_; }
    asamblea::MicrofonosSala& microfonos() { return *microfonos_; }
    asamblea::OrdenDelDia& ordenDelDia() { return *ordenDia_; }
    asamblea::InformesResultado* informes() { return informes_.get(); }
    asamblea::Quorum& quorum() { return *quorum_; }
    asamblea::Sesion& sesion() { return *sesion_; }
    QObject* cuerpoQml() const;
    QObject* bancasQml() const;
    QObject* debateQml() const;
    QObject* dcnQml() const;
    QObject* sesionRemotaQml() const;
    QObject* votacionesQml() const;
    QObject* seguirMicrofonoQml() const;
    QObject* microfonosQml() const;
    QObject* ordenDelDiaQml() const;
    QObject* informesQml() const;
    QObject* quorumQml() const;
    QObject* recintoQml() const;
    QObject* sesionQml() const;

    bool presidenciaHabla() const;
    /// «Apretar para hablar» desde la app (asamblea::Presidencia): mientras `activo`, el
    /// remoto oye la voz del operador en su celular. El error va por la señal del modelo (y dice si anduvo).
    Q_INVOKABLE bool hablarARemoto(const QString& integrante, bool activo);
    /// La presidencia calla a todos (asamblea::Presidencia); lo que falle se avisa.
    Q_INVOKABLE void silenciarTodos();
    /// «Hablo yo» (asamblea::Presidencia): calla a todos y abre el micrófono de la
    /// presidencia en la central; con false lo cierra. Lo que falle se avisa.
    Q_INVOKABLE void hablaPresidencia(bool activo);

    /// Lo que los micrófonos de mesa usan del oficio de esta versión (ui/OficioViewModel).
    struct DelOficio {
        std::function<std::string()> tipo;
        std::function<nlohmann::json()> vista;
        std::function<void(const std::string& accion, const nlohmann::json& datos)> hacer;
    };
    void conectarOficio(DelOficio o);

    /// Los oradores remotos con el tiempo que hablaron (de la sala): [{nombre, segundos}].
    nlohmann::json remotosPalabra() const;
    /// Quién tiene la palabra, para el rótulo, la página y el bus: {} en sesión reservada y levantada.
    nlohmann::json oradorPublico() const;
    /// Lo de la asamblea para la página web del evento: {oradores, ordenDelDia, quorum,
    /// asamblea}; cada cosa solo si hay algo (la página no muestra lo que no viene).
    nlohmann::json paraLaWeb() const;
    /// Los expedientes con su estado, cómo salió cada uno y cómo votó cada banca, para la página
    /// (el tipo «expedientes» de los oficios): {expedientes: [{id, numero, titulo, autor, comision,
    /// mayoria, resumen, estado, resultado, votos: {si, no, abstenciones}|null, nominal?}]}.
    nlohmann::json expedientesPublico() const;
    /// Suma a los vínculos de los rótulos lo de la asamblea: el punto en tratamiento, el
    /// orador presencial (manda sobre el de la sala) con su cronómetro, el quórum y la
    /// última votación oficial. `ctx` ya trae lo de la sala.
    void completarVinculos(QJsonObject& ctx) const;
    // La sesión por el asistente (herramientas sesion_*): lo mismo que la mesa. "" o por qué no.
    nlohmann::json quorumEstado() const;
    /// Cómo va la sesión, sin lo que se trató en reserva.
    nlohmann::json sesionEstado() const;
    /// Lo que la sesión manda a los gráficos de las escenas (asamblea/Tablero).
    nlohmann::json rotulos(const std::string& tema, const std::string& colores = {}) const;
    std::string sesionAccion(const nlohmann::json& a);
    std::string sesionVotacion(const nlohmann::json& a, nlohmann::json& queda);
    bool sesionLevantada() const;
    bool decisionesPublicadas() const;
    /// Publica lo decidido en esta sesión para que se encuentre en la página también cuando haya
    /// otras, o lo retira. "" o por qué no.
    std::string publicarDecisiones(bool si);
    Q_INVOKABLE bool publicarDecisionesUi(bool si);
    /// Las sesiones que se guardaron al preparar otra: [{abrio, fecha, nombre, conActa}], la más nueva primero.
    Q_INVOKABLE QVariantList sesionesGuardadas() const;
    /// Escribe en la carpeta del evento el acta de la sesión guardada que abrió a `abrio` (con su huella),
    /// como estaba al preparar la siguiente. Devuelve el archivo, o "" (y avisa por qué no).
    Q_INVOKABLE QString rehacerActa(qint64 abrio);
    /// Deja en la página del evento abierto lo decidido en las sesiones anteriores (decisiones.json).
    void escribirDecisiones();
    /// El acta de la sesión (Markdown): asistencia, desarrollo, puntos, votaciones y uso de la palabra.
    std::string acta() const;
    /// Todo lo que la sesión suma al acta: el acta de la sesión, la banca virtual y la transcripción.
    QString anexoDelActa() const;
    /// Una vez por segundo (StudioViewModel::alSegundo): el tiempo del que tiene la palabra.
    void tic();

   signals:
    void presidenciaHablaChanged();
    void decisionesCambio();
    /// Para el operador (ya traducido).
    void notify(const QString& texto, const QString& nivel);

   private:
    void armarBancas();
    void armarSesion();
    void armarInformes();
    void armarSesionDelCuerpo();
    /// Tapa todas las salidas con una placa y las calla, o las destapa.
    void taparSalidas(bool tapar, const std::string& texto);
    /// Frena todo lo que guarda la sesión (grabaciones, repetición, señal limpia, transcripción) o
    /// vuelve a prender lo que frenó.
    /// Frena o deja seguir lo que guarda lo que se dice. Sin `todo` (el cuarto intermedio), solo lo que no
    /// lleva la placa: la transcripción, cada cámara aparte y la señal limpia.
    /// Lo que se frenó no vuelve a grabarse solo.
    void olvidarFrenadas();
    void frenarGuardado(bool frenar, bool todo);
    bool algoSinTapar(bool reservada) const;
    std::int64_t sesionAbrioMs() const;
    /// La sesión abierta, como quedó, con el nombre y el día (Decisiones).
    void guardarDecisiones();
    /// Los votos que llegan de los celulares, a la votación de la sesión.
    void sumarVotosDeCelulares();
    /// Lo que va en cada ranura de la fuente «Banca con la palabra» (1 = quien tiene la
    /// palabra; en un debate, A y B). Se recalcula con cada cambio de la fila, del
    /// debate, del cuerpo o de las posiciones de las cámaras.
    void actualizarRanurasBanca(bool forzar = false);

    Partes p_;
    // El orden es el de destrucción al revés: lo que usa a otro va después.
    std::unique_ptr<asamblea::CuerpoViewModel> cuerpo_;
    std::unique_ptr<asamblea::SeguirMicrofono> seguirMic_;
    std::unique_ptr<asamblea::OrdenDelDia> ordenDia_;
    std::unique_ptr<asamblea::InformesResultado> informes_;
    std::unique_ptr<asamblea::Quorum> quorum_;
    std::unique_ptr<asamblea::Bancas> bancas_;
    std::unique_ptr<asamblea::Debate> debate_;
    nlohmann::json centralAntesDelDebate_; ///< modo y máximo de abiertos para devolverle a la central
    std::unique_ptr<asamblea::ConferenciaDcn> dcn_;
    std::unique_ptr<asamblea::SesionRemota> sesionRemota_;
    std::unique_ptr<asamblea::Votaciones> votaciones_; ///< usa sesionRemota_, dcn_, quorum_ y el bus
    std::unique_ptr<asamblea::Sesion> sesion_; ///< usa sesionRemota_, votaciones_, quorum_ y la central
    std::unique_ptr<asamblea::Decisiones> decisiones_;
    /// Los documentos siguen a su tema cuando cambia el orden del día (están atados por número).
    void seguirDocumentos();
    /// Los temas del orden del día: [{n, titulo, expediente}].
    nlohmann::json temasDelDia() const;
    nlohmann::json temas_; ///< los temas de la última vez, para que los documentos sigan a su tema
    std::string decisionesEscritas_; ///< carpeta y contenido de lo último escrito
    std::map<std::string, std::int64_t> votosVistos_; ///< de los celulares: el último voto ya sumado
    std::vector<std::string> frenadas_, frenadasAparte_; ///< lo que se grababa al pasar a reservada
    std::map<std::string, int> frenadaRepeticion_;       ///< salida -> segundos
    std::unique_ptr<asamblea::Presidencia> presidencia_; ///< usa casi todo lo de arriba
    std::unique_ptr<asamblea::MicrofonosSala> microfonos_; ///< usa la central, el seguimiento, la fila y el cuerpo
    std::unique_ptr<asamblea::RecintoModel> recinto_;    ///< lee el cuerpo, la fila, la central, la sesión y las cámaras
    /// El orador presencial cuyo tiempo se lleva en la central (banca@desde) y los avisos ya dados.
    std::string dcnOrador_;
    int dcnAvisos_ = 0;
    QTimer ranurasTarde_; ///< una vuelta más, cuando ya se sabe el tamaño de la cámara
};

} // namespace ba::app
