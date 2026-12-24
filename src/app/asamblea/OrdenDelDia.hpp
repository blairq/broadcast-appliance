// SPDX-License-Identifier: GPL-2.0-or-later
//
// OrdenDelDia: los puntos de la sesión y el uso de la palabra.
//
// Cada punto {n, expediente, titulo, autor, comision, mayoria, resumen, estado,
// inicio_ms, fin_ms, resultado} con estado pendiente | en_tratamiento | tratado
// | votado | comision | retirado. Se carga de texto (una línea por punto:
// «3. Expte. 123/24 – Título») o de CSV
// («3;123/24;Título;autor;comisión;mayoría;resumen»). Poner uno «en tratamiento»
// cierra el anterior (votado si tiene resultado; si no, solo tratado),
// lo publica en el bus (sesion/punto), lo deja para el zócalo ({punto}) y
// queda en los capítulos de la grabación y en el acta.
//
// El uso de la palabra se suma solo: cada vez que cambia el orador presencial
// al aire (bus oradores/al_aire), se cierra el tramo del anterior; los
// remotos se suman con el tiempo que lleva la sala (usedMs). Va al acta por
// orador y por punto. Config/orden-del-dia.json (la sesión en curso).
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"

namespace ba::app::control {
class BusEventos;
}

namespace ba::app::asamblea {

/// Cuando la lista de temas cambia, qué número tiene ahora el que era el `n` (lo que está atado al
/// punto por su número, como sus documentos, lo sigue). `antes` y `ahora`: [{n, titulo, expediente}].
/// Es el mismo tema si tiene el mismo expediente, o el mismo título sin otro expediente. Los demás, afuera.
std::map<int, int> adondeFueron(const nlohmann::json& antes, const nlohmann::json& ahora);

class OrdenDelDia : public QObject {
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
    Q_PROPERTY(QVariantList puntos READ puntosUi NOTIFY cambio)
    Q_PROPERTY(QVariantMap actual READ actualUi NOTIFY cambio)
   public:
    using json = nlohmann::json;
    OrdenDelDia(const std::filesystem::path& datos, control::BusEventos& bus, QObject* parent = nullptr);
    ~OrdenDelDia() override;

