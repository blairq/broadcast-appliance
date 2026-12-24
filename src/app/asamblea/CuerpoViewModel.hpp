// SPDX-License-Identifier: GPL-2.0-or-later
//
// La interfaz del Cuerpo (asamblea/Cuerpo): la tabla de integrantes con su
// banca, cargo, bloque, cámara/preset y micrófono; importar planilla; validar.
#pragma once

#include "asamblea/Cuerpo.hpp"

#include <QImage>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include "ui/CapturaError.hpp"

namespace ba::app::asamblea {

class CuerpoViewModel : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    Q_PROPERTY(QString nombre READ nombre NOTIFY cambio)
    Q_PROPERTY(QVariantList integrantes READ integrantes NOTIFY cambio)
    /// Los integrantes son los inventados de la plantilla: hay que cargar los de verdad.
    Q_PROPERTY(bool ejemplo READ ejemplo NOTIFY cambio)
    /// {filas, columnas, forma?, bancas: [{banca, fila, columna, integrante?}], sin_lugar}.
    Q_PROPERTY(QVariantMap recinto READ recinto NOTIFY cambio)
    /// Cuántas fotos faltan sacar de la tanda de capturarFaltantes (0 = ninguna en curso).
    Q_PROPERTY(int fotosPendientes READ fotosPendientes NOTIFY fotosPendientesCambio)
   public:
    CuerpoViewModel(std::filesystem::path datos, QObject* parent = nullptr);
    Cuerpo& cuerpo() { return *c_; }

    QString nombre() const;
    QVariantList integrantes() const;
    Q_INVOKABLE void setNombre(const QString& n);
    /// Crea o cambia (con `id`). El error va por la señal del modelo.
    Q_INVOKABLE void guardar(const QVariantMap& campos);
    /// La toma de una banca (cámara y posición; `camara` vacía la saca). El error va por la señal del modelo.
    Q_INVOKABLE void setToma(const QString& banca, const QString& camara, const QString& posicion);
    Q_INVOKABLE bool borrar(const QString& id);
    bool ejemplo() const { return c_->deEjemplo(); }
    /// Saca a todos, para empezar con los propios.
    Q_INVOKABLE void vaciar() { c_->vaciar(); }
    Q_INVOKABLE bool validar(const QString& id);
    /// Importa una planilla CSV. Texto con lo que pasó.
    Q_INVOKABLE QString importar(const QString& archivo, bool reemplazar);
    /// Escribe la planilla de ejemplo en Exportado/ y devuelve la ruta.
    Q_INVOKABLE QString plantilla();
    Q_INVOKABLE QVariantMap buscar(const QString& clave) const;
    QVariantMap recinto() const;
    /// Ver Cuerpo::setRecinto. "" o el error.
    Q_INVOKABLE QString editarRecinto(const QVariantMap& cambios);

    // --- La foto de cada integrante (la cara de su botón en la botonera) -----------
    /// Sube una imagen (archivo o file:// URL): se recorta en cuadrado y se guarda en
    /// Fotos/cuerpo/<id>.jpg. "" o el error.
    Q_INVOKABLE QString subirFoto(const QString& id, const QString& archivo);
    /// La captura con su cámara: lleva la PTZ al preset de la banca (si no está al
    /// aire), espera a que llegue y toma lo que se ve. El resultado llega por `fotoLista`.
    Q_INVOKABLE void capturarFoto(const QString& id);
    Q_INVOKABLE bool borrarFoto(const QString& id);
    /// Saca, una por una, las fotos que faltan de los que tienen cámara en su banca
    /// (como capturarFoto: al aire no se mueve la cámara). Devuelve cuántas van a ser;
    /// cada una avisa por `fotoLista`. `cancelarFaltantes` deja de seguir.
    Q_INVOKABLE int capturarFaltantes();
    Q_INVOKABLE void cancelarFaltantes();
    int fotosPendientes() const { return static_cast<int>(faltan_.size()) + (capturando_.isEmpty() ? 0 : 1); }
    /// La ruta del archivo de la foto ("" si no tiene).
    QString rutaFoto(const QString& idOBanca) const;
    /// Lo que necesita para capturar: llevar la cámara (devuelve "" o el error) y
    /// tomar el cuadro de una entrada. `capturar` no hace esperar a la interfaz:
    /// llama a `listo` (en el hilo de la interfaz) cuando tiene el cuadro.
    struct Ganchos {
        std::function<QString(const QString& banca)> apuntar;
        std::function<void(const QString& camara, std::function<void(QImage)> listo)> capturar;
    };
    void setGanchos(Ganchos g) { g_ = std::move(g); }

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    void fotoLista(const QString& id, bool ok, const QString& texto);
    void fotosPendientesCambio();

   private:
    std::filesystem::path datos_;
    std::unique_ptr<Cuerpo> c_;
    Ganchos g_;
    QStringList faltan_;   // la tanda de capturarFaltantes
    QString capturando_;   // la de la tanda que se está sacando
    void siguienteFaltante();
    QString guardarFoto(const QString& id, const QImage& img);
};

} // namespace ba::app::asamblea
