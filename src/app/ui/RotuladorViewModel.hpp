// ============================================================================
// src/app/ui/RotuladorViewModel.hpp — los textos de lo que está al aire
//
// El IDE de gráficos es para DISEÑARLOS. Esto es para USARLOS mientras el
// evento corre: la escena que está al aire tiene unas fuentes de gráfico, cada
// una muestra un gráfico, y ese gráfico tiene campos de texto. El rotulador es
// esa lista de campos, escribible, con un botón que lo tira al aire.
//
// Por qué va por escena y no por gráfico: en vivo uno no piensa «el zócalo
// grande», piensa «lo que se está viendo». Si la escena al aire no tiene
// ninguna fuente de gráfico, la tarjeta lo dice en vez de mostrar campos que
// no van a ningún lado.
//
// Los valores se guardan por fuente, no por gráfico: dos zócalos en dos
// esquinas distintas de la misma escena son dos rótulos distintos.
//
// Esta misma lista es la que sale por la web al celular (ver web/Rotulador),
// así que todo lo que sabe hacer está acá y no en el QML.
// ============================================================================
#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

QT_FORWARD_DECLARE_CLASS(QJsonObject)

namespace ba::app {

class ConferenceViewModel;
class VentanillaMotor;
namespace graficos {
class Emisor;
class Vinculos;
} // namespace graficos

class RotuladorViewModel : public QObject {
    Q_OBJECT
    /// La escena que se está viendo. Es de la que se listan las fuentes.
    Q_PROPERTY(QString escena READ escena NOTIFY cambio)
    /// Las fuentes de gráfico de esa escena, con sus campos y valores.
    Q_PROPERTY(QVariantList fuentes READ fuentes NOTIFY cambio)
    /// Los gráficos guardados, para poder elegir cuál va en cada fuente.
    Q_PROPERTY(QStringList graficos READ graficos NOTIFY cambio)
    /// Los rótulos que se escriben solos (ver graficos/Vinculos.hpp). Se
    /// muestran acá para que el operador VEA qué es automático: un texto que
    /// cambia solo y no se sabe por qué es peor que uno que no cambia.
    Q_PROPERTY(QVariantList vinculos READ vinculos NOTIFY cambio)

   public:
    /// `ventanilla`: de su foto salen las escenas y la que está al aire (el motor es del
    /// plano de control, F3-03).
    RotuladorViewModel(VentanillaMotor& ventanilla, graficos::Emisor& emisor, ConferenceViewModel* sala,
                       QObject* parent = nullptr);
    ~RotuladorViewModel() override;

    QString escena() const;
    QVariantList fuentes() const;
    QStringList graficos() const;
    QVariantList vinculos() const;
    void setVinculos(graficos::Vinculos* v);

    /// Vuelve a mirar qué hay en la escena. Se llama sola cuando cambia la
    /// escena al aire.
    Q_INVOKABLE void refrescar();
    /// Qué gráfico muestra esa fuente.
    Q_INVOKABLE void setGrafico(qulonglong fuente, const QString& grafico);
    /// Cambia un campo. No sale al aire hasta que se dispara: en vivo, que un
    /// texto cambie mientras se escribe letra por letra sería un desastre.
    Q_INVOKABLE void setValor(qulonglong fuente, const QString& clave, const QString& valor);
    /// Lo mismo, y queda guardado con la fuente: al volver a abrir el programa sigue así. Para lo que se
    /// elige (dónde va, qué muestra, el tema), no para el nombre de quien habla.
    Q_INVOKABLE void fijarValor(qulonglong fuente, const QString& clave, const QString& valor);
    /// Lo que un oficio le pone a esa fuente: si otro la saca al aire sin decir esos campos, van estos
    /// (Emisor::delOficio). Con `grafico` vacío, ya no la llena.
    void delOficio(qulonglong fuente, const QString& grafico, const QVariantMap& valores);
    /// Lo tira al aire con los valores actuales. Devuelve "" si salió bien.
    Q_INVOKABLE QString disparar(qulonglong fuente, bool repetir = false);
    Q_INVOKABLE QString ocultar(qulonglong fuente);

    /// Pide el enlace y el QR para rotular desde el celular. Contesta por
    /// `qrListo`. `conClave` mete la clave en el propio QR: comodo si el QR se
    /// lo pasa el operador a alguien, malo si va a quedar pegado en una pared.
    Q_INVOKABLE void pedirQr(const QString& target, bool conClave);

    Q_INVOKABLE void activarVinculo(const QString& id, bool activo);
    Q_INVOKABLE void quitarVinculo(const QString& id);
    /// Lo saca al aire a mano, haya cambiado o no.
    Q_INVOKABLE QString dispararVinculo(const QString& id);

   signals:
    void cambio();
    /// `modulos` son las filas del QR en unos y ceros; `mensaje` explica por
    /// que no hay enlace, si no lo hay.
    void qrListo(const QString& url, const QStringList& modulos, const QString& mensaje,
                 const QString& clave);
    void notify(const QString& texto, const QString& tipo);

   public:
    /// Los encargos de los celulares (rotulos-encargo): los trae tomarEncargos cuando la
    /// sala avisa (evento «rotulos») o al volver.
    void aplicarEncargos(const nlohmann::json& encargos);

   private:
    /// Publica lo que hay en B, si cambió.
    void sincronizar();
    /// Se lleva lo que encargaron desde los celulares (B avisa que hay).
    void tomarEncargos();
    /// Ejecuta un encargo que vino del celular.
    void atender(const QJsonObject& encargo);

    struct Impl;
    std::unique_ptr<Impl> d_;
};

} // namespace ba::app
