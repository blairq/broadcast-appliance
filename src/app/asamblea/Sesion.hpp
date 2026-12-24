// SPDX-License-Identifier: GPL-2.0-or-later
//
// Sesion: en qué está la sesión del cuerpo (sin abrir, abierta, en cuarto
// intermedio, reservada, levantada), quién está sentado y la votación en curso,
// voto por voto. Cada cosa queda con su hora para el acta.
//
//   - La presencia es de los integrantes del Cuerpo con banca: se marca a mano
//     (`presente`) y se suma la de los que entran por la banca virtual o la central.
//   - Sin quórum no se abre ni se vota, salvo que se diga el motivo, que va al acta.
//   - Una votación se PROCLAMA solo cuando las cuentas cierran: en la nominal, cada
//     presente con su voto (o «no vota»); a mano alzada y en la secreta, los votos suman los presentes.
//     Si empata con mayoría simple, pide el voto de quien preside.
//   - El cuarto intermedio y la sesión reservada tapan lo que sale y lo callan
//     (Ganchos::tapar). La reservada, además, frena lo que se graba y se transcribe
//     (Ganchos::reservar) y `vigilar` lo vuelve a frenar si alguien lo prende.
//
// El resultado va a Votaciones::cargarOficial (Quórum, acta, bus): acá no se guarda
// otra copia. Config/sesion-cuerpo.json (la sesión en curso, con los votos ya tomados).
#pragma once

#include <QObject>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"

