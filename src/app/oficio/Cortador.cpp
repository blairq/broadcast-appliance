// src/app/oficio/Cortador.cpp — ver Cortador.hpp
#include "oficio/Cortador.hpp"

#include "comun/Tramos.hpp"
#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <filesystem>

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;
QString decir(const std::string& texto) { return QString::fromStdString(texto); }
QString parcial(const QString& salida) {
    const QFileInfo f(salida);
    return f.dir().filePath(f.completeBaseName() + ".parcial." + f.suffix()); // ffmpeg elige el formato por la extensión
}

/// Corre ffmpeg y lo espera, siempre en el hilo del disco (`fondo_`). Falso si no arrancó, pasó `topeMs`
/// (0: sin tope) o ya no hace falta (`dejar`).
bool correr(QProcess& p, const QString& ffmpeg, const QStringList& a, const std::atomic<bool>& dejar, qint64 topeMs = 0) {
    QElapsedTimer t;
    t.start();
    p.start(ffmpeg, a);
    while (!p.waitForFinished(200) && p.state() != QProcess::NotRunning)
        if (dejar || (topeMs > 0 && t.elapsed() > topeMs)) p.kill();
    return p.error() != QProcess::FailedToStart && p.exitStatus() == QProcess::NormalExit;
}

/// La hora en que termina, leída del último pedazo del archivo (sin recorrerlo); 0 si no se pudo.
double terminaEn(const QString& ffmpeg, const QString& archivo, double cerca, const std::atomic<bool>& dejar) {
    QProcess p;
    if (!correr(p, ffmpeg, {"-nostdin", "-hide_banner", "-loglevel", "error", "-copyts", "-ss", QString::number(cerca, 'f', 3), "-i", archivo,
                            "-map", "0:v:0?", "-map", "0:a:0?", "-c", "copy", "-f", "framecrc", "-"}, dejar, 20000))
        return 0;
    // «#tb pista: 1/1000» y después un renglón por pedazo: pista, dts, pts, largo, …
    QHash<int, double> unidad;
    double fin = 0;
    static const QRegularExpression tb(QStringLiteral("^#tb (\\d+): (\\d+)/(\\d+)"));
    for (const QString& l : QString::fromUtf8(p.readAllStandardOutput()).split('\n')) {
        if (const auto m = tb.match(l); m.hasMatch()) unidad[m.captured(1).toInt()] = m.captured(2).toDouble() / std::max(1.0, m.captured(3).toDouble());
        const QStringList c = l.split(',');
        if (!l.startsWith('#') && c.size() > 4) fin = std::max(fin, (c[2].trimmed().toDouble() + c[3].trimmed().toDouble()) * unidad.value(c[0].trimmed().toInt()));
    }
    return fin;
}

/// Cuánto dura un video, en segundos; 0 si no lo dice (se cortó la luz mientras se escribía).
///
/// Un tramo puede empezar de cero o con un reloj que ya venía andando («start: 147.9»: lo que el programa
/// llevaba abierto antes de grabar). En ese caso, unos escriben como duración el largo y otros la hora en que
/// termina, y mirando los dos números no se sabe cuál es: se mide dónde termina.
double dura(const QString& ffmpeg, const QString& archivo, const std::atomic<bool>& dejar) {
    QProcess p;
    if (!correr(p, ffmpeg, {"-nostdin", "-hide_banner", "-i", archivo}, dejar, 20000)) return 0;
    static const QRegularExpression re(QStringLiteral("Duration: (\\d+):(\\d+):(\\d+\\.\\d+)(?:, start: (\\d+\\.\\d+))?"));
    const auto m = re.match(QString::fromUtf8(p.readAllStandardError()));
    if (!m.hasMatch()) return 0;
    const double d = m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60 + m.captured(3).toDouble(), ini = m.captured(4).toDouble();
    if (ini <= 5) return d;
    const double fin = terminaEn(ffmpeg, archivo, d, dejar);
    return fin > ini ? fin - ini : d; // sin poder medirlo: el largo, como lo escribe la grabación del programa
}

