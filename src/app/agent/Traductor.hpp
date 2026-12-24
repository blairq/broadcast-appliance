// src/app/agent/Traductor.hpp — traducción en vivo de las salidas de texto (Studio.traductor)
//
// Una TRADUCCIÓN toma una salida de texto (lo que transcribe una «Voz a texto»:
// «Orador») y publica otra salida con lo mismo en otro idioma («Orador · en»).
// Esa salida es como cualquier otra: la lee una tarjeta «Texto a voz» con una
// voz de ese idioma, va a subtítulos en un rótulo, a archivo .txt/.srt, a los
// disparadores. Idiomas: castellano, inglés, portugués (Brasil), francés,
// alemán, ruso y chino mandarín.
//
// EL ORIGEN es el idioma del EVENTO (ba::i18n::idiomaDelEvento: lo que se dice en
// la sala), salvo que una traducción diga otro (`idioma_desde`). Los destinos son
// los que tienen paquete desde ese idioma, directo o pasando por el inglés. Los
// códigos de los paquetes («pt») y los de ba::i18n («pt-BR») se corresponden en un
// solo lugar: codigoDe.
//
// EL MOTOR. Modelos OPUS-MT empaquetados por Argos Translate (CTranslate2), sin
// red, en el procesador: 0,1 a 0,6 s por frase. Corren en un proceso aparte (el
// Python del programa, assets/traductor/traductor.py): si se cae, la emisión
// sigue y se vuelve a lanzar. Castellano <-> inglés y castellano <-> portugués
// son directos; el resto pasa por el inglés (dos pasos). Los paquetes están en
// el catálogo de modelos (tipo «traduccion»: URL y sha256) y se bajan a Modelos/.
//
// EL GLOSARIO. Antes de traducir, los términos conocidos se reemplazan por su
// traducción ya hecha (medido: el modelo los respeta; sin esto «cuarto
// intermedio» sale «middle room»). El de fábrica (datos/glosario-traduccion.json:
// cabina, asamblea y localidades) más el del operador, que se suma o lo pisa:
// Datos/Config/glosario-traduccion.json. Los grupos se pueden apagar.
//
// ORACIONES ENTERAS. La transcripción continua manda un pedazo en cada pausa
// del orador, a veces a mitad de una idea; traducido suelto sale mal. Se juntan
// los pedazos hasta que uno termina en punto (., ?, !, …) o pasa `espera_ms`
// (0,6 s por defecto) sin que llegue otro. Si el orador encadena sin punto, a
// los `maximo_ms` de juntar (8 s por defecto) o a los 280 caracteres se traduce
// lo que hay, hasta la última coma si la hay.
//
// CADA TRADUCCIÓN ES UNA TARJETA «Traducir» del rack de audio (AudioRack, sin
// audio: va al lado de la voz a texto cuya salida traduce) y se guarda con el
// rack. Sin racks (compilado sin CLAP) se guarda en Datos/Config/traducciones.json;
// lo que hubiera ahí pasa a tarjetas la primera vez (el archivo queda como
// traducciones.json.migrado).
#pragma once

#include <QObject>
#include <QUrl>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include "ui/CapturaError.hpp"

class QTimer;

namespace ba::app::plugins {
class Hijo;
}

namespace ba::app::agent {

class ModelosLocales;
class FlujosTexto;

class Traductor : public QObject {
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
    /// [{id, desde, idioma_desde, a, nombre, activa, rotulo, archivo, estado, faltan, ultima}]
    Q_PROPERTY(QVariantList traducciones READ traduccionesQml NOTIFY cambio)
    /// [{codigo, nombre}]
    Q_PROPERTY(QVariantList idiomas READ idiomasQml CONSTANT)
    /// Las columnas del glosario además de la clave (la forma en castellano, `es`, con la
    /// que se guarda cada término): [{codigo, nombre}].
    Q_PROPERTY(QVariantList idiomasGlosario READ idiomasGlosarioQml CONSTANT)
    /// [{es: [...], en, pt, fr, de, ru, zh, grupo, origen: fabrica|operador, activo}]
    Q_PROPERTY(QVariantList glosario READ glosarioQml NOTIFY glosarioCambio)
    /// [{grupo, nombre, activo, cuantos}]
    Q_PROPERTY(QVariantList grupos READ gruposQml NOTIFY glosarioCambio)
    /// listo | arrancando | apagado | error: …
    Q_PROPERTY(QString motor READ motor NOTIFY cambio)
    Q_PROPERTY(QString archivoGlosario READ archivoGlosarioTexto CONSTANT)
    /// Desde y hacia qué idiomas se traduce en el evento abierto (idiomasDelEvento con su
    /// idioma): cambia con el idioma del evento y con los paquetes que se bajan.
    Q_PROPERTY(QVariantMap delEvento READ delEvento NOTIFY delEventoCambio)

