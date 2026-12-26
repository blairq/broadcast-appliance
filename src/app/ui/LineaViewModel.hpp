// ============================================================================
// src/app/ui/LineaViewModel.hpp — la línea de tiempo en la interfaz (L4 y L5)
//
// El plan: docs/planes/PLAN-LINEA-DE-TIEMPO.md, 3.5 A (la Línea multipista), B (la
// escaleta compacta, con su modo Storyboard), C (la conducción) y D (el teclado).
// `Studio.linea` en QML.
//
// NO ES OTRO MODELO DE LA LÍNEA. Lee lo que ya hay por la API pública de
// EventoViewModel (la línea, la corrida, `lineaEstado`, las acciones `linea*` que
// usa también el MCP) y lo ordena para la vista con evento/LineaVista (puro). Todo
// tiempo sale del resolvedor: el QML solo dibuja y le avisa a esto qué tocó la persona.
//
// CUÁNDO SE RECALCULA. Cuando el evento avisa (cambió la línea, la corrida o pasó un
// segundo corriendo) y, mientras alguien mira (`mirando`), una vez por segundo para
// que la línea de «ahora» avance. Sin nadie mirando solo se publica el estado en el
// bus (`linea/<salida>/estado`, el feedback de la Botonera y Companion).
//
// EL PRESUPUESTO DE MINIATURAS (3.5 A y la memoria «CPU ociosa»): al aire, el programa
// de la salida; el próximo, su PVW (ya existen, no cuestan nada más); las dos escenas
// que siguen, vistas vivas chicas («mini:<escena>» en FrameService, 320 de ancho: el
// motor compone esa escena aparte a 5 cuadros por segundo, Motor::kMiniFps) que se
// sueltan a los 10 s de no hacer falta; el resto, una foto, solo de las que se ven (cada
// caja avisa con `mirarFoto`), que se renueva si la escena cambió y si no cada 5 minutos. El próximo y los dos que siguen, si ponen
// gráficos, tienen además su miniatura «con gráficos» (L10, `conGraficos`).
//
// LA EDICIÓN SIN QUE SALGA (Silent Edition de Millumin): arrastrar en la Línea no
// toca el plan; se junta en `pendientes` (operaciones de linea_editar) y lo que se ve
// es la línea como quedaría. Recién `confirmar` la aplica (con su revisión para
// deshacer). Lo emitido no se arrastra: la caja dice por qué.
// ============================================================================
#pragma once

#include <QImage>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "evento/LineaVista.hpp"

#include "comun/UsoPorVistas.hpp"
#include "ui/CapturaError.hpp"

