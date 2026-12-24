// ============================================================================
// src/app/ui/OficioViewModel.hpp — la herramienta central de la versión, para la ventana
//
// Studio.oficio: el documento del oficio (oficio/Oficio.hpp) del evento abierto. Guarda, deshace
// y reparte lo que cambia: a la ventana, a los gráficos, al teleprompter y a la página del evento.
// Las reglas de cada oficio están en su tipo; acá solo se conecta.
//
//   Config/oficio.json          {tipo: documento}, del evento
//   Config/oficio-equipo.json   {tipo: lo compartido}, de la instalación (la biblioteca de cantos)
//   Config/oficio-pasos.json    lo que se puede deshacer del último evento abierto. De la instalación:
//                               así no viaja con el evento si se lo copia o se lo guarda en un archivo
//
// CADA SEGUNDO se vuelve a calcular la vista (un precio que cambia a las doce, una charla que se
// atrasa); se avisa solo si cambió algo.
// ============================================================================
#pragma once

#include "oficio/Oficio.hpp"
#include "oficio/PedidoDeEscena.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>

namespace ba::app {

class RotuladorViewModel;

class OficioViewModel : public QObject {
    Q_OBJECT
    /// Cuál es: el de la versión. En la completa se elige (`elegir`).
    Q_PROPERTY(QString tipo READ tipo NOTIFY cambio)
    /// Los que se pueden elegir (uno solo, salvo en la completa).
    Q_PROPERTY(QStringList disponibles READ disponibles CONSTANT)
    /// Lo que se muestra, ya calculado. Lo de `privado` no sale en la página del evento.
    Q_PROPERTY(QVariantMap vista READ vista NOTIFY cambio)
    Q_PROPERTY(bool puedeDeshacer READ puedeDeshacer NOTIFY cambio)
    /// Lo que le falta para verse («la escena al aire no tiene el gráfico letra»), o "".
    Q_PROPERTY(QString aviso READ aviso NOTIFY avisoCambio)
    /// Un proyecto ya usado al que le falta su Config/oficio.json, o lo tiene roto: qué pasó, o "".
    /// Uno nuevo no avisa. `hayCopia`: está la copia que se guarda al lado (oficio.copia.json).
    Q_PROPERTY(QString datosPerdidos READ datosPerdidos NOTIFY datosPerdidosCambio)
    Q_PROPERTY(bool hayCopia READ hayCopia NOTIFY datosPerdidosCambio)

   public:
    /// Lo de afuera que necesita, como funciones: se prueba sin motor ni sala.
    struct Partes {
        std::filesystem::path datos;  ///< la raíz de datos del evento
        std::filesystem::path equipo; ///< la de la instalación
        std::string tipo;             ///< el de la versión; "" = se elige
        /// La hora, desde cuándo se graba, el huso del evento… (oficio::Momento).
        std::function<oficio::Momento()> momento;
        std::function<std::filesystem::path()> carpetaEvento;
        std::function<void(const std::string& titulo, const std::string& texto)> prompter;
        std::function<void(const std::string& escena)> escena; ///< la saca al aire
        /// ¿Esa escena existe? ¿Muestra alguna cámara? Sin esto, se supone que sí a las dos.
        std::function<bool(const std::string& escena)> hayEscena, seVeGente;
        RotuladorViewModel* rotulador = nullptr;
    };
    explicit OficioViewModel(Partes partes, QObject* parent = nullptr);
    ~OficioViewModel() override;

    /// El tipo de cada versión («deportes» → «torneo»), o "" si no tiene uno propio.
    static std::string tipoDe(const std::string& programa);

