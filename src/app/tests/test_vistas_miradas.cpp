// test_vistas_miradas.cpp — lo que nadie mira no se le pide al motor
//
//   1. comun/ClavesMiradas: la cuenta por clave, la gracia y quien lee sin mostrar.
//   2. VideoItem le avisa al servicio (ProveedorCuadros::mirar) qué muestra: oculto, fuera de
//      la vista, diminuto, con la ventana minimizada o destruido, deja de contar; y vuelve.
// Sin GPU (offscreen, QSG_RHI_BACKEND=null) y con un servicio de cuadros falso.
#include "comun/ClavesMiradas.hpp"
#include "ui/ProveedorCuadros.hpp"
#include "ui/VideoItem.hpp"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>

#include <cstdio>
#include <map>
#include <memory>

using ba::app::ClavesMiradas;
using ba::app::VideoItem;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++fallos;                                                                                        \
        } else {                                                                                             \
            std::printf("ok: %s\n", msg);                                                                    \
        }                                                                                                    \
    } while (0)

class Servicio : public ba::app::ProveedorCuadros {
   public:
    std::map<QString, int> cuenta;
    bool hayCuadro = false;
    bool negativa = false;
    void mirar(const QString& clave, bool si) override {
        cuenta[clave] += si ? 1 : -1;
        if (cuenta[clave] < 0) negativa = true;
    }
    bool ultimo(const QString&, QImage& out, std::uint64_t& serial, std::int64_t) const override {
        if (!hayCuadro || serial == 1) return false;
        out = QImage(64, 36, QImage::Format_RGB32);
        out.fill(Qt::red);
        serial = 1;
        return true;
    }
    void llego() {
        hayCuadro = true;
        emit framesUpdated();
    }
};

void atender() {
    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
}
} // namespace

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QSG_RHI_BACKEND", "null");
    QGuiApplication app(argc, argv);

    // 1.
    {
        constexpr std::int64_t kG = ClavesMiradas::kGraciaUs;
        ClavesMiradas m;
        const QString p = QStringLiteral("program");
        CHECK(!m.quiere(p, 0), "recién arrancado, nadie la quiere");
        CHECK(m.mirar(p, true, 10), "la primera vista: pasa de nadie a alguien");
        CHECK(!m.mirar(p, true, 10), "la segunda, no");
        CHECK(m.quiere(p, 100 * kG), "mientras una vista la muestre, se quiere (aunque no lleguen cuadros)");
        m.mirar(p, false, 100 * kG);
        CHECK(m.quiere(p, 200 * kG), "queda la otra vista");
        m.mirar(p, false, 200 * kG);
        CHECK(m.quiere(p, 200 * kG + kG - 1), "la gracia cuenta desde que la dejó la última");
        CHECK(!m.quiere(p, 200 * kG + kG), "y se vence");
        m.mirar(p, false, 300 * kG);
        CHECK(!m.quiere(p, 300 * kG), "soltar de más no la despierta");
        CHECK(m.mirar(p, true, 300 * kG), "ni descuenta a la que viene");
        m.leida(QStringLiteral("armada"), 5 * kG);
        CHECK(m.quiere(QStringLiteral("armada"), 5 * kG + 1), "leerla sin mostrarla también cuenta");
        CHECK(!m.quiere(QStringLiteral("armada"), 6 * kG), "un rato");
    }

    // 2.
    {
        Servicio s;
        VideoItem::setService(&s);
        QQuickWindow w;
        w.resize(400, 300);
        w.show();
        atender();
        auto v = std::make_unique<VideoItem>();
        CHECK(s.cuenta["program"] == 0, "sin ventana no mira nada");
        v->setSize(QSizeF(320, 180));
        v->setParentItem(w.contentItem());
        CHECK(s.cuenta["program"] == 1, "en la ventana, mira su fuente");
        s.llego();
        CHECK(v->hasFrame() && s.cuenta["program"] == 1, "con cuadro y a la vista, sigue");

        v->setVisible(false);
        CHECK(s.cuenta["program"] == 0, "oculta, no");
        v->setVisible(true);
        CHECK(s.cuenta["program"] == 1, "visible otra vez, sí");
        v->setEnVista(false);
        CHECK(s.cuenta["program"] == 0, "fuera de la parte que se ve, no");
        v->setEnVista(true);
        CHECK(s.cuenta["program"] == 1, "de vuelta, sí");
        v->setSize(QSizeF(10, 10));
        CHECK(s.cuenta["program"] == 0, "diminuta, no");
        v->setSize(QSizeF(320, 180));
        CHECK(s.cuenta["program"] == 1, "agrandada, sí");

        w.setVisibility(QWindow::Minimized);
        atender();
        CHECK(s.cuenta["program"] == 0, "con la ventana minimizada, no");
        w.setVisibility(QWindow::Windowed);
        atender();
        CHECK(s.cuenta["program"] == 1, "restaurada, sí");

        v->setSource(QStringLiteral("armada"));
        CHECK(s.cuenta["program"] == 0 && s.cuenta["armada"] == 1, "otra fuente: suelta la de antes");

        // Una página precargada (oculta) quiere el primer cuadro y nada más.
        s.hayCuadro = false;
        auto oculta = std::make_unique<VideoItem>();
        oculta->setSize(QSizeF(320, 180));
        oculta->setVisible(false);
        oculta->setSource(QStringLiteral("entrada:A"));
        oculta->setParentItem(w.contentItem());
        CHECK(s.cuenta["entrada:A"] == 1, "oculta y sin cuadro: espera el primero");
        s.llego();
        CHECK(oculta->hasFrame() && s.cuenta["entrada:A"] == 0, "llegó: lo suelta");

        v.reset();
        CHECK(s.cuenta["armada"] == 0, "destruida, no");
        oculta.reset();
        CHECK(!s.negativa, "ninguna cuenta quedó en negativo");
        VideoItem::setService(nullptr);
    }

    std::printf("== test_vistas_miradas: %s ==\n", fallos == 0 ? "OK" : "FALLOS");
    return fallos == 0 ? 0 : 1;
}