namespace ba::app {

class AppRuntime;
class EventoViewModel;
class VentanillaMotor;
class FrameService;
class LineaProductor;
namespace control {
class Acciones;
class BusEventos;
} // namespace control

class LineaViewModel : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    /// Alguien la mira (la página del guion, la tarjeta, su ventana): recalcula cada segundo y
    /// pide miniaturas. Lo dice cada vista con `usar` (en QML, `Suscripcion`).
    Q_PROPERTY(bool mirando READ mirando NOTIFY mirandoChanged)
    /// Alguna de esas ve la Línea multipista (si no, no se arma `multipista`).
    Q_PROPERTY(bool mirandoLinea READ mirandoLinea NOTIFY mirandoChanged)
    /// Las salidas de la línea y la que se mira (y maneja el teclado: Ctrl+1…4).
    Q_PROPERTY(QStringList salidas READ salidas NOTIFY salidaChanged)
    Q_PROPERTY(QString salida READ salida WRITE setSalida NOTIFY salidaChanged)
    /// parado, corriendo, pausado o terminado (el de la corrida).
    Q_PROPERTY(QString estado READ estado NOTIFY estadoChanged)
    Q_PROPERTY(bool corriendo READ corriendo NOTIFY estadoChanged)
    /// La escaleta compacta de la salida, por bloque (ver linea::escaleta).
    Q_PROPERTY(QVariantList escaleta READ escaleta NOTIFY escaletaChanged)
    /// El Storyboard: lo que viene (al aire, próximo y futuro), en fila.
    Q_PROPERTY(QVariantList storyboard READ storyboard NOTIFY escaletaChanged)
    /// La conducción y la barra de abajo: al aire, próximo, HOLD, entra solo en,
    /// over/under, próximo hard start, bloque, transcurrido, hora (ver linea::conduccion).
    Q_PROPERTY(QVariantMap conduccion READ conduccion NOTIFY conduccionChanged)
    /// El estante de adlibs (cue cart): [{id, texto, tipo, color, tecla, esPaso}].
    Q_PROPERTY(QVariantList estante READ estante NOTIFY estanteChanged)
    /// Los atajos de la línea que valen en la página: [{accion, tecla}] (los de 3.5 D,
    /// menos los que la persona puso en otra cosa o reasignó en Botonera → Atajos).
    Q_PROPERTY(QVariantList teclas READ teclas NOTIFY teclasChanged)
    /// La Línea multipista en la ventana (ver linea::multipista).
    Q_PROPERTY(QVariantMap multipista READ multipista NOTIFY multipistaChanged)
    /// Cuánto tiempo entra en el ancho (10 s a 4 h) y si la ventana sigue a «ahora».
    Q_PROPERTY(qint64 zoomMs READ zoomMs NOTIFY multipistaChanged)
    Q_PROPERTY(bool siguiendoAhora READ siguiendoAhora NOTIFY multipistaChanged)
    /// Los cambios sin confirmar, en palabras: [{texto}].
    Q_PROPERTY(QVariantList pendientes READ pendientes NOTIFY pendientesChanged)
    /// Las fotos de las escenas sin vista viva (escena → imagen) y cuántos segundos tienen.
    Q_PROPERTY(QVariantMap fotos READ fotos NOTIFY fotosChanged)
    Q_PROPERTY(QVariantMap edadFotos READ edadFotos NOTIFY edadFotosChanged)
    /// Las miniaturas «con gráficos» (L10): paso → la escena con los gráficos del paso y
    /// sus valores, dibujada aparte. Solo del próximo y los dos que siguen (presupuesto).
    Q_PROPERTY(QVariantMap conGraficos READ conGraficos NOTIFY fotosChanged)
    /// El productor (ui/LineaProductor, L9): las propuestas para llegar a horario.
    Q_PROPERTY(QObject* productor READ productorQml CONSTANT)

   public:
    /// El motor es del plano de control (F3-03): las miniaturas se le piden por `ventanilla`
    /// y los lugares de las fuentes salen de su foto.
    LineaViewModel(EventoViewModel& evento, AppRuntime& rt, VentanillaMotor& ventanilla, FrameService* frames,
                   control::Acciones* acciones, control::BusEventos* bus, QObject* parent = nullptr);
    ~LineaViewModel() override;

    bool mirando() const { return mirando_; }
    bool mirandoLinea() const { return mirandoLinea_; }
    /// Cada vista dice si se la ve (`que` "") y si muestra la multipista (`que`
    /// "multipista"): la cuenta es por vista y la que se destruye se suelta sola.
    Q_INVOKABLE void usar(QObject* vista, bool si, const QString& que = {}) { miran_.usar(vista, si, que); }
    QStringList salidas() const;
    QString salida() const { return QString::fromStdString(salidaEfectiva()); }
    void setSalida(const QString& s);
    QString estado() const;
    bool corriendo() const;
    QVariantList escaleta() const { return escaleta_; }
    QVariantList storyboard() const { return storyboard_; }
    QVariantMap conduccion() const { return conduccion_; }
    QVariantList estante() const { return estante_; }
    QVariantList teclas() const { return teclas_; }
    QVariantMap multipista() const { return multipista_; }
    qint64 zoomMs() const { return zoomMs_; }
    bool siguiendoAhora() const { return corrimientoMs_ == 0; }
    QVariantList pendientes() const { return pendientesUi_; }
    QVariantMap fotos() const { return fotos_; }
    QVariantMap edadFotos() const { return edadFotos_; }
    QVariantMap conGraficos() const { return conGraficos_; }
    QObject* productorQml() const;

    // --- Vivo (por la salida que se mira): "" o por qué no ------------------------------
    Q_INVOKABLE void go();
    Q_INVOKABLE void hold();
    Q_INVOKABLE void siguiente();
    Q_INVOKABLE void anterior();
    Q_INVOKABLE void saltar();
    Q_INVOKABLE void repetir();
    Q_INVOKABLE void irA(const QString& paso);
    /// Dispara un adlib: una pieza manual del paso al aire o un ítem del estante (un
    /// paso del estante va de próximo).
    Q_INVOKABLE void adlib(const QString& id);
    Q_INVOKABLE void insertar(const QString& item, bool alAire);
    /// Un atajo de `teclas` (go, hold, anterior, siguiente, saltar, salida:N, estante:<id>).
    Q_INVOKABLE void atajo(const QString& accion);

