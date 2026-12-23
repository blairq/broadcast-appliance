// ============================================================================
// src/app/evento/ImagenWeb.cpp — ver ImagenWeb.hpp
// ============================================================================
#include "evento/ImagenWeb.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"
#include "tema/TemaWeb.hpp"

#include <QBuffer>
#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>
#include <system_error>
#include <vector>

namespace ba::evento {

namespace fs = std::filesystem;

namespace {

bool nombreValido(const std::string& n) {
    return !n.empty() && n.size() <= 60 && n.front() != '-' &&
           std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

/// Un SVG que pide otros archivos (de este disco, al dibujarlo) o que define entidades (pueden
/// crecer sin fin) no se abre. Las imágenes que trae adentro (data:) valen.
bool svgSeguro(const QByteArray& svg) {
    const QByteArray m = svg.toLower();
    if (m.contains("<!entity")) return false;
    for (qsizetype i = m.indexOf("href"); i >= 0; i = m.indexOf("href", i + 4)) {
        qsizetype j = i + 4;
        while (j < m.size() && (m[j] == ' ' || m[j] == '\t' || m[j] == '\r' || m[j] == '\n' || m[j] == '=' || m[j] == '"' || m[j] == '\'')) ++j;
        const QByteArray a = m.mid(j, 5);
        if (!a.startsWith('#') && a != "data:" && !a.startsWith("http")) return false;
    }
    return true;
}

QImage dibujarSvg(const QByteArray& svg) {
    if (!svgSeguro(svg)) return {};
    QSvgRenderer r(svg);
    if (!r.isValid()) return {};
    QSizeF t = r.viewBoxF().size();
    if (t.isEmpty()) t = r.defaultSize();
    if (t.isEmpty()) return {};
    QImage img(t.scaled(kLadoImagenWeb, kLadoImagenWeb, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    r.render(&p);
    return img;
}

/// ¿El WebP trae datos de la cámara (EXIF, XMP)? Recorre sus partes: nombre de 4, largo, contenido.
bool webpConDatos(const QByteArray& b) {
    for (qsizetype i = 12; i + 8 <= b.size();) {
        const QByteArray parte = b.mid(i, 4);
        if (parte == "EXIF" || parte == "XMP ") return true;
        quint32 largo = 0;
        for (int k = 3; k >= 0; --k) largo = (largo << 8) | static_cast<unsigned char>(b[i + 4 + k]);
        i += 8 + static_cast<qsizetype>(largo) + (largo & 1U);
    }
    return false;
}

/// Las que quedaron de antes con ese nombre: `<nombre>-<12 hex>.<ext>`.
void sacarAnteriores(const fs::path& dir, const std::string& nombre, const std::string& queda) {
    std::error_code ec;
    std::vector<fs::path> viejas;
    for (fs::directory_iterator it(dir, ec), fin; !ec && it != fin; it.increment(ec)) {
        const std::string f = it->path().filename().string();
        if (f == queda || f.rfind(nombre + "-", 0) != 0) continue;
        const std::string resto = f.substr(nombre.size() + 1);
        const auto punto = resto.find('.');
        if (punto != 12 || resto.find_first_not_of("0123456789abcdef") != punto) continue;
        const std::string ext = resto.substr(punto);
        if (ext == ".png" || ext == ".jpg" || ext == ".webp") viejas.push_back(it->path());
    }
    for (const fs::path& v : viejas) ba::persist::borrar(v);
}

} // namespace

ImagenWeb guardarImagenWeb(const fs::path& origen, const fs::path& carpetaWeb, const std::string& nombre, int lado) {
    lado = std::clamp(lado, 1, kLadoFotoPantalla);
    const auto fallo = [](const char* que) { return ImagenWeb{{}, ba::i18n::traducir("evento", que)}; };
    if (!nombreValido(nombre)) return fallo(QT_TRANSLATE_NOOP("evento", "Ese nombre no sirve para un archivo."));
    std::error_code ec;
    if (!fs::is_regular_file(origen, ec)) return fallo(QT_TRANSLATE_NOOP("evento", "No existe el archivo."));
    const std::uintmax_t peso = fs::file_size(origen, ec);
    if (ec || peso == 0) return fallo(QT_TRANSLATE_NOOP("evento", "El archivo está vacío."));
    if (peso > kTopeImagenWeb) return fallo(QT_TRANSLATE_NOOP("evento", "La imagen pesa más de 15 MB."));
    QFile f(QString::fromStdWString(origen.wstring()));
    if (!f.open(QIODevice::ReadOnly)) return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo leer el archivo."));
    const QByteArray datos = f.readAll();

    // Qué es lo dice el contenido, no la extensión.
    QByteArray sale;
    std::string ext;
    if (datos.startsWith("RIFF") && datos.mid(8, 4) == "WEBP") {
        if (webpConDatos(datos)) return fallo(QT_TRANSLATE_NOOP("evento", "Ese WebP trae datos de la cámara. Guardalo como PNG o JPG y probá de nuevo."));
        sale = datos;
        ext = "webp";
    } else {
        const bool png = datos.startsWith("\x89PNG\r\n\x1a\n"), jpg = datos.startsWith("\xff\xd8\xff");
        QImage img;
        if (png || jpg) {
            QBuffer b;
            b.setData(datos);
            if (!b.open(QIODevice::ReadOnly)) return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo leer el archivo."));
            QImageReader r(&b, png ? "png" : "jpeg");
            r.setAutoTransform(true); // la foto del celular, derecha
            // Se achica al leer: una foto de 48 megapíxeles no llega a ocupar toda esa memoria.
            if (const QSize t = r.size(); std::max(t.width(), t.height()) > lado)
                r.setScaledSize(t.scaled(lado, lado, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
            img = r.read();
        } else if (datos.left(4096).toLower().contains("<svg")) {
            img = dibujarSvg(datos);
        }
        if (img.isNull()) return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo abrir la imagen. Tiene que ser PNG, JPG, WebP o SVG."));
        for (const QString& k : img.textKeys()) img.setText(k, QString()); // el autor, el programa, el lugar
        QBuffer b(&sale);
        if (!b.open(QIODevice::WriteOnly) || !img.save(&b, jpg ? "JPG" : "PNG", jpg ? 88 : -1))
            return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo guardar la imagen."));
        ext = jpg ? "jpg" : "png";
        // Una foto que quedó pesada: como JPG, cada vez más comprimida. Con partes transparentes, no.
        for (const int calidad : {85, 70, 50}) {
            if (static_cast<std::uintmax_t>(sale.size()) <= kTopeImagenGuardada || img.hasAlphaChannel()) break;
            sale.clear();
            QBuffer c(&sale);
            if (!c.open(QIODevice::WriteOnly) || !img.save(&c, "JPG", calidad))
                return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo guardar la imagen."));
            ext = "jpg";
        }
    }
    const std::string_view bytes(sale.constData(), static_cast<std::size_t>(sale.size()));
    const std::string archivo = nombre + "-" + ba::tema::huella(std::string(bytes)) + "." + ext;
    if (!ba::persist::escribir(carpetaWeb / archivo, bytes)) return fallo(QT_TRANSLATE_NOOP("evento", "No se pudo guardar la imagen."));
    sacarAnteriores(carpetaWeb, nombre, archivo);
    return {archivo, {}};
}

} // namespace ba::evento
