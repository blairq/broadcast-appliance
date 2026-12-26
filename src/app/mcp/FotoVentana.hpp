// ============================================================================
// src/app/mcp/FotoVentana.hpp — La foto de una ventana de la interfaz sin frenarla
// ============================================================================
#pragma once
// de una ventana de la interfaz sin frenarla.
//
// grabWindow() arma un cuadro aparte que no se muestra, y en Windows el cuadro siguiente se queda
// esperando la señal de la pantalla hasta un segundo: cada vez que el asistente miraba la ventana,
// la ventana se congelaba ese segundo. Acá la foto sale del cuadro que se dibuja igual
// (grabToImage del contenido, que incluye los carteles y menús de la capa de encima). Si en dos
// segundos no hubo cuadro (la ventana minimizada no dibuja), se usa grabWindow como antes.
//
// Corre en el hilo de la ventana; `listo` se llama ahí, una sola vez.

#include <QImage>
#include <QMetaObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QSharedPointer>
#include <QTimer>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ba::app::mcp {

inline void fotoDeVentana(QQuickWindow* w, std::function<void(QImage)> listo) {
    QPointer<QQuickWindow> pw(w);
    QMetaObject::invokeMethod(w, [pw, listo = std::move(listo)]() mutable {
        if (pw.isNull()) return listo({});
        auto hecho = std::make_shared<bool>(false);
        auto una = std::make_shared<std::function<void(QImage)>>([hecho, listo = std::move(listo)](QImage img) {
            if (*hecho) return;
            *hecho = true;
            listo(std::move(img));
        });
        QQuickItem* raiz = pw->contentItem();
        QSharedPointer<QQuickItemGrabResult> r =
            raiz != nullptr && pw->isVisible() && pw->visibility() != QWindow::Minimized ? raiz->grabToImage() : nullptr;
        if (r.isNull()) return (*una)(pw->grabWindow());
        // Lo que no tiene contenido sale negro: el color de la ventana no es parte de él (la ventana
        // principal pone su fondo como un Rectangle, que sí sale).
        QObject::connect(r.data(), &QQuickItemGrabResult::ready, pw, [r, una]() { (*una)(r->image()); });
        QTimer::singleShot(2000, pw, [pw, una]() {
            if (!pw.isNull()) (*una)(pw->grabWindow());
        });
    }, Qt::QueuedConnection);
}

/// Las fotos de varias ventanas, en el mismo orden; `listo` cuando están todas.
inline void fotosDeVentanas(const std::vector<std::pair<std::string, QQuickWindow*>>& ws,
                            std::function<void(std::vector<std::pair<std::string, QImage>>)> listo) {
    auto out = std::make_shared<std::vector<std::pair<std::string, QImage>>>();
    for (const auto& [t, w] : ws) out->emplace_back(t, QImage());
    auto faltan = std::make_shared<std::size_t>(ws.size());
    auto fin = std::make_shared<std::function<void(std::vector<std::pair<std::string, QImage>>)>>(std::move(listo));
    if (ws.empty()) return (*fin)({});
    for (std::size_t i = 0; i < ws.size(); ++i)
        fotoDeVentana(ws[i].second, [out, faltan, fin, i](QImage img) {
            (*out)[i].second = std::move(img);
            if (--*faltan == 0) (*fin)(std::move(*out));
        });
}

} // namespace ba::app::mcp
