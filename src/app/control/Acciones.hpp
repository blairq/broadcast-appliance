// SPDX-License-Identifier: GPL-2.0-or-later
//
// Acciones: el catálogo de cosas que se hacen «de un golpe» (TAKE, FTB, armar
// una escena, siguiente orador, siguiente punto, mutear un micrófono, subir una
// capa DSK, correr el prompter…) y los ATAJOS de teclado que las disparan.
//
// Cada acción es una herramienta MCP con argumentos fijos, o una «interna»
// que necesita mirar el estado (alternar el mudo de una fuente, subir o bajar
// una capa). La ejecución pasa por el mismo camino que todo lo demás (McpCore,
// como una persona: «atajo»).
//
// Muchas salidas (docs/planes/PLAN-SALIDAS.md): los atajos manejan UNA salida
// (`salida`, "" = la por omisión) y lo que corren va con esa en el contexto
// (CallContext::salida). Una acción con «@<salida>» al final («take@cam2») va a esa
// sin importar cuál manejan. «salida:siguiente», «salida:anterior» y «salida:<id>»
// cambian la que manejan (no se guarda: al arrancar, la por omisión).
//
// La línea de tiempo (PLAN-LINEA-DE-TIEMPO 3.5 D): GO, HOLD, mover el próximo,
// saltar y un adlib por ítem del estante, cada una también por salida
// («linea_go@sala»: la salida va en los argumentos de la herramienta). El feedback
// lo publica LineaViewModel en el bus (`linea/<salida>/estado`).
//
// Atajos (Config/atajos.json): [{tecla: "Ctrl+Shift+T", accion, global}]. Los
// locales funcionan con la ventana del programa al frente (un Shortcut de QML
// por atajo); los GLOBALES, aunque la ventana no tenga el foco (macOS:
// RegisterEventHotKey; Windows: RegisterHotKey; Linux: todavía no). Un pedal
// de prompter que se presenta como teclado se asigna igual.
#pragma once

#include <QObject>
#include <QVariantList>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"
#include "escenas/RefEscena.hpp"

namespace ba::app::control {

class AtajosGlobales;

class Acciones : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    Q_PROPERTY(QVariantList atajos READ atajosUi NOTIFY cambio)
    Q_PROPERTY(bool globalesDisponibles READ globalesDisponibles CONSTANT)
    /// La salida que manejan los atajos ("" = la por omisión).
    Q_PROPERTY(QString salida READ salidaUi WRITE setSalidaUi NOTIFY salidaCambio)
   public:
    using json = nlohmann::json;
    using Listo = std::function<void(bool ok, const std::string& texto)>;
    struct Ganchos {
        /// `salida`: la de la acción o la que manejan los atajos ("" = la por omisión).
        std::function<void(const std::string& herramienta, const json& args, const std::string& salida, Listo listo)>
            ejecutar;
        /// Las salidas: [{id, nombre, color, por_omision}], la por omisión primera.
        std::function<json()> salidas;
        /// Las escenas (id, nombre): «armar:<id>» y «cortar:<id>» (escenas/RefEscena.hpp).
        std::function<::ba::app::escenas::TablaEscenas()> escenas;
        std::function<std::vector<std::string>()> fuentesAudio;
        std::function<bool(const std::string& fuente, const std::string& salida)> mudo;
        /// ¿La capa está arriba en esa salida? ("" = la por omisión: cada una sube las suyas).
        std::function<bool(int capa, const std::string& salida)> dskArriba;
        /// ¿La herramienta central de esta versión (oficio/Oficio.hpp) tiene esa acción?
        std::function<bool(const std::string& accion)> oficioTiene;
        /// Las teclas que suma ese oficio (oficio/Oficio.hpp, `teclas`).
        std::function<json()> oficioTeclas;
        /// El estante de la línea de tiempo: [{id, texto, esPaso}] (lo pone LineaViewModel).
        std::function<json()> estante;
        /// Un pulso para las condiciones de la línea («tecla:F5»): cada atajo que se
        /// toca lo manda (lo pone LineaViewModel).
        std::function<void(const std::string& clave)> pulso;
    };
    Acciones(const std::filesystem::path& datos, QObject* parent = nullptr);
    ~Acciones() override;
    Ganchos& ganchos() { return g_; }

