// src/app/ui/AlarmasViewModel.cpp — ver el .hpp

#include "ui/AlarmasViewModel.hpp"

#include "agent/AlarmaSonora.hpp"
#include "agent/EntradasAlarmas.hpp"
#include "agent/FlujosTexto.hpp"
#include "arranque/RuntimeMotor.hpp"
#include "arranque/EnergiaAire.hpp"
#include "audio/LoudnessPrograma.hpp"
#include "diag/VigiaBucle.hpp"
#include "emision/TurnoMotor.hpp"
#include "emision/AvisoFueraDeUi.hpp"
#include "emision/VentanillaMotor.hpp"
#include "i18n/I18nTexto.hpp"
#include "ui/ChatOverlayRenderer.hpp"
#include "ui/ConferenceClient.hpp"
#include "ui/ConferenceViewModel.hpp"
#include "ui/ListModels.hpp"
#include "ui/RecursosViewModel.hpp"
#include "video/VideoGrafos.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QQmlEngine>

#include <algorithm>
#include <map>
#include <memory>
#include <mutex>

namespace ba::app {

using json = nlohmann::json;

AlarmasViewModel::AlarmasViewModel(Fuentes f, QObject* parent)
    : QObject(parent),
      entradas_(std::make_unique<agent::EntradasAlarmas>(deLaInterfaz(f), directas(f, quieto_), sinLaInterfaz(),
                                                         // El latido de la interfaz: el vigía de su bucle
                                                         // (ui/VigiaInterfaz) da una vuelta cada 50 ms.
                                                         []() { return diag::VigiaBucle::interfaz().edadMs(); })),
      sonido_(std::make_unique<agent::AlarmaSonora>(f.rt.dataRoot())) {
    entradas_->refrescar();
    // Lo de la interfaz que lee el vigía se copia cuando cambia (nada de releerlo con un reloj).
    // La foto de la sala NO: es directa (la arma el lector de la sala en su hilo; antes, cada
    // foto se pasaba a JSON y de vuelta en el hilo de la interfaz para copiarla acá).
    auto* chatSala = static_cast<JsonListModel*>(f.sala.chat());
    connect(chatSala, &QAbstractItemModel::modelReset, this, &AlarmasViewModel::fotoCambio);
    connect(chatSala, &QAbstractItemModel::rowsInserted, this, &AlarmasViewModel::fotoCambio);
    connect(chatSala, &QAbstractItemModel::rowsRemoved, this, &AlarmasViewModel::fotoCambio);
    connect(chatSala, &QAbstractItemModel::dataChanged, this, &AlarmasViewModel::fotoCambio);
    connect(&f.chat, &ChatOverlayRenderer::mensajesCambio, this, &AlarmasViewModel::fotoCambio);
    motor_ = std::make_unique<agent::AlertEngine>(entradas_->paraElVigia(),
                                                  (f.rt.dataRoot() / "Config" / "alertas.json").string());
    // Los notificadores, en el hilo del vigía (conexión directa): salen aunque la interfaz
    // no ande. Lo demás, en la interfaz (este objeto vive en ella: la conexión es encolada).
    connect(motor_.get(), &agent::AlertEngine::fired, motor_.get(), [this](const json& ev) { enHiloDelVigia(ev); },
            Qt::DirectConnection);
    connect(motor_.get(), &agent::AlertEngine::fired, this, [this](const json& ev) { enLaInterfaz(ev); });
    connect(motor_.get(), &agent::AlertEngine::resuelta, motor_.get(), [this](const json& ev) { resueltaEnHiloDelVigia(ev); },
            Qt::DirectConnection);
    connect(motor_.get(), &agent::AlertEngine::resuelta, this, [this](const json& ev) { resueltaEnLaInterfaz(ev); });
    // La vista se entera por el modelo.
    connect(motor_.get(), &agent::AlertEngine::alarmasCambio, this, &AlarmasViewModel::releer);
    releer();
    motor_->start(250);
}

AlarmasViewModel::~AlarmasViewModel() = default;

agent::AlertInputs AlarmasViewModel::deLaInterfaz(const Fuentes& f) {
    agent::AlertInputs in;
    // (El audio de cada entrada, los medios y la foto de la sala van directos: abajo.)
    in.chat = [c = &f.chat]() {
        std::vector<json> out;
        for (const auto& m : c->collect())
            out.push_back({{"key", m.key.toStdString()},
                           {"platform", m.source.toStdString()},
                           {"author", m.author.toStdString()},
                           {"text", m.text.toStdString()}});
        return out;
    };
    // Las salidas de texto (voz a texto con nombre): las últimas frases.
    in.textos = [flujos = f.flujos]() {
        std::vector<json> out;
        agent::FlujosTexto* fl = flujos ? flujos() : nullptr;
        if (fl == nullptr) return out;
        const std::uint64_t ultimo = fl->ultimoSeq();
        for (const auto& x : fl->desde(ultimo > 50 ? ultimo - 50 : 0))
            out.push_back({{"key", std::to_string(x.seq)},
                           {"flujo", x.flujo.toStdString()},
                           {"texto", x.texto.toStdString()},
                           {"origen", x.origen.toStdString()}});
        return out;
    };
    in.roomChat = [s = &f.sala]() {
        return json::parse(
            QJsonDocument(static_cast<JsonListModel*>(s->chat())->items()).toJson(QJsonDocument::Compact).toStdString(),
            nullptr, false);
    };
    return in;
}

agent::AlertInputs AlarmasViewModel::directas(const Fuentes& f, std::shared_ptr<agent::QuietoAProposito> quieto) {
    agent::AlertInputs directas;
    AppRuntime& rt = f.rt;
    // Lo que se lee del motor desde cualquier hilo (los picos, la foto de las salidas, el
    // programa en imagen, el loudness): el vigía corre en el plano de control.
    ApiMotor& motor = rt.motorEntreHilos();
    // Cada entrada de audio (el silencio y la saturación de cada micrófono) y la mezcla del
    // programa (lo que sale): de lo que el motor ya publicó (la foto del dueño, con el mute
    // de la por omisión, y el canal de niveles), sin la interfaz: con ella trabada, siguen.
    directas.audio = [&rt, &motor, quieto]() {
        std::vector<agent::AlertInputs::Audio> out;
        // Callado a propósito (un cuarto intermedio, el negro con sonido): no es una falla.
        // En una pausa tampoco: se cierran los micrófonos, y puede no haber música.
        bool callado = quieto->activo();
        if (const std::shared_ptr<const FotoMotor> f = rt.ultimaFoto()) {
            for (const FotoMotor::CanalAudio& c : f->mezcla.canales)
                out.push_back({c.nombre, rt.niveles().picoEntrada(c.nombre), f->mezcla.mudo(c.nombre)});
            // La primera es la de fábrica: la que mide `picoProgramaVigiaDb`.
            if (!f->salidas.empty()) {
                const json& p = f->salidas.front().placa;
                callado = callado || (p.value("ftb", false) && p.value("ftb_audio", false)) || (p.value("placa", false) && p.value("placa_audio", false));
            }
        }
        out.push_back({"Programa", motor.picoProgramaVigiaDb(), callado});
        return out;
    };
    // La foto de la sala: la última que leyó y armó el lector de eventos de la sala en su hilo
    // (ConferenceClient::fotoSalaJson: una vez por foto, sin I/O ni la interfaz). Sin B, {}.
    directas.room = []() {
        const std::shared_ptr<const json> j = ConferenceClient::fotoSalaJson();
        return j && j->is_object() ? *j : json::object();
    };
    directas.roomNumero = []() { return ConferenceClient::fotoSalaNumero(); };
    // Los medios que suenan y cuánto les queda (la parte Medidas de la foto del dueño).
    directas.media = [&rt]() {
        std::vector<agent::AlertInputs::Media> out;
        if (const std::shared_ptr<const FotoMotor> f = rt.ultimaFoto())
            for (const auto& m : f->medios)
                out.push_back({m.value("fuente", std::string()), m.value("estado", std::string()),
                               m.value("duracion_ms", std::int64_t{0}), m.value("tiempo_ms", std::int64_t{0})});
        return out;
    };
    // De la foto de las salidas que publica el hilo de salidas del motor (no de status(),
    // que recorre las salidas de la interfaz).
    directas.status = [&rt, &motor]() {
        const json fo = motor.fotoSalidas();
        const json t = fo.value("principal", json::object());
        agent::AlertInputs::Status a;
        a.streaming = t.value("andando", false);
        a.droppedFrames = t.value("perdidos", 0);
        a.totalFrames = t.value("cuadros", 0);
        a.reconnecting = t.value("reconectando", false);
        a.recording = fo.value("grabacion", json::object()).value("activa", false);
        a.grabacionPedida = !rt.recordStopWanted();
        a.transmisionPedida = !rt.streamStopWanted();
        const json salidas = fo.value("salidas", json::object()); // con nombre: UB si no
        for (const auto& [id, x] : salidas.items())
            if (x.value("grabacion", json::object()).value("caida", false)) a.grabacionesCaidas.push_back(id);
        if (const std::shared_ptr<const FotoMotor> f = rt.ultimaFoto()) {
            const json extras = fo.value("extras", json::object());
            for (const json& d : f->destinos) {
                const std::string id = d.value("id", std::string());
                if (extras.contains(id) && extras[id].value("reconectando", false)) a.destinosCaidos.push_back(d.value("nombre", id));
            }
        }
        return a;
    };
    directas.recursos = [recursos = f.recursos]() {
        RecursosViewModel* r = recursos ? recursos() : nullptr;
        return r != nullptr ? r->muestreador().niveles() : json::object();
    };
    directas.persistencia = [&rt]() { return rt.avisosPersistencia(); };
    // El programa de cada salida en imagen, con si sale (transmite o graba): cada una suena
    // por su lado. Arriba, el de la por omisión.
    directas.programaVideo = [&rt, &motor, quieto]() {
        const auto v = motor.programaVideo();
        json out{{"valido", v.valido}, {"luma", v.luma}, {"quieto_s", v.quietoSeg}, {"salidas", json::array()}};
        const json fo = motor.fotoSalidas().value("salidas", json::object());
        // Tapado a propósito (el negro, una placa quieta): ni está en negro por una falla ni se congeló.
        const std::shared_ptr<const FotoMotor> foto = rt.ultimaFoto();
        const auto tapada = [&foto](const std::string& id) {
            if (!foto) return false;
            const auto s = std::find_if(foto->salidas.begin(), foto->salidas.end(), [&id](const FotoMotor::Salida& x) { return x.id == id; });
            return s != foto->salidas.end() && (s->placa.value("ftb", false) || s->placa.value("placa", false));
        };
        for (const json& s : rt.salidasPublicadas()) {
            const std::string id = s.value("id", std::string());
            const auto pv = motor.programaVideo(id);
            const json f = fo.value(id, json::object());
            const bool sale = f.value("principal", json::object()).value("andando", false) ||
                              f.value("grabacion", json::object()).value("activa", false);
            out["salidas"].push_back({{"id", id},
                                      {"nombre", s.value("nombre", id)},
                                      {"por_omision", s.value("por_omision", false)},
                                      {"valido", pv.valido && !tapada(id)},
                                      {"luma", pv.luma},
                                      {"quieto_s", pv.quietoSeg},
                                      {"sale", sale}});
        }
        return quieto->aplicar(std::move(out), QDateTime::currentMSecsSinceEpoch());
    };
    // Señal de cada entrada de video (las de GStreamer: cuadros que llegan), directa del
    // grafo de video, que es del dueño del motor como este hilo: la alarma sale con la
    // interfaz trabada. Se consulta como mucho una vez por segundo, con el turno del motor
    // y sin esperar: si la interfaz lo tiene, queda la de la vez anterior.
    directas.senales = [&rt, video = f.video, cache = std::make_shared<std::pair<qint64, std::vector<std::pair<std::string, bool>>>>(),
                  // Histéresis: la que quedó sin señal vuelve a «con señal» recién
                  // después de 10 s seguidos con cuadros. Una cámara que se corta y
                  // vuelve cada pocos segundos disparaba la alarma otra vez a cada
                  // rato (y la franja roja reaparecía apenas se la reconocía).
                  vuelta = std::make_shared<std::map<std::string, std::pair<bool, qint64>>>(),
                  desde = QDateTime::currentMSecsSinceEpoch()]() {
        const qint64 ahora = QDateTime::currentMSecsSinceEpoch();
        // Recién arrancada, las entradas todavía se están conectando (una cámara de red
        // tarda unos segundos): no hay alarmas de «sin señal» los primeros 15 s.
        if (ahora - desde < 15000) return std::vector<std::pair<std::string, bool>>{};
        video::VideoGrafos* v = video ? video() : nullptr;
        if (v != nullptr && ahora - cache->first > 1000 && rt.turno().tomarHasta(50)) {
            const TurnoMotor& turno = rt.turno();
            cache->first = ahora;
            cache->second.clear();
            for (const QString& e : v->entradas()) {
                const json st = v->estadoEntrada(e.toStdString());
                if (!st.contains("gstreamer")) continue; // sin el dato de GStreamer: sin cuadros que mirar
                const json g = st.value("gstreamer", json::object());
                if (!g.is_object()) continue;
                // Las de los invitados y el remoto: sin nadie conectado no hay cuadros, y
                // no es una falla (para eso está «invitado caído»).
                const json aj = st.value("ajustes", json::object());
                if (aj.is_object() && (aj.value("video_invitado", false) ||
                                       aj.value("pipeline", std::string()).rfind("bavideoanillo", 0) == 0))
                    continue;
                const bool activa = st.value("activa", true);
                // Una que todavía no entregó nada (una cámara de red conectándose): hasta
                // los 45 s del arranque no es «sin señal»; la que tenía y la perdió, sí.
                const bool nuncaLlego = g.value("sin_datos_s", 0.0) < 0.0;
                bool con = !activa || video::VideoGrafos::tieneSenal(st) || (nuncaLlego && ahora - desde < 45000);
                // La primera vez que se la ve no «vuelve» de nada: arranca dada por buena
                // (si no, a los 15 s del arranque todas pasaban 10 s «sin señal»).
                auto& [reportada, conDesde] =
                    vuelta->try_emplace(e.toStdString(), std::pair<bool, qint64>{true, 0}).first->second;
                if (!con) {
                    reportada = false;
                    conDesde = 0;
                } else if (!reportada && activa) {
                    if (conDesde == 0) conDesde = ahora;
                    if (ahora - conDesde < 10000) con = false; // todavía no se la da por vuelta
                    else reportada = true;
                } else {
                    reportada = true;
                }
                cache->second.emplace_back(e.toStdString(), con);
            }
            turno.soltar();
        }
        return cache->second;
    };
    // La superresolución que no llega (el programador, también del dueño).
    directas.superres = [&rt, video = f.video, cache = std::make_shared<json>(json::object())]() {
        video::VideoGrafos* v = video ? video() : nullptr;
        if (v != nullptr && rt.turno().tomarHasta(50)) {
            *cache = v->programador().value("entradas", json::object());
            rt.turno().soltar();
        }
        return *cache;
    };
    directas.loudness = [&motor]() { return motor.loudnessPrograma().json(); };
    // El corte de luz: lo que midió EnergiaAire en su última vuelta (es del dueño, como el
    // vigía: una sola medición, con su candado).
    directas.energia = [e = &f.energia]() { return e->estado(); };
    // El disco de todo lo que se graba (por volumen; la copia en el mismo disco). Mira
    // el espacio libre de cada carpeta: una vez cada 5 s alcanza. Lee lo que graba el
    // motor con su turno, y sin esperar: si la interfaz lo tiene (trabada ADENTRO del
    // motor), queda el de la vez anterior y se prueba en la próxima vuelta.
    // La caché arranca como objeto vacío: si la primera vuelta no consigue el turno, el
    // vigía lee {} («no se sabe»), nunca null (value() sobre null tira y tumbaba el control).
    directas.disco = [&rt, cache = std::make_shared<std::pair<qint64, json>>(0, json::object())]() {
        const qint64 ahora = QDateTime::currentMSecsSinceEpoch();
        if ((cache->first == 0 || ahora - cache->first >= 5000) && rt.turno().tomarHasta(50)) {
            *cache = {ahora, rt.discoGrabacion()};
            rt.turno().soltar();
        }
        return cache->second;
    };
    return directas;
}

agent::AlertInputs AlarmasViewModel::sinLaInterfaz() {
    agent::AlertInputs in;
    // El chat de la sala cuando la foto de la interfaz se quedó quieta: el de la última foto
    // que leyó el lector de eventos de la sala en su hilo (ConferenceClient::fotoSala), sin
    // I/O ni esperar a B. (La sala misma es directa: ver `directas`.)
    const auto leer = []() { return ConferenceClient::fotoSala(); };
    in.roomChat = [leer]() {
        QJsonArray chat;
        for (const QJsonValue& v : leer().value("chat").toArray()) chat.append(ConferenceViewModel::mensajeDelChat(v.toObject()));
        return json::parse(QJsonDocument(chat).toJson(QJsonDocument::Compact).toStdString(), nullptr, false);
    };
    return in;
}

void AlarmasViewModel::fotoCambio() {
    if (fotoPendiente_) return;
    fotoPendiente_ = true;
    QMetaObject::invokeMethod(
        this,
        [this]() {
            fotoPendiente_ = false;
            entradas_->refrescar();
        },
        Qt::QueuedConnection);
}

QObject* AlarmasViewModel::sonido() const {
    // Sin padre y devuelto a QML: que no se lo quede su recolector (se borraba dos veces al
    // cerrar). Es de acá.
    QQmlEngine::setObjectOwnership(sonido_.get(), QQmlEngine::CppOwnership);
    return sonido_.get();
}

void AlarmasViewModel::releer() {
    const json a = motor_->activas();
    activas_ = QJsonDocument::fromJson(QByteArray::fromStdString(a.dump(-1, ' ', false, json::error_handler_t::replace)))
                   .array()
                   .toVariantList();
    criticas_ = agent::AlertEngine::criticasDe(a);
    const json r = motor_->resueltas();
    volvio_.clear(); // la franja: la última crítica que se bajó sola (las otras, un aviso)
    for (const json& e : r)
        if (e.value("sonido_era", std::string()) == "critico") volvio_ = QString::fromStdString(e.value("text", std::string()));
    sonido_->criticaActiva(criticas_.sonando);
    emit cambio();
}

int AlarmasViewModel::reconocer(qint64 id) { return motor_->reconocer(static_cast<std::uint64_t>(id)); }

bool AlarmasViewModel::silenciar(const QString& disparador, bool si) {
    return !motor_->update(disparador.toStdString(), json{{"silenciada", si}}).contains("error");
}

void AlarmasViewModel::silenciarCriticas(bool si) { motor_->silenciarCriticas(si); }

void AlarmasViewModel::quietoAProposito(const QString& porque, bool si) {
    quieto_->poner(porque.toStdString(), si, QDateTime::currentMSecsSinceEpoch());
}

void AlarmasViewModel::enHiloDelVigia(const json& ev) {
    AvisoFueraDeUi* aviso = aviso_.load();
    if (aviso == nullptr) return;
    AvisoFueraDeUi::Alarma a;
    const json& rid = ev["ruleId"];
    a.id = "alarma/" + (rid.is_string() ? rid.get<std::string>() : rid.dump());
    a.titulo = "⚠ " + ev.value("ruleName", ba::i18n::traducir("alertas", "Disparador"));
    a.texto = ev.value("llmText", std::string());
    a.controlWeb = false; // el control web la recibe por el bus (enLaInterfaz)
    a.notificarTodos = false;
    for (const auto& n : ev.value("notificar", json::array()))
        if (n.is_string()) a.notificar.push_back(n.get<std::string>());
    if (a.notificar.empty()) return;
    QPointer<AlarmasViewModel> vista(this);
    a.resultado = [vista](const std::string& id, bool ok, const std::string& d) {
        if (ok || !vista) return;
        QMetaObject::invokeMethod(vista, [vista, id, d]() {
            if (vista)
                emit vista->notify(tr("El aviso por «%1» no salió: %2").arg(QString::fromStdString(id), QString::fromStdString(d)),
                                   "warn");
        });
    };
    aviso->avisar(std::move(a));
}

void AlarmasViewModel::resueltaEnHiloDelVigia(const json& ev) {
    AvisoFueraDeUi* aviso = aviso_.load();
    if (aviso == nullptr) return;
    AvisoFueraDeUi::Alarma a;
    const json& rid = ev["ruleId"];
    a.id = "alarma/" + (rid.is_string() ? rid.get<std::string>() : rid.dump());
    a.activa = false; // la misma alarma, terminada: que no quede colgada en el teléfono
    a.titulo = ev.value("ruleName", ba::i18n::traducir("alertas", "Disparador"));
    a.texto = ev.value("llmText", std::string());
    a.controlWeb = false;
    a.notificarTodos = false;
    for (const auto& n : ev.value("notificar", json::array()))
        if (n.is_string()) a.notificar.push_back(n.get<std::string>());
    if (a.notificar.empty()) return;
    aviso->avisar(std::move(a));
}

void AlarmasViewModel::resueltaEnLaInterfaz(const json& ev) {
    if (publicar_) {
        const json& rid = ev["ruleId"];
        publicar_("alarma/" + (rid.is_string() ? rid.get<std::string>() : rid.dump(-1, ' ', false, json::error_handler_t::replace)),
                  {{"nombre", ev.value("ruleName", std::string())},
                   {"tipo", ev.value("type", std::string())},
                   {"texto", ev.value("llmText", std::string())},
                   {"reconocer", false},
                   {"resuelta", true},
                   {"id", ev.value("id", 0ULL)}});
    }
    // Las críticas lo dicen en la franja de arriba; las demás, en un aviso.
    if (ev.value("sonido_era", std::string()) != "critico") emit notify("✓ " + QString::fromStdString(ev.value("text", "")), "ok");
}

void AlarmasViewModel::enLaInterfaz(const json& ev) {
    if (publicar_) {
        const json& rid = ev["ruleId"];
        publicar_("alarma/" + (rid.is_string() ? rid.get<std::string>() : rid.dump(-1, ' ', false, json::error_handler_t::replace)),
                  {{"nombre", ev.value("ruleName", std::string())},
                   {"tipo", ev.value("type", std::string())},
                   {"texto", ev.value("llmText", std::string())},
                   {"reconocer", ev.value("reconocer", false)},
                   {"id", ev.value("id", 0ULL)}});
    }
    for (const auto& n : ev.value("notify", json::array()))
        if (n == "ui") emit notify("⚠ " + QString::fromStdString(ev.value("text", "")), "warn");
    // Una alarma silenciada sigue en la lista (con su color), pero no suena.
    if (!ev.value("silenciada", false)) sonido_->sonar(QString::fromStdString(ev.value("sonido", std::string("ninguno"))));
}

} // namespace ba::app

#include "moc_AlarmasViewModel.cpp"
