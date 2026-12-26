// ============================================================================
// src/app/ui/FrameService.hpp — Frames de video para la interfaz (servicio)
//
// Capa de SERVICIOS (ni modelo ni vista): consigue imagenes de las fuentes que
// la interfaz puede mostrar y las entrega como QImage con un numero de serie.
// La vista (VideoItem) solo pide "la ultima imagen de <clave>".
//
// Claves:
//   "program"   programa al aire (vista previa del motor: el motor ya la escala
//               en la GPU)
//   "guest:N"   video del invitado N: la vista chica que B publica para la
//               interfaz (BA.GuestUi.N, 640×360 a 30 cuadros/s; si B es de antes,
//               BA.Guest.N entero); se lee directo del transporte entre procesos
//   "entrada:X" la entrada de video X tal como sale de sus filtros (con el
//               recorte del PTZ digital), mientras alguna vista la use
//               (usar: la tarjeta PTZ suelta, el editor de caras, el muro)
//   "entrada-entera:X" la misma entrada ANTES del recorte del PTZ digital (la
//               toma entera, para manejar el recorte encima), igual
//   "escena:X"  una escena cualquiera, esté o no al aire, mientras alguna vista
//               la use (un monitor o una ventana que la muestra)
//   "mini:X"    una escena chica (320 de ancho, ~5 cuadros por segundo): las
//               cajas de la línea de tiempo que vienen (LineaViewModel, con su
//               presupuesto), mientras alguien la pida con mirarMiniatura
//   "program:<salida>" / "armada:<salida>"  el programa y el preview de una
//               salida (docs/planes/PLAN-SALIDAS.md): los de la por omisión son
//               "program" y "armada" de siempre (las dos claves valen lo mismo);
//               los de las demás se le piden al motor solos mientras alguien los
//               lea (latest) y se sueltan cuando nadie los mira.
//   "publico:<salida>"  lo que se transmite por esa salida (docs/funciones/OCULTAR-ROSTROS.md):
//               con «Ocultar rostros», tapado; si no, su programa
//
// Modelo de threading (F3-11): `poll()` lo llama un timer del hilo de la UI y ahí
// queda solo lo barato: las vistas del motor se toman SIN COPIARLAS (la QImage
// comparte el buffer de GStreamer, motor::Pixeles) y lo de los canales entre
// procesos (invitados, lobby, fila, tótems, el operador) lo copia otro hilo
// (Canales), que despierta cuando el productor publica (SpoutReceiver::
// proximaMirada); poll recoge lo que llegó. `latest` y las claves, en la UI.
// EL MOTOR ES DEL PLANO DE CONTROL (F3-03): las vistas se LEEN desde acá sin el turno
// (BroadcastEngine::latestPreview y renderScenePreview son de cualquier hilo); pedir y
// soltar una vista se le ENCARGA al dueño (`encargar`: la ventanilla del motor).
// `medidas()`: lo que tarda poll en la UI (p50/p99/máx del último minuto).
// ============================================================================

#pragma once

#include <functional>

#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QStringList>
#include <QVariantMap>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "comun/ClavesMiradas.hpp"
#include "comun/UsoPorVistas.hpp"
#include "diag/RitmoCuadros.hpp"
#include "diag/SondasCuadros.hpp"
#include "diag/TrazaCuadros.hpp"
#include "ipc/CanalesRegistro.hpp"
#include "ui/ProveedorCuadros.hpp"

class QQmlPropertyMap;

namespace ba::motor {
struct Cuadro;
}

