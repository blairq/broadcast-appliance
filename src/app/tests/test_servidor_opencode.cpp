// test_servidor_opencode.cpp — OpenCode standalone (agent/ServidorOpencode)
//
//   sinServicioDeFondo: deja `disabled: true` en el service.json del perfil; conserva lo
//   que hubiera (la clave), no reescribe si ya estaba y se repone de un archivo roto.
//   El servidor compartido: se lanza como `serve` en 127.0.0.1 —nunca `--service`—, con la
//   clave por el entorno, lo comparten dos, sigue mientras uno lo use y se apaga cuando el
//   último lo suelta. El opencode es ESTE mismo ejecutable, que contesta como la API.
#include "agent/ServidorOpencode.hpp"
#include "platform/Paths.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

#include <cstdio>

#include <nlohmann/json.hpp>

using ba::app::agent::ServidorOpencode;
using json = nlohmann::json;

namespace {
int g_failures = 0;
#define CHECK(cond, msg)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

template <class F> bool esperar(F cond, int ms = 15000) {
    QElapsedTimer t;
    t.start();
    while (!cond() && t.elapsed() < ms) {
        QEventLoop loop;
        QTimer::singleShot(20, &loop, &QEventLoop::quit);
        loop.exec();
    }
    return cond();
}

QByteArray leer(const QString& ruta) {
    QFile f(ruta);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
void escribir(const QString& ruta, const QByteArray& b) {
    QFile f(ruta);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(b);
}
json objeto(const QString& ruta) { return json::parse(leer(ruta).toStdString(), nullptr, false); }

/// Si hay un servidor que responde: no alcanza con conectarse (en macOS, waitForConnected dio
/// true con el puerto recién cerrado y sin nadie escuchando).
bool contesta(quint16 puerto) {
    QTcpSocket s;
    s.connectToHost("127.0.0.1", puerto);
    if (!s.waitForConnected(500)) return false;
    s.write("GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    QByteArray r;
    while (!r.contains("401") && s.waitForReadyRead(2000)) r += s.readAll();
    return r.contains("401");
}

/// El opencode de mentira: anota cómo lo lanzaron y contesta 401 en el puerto pedido.
int servir(QCoreApplication& app) {
    const QStringList a = app.arguments();
    escribir(qEnvironmentVariable("PRUEBA_ANOTAR"),
             QByteArray::fromStdString(json{{"args", a.mid(1).join(' ').toStdString()},
                                            {"clave", qEnvironmentVariable("OPENCODE_SERVER_PASSWORD").toStdString()}}
                                           .dump()));
    QTcpServer srv;
    QObject::connect(&srv, &QTcpServer::newConnection, [&srv]() {
        while (QTcpSocket* s = srv.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
                s->readAll();
                s->write("HTTP/1.1 401 Unauthorized\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                s->disconnectFromHost();
            });
        }
    });
    if (!srv.listen(QHostAddress::LocalHost, a.value(a.indexOf("--port") + 1).toUShort())) return 1;
    return app.exec();
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && QByteArray(argv[1]) == "serve") {
        QCoreApplication hijo(argc, argv);
        return servir(hijo);
    }
    QTemporaryDir datos;
    qputenv(ba::platform::kDataRootEnv, datos.path().toUtf8());
    QCoreApplication app(argc, argv);

    { // El servicio de fondo, apagado en el perfil.
        const QString cfg = datos.path() + "/perfil/config", ruta = cfg + "/opencode/service.json";
        CHECK(ServidorOpencode::sinServicioDeFondo(cfg) && objeto(ruta) == json({{"disabled", true}}), "sin archivo: lo crea");
        escribir(ruta, R"({"password":"abc","disabled":false})");
        CHECK(ServidorOpencode::sinServicioDeFondo(cfg) && objeto(ruta) == json({{"password", "abc"}, {"disabled", true}}),
              "prendido: lo apaga y conserva lo demás");
        const QByteArray igual = R"({ "disabled":true,   "env":{} })";
        escribir(ruta, igual);
        CHECK(ServidorOpencode::sinServicioDeFondo(cfg) && leer(ruta) == igual, "ya apagado: no lo reescribe");
        escribir(ruta, "{roto");
        CHECK(ServidorOpencode::sinServicioDeFondo(cfg) && objeto(ruta) == json({{"disabled", true}}), "roto: lo repone");
        escribir(datos.path() + "/archivo", "x");
        CHECK(!ServidorOpencode::sinServicioDeFondo(datos.path() + "/archivo"), "donde no se puede escribir: avisa");
    }

    { // El servidor: uno para dos, y se va con el último.
        const QString anotado = datos.path() + "/lanzado.json";
        ServidorOpencode::Pedido p{QCoreApplication::applicationFilePath(), {{"PRUEBA_ANOTAR", anotado}}, {}, datos.path()};
        QObject evento, automatizacion;
        QString url1, url2, clave, error;
        auto& s = ServidorOpencode::el();
        s.pedir(&evento, p, [&](const QString& u, const QString& c, const QString& e) { url1 = u, clave = c, error = e; });
        s.pedir(&automatizacion, p, [&](const QString& u, const QString&, const QString&) { url2 = u; });
        CHECK(esperar([&] { return (!url1.isEmpty() && !url2.isEmpty()) || !error.isEmpty(); }) && error.isEmpty(), "arranca");
        CHECK(url1 == url2 && url1.startsWith("http://127.0.0.1:"), "uno para los dos, solo en esta máquina");
        const quint16 puerto = static_cast<quint16>(QUrl(url1).port());
        const json l = objeto(anotado);
        CHECK(l.is_object() && l.value("args", "") == "serve --hostname 127.0.0.1 --port " + std::to_string(puerto),
              "se lanza con serve, sin --service");
        CHECK(l.is_object() && !clave.isEmpty() && l.value("clave", "") == clave.toStdString(), "la clave va por el entorno");
        s.soltar(&evento);
        CHECK(contesta(puerto), "sigue mientras uno lo use");
        s.soltar(&automatizacion);
        CHECK(!contesta(puerto), "se apaga cuando el último lo suelta");
    }

    std::printf(g_failures == 0 ? "test_servidor_opencode: OK\n" : "test_servidor_opencode: %d fallo(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
