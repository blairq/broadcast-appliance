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
//   - El cuarto intermedio y la sesión reservada tapan lo que sale y lo callan (Ganchos::tapar),
//     y frenan la transcripción y lo que se graba sin la placa (Ganchos::pausar). La reservada,
//     además, frena todo lo que se graba (Ganchos::reservar). `vigilar` lo vuelve a cerrar si
//     alguien lo abre. Lo que pasa en reserva no sale en el acta ni lo lee el asistente.
//   - Un ensayo es una sesión que la página no cuenta y que no se archiva.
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
        /// Frena (true) o deja seguir (false) la transcripción y lo que se graba sin la placa: el cuarto intermedio.
        std::function<void(bool pausar)> pausar;
        /// ¿Hay algo saliendo o guardándose sin tapar? Con `reservada`, tampoco se puede grabar la placa.
        std::function<bool(bool reservada)> algoAbierto;
        std::function<json(const json& resultado)> cargarOficial; ///< Votaciones::cargarOficial
        /// La votación, también en los celulares de los conectados ("" la cierra).
        std::function<void(const std::string& tema)> celulares;
        /// Antes de empezar otra: guardar aparte la sesión que abrió a `abrio` (todavía está entera). No en un ensayo.
        std::function<void(std::int64_t abrio)> archivar;
        /// Empieza otra sesión: se borran las votaciones y lo tratado de esta (ya se archivaron).
        std::function<void(std::int64_t abrio, bool conPendientes)> deCero;
        /// Se levantó (o se reabrió): el orden del día cierra el punto que se trataba, o lo retoma.
        std::function<void(bool levantada)> levantado;
        std::function<std::int64_t()> ahora; ///< para las pruebas; de fábrica, el reloj
    };
    Sesion(const std::filesystem::path& datos, Ganchos g, QObject* parent = nullptr);

    /// {estado, desde_ms, abrio_ms, levanto_ms, vuelve_ms, integrantes: [{id, nombre, banca, bloque,
    /// presente, por, voto}], presentes, votacion: {…, faltan: [nombres], desconectados: [{id, nombre, voto}],
    /// listo, motivo}|null, registro}.
    /// Además: `tapada` (levantada, con la placa todavía puesta), `destapada` (tendría que estar tapado y algo
    /// sale), `ensayo` y `falta_motivo` (reservada, sin escribir por qué).
    json estado() const;
    /// El mismo, sin nada de lo que pasó en reserva: lo que puede leer el asistente.
    json estadoSinReservados() const;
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
    /// `minutos` 0: sin hora de vuelta. Ya en cuarto intermedio, cambia la hora (desde ahora).
    std::string intermedio(int minutos);
    /// Tapa y frena en el acto. El motivo puede venir después (`motivoReserva`): lo primero es cerrar.
    std::string reservar(const std::string& motivo = {});
    std::string motivoReserva(const std::string& motivo);
    /// Vuelve a la sesión pública, del cuarto intermedio o de la reservada.
    std::string reanudar();
    /// En cuarto intermedio o reservada, queda tapada con la placa de cierre hasta `destapar`.
    std::string levantar();
    /// Levantada por error: vuelve a donde estaba.
    std::string reabrir();
    /// Levantada con la placa puesta: la saca.
    std::string destapar();
    /// Antes de abrir: lo que sigue es un ensayo, o deja de serlo.
    std::string ponerEnsayo(bool si);
    bool ensayo() const { return datos_.value("ensayo", false); }
    /// Una nota de Taquigrafía o de Secretaría, con su hora, para el acta: {texto, punto?, orador?}.
    std::string nota(const json& n);
    /// El programa se cerró con la sesión tapada: vuelve a tapar y a frenar.
    void retomar();
    /// Empieza de cero (otra sesión). No se puede con una abierta.
    std::string nueva(bool conPendientes = false);

    /// {asunto, punto?, mayoria?, metodo: "nominal"|"mano"|"secreta", sin_quorum?, votos?}. `votos`: {id: voto},
    /// los de una votación anulada, para corregir sin tomarlos de nuevo (en la nominal).
    std::string votacionAbrir(const json& v);
    /// afirmativo | negativo | abstencion | no_participa; "" lo saca. `por`: "mesa" o "celular".
    std::string votar(const std::string& id, const std::string& voto, const std::string& por = "mesa");
    /// A mano alzada o secreta, los totales: {afirmativos, negativos, abstenciones, no_participan}.
    std::string contar(const json& votos);
    /// Cierra y carga el resultado oficial. `desempate`: afirmativo o negativo, si empató. Si mientras se
    /// votaba se perdió el quórum, no proclama sin el motivo (`sinQuorum`, va al acta).
    std::string proclamar(const std::string& desempate = {}, const std::string& sinQuorum = {});
    /// Alguien votó y se desconectó (se le cortó internet, cayó la central): ¿su voto cuenta (`cuenta`) o queda
    /// ausente? Mientras no se decida, no se proclama. `id` vacío: todos los que están así. Va al acta.
    std::string votoDesconectado(const std::string& id, bool cuenta);
    /// Cuántos había al levantar la sesión (-1 si no está levantada): el quórum del acta.
    int presentesAlLevantar() const { return situacion() == "levantada" ? datos_.value("presentes_al_levantar", -1) : -1; }
    /// Deja sin efecto la votación en curso, con su motivo.
    std::string votacionAnular(const std::string& motivo);

    /// Con la sesión reservada o en cuarto intermedio, vuelve a cerrar lo que se haya abierto. true si hizo falta.
    bool vigilar();
    /// Cambió algo de afuera (se conectó alguien, el cuerpo): anota el quórum si cambió y avisa.
    void refrescar();
    /// La crónica de la sesión para el acta (markdown): aperturas, quórum, cuartos intermedios…
    std::string anexoActa() const;

    QVariantMap estadoUi() const;
    Q_INVOKABLE bool presenteUi(const QString& id, bool si) { return sinError(presente(id.toStdString(), si)); }
    Q_INVOKABLE bool abrirUi(const QString& sinQuorum = {}) { return sinError(abrir(sinQuorum.toStdString())); }
    Q_INVOKABLE bool intermedioUi(int minutos) { return sinError(intermedio(minutos)); }
    Q_INVOKABLE bool reservarUi(const QString& motivo = {}) { return sinError(reservar(motivo.toStdString())); }
    Q_INVOKABLE bool motivoReservaUi(const QString& motivo) { return sinError(motivoReserva(motivo.toStdString())); }
    Q_INVOKABLE bool reabrirUi() { return sinError(reabrir()); }
    Q_INVOKABLE bool destaparUi() { return sinError(destapar()); }
    Q_INVOKABLE bool ponerEnsayoUi(bool si) { return sinError(ponerEnsayo(si)); }
    Q_INVOKABLE bool notaUi(const QVariantMap& n);
    Q_INVOKABLE bool reanudarUi() { return sinError(reanudar()); }
    Q_INVOKABLE bool levantarUi() { return sinError(levantar()); }
    /// `conPendientes`: en el orden del día quedan solo los puntos que no se trataron.
    Q_INVOKABLE bool nuevaUi(bool conPendientes = false) { return sinError(nueva(conPendientes)); }
    Q_INVOKABLE bool votacionAbrirUi(const QVariantMap& v);
    Q_INVOKABLE bool votarUi(const QString& id, const QString& voto) { return sinError(votar(id.toStdString(), voto.toStdString())); }
    Q_INVOKABLE bool contarUi(const QVariantMap& votos);
    Q_INVOKABLE bool proclamarUi(const QString& desempate = {}, const QString& sinQuorum = {}) {
        return sinError(proclamar(desempate.toStdString(), sinQuorum.toStdString()));
    }
    Q_INVOKABLE bool votoDesconectadoUi(const QString& id, bool cuenta) { return sinError(votoDesconectado(id.toStdString(), cuenta)); }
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
    /// El registro sin lo que pasó en reserva (de las votaciones, que hubo) ni renglones de quórum repetidos.
    json registroPublico() const;
    /// La placa de lo que está en curso (cuarto intermedio, reservada o cierre).
    std::string placa() const;
    void anotar(const std::string& que, const std::string& detalle = {});
    /// Quiénes estuvieron en algún momento de la sesión: los presentes del acta.
    void anotarPresentes();
    void pasarA(const std::string& estado);
    void cambiado();
    std::filesystem::path archivo_;
    Ganchos g_;
    json datos_;
    int abiertos_ = 0; ///< revisiones seguidas con algo destapado: más de una, no se pudo cerrar
};

} // namespace ba::app::asamblea
