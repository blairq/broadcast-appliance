// ============================================================================
// src/app/arranque/Configuraciones.hpp — configuraciones con nombre, cada una con lo suyo
//
// Cada configuración es una carpeta `<datos>/Configuraciones/<nombre>/` con TODO lo
// suyo (Config/, Media/, Graficos/, Plugins/, Fotos/, Miniaturas/, Eventos/,
// Recordings/…; ver platform/Paths.hpp): nada se comparte entre configuraciones, así
// un cambio en una (un plugin, una escena) no rompe otra. De la máquina quedan
// Modelos/, Herramientas/, Agentes/, Credenciales/, Logs/ y Runtime/.
//
// CAMBIAR de configuración no copia nada: se anota la activa en
// `<datos>/configuraciones.json` y se reinicia (el launcher le pasa a la app y al
// gateway la carpeta nueva). CREAR una sí escribe sus archivos una vez:
//   - "vacia": la configuración de fábrica;
//   - "actual" u otra por su nombre: una copia (sin grabaciones, salvo que se pida);
//   - "demo:<nombre>": una de las demos que trae el programa (Demos/<idioma>/<nombre>, las
//     del idioma del operador);
//   - "evento:<carpeta>/<inicio|cierre|ultima>": la configuración con la que se hizo
//     un evento (su foto de Config/, ver evento/FotosConfig) y los medios de la actual.
// Cada una puede tener una descripción (configuracion.json en su carpeta).
//
// EVENTOS (docs/planes/PLAN-EVENTO-TODO.md): cada carpeta es UN evento con todo lo
// suyo (escenas, mezclador, medios, asamblea, orden del día, web, guion). En la
// interfaz se llaman «eventos»; nuevoEvento crea la carpeta y su evento en curso:
//   - "cero": de fábrica;   "actual": copia del abierto;   "<carpeta>": de otro;
//   - "plantilla:<nombre>": una demo del programa o una carpeta marcada como plantilla;
//   - "evento:<carpeta>/<foto>": la configuración con que se hizo un evento cerrado;
//   - "repetir:<carpeta>": lo mismo para otra gente (una clase para otro curso).
// Siempre SIN historial: ni grabaciones, ni eventos anteriores, ni el orden del día,
// el quórum o las votaciones de la sesión de donde sale.
// Las rutas que guardan son relativas a su carpeta (arranque/RutasPortables): se
// pueden copiar a otra máquina tal cual.
// ============================================================================
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QVariantList>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include "ui/CapturaError.hpp"

namespace ba::app {

class Configuraciones : public QObject {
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
    Q_PROPERTY(QVariantList lista READ listaUi NOTIFY cambio)
    Q_PROPERTY(QString activa READ activaUi NOTIFY cambio)
    Q_PROPERTY(QVariantList papelera READ papeleraUi NOTIFY cambio)
    Q_PROPERTY(bool vaciando READ vaciando NOTIFY cambio)
    Q_PROPERTY(QVariantList demos READ demosUi CONSTANT)
    /// Las plantillas visibles para un evento nuevo: [{nombre, carpeta, descripcion, demo,
    /// escenario, icono}]. Cambian al ajustarlas, moverlas, ocultarlas o crear una.
    Q_PROPERTY(QVariantList plantillas READ plantillasUi NOTIFY cambio)
    /// Todas las plantillas, para administrarlas (las ocultas también): cambia como `plantillas`.
    Q_PROPERTY(QVariantList plantillasAdmin READ plantillasAdminUi NOTIFY cambio)
    /// La copia que se está haciendo: {nombre, hechos, total} (bytes), o vacío.
    Q_PROPERTY(QVariantMap copia READ copia NOTIFY copiaCambio)

   public:
    using json = nlohmann::json;
    /// `reiniciar`: cierra la app y la vuelve a abrir (con la configuración que quedó anotada).
    explicit Configuraciones(std::function<QString()> reiniciar, QObject* parent = nullptr);