    // --- La ventana de la Línea ------------------------------------------------------
    /// 1 = el bloque al aire, 2 = el evento entero, 3 = 5 min, 4 = 1 min.
    Q_INVOKABLE void zoom(int nivel);
    /// Ctrl+rueda: el ancho por `factor` (<1 acerca), dentro de 10 s y 4 h.
    Q_INVOKABLE void acercar(double factor);
    /// Corre la ventana una fracción del ancho (rueda o arrastre de la regla).
    Q_INVOKABLE void correr(double fraccion);
    /// Vuelve a seguir «ahora» (fijo a un tercio).
    Q_INVOKABLE void alAhora();

    // --- Editar el futuro (pendiente hasta confirmar): "" o por qué no ------------------
    /// Cambia el largo de un paso en `dx` (fracción del ancho).
    Q_INVOKABLE void estirar(const QString& paso, double dx);
    /// Lleva un paso a donde se soltó (`x`, fracción del ancho): detrás del que arranca antes.
    Q_INVOKABLE void mover(const QString& paso, double x);
    /// Corre una pieza dentro de su paso en `dx` (fracción del ancho).
    Q_INVOKABLE void moverPieza(const QString& pieza, double dx);
    /// La escaleta (arrastrar una fila): el paso va detrás de `detrasDe` en `bloque`
    /// (`detrasDe` vacío: al principio del bloque). Solo el futuro; queda pendiente.
    Q_INVOKABLE void reordenar(const QString& paso, const QString& bloque, const QString& detrasDe);
    Q_INVOKABLE void confirmar();
    Q_INVOKABLE void descartar();


   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void mirandoChanged();
    void salidaChanged();
    // Cada parte de la vista con su aviso: la conducción (la hora, lo transcurrido) se
    // mueve cada segundo corriendo; la escaleta y el estante, solo cuando cambian.
    void estadoChanged();
    void escaletaChanged();
    void conduccionChanged();
    void estanteChanged();
    void edadFotosChanged();
    void teclasChanged();
    void multipistaChanged();
    void pendientesChanged();
    void fotosChanged();

   private:
    std::string salidaEfectiva() const;
    /// Junta los avisos del evento en un solo recálculo (en la próxima vuelta del bucle).
    void pedirRecalculo();
    void recalcular();
    /// El estado de cada salida al bus (`linea/<salida>/estado`): el feedback de las superficies.
    void publicarBus(const nlohmann::json& estado);
    /// Las vistas vivas y las fotos según el presupuesto.
    void miniaturas(const std::map<std::string, evento::linea::FuenteMini>& presupuesto, int64_t ahora);
    void fotosPedidas(int64_t ahora);
    void tomarFoto(const std::string& escena);
    /// ¿Le toca otra? No la tiene, cambió lo que muestra o pasaron kFotoCadaMs.
    bool fotoVieja(const std::string& escena, int64_t ahora);
    /// Lo que muestra la escena: sus fuentes, dónde están y sus ajustes.
    std::string firmaDeEscena(const std::string& escena) const;
    /// Las miniaturas «con gráficos» del próximo y los que siguen (ver conGraficos).
    void miniaturasConGraficos(const evento::linea::SalidaResuelta& sr, int64_t ahora);
    /// Un pulso para las condiciones de la línea («tecla:F5»…), por el bus (linea/pulso).
    void pulsar(const std::string& clave);
    void rehacerTeclas();
    /// Prueba `ops` más lo pendiente sobre el plan; si anda, lo suma a lo pendiente.
    QString sumarPendiente(const nlohmann::json& op);
    /// El paso ya salió o está al aire: no se edita (y por qué).
    bool intocable(const std::string& paso, std::string* porque) const;
    QString resultado(const std::string& error);

    EventoViewModel& ev_;
    AppRuntime& rt_; ///< solo para lo que se pide al dueño
    VentanillaMotor& ventanilla_;
    FrameService* frames_ = nullptr;
    control::Acciones* acciones_ = nullptr;
    control::BusEventos* bus_ = nullptr;
    std::unique_ptr<LineaProductor> productor_;