namespace ba::app {

class ApiMotor;

class FrameService : public ProveedorCuadros {
    Q_OBJECT
    Q_PROPERTY(QStringList keys READ keys NOTIFY keysChanged)
    /// El color de cada salida por la clave de su programa ({"program": …, "program:<id>": …}),
    /// para el marco de su cuadro en el multiview. Vacío con una sola salida (nada que distinguir).
    Q_PROPERTY(QVariantMap colores READ colores NOTIFY keysChanged)
    /// Las claves del programa de cada salida, en su orden ("program" primero): el
    /// multiview con todas de un toque.
    Q_PROPERTY(QStringList programas READ programas NOTIFY keysChanged)
    /// El nombre legible de cada clave ({"program": "Programa", "guest:1": "Ana"…}): cambia
    /// cuando cambian los nombres de los invitados o las salidas. Una clave que no está
    /// (una entrada o una escena sueltas) se muestra tal cual (`rotulos[k] || k`).
    /// Es un QQmlPropertyMap: CADA CLAVE AVISA SOLA. Antes era un QVariantMap que avisaba
    /// entero con cada nombre que cambiaba, y cada binding `rotulos[k]` (una celda por
    /// invitado) convertía el mapa entero a JS: O(N²) con cada foto de la sala.
    Q_PROPERTY(QObject* rotulos READ rotulosQml CONSTANT)
   public:
    /// Lo que se le encarga al dueño del motor (pedir y soltar vistas), sin esperar.
    using Encargar = std::function<void(std::function<void(ApiMotor&)>)>;
    FrameService(ApiMotor& engine, Encargar encargar, int guests, QObject* parent = nullptr);
    ~FrameService() override;
    /// El motor, para lo que publica «desde cualquier hilo» (las vistas, la instantánea, la
    /// foto de las salidas): lo usan otras vistas que solo leen eso (los tiempos).
    ApiMotor& motorEntreHilos() const { return engine_; }

    /// Claves de video disponibles ("program", "guest:1"...).
    QStringList keys() const;
    /// Las cámaras de los tótems de registro, "registro:1".."registro:<n>" (el tope compartido con el gateway).
    static constexpr int kRegistroSlots = ba::ipc::kCanalesRegistro;

    /// Nombre legible de una clave ("Programa", "Invitado 1").
    QString label(const QString& key) const;
    QObject* rotulosQml() const;

    /// Ultima imagen de `key` si es mas nueva que `serial` (y lo actualiza).
    bool latest(const QString& key, QImage& out, std::uint64_t& serial) const { return ultimo(key, out, serial, 0); }
    /// Lo mismo, diciendo cada cuánto quiere cuadros quien lee (VideoItem: una celda chica
    /// de una grilla, 15 por segundo). Un canal entre procesos se lee al ritmo del que más
    /// quiera de los que lo leyeron en el último segundo.
    bool ultimo(const QString& key, QImage& out, std::uint64_t& serial, std::int64_t intervaloUs) const override;
    std::int64_t origenUs(const QString& key) const override;
    /// Una vista de video muestra `clave` (o dejó de mostrarla): VideoItem. LO QUE NADIE MIRA NO
    /// SE LE LEE AL MOTOR: leer una vista es lo que la mantiene andando (motor/Vistas.hpp), y
    /// poll las leía todas aunque la ventana estuviera minimizada o en Configuración. Sin una
    /// vista que la muestre ni alguien que la haya leído hace poco (comun/ClavesMiradas), la
    /// clave queda dormida: el motor desarma su vista y vuelve sola al mirarla.
    void mirar(const QString& clave, bool si) override;
    /// Si `clave` es una vista del motor sin cuadro PORQUE nadie la miraba: leerla (ultimo) la
    /// despierta y el cuadro llega enseguida.
    bool dormida(const QString& clave) const;
    /// Si alguien pidió un cuadro en el último segundo (una vista abierta): sin nadie, el
    /// que llama a poll lo puede espaciar.
    bool mirado() const;

