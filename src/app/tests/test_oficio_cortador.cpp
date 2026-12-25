// tests/test_oficio_cortador.cpp — separar el video de una charla (oficio/Cortador.hpp)
//
// Con el ffmpeg que se le pase por argumento corta de verdad un video de prueba; sin él, lo demás.
#include "oficio/Cortador.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QtEndian>

#include <bit>
#include <cmath>
#include <cstdio>

using namespace ba::app::oficio;

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                                                                          \
    do {                                                                                                     \
        if (!(c)) {                                                                                          \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__);                                              \
            ++g_fallas;                                                                                      \
        }                                                                                                    \
    } while (0)

void esperar(Cortador& c) {
    QEventLoop l;
    QTimer::singleShot(20000, &l, &QEventLoop::quit);
    QObject::connect(&c, &Cortador::cambio, &l, [&] { if (!c.ocupado()) l.quit(); });
    if (c.ocupado()) l.exec();
}
QString estado(const Cortador& c, const QString& id) { return c.trabajos()[id].toMap()["estado"].toString(); }

void nombres() {
    CHECK(nombreDeArchivo("¿Quién paga? A/B: \"todo\"  junto.") == "¿Quién paga AB todo junto", "sin lo que un disco no acepta");
    CHECK(nombreDeArchivo("../..") == nombreDeArchivo(""), "no sale de la carpeta");
    CHECK(nombreDeArchivo(QString(300, 'a')).size() == 80, "de un largo razonable");
}

void argumentos() {
    const QStringList a = argumentosDeCorte("dia1.mkv", 600, 2400, "x.mkv");
    CHECK(a[a.indexOf("-ss") + 1] == "597" && a[a.indexOf("-to") + 1] == "2403", "con margen a cada lado");
    CHECK(a.indexOf("-ss") < a.indexOf("-i") && a.indexOf("-to") < a.indexOf("-i"), "los dos son de la grabación");
    CHECK(!argumentosDeCorte("dia1.mkv", 1, 0, "x.mkv").contains("-to"), "hasta el final");
    CHECK(argumentosDeCorte("dia1.mkv", 1, 0, "x.mkv")[6] == "0", "nunca antes del principio");
    const QStringList l = argumentosDeCorte("lista.txt", 1, 0, "x.mp4", true);
    CHECK(l.indexOf("concat") < l.indexOf("-i") && l.contains("concat") && !a.contains("concat"), "una lista de tramos");
}

double segundos(const QString& ffmpeg, const QString& archivo) {
    QProcess p;
    p.start(ffmpeg, {"-nostdin", "-hide_banner", "-i", archivo});
    p.waitForFinished(20000);
    const QString d = QString::fromUtf8(p.readAllStandardError()).section("Duration: ", 1).section(',', 0, 0);
    return d.section(':', 0, 0).toInt() * 3600 + d.section(':', 1, 1).toInt() * 60 + d.section(':', 2).toDouble();
}