namespace ba::app::asamblea {

class Sesion : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE): a quien mira. true si no hubo.
    bool sinError(const std::string& e) {
        const QString t = QString::fromStdString(e);
        if (!t.isEmpty() && !::ba::app::CapturaError::tomar(t)) emit notify(t, "error");
        return t.isEmpty();
    }
    Q_PROPERTY(QVariantMap estado READ estadoUi NOTIFY cambio)
   public:
    using json = nlohmann::json;
    struct Ganchos {
        std::function<json()> integrantes;                   ///< los del Cuerpo
        std::function<std::vector<std::string>()> conectados; ///< ids presentes por la banca virtual o la central
        std::function<json()> quorum;                        ///< Quorum::estado
        /// Tapa lo que sale con una placa, y lo calla; con false, lo destapa.
        std::function<void(bool tapar, const std::string& texto)> tapar;
        /// Frena (true) o deja seguir (false) lo que guarda lo que se dice: grabaciones y transcripción.
        std::function<void(bool reservar)> reservar;
        /// ¿Hay algo saliendo o guardándose sin tapar? (para `vigilar`)
        std::function<bool()> algoAbierto;
        std::function<json(const json& resultado)> cargarOficial; ///< Votaciones::cargarOficial
        /// La votación, también en los celulares de los conectados ("" la cierra).
        std::function<void(const std::string& tema)> celulares;
        /// Empieza otra sesión: se guardan aparte y se borran las votaciones y lo tratado de esta.
        std::function<void(std::int64_t abrio, bool conPendientes)> deCero;
        std::function<std::int64_t()> ahora; ///< para las pruebas; de fábrica, el reloj
    };
    Sesion(const std::filesystem::path& datos, Ganchos g, QObject* parent = nullptr);

    /// {estado, desde_ms, abrio_ms, levanto_ms, vuelve_ms, integrantes: [{id, nombre, banca, bloque,
    /// presente, por, voto}], presentes, votacion: {…, faltan: [nombres], listo, motivo}|null, registro}.
    json estado() const;
    std::string situacion() const { return datos_.value("estado", std::string("sin_abrir")); }
    bool reservada() const { return situacion() == "reservada"; }

    /// Los presentes con banca (marcados a mano o conectados), sin contar a nadie dos veces.
    std::vector<std::string> presentes() const;
    /// ¿Se está llevando la asistencia acá? (si no, el quórum sigue saliendo del padrón)
    bool llevaAsistencia() const { return !datos_["presentes"].empty(); }
    /// Cuántos integrantes tienen banca.
    int bancas() const;

    // Cada acción devuelve "" o por qué no.
    std::string presente(const std::string& id, bool si);
    /// `sinQuorum`: el motivo para abrir igual (sesión en minoría). Vacío: hace falta quórum.
    std::string abrir(const std::string& sinQuorum = {});
    /// `minutos` 0: sin hora de vuelta.
    std::string intermedio(int minutos);
    std::string reservar(const std::string& motivo);
    /// Vuelve a la sesión pública, del cuarto intermedio o de la reservada.
    std::string reanudar();
    std::string levantar();
    /// Empieza de cero (otra sesión). No se puede con una abierta.
    std::string nueva(bool conPendientes = false);

    /// {asunto, punto?, mayoria?, metodo: "nominal"|"mano"|"secreta", sin_quorum?}.
    std::string votacionAbrir(const json& v);
    /// afirmativo | negativo | abstencion | no_participa; "" lo saca. `por`: "mesa" o "celular".
    std::string votar(const std::string& id, const std::string& voto, const std::string& por = "mesa");
    /// A mano alzada o secreta, los totales: {afirmativos, negativos, abstenciones, no_participan}.
    std::string contar(const json& votos);
    /// Cierra y carga el resultado oficial. `desempate`: afirmativo o negativo, si empató.
    std::string proclamar(const std::string& desempate = {});
    /// Deja sin efecto la votación en curso, con su motivo.
    std::string votacionAnular(const std::string& motivo);

    /// Con la sesión reservada, vuelve a cerrar lo que se haya abierto. true si hizo falta.
    bool vigilar();
    /// Cambió algo de afuera (se conectó alguien, el cuerpo): anota el quórum si cambió y avisa.
    void refrescar();
    /// La crónica de la sesión para el acta (markdown): aperturas, quórum, cuartos intermedios…
    std::string anexoActa() const;

    QVariantMap estadoUi() const;
    Q_INVOKABLE bool presenteUi(const QString& id, bool si) { return sinError(presente(id.toStdString(), si)); }
    Q_INVOKABLE bool abrirUi(const QString& sinQuorum = {}) { return sinError(abrir(sinQuorum.toStdString())); }
    Q_INVOKABLE bool intermedioUi(int minutos) { return sinError(intermedio(minutos)); }
    Q_INVOKABLE bool reservarUi(const QString& motivo) { return sinError(reservar(motivo.toStdString())); }
    Q_INVOKABLE bool reanudarUi() { return sinError(reanudar()); }
    Q_INVOKABLE bool levantarUi() { return sinError(levantar()); }
    /// `conPendientes`: en el orden del día quedan solo los puntos que no se trataron.
    Q_INVOKABLE bool nuevaUi(bool conPendientes = false) { return sinError(nueva(conPendientes)); }
    Q_INVOKABLE bool votacionAbrirUi(const QVariantMap& v);
    Q_INVOKABLE bool votarUi(const QString& id, const QString& voto) { return sinError(votar(id.toStdString(), voto.toStdString())); }
    Q_INVOKABLE bool contarUi(const QVariantMap& votos);
    Q_INVOKABLE bool proclamarUi(const QString& desempate = {}) { return sinError(proclamar(desempate.toStdString())); }
    Q_INVOKABLE bool votacionAnularUi(const QString& motivo) { return sinError(votacionAnular(motivo.toStdString())); }

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();

   private:
    std::int64_t ahora() const;
    /// Los integrantes con banca: los que cuentan para el quórum y votan.
    json conBanca() const;
    std::string nombreDe(const std::string& id) const;
    /// La votación en curso con lo calculado: totales, faltan, listo, empate y motivo.
    json votacionResuelta() const;
    void anotar(const std::string& que, const std::string& detalle = {});
    void pasarA(const std::string& estado);
    void cambiado();
    std::filesystem::path archivo_;
    Ganchos g_;
    json datos_;
};

} // namespace ba::app::asamblea