    /// Que escena mirar en la clave "armada" ("" = ninguna). La pone
    /// StudioViewModel cada vez que cambia el bus de preview.
    void setArmada(const QString& escena);
    /// Una vista empieza (o deja) de mostrar la clave `que`: "entrada:<nombre>" (una
    /// entrada con sus filtros), "entrada-entera:<nombre>" (antes del recorte del PTZ
    /// digital) o "escena:<nombre>" (una escena cualquiera, esté o no al aire: los
    /// monitores y las ventanas del catálogo). Se renderiza mientras alguna la use (la
    /// cuenta es por vista y la que se destruye se suelta sola; en QML, Suscripcion).
    Q_INVOKABLE void usar(QObject* vista, bool si, const QString& que = {});
    /// Igual, chica y lenta, en "mini:<nombre>": las miniaturas vivas de la línea de tiempo.
    void mirarMiniatura(const QString& escena, bool mirar);
    /// Cambia la cantidad de invitados.
    void setGuests(int guests);
    /// Nombres de los invitados por slot (indice slot-1) para las etiquetas. Solo toca los
    /// rótulos de los lugares cuyo nombre cambió (y avisa `rotulosCambio`, no `keysChanged`:
    /// las claves no cambian con los nombres).
    void setGuestNames(const QStringList& names);
    /// Cuántos rótulos se reescribieron desde que se creó (el test: un nombre que cambia
    /// toca los de su lugar, no los N).
    std::uint64_t rotulosEscritos() const { return rotulosEscritos_; }
    void setLobbySlots(int n);
    /// Las salidas, la por omisión primera: [{id, nombre, color, porOmision}] (la lista
    /// de StudioViewModel::salidas). Para las claves, las etiquetas y los colores.
    void setSalidas(const QJsonArray& salidas);
    QVariantMap colores() const { return colores_; }
    QStringList programas() const;
    /// Lo que tarda `poll` en el hilo de la UI: {vueltas, ultimo_minuto: {p50_ms, p99_ms,
    /// max_ms}, canales: {leidos, bytes}} (F3-11: p99 < 1 ms).
    QJsonObject medidas() const;
    /// SONDA: el ritmo de lo que llega de cada clave que alguien mira: {clave: RitmoCuadros} (la
    /// fluidez, VideoItem::ritmos). Solo las que tuvieron un cuadro en los últimos 5 s. Vacío
    /// sin BA_SONDAS_CUADROS.
    std::map<QString, std::shared_ptr<ba::diag::RitmoCuadros>> ritmos() const;

   public slots:
    /// Trae frames nuevos (lo llama el timer de la UI, ~30 Hz).
    void poll();
    /// La vuelta del temporizador (StudioViewModel): poll solo si el timbre (Despertador) no lo
    /// llamó hace poco; con video andando, los cuadros los trae el timbre y esto queda para
    /// pedir y soltar vistas (sin el doble de vueltas).
    void pollDelTemporizador();

   signals:
    void keysChanged();
    /// Cambiaron rótulos (los nombres de los invitados) sin que cambien las claves.
    void rotulosCambio();
    // framesUpdated: de ProveedorCuadros.