/// Una grabación de cuarenta minutos partida cada quince, como las del programa: del 20 al 32 cae en dos.
/// `corrido`: cada tramo sigue con el reloj de la grabación entera en vez de empezar de cero.
void enTramos(const QString& ffmpeg, bool corrido) {
    QTemporaryDir d;
    const QString carpeta = d.filePath("Los videos d'hoy"), primero = carpeta + "/ba-1791388471-00000.mkv", memoria = d.filePath("m.json");
    QDir().mkpath(carpeta);
    QProcess p;
    p.start(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i", "color=size=64x36:rate=5", "-f", "lavfi", "-i", "anullsrc=r=8000", "-t", "2400", "-g", "10",
                     "-preset", "ultrafast", "-f", "segment", "-segment_time", "900", "-reset_timestamps", corrido ? "0" : "1", carpeta + "/ba-1791388471-%05d.mkv"});
    CHECK(p.waitForFinished(120000) && p.exitCode() == 0, "la grabación de prueba");
    CHECK(tramosDe(primero).size() == 3 && tramosDe(carpeta + "/ba-1791388471-00002.mkv") == tramosDe(primero), "los tres, nombre el que nombre");
    Cortador c(ffmpeg, nullptr, memoria);
    CHECK(c.cortar("p1", primero, 20 * 60, 32 * 60, "Del 20 al 32").isEmpty() && c.cortar("p2", primero, 35 * 60, 0, "El final").isEmpty() &&
          c.cortar("p3", primero, 50 * 60, 0, "Nada").isEmpty() && c.cortar("p4", primero, 60, 120, "Al principio").isEmpty(), "cuatro partes");
    esperar(c);
    const QString p1 = c.trabajos()["p1"].toMap()["ruta"].toString(), p2 = c.trabajos()["p2"].toMap()["ruta"].toString();
    const double dura = segundos(ffmpeg, p1);
    CHECK(p1.endsWith(".mp4") && dura >= 720 && dura < 732, "doce minutos, más el margen");
    CHECK(segundos(ffmpeg, p2) > 299 && segundos(ffmpeg, p2) < 309, "hasta el final, cinco");
    CHECK(estado(c, "p3") == "error", "más allá de lo grabado, lo dice");
    CHECK(QDir(QFileInfo(p1).path()).entryList(QDir::Files).size() == 3 && c.carpetaDe("p1") == QFileInfo(p1).path(), "sin restos");
    // Al terminar se pasó a MP4 y los .mkv ya no están.
    int pasados = 0;
    for (const QString& t : tramosDe(primero)) {
        QProcess q;
        q.start(ffmpeg, {"-loglevel", "error", "-i", t, "-c", "copy", QString(t).replace(".mkv", ".mp4")});
        CHECK(q.waitForFinished(60000) && q.exitCode() == 0 && QFile::remove(t), "a MP4");
        if (++pasados > 2) continue;
        // A medio pasar: unos en MP4 y otros todavía en .mkv.
        const QString id = "mezcla" + QString::number(pasados);
        CHECK(c.cortar(id, primero, 870, 1860, "Tres archivos").isEmpty(), "tres tramos, dos formatos");
        esperar(c);
        const QString hecho = c.trabajos()[id].toMap()["ruta"].toString();
        const double largo = segundos(ffmpeg, hecho);
        CHECK(largo >= 990 && largo < 1002, "entero, sin cortarse en la costura");
        if (largo < 990 || largo >= 1002) std::printf("  duró %f\n", largo);
        CHECK(QDir(QFileInfo(hecho).path()).entryList({"*parcial*"}, QDir::Files).isEmpty(), "sin restos");
    }
    CHECK(c.cortar("p5", primero, 14 * 60, 16 * 60, "En el borde").isEmpty(), "se nombra el .mkv");
    esperar(c);
    CHECK(estado(c, "p5") == "listo" && segundos(ffmpeg, c.trabajos()["p5"].toMap()["ruta"].toString()) > 119, "y se usa el MP4");
    // Otro día, con el programa recién abierto.
    Cortador otro(ffmpeg, nullptr, memoria);
    otro.recordar({QVariantMap{{"id", "p1"}, {"archivo", primero}}, QVariantMap{{"id", "p2"}, {"archivo", "/otra/ba-1-00000.mkv"}}});
    QEventLoop l;
    QTimer::singleShot(500, &l, &QEventLoop::quit);
    l.exec();
    CHECK(estado(otro, "p1") == "listo" && !otro.trabajos().contains("p2"), "recuerda lo separado, y solo de esa grabación");
    QFile::remove(carpeta + "/ba-1791388471-00001.mp4");
    CHECK(tramosDe(primero).size() == 1 && tramosDe(carpeta + "/ba-1791388471-00002.mkv").isEmpty(), "falta uno del medio");
}