    /// {origen: [{codigo, nombre, pasos, enElVideo}]}: a qué se traduce desde cada idioma. `enElVideo`:
    /// si su alfabeto entra en los subtítulos de adentro del video (motor/Subtitulos608.hpp).
    Q_PROPERTY(QVariantMap destinosPor READ destinosPor NOTIFY delEventoCambio)

   public:
    using json = nlohmann::json;
    using Listo = std::function<void(json)>;

    Traductor(std::filesystem::path dataRoot, ModelosLocales& modelos, FlujosTexto& flujos,
              QObject* parent = nullptr);
    ~Traductor() override;

    static const std::map<std::string, std::string>& nombresIdiomas();
    /// El código de los paquetes para un idioma de ba::i18n ("pt-BR" → "pt"); "" si no hay
    /// paquetes de esa lengua. La única correspondencia entre los dos.
    static std::string codigoDe(const std::string& idioma);
    /// El idioma de origen de fábrica: el del evento abierto ("" si no se puede traducir).
    static std::string origen();
    /// A qué idiomas se puede traducir desde `de` (con paquete directo o por el inglés,
    /// bajado o no): [{codigo, nombre, pasos}].
    json destinos(const std::string& de) const;

    /// Dónde viven las traducciones: las tarjetas «Traducir» de los racks. Los
    /// ids son los de las tarjetas («<fuente>#<nodo>»).
    struct Tarjetas {
        std::function<json()> listar; ///< [{id, fuente, nodo, desde, idioma_desde, a, nombre, rotulo,
                                      ///< archivo, activa, espera_ms}]
        /// Agrega una (en `t["fuente"]` o al lado de la voz a texto de `t["desde"]`). "" o el error.
        std::function<std::string(const json& t, std::string* id)> agregar;
        std::function<std::string(const std::string& id, const json& cambios)> ajustar;
        std::function<std::string(const std::string& id)> quitar;
    };
    void setTarjetas(Tarjetas t);
    /// Vuelve a leer las tarjetas (cuando cambia un rack).
    void sincronizar();

    // --- Traducciones (configuración) --------------------------------------------------
    json lista() const;
    /// Traduce la salida `desde` (en `idiomaDesde`) a `a`; publica en `nombre`
    /// ("" = «<desde> · <a>»). `opciones`: {rotulo, archivo, activa}. "" o el error.
    std::string agregar(const std::string& desde, const std::string& idiomaDesde, const std::string& a,
                        const std::string& nombre, const json& opciones, json* hecha);
    std::string ajustar(const std::string& id, const json& cambios);
    std::string quitar(const std::string& id);
    /// Para FlujosTexto: las salidas que publica el traductor, con su configuración.
    json salidas() const;
    json salidaDe(const std::string& flujo) const;

    // --- Traducir una frase ---------------------------------------------------------------
    /// {texto, ms, pasos} o {error}. `de` vacío = el idioma del evento.
    void traducir(const QString& texto, const std::string& de, const std::string& a, Listo listo);
    /// Los paquetes que faltan bajar para ir de `de` (vacío = el del evento) a `a` (repos del catálogo).
    json faltan(const std::string& de, const std::string& a) const;
    /// Baja lo que falte (de a uno; sigue solo). "" o el error.
    std::string bajar(const std::string& de, const std::string& a);

    // --- Glosario ---------------------------------------------------------------------------
    /// El glosario entero (fábrica + operador), cada término con su origen y si está activo.
    json glosario() const;
    /// Suma o pisa un término (el operador): {es: [..] o "...", en, pt, fr, de, ru, zh, grupo?}.
    std::string glosarioAgregar(const json& entrada);
    /// Saca un término del operador o apaga uno de fábrica (por su primer `es`).
    std::string glosarioQuitar(const std::string& es);
    std::string glosarioGrupo(const std::string& grupo, bool activo);
    std::filesystem::path archivoGlosario() const;
    /// El glosario en CSV para que lo revise la institución:
    /// «es;en;pt;fr;de;ru;zh;grupo;revisado_por» (las formas de `es` separadas por «|»).
    std::string glosarioCsv() const;
    /// Vuelve el CSV revisado: cada fila suma o pisa un término con la marca `revisado_por`. Devuelve cuántos o el error.
    std::string glosarioImportarCsv(const std::string& csv, const std::string& revisadoPor, int* cuantos);