    void setMirando(bool on);
    void setMirandoLinea(bool on);
    /// Quiénes miran: "" la ven, "multipista" ven la Línea multipista, "foto:<escena>" una
    /// caja con la foto de esa escena a la vista (solo se fotografía lo que se ve).
    UsoPorVistas miran_{this, [this](const QString& que) {
        setMirando(miran_.alguien());
        setMirandoLinea(miran_.activo("multipista"));
        if (que.startsWith(QStringLiteral("foto:")) && miran_.activo(que)) pedirRecalculo(); // sin foto: que la saque ya
    }};
    bool mirando_ = false;
    bool mirandoLinea_ = false;
    std::string salida_; ///< "" = la por omisión de la línea
    QTimer segundo_;     ///< mientras se mira: la línea de «ahora» avanza
    bool recalculoPedido_ = false;

    nlohmann::json escaletaJ_, conduccionJ_, estanteJ_, multipistaJ_;
    QVariantList escaleta_, storyboard_, estante_, teclas_, pendientesUi_;
    QVariantMap conduccion_, multipista_, fotos_, edadFotos_;
    QString estado_ = QStringLiteral("parado");

    // La ventana de la Línea.
    int64_t zoomMs_ = 10 * 60 * 1000;
    int64_t corrimientoMs_ = 0;
    evento::linea::Ventana ventana_;
    /// La línea que se ve: el plan (o lo que corre) con lo pendiente aplicado.
    evento::linea::Linea lineaVista_;
    evento::linea::Resolucion resolucionVista_;

    nlohmann::json pendientes_ = nlohmann::json::array();

    // Las miniaturas: las vistas vivas pedidas (escena → la última vez que hicieron
    // falta), las cajas con foto a la vista (cuántas) y cuándo se sacó cada foto.
    std::map<std::string, int64_t> vivas_;
    std::map<std::string, int64_t> fotoMs_;
    std::map<std::string, std::string> fotoFirma_; ///< lo que mostraba la escena en su última foto
    /// Lo último que se le vio cambiar y cuándo (se espera a que se asiente, ver fotoVieja).
    std::map<std::string, std::pair<std::string, int64_t>> fotoCambio_;
    /// Las escenas con su segunda foto pedida: la primera puede ser de antes de que un gráfico terminara de entrar.
    std::set<std::string> fotoConfirmada_;
    std::map<std::string, int> fotosNegras_; ///< cuántas seguidas salieron negras
    std::map<std::string, std::string> fotoBuena_; ///< lo que mostraba la escena en su última foto con imagen
    bool fotoEnCurso_ = false;
    // «Con gráficos»: cada gráfico dibujado una vez por (gráfico, fuente, valores), la firma de
    // cada compuesta (escena, foto y gráficos) y cuándo se dibujó el último.
    std::map<std::string, QImage> capas_;
    std::set<std::string> capasEnCurso_; ///< pedidas a un plugin que todavía no contestó
    std::map<std::string, std::string> firmas_;
    QVariantMap conGraficos_;
    int64_t ultimoDibujoMs_ = 0;
    static constexpr std::size_t kConGraficos = 3; ///< el próximo y los dos que siguen
    static constexpr int64_t kDibujoCadaMs = 2'000; ///< un gráfico por vez: el renderizador hace esperar
    /// Las teclas que espera la línea («tecla:F5» en una condición).
    std::vector<std::string> pulsos_;
    static constexpr int64_t kSoltarVivaMs = 10'000;
    static constexpr int64_t kFotoCadaMs = 300'000;    ///< la de una escena que no cambió
    static constexpr int64_t kFotoSiCambioMs = 20'000; ///< la de una que sí (se la está editando)
    static constexpr int64_t kFotoAsientaMs = 6'000;   ///< quieta después de un cambio (un gráfico se dibuja y entra)
    static constexpr int64_t kFotoConfirmaMs = 12'000; ///< la segunda, después de la primera
    static constexpr int64_t kFotoSeguidasMs = 3'000;  ///< entre una segunda foto y otra (pasa una sola vez)
    static constexpr int64_t kFotoPorEscenaMs = 8'000; ///< entre una renovación y otra, para no juntarlas
    int64_t ultimaFotoMs_ = 0;
    static constexpr int64_t kFotoReintentoMs = 4'000; // si no hubo imagen o salió negra
    static constexpr int kFotoNegras = 2;               // seguidas, antes de creerle
};

} // namespace ba::app
