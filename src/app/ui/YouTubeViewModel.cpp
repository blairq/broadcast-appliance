// ============================================================================
// src/app/ui/YouTubeViewModel.cpp — ver YouTubeViewModel.hpp
// ============================================================================

#include "ui/YouTubeViewModel.hpp"
#include "ajustes/Ajustes.hpp"
#include "modulos/Modulos.hpp"
#include "platform/Paths.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QPointer>
#include <QUrl>

#include <algorithm>

#include "arranque/RuntimeConfig.hpp"
#include "ui/AireDeCuentas.hpp"
#include "arranque/AppSettings.hpp"
#include "net/HttpsClient.hpp"
#include "ui/GrabacionesModel.hpp"
#include "ui/ListModels.hpp" // JsonListModel

namespace ba::app {

namespace {

QJsonArray withUid(const QJsonArray& in, const QString& key = "id") {
    QJsonArray out;
    for (const QJsonValue& v : in) {
        QJsonObject o = v.toObject();
        o.insert("uid", o.value(key));
        out.append(o);
    }
    return out;
}

} // namespace

YouTubeViewModel::YouTubeViewModel(AppRuntime& rt, VentanillaMotor& ventanilla, GrabacionesModel& grabaciones, QObject* parent)
    : PlataformaViewModel(parent), rt_(rt), ventanilla_(ventanilla), client_(std::make_unique<YouTubeClient>(
                                    QString::fromStdString((ba::platform::credentialsDir()).string()))),
      videos_(std::make_unique<JsonListModel>(
          QStringList{"uid", "title", "description", "privacy", "publishedAt", "thumb", "views", "likes",
                      "comments", "duration", "url", "live", "uploadStatus"})),
      broadcasts_(std::make_unique<JsonListModel>(
          QStringList{"uid", "title", "description", "status", "privacy", "scheduledStart", "actualStart",
                      "url", "studioUrl", "liveChatId", "thumb", "autoStart"})),
      grabaciones_(grabaciones),
      chat_(std::make_unique<JsonListModel>(
          QStringList{"uid", "author", "text", "publishedAt", "owner", "moderator", "member", "tipo", "cantidad", "monto"})) {
    connect(client_.get(), &YouTubeClient::stateChanged, this, [this]() {
        const QString url = client_->account().value("thumbnail").toString();
        if (!url.isEmpty() && !thumbs_.contains(url)) {
            thumbs_.insert(url, {});
            QPointer<YouTubeViewModel> self(this);
            client_->download(url, [self, url](bool ok, const QByteArray& img) {
                if (!self || !ok) return;
                self->thumbs_.insert(url, "data:image/jpeg;base64," + QString::fromLatin1(img.toBase64()));
                emit self->stateChanged();
            });
        }
        emit stateChanged();
    });
    connect(client_.get(), &YouTubeClient::uploadProgress, this,
            [this](const QString& path, qint64 sent, qint64 total) {
                if (upload_.value("path").toString() != path) return;
                upload_["sent"] = sent;
                upload_["total"] = total;
                emit uploadChanged();
            });
    // Con el módulo apagado, la cuenta queda guardada pero nadie le pregunta nada a la red.
    const bool andar = modulos::prendido("youtube");
    if (andar) QTimer::singleShot(0, client_.get(), &YouTubeClient::stateChanged); // avatar del canal guardado
    chatTimer_.setSingleShot(true);
    connect(&chatTimer_, &QTimer::timeout, this, &YouTubeViewModel::pollChat);
    if (andar && loggedIn()) QTimer::singleShot(1500, this, &YouTubeViewModel::refresh);
}

YouTubeViewModel::~YouTubeViewModel() = default;

QObject* YouTubeViewModel::videos() const { return videos_.get(); }
QObject* YouTubeViewModel::broadcasts() const { return broadcasts_.get(); }
QObject* YouTubeViewModel::recordings() const { return &grabaciones_; }
QObject* YouTubeViewModel::chat() const { return chat_.get(); }

// --- Configuracion y cuenta ------------------------------------------------------------

QJsonObject YouTubeViewModel::estado() const {
    return QJsonObject{{"configured", configured()},
                       {"loggedIn", loggedIn()},
                       {"loginPending", loginPending()},
                       {"clientId", clientId()},
                       {"channel", client_->account()},
                       {"liveBroadcastId", liveBroadcastId_},
                       {"appStreaming", cuentas::transmitiendo(ventanilla_)}, // de la foto
                       {"chatBroadcastId", chatBroadcastId_},
                       {"upload", QJsonObject::fromVariantMap(upload_)}};
}

bool YouTubeViewModel::guardarCredencial(const QVariantMap& v) {
    if (v.contains("clientJson")) return saveClient(v.value("clientJson").toString());
    return saveClient(v.value("clientId").toString().trimmed(), v.value("clientSecret").toString().trimmed());
}

bool YouTubeViewModel::saveClient(const QString& jsonOrId, const QString& secret) {
    QString err;
    if (!client_->saveClient(jsonOrId, secret, err)) {
        avisarError(err);
        return false;
    }
    setError({});
    emit notify(tr("Credenciales de Google guardadas: ahora conecta tu cuenta."), "ok");
    return true;
}

void YouTubeViewModel::clearClient() {
    client_->clearClient();
    videos_->setItems({});
    broadcasts_->setItems({});
}

void YouTubeViewModel::login(Done listo) {
    setError({});
    client_->login([this, listo](bool ok, const QJsonObject& acc, const QString& e) {
        if (!ok) {
            if (e != "Login cancelado.") setError(e);
            if (listo) listo(false, acc, e);
            return;
        }
        emit notify(tr("Conectado a YouTube: %1").arg(acc.value("title").toString()), "ok");
        refresh();
        if (listo) listo(true, acc, {});
    });
}

void YouTubeViewModel::cancelLogin() { client_->cancelLogin(); }

void YouTubeViewModel::logout() {
    setChatBroadcast({});
    client_->logout([this](bool, const QJsonObject&, const QString&) {
        videos_->setItems({});
        broadcasts_->setItems({});
        emit notify(tr("Cuenta de YouTube desconectada."), "info");
    });
}

void YouTubeViewModel::refresh() {
    if (!loggedIn()) return;
    track(true);
    client_->listVideos(50, [this](bool ok, const QJsonObject& d, const QString& e) {
        track(false);
        if (!ok) return setError(e);
        const QJsonArray items = withUid(d.value("items").toArray());
        videos_->setItems(items);
        fetchThumbs(items, videos_.get());
    });
    track(true);
    client_->listBroadcasts([this](bool ok, const QJsonObject& d, const QString& e) {
        track(false);
        if (!ok) return setError(e);
        const QJsonArray items = withUid(d.value("items").toArray());
        broadcasts_->setItems(items);
        fetchThumbs(items, broadcasts_.get());
    });
    refreshRecordings();
}

void YouTubeViewModel::fetchThumbs(const QJsonArray& items, JsonListModel* model) {
    QPointer<YouTubeViewModel> self(this);
    const auto apply = [model](const QHash<QString, QString>& thumbs) {
        QJsonArray cur = model->items();
        bool changed = false;
        for (int i = 0; i < cur.size(); ++i) {
            QJsonObject o = cur[i].toObject();
            const QString data = thumbs.value(o.value("thumbnail").toString());
            if (!data.isEmpty() && o.value("thumb").toString() != data) {
                o.insert("thumb", data);
                cur[i] = o;
                changed = true;
            }
        }
        if (changed) model->setItems(cur);
    };
    apply(thumbs_);
    for (const QJsonValue& v : items) {
        const QString url = v.toObject().value("thumbnail").toString();
        if (url.isEmpty() || thumbs_.contains(url)) continue;
        thumbs_.insert(url, {}); // en camino
        client_->download(url, [self, url, apply](bool ok, const QByteArray& jpeg) {
            if (!self || !ok) return;
            self->thumbs_.insert(url, "data:image/jpeg;base64," + QString::fromLatin1(jpeg.toBase64()));
            apply(self->thumbs_);
        });
    }
}

QString YouTubeViewModel::recordingsDir() const { return grabaciones_.carpeta(); }

void YouTubeViewModel::refreshRecordings() { grabaciones_.refrescar(); }

// --- Videos --------------------------------------------------------------------------------

void YouTubeViewModel::listarVideos(int max, Done done) { client_->listVideos(max, std::move(done)); }

void YouTubeViewModel::listarEventos(Done done) { client_->listBroadcasts(std::move(done)); }

void YouTubeViewModel::cargarCanal(Done done) { client_->loadChannel(std::move(done)); }

void YouTubeViewModel::ingesta(const QString& broadcastId, Done done) {
    client_->ingestion(broadcastId, [done = std::move(done)](bool ok, QJsonObject d, const QString& e) {
        d.remove("key"); // la clave no sale de la app
        done(ok, d, e);
    });
}

void YouTubeViewModel::ponerMiniatura(const QString& videoId, const QString& imagen, Done done) {
    client_->setThumbnail(videoId, imagen, alVolver(std::move(done)));
}

void YouTubeViewModel::updateVideo(const QString& id, const QString& title, const QString& description,
                                   const QString& privacy) {
    updateVideo(id, QJsonObject{{"title", title}, {"description", description}, {"privacy", privacy}},
                [this](bool ok, const QJsonObject&, const QString& e) {
                    if (!ok) return setError(e);
                    emit notify(tr("Video actualizado."), "ok");
                });
}

void YouTubeViewModel::updateVideo(const QString& id, const QJsonObject& cambios, YouTubeClient::Done done) {
    client_->updateVideo(id, cambios, alVolver(std::move(done)));
}

void YouTubeViewModel::deleteVideo(const QString& id) {
    deleteVideo(id, [this](bool ok, const QJsonObject&, const QString& e) {
        if (!ok) return setError(e);
        emit notify(tr("Video borrado de YouTube."), "ok");
    });
}

void YouTubeViewModel::deleteVideo(const QString& id, YouTubeClient::Done done) {
    client_->deleteVideo(id, alVolver(std::move(done)));
}

void YouTubeViewModel::uploadRecording(const QString& path, const QString& title, const QString& description,
                                       const QString& privacy) {
    uploadRecording(path, QJsonObject{{"title", title}, {"description", description}, {"privacy", privacy}},
                    [this](bool ok, const QJsonObject& d, const QString& e) {
                        if (!ok) return setError(e);
                        emit notify(tr("Subido a YouTube: %1").arg(d.value("url").toString()), "ok");
                    });
}

void YouTubeViewModel::uploadRecording(const QString& path, const QJsonObject& meta,
                                       YouTubeClient::Done done) {
    if (!upload_.isEmpty()) return done(false, {}, tr("Ya hay una subida en curso."));
    // Lo privado no lo ve nadie más.
    if (meta.value("privacy").toString("private") != "private")
        if (const QString porQue = grabaciones_.porQueNoSubir(path); !porQue.isEmpty()) return done(false, {}, porQue);
    upload_ = QVariantMap{{"path", path},
                          {"title", meta.value("title").toString(QFileInfo(path).completeBaseName())},
                          {"sent", 0},
                          {"total", QFileInfo(path).size()}};
    emit uploadChanged();
    client_->uploadVideo(path, meta, [this, path, done](bool ok, const QJsonObject& d, const QString& e) {
        upload_.clear();
        emit uploadChanged();
        if (ok) {
            refresh();
            emit videoSubido(path, d.value("url").toString());
        }
        done(ok, d, e);
    });
}

// --- En vivo -------------------------------------------------------------------------------

void YouTubeViewModel::createBroadcast(const QString& title, const QString& description,
                                       const QString& privacy, const QString& latency) {
    createBroadcast(
        QJsonObject{{"title", title}, {"description", description}, {"privacy", privacy}, {"latency", latency}},
        [this](bool ok, const QJsonObject& d, const QString& e) {
            if (!ok) return setError(e);
            emit notify(tr("Evento creado: %1").arg(d.value("url").toString()), "ok");
        });
}

void YouTubeViewModel::createBroadcast(const QJsonObject& datos, YouTubeClient::Done done) {
    client_->createBroadcast(datos, alVolver(std::move(done)));
}

void YouTubeViewModel::updateBroadcast(const QString& id, const QJsonObject& cambios, YouTubeClient::Done done) {
    client_->updateBroadcast(id, cambios, alVolver(std::move(done)));
}

void YouTubeViewModel::transition(const QString& id, const QString& estado, YouTubeClient::Done done) {
    client_->transition(id, estado, alVolver(std::move(done)));
}

void YouTubeViewModel::goLive(const QString& broadcastId) {
    goLive(broadcastId, [this](bool ok, const QJsonObject&, const QString& e) {
        if (!ok) return setError(e);
        emit notify(tr("Transmitiendo a YouTube. El evento pasa a en vivo cuando YouTube recibe la señal."),
                    "ok");
    });
}

void YouTubeViewModel::goLive(const QString& broadcastId, YouTubeClient::Done done) {
    if (cuentas::transmitiendo(ventanilla_)) {
        return done(false, {},
                    broadcastId == liveBroadcastId_
                        ? tr("Ya se esta transmitiendo a este evento.")
                        : tr("La app ya está transmitiendo: cortá esa transmisión primero."));
    }
    track(true);
    QPointer<YouTubeViewModel> self(this);
    client_->ingestion(broadcastId, [self, broadcastId, done](bool ok, const QJsonObject& ing,
                                                              const QString& e) {
        if (!self) return;
        self->track(false);
        if (!ok) return done(false, {}, e);
        const QString url = ing.value("url").toString();
        const QString key = ing.value("key").toString();
        if (url.isEmpty() || key.isEmpty())
            return done(false, {}, tr("YouTube no entrego servidor o clave de ingesta."));
        // Servidor y clave SOLO en memoria (la politica del appliance). Lo sigue cuando el
        // motor contesta.
        cuentas::transmitir(self->ventanilla_, self->rt_, self, url.toStdString(), key.toStdString(),
                            [self, broadcastId, url, done](const std::string& error) {
                                if (self) self->alSalir(broadcastId, url, error, done);
                            });
    });
}

void YouTubeViewModel::alSalir(const QString& broadcastId, const QString& url, const std::string& error,
                               const YouTubeClient::Done& done) {
    if (!error.empty())
        return done(false, {}, tr("La app no pudo empezar a transmitir: %1").arg(QString::fromStdString(error)));
    {
        QPointer<YouTubeViewModel> self(this); // lo siguen pidiendo después (la espera del «en vivo»)
        self->liveBroadcastId_ = broadcastId;
        self->setChatBroadcast(broadcastId);
        emit self->stateChanged();
        emit self->vivo(QVariantMap{{"plataforma", "youtube"},
                                    {"id", broadcastId},
                                    {"url", "https://youtu.be/" + broadcastId},
                                    {"estudio", "https://studio.youtube.com/video/" + broadcastId + "/livestreaming"}});
        done(true,
             QJsonObject{{"broadcastId", broadcastId},
                         {"server", url},
                         {"url", "https://youtu.be/" + broadcastId},
                         {"studioUrl", "https://studio.youtube.com/video/" + broadcastId + "/livestreaming"}},
             {});
        // Eventos sin inicio automatico: cuando YouTube ya recibe la señal, se
        // los pasa a "en vivo" (hasta ~90 s de espera).
        auto tries = std::make_shared<int>(0);
        auto check = std::make_shared<std::function<void()>>();
        *check = [self, broadcastId, tries, check]() {
            if (!self || self->liveBroadcastId_ != broadcastId || ++*tries > 18) {
                *check = nullptr;
                return;
            }
            QUrlQuery q;
            q.addQueryItem("part", "status,contentDetails");
            q.addQueryItem("id", broadcastId);
            self->client_->api(
                "GET", "/liveBroadcasts", q, {},
                [self, broadcastId, check](bool ok2, const QJsonObject& d, const QString&) {
                    if (!self || !*check) return;
                    const QJsonObject b = d.value("items").toArray().at(0).toObject();
                    const QString life = b.value("status").toObject().value("lifeCycleStatus").toString();
                    const bool autoStart =
                        b.value("contentDetails").toObject().value("enableAutoStart").toBool(true);
                    if (ok2 && (life == "live" || life == "complete" || autoStart)) {
                        self->refresh();
                        *check = nullptr;
                        return;
                    }
                    self->client_->ingestion(
                        broadcastId,
                        [self, broadcastId, check](bool ok3, const QJsonObject& ing2, const QString&) {
                            if (!self || !*check) return;
                            if (ok3 && ing2.value("streamStatus").toString() == "active") {
                                self->client_->transition(broadcastId, "live",
                                                          [self](bool, const QJsonObject&, const QString&) {
                                                              if (self) self->refresh();
                                                          });
                                *check = nullptr;
                                return;
                            }
                            QTimer::singleShot(5000, self, [check]() {
                                if (*check) (*check)();
                            });
                        });
                });
        };
        QTimer::singleShot(5000, self, [check]() {
            if (*check) (*check)();
        });
    }
}

void YouTubeViewModel::endBroadcast(const QString& broadcastId) {
    endBroadcast(broadcastId, [this](bool ok, const QJsonObject&, const QString& e) {
        if (!ok) return setError(e);
        emit notify(tr("Evento terminado en YouTube."), "ok");
    });
}

void YouTubeViewModel::endBroadcast(const QString& broadcastId, YouTubeClient::Done done) {
    if (broadcastId == liveBroadcastId_) {
        cuentas::cortar(ventanilla_, rt_);
        liveBroadcastId_.clear();
        emit stateChanged();
    }
    track(true);
    client_->transition(broadcastId, "complete",
                        [this, done](bool ok, const QJsonObject& d, const QString& e) {
                            track(false);
                            refresh();
                            done(ok, d, e);
                        });
}

void YouTubeViewModel::deleteBroadcast(const QString& broadcastId) {
    deleteBroadcast(broadcastId, [this](bool ok, const QJsonObject&, const QString& e) {
        if (!ok) return setError(e);
        emit notify(tr("Evento borrado."), "ok");
    });
}

void YouTubeViewModel::deleteBroadcast(const QString& broadcastId, YouTubeClient::Done done) {
    client_->deleteBroadcast(broadcastId, alVolver(std::move(done)));
}

// --- Chat -------------------------------------------------------------------------------------

void YouTubeViewModel::setChatBroadcast(const QString& broadcastId) {
    if (broadcastId == chatBroadcastId_) return;
    chatBroadcastId_ = broadcastId;
    liveChatId_.clear();
    chatPageToken_.clear();
    chatItems_ = {};
    chat_->setItems({});
    chatTimer_.stop();
    emit chatChanged();
    if (!broadcastId.isEmpty()) QTimer::singleShot(0, this, &YouTubeViewModel::pollChat);
}

void YouTubeViewModel::pollChat() {
    if (chatBroadcastId_.isEmpty() || !loggedIn() || chatInFlight_) return;
    chatInFlight_ = true;
    const QString forBroadcast = chatBroadcastId_;
    QPointer<YouTubeViewModel> self(this);
    const auto fetch = [self, forBroadcast]() {
        self->client_->chatMessages(
            self->liveChatId_, self->chatPageToken_,
            [self, forBroadcast](bool ok, const QJsonObject& d, const QString& e) {
                if (!self) return;
                self->chatInFlight_ = false;
                if (forBroadcast != self->chatBroadcastId_) return; // cambio mientras tanto
                if (!ok) {
                    // Chat terminado o deshabilitado: se deja de leer.
                    if (e.contains("ended", Qt::CaseInsensitive) ||
                        e.contains("disabled", Qt::CaseInsensitive) ||
                        e.contains("NotFound", Qt::CaseInsensitive)) {
                        emit self->notify(tr("YouTube: el chat de ese evento no esta disponible (%1)").arg(e),
                                          "warn");
                        return;
                    }
                    self->chatTimer_.start(ba::ajustes::sAMs("chat.reintentoS", 15));
                    return;
                }
                self->chatPageToken_ = d.value("nextPageToken").toString();
                const QJsonArray fresh = d.value("items").toArray();
                const bool saco = self->sacarDelChat(d.value("borrados").toArray(), d.value("suspendidos").toArray());
                if (!fresh.isEmpty() || saco) {
                    for (const QJsonValue& v : fresh)
                        self->chatItems_.append(v);
                    while (self->chatItems_.size() > ba::ajustes::entero("chat.historial", 300))
                        self->chatItems_.removeFirst();
                    self->chat_->setItems(withUid(self->chatItems_));
                    emit self->chatChanged();
                }
                // Cada lectura cuesta cuota: nunca mas seguido de 6 s.
                self->chatTimer_.start(std::max(6000, d.value("pollingIntervalMillis").toInt(6000)));
            });
    };
    if (!liveChatId_.isEmpty()) {
        fetch();
        return;
    }
    QUrlQuery q;
    q.addQueryItem("part", "snippet");
    q.addQueryItem("id", forBroadcast);
    client_->api("GET", "/liveBroadcasts", q, {},
                 [self, forBroadcast, fetch](bool ok, const QJsonObject& d, const QString& e) {
                     if (!self) return;
                     if (!ok || forBroadcast != self->chatBroadcastId_) {
                         self->chatInFlight_ = false;
                         if (!ok) self->setError(e);
                         return;
                     }
                     self->liveChatId_ = d.value("items")
                                             .toArray()
                                             .at(0)
                                             .toObject()
                                             .value("snippet")
                                             .toObject()
                                             .value("liveChatId")
                                             .toString();
                     if (self->liveChatId_.isEmpty()) {
                         self->chatInFlight_ = false;
                         emit self->notify(
                             tr("YouTube: ese evento no tiene chat (todavía no empezó o está deshabilitado)."),
                             "warn");
                         self->chatTimer_.start(ba::ajustes::sAMs("chat.sinChatS", 20));
                         return;
                     }
                     fetch();
                 });
}

bool YouTubeViewModel::sacarDelChat(const QJsonArray& ids, const QJsonArray& cuentas) {
    if (ids.isEmpty() && cuentas.isEmpty()) return false;
    const qsizetype habia = chatItems_.size();
    for (qsizetype i = chatItems_.size(); i-- > 0;) {
        const QJsonObject m = chatItems_.at(i).toObject();
        if (ids.contains(m.value("id")) || (!m.value("cuenta").toString().isEmpty() && cuentas.contains(m.value("cuenta")))) chatItems_.removeAt(i);
    }
    return chatItems_.size() != habia;
}

void YouTubeViewModel::borrarMensaje(const QString& id, std::function<void(const QString&)> listo) {
    client_->chatBorrar(id, [listo](bool ok, const QJsonObject&, const QString& e) { listo(ok ? QString() : e); });
}
void YouTubeViewModel::suspender(const QString& cuenta, int segundos, std::function<void(const QString&)> listo) {
    if (liveChatId_.isEmpty()) return listo(tr("El chat de YouTube no está abierto."));
    client_->chatSuspender(liveChatId_, cuenta, segundos, [listo](bool ok, const QJsonObject&, const QString& e) { listo(ok ? QString() : e); });
}

void YouTubeViewModel::sendChat(const QString& text) {
    if (liveChatId_.isEmpty() || text.trimmed().isEmpty()) return;
    client_->chatSend(liveChatId_, text.trimmed(), [this](bool ok, const QJsonObject&, const QString& e) {
        if (!ok) return setError(e);
        chatTimer_.start(500); // que aparezca pronto
    });
}

} // namespace ba::app

#include "moc_YouTubeViewModel.cpp"
