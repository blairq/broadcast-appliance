// SPDX-License-Identifier: GPL-2.0-or-later
//
// MicrofonosSala: los micrófonos de mesa del salón, para quien no sabe de equipos. Es la vista común de
// OurCouncil, OurAssembly, OurSummit y OurMeet (qml/interfaces/trabajo/Microfonos.qml) y de las
// herramientas microfonos_* del asistente. No habla con el equipo ni mueve nada por su cuenta: junta
//
//   ConferenciaDcn    la conexión con la central Bosch DCN (plugin bosch-dcn);
//   Cuerpo            de quién es cada micrófono (dcn_unidad) y su cámara (la toma de la banca);
//   SeguirMicrofono   qué pasa cuando uno se abre;
//   Bancas            la palabra, el nombre en pantalla y la escena.
//
// En el concejo los asientos son las bancas ya cargadas. Donde no hay bancas (la mesa de un panel, un
// directorio), el asiento es el micrófono y la persona sale de la lista del oficio: se la sienta en el
// Cuerpo con `de_microfono`, que no cuenta para el quórum ni sale en la página.
//
// La conexión, y qué cámara enfoca a cada micrófono, quedan guardadas en la computadora
// (Config/microfonos-equipo.json): el salón es el mismo en el evento que viene.
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <set>
#include <string>

#include "asamblea/MicrofonosReglas.hpp"

namespace ba::app::control {
class BusEventos;
}

namespace ba::app::asamblea {

class Bancas;
class ConferenciaDcn;
class CuerpoViewModel;
class SeguirMicrofono;

class MicrofonosSala : public QObject {
    Q_OBJECT
    /// {equipo: ver microfonos::conexion, mesa, bancas (los asientos son bancas), asientos, sueltos,
    /// personas, camaras: [{nombre, posiciones}], hace: {modo, rotulo, camara}, propuesta, abiertos,
    /// freno, prueba, ultimo: {nombre, que}, esperando, siempre: {como, donde}|null, buscando, puertos}.
    Q_PROPERTY(QVariantMap estado READ estadoUi NOTIFY cambio)
    /// Hay un equipo configurado en este proyecto: la pantalla de trabajo muestra quién habla.
    Q_PROPERTY(bool enUso READ enUso NOTIFY cambio)
   public:
    using json = nlohmann::json;
    /// Lo que se sabe del resto del programa. Funciones: se prueba sin motor.
    struct Afuera {
        std::function<std::string()> tipo;           ///< el del oficio («agenda», «acuerdos»…); "" o «expedientes»: bancas
        std::function<json()> vista;                 ///< la del oficio, entera
        std::function<json()> padron;                ///< los anotados del evento: [{nombre}]
        std::function<json()> camaras;               ///< [{nombre, posiciones: [nombre]}]
        std::function<microfonos::Salida()> salida;  ///< cómo está lo que sale
        /// Una acción del oficio (el nombre en pantalla de la agenda, los presentes de la reunión).
        std::function<void(const std::string& accion, const json& datos)> hacer;
    };
    MicrofonosSala(ConferenciaDcn& dcn, SeguirMicrofono& seguir, Bancas& bancas, CuerpoViewModel& cuerpo,
                   control::BusEventos& bus, std::filesystem::path equipo, QObject* parent = nullptr);
    ~MicrofonosSala() override;
    void setAfuera(Afuera a);
    /// Cambió algo de afuera (las personas, las cámaras): se vuelve a mirar enseguida.
    void refrescar() { tarde_.start(); }

    json estado() const { return estado_; }
    /// Recién calculado: el plugin lo pide apenas cambia un asiento.
    json alDia() {
        recalcular();
        return estado_;
    }
    bool enUso() const;

