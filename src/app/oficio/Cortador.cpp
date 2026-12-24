// src/app/oficio/Cortador.cpp — ver Cortador.hpp
#include "oficio/Cortador.hpp"

#include "i18n/I18nTexto.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace ba::app::oficio {
namespace {
using ba::i18n::traducir;
QString decir(const std::string& texto) { return QString::fromStdString(texto); }
QString parcial(const QString& salida) {
    const QFileInfo f(salida);
    return f.dir().filePath(f.completeBaseName() + ".parcial." + f.suffix()); // ffmpeg elige el formato por la extensión
}
} // namespace

QString nombreDeArchivo(const QString& titulo) {
    QString n;
    for (const QChar c : titulo.simplified())
        if (c.isPrint() && !QStringLiteral("<>:\"/\\|?*").contains(c)) n += c;
    n = n.left(80);
    while (n.endsWith('.') || n.endsWith(' ')) n.chop(1); // Windows no los acepta al final
    while (n.startsWith('.') || n.startsWith(' ')) n.remove(0, 1);
    return n.isEmpty() ? decir(traducir("oficio", "Charla")) : n;
}

QStringList argumentosDeCorte(const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& salida) {
    const qint64 desde = std::max<qint64>(0, desdeSeg - Cortador::kMargenSeg);
    QStringList a{"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-ss", QString::number(desde)};
    if (hastaSeg > 0) a << "-to" << QString::number(hastaSeg + Cortador::kMargenSeg);
    return a << "-i" << archivo << "-map" << "0:v?" << "-map" << "0:a?" << "-c" << "copy" << "-avoid_negative_ts" << "make_zero" << salida;
}

QStringList argumentosDeFoto(const QString& archivo, qint64 seg, const QString& salida) {
    return {"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-ss", QString::number(std::max<qint64>(0, seg)), "-i", archivo,
            "-map", "0:v:0", "-frames:v", "1", "-q:v", "2", "-update", "1", salida};
}

Cortador::Cortador(QString ffmpeg, QObject* parent) : QObject(parent), ffmpeg_(std::move(ffmpeg)) { fondo_.setMaxThreadCount(1); }

Cortador::~Cortador() {
    if (proceso_ != nullptr) {
        proceso_->disconnect(this);
        delete proceso_; // lo mata y espera a que suelte el archivo
        fondo_.start([hecho = parcial(cola_.front().salida)] { QFile::remove(hecho); });
    }
    fondo_.waitForDone();
}

QString Cortador::cortar(const QString& id, const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& titulo,
                         const QString& carpeta) {
    if (archivo.isEmpty()) return decir(traducir("oficio", "Esa charla no se grabó."));
    if (desdeSeg < 0 || (hastaSeg > 0 && hastaSeg <= desdeSeg)) return decir(traducir("oficio", "El final va después del principio."));
    return encolar({id, archivo, titulo, carpeta, {}, desdeSeg, hastaSeg, false});
}

QString Cortador::foto(const QString& id, const QString& archivo, qint64 seg, const QString& titulo, const QString& carpeta) {
    if (archivo.isEmpty() || seg < 0) return decir(traducir("oficio", "Ese momento no se grabó."));
    return encolar({id, archivo, titulo, carpeta, {}, seg, 0, true});
}

QString Cortador::encolar(Pedido p) {
    if (ffmpeg_.isEmpty()) return decir(traducir("oficio", "Falta ffmpeg en esta instalación."));
    if (std::any_of(cola_.begin(), cola_.end(), [&](const Pedido& q) { return q.id == p.id; }))
        return decir(traducir("oficio", "Ese video ya se está separando."));
    anotar(p.id, "espera");
    cola_.push_back(std::move(p));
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
    if (proceso_ != nullptr) proceso_->kill(); // termina por `finished`
    emit cambio();
}

/// El que sigue: buscar la grabación y un nombre libre para su video.
void Cortador::seguir() {
    if (cola_.empty()) return;
    cancelado_ = false;
    anotar(cola_.front().id, "cortando");
    fondo_.start([this, archivo = cola_.front().archivo, titulo = cola_.front().titulo, sub = cola_.front().carpeta, foto = cola_.front().foto] {
        const QFileInfo f(archivo);
        const QDir carpeta(f.dir().filePath(sub.isEmpty() ? decir(traducir("oficio", "Charlas")) : nombreDeArchivo(sub)));
        QString salida, error;
        bool ya = false;
        if (!f.isFile()) error = decir(traducir("oficio", "No está la grabación de esa charla: fijate si se movió o si el disco está conectado."));
        else if (!carpeta.mkpath(".")) error = decir(traducir("oficio", "No se puede escribir en la carpeta de la grabación."));
        else {
            const QString nombre = nombreDeArchivo(titulo);
            salida = carpeta.filePath(nombre + "." + (foto ? QStringLiteral("jpg") : f.suffix()));
            ya = foto && QFileInfo(salida).size() > 0;
            for (int n = 2; !ya && QFileInfo::exists(salida); ++n) salida = carpeta.filePath(QStringLiteral("%1 (%2).%3").arg(nombre).arg(n).arg(f.suffix()));
        }
        QMetaObject::invokeMethod(this, [this, salida, error, ya] {
            cola_.front().salida = salida;
            if (!error.isEmpty()) terminar({}, error);
            else if (cancelado_) terminar({}, decir(traducir("oficio", "Se canceló.")));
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
    proceso_->start(ffmpeg_, p.foto ? argumentosDeFoto(p.archivo, p.desde, parcial(p.salida)) : argumentosDeCorte(p.archivo, p.desde, p.hasta, parcial(p.salida)));
}

/// ffmpeg terminó: si salió bien, el video toma su nombre; si no, no queda nada a medio hacer.
void Cortador::cerrar(const QString& error) {
    proceso_->deleteLater();
    proceso_ = nullptr;
    fondo_.start([this, salida = cola_.front().salida, error] {
        const QString hecho = parcial(salida);
        const bool bien = error.isEmpty() && QFileInfo(hecho).size() > 0 && QFile::rename(hecho, salida);
        if (!bien) QFile::remove(hecho);
        const QString que = bien ? QString() : error.isEmpty() ? decir(traducir("oficio", "No se pudo separar el video.")) : error;
        QMetaObject::invokeMethod(this, [this, salida, que] { terminar(salida, que); }, Qt::QueuedConnection);
    });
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
    trabajos_[id] = QVariantMap{{"estado", estado}, {"ruta", ruta}, {"error", error}};
    emit cambio();
}

} // namespace ba::app::oficio

#include "moc_Cortador.cpp"
