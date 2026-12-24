// ============================================================================
// src/app/arranque/CartelDeCarga.hpp — la pantalla de carga: lo primero que se ve
//
// La usa solo GuiMode.cpp. Se mira sin abrir la app con BA_CARTEL_PNG (ver paintEvent).
// ============================================================================
#pragma once

#include "diag/Registro.hpp"
#include "i18n/I18nTexto.hpp"
#include "programa/Programa.hpp"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QRasterWindow>
#include <QScreen>
#include <QUrl>

#include <algorithm>

#ifndef BA_APP_VERSION
#define BA_APP_VERSION ""
#endif

namespace ba::app {

// --- El cartel de carga -----------------------------------------------------------
// Lo primero que se ve, a las décimas de segundo de abrir la app: antes del
// motor, del modelo y del QML (que juntos son varios segundos). Por eso es una
// ventana pintada a mano con QPainter y no QML: no espera a nada. Mientras el
// motor arranca (en el hilo de control) este hilo está libre y el cartel se
// dibuja con su bucle; el modelo y el QML se arman en este hilo, así que ahí el
// cartel se repinta cuando una etapa avisa (ArranqueAviso.hpp). Se va cuando la
// ventana principal dibujó.
//
// Cada versión tiene el suyo: si trae el inicio de su oficio (qml/interfaces/inicio/<Oficio>),
// el cartel lleva su imagen (carga.jpg), sus letras y los colores de su primer tema, que
// src/app/CMakeLists.txt saca de <Oficio>.qml y deja en :/qml/interfaces/inicio/carga.json. Si
// no, es el del programa.
class CartelDeCarga : public QRasterWindow {
    const QString repo_ = QStringLiteral("github.com/") + ba::programa::repositorio();
    static constexpr int kMargen = 36;
    /// El modelo y el QML se arman en este hilo: mientras el cartel es la única ventana, sus
    /// clics se atienden (el enlace); con la principal ya creándose, no (que no se meta en la carga).
    static QEventLoop::ProcessEventsFlags sinUsuarioSiHayOtras() {
        return QGuiApplication::topLevelWindows().size() <= 1 ? QEventLoop::AllEvents : QEventLoop::ExcludeUserInputEvents;
    }

   public:
    CartelDeCarga() {
        setFlags(Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        setTitle(QString::fromUtf8(ba::programa::nombre()));
        leerOficio();
        resize(foto_.isNull() ? QSize(560, 330) : QSize(720, 420));
        if (QScreen* pantalla = QGuiApplication::primaryScreen())
            setPosition(pantalla->availableGeometry().center() - QPoint(width() / 2, height() / 2));
        logo_ = QImage(":/icons/broadcast-appliance-256.png");
    }

   private:
    /// La cara del oficio. Sin ella (la completa, la mínima, una interfaz propia) queda la del programa.
    void leerOficio() {
        const QString base = QStringLiteral(":/qml/interfaces/inicio/");
        QFile f(base + QStringLiteral("carga.json"));
        if (!f.open(QIODevice::ReadOnly)) return;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        const QString oficio = o.value("oficio").toString();
        foto_ = QImage(base + oficio + QStringLiteral("/carga.jpg"));
        if (foto_.isNull()) return;
        // El lema es un texto de la interfaz (su contexto es el .qml): sale en el idioma del operador.
        lema_ = QCoreApplication::translate(oficio.toUtf8().constData(), o.value("lema").toString().toUtf8().constData());
        fondo_ = QColor(o.value("fondo").toString());
        tinta_ = QColor(o.value("tinta").toString());
        acento_ = QColor(o.value("acento").toString());
        const auto letra = [&base](const QString& archivo) {
            const int id = QFontDatabase::addApplicationFont(base + archivo + QStringLiteral(".ttf"));
            return id < 0 ? QString() : QFontDatabase::applicationFontFamilies(id).value(0);
        };
        letraTitulo_ = letra(o.value("letra").toString());
        letraTexto_ = letra(o.value("texto").toString() + QStringLiteral("-Regular"));
        // Y la de toda la ventana: un Text sin familia usa la de la aplicación.
        if (!letraTexto_.isEmpty()) QGuiApplication::setFont(QFont(letraTexto_));
    }

   public:

    /// `pintarYa`: el aviso vino de este mismo hilo, ocupado armando algo (el modelo, el
    /// QML): se pinta ya, sin esperar al bucle. Si vino del motor (otro hilo), el bucle de
    /// este está libre y lo pinta solo.
    void ponerEstado(const QString& que, const QString& detalle, double parte, bool pintarYa) {
        estado_ = que;
        detalle_ = detalle;
        parte_ = parte;
        update();
        if (pintarYa) QCoreApplication::processEvents(sinUsuarioSiHayOtras());
    }

    /// Lo muestra y espera (como mucho 300 ms) a que esté de verdad en pantalla.
    void mostrar() {
        show();
        QElapsedTimer t;
        t.start();
        while (!pintado_ && t.elapsed() < 300) QCoreApplication::processEvents(sinUsuarioSiHayOtras(), 20);
    }

   protected:
    void mouseMoveEvent(QMouseEvent* e) override {
        const bool sobre = enlace_.contains(e->position().toPoint());
        if (sobre != sobreEnlace_) {
            sobreEnlace_ = sobre;
            setCursor(sobre ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        }
    }
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && enlace_.contains(e->position().toPoint()))
            QDesktopServices::openUrl(QUrl(QStringLiteral("https://") + repo_));
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        pintar(p);
        if (!pintado_) {
            pintado_ = true;
            ba::diag::registro().info(ba::i18n::traducir("arranque", "arranque: el cartel de carga ya se ve"));
        }
        // Para mirarlo sin captura de pantalla (pruebas): BA_CARTEL_PNG=archivo.png.
        if (const QByteArray png = qgetenv("BA_CARTEL_PNG"); !png.isEmpty()) {
            QImage im(size() * devicePixelRatio(), QImage::Format_ARGB32);
            im.setDevicePixelRatio(devicePixelRatio());
            QPainter pi(&im);
            pintar(pi);
            pi.end();
            im.save(QString::fromUtf8(png));
        }
    }