    /// Carga los puntos de `texto` (reemplaza los que había). Devuelve cuántos o el error.
    /// En reserva, un tema nuevo entra oculto y los textos nuevos de uno que se veía no salen hasta `revelar`.
    /// Los temas agregados en reserva (ocultos) que no vienen en la lista siguen.
    std::string cargar(const std::string& texto, int* cuantos);
    /// Lo que `cargar` entendería de `texto`, sin cargarlo: los puntos, o el error (un número repetido, nada).
    static json entender(const std::string& texto, std::string* error);
    json puntos() const { return puntos_; }
    /// Los puntos como los puede ver el público. De lo tratado en sesión reservada no sale nada: durante la
    /// sesión figura pendiente (o «sin_decir», si se lo vio empezar en público); ya `terminada`, «sin_decir» (ni «quedó sin tratar», que sería falso). Lo que
    /// se votó en público sale siempre. Un tema agregado en reserva ni figura, hasta que se lo diga (`revelar`).
    json publicos(bool terminada) const;
    /// La sesión pasa a ser reservada, o vuelve a ser pública. Marca los puntos que se tratan en reserva.
    /// El que empezó en reserva queda reservado también después: para seguirlo a la vista de todos,
    /// `punto(n, "en_tratamiento")` con la sesión ya pública.
    void reservar(bool reservada);
    /// Se levantó la sesión: el punto que se trataba deja de tratarse. Con `false` (se reabrió), vuelve.
    void levantar(bool levantada);
    /// La Secretaría dice en público cómo quedó un punto tratado en reserva. "" o el error.
    std::string revelar(int n);
    /// Los puntos para el asistente: todos, y de lo reservado solo que lo es (ni el tema agregado ni el resultado).
    json sinReservados() const;
    /// Los puntos como si no se hubiera tratado ninguno: lo que ve la página durante un ensayo.
    json sinTratar() const;
    /// El punto en tratamiento ({} si ninguno).
    json actual() const;
    /// Lo mismo para lo que sale (la página, los rótulos): {} si se trata, o se trató, en reserva.
    json actualPublico() const;
    /// Cambia el estado (y el resultado). "" o el error.
    std::string punto(int n, const std::string& estado, const std::string& resultado);
    /// El próximo pendiente pasa a «en tratamiento» (el actual queda votado si tiene resultado; si no, tratado).
    std::string siguiente();
    /// Cambia los datos del punto `n`: {titulo, expediente, autor, comision, mayoria, resumen}, los que
    /// vengan. Con `reservado`: true, la página calla cómo quedó. Con `n` 0 agrega uno al final (un asunto que entra sobre tablas). "" o el error.
    std::string editar(int n, const json& datos);
    /// El resultado de cada punto según las votaciones oficiales ({n: texto}). Al que ya no está
    /// (se anuló la votación) se le saca.
    /// `enReserva`: los de las votaciones reservadas; la mesa los ve, afuera no salen hasta `revelar`.
    void resultados(const std::map<int, std::string>& porPunto, const std::map<int, std::string>& enReserva = {});
    /// Lo que se habló: [{nombre, banca?, segundos, por_punto: {n: segundos}}] (presenciales + `remotos`).
    json tiemposPalabra(const json& remotos) const;
    /// Capítulos para la grabación desde `recInicioMs`: [{seg, marca, titulo}].
    json capitulos(std::int64_t recInicioMs) const;
    /// Los mismos capítulos como texto para pegar en YouTube («mm:ss Punto n: título» por
    /// línea). Sin grabación (`recInicioMs` <= 0) no hay capítulos: "".
    std::string capitulosTexto(std::int64_t recInicioMs) const;
    /// El anexo del acta (markdown): orden del día y uso de la palabra.
    std::string anexoActa(const json& remotos) const;
    /// Empieza una sesión nueva (borra puntos y tiempos).
    void limpiar();
    /// Los mismos puntos, como recién cargados: después de un ensayo.
    void volverAlComienzo();
    /// Para la sesión que sigue: solo lo que quedó sin tratar, numerado de nuevo.
    void dejarSinTratar();

    QVariantList puntosUi() const;
    QVariantMap actualUi() const;
    Q_INVOKABLE bool cargarUi(const QString& texto);
    /// Para mostrar antes de cargar: {puntos, error}.
    Q_INVOKABLE QVariantMap entenderUi(const QString& texto) const;
    Q_INVOKABLE QString puntoUi(int n, const QString& estado, const QString& resultado = {});
    Q_INVOKABLE bool editarUi(int n, const QVariantMap& datos);
    Q_INVOKABLE bool revelarUi(int n) { return sinError(revelar(n)); }
    Q_INVOKABLE void siguienteUi() { avisarError(QString::fromStdString(siguiente())); }
    Q_INVOKABLE void limpiarUi() { limpiar(); }

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();

   private:
    void guardar() const;
    /// Cambia un dato del punto. En reserva, de uno que se ve, guarda el texto público en `publico_antes`.
    void cambiarDato(json& p, const std::string& k, const json& v) const;
    /// El punto como se lo conoce afuera: con los textos de antes de lo editado en reserva.
    static json vistaPublica(json p);
    void publicar();
    void cerrarTramo(std::int64_t ahora);
    /// El punto deja de tratarse: se anota hasta cuándo. Uno puede tratarse en dos ratos (`veces`).
    static void dejar(json& p, std::int64_t ahora);
    std::filesystem::path archivo_;
    control::BusEventos& bus_;
    json puntos_ = json::array();
    json tramos_ = json::array();  ///< [{nombre, banca, desde_ms, hasta_ms, punto}]
    json enCurso_;                 ///< el tramo abierto (orador presencial al aire)
    bool reserva_ = false;         ///< la sesión es reservada ahora
    int sub_ = 0;
};

} // namespace ba::app::asamblea
