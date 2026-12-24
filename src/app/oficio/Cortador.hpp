// ============================================================================
// src/app/oficio/Cortador.hpp — separar una parte de una grabación en su propio archivo
//
// El video de cada charla, sacado de la grabación del día: la agenda anota en qué segundo empieza y
// termina cada una (Agenda.hpp) y esto corta con el ffmpeg del programa. Copia sin volver a
// comprimir, así que una hora sale en segundos y con la misma calidad; por eso el corte cae en el
// cuadro clave anterior y se deja un margen a cada lado.
//
// De a uno por vez y en otro proceso. La grabación original no se toca y nada se pisa: se escribe
// con otro nombre y recién al terminar bien queda con el suyo, en la carpeta «Charlas» de al lado.
// Sale en MP4, que abre cualquier teléfono, con el sonido del programa.
//
// La grabación viene partida en archivos (comun/Tramos.hpp): quien pide nombra uno cualquiera y cuenta
// los segundos desde el principio de la grabación; acá se busca en cuáles cae y se unen. Si al terminar se
// pasó a MP4 y el .mkv ya no está, se usa ese.
// El disco (que puede ser uno USB dormido) se toca en un hilo aparte, nunca en el de la interfaz.
// ============================================================================
#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QThreadPool>
#include <QVariantMap>

#include <atomic>
#include <deque>

namespace ba::app::oficio {

/// El título como nombre de archivo: sin lo que un disco no acepta y de un largo razonable.
QString nombreDeArchivo(const QString& titulo);
/// Un cuadro de la grabación, en JPEG y del tamaño que se grabó.
QStringList argumentosDeFoto(const QString& archivo, qint64 seg, const QString& salida, bool lista = false);
/// Lo que se le pide a ffmpeg. `hastaSeg` 0 = hasta el final.
/// `lista`: `archivo` es una lista de tramos («concat» de ffmpeg) y no un video.
QStringList argumentosDeCorte(const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& salida, bool lista = false);
/// Los archivos en que quedó la grabación de `archivo`, en orden: él solo, si no está partida. Vacía si no
/// está o si falta alguno del medio. Lee la carpeta.
QStringList tramosDe(const QString& archivo);

class Cortador : public QObject {
    Q_OBJECT
    /// {id: {estado: «espera» | «cortando» | «listo» | «error», ruta, error, archivo}}
    Q_PROPERTY(QVariantMap trabajos READ trabajos NOTIFY cambio)
    Q_PROPERTY(bool ocupado READ ocupado NOTIFY cambio)
   public:
    static constexpr int kMargenSeg = 3;

    /// `memoria`: el archivo donde anota lo que ya separó (vacío: no lo recuerda).
    explicit Cortador(QString ffmpeg, QObject* parent = nullptr, QString memoria = {});
    ~Cortador() override;

    QVariantMap trabajos() const { return trabajos_; }
    bool ocupado() const { return !cola_.empty(); }

    /// Pone un corte en la cola. "" o el error del pedido; lo que falle después (que no esté el
    /// archivo, por ejemplo) queda en `trabajos`. `id` es de quien llama (el de la charla).
    /// `carpeta`: la que se crea al lado de la grabación; vacía, «Charlas».
    Q_INVOKABLE QString cortar(const QString& id, const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& titulo,
                               const QString& carpeta = {});
    /// Lo que ya se separó de estas partes otro día, si los videos siguen ahí: queda «listo» en
    /// `trabajos`. `partes`: [{id, archivo}] (o `grabaArchivo`). Se llama al mostrar la lista.
    Q_INVOKABLE void recordar(const QVariantList& partes);
    /// La carpeta donde quedó el video de `id`, o "".
    Q_INVOKABLE QString carpetaDe(const QString& id) const;
    /// Saca una foto de la grabación en ese segundo, en la misma cola. Si ya está sacada, queda «listo» sin
    /// hacerla de nuevo: el título tiene que decir de cuándo es.
    Q_INVOKABLE QString foto(const QString& id, const QString& archivo, qint64 seg, const QString& titulo, const QString& carpeta);
    /// Para lo que se está cortando y vacía la cola; lo ya cortado queda.
    Q_INVOKABLE void cancelar();

   signals:
    void cambio();
    void listo(const QString& id, const QString& ruta);

   private:
    struct Pedido;
    QString encolar(Pedido p);
    struct Pedido {
        QString id, archivo, titulo, carpeta, salida;
        qint64 desde = 0, hasta = 0;
        QString entrada;    ///< lo que lee ffmpeg: el archivo, o la lista de tramos
        bool lista = false; ///< `entrada` es una lista, y se borra al terminar
        bool foto = false;
        QStringList prestados; ///< los tramos que hubo que pasar al formato de los otros: se borran al terminar
    };
    void seguir();
    void arrancar();
    void cerrar(const QString& error);
    void terminar(const QString& ruta, const QString& error);
    void anotar(const QString& id, const QString& estado, const QString& ruta = {}, const QString& error = {});

    QString ffmpeg_, memoria_;
    std::deque<Pedido> cola_; ///< el primero es el que se está cortando
    QPointer<QProcess> proceso_;
    QVariantMap trabajos_;
    bool cancelado_ = false; ///< el que se está cortando ya no va
    std::atomic<bool> dejar_{false}; ///< lo mismo, para el hilo del disco
    QThreadPool fondo_;      ///< un hilo: lo del disco, en orden; se espera al irse
};

} // namespace ba::app::oficio
