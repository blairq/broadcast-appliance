// SPDX-License-Identifier: GPL-2.0-or-later
//
// SeguirMicrofono: cuando un micrófono de banca se abre (su nivel pasa el
// umbral durante un rato), propone poner esa banca al aire: «Banca 12 –
// Pérez pidió la palabra · [Armar]». En modo automático la arma sola en el
// preview (nunca corta: el TAKE es del operador, y Bancas no mueve una cámara
// que está al aire). Mira los niveles del bus de eventos (audio/nivel/<fuente>)
// y el micrófono de cada integrante del Cuerpo (microfono.fuente). No toca el
// audio. Config/seguir-microfono.json.
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include "asamblea/Bancas.hpp"
#include "asamblea/MicrofonosReglas.hpp"
#include "ui/CapturaError.hpp"

namespace ba::app::control {
class BusEventos;
}

namespace ba::app::asamblea {

class Cuerpo;

class SeguirMicrofono : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    Q_PROPERTY(QVariantMap estado READ estadoUi NOTIFY cambio)
   public:
    using json = nlohmann::json;
    SeguirMicrofono(const std::filesystem::path& datos, control::BusEventos& bus, Cuerpo& cuerpo, Bancas& bancas,
                    QObject* parent = nullptr);

    /// {activo, modo, umbral_db, sostener_ms, soltar_ms, propuesta?, abiertos[]}.
    json estado() const;
    ~SeguirMicrofono() override;
    /// Cambia lo que venga: activo, modo (proponer|automatico), fuente (niveles|conferencia), umbral_db,
    /// sostener_ms, soltar_ms; corte (armar | directo) y qué más hace al dar la palabra: camara, rotulo.
    /// "" o el error.
    std::string configurar(const json& c);
    /// Arma la banca propuesta (en el preview). "" o el error.
    std::string aceptar();
    void descartar();
    /// Con la central: por qué ahora un micrófono no puede cambiar nada ("" si puede). Mientras frena no
    /// propone ni sigue a nadie, y lo que se abrió mientras tanto no cuenta después.
    void setFreno(std::function<std::string()> f) { freno_ = std::move(f); }
    /// Con la central: el nombre de quien habla, para el oficio que lo escribe a su manera ("" lo saca).
    void setRotular(std::function<void(const std::string& banca)> f) { rotular_ = std::move(f); }
    /// Le da la palabra a la banca que abrió su micrófono, sin tocar los micrófonos. "" o el error.
    std::string seguirA(const std::string& banca);

    QVariantMap estadoUi() const;
    Q_INVOKABLE void configurarUi(const QVariantMap& c);
    Q_INVOKABLE void aceptarUi() { avisarError(QString::fromStdString(aceptar())); }
    Q_INVOKABLE void descartarUi() { descartar(); }

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();

   private:
    void mirar();
    void mirarConferencia();
    /// Lo abierto hasta ahora ya no cuenta: decidió una persona, o no se podía seguir a nadie.
    void desdeAhora();
    void proponer(json p);
    /// Con la función prendida y por niveles, se piden al bus (se publican a pedido).
    void pedirNiveles();
    void guardar() const;
    std::filesystem::path archivo_;
    control::BusEventos& bus_;
    Cuerpo& cuerpo_;
    Bancas& bancas_;
    QTimer reloj_;
    bool activo_ = false;
    std::string modo_ = "proponer";
    std::string fuente_ = "niveles"; ///< niveles (audio/nivel/<fuente>) o conferencia (evento conferencia/microfono)
    std::map<std::string, microfonos::Mic> conferencia_; ///< por banca, según la central
    std::string corte_ = "armar"; ///< la escena de la cámara: armar en el preview o directo
    Bancas::Turno que_;           ///< con la central, qué hace además de dar la palabra
    std::function<std::string()> freno_;
    /// La propuesta, al bus: con el freno puesto (reservada, la placa) no se dice quién abrió el suyo.
    void publicarPropuesta();
    std::function<void(const std::string&)> rotular_;
    std::set<std::string> descartadas_; ///< bancas, hasta que se cierren
    std::int64_t aManoDesde_ = 0;
    bool porMicrofono_ = false; ///< la palabra la dio el seguimiento
    bool siguiendo_ = false;    ///< el cambio de Bancas es de acá
    std::string alAireVisto_;
    int sub_ = 0;
    int interesNiveles_ = 0; ///< el de BusEventos::interesar (0 = no se piden)
    double umbralDb_ = -30;
    int sostenerMs_ = 800;
    int soltarMs_ = 2500;
    struct Mic {
        std::int64_t arribaDesde = 0; ///< cuándo pasó el umbral (0: abajo)
        std::int64_t abajoDesde = 0;
        bool abierto = false;
    };
    std::map<std::string, Mic> mics_; ///< fuente -> estado
    json propuesta_;                  ///< {banca, nombre, fuente, desde_ms} o null
    std::string descartada_;          ///< fuente descartada (hasta que se cierre)
};

} // namespace ba::app::asamblea