/// Lo que hay que leer para ese rato: un archivo, o la lista de los tramos que lo cubren, con los segundos
/// contados desde ahí.
struct Entrada {
    QString archivo, lista; ///< `lista`: el contenido, si son varios
    qint64 desde = 0, hasta = 0;
};
Entrada entradaPara(const QString& ffmpeg, const QStringList& tramos, qint64 desde, qint64 hasta, const std::atomic<bool>& dejar) {
    if (tramos.size() == 1) return {tramos[0], {}, desde, hasta};
    QStringList lineas;
    double ini = 0, corrido = 0;
    QString primero;
    for (qsizetype i = 0; i < tramos.size(); ++i) {
        const bool ultimo = i + 1 == tramos.size();
        const double d = dura(ffmpeg, tramos[i], dejar);
        const double fin = ini + d;
        if (fin > desde - Cortador::kMargenSeg || ultimo) {
            if (lineas.isEmpty()) corrido = ini, primero = tramos[i], lineas << "ffconcat version 1.0";
            lineas << "file '" + QString(tramos[i]).replace("'", "'\\''") + "'";
            // Sin la del último (se cortó la luz), ffmpeg no salta al principio pedido: alcanza con cualquiera.
            if (d > 0 || ultimo) lineas << "duration " + QString::number(d > 0 ? d : 86400, 'f', 3);
        }
        ini = fin;
        if (hasta > 0 && fin > hasta + Cortador::kMargenSeg) break;
    }
    // Más allá de todo lo grabado no hay nada.
    if (ini > 0 && desde >= ini) return {};
    const qint64 menos = static_cast<qint64>(corrido);
    const bool uno = lineas.filter(QRegularExpression("^file ")).size() == 1;
    return {primero, uno ? QString() : lineas.join('\n') + '\n', desde - menos, hasta > 0 ? hasta - menos : 0};
}

/// Los tramos en un solo formato. Si al terminar se estaba pasando a MP4, o uno no pasó, quedan mezclados: cada
/// formato cuenta el tiempo a su manera y el video unido se corta en la costura. Los que no son .mkv se copian
/// a uno, al lado de `salida` y sin volver a comprimir. Devuelve lo copiado; `error`: no se pudo.
QStringList emparejar(const QString& ffmpeg, Entrada& e, const QString& salida, const std::atomic<bool>& dejar, bool& error) {
    QStringList archivos, copias;
    for (const QString& l : e.lista.split('\n'))
        if (l.startsWith("file '")) archivos << l.mid(6, l.size() - 7).replace("'\\''", "'");
    const auto esMkv = [](const QString& a) { return a.endsWith(".mkv", Qt::CaseInsensitive); };
    if (std::none_of(archivos.begin(), archivos.end(), esMkv)) return copias;
    for (const QString& a : archivos) {
        if (esMkv(a)) continue;
        const QString copia = parcial(salida) + "." + QString::number(copias.size()) + ".mkv";
        copias << copia;
        QProcess p;
        if (!correr(p, ffmpeg, {"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-i", a, "-map", "0:v?", "-map", "0:a?", "-c", "copy", copia}, dejar) ||
            p.exitCode() != 0) {
            error = true;
            break;
        }
        e.lista.replace("file '" + QString(a).replace("'", "'\\''") + "'", "file '" + QString(copia).replace("'", "'\\''") + "'");
    }
    return copias;
}

QJsonObject leerMemoria(const QString& ruta) {
    std::string texto;
    return ba::persist::leerArchivo(std::filesystem::path(ruta.toStdU16String()), texto) ? QJsonDocument::fromJson(QByteArray::fromStdString(texto)).object() : QJsonObject();
}
/// La misma grabación, sea cual sea el tramo y el formato en que esté ahora.
QString claveDe(const QString& archivo) { return decir(tramos::base(QDir::fromNativeSeparators(archivo).toStdString())); }
} // namespace

QStringList tramosDe(const QString& archivo) {
    const std::string ruta = QDir::fromNativeSeparators(archivo).toStdString();
    const QFileInfo f(decir(ruta));
    const auto existente = [&f](const QString& base) {
        for (const QString& ext : {f.suffix(), QStringLiteral("mp4"), QStringLiteral("mov"), QStringLiteral("mkv")})
            if (const QString r = base + "." + ext; QFileInfo(r).isFile()) return r;
        return QString();
    };
    if (tramos::finalDe(ruta) == 0) {
        const QString solo = existente(f.dir().filePath(f.completeBaseName()));
        return solo.isEmpty() ? QStringList() : QStringList{solo};
    }
    const QString base = decir(tramos::base(ruta));
    const int pedido = tramos::numero(ruta);
    QStringList todos;
    for (int n = 0;; ++n) {
        const QString uno = existente(QStringLiteral("%1-%2").arg(base).arg(n, 5, 10, QLatin1Char('0')));
        if (uno.isEmpty()) return n > pedido ? todos : QStringList(); // si falta uno del medio, los segundos ya no dicen nada
        todos << uno;
    }
}