    /// [{id, nombre, grupo, herramienta?, args?}] (las de escenas y fuentes, con lo que hay ahora).
    json catalogo() const;
    /// La herramienta y los argumentos de una acción ({herramienta, args, salida, salida_pedida},
    /// {elegir_salida} para las que cambian la salida, o {error}). `salida`: la de «@<salida>»
    /// (salida_pedida) o la que manejan los atajos.
    json resolver(const std::string& id) const;
    /// Ejecuta una acción por su id (como una persona: el atajo). "" (mandada) o el error.
    std::string ejecutar(const std::string& id, Listo listo = {});
    /// Cómo se llama una acción para quien la usa («Marcar este momento»); su id si no está.
    std::string nombreDe(const std::string& id) const;

    json atajos() const { return atajos_; }
    const std::string& salida() const { return salida_; }
    /// Cambia la salida que manejan los atajos (id; «siguiente», «anterior»; "" = la
    /// por omisión). "" o el error.
    std::string setSalida(const std::string& salida);
    QString salidaUi() const { return QString::fromStdString(salida_); }
    void setSalidaUi(const QString& s) { setSalida(s.toStdString()); }
    /// Asigna `tecla` (texto de QKeySequence, p. ej. "Ctrl+Shift+T" o "F5") a `accion`. "" o el error (conflicto incluido).
    std::string asignar(const std::string& tecla, const std::string& accion, bool global);
    bool quitar(const std::string& tecla);
    bool globalesDisponibles() const;
    /// Los atajos de una escena («armar:<escena>», «cortar:<escena>») van por su id, con
    /// el nombre al lado (`escena`, para leer): lo de antes (por el nombre) pasa al id y
    /// el nombre se pone al día (un renombre). Se guarda si cambió. Con cada cambio de
    /// escenas (ControlViewModel, la foto).
    void seguirEscenas(const escenas::TablaEscenas& t);

    QVariantList atajosUi() const;
    Q_INVOKABLE QVariantList catalogoUi() const;
    Q_INVOKABLE void ejecutarUi(const QString& id);
    /// Tocaron la tecla de un atajo: su acción y el pulso «tecla:<tecla>» para la línea.
    /// "" o el error.
    std::string tecla(const std::string& tecla);
    Q_INVOKABLE void teclaUi(const QString& t) { avisarError(QString::fromStdString(tecla(t.toStdString()))); }
    Q_INVOKABLE void asignarUi(const QString& tecla, const QString& accion, bool global);
    Q_INVOKABLE bool quitarUi(const QString& tecla);
    /// El atajo de una acción («Ctrl+T»), para los tooltips. "" si no tiene.
    Q_INVOKABLE QString atajoDe(const QString& accion) const;
    /// Que `ventana` no salga en lo que se graba o se comparte de la pantalla, donde el sistema lo permite
    /// (Windows 10 2004 o posterior).
    Q_INVOKABLE static void fueraDeLaCaptura(QObject* ventana);

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    void salidaCambio();
    /// Se apretó la tecla de una acción y terminó: qué era y "" o el error. Con el programa atrás, es lo
    /// único que dice que anduvo (qml/AvisoDeTecla.qml).
    void respondio(const QString& nombre, const QString& error);

   private:
    void guardar() const;
    void registrarGlobales();
    std::filesystem::path archivo_;
    Ganchos g_;
    json atajos_ = json::array();
    std::string salida_;
    /// Si `id` es el de una salida (o su nombre), su id; si no, "".
    std::string salidaExistente(const std::string& id) const;
    json resolverSinSalida(const std::string& id, const std::string& salida) const;
    std::unique_ptr<AtajosGlobales> globales_;
};

/// Atajos que funcionan aunque la ventana no tenga el foco (por sistema).
class AtajosGlobales {
   public:
    virtual ~AtajosGlobales() = default;
    /// Registra `tecla` (QKeySequence portable); `fn` se llama en el hilo de la interfaz. false si no se pudo.
    virtual bool registrar(const std::string& tecla, std::function<void()> fn) = 0;
    virtual void limpiar() = 0;
    static std::unique_ptr<AtajosGlobales> crear(); ///< nullptr si el sistema no tiene
};

} // namespace ba::app::control