/// El programa llevaba `antes` segundos abierto cuando se empezó a grabar, y el reloj de los tramos arranca ahí.
/// El gris de la imagen dice el segundo de la grabación (uno por cada diez): el video separado tiene que ser de ese
/// rato. `largo`: la duración escrita es el largo, como la escribe la grabación del programa, y no la hora del final.
void conElRelojAndando(const QString& ffmpeg, int antes, bool largo) {
    QTemporaryDir d;
    const QString base = d.filePath("ba-1791388471-"), primero = base + "00000.mkv";
    QProcess p;
    p.start(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i", "color=size=64x36:rate=5,geq=lum='T/10':cb=128:cr=128", "-f", "lavfi", "-i", "anullsrc=r=8000",
                     "-t", "2400", "-g", "10", "-preset", "ultrafast", "-output_ts_offset", QString::number(antes), "-f", "segment", "-segment_time", "900",
                     "-reset_timestamps", "0", base + "%05d.mkv"});
    CHECK(p.waitForFinished(120000) && p.exitCode() == 0 && tramosDe(primero).size() == 3, "la grabación de prueba");
    for (int n = 0; largo && n < 3; ++n) {
        QFile f(base + QStringLiteral("%1.mkv").arg(n, 5, 10, QLatin1Char('0')));
        CHECK(f.open(QIODevice::ReadWrite), "se abre");
        const qsizetype i = f.peek(4096).indexOf(QByteArray("\x44\x89\x88", 3)); // Duration, un double de ocho bytes
        CHECK(i > 0 && f.seek(i + 3), "dice cuánto dura");
        quint64 crudo = qFromBigEndian<quint64>(f.read(8).constData());
        const double ms = std::bit_cast<double>(crudo) - (antes + n * 900) * 1000.0;
        crudo = qToBigEndian(std::bit_cast<quint64>(ms));
        CHECK(f.seek(i + 3) && f.write(reinterpret_cast<const char*>(&crudo), 8) == 8, "se cambia");
    }
    Cortador c(ffmpeg);
    CHECK(c.cortar("a", primero, 200, 320, "En el primero").isEmpty() && c.cortar("b", primero, 850, 970, "En la costura").isEmpty() &&
          c.cortar("c", primero, 1920, 2040, "En el tercero").isEmpty(), "tres ratos");
    esperar(c);
    for (const auto& [id, desde] : {std::pair{"a", 200}, std::pair{"b", 850}, std::pair{"c", 1920}}) {
        const QString hecho = c.trabajos()[id].toMap()["ruta"].toString();
        QProcess q;
        q.start(ffmpeg, {"-loglevel", "error", "-ss", "60", "-i", hecho, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-"});
        q.waitForFinished(20000);
        const QByteArray cuadro = q.readAllStandardOutput();
        const int seg = cuadro.isEmpty() ? -1 : static_cast<unsigned char>(cuadro[0]) * 10;
        CHECK(std::abs(seg - (desde + 60)) <= 20, "el video es del rato pedido");
        if (std::abs(seg - (desde + 60)) > 20) std::printf("  %s, reloj en %d: pidió %d y salió %d\n", id, antes, desde + 60, seg);
        CHECK(segundos(ffmpeg, hecho) >= 119 && segundos(ffmpeg, hecho) < 132, "y dura lo pedido");
    }
}

void fotos(const QString& ffmpeg) {
    const QStringList a = argumentosDeFoto("dia1.mkv", 42, "x.jpg");
    CHECK(a[a.indexOf("-ss") + 1] == "42" && a.indexOf("-ss") < a.indexOf("-i") && a.contains("-frames:v"), "un cuadro, en ese segundo");
    CHECK(!Cortador("x").foto("f1", "", 5, "Una", "Fotos").isEmpty() && !Cortador("x").foto("f1", "dia1.mkv", -1, "Una", "Fotos").isEmpty(), "lo que no se grabó");
    if (ffmpeg.isEmpty()) return;
    QTemporaryDir d;
    const QString grabacion = d.filePath("dia1.mkv");
    QProcess p;
    p.start(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i", "testsrc=size=160x90:rate=10", "-t", "8", grabacion});
    CHECK(p.waitForFinished(20000) && p.exitCode() == 0, "la grabación de prueba");
    Cortador c(ffmpeg);
    CHECK(c.foto("f1", grabacion, 5, "10.42.07 Banco", "Fotos").isEmpty() && c.foto("f2", grabacion, 60, "Tarde", "Fotos").isEmpty(), "dos fotos");
    esperar(c);
    QFile foto(c.trabajos()["f1"].toMap()["ruta"].toString());
    CHECK(foto.fileName().endsWith("Fotos/10.42.07 Banco.jpg") && foto.open(QIODevice::ReadOnly) && foto.read(2) == QByteArray("\xff\xd8"), "es un JPEG con su nombre");
    CHECK(estado(c, "f2") == "error", "después del final no hay nada, y lo dice");
    Cortador otro(ffmpeg);
    CHECK(otro.foto("f1", grabacion, 5, "10.42.07 Banco", "Fotos").isEmpty(), "otra vez");
    esperar(otro);
    CHECK(estado(otro, "f1") == "listo" && QDir(d.filePath("Fotos")).entryList(QDir::Files).size() == 1, "no la repite");
}

void errores() {
    QTemporaryDir d;
    const QString grabacion = d.filePath("dia1.mkv");
    CHECK(!Cortador("").cortar("c1", grabacion, 0, 5, "Una").isEmpty(), "sin ffmpeg");
    Cortador c("/no/existe/ffmpeg");
    CHECK(!c.cortar("c1", "", 0, 5, "Una").isEmpty() && c.trabajos().isEmpty(), "una charla que no se grabó");
    CHECK(c.cortar("c1", grabacion, 0, 5, "Una").isEmpty(), "el archivo se busca aparte");
    esperar(c);
    CHECK(estado(c, "c1") == "error" && !c.trabajos()["c1"].toMap()["error"].toString().isEmpty(), "sin la grabación, lo dice");
    QFile f(grabacion);
    CHECK(f.open(QIODevice::WriteOnly) && f.write("x") == 1, "una grabación");
    f.close();
    CHECK(!c.cortar("c1", grabacion, 9, 5, "Una").isEmpty(), "al revés");
    CHECK(c.cortar("c1", grabacion, 0, 5, "Una").isEmpty(), "entra en la cola");
    esperar(c);
    CHECK(estado(c, "c1") == "error" && !c.ocupado(), "un ffmpeg que no arranca lo dice y no deja la cola trabada");
    CHECK(QFileInfo(grabacion).size() == 1, "la grabación queda como estaba");
}

void deVerdad(const QString& ffmpeg) {
    QTemporaryDir d;
    const QString grabacion = d.filePath("dia1.mkv");
    QProcess p;
    p.start(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i", "testsrc=size=160x90:rate=10", "-f", "lavfi", "-i", "sine", "-t", "60", "-g", "10", grabacion});
    CHECK(p.waitForFinished(20000) && p.exitCode() == 0, "la grabación de prueba");
    const qint64 antes = QFileInfo(grabacion).size();
    Cortador c(ffmpeg);
    CHECK(c.cortar("c1", grabacion, 10, 20, "Una").isEmpty() && c.cortar("c2", grabacion, 40, 0, "Una").isEmpty(), "dos con el mismo título");
    CHECK(!c.cortar("c2", grabacion, 40, 0, "Una").isEmpty(), "no dos veces la misma");
    esperar(c);
    const QString una = c.trabajos()["c1"].toMap()["ruta"].toString(), dos = c.trabajos()["c2"].toMap()["ruta"].toString();
    CHECK(estado(c, "c1") == "listo" && estado(c, "c2") == "listo" && una != dos, "cada una en su archivo");
    CHECK(QFileInfo(una).size() > 0 && QFileInfo(una).size() < antes / 2, "solo su parte");
    CHECK(QDir(QFileInfo(una).path()).entryList(QDir::Files).size() == 2, "no queda nada a medio hacer");
    CHECK(QFileInfo(grabacion).size() == antes, "la grabación queda como estaba");
    CHECK(c.cortar("c3", grabacion, 5, 9, "Tres").isEmpty() && c.cortar("c4", grabacion, 5, 9, "Cuatro").isEmpty(), "dos más");
    c.cancelar();
    esperar(c);
    CHECK(estado(c, "c3") == "error" && estado(c, "c4").isEmpty(), "cancelar para una y saca la otra");
    CHECK(QDir(QFileInfo(una).path()).entryList(QDir::Files).size() == 2, "y no deja nada a medio hacer");
    CHECK(QFileInfo(una).dir().dirName() == "Charlas", "la carpeta de siempre");
    CHECK(c.cortar("e1", grabacion, 5, 9, "Ana", "Egre/sados").isEmpty(), "con otra carpeta");
    esperar(c);
    const QFileInfo ana(c.trabajos()["e1"].toMap()["ruta"].toString());
    CHECK(estado(c, "e1") == "listo" && ana.dir().dirName() == nombreDeArchivo("Egre/sados") && ana.dir().dirName() != "Charlas", "va a la suya");
    CHECK(QFileInfo(ana.dir().absolutePath()).dir() == QFileInfo(grabacion).dir(), "al lado de la grabación");
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    nombres();
    argumentos();
    errores();
    fotos(argc > 1 ? argv[1] : "");
    if (argc > 1) deVerdad(argv[1]), enTramos(argv[1], false), enTramos(argv[1], true);
    if (argc > 1)
        for (const int antes : {0, 148, 1300}) conElRelojAndando(argv[1], antes, true), conElRelojAndando(argv[1], antes, false);
    std::printf(g_fallas == 0 ? "todo bien\n" : "%d fallas\n", g_fallas);
    return g_fallas == 0 ? 0 : 1;
}
