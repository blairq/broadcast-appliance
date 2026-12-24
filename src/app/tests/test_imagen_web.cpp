// test_imagen_web.cpp — una imagen para la página del evento (evento/ImagenWeb)
//
// Que entren SVG, PNG, JPG y WebP; que lo que se publica no lleve los datos de la foto ni código;
// que el nombre cambie con el contenido y que la anterior se vaya sin tocar las demás.
#include "evento/ImagenWeb.hpp"

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <QImageWriter>
#include <QRandomGenerator>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using ba::evento::guardarImagenWeb;

namespace {
int fallos = 0;
void check(bool ok, const char* que) {
    if (!ok) std::printf("FALLA: %s\n", que);
    if (!ok) ++fallos;
}
void escribir(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
std::string leer(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
std::string imagen(int w, int h, const char* formato) {
    QImage i(w, h, QImage::Format_RGB32);
    i.fill(Qt::red);
    i.setText("Comment", "LUGAR-SECRETO");
    QByteArray b;
    QBuffer buf(&b);
    buf.open(QIODevice::WriteOnly);
    i.save(&buf, formato);
    return b.toStdString();
}
bool termina(const std::string& s, const std::string& f) { return s.size() >= f.size() && s.compare(s.size() - f.size(), f.size(), f) == 0; }
} // namespace

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    const fs::path raiz = fs::temp_directory_path() / "ba-test-imagen-web", web = raiz / "Web";
    fs::remove_all(raiz);
    fs::create_directories(web);
    escribir(web / "portada.html", "x");
    escribir(web / "auspiciante-a10-0123456789ab.png", "de otro");
    escribir(web / "auspiciante-a1-foto.png", "puesta a mano");

    // Una foto grande y con datos adentro.
    std::string jpg = imagen(3000, 1500, "JPG");
    check(jpg.find("LUGAR-SECRETO") != std::string::npos, "la foto de prueba trae el dato");
    escribir(raiz / "foto.jpg", jpg);
    const auto uno = guardarImagenWeb(raiz / "foto.jpg", web, "auspiciante-a1");
    check(uno.error.empty() && termina(uno.archivo, ".jpg") && fs::exists(web / uno.archivo), "entra un JPG");
    check(leer(web / uno.archivo).find("LUGAR-SECRETO") == std::string::npos, "sin los datos de la foto");
    const QImage v(QString::fromStdString((web / uno.archivo).string()));
    check(v.width() == ba::evento::kLadoImagenWeb && v.height() == ba::evento::kLadoImagenWeb / 2, "achicada, con su proporción");
    check(guardarImagenWeb(raiz / "foto.jpg", web, "auspiciante-a1").archivo == uno.archivo && fs::exists(web / uno.archivo), "la misma, el mismo nombre");

    // Un PNG con la extensión equivocada: vale lo que es.
    escribir(raiz / "logo.jpg", imagen(80, 40, "PNG"));
    const auto dos = guardarImagenWeb(raiz / "logo.jpg", web, "auspiciante-a1");
    check(dos.error.empty() && termina(dos.archivo, ".png") && dos.archivo != uno.archivo, "otra imagen, otro nombre");
    check(!fs::exists(web / uno.archivo), "la anterior se va");
    check(leer(web / dos.archivo).find("LUGAR-SECRETO") == std::string::npos, "un PNG tampoco lleva sus textos");
    check(fs::exists(web / "auspiciante-a10-0123456789ab.png") && fs::exists(web / "auspiciante-a1-foto.png") && fs::exists(web / "portada.html"),
          "lo de los demás queda");

    // Un SVG queda dibujado: lo que traiga de código no se publica.
    escribir(raiz / "l.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 100"><script>alert(1)</script><rect width="200" height="100" fill="#f00"/></svg>)");
    const auto svg = guardarImagenWeb(raiz / "l.svg", web, "auspiciante-b2");
    const QImage d(QString::fromStdString((web / svg.archivo).string()));
    check(svg.error.empty() && termina(svg.archivo, ".png") && d.width() == 2 * d.height() && d.pixelColor(d.width() / 2, d.height() / 2).red() > 200,
          "el SVG, como PNG");
    escribir(raiz / "disco.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 9 9"><image width="9" height="9" xlink:href="file:///etc/x.png"/></svg>)");
    check(!guardarImagenWeb(raiz / "disco.svg", web, "auspiciante-b2").error.empty() && fs::exists(web / svg.archivo),
          "uno que pide un archivo del disco no entra, y la que estaba queda");

    // WebP: tal cual, salvo que traiga los datos de la cámara.
    const auto webp = [](const std::string& parte) {
        return std::string("RIFF") + std::string(4, '\0') + "WEBP" + parte + std::string("\x04\0\0\0", 4) + "abcd";
    };
    escribir(raiz / "a.webp", webp("VP8 "));
    escribir(raiz / "b.webp", webp("VP8 ") + "EXIF" + std::string("\x02\0\0\0", 4) + "xx");
    check(termina(guardarImagenWeb(raiz / "a.webp", web, "c3").archivo, ".webp"), "entra un WebP");
    check(!guardarImagenWeb(raiz / "b.webp", web, "c3").error.empty(), "con datos de la cámara, no");

    // Una foto para una tele: girada como se sacó, a 1920 y liviana aunque sea puro ruido.
    {
        QImage cel(3000, 2000, QImage::Format_RGB32);
        cel.fill(Qt::blue);
        for (int y = 0; y < cel.height(); ++y)
            for (int x = 0; x < cel.width() / 2; ++x) cel.setPixel(x, y, qRgb(255, 0, 0));
        QImageWriter w(QString::fromStdString((raiz / "celu.jpg").string()), "jpeg");
        w.setTransformation(QImageIOHandler::TransformationRotate90);
        w.write(cel);
        const auto tele = guardarImagenWeb(raiz / "celu.jpg", web, "tele", ba::evento::kLadoFotoPantalla);
        const QImage t(QString::fromStdString((web / tele.archivo).string()));
        check(t.size() == QSize(1280, 1920), "derecha y a 1920");
        check(qRed(t.pixel(640, 200)) > 200 && qBlue(t.pixel(640, 1700)) > 200, "girada para el lado que va");
        QImage ruido(1900, 1900, QImage::Format_RGB32);
        for (int y = 0; y < ruido.height(); ++y)
            QRandomGenerator::global()->fillRange(reinterpret_cast<quint32*>(ruido.scanLine(y)), ruido.width());
        ruido.save(QString::fromStdString((raiz / "ruido.png").string()));
        const auto pesada = guardarImagenWeb(raiz / "ruido.png", web, "tele", ba::evento::kLadoFotoPantalla);
        check(termina(pesada.archivo, ".jpg") && fs::file_size(web / pesada.archivo) <= ba::evento::kTopeImagenGuardada, "por debajo del tope");
    }

    // Lo que no.
    escribir(raiz / "trucho.png", "MZ un programa");
    check(!guardarImagenWeb(raiz / "trucho.png", web, "c3").error.empty(), "lo que no es una imagen");
    check(!guardarImagenWeb(raiz / "no-esta.png", web, "c3").error.empty(), "lo que no existe");
    for (const char* n : {"", "../afuera", "a/b", "-x", "Con Espacios"})
        check(!guardarImagenWeb(raiz / "foto.jpg", web, n).error.empty(), "un nombre que no sirve");
    { std::ofstream g(raiz / "grande.png", std::ios::binary); g << "\x89PNG"; }
    fs::resize_file(raiz / "grande.png", ba::evento::kTopeImagenWeb + 1);
    check(!guardarImagenWeb(raiz / "grande.png", web, "c3").error.empty(), "demasiado pesada");

    fs::remove_all(raiz);
    std::printf(fallos == 0 ? "test_imagen_web: OK\n" : "test_imagen_web: %d fallas\n", fallos);
    return fallos == 0 ? 0 : 1;
}
