// ============================================================================
// src/app/ui/OficioViewModel.hpp — la herramienta central de la versión, para la ventana
//
// Studio.oficio: el documento del oficio (oficio/Oficio.hpp) del evento abierto. Guarda, deshace
// y reparte lo que cambia: a la ventana, a los gráficos, al teleprompter y a la página del evento.
// Las reglas de cada oficio están en su tipo; acá solo se conecta.
//
//   Config/oficio.json          {tipo: documento}, del evento
//   Config/oficio-equipo.json   {tipo: lo compartido}, de la instalación (la biblioteca de cantos)
//
// CADA SEGUNDO se vuelve a calcular la vista (un precio que cambia a las doce, una charla que se
// atrasa); se avisa solo si cambió algo.
// ============================================================================
#pragma once

#include "evento/TemaEvento.hpp"
#include "oficio/Oficio.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <filesystem>
#include <functional>
#include <map>
#include <memory>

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
        RotuladorViewModel* rotulador = nullptr;
    };
    explicit OficioViewModel(Partes partes, QObject* parent = nullptr);
    ~OficioViewModel() override;

    /// El tipo de cada versión («deportes» → «torneo»), o "" si no tiene uno propio.
    static std::string tipoDe(const std::string& programa);

    QString tipo() const { return QString::fromStdString(tipo_); }
    QStringList disponibles() const;
    QVariantMap vista() const;
    bool puedeDeshacer() const { return mesa_ && mesa_->puedeDeshacer(); }
    QString aviso() const { return aviso_; }

    Q_INVOKABLE void elegir(const QString& tipo);
    /// Hace una acción. "" o el error, para mostrar.
    Q_INVOKABLE QString hacer(const QString& accion, const QVariantMap& datos = {});
    Q_INVOKABLE QString deshacer() { return hacer(QStringLiteral("deshacer")); }
    /// Guarda en la carpeta del evento el texto `cual` (la minuta, la planilla). La ruta, o "" si no hay.
    Q_INVOKABLE QString guardarArchivo(const QString& cual);

    /// Copia una imagen (SVG, PNG o WebP: el logo de un auspiciante) a la página del evento: {archivo,
    /// error}. `archivo` es lo que se guarda en el documento; la página la ve en /evento/<archivo>.
    Q_INVOKABLE QVariantMap subirImagen(const QString& origen);
    /// Lo mismo con una foto de un teléfono o una cámara (JPG, PNG o WebP): la endereza, la achica a 1920
    /// y le saca los datos de la cámara (evento/FotoWeb).
    Q_INVOKABLE QVariantMap subirFoto(const QString& origen);

    // --- Desde C++ (el asistente, la página del evento, la asamblea) ---------------------------
    std::string aplicar(const std::string& accion, const nlohmann::json& datos);
    /// El documento entero.
    const nlohmann::json& datos() const;
    /// Lo calculado, como lo ve la ventana.
    const nlohmann::json& vistaJson() const { return vista_; }
    /// Lo que ofrece: {accion: qué hace y qué campos lleva}.
    nlohmann::json acciones() const;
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

   private:
    using Copiar = evento::RecursoCopiado (*)(const std::filesystem::path& carpetaEvento, const std::filesystem::path& origen);
    QVariantMap subirALaWeb(const QString& origen, Copiar copiar);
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
    std::string prompter_, escena_;
    bool arranco_ = false; ///< al abrir, el teleprompter y la escena quedan como están
    QString aviso_;
    QTimer reloj_, graficos_;
};

} // namespace ba::app