    /// [{nombre, activa, descripcion, creada_ms, desde, bytes}].
    json listar() const;
    std::string activa() const;
    /// Las demos que trae el programa: [{nombre, descripcion}].
    json demos() const;

    /// Crea `nombre` desde `desde` (ver arriba). "" o el error.
    std::string crear(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                      bool conGrabaciones = false);
    /// Un evento nuevo: su carpeta. "cero": de fábrica, con un evento en curso nuevo;
    /// "actual", otra carpeta o "plantilla:<nombre>": COPIA TOTAL (web, guion, medios,
    /// historial, grabaciones; ver copiarTodo); "repetir:<carpeta>" («actual», el abierto): lo
    /// preparado, sin lo que pasó (ni grabaciones, ni preguntas, ni votos, ni quién estuvo), y con
    /// "repetir-lista:<carpeta>" la gente, sin marcar; "evento:<carpeta>/<foto>": la foto de
    /// ajustes de un evento cerrado. No la activa. "" o el error. (En este hilo.)
    /// `cps`: los cuadros por segundo de su lienzo, como video.fps ("25", "30000/1001"; ""
    /// = los que traiga): las plantillas por región (F2-17: con una red de 50 Hz, 25 o 50).
    std::string nuevoEvento(const std::string& nombre, const std::string& desde, const std::string& descripcion = {},
                            const std::string& cps = {});
    /// Lo mismo en otro hilo (una copia puede tardar): progreso en `copia`; al terminar,
    /// nuevoEventoListo y `listo(error)` en el hilo principal; con `abrir`, pasa a él
    /// (reinicia). "" si arrancó, o el error de entrada.
    QString nuevoEventoAparte(const QString& nombre, const QString& desde, bool abrir,
                              std::function<void(QString)> listo, const QString& cps = {});
    QVariantMap copia() const {
        QVariantMap c = copia_;
        if (!c.isEmpty() && copiaContador_) c["hechos"] = static_cast<double>(copiaContador_->load());
        return c;
    }
    /// Marcar una carpeta como plantilla (aparece en «Evento nuevo › desde plantilla»).
    std::string marcarPlantilla(const std::string& nombre, bool plantilla);
    /// Las plantillas VISIBLES, en su orden (las del programa y las carpetas marcadas):
    /// [{nombre (el que se ve), carpeta (para «plantilla:<carpeta>»), descripcion, demo,
    /// escenario, icono}].
    json plantillas() const;
    /// Todas, para administrarlas: [{id (= carpeta), nombre, descripcion, escenario, icono,
    /// visible, programa (viene con el programa), propia (carpeta del usuario), editada (copia
    /// propia de una del programa, que le gana), activa}]. Orden, nombres, descripciones y
    /// visibilidad: <datos>/plantillas.json (sirve igual para las del programa, que no se tocan).
    json plantillasAdmin() const;
    /// Cambia lo que venga: nombre (el que se ve; "" = el de la carpeta), descripcion, visible.
    std::string plantillaAjustar(const std::string& id, const json& cambios);
    /// Un lugar más arriba (delta < 0) o más abajo.
    std::string plantillaMover(const std::string& id, int delta);
    /// Para editarla: si es del programa, primero una copia propia (que le gana); la deja
    /// anotada como activa (quien llama reinicia). "" o el error.
    std::string plantillaParaEditar(const std::string& id);
    /// Saca la copia propia de una del programa (vuelve la original; a la papelera).
    std::string plantillaRestablecer(const std::string& id);
    /// Una plantilla nueva copiando el evento abierto (con todo lo suyo, sin historial).
    std::string plantillaDesdeActual(const std::string& nombre, const std::string& escenario);
    /// crear() y plantillaDesdeActual() en otro hilo: copiar un evento con sus grabaciones son
    /// GB y en el hilo que llama lo trababa. `listo(error)` vuelve en el hilo de este objeto,
    /// después de avisar cambio() si salió bien.
    void crearAparte(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                     bool conGrabaciones, std::function<void(std::string)> listo);
    void plantillaDesdeActualAparte(const std::string& nombre, const std::string& escenario,
                                    std::function<void(std::string)> listo);
    /// Una vez (marca en <datos>/migraciones.json): las carpetas que tenían VARIOS eventos
    /// adentro se separan, cada evento a su carpeta con una copia de los ajustes, escenas
    /// y medios de donde estaba (sin historial). Se queda el en curso (o el último tocado)
    /// y las jornadas automáticas. Antes respalda los Eventos/ en <datos>/Respaldos.
    /// Devuelve lo que hizo (vacío si nada). Antes de abrir el evento (StudioViewModel).
    static json separarEventos(const std::filesystem::path& datos);
    /// Deja anotada `nombre` como activa (sin reiniciar). "" o el error.
    std::string activar(const std::string& nombre);
    /// LA REGLA de abrir otro evento: reinicia la app, así que no con algo al aire (una
    /// transmisión o una grabación). La página y el MCP la piden acá; el predicado lo pone
    /// quien sabe qué está al aire.
    void setAlAire(std::function<bool()> f) { alAire_ = std::move(f); }
    bool alAire() const { return alAire_ && alAire_(); }
    /// "" si se puede pasar a otro evento ahora; si no, por qué.
    std::string puedeCambiar() const;
    std::string renombrar(const std::string& de, const std::string& a);
    std::string describir(const std::string& nombre, const std::string& descripcion);
    /// A la papelera (Configuraciones/.papelera/): nunca la activa.
    std::string borrar(const std::string& nombre);
    /// Lo que está en la papelera, lo último primero: [{id (la carpeta en .papelera),
    /// nombre (el que tenía), borrado_ms}].
    json papelera() const;
    /// Saca `id` de la papelera con su nombre de antes (o `como`, si ese ya está usado).
    std::string recuperar(const std::string& id, const std::string& como = {});
    /// Borra de verdad `id` de la papelera (vacío: todo), en otro hilo. "" si arrancó, o el error.
    std::string vaciarPapelera(const std::string& id = {});
    /// Borra lo que lleva más de `dias` en la papelera (en otro hilo); cuántos. Al arrancar.
    int vaciarViejos(int dias);
    static constexpr int kDiasPapelera = 30;
    bool vaciando() const { return vaciando_; }