QString nombreDeArchivo(const QString& titulo) {
    QString n;
    for (const QChar c : titulo.simplified())
        if (c.isPrint() && !QStringLiteral("<>:\"/\\|?*").contains(c)) n += c;
    n = n.left(80);
    while (n.endsWith('.') || n.endsWith(' ')) n.chop(1); // Windows no los acepta al final
    while (n.startsWith('.') || n.startsWith(' ')) n.remove(0, 1);
    return n.isEmpty() ? decir(traducir("oficio", "Charla")) : n;
}

QStringList argumentosDeCorte(const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& salida, bool lista) {
    const qint64 desde = std::max<qint64>(0, desdeSeg - Cortador::kMargenSeg);
    QStringList a{"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-ss", QString::number(desde)};
    if (hastaSeg > 0) a << "-to" << QString::number(hastaSeg + Cortador::kMargenSeg);
    if (lista) a << "-f" << "concat" << "-safe" << "0";
    // El primer sonido es el del programa; los demás son los micrófonos sueltos.
    return a << "-i" << archivo << "-map" << "0:v?" << "-map" << "0:a:0?" << "-c" << "copy" << "-avoid_negative_ts" << "make_zero"
             << "-movflags" << "+faststart" << "-f" << "mp4" << salida;
}

QStringList argumentosDeFoto(const QString& archivo, qint64 seg, const QString& salida, bool lista) {
    QStringList a{"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-ss", QString::number(std::max<qint64>(0, seg))};
    if (lista) a << "-f" << "concat" << "-safe" << "0";
    return a << "-i" << archivo << "-map" << "0:v:0" << "-frames:v" << "1" << "-q:v" << "2" << "-update" << "1" << salida;
}

Cortador::Cortador(QString ffmpeg, QObject* parent, QString memoria)
    : QObject(parent), ffmpeg_(std::move(ffmpeg)), memoria_(std::move(memoria)) { fondo_.setMaxThreadCount(1); }

Cortador::~Cortador() {
    dejar_ = true;
    if (proceso_ != nullptr) {
        proceso_->disconnect(this);
        delete proceso_; // lo mata y espera a que suelte el archivo
        fondo_.start([hecho = parcial(cola_.front().salida), lista = cola_.front().lista ? cola_.front().entrada : QString(), prestados = cola_.front().prestados] {
            QFile::remove(hecho);
            for (const QString& x : prestados) QFile::remove(x);
            if (!lista.isEmpty()) QFile::remove(lista);
        });
    }
    fondo_.waitForDone();
}

QString Cortador::cortar(const QString& id, const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& titulo,
                         const QString& carpeta) {
    if (archivo.isEmpty()) return decir(traducir("oficio", "Esa parte no se grabó."));
    if (desdeSeg < 0 || (hastaSeg > 0 && hastaSeg <= desdeSeg)) return decir(traducir("oficio", "El final va después del principio."));
    return encolar({id, archivo, titulo, carpeta, {}, desdeSeg, hastaSeg, {}, false, false});
}

QString Cortador::foto(const QString& id, const QString& archivo, qint64 seg, const QString& titulo, const QString& carpeta) {
    if (archivo.isEmpty() || seg < 0) return decir(traducir("oficio", "Ese momento no se grabó."));
    return encolar({id, archivo, titulo, carpeta, {}, seg, seg + 1, {}, false, true});
}

QString Cortador::encolar(Pedido p) {
    if (ffmpeg_.isEmpty()) return decir(traducir("oficio", "Falta ffmpeg en esta instalación."));
    if (std::any_of(cola_.begin(), cola_.end(), [&](const Pedido& q) { return q.id == p.id; }))
        return decir(traducir("oficio", "Ese video ya se está separando."));
    const QString id = p.id; // `anotar` mira la cola: primero va adentro
    cola_.push_back(std::move(p));
    anotar(id, "espera");
    if (cola_.size() == 1) seguir();
    return {};
}