    // Todas devuelven "" o por qué no, para mostrar.
    /// {como: red | cable | ejemplo | siempre, donde?, velocidad?, protocolo?}. Un equipo de verdad se
    /// conecta escuchando; `manejar` lo deja abrir y cerrar. `persona`: ver ConferenciaDcn::conectar.
    std::string conectar(const json& c, bool persona = false);
    std::string desconectar();
    /// ¿El programa puede abrir y cerrar micrófonos?
    std::string manejar(bool si);
    /// De quién es un micrófono: {unidad, banca} o, sin bancas, {unidad, nombre, cargo?}. Sin nadie, lo suelta.
    std::string asignar(const json& a);
    /// El próximo botón que se apriete en el salón es el de {banca} o {nombre, cargo?}; {todas: true}, el de
    /// cada banca sin micrófono, una por una. {} deja de esperar.
    std::string esperar(const json& a);
    /// Ese micrófono es el de quien se está esperando, como si hubiera apretado su botón.
    std::string elegir(int unidad);
    /// El asiento de {banca | nombre | unidad}, o "" si no tiene micrófono.
    std::string lugarDe(const json& a) const;
    std::string camara(const std::string& banca, const std::string& camara, const std::string& posicion);
    /// {modo: mano | avisa | solo, rotulo?, camara?}.
    std::string configurar(const json& c);
    /// Mientras se prueba, un micrófono que se abre se marca y dice qué haría; nada cambia en lo que sale.
    std::string probar(bool si);
    /// Con el equipo de ejemplo, aprieta el botón de ese micrófono.
    std::string apretar(int unidad);
    std::string darPalabra(const std::string& banca);
    void descartar();
    /// Saca la palabra y el nombre a quien los tiene, sin cerrar su micrófono.
    void terminar();

    QVariantMap estadoUi() const;
    Q_INVOKABLE bool conectarUi(const QVariantMap& c);
    Q_INVOKABLE bool desconectarUi() { return sinError(desconectar()); }
    Q_INVOKABLE bool manejarUi(bool si) { return sinError(manejar(si)); }
    Q_INVOKABLE bool asignarUi(const QVariantMap& a);
    Q_INVOKABLE bool esperarUi(const QVariantMap& a);
    Q_INVOKABLE bool elegirUi(int unidad) { return sinError(elegir(unidad)); }
    Q_INVOKABLE bool camaraUi(const QString& banca, const QString& cual, const QString& posicion) {
        return sinError(camara(banca.toStdString(), cual.toStdString(), posicion.toStdString()));
    }
    Q_INVOKABLE bool configurarUi(const QVariantMap& c);
    Q_INVOKABLE bool probarUi(bool si) { return sinError(probar(si)); }
    Q_INVOKABLE bool apretarUi(int unidad) { return sinError(apretar(unidad)); }
    Q_INVOKABLE void terminarUi() { terminar(); }
    Q_INVOKABLE bool darPalabraUi(const QString& banca) { return sinError(darPalabra(banca.toStdString())); }
    Q_INVOKABLE void descartarUi() { descartar(); }
    /// Busca a qué cables puede estar conectado (quedan en estado.puertos).
    Q_INVOKABLE void buscarCablesUi();

   signals:
    void cambio();
    /// Para el operador (ya traducido).
    void notify(const QString& texto, const QString& tipo);

   private:
    bool sinError(const std::string& e);
    std::string tipo() const;
    /// Los asientos son las bancas del cuerpo (y no los micrófonos de una mesa).
    bool conBancas() const;
    bool conectado() const;
    json hace() const;
    std::string freno() const;
    void recalcular();
    void alAbrir(const json& evento, bool pedido);
    /// El asiento con esa unidad, o {}.
    json asiento(int unidad) const;
    void soltarUnidad(int unidad, const std::string& menosId);
    void guardarEquipo();
    void siguienteEspera();

    ConferenciaDcn& dcn_;
    SeguirMicrofono& seguir_;
    Bancas& bancas_;
    CuerpoViewModel& cuerpo_;
    control::BusEventos& bus_;
    std::filesystem::path archivo_;
    Afuera a_;
    json estado_ = json::object();
    json equipo_ = json::object(); ///< lo guardado en la computadora: {conexion, camaras}
    json espera_;                  ///< {banca | nombre, cargo, todas?} o null
    json ultimo_;                  ///< lo último que se probó
    json puertos_ = json::array();
    std::string error_; ///< por qué no se pudo conectar, hasta el próximo intento
    std::set<int> probados_;
    bool prueba_ = false, buscando_ = false, conectando_ = false;
    int subMic_ = 0, subPedido_ = 0;
    QTimer tarde_, vigia_;
};

} // namespace ba::app::asamblea
