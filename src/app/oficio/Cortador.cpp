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

Cortador::Cortador(QString ffmpeg, QObject* parent) : QObject(parent), ffmpeg_(std::move(ffmpeg)) {}

Cortador::~Cortador() {
    if (proceso_ == nullptr) return;
    proceso_->disconnect(this);
    proceso_->kill();
    proceso_->waitForFinished(2000);
    QFile::remove(parcial(cola_.front().salida));
}

QString Cortador::cortar(const QString& id, const QString& archivo, qint64 desdeSeg, qint64 hastaSeg, const QString& titulo) {
    if (ffmpeg_.isEmpty()) return decir(traducir("oficio", "Falta ffmpeg en esta instalación."));
    const QFileInfo f(archivo);
    if (archivo.isEmpty() || !f.isFile()) return decir(traducir("oficio", "No está la grabación de esa charla: fijate si se movió o si el disco está conectado."));
    if (desdeSeg < 0 || (hastaSeg > 0 && hastaSeg <= desdeSeg)) return decir(traducir("oficio", "El final va después del principio."));
    if (std::any_of(cola_.begin(), cola_.end(), [&](const Pedido& p) { return p.id == id; })) return decir(traducir("oficio", "Ese video ya se está separando."));
    QDir carpeta(f.dir().filePath(decir(traducir("oficio", "Charlas"))));
    if (!carpeta.mkpath(".")) return decir(traducir("oficio", "No se puede escribir en la carpeta de la grabación."));
    const QString nombre = nombreDeArchivo(titulo);
    const auto ocupado = [&](const QString& ruta) {
        return QFileInfo::exists(ruta) || std::any_of(cola_.begin(), cola_.end(), [&](const Pedido& p) { return p.salida == ruta; });
    };
    QString salida = carpeta.filePath(nombre + "." + f.suffix());
    for (int n = 2; ocupado(salida); ++n) salida = carpeta.filePath(QStringLiteral("%1 (%2).%3").arg(nombre).arg(n).arg(f.suffix()));
    cola_.push_back({id, f.absoluteFilePath(), salida, desdeSeg, hastaSeg});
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
    if (proceso_ != nullptr) proceso_->kill(); // termina por `finished`, con su error
    emit cambio();
}

void Cortador::seguir() {
    if (cola_.empty()) return;
    const Pedido& p = cola_.front();
    anotar(p.id, "cortando");
    proceso_ = new QProcess(this);
    connect(proceso_, &QProcess::finished, this, [this](int codigo, QProcess::ExitStatus como) {
        const QString dijo = QString::fromUtf8(proceso_->readAllStandardError()).trimmed();
        terminar(como != QProcess::NormalExit ? decir(traducir("oficio", "Se canceló.")) : codigo == 0 ? QString() : dijo.isEmpty() ? decir(traducir("oficio", "No se pudo separar el video.")) : dijo.section('\n', -1));
    });
    connect(proceso_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) terminar(decir(traducir("oficio", "No arrancó ffmpeg."))); // lo demás termina por `finished`
    });
    proceso_->start(ffmpeg_, argumentosDeCorte(p.archivo, p.desde, p.hasta, parcial(p.salida)));
}

void Cortador::terminar(const QString& error) {
    const Pedido p = cola_.front();
    cola_.pop_front();
    proceso_->deleteLater();
    proceso_ = nullptr;
    const QString hecho = parcial(p.salida);
    const bool bien = error.isEmpty() && QFileInfo(hecho).size() > 0 && QFile::rename(hecho, p.salida);
    if (!bien) QFile::remove(hecho);
    anotar(p.id, bien ? "listo" : "error", bien ? p.salida : QString(), bien ? QString() : error.isEmpty() ? decir(traducir("oficio", "No se pudo separar el video.")) : error);
    if (bien) emit listo(p.id, p.salida);
    seguir();
}

void Cortador::anotar(const QString& id, const QString& estado, const QString& ruta, const QString& error) {
    trabajos_[id] = QVariantMap{{"estado", estado}, {"ruta", ruta}, {"error", error}};
    emit cambio();
}

} // namespace ba::app::oficio

#include "moc_Cortador.cpp"