void Cortador::cancelar() {
    if (cola_.empty()) return;
    while (cola_.size() > 1) {
        trabajos_.remove(cola_.back().id);
        cola_.pop_back();
    }
    cancelado_ = true;
    dejar_ = true;
    if (proceso_ != nullptr) proceso_->kill(); // termina por `finished`
    emit cambio();
}

/// El que sigue: buscar la grabación y un nombre libre para su video.
void Cortador::seguir() {
    if (cola_.empty()) return;
    cancelado_ = false;
    dejar_ = false;
    anotar(cola_.front().id, "cortando");
    fondo_.start([this, archivo = cola_.front().archivo, titulo = cola_.front().titulo, sub = cola_.front().carpeta,
                  desde = cola_.front().desde, hasta = cola_.front().hasta, foto = cola_.front().foto, ffmpeg = ffmpeg_] {
        const QFileInfo f(archivo);
        const QDir carpeta(f.dir().filePath(sub.isEmpty() ? decir(traducir("oficio", "Charlas")) : nombreDeArchivo(sub)));
        QString salida, error;
        bool ya = false;
        Entrada e;
        QStringList prestados;
        const QStringList tramos = tramosDe(archivo);
        if (tramos.isEmpty()) error = decir(traducir("oficio", "No está la grabación: fijate si se movió o si el disco está conectado."));
        else if (e = entradaPara(ffmpeg, tramos, desde, hasta, dejar_); e.archivo.isEmpty()) error = decir(traducir("oficio", "La grabación termina antes de esa parte."));
        else if (!carpeta.mkpath(".")) error = decir(traducir("oficio", "No se puede escribir en la carpeta de la grabación."));
        else {
            const QString nombre = nombreDeArchivo(titulo);
            salida = carpeta.filePath(nombre + (foto ? ".jpg" : ".mp4"));
            ya = foto && QFileInfo(salida).size() > 0;
            for (int n = 2; !foto && QFileInfo::exists(salida); ++n) salida = carpeta.filePath(QStringLiteral("%1 (%2).mp4").arg(nombre).arg(n));
            bool mal = false;
            if (!ya && !e.lista.isEmpty()) prestados = emparejar(ffmpeg, e, salida, dejar_, mal);
            if (mal) error = decir(traducir("oficio", "No se pudo separar el video."));
            else if (!ya && !e.lista.isEmpty()) {
                QFile l(parcial(salida) + ".txt");
                if (l.open(QIODevice::WriteOnly) && l.write(e.lista.toUtf8()) > 0) e.archivo = l.fileName();
                else error = decir(traducir("oficio", "No se puede escribir en la carpeta de la grabación."));
            }
        }
        if (!error.isEmpty() || dejar_)
            for (const QString& x : prestados) QFile::remove(x);
        QMetaObject::invokeMethod(this, [this, salida, error, e, ya, prestados] {
            Pedido& p = cola_.front();
            p.salida = salida, p.entrada = e.archivo, p.lista = !e.lista.isEmpty(), p.desde = e.desde, p.hasta = e.hasta, p.prestados = prestados;
            if (!error.isEmpty() && !cancelado_) terminar({}, error);
            else if (cancelado_) cerrar(decir(traducir("oficio", "Se canceló.")));
            else if (ya) terminar(salida, {});
            else arrancar();
        }, Qt::QueuedConnection);
    });
}

void Cortador::arrancar() {
    const Pedido& p = cola_.front();
    proceso_ = new QProcess(this);
    connect(proceso_, &QProcess::finished, this, [this](int codigo, QProcess::ExitStatus como) {
        const QString dijo = QString::fromUtf8(proceso_->readAllStandardError()).trimmed().section('\n', -1);
        cerrar(cancelado_ ? decir(traducir("oficio", "Se canceló."))
               : como == QProcess::NormalExit && codigo == 0 ? QString()
               : dijo.isEmpty() ? decir(traducir("oficio", "No se pudo separar el video.")) : dijo);
    });
    connect(proceso_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) cerrar(decir(traducir("oficio", "No arrancó ffmpeg."))); // lo demás termina por `finished`
    });
    proceso_->start(ffmpeg_, p.foto ? argumentosDeFoto(p.entrada, p.desde, parcial(p.salida), p.lista)
                                    : argumentosDeCorte(p.entrada, p.desde, p.hasta, parcial(p.salida), p.lista));
}

