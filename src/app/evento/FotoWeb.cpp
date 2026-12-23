// ============================================================================
// src/app/evento/FotoWeb.cpp — ver FotoWeb.hpp
// ============================================================================
#include "evento/FotoWeb.hpp"

#include "i18n/I18nTexto.hpp" // QT_TRANSLATE_NOOP: los errores se traducen al mostrarlos
#include "persist/Escritor.hpp"
#include "tema/TemaWeb.hpp"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QPainter>

#include <string>
#include <string_view>

namespace ba::evento {

namespace fs = std::filesystem;

RecursoCopiado copiarFotoWeb(const fs::path& carpetaEvento, const fs::path& origen) {
    QFile f(QString::fromStdWString(origen.wstring()));
    if (!f.open(QIODevice::ReadOnly)) return {{}, QT_TRANSLATE_NOOP("evento", "No se pudo leer el archivo.")};
    if (const QByteArray cabeza = f.peek(12); cabeza.startsWith("RIFF") && cabeza.endsWith("WEBP"))
        return copiarImagenWeb(carpetaEvento, origen);

    QImageReader lector(&f); // por lo que es adentro, no por la extensión
    const QByteArray formato = lector.format();
    if (formato != "jpeg" && formato != "png") return {{}, QT_TRANSLATE_NOOP("evento", "La foto tiene que ser JPG, PNG o WebP.")};
    lector.setAutoTransform(true); // el giro con que se sacó
    // Achicar al leer: una foto de 48 megapíxeles no llega a ocupar toda esa memoria.
    if (const QSize t = lector.size(); t.width() > kLadoFotoWeb || t.height() > kLadoFotoWeb)
        lector.setScaledSize(t.scaled(kLadoFotoWeb, kLadoFotoWeb, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    const QImage leida = lector.read();
    if (leida.isNull()) return {{}, QT_TRANSLATE_NOOP("evento", "No se pudo abrir la foto: puede estar dañada.")};

    // Pintada en una imagen nueva: no arrastra los textos del archivo, y lo transparente queda blanco.
    QImage foto(leida.size(), QImage::Format_RGB32);
    foto.fill(Qt::white);
    QPainter p(&foto);
    p.drawImage(QRect(QPoint(0, 0), leida.size()), leida);
    p.end();

    QByteArray bytes;
    for (const int calidad : {85, 70, 50, 30}) {
        bytes.clear();
        QBuffer buf(&bytes);
        if (!buf.open(QIODevice::WriteOnly) || !foto.save(&buf, "JPG", calidad))
            return {{}, QT_TRANSLATE_NOOP("evento", "No se pudo guardar la foto.")};
        if (static_cast<std::uintmax_t>(bytes.size()) < kTopeLogo) break;
    }
    const std::string datos(bytes.constData(), static_cast<std::size_t>(bytes.size()));
    const std::string nombre = "foto-" + ba::tema::huella(datos) + ".jpg";
    if (!ba::persist::escribir(carpetaEvento / "Web" / nombre, datos))
        return {{}, QT_TRANSLATE_NOOP("evento", "No se pudo guardar la foto.")};
    return {nombre, {}};
}

} // namespace ba::evento