    QVariantList listaUi() const;
    QString activaUi() const { return QString::fromStdString(activa()); }
    QVariantList demosUi() const;
    Q_INVOKABLE QString crearUi(const QString& nombre, const QString& desde, const QString& descripcion);
    /// Evento nuevo y, si `abrir`, pasar a él (reinicia).
    Q_INVOKABLE bool nuevoEventoUi(const QString& nombre, const QString& desde, bool abrir, const QString& cps = {});
    /// Lo mismo para otra gente (la clase para otro curso): `desde`, un evento o "" (el abierto);
    /// `conLista`: con las mismas personas, sin marcar que vinieron. Avisa como nuevoEventoAparte.
    Q_INVOKABLE bool repetirUi(const QString& nombre, const QString& desde, bool conLista, bool abrir);
    Q_INVOKABLE void marcarPlantillaUi(const QString& nombre, bool plantilla);
    QVariantList plantillasUi() const;
    QVariantList plantillasAdminUi() const;
    Q_INVOKABLE void plantillaAjustarUi(const QString& id, const QVariantMap& cambios);
    Q_INVOKABLE void plantillaMoverUi(const QString& id, int delta);
    /// La abre para editarla (reinicia con ella).
    Q_INVOKABLE void plantillaEditarUi(const QString& id);
    Q_INVOKABLE void plantillaRestablecerUi(const QString& id);
    Q_INVOKABLE void plantillaBorrarUi(const QString& id);
    Q_INVOKABLE void plantillaDesdeActualUi(const QString& nombre, const QString& escenario);
    /// Activa y reinicia.
    Q_INVOKABLE void cambiarUi(const QString& nombre);
    Q_INVOKABLE void renombrarUi(const QString& de, const QString& a);
    Q_INVOKABLE QString describirUi(const QString& nombre, const QString& descripcion);
    Q_INVOKABLE void borrarUi(const QString& nombre);
    QVariantList papeleraUi() const;
    Q_INVOKABLE void recuperarUi(const QString& id);
    Q_INVOKABLE void vaciarPapeleraUi(const QString& id);
    /// Reinicia con la que esté anotada (después de activar por MCP).
    QString reiniciar() { return reiniciar_ ? reiniciar_() : tr("no se puede reiniciar desde acá"); }