    QString tipo() const { return QString::fromStdString(tipo_); }
    QStringList disponibles() const;
    QVariantMap vista() const;
    bool puedeDeshacer() const { return mesa_ && mesa_->puedeDeshacer(momento()); }
    QString aviso() const { return aviso_; }
    QString datosPerdidos() const { return datosPerdidos_; }
    bool hayCopia() const;
    /// Vuelve a la copia (la de la última vez que se guardó bien). false si no hay.
    Q_INVOKABLE bool recuperarDatos();
    /// Sigue sin los datos (empieza de cero): deja de avisar.
    Q_INVOKABLE void seguirSinDatos();

    Q_INVOKABLE void elegir(const QString& tipo);
    /// Hace una acción. "" o el error, para mostrar.
    Q_INVOKABLE QString hacer(const QString& accion, const QVariantMap& datos = {});
    /// Lo último, o el paso que se diga (el `id` de `vista.privado.pasos`: {id, accion, que, ms}).
    Q_INVOKABLE QString deshacer(int paso = 0) { return hacer(QStringLiteral("deshacer"), {{"paso", paso}}); }
    /// Guarda en la carpeta del evento el texto `cual` (la minuta, la planilla). La ruta, o "" si no hay.
    Q_INVOKABLE QString guardarArchivo(const QString& cual);

    // --- Desde C++ (el asistente, la página del evento, la asamblea) ---------------------------
    /// `deAfuera`: lo pide el asistente o un teléfono, no la ventana (oficio::Momento).
    std::string aplicar(const std::string& accion, const nlohmann::json& datos, bool deAfuera = false, bool porTelefono = false);
    /// La vista entera para el asistente y los teléfonos (oficio::Oficio::paraAfuera).
    nlohmann::json vistaDeAfuera() const;
    /// El documento entero.
    const nlohmann::json& datos() const;
    /// Lo calculado, como lo ve la ventana.
    const nlohmann::json& vistaJson() const { return vista_; }
    /// Lo que ofrece: {accion: qué hace y qué campos lleva}.
    nlohmann::json acciones() const;
    /// Las que se hacen con una tecla aunque el programa esté atrás (oficio/Oficio.hpp).
    nlohmann::json teclas() const;
    /// Para la página del evento: {tipo, v, datos}, o null si todavía no se cargó nada.
    nlohmann::json paraLaWeb() const;
    /// Un tipo que vive en otro módulo (los expedientes del concejo): de ahí se lee lo público y
    /// acá no se guarda nada.
    void ponerExterno(const std::string& tipo, std::function<nlohmann::json()> leer);
    /// Volver a mirar los gráficos: cambió la escena al aire o lo que hay en ella.
    void revisarGraficos();

   signals:
    /// Cambió la vista: por una acción, por deshacer o porque pasó el tiempo.
    void cambio();
    /// Cambió lo que se publica.
    void cambioPublico();
    /// Cambió el documento (una acción o deshacer): `accion` es cuál.
    void cambioDatos(const QString& accion);
    void avisoCambio();
    void datosPerdidosCambio();

   private:
    void cargar();
    void guardar();
    void calcular();
    void aplicarRotulos();
    oficio::Momento momento() const;

    Partes p_;
    std::string tipo_;
    std::unique_ptr<oficio::Mesa> mesa_;
    std::map<std::string, std::function<nlohmann::json()>> externos_;
    nlohmann::json delEvento_, delEquipo_; ///< los dos archivos, enteros
    nlohmann::json vista_ = nlohmann::json::object();
    nlohmann::json publico_;
    nlohmann::json rotulos_ = nlohmann::json::array();
    /// Lo último que se le puso a cada fuente de gráfico: no se repite lo mismo.
    std::map<qulonglong, nlohmann::json> puestos_;
    std::set<qulonglong> llenas_; ///< las que llena ahora (RotuladorViewModel::delOficio)
    std::string prompter_;
    oficio::PedidoDeEscena escena_;
    bool arranco_ = false; ///< al abrir, el teleprompter y la escena quedan como están
    QString aviso_;
    QString datosPerdidos_;
    void revisarDatos(bool habia);
    QTimer reloj_, graficos_;
};

} // namespace ba::app