    // --- Para la interfaz -----------------------------------------------------------------
    QVariantList traduccionesQml() const;
    QVariantList idiomasQml() const;
    QVariantList idiomasGlosarioQml() const;
    QVariantList glosarioQml() const;
    QVariantList gruposQml() const;
    QString motor() const { return motor_; }
    QString archivoGlosarioTexto() const;
    /// Las salidas de texto que se pueden traducir (las de las tarjetas y las ya traducidas).
    Q_INVOKABLE QStringList salidasDisponibles() const;
    /// Desde y hacia qué idiomas se traduce en un evento de `idiomaEvento` (el código de
    /// ba::i18n del evento, "" = el del operador): {evento, origen, nombre, destinos:
    /// [{codigo, nombre, pasos}], ejemplo (una frase para probar, en ese idioma), error si
    /// no hay}.
    QVariantMap idiomasDelEvento(const QString& idiomaEvento) const;
    QVariantMap destinosPor() const;
    QVariantMap delEvento() const { return idiomasDelEvento(idiomaEvento_); }
    /// El idioma del evento abierto (lo pone quien sabe del evento: StudioViewModel).
    void setIdiomaEvento(const QString& codigo);
    /// `de` vacío = el idioma del evento.
    Q_INVOKABLE bool agregarUi(const QString& desde, const QString& a, const QString& nombre,
                                  const QString& de = QString());
    Q_INVOKABLE void ajustarUi(const QString& id, const QVariantMap& cambios);
    Q_INVOKABLE void quitarUi(const QString& id);
    Q_INVOKABLE void bajarUi(const QString& de, const QString& a);
    /// Prueba una frase: el resultado llega por `probado`.
    Q_INVOKABLE void probarUi(const QString& texto, const QString& a, const QString& de = QString());
    Q_INVOKABLE bool glosarioAgregarUi(const QVariantMap& entrada);
    Q_INVOKABLE void glosarioQuitarUi(const QString& es);
    Q_INVOKABLE void glosarioGrupoUi(const QString& grupo, bool activo);
    /// Escribe el CSV para revisión en Datos/Config/glosario-para-revision.csv y devuelve la ruta.
    Q_INVOKABLE QString glosarioExportarUi();
    /// Importa el CSV revisado (`url` de un FileDialog). "" o el error.
    Q_INVOKABLE QString glosarioImportarUi(const QUrl& url, const QString& revisadoPor);

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    void glosarioCambio();
    void delEventoCambio();
    void probado(const QString& a, const QString& texto, bool ok);

   private:
    struct Pedido {
        json mensaje;
        Listo listo;
    };
    /// Los paquetes para ir de `desde` (vacío = el idioma del evento) a `a`.
    json pasos(const std::string& desde, const std::string& a, std::string* error) const;
    /// El error de un evento cuyo idioma no se puede traducir.
    static std::string sinOrigen();
    json glosarioActivo() const;
    void leer();
    void guardar() const;
    void leerGlosario();
    void guardarGlosario() const;
    void arrancarMotor();
    void fallarCola(); ///< el motor no arrancó: contesta lo pedido con el error
    void alSalir();
    void leerSalida();
    void mandar();
    void alFrase(const QString& flujo, const QString& texto);

    std::filesystem::path root_;
    ModelosLocales& modelos_;
    FlujosTexto& flujos_;
    json traducciones_ = json::array(); ///< las tarjetas (o el archivo, sin racks), con `nombre` ya resuelto
    Tarjetas tarjetas_;
    /// Las del archivo viejo que todavía no pasaron a tarjeta (su rack no está
    /// montado): siguen traduciendo y se reintenta en cada cambio de los racks.
    json porMigrar_ = json::array();
    bool migrando_ = false;
    void migrar();
    json fabrica_ = json::array();   ///< datos/glosario-traduccion.json
    json operador_ = json::object(); ///< {terminos: [...], apagados: [es...], grupos_apagados: [...]}
    std::unique_ptr<plugins::Hijo> hijo_;
    QByteArray pendiente_;
    QString motor_ = "apagado";
    QString idiomaEvento_; ///< el del evento abierto ("" = el del operador)
    std::deque<Pedido> cola_;
    std::map<long long, Listo> enCurso_;
    long long n_ = 0;
    int caidas_ = 0;
    std::map<std::string, json> ultima_; ///< id de traducción -> {texto, ms, hora}
    /// Lo que llegó de cada traducción y todavía no cierra una oración (la
    /// transcripción corta en cada pausa, a veces a mitad de idea).
    struct Junta {
        QString texto;
        QTimer* timer = nullptr;
        qint64 desde = 0; ///< cuándo llegó el primer pedazo de lo que se está juntando
    };
    std::map<std::string, Junta> juntas_;
    void soltar(const std::string& id);
};

} // namespace ba::app::agent
