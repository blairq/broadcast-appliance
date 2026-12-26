// ============================================================================
// src/app/ui/ProveedorPaginas.hpp — image://pdf/<documento>/<página>: una página de un PDF
//
// Para mostrar cualquier página en la ventana (la que sigue, la tira de todas) sin tocar la que
// está al aire. `documento` es la ruta en hexadecimal, así viaja en la dirección sin escapar nada:
// la da `imagenes`, en PdfEscena::fuentes. Se pinta en el hilo que carga las imágenes; los documentos abiertos
// son propios (QPdfDocument no se comparte entre hilos) y quedan los últimos dos.
// ============================================================================
#pragma once

#include <QPdfDocument>
#include <QQuickImageProvider>

#include <list>
#include <memory>
#include <mutex>

namespace ba::app {

class ProveedorPaginas : public QQuickImageProvider {
   public:
    ProveedorPaginas() : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& pedido) override;
    /// «image://pdf/<documento>/»: con el número de página atrás es la dirección entera.
    static QString base(const QString& ruta);

   private:
    struct Abierto {
        QString ruta;
        qint64 cambio = 0; ///< el archivo se puede reemplazar por otro con el mismo nombre
        std::unique_ptr<QPdfDocument> pdf;
    };
    std::mutex m_;
    std::list<Abierto> abiertos_; ///< el último usado, primero
};

} // namespace ba::app