    /// Volver a medir cuánto ocupa cada evento (en otro hilo; avisa con cambio()).
    Q_INVOKABLE void medir();

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    void copiaCambio();
    /// Terminó nuevoEventoAparte: `error` vacío si salió bien; `abriendo` si se reinicia con él.
    void nuevoEventoListo(const QString& nombre, const QString& error, bool abriendo);

   private:
    /// `trabajo` (de los de sin avisar) en el pool; al volver, cambio() si salió y `listo`.
    void aparte(std::function<std::string()> trabajo, std::function<void(std::string)> listo);
    std::string plantillaDesdeActualSinAvisar(const std::string& nombre, const std::string& escenario);
    // Cuánto ocupa cada carpeta: se mide en otro hilo (con grabaciones grandes,
    // recorrerla en cada lectura de la lista trababa la interfaz).
    struct Tamano {
        std::uintmax_t total = 0;
        std::uintmax_t grabaciones = 0;
    };
    /// Lo que lee la interfaz, leído del disco una vez por cambio: recorrer una de estas listas en
    /// QML pide la propiedad entera en cada paso, y con once eventos la ventana se trababa 12 s.
    /// Se tira con cada `cambio` y al segundo (lo que cambie sin avisar). Solo en el hilo de la interfaz.
    struct Leida {
        QVariantList lista;
        std::chrono::steady_clock::time_point hasta{};
    };
    const QVariantList& leida(Leida& l, json (Configuraciones::*leer)() const) const;
    mutable Leida lista_, papelera_, plantillas_, plantillasAdmin_;
    mutable std::mutex tamanosM_;
    std::map<std::string, Tamano> tamanos_;
    std::atomic<bool> midiendo_{false};
    bool otraVez_ = false;         ///< cambió algo mientras se medía
    bool avisandoTamanos_ = false; ///< el cambio() que sale de la medición (no vuelve a medir)
    std::filesystem::path datos() const;
    std::filesystem::path carpeta(const std::string& nombre) const;
    /// crear() sin avisar (lo llama otro hilo).
    std::string crearSinAvisar(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                               bool conGrabaciones = false);
    /// El trabajo de nuevoEvento, sin avisar (se puede llamar desde otro hilo).
    std::string crearEvento(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                            std::atomic<std::uintmax_t>* hechos, const std::string& cps = {});
    /// La carpeta de donde se copia `desde` ("" en `de` si no se copia nada). "" o el error.
    std::string origenDe(const std::string& desde, std::filesystem::path* de) const;
    QVariantMap copia_;
    bool vaciando_ = false;
    /// El error si `nombre` es el que se está creando o del que se copia ("" si no).
    std::string enUsoPorLaCopia(const std::string& nombre) const;
    void vaciar(const std::vector<std::string>& ids);
    std::shared_ptr<std::atomic<std::uintmax_t>> copiaContador_;
    QTimer progresoCopia_; ///< mientras copia, avisa el progreso
    static std::string nombreValido(const std::string& nombre);
    std::function<QString()> reiniciar_;
    std::function<bool()> alAire_;
};

/// El evento de la plantilla del programa de un escenario (el `escenario` de su
/// plantillaDatos, el id de su guía: datos/escenarios, evento_escenario), en el
/// idioma del operador: el evento.json de su carpeta Eventos/. null si no hay. Con
/// esto el asistente arma la línea de un evento desde la guía (linea_desde_plantilla).
nlohmann::json eventoDeEscenario(const std::string& escenario);

} // namespace ba::app