    void pintar(QPainter& p) {
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (foto_.isNull())
            pintarPrograma(p);
        else
            pintarOficio(p);
    }

    static double avance(int pasos) { return std::min(1.0, 0.08 + 0.92 * (1.0 - 1.0 / (1.0 + pasos * 0.12))); }

    /// La imagen del oficio a la derecha; a la izquierda, sobre su color, el nombre, el lema y la carga.
    void pintarOficio(QPainter& p) {
        const int ancho = width() - 320, m = kMargen, util = ancho - m * 2;
        p.fillRect(QRect(0, 0, width(), height()), fondo_);
        p.drawImage(QRect(ancho, 0, 320, height()), foto_);
        const auto tinta = [this](double alfa) {
            QColor c = tinta_;
            c.setAlphaF(static_cast<float>(alfa));
            return c;
        };
        QFont f = p.font();
        if (!letraTexto_.isEmpty()) f.setFamily(letraTexto_);
        QFont titulo = f;
        if (!letraTitulo_.isEmpty()) titulo.setFamily(letraTitulo_);
        titulo.setWeight(QFont::Bold);
        titulo.setPixelSize(46);
        // El nombre entero, en cualquier letra.
        while (titulo.pixelSize() > 24 && QFontMetrics(titulo).horizontalAdvance(title()) > util)
            titulo.setPixelSize(titulo.pixelSize() - 2);
        p.setFont(titulo);
        p.setPen(tinta(1));
        p.drawText(QRect(m, 44, util, 62), Qt::AlignLeft | Qt::AlignVCenter, title());
        p.fillRect(QRect(m, 112, 44, 4), acento_);
        f.setPixelSize(17);
        p.setFont(f);
        p.setPen(tinta(0.92));
        p.drawText(QRect(m, 132, util, 76), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, lema_);

        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(tinta(1));
        p.drawText(QRect(m, 236, util, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(
                       estado_.isEmpty() ? QCoreApplication::translate("arranque", "Cargando…") : estado_, Qt::ElideRight, util));
        p.setPen(Qt::NoPen);
        p.setBrush(tinta(0.22));
        p.drawRoundedRect(QRect(m, 264, util, 6), 3, 3);
        p.setBrush(acento_);
        p.drawRoundedRect(QRect(m, 264, static_cast<int>(util * avance(pasos_)), 6), 3, 3);
        f.setPixelSize(12);
        p.setFont(f);
        if (!detalle_.isEmpty()) {
            p.setPen(tinta(0.8));
            p.drawText(QRect(m, 276, util, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(detalle_, Qt::ElideMiddle, util));
        }
        if (parte_ >= 0) {
            p.fillRect(QRect(m, 298, util, 2), tinta(0.22));
            p.fillRect(QRect(m, 298, static_cast<int>(util * std::min(1.0, parte_)), 2), tinta(0.8));
        }

        p.setPen(tinta(0.8));
        const QString autor = QCoreApplication::translate("arranque", "Hecho por %1").arg("Jorge Ortega");
        const QString version = QStringLiteral(BA_APP_VERSION);
        p.drawText(QRect(m, 330, util, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   version.isEmpty() ? autor : version + QStringLiteral(" · ") + autor);
        f.setUnderline(sobreEnlace_);
        p.setFont(f);
        p.setPen(tinta(1));
        enlace_ = QRect(m, 350, std::min(util, p.fontMetrics().horizontalAdvance(repo_)), 18);
        p.drawText(QRect(m, 350, util, 18), Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(repo_, Qt::ElideMiddle, util));
        f.setUnderline(false);
        f.setPixelSize(11);
        p.setFont(f);
        p.setPen(tinta(0.8));
        p.drawText(QRect(m, 370, ancho - m - 8, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(
                       QCoreApplication::translate("arranque", "Software libre (GPL-3.0) · GStreamer, Qt y ONNX Runtime"), Qt::ElideRight, ancho - m - 8));
    }

    void pintarPrograma(QPainter& p) {
        const QColor fondo("#0a0a0c"), borde("#26262c"), texto("#f4f4f6"), tenue("#a2a2aa"),
            apagado("#6c6c74"), acento("#ff6a2b");
        p.fillRect(QRect(0, 0, width(), height()), fondo);
        p.setPen(QPen(borde, 1));
        p.drawRect(QRect(0, 0, width() - 1, height() - 1));
        // Una franja del color de la marca arriba, como la píldora de AIRE.
        p.fillRect(QRect(0, 0, width(), 3), acento);

        const int m = kMargen;
        if (!logo_.isNull()) p.drawImage(QRect(m, 44, 88, 88), logo_);
        QFont f = p.font();
        f.setPixelSize(30);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(texto);
        p.drawText(QRect(m + 108, 52, width() - m * 2 - 108, 40), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromUtf8(ba::programa::nombre()));
        f.setPixelSize(14);
        f.setWeight(QFont::Normal);
        p.setFont(f);
        p.setPen(tenue);
        const QString lema = QCoreApplication::translate("arranque", "estudio de transmisión todo en uno");
        const QString version =
            QString(BA_APP_VERSION).isEmpty()
                ? lema
                : QCoreApplication::translate("arranque", "Versión %1 · %2").arg(QString(BA_APP_VERSION), lema);
        p.drawText(QRect(m + 108, 92, width() - m * 2 - 108, 22), Qt::AlignLeft | Qt::AlignVCenter, version);

        // Lo que está haciendo, con una barra que avanza con cada etapa.
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(texto);
        p.drawText(QRect(m, 168, width() - m * 2, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   estado_.isEmpty() ? QCoreApplication::translate("arranque", "Cargando…") : estado_);
        const QRect barra(m, 196, width() - m * 2, 4);
        p.setPen(Qt::NoPen);
        p.setBrush(borde);
        p.drawRoundedRect(barra, 2, 2);
        p.setBrush(acento);
        p.drawRoundedRect(QRect(barra.x(), barra.y(), static_cast<int>(barra.width() * avance(pasos_)), barra.height()), 2, 2);
        // Una etapa larga que se puede contar (los plugins de video: «37 de 312»):
        // qué está haciendo, en chico, y cuánto lleva en una barra fina propia.
        if (!detalle_.isEmpty()) {
            f.setPixelSize(12);
            p.setFont(f);
            p.setPen(tenue);
            p.drawText(QRect(m, 206, width() - m * 2, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(detalle_, Qt::ElideMiddle, width() - m * 2));
        }
        if (parte_ >= 0) {
            const QRect fina(m, 228, width() - m * 2, 2);
            p.setPen(Qt::NoPen);
            p.setBrush(borde);
            p.drawRect(fina);
            p.setBrush(tenue);
            p.drawRect(QRect(fina.x(), fina.y(), static_cast<int>(fina.width() * std::min(1.0, parte_)), fina.height()));
        }

        // Quién lo hizo.
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(tenue);
        p.drawText(QRect(m, 244, width() - m * 2, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   QCoreApplication::translate("arranque", "Hecho por %1").arg("Jorge Ortega"));
        p.setPen(acento);
        QFont fe = p.font();
        fe.setUnderline(sobreEnlace_); // es un enlace: subrayado con el mouse encima
        p.setFont(fe);
        p.drawText(QRect(m, 264, width() - m * 2, 18), Qt::AlignLeft | Qt::AlignVCenter, repo_);
        enlace_ = QRect(m, 264, p.fontMetrics().horizontalAdvance(repo_), 18);
        fe.setUnderline(false);
        p.setFont(fe);
        p.setPen(apagado);
        p.drawText(QRect(m, 284, width() - m * 2, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   QCoreApplication::translate("arranque", "Software libre (GPL-3.0) · GStreamer, Qt y ONNX Runtime"));
    }

   public:
    int pasos_ = 0;

   private:
    QImage logo_;
    QImage foto_; ///< la del oficio; vacía: el cartel del programa
    QString lema_, letraTitulo_, letraTexto_;
    QColor fondo_, tinta_, acento_;
    QString estado_;
    QString detalle_;
    double parte_ = -1;
    bool pintado_ = false;
    bool sobreEnlace_ = false;
    QRect enlace_; ///< donde quedó pintada la dirección del repositorio (un clic la abre)
};

} // namespace ba::app
