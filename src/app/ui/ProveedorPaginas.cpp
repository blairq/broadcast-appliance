// src/app/ui/ProveedorPaginas.cpp — ver ProveedorPaginas.hpp
#include "ui/ProveedorPaginas.hpp"

#include <QDateTime>
#include <QFileInfo>
#include <QPainter>

#include <algorithm>

namespace ba::app {

QString ProveedorPaginas::base(const QString& ruta) { return "image://pdf/" + QString::fromLatin1(ruta.toUtf8().toHex()) + "/"; }

QImage ProveedorPaginas::requestImage(const QString& id, QSize* size, const QSize& pedido) {
    const QString ruta = QString::fromUtf8(QByteArray::fromHex(id.section('/', 0, 0).toLatin1()));
    const int pagina = id.section('/', 1, 1).section('?', 0, 0).toInt() - 1;
    const std::lock_guard<std::mutex> g(m_);
    const qint64 cambio = QFileInfo(ruta).lastModified().toMSecsSinceEpoch();
    auto it = std::find_if(abiertos_.begin(), abiertos_.end(), [&](const Abierto& a) { return a.ruta == ruta && a.cambio == cambio; });
    if (it == abiertos_.end()) {
        auto pdf = std::make_unique<QPdfDocument>();
        if (ruta.isEmpty() || pdf->load(ruta) != QPdfDocument::Error::None) return {};
        abiertos_.push_front({ruta, cambio, std::move(pdf)});
        if (abiertos_.size() > 2) abiertos_.pop_back();
    } else {
        abiertos_.splice(abiertos_.begin(), abiertos_, it);
    }
    QPdfDocument& pdf = *abiertos_.front().pdf;
    if (pagina < 0 || pagina >= pdf.pageCount()) return {};
    const QSizeF hoja = pdf.pagePointSize(pagina);
    if (hoja.isEmpty()) return {};
    // Con un solo lado pedido (sourceSize.width), el otro sale de la hoja.
    const QSizeF tope(pedido.width() > 0 ? pedido.width() : 1.0e6, pedido.height() > 0 ? pedido.height() : 1.0e6);
    const QSize t = (pedido.width() > 0 || pedido.height() > 0 ? hoja.scaled(tope, Qt::KeepAspectRatio) : hoja).boundedTo(QSizeF(4096, 4096)).toSize();
    QImage img(t.expandedTo(QSize(1, 1)), QImage::Format_RGB32);
    img.fill(Qt::white); // una hoja sin fondo es blanca
    const QImage hecha = pdf.render(pagina, img.size());
    if (hecha.isNull()) return {};
    QPainter(&img).drawImage(0, 0, hecha);
    if (size != nullptr) *size = img.size();
    return img;
}

} // namespace ba::app
