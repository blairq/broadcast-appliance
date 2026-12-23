// test_foto_web.cpp — una foto de un teléfono, para la página (evento/FotoWeb)
//
// Que quede derecha, achicada, por debajo del tope y sin los datos de la cámara; que una chica no
// se agrande, y que lo que no es una foto dé un error y no deje nada.
#include "evento/FotoWeb.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QRandomGenerator>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {
int fallos = 0;
void check(bool ok, const char* que) {
    std::printf("%s: %s\n", ok ? "ok" : "FALLA", que);
    if (!ok) ++fallos;
}
QString q(const fs::path& p) { return QString::fromStdWString(p.wstring()); }
} // namespace

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    const fs::path raiz = fs::temp_directory_path() / "ba-test-foto-web";
    fs::remove_all(raiz);
    fs::create_directories(raiz);
    const fs::path ev = raiz / "evento", web = ev / "Web";

    // Apaisada en el archivo (3000×2000, la mitad izquierda roja), con la marca de girar 90°.
    QImage foto(3000, 2000, QImage::Format_RGB32);
    foto.fill(Qt::blue);
    for (int y = 0; y < foto.height(); ++y)
        for (int x = 0; x < foto.width() / 2; ++x) foto.setPixel(x, y, qRgb(255, 0, 0));
    foto.setText("Comment", "calle falsa 123");
    QImageWriter w(q(raiz / "celu.JPG"), "jpeg");
    w.setTransformation(QImageIOHandler::TransformationRotate90);
    check(w.write(foto), "la foto de prueba");

    const auto r = ba::evento::copiarFotoWeb(ev, raiz / "celu.JPG");
    check(r.error.empty() && r.archivo.rfind("foto-", 0) == 0 && fs::exists(web / r.archivo), "queda en Web/");
    QImageReader lee(q(web / r.archivo));
    check(lee.transformation() == QImageIOHandler::TransformationNone, "sin la marca de giro");
    const QImage sale = lee.read();
    check(sale.size() == QSize(1280, 1920), "derecha y achicada a 1920");
    check(qRed(sale.pixel(640, 200)) > 200 && qBlue(sale.pixel(640, 1700)) > 200, "girada para el lado que va");
    check(sale.text("Comment").isEmpty(), "sin los textos del archivo");
    check(ba::evento::copiarFotoWeb(ev, raiz / "celu.JPG").archivo == r.archivo, "la misma foto, el mismo nombre");

    // Puro ruido: lo que más pesa en un JPG.
    QImage ruido(2400, 2400, QImage::Format_RGB32);
    for (int y = 0; y < ruido.height(); ++y)
        QRandomGenerator::global()->fillRange(reinterpret_cast<quint32*>(ruido.scanLine(y)), ruido.width());
    ruido.save(q(raiz / "ruido.png"));
    const auto n = ba::evento::copiarFotoWeb(ev, raiz / "ruido.png");
    check(n.error.empty() && fs::file_size(web / n.archivo) < ba::evento::kTopeLogo, "por debajo del tope aunque pese mucho");

    QImage chica(200, 100, QImage::Format_ARGB32);
    chica.fill(Qt::transparent);
    chica.save(q(raiz / "chica.png"));
    const QImage c(q(web / ba::evento::copiarFotoWeb(ev, raiz / "chica.png").archivo));
    check(c.size() == QSize(200, 100) && qRed(c.pixel(5, 5)) > 250, "una chica no se agranda, y lo transparente queda blanco");

    const auto antes = std::distance(fs::directory_iterator(web), fs::directory_iterator());
    std::ofstream(raiz / "trucha.jpg") << "MZ esto es un exe";
    std::ofstream(raiz / "cortada.jpg", std::ios::binary) << std::string("\xFF\xD8\xFF\xE0", 4);
    check(!ba::evento::copiarFotoWeb(ev, raiz / "trucha.jpg").error.empty(), "un .jpg que no es una foto, error");
    check(!ba::evento::copiarFotoWeb(ev, raiz / "cortada.jpg").error.empty(), "una dañada, error");
    check(!ba::evento::copiarFotoWeb(ev, raiz / "no-esta.jpg").error.empty(), "una que no está, error");
    std::ofstream(raiz / "f.webp", std::ios::binary) << "RIFF" << std::string(4, '\x10') << "WEBPVP8 " << std::string(32, '\0');
    check(fs::exists(web / ba::evento::copiarFotoWeb(ev, raiz / "f.webp").archivo), "un WebP va tal cual");
    check(std::distance(fs::directory_iterator(web), fs::directory_iterator()) == antes + 1, "lo que falla no deja nada");

    fs::remove_all(raiz);
    std::printf(fallos == 0 ? "test_foto_web: todo bien\n" : "test_foto_web: %d fallas\n", fallos);
    return fallos == 0 ? 0 : 1;
}