/// ffmpeg terminó: si salió bien, el video toma su nombre; si no, no queda nada a medio hacer.
void Cortador::cerrar(const QString& error) {
    if (proceso_ != nullptr) proceso_->deleteLater();
    proceso_ = nullptr;
    fondo_.start([this, p = cola_.front(), error, memoria = memoria_] {
        const QString salida = p.salida, hecho = parcial(salida);
        if (p.lista) QFile::remove(p.entrada);
        for (const QString& x : p.prestados) QFile::remove(x);
        const bool bien = error.isEmpty() && QFileInfo(hecho).size() > 0 && QFile::rename(hecho, salida);
        if (!bien) QFile::remove(hecho);
        if (bien && !memoria.isEmpty()) {
            QJsonObject todo = leerMemoria(memoria), de = todo[claveDe(p.archivo)].toObject();
            de[p.id] = salida;
            todo[claveDe(p.archivo)] = de;
            ba::persist::escribir(std::filesystem::path(memoria.toStdU16String()), QJsonDocument(todo).toJson().toStdString());
        }
        const QString que = bien ? QString() : error.isEmpty() ? decir(traducir("oficio", "No se pudo separar el video.")) : error;
        QMetaObject::invokeMethod(this, [this, salida, que] { terminar(salida, que); }, Qt::QueuedConnection);
    });
}

void Cortador::recordar(const QVariantList& partes) {
    // Lo anotado con el mismo id en otro evento no es de este.
    QHash<QString, QString> pedidas;
    bool cambiaron = false;
    for (const QVariant& v : partes) {
        const QVariantMap p = v.toMap();
        const QString id = p.value("id").toString();
        const QString archivo = p.value("archivo", p.value("grabaArchivo")).toString();
        if (id.isEmpty() || archivo.isEmpty() || std::any_of(cola_.begin(), cola_.end(), [&](const Pedido& q) { return q.id == id; })) continue;
        const QVariantMap t = trabajos_.value(id).toMap();
        if (!t.isEmpty() && t.value("archivo").toString() == claveDe(archivo)) continue;
        cambiaron = trabajos_.remove(id) > 0 || cambiaron;
        pedidas[id] = archivo;
    }
    if (cambiaron) emit cambio();
    if (pedidas.isEmpty() || memoria_.isEmpty()) return;
    fondo_.start([this, pedidas, memoria = memoria_] {
        const QJsonObject todo = leerMemoria(memoria);
        QVariantMap hay;
        for (auto it = pedidas.begin(); it != pedidas.end(); ++it) {
            const QString ruta = todo[claveDe(it.value())].toObject()[it.key()].toString();
            if (!ruta.isEmpty() && QFileInfo(ruta).isFile())
                hay[it.key()] = QVariantMap{{"estado", "listo"}, {"ruta", ruta}, {"error", ""}, {"archivo", claveDe(it.value())}};
        }
        if (hay.isEmpty()) return;
        QMetaObject::invokeMethod(this, [this, hay] {
            for (auto it = hay.begin(); it != hay.end(); ++it)
                if (!trabajos_.contains(it.key())) trabajos_[it.key()] = it.value();
            emit cambio();
        }, Qt::QueuedConnection);
    });
}

QString Cortador::carpetaDe(const QString& id) const {
    const QString ruta = trabajos_.value(id).toMap().value("ruta").toString();
    return ruta.isEmpty() ? QString() : QFileInfo(ruta).path();
}

void Cortador::terminar(const QString& ruta, const QString& error) {
    const QString id = cola_.front().id;
    cola_.pop_front();
    if (error.isEmpty()) {
        anotar(id, "listo", ruta);
        emit listo(id, ruta);
    } else {
        anotar(id, "error", {}, error);
    }
    seguir();
}

void Cortador::anotar(const QString& id, const QString& estado, const QString& ruta, const QString& error) {
    // Al terminar ya salió de la cola: queda la grabación que tenía anotada.
    QString archivo = trabajos_.value(id).toMap().value("archivo").toString();
    for (const Pedido& p : cola_)
        if (p.id == id) archivo = claveDe(p.archivo);
    trabajos_[id] = QVariantMap{{"estado", estado}, {"ruta", ruta}, {"error", error}, {"archivo", archivo}};
    emit cambio();
}

} // namespace ba::app::oficio

#include "moc_Cortador.cpp"