   private:
    /// Lo común de las vistas y las miniaturas: pedir o soltar un canal del motor.
    void mirarClave(const QString& clave, bool mirar);
    struct Slot {
        QImage image;
        std::uint64_t serial = 0;
        std::uint64_t serieMotor = 0; ///< el último cuadro del motor que se tomó
        std::int64_t origenUs = 0;    ///< la hora de lo que muestra `image` (ProveedorCuadros::origenUs)
        bool dormida = false;         ///< nadie la mira: sin imagen hasta el próximo cuadro (mirar)
        mutable std::int64_t pedidoUs = 0; ///< la última vez que alguien lo leyó (latest)
        /// Cada cuánto lo quiere el que más lo quiere (0: todos los cuadros) y cuándo lo
        /// renovó: el que pide más espaciado no lo pisa hasta que el otro deja de leer 1 s.
        mutable std::int64_t intervaloUs = 0;
        mutable std::int64_t intervaloVistoUs = 0;
        /// SONDA: cada cuánto llega un cuadro nuevo de esta clave a la interfaz (diag/SondasCuadros.hpp).
        BA_SONDA(std::shared_ptr<ba::diag::RitmoCuadros> ritmo = std::make_shared<ba::diag::RitmoCuadros>();)
        /// SONDA: cada cuadro tomado, con su hora de origen y su número en la vista del motor
        /// (diag/TrazaCuadros: «ui:<clave>:tomado»).
        BA_SONDA(std::shared_ptr<ba::diag::TrazaCuadros> traza;)
    };
    /// El hilo que lee los canales entre procesos (en el .cpp).
    class Canales;
    /// El que llama a poll apenas hay un cuadro nuevo (en el .cpp).
    struct Despertador;
    std::shared_ptr<Despertador> despertador_;
    ApiMotor& engine_; ///< solo lo que se lee desde cualquier hilo (las vistas)
    Encargar encargar_;
    int guests_ = 0;
    /// Los canales de una clave, en orden de preferencia (el chico primero).
    static std::vector<std::wstring> channelsOf(const QString& key);
    /// Las claves de los canales entre procesos que se leen (cambian con los invitados y el lobby).
    void rehacerCanales();
    std::vector<QString> canalesPedidos_;
    /// label() de cada clave conocida (ver `rotulos`): se rehace con keysChanged escribiendo
    /// solo las que cambiaron.
    QQmlPropertyMap* rotulos_ = nullptr;
    void rehacerRotulos();
    /// Escribe un rótulo si cambió (así avisa solo esa clave).
    void ponerRotulo(const QString& clave);
    std::uint64_t rotulosEscritos_ = 0;
    std::unique_ptr<Canales> canales_;
    /// Lo que tardó cada poll (µs), el último minuto (anillo de 3600 a 60 Hz).
    std::vector<std::int32_t> pollUs_;
    std::size_t pollPos_ = 0;
    std::uint64_t polls_ = 0;
    std::map<QString, Slot> slots_;
    QStringList names_;
    int lobbySlots_ = 4;
    static constexpr int kBackstageSlots = 8;
    QString armada_;
    /// Las vistas pedidas ("entrada:X", "escena:X", "mini:X"…) y cuántos las miran.
    std::map<QString, int> entradas_;
    /// Qué vista de la interfaz usa cada clave (usar): pide o suelta al cambiar.
    UsoPorVistas vistas_{this, [this](const QString& que) { mirarClave(que, vistas_.activo(que)); }};
    /// "program:<id>" → "program" si `id` es la por omisión (y lo mismo con "armada").
    static QString clavePropia(const QString& key);
    /// Las vistas de salidas que alguien leyó (latest) y cuándo: poll las pide y las suelta.
    mutable std::map<QString, std::int64_t> salidasPedidas_;
    mutable ClavesMiradas miradas_; ///< quién mira cada clave del motor (mirar, ultimo)
    /// Si hay que leerle `key` al motor; si no, la duerme (suelta su imagen: sería vieja).
    bool quiere(const QString& key);
    mutable std::int64_t leidoUs_ = 0; ///< el último latest(), de cualquier clave (mirado)
    QJsonArray salidas_;
    QVariantMap colores_;
    std::uint64_t vueltas_ = 0;
    std::int64_t ultimoPollUs_ = 0;
    std::int64_t ultimoCompasUs_ = 0; ///< el último cuadro de la vista que marca el compás de poll
    QString compas_;                  ///< la que marca si el programa no se mira o se calló
    QTimer juntar_;                   ///< desde el cuadro del compás hasta tomar las demás vistas
    static constexpr int kJuntarMs = 8;
    void tomarTodo(bool hayCompas);
    /// El cuadro nuevo de una vista del motor (no el programa), si alguien la mira y lo hay.
    bool tomarVista(const QString& key);
    /// Toma la primera vista del motor con un cuadro nuevo y dice cuál fue ("" = ninguna).
    QString primeraConCuadro();
    void ponerCuadro(const QString& key, const motor::Cuadro& c);
};

} // namespace ba::app
