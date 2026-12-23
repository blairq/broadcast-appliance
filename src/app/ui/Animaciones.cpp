// ============================================================================
// src/app/ui/Animaciones.cpp — ver Animaciones.hpp
// ============================================================================
#include "ui/Animaciones.hpp"

#include <QGuiApplication>
#include <QMetaProperty>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QUrl>
#include <QVariant>

#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace ba::app {

using json = nlohmann::json;

namespace {

/// El .qml donde está escrito `o` («controls/LineaTiempo.qml»); el de su padre si no lo dice.
std::string archivoDe(const QObject* o) {
    for (; o != nullptr; o = o->parent())
        if (const QQmlContext* c = qmlContext(o)) return c->baseUrl().path().toStdString();
    return {};
}

/// ¿Se ve lo que anima? El primer ítem hacia arriba, con su visibilidad efectiva.
bool seVe(const QObject* o) {
    for (; o != nullptr; o = o->parent())
        if (const auto* i = qobject_cast<const QQuickItem*>(o)) return i->isVisible();
    return true;
}

/// Una propiedad de una animación de QML. Su clase es privada de Qt: no hay método tipado al
/// que llamar. Si Qt la renombra, avisa (no devuelve un vacío en silencio).
QVariant deLaAnimacion(const QObject* o, const char* nombre) {
    const int i = o->metaObject()->indexOfProperty(nombre);
    if (i < 0) {
        qWarning("Animaciones: %s ya no tiene «%s»", o->metaObject()->className(), nombre);
        return {};
    }
    return o->metaObject()->property(i).read(o);
}

} // namespace

json animacionesCorriendo() {
    json out = json::array();
    for (QWindow* w : QGuiApplication::topLevelWindows()) {
        auto* qw = qobject_cast<QQuickWindow*>(w);
        if (qw == nullptr || !qw->isVisible()) continue;
        std::map<std::tuple<std::string, std::string, bool, bool>, int> cuenta;
        // Los hijos de QObject y los visuales: el delegado de un Repeater no es hijo de QObject de su fila.
        QSet<const QObject*> vistos;
        std::vector<QObject*> pila{qw, qw->contentItem()};
        while (!pila.empty()) {
            QObject* o = pila.back();
            pila.pop_back();
            if (o == nullptr || vistos.contains(o)) continue;
            vistos.insert(o);
            if (o->inherits("QQuickAbstractAnimation") && deLaAnimacion(o, "running").toBool())
                ++cuenta[{archivoDe(o), o->metaObject()->className(), seVe(o), deLaAnimacion(o, "loops").toInt() < 0}];
            for (QObject* h : o->children())
                if (qobject_cast<QQuickWindow*>(h) == nullptr) pila.push_back(h); // las otras ventanas, aparte
            if (const auto* i = qobject_cast<QQuickItem*>(o))
                for (QQuickItem* h : i->childItems()) pila.push_back(h);
        }
        json corriendo = json::array();
        for (const auto& [k, n] : cuenta)
            corriendo.push_back({{"archivo", std::get<0>(k)}, {"tipo", std::get<1>(k)}, {"se_ve", std::get<2>(k)},
                                 {"infinita", std::get<3>(k)}, {"cuantas", n}});
        const char* estado = qw->visibility() == QWindow::Minimized    ? "minimizada"
                             : qw->visibility() == QWindow::Maximized  ? "maximizada"
                             : qw->visibility() == QWindow::FullScreen ? "pantalla-completa"
                                                                       : "normal";
        out.push_back({{"titulo", qw->title().toStdString()}, {"estado", estado},
                       {"expuesta", qw->isExposed()}, {"corriendo", std::move(corriendo)}});
    }
    return out;
}

} // namespace ba::app
