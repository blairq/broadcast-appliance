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
    if (argc > 1) deVerdad(argv[1]);
    std::printf(g_fallas == 0 ? "todo bien\n" : "%d fallas\n", g_fallas);
    return g_fallas == 0 ? 0 : 1;
}
