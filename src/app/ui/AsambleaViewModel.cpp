// src/app/ui/AsambleaViewModel.cpp — ver el .hpp

#include "ui/AsambleaViewModel.hpp"

#include "arranque/ArchivoConfig.hpp"
#include "arranque/RuntimeMotor.hpp"
#include "asamblea/Bancas.hpp"
#include "asamblea/ConferenciaDcn.hpp"
#include "asamblea/Cuerpo.hpp"
#include "asamblea/CuerpoViewModel.hpp"
#include "asamblea/Debate.hpp"
#include "asamblea/Decisiones.hpp"
#include "asamblea/InformesResultado.hpp"
#include "asamblea/MicrofonosSala.hpp"
#include "asamblea/OrdenDelDia.hpp"
#include "asamblea/Presidencia.hpp"
#include "asamblea/Quorum.hpp"
#include "asamblea/SeguirMicrofono.hpp"
#include "asamblea/Sesion.hpp"
#include "asamblea/Tablero.hpp"
#include "asamblea/SesionRemota.hpp"
#include "asamblea/Votaciones.hpp"
#include "control/BusEventos.hpp"
#include "escenas/Conmutador.hpp"
#include "emision/SeguridadAire.hpp"
#include "emision/VentanillaMotor.hpp"
#include "evento/APdf.hpp"
#include "evento/Documentos.hpp"
#include "i18n/I18nTexto.hpp"
#include "mcp/McpTraza.hpp"
#include "persist/ArchivoConfig.hpp"
#include "platform/Paths.hpp"
#include "ptz/ControlCamaras.hpp"
#include "asamblea/RecintoModel.hpp"
#include "sala/Direcciones.hpp"
#include "ui/ConferenceClient.hpp"
#include "ui/ConferenceViewModel.hpp"
#include "ui/EventoViewModel.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QQmlEngine>

#include <algorithm>
#include <map>
#include <set>
#include <utility>
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

namespace ba::app {

namespace {

/// Un hijo objeto, o {} si falta o no es un objeto (value() sobre null tira una excepción).
nlohmann::json hijoObjeto(const nlohmann::json& j, const char* k) {
    return j.is_object() && j.contains(k) && j[k].is_object() ? j[k] : nlohmann::json::object();
}

/// Sin padre y devuelto a QML: que no se lo quede su recolector. Es del área.
QObject* deCpp(QObject* o) {
    if (o != nullptr) QQmlEngine::setObjectOwnership(o, QQmlEngine::CppOwnership);
    return o;
}

} // namespace

AsambleaViewModel::AsambleaViewModel(Partes p, QObject* parent) : QObject(parent), p_(std::move(p)) {
    cuerpo_ = std::make_unique<asamblea::CuerpoViewModel>(p_.rt.dataRoot());
    connect(cuerpo_.get(), &asamblea::CuerpoViewModel::notify, this, &AsambleaViewModel::notify);
    armarBancas();
    armarSesion();
    // La central de conferencia (plugin bosch-dcn): su estado sale del bus.
    dcn_ = std::make_unique<asamblea::ConferenciaDcn>(p_.plugins, p_.bus, p_.rt.dataRoot());
    // Los presentes del quórum salen del padrón (o de la asistencia de la central): cada
    // vez que cambian, el quórum avisa, así se recalcula mientras se marca quién está.
    if (p_.evento) connect(&p_.evento->padronVm(), &PadronViewModel::padronChanged, quorum_.get(), &asamblea::Quorum::cambio);
    connect(dcn_.get(), &asamblea::ConferenciaDcn::cambio, quorum_.get(), &asamblea::Quorum::cambio);
    armarInformes();
    // Las votaciones (central, celulares, Quórum) son del modelo.
    votaciones_ = std::make_unique<asamblea::Votaciones>(*sesionRemota_, *dcn_, *quorum_, p_.bus, this);
    connect(votaciones_.get(), &asamblea::Votaciones::notify, this, &AsambleaViewModel::notify);
    armarSesionDelCuerpo();
    // El Cuerpo cambió (nombres, fotos, unidades de la central): al bus, así se
    // redibuja la botonera y el plugin de la central relee su mapa.
    connect(cuerpo_.get(), &asamblea::CuerpoViewModel::cambio, this, [this]() {
        p_.bus.publicar("cuerpo/cambio", {{"ms", QDateTime::currentMSecsSinceEpoch()}}, true);
    });
    // La banca virtual: el gateway autentica y avisa; decide asamblea::Presidencia (con
    // las consolas de la presidencia y la prioridad del presidente). Acá solo se muestra.
    connect(sesionRemota_.get(), &asamblea::SesionRemota::aviso, this,
            [this](const QString& t, const QString& nivel) { emit notify(t, nivel); });
    connect(sesionRemota_.get(), &asamblea::SesionRemota::cambio, this, [this]() { emit quorum_->cambio(); });
    asamblea::Presidencia::Partes pp{.sesion = *sesionRemota_,
                                     .bancas = *bancas_,
                                     .debate = debate_.get(),
                                     .dcn = *dcn_,
                                     .votaciones = votaciones_.get(),
                                     .cuerpo = *cuerpo_,
                                     .quorum = quorum_.get(),
                                     .ordenDia = ordenDia_.get(),
                                     .sala = p_.sala.client(),
                                     .bus = p_.bus,
                                     .enMotor =
                                         [this](std::function<asamblea::Presidencia::Canales(ApiMotor&)> reparto,
                                                std::function<void(asamblea::Presidencia::Canales)> listo) {
                                             p_.ventanilla.pedir(
                                                 this, "asamblea_canales",
                                                 [&rt = p_.rt, reparto = std::move(reparto)]() { return reparto(rt.engine()); },
                                                 std::move(listo));
                                         },
                                     .microfonoOperador = [this]() { return !p_.sala.operatorAudio().isEmpty(); }};
    presidencia_ = std::make_unique<asamblea::Presidencia>(std::move(pp), this);
    connect(presidencia_.get(), &asamblea::Presidencia::aviso, this,
            [this](const QString& t, const QString& nivel) { emit notify(t, nivel); });
    connect(presidencia_.get(), &asamblea::Presidencia::presidenciaHablaCambio, this,
            &AsambleaViewModel::presidenciaHablaChanged);
    // La fuente «Banca con la palabra»: lo que muestra cada ranura sigue a la fila y al debate.
    ranurasTarde_.setSingleShot(true);
    ranurasTarde_.setInterval(1500);
    connect(&ranurasTarde_, &QTimer::timeout, this, [this]() { actualizarRanurasBanca(true); });
    const auto ranuras = [this]() {
        actualizarRanurasBanca();
        ranurasTarde_.start();
    };
    connect(bancas_.get(), &asamblea::Bancas::cambio, this, ranuras);
    connect(debate_.get(), &asamblea::Debate::cambio, this, ranuras);
    connect(cuerpo_.get(), &asamblea::CuerpoViewModel::cambio, this, ranuras);
    connect(&p_.camaras, &ptz::ControlCamaras::cambio, this, ranuras);
    QTimer::singleShot(0, this, ranuras);
    microfonos_ = std::make_unique<asamblea::MicrofonosSala>(*dcn_, *seguirMic_, *bancas_, *cuerpo_, ba::platform::dataRoot());
    connect(microfonos_.get(), &asamblea::MicrofonosSala::notify, this, &AsambleaViewModel::notify);
    conectarOficio({});
    connect(&p_.camaras, &ptz::ControlCamaras::cambio, microfonos_.get(), &asamblea::MicrofonosSala::refrescar);
    if (p_.evento) connect(&p_.evento->padronVm(), &PadronViewModel::padronChanged, microfonos_.get(), &asamblea::MicrofonosSala::refrescar);
    // El recinto (lo que muestra cada banca), cruzado una vez por cambio de sus fuentes.
    asamblea::RecintoModel::Fuentes rf{
        .recinto = [this]() { return cuerpo_->recinto(); },
        .oradores = [this]() { return bancas_->estado(); },
        .central = [this]() { return dcn_->estadoUi(); },
        .centralConectada = [this]() { return dcn_->conectada(); },
        .participantes = [this]() { return sesionRemota_->participantesUi(); },
        .fotoRemota = [this](const QString& id) { return sesionRemota_->fotoUrl(id); },
        .camaras = [this]() { return p_.camaras.camaras(); },
        .sesion = [this]() { return sesion_->estadoUi(); }};
    recinto_ = std::make_unique<asamblea::RecintoModel>(std::move(rf));
    asamblea::RecintoModel* rec = recinto_.get();
    connect(cuerpo_.get(), &asamblea::CuerpoViewModel::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(bancas_.get(), &asamblea::Bancas::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(dcn_.get(), &asamblea::ConferenciaDcn::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(sesionRemota_.get(), &asamblea::SesionRemota::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(sesion_.get(), &asamblea::Sesion::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(sesionRemota_.get(), &asamblea::SesionRemota::fotoLista, rec, &asamblea::RecintoModel::pedirRecalculo);
    connect(&p_.camaras, &ptz::ControlCamaras::cambio, rec, &asamblea::RecintoModel::pedirRecalculo);
}

AsambleaViewModel::~AsambleaViewModel() = default;

void AsambleaViewModel::conectarOficio(DelOficio o) {
    asamblea::MicrofonosSala::Afuera a;
    a.tipo = std::move(o.tipo);
    a.vista = std::move(o.vista);
    a.hacer = std::move(o.hacer);
    a.padron = [this]() {
        nlohmann::json l = nlohmann::json::array();
        if (p_.evento != nullptr)
            for (const auto& x : p_.evento->padronVm().modelo().gente()) l.push_back({{"nombre", x.nombre}});
        return l;
    };
    a.camaras = [this]() {
        nlohmann::json l = nlohmann::json::array();
        for (const QVariant& v : p_.camaras.camaras()) {
            const QVariantMap c = v.toMap();
            nlohmann::json pos = nlohmann::json::array();
            for (const QVariant& x : c.value("posiciones").toList())
                if (const QString n = x.toMap().value("nombre").toString(); !n.isEmpty()) pos.push_back(n.toStdString());
            l.push_back({{"nombre", c.value("entrada").toString().toStdString()}, {"posiciones", pos}});
        }
        return l;
    };
    a.salida = [this]() {
        const FotoMotor& foto = p_.ventanilla.foto();
        asamblea::microfonos::Salida s;
        s.sesion = sesion_->situacion();
        s.saliendo = foto.estado.haySalida;
        if (const FotoMotor::Salida* o = foto.salida({}); o != nullptr) s.tapada = o->placa.value("placa", false) || o->placa.value("ftb", false);
        return s;
    };
    microfonos_->setAfuera(std::move(a));
}

void AsambleaViewModel::armarBancas() {
    // Las bancas presenciales de la fila de oradores (asamblea/Bancas).
    asamblea::Bancas::Ganchos g;
    g.archivo = p_.rt.dataRoot() / "Config" / "palabra.json";
    // La regla del interlock es la de ControlCamaras (respeta su ajuste), no solo «está al aire».
    g.camaraAlAire = [this](const std::string& c) {
        return !p_.camaras.chequearMovimiento(QString::fromStdString(c)).isEmpty();
    };
    g.irAPosicion = [this](const std::string& c, const std::string& pos) {
        const QVariantMap r = p_.camaras.irAPosicion(QString::fromStdString(c), QString::fromStdString(pos), -1);
        return r.value("ok").toBool() ? std::string() : r.value("error").toString().toStdString();
    };
    g.escenaDe = [this](const std::string& camara) {
        // La primera escena que muestra esa cámara (que no sea la del aire si hay otra).
        const FotoMotor& foto = p_.ventanilla.foto();
        const FotoMotor::Salida* s = foto.salida({});
        const std::string alAire = s != nullptr ? s->alAire : std::string();
        std::string otra;
        for (const FotoMotor::Escena& e : foto.escenas) {
            const bool la = std::any_of(e.fuentes.begin(), e.fuentes.end(), [&](const FotoMotor::Fuente& f) { return f.nombre == camara; });
            if (!la) continue;
            if (e.nombre != alAire) return e.nombre;
            otra = e.nombre;
        }
        return otra;
    };
    // El conmutador y el motor son del dueño: se les pide (en orden, sin esperar).
    g.armar = [this](const std::string& e) {
        p_.ventanilla.pedir("asamblea_armar", [&c = p_.conmutador, e]() { c.armar(e); });
    };
    g.cortar = [this](const std::string& e) {
        p_.ventanilla.pedir("asamblea_cortar", [&c = p_.conmutador, e]() { c.poner(e); });
    };
    g.microfono = [this](const std::string& f, bool abierto) {
        p_.ventanilla.pedir("asamblea_microfono", [&rt = p_.rt, f, abierto]() { rt.engine().setSourceMuted(f, !abierto); });
    };
    g.microfonoBanca = [this](const std::string& banca, bool abierto, bool terminar) {
        // Por la central solo si está conectada y la banca tiene su unidad; si
        // no, sigue valiendo la fuente de audio de la banca (la de arriba).
        if (!dcn_ || !dcn_->conectada() || !dcn_->tieneUnidad(banca)) return false;
        QPointer<AsambleaViewModel> yo(this);
        dcn_->control("microfono", {{"banca", banca}, {"abierto", abierto}, {"quitar", terminar}, {"quien", "fila de oradores"}},
                      [yo, banca](bool ok, const nlohmann::json&, const std::string& e) {
                          if (!ok && yo)
                              emit yo->notify(tr("Central DCN, banca %1: %2").arg(QString::fromStdString(banca), QString::fromStdString(e)),
                                              "error");
                      });
        return true;
    };
    // La fila única: los que hablan desde el navegador (sesión remota) también.
    g.esRemoto = [this](const std::string& id) {
        if (!sesionRemota_) return false;
        // El que tiene la palabra remota sigue siendo remoto aunque se le haya
        // cortado la red: si no, terminar no le soltaba los medios.
        if (sesionRemota_->tienePalabra(id)) return true;
        const auto v = sesionRemota_->presentesIds();
        return std::find(v.begin(), v.end(), id) != v.end();
    };
    g.palabraRemota = [this](const std::string& id, bool palabra, int segundos) {
        if (sesionRemota_) sesionRemota_->darPalabra(id, palabra, segundos);
    };
    g.filaCambio = [this](const std::vector<std::string>& cola, const std::string& alAire) {
        if (sesionRemota_) sesionRemota_->fila(cola, alAire);
    };
    // La fuente «Banca con la palabra»: si la toma es digital y hay escenas con la
    // fuente, ella la recorta de la toma entera (no se mueve nada).
    g.laEncuadraLaFuente = [this](const std::string& c, const std::string& pos) {
        if (!p_.ventanilla.foto().sala.hayFuenteBanca) return false;
        const QVariantMap d = p_.camaras.datosPosicion(QString::fromStdString(c), QString::fromStdString(pos));
        return d.value("existe").toBool() && d.value("digital").toBool() && !d.value("motorizada").toBool();
    };
    g.escenaDeRanura = [this](int n) {
        const std::vector<std::string>& r = p_.ventanilla.foto().sala.escenaDeRanura;
        return n >= 1 && n <= static_cast<int>(r.size()) ? r[static_cast<std::size_t>(n - 1)] : std::string();
    };
    g.posicionesConNombre = [this](const std::string& nombre) {
        std::vector<std::pair<std::string, std::string>> out;
        for (const QVariant& v : p_.camaras.buscarPosicion(QString::fromStdString(nombre))) {
            const QVariantMap m = v.toMap();
            out.emplace_back(m.value("entrada").toString().toStdString(), m.value("nombre").toString().toStdString());
        }
        return out;
    };
    bancas_ = std::make_unique<asamblea::Bancas>(cuerpo_->cuerpo(), g);
    connect(bancas_.get(), &asamblea::Bancas::notify, this, &AsambleaViewModel::notify);
    // El debate entre dos: reusa lo de la fila (micrófonos, cámaras, escenas, remotos).
    asamblea::Debate::Ganchos gd;
    gd.esRemoto = g.esRemoto;
    gd.palabraRemota = g.palabraRemota;
    gd.canalRemoto = [this](const std::string& id) {
        if (!sesionRemota_) return 0;
        const auto v = sesionRemota_->conPalabraTodos();
        const auto it = std::find(v.begin(), v.end(), id);
        return it == v.end() ? 0 : static_cast<int>(it - v.begin()) + 1;
    };
    gd.microfono = g.microfono;
    gd.microfonoBanca = g.microfonoBanca;
    // Cada lado lista: lo que la fuente de banca recorta no se mueve (dos bancas de la
    // misma cámara digital se ven a la vez); una motorizada, sí.
    gd.apuntar = [this](const std::string& id) { return bancas_->prepararToma(QString::fromStdString(id)).toStdString(); };
    gd.armar = g.armar;
    gd.cortar = g.cortar;
    gd.escenas = [this]() { return escenas::TablaEscenas(p_.ventanilla.foto().idsDeEscenas()); };
    gd.terminarOrador = [this]() { bancas_->terminar(); };
    gd.central = [this](bool debate) {
        if (!dcn_ || !dcn_->conectada()) return;
        QPointer<AsambleaViewModel> yo(this);
        if (debate) {
            // Lo que tenía, para devolvérselo; después, operador con dos abiertos.
            dcn_->control("ajustes", nlohmann::json::object(), [yo](bool ok, const nlohmann::json& r, const std::string& e) {
                if (!yo) return;
                if (!ok) {
                    emit yo->notify(tr("Central (debate): %1").arg(QString::fromStdString(e)), "error");
                    return;
                }
                yo->centralAntesDelDebate_ = {{"modo", r.value("modo", std::string("operador"))},
                                              {"max_abiertos", r.value("max_abiertos", 4)}};
                yo->dcn_->control("ajustes", {{"modo", "operador"}, {"max_abiertos", 2}},
                                  [yo](bool ok2, const nlohmann::json&, const std::string& e2) {
                                      if (yo && !ok2)
                                          emit yo->notify(tr("Central (debate): %1").arg(QString::fromStdString(e2)), "error");
                                  });
            });
        } else if (centralAntesDelDebate_.is_object() && !centralAntesDelDebate_.empty()) {
            dcn_->control("ajustes", centralAntesDelDebate_, [yo](bool ok, const nlohmann::json&, const std::string& e) {
                if (yo && !ok) emit yo->notify(tr("Central (fin del debate): %1").arg(QString::fromStdString(e)), "error");
            });
            centralAntesDelDebate_ = nlohmann::json();
        }
    };
    gd.avisarRemoto = [this](const std::string& id, const nlohmann::json& m) {
        if (sesionRemota_) sesionRemota_->mandar(id, m);
    };
    gd.avisoRemoto = [this](const std::string& id, const std::string& a) {
        if (sesionRemota_) sesionRemota_->avisoTiempo(id, a);
    };
    gd.avisoCentral = [this](const std::string& banca, const std::string& a) {
        if (dcn_ && dcn_->conectada() && dcn_->tieneUnidad(banca))
            dcn_->control("tiempo", {{"banca", banca}, {"aviso", a}}, [](bool, const nlohmann::json&, const std::string&) {});
    };
    debate_ = std::make_unique<asamblea::Debate>(cuerpo_->cuerpo(), p_.rt.dataRoot(), gd);
    // La escena de cada tipo de debate va por su id: el nombre, al día con las escenas.
    p_.ventanilla.escuchar(this, [this](unsigned partes) {
        if ((partes & FotoMotor::Escenas) != 0) debate_->seguirEscenas(escenas::TablaEscenas(p_.ventanilla.foto().idsDeEscenas()));
    });
    connect(debate_.get(), &asamblea::Debate::aviso, this, [this](const QString& t, const QString& n) { emit notify(t, n); });
    // La foto de cada integrante, capturada con la cámara de su banca.
    asamblea::CuerpoViewModel::Ganchos gc;
    gc.apuntar = [this](const QString& banca) { return errorDe([&] { bancas_->apuntar(banca); }); };
    gc.capturar = [this](const QString& camara, std::function<void(QImage)> listo) {
        // Sin esperar el cuadro (capturarAparte, pedida al dueño): vuelve a este hilo cuando llega.
        p_.ventanilla.pedir("asamblea_foto", [&rt = p_.rt, c = camara.toStdString(), listo = std::move(listo)]() mutable {
            rt.engine().capturarAparte(
                c, 960, [listo = std::move(listo)](const std::string& e, std::vector<std::uint8_t> rgba, int w, int h) mutable {
                    QImage img;
                    if (e.empty() && w > 0 && h > 0) img = QImage(rgba.data(), w, h, w * 4, QImage::Format_RGBA8888).copy();
                    QMetaObject::invokeMethod(qApp, [listo = std::move(listo), img]() { listo(img); }, Qt::QueuedConnection);
                });
        });
    };
    cuerpo_->setGanchos(std::move(gc));
    seguirMic_ = std::make_unique<asamblea::SeguirMicrofono>(p_.rt.dataRoot(), p_.bus, cuerpo_->cuerpo(), *bancas_);
    connect(seguirMic_.get(), &asamblea::SeguirMicrofono::notify, this, &AsambleaViewModel::notify);
    ordenDia_ = std::make_unique<asamblea::OrdenDelDia>(p_.rt.dataRoot(), p_.bus);
    connect(ordenDia_.get(), &asamblea::OrdenDelDia::notify, this, &AsambleaViewModel::notify);
}

void AsambleaViewModel::armarSesion() {
    // La banca virtual (sesión remota, en la sala o afuera): docs/funciones/SESION-REMOTA.md.
    sesionRemota_ = std::make_unique<asamblea::SesionRemota>(cuerpo_->cuerpo(), p_.rt.dataRoot());
    // Los orígenes de los links de integrantes y presidencia: los de sala/Direcciones (la
    // red local para los de la sala; el túnel, aparte).
    const auto origenes = [this]() {
        sesionRemota_->setOrigenes(p_.direcciones.origen("sesion"), p_.direcciones.origen("sesion", true),
                                   p_.direcciones.motivo("sesion"));
    };
    connect(&p_.direcciones, &sala::Direcciones::cambio, sesionRemota_.get(), origenes);
    origenes();
    // Los presentes con voto salen del padrón del evento abierto (o de la central),
    // más los habilitados por la banca virtual, sin contar a nadie dos veces.
    quorum_ = std::make_unique<asamblea::Quorum>(p_.rt.dataRoot(), [this]() {
        // Si la mesa lleva la asistencia por banca, manda esa (ya suma la central y las remotas).
        if (sesion_ && sesion_->llevaAsistencia()) return static_cast<int>(sesion_->presentes().size());
        const std::vector<std::string> virtuales = sesionRemota_ ? sesionRemota_->presentesBancas() : std::vector<std::string>{};
        // Si se eligió, los presentes los dice la asistencia de la central de conferencia.
        if (dcn_ && dcn_->presentesDeLaCentral())
            if (const int pr = dcn_->presentesCentral(); pr >= 0) {
                // Los que la central ya cuenta presentes en su banca no se suman.
                const nlohmann::json porBanca = hijoObjeto(hijoObjeto(dcn_->estado(), "asistencia"), "por_banca");
                int extra = 0;
                for (const auto& b : virtuales)
                    if (!porBanca.value(b, false)) ++extra;
                return pr + extra;
            }
        const int virt = sesionRemota_ ? sesionRemota_->presentes() : 0;
        // Con bancas cargadas el cuerpo es ese: el padrón es de inscriptos y prensa.
        if (p_.evento == nullptr || (sesion_ && sesion_->bancas() > 0)) return virt;
        const QVariantMap r = p_.evento->padronVm().resumenPadron();
        return (r.value("conVoto").toInt() > 0 ? r.value("votoPresente").toInt() : r.value("presentes").toInt()) + virt;
    }, [this]() {
        // Mientras no se fije a mano, los miembros son los integrantes con banca; si no hay, los del padrón con voto.
        if (const int n = sesion_ ? sesion_->bancas() : 0; n > 0) return n;
        return p_.evento ? p_.evento->padronVm().resumenPadron().value("conVoto").toInt() : 0;
    });
    connect(quorum_.get(), &asamblea::Quorum::notify, this, &AsambleaViewModel::notify);
    if (p_.evento == nullptr) return;
    p_.evento->informeVm().setAnexoActa([this]() { return anexoDelActa(); });
}

QString AsambleaViewModel::anexoDelActa() const {
    {
        QString t = QString::fromStdString(acta());
        if (sesionRemota_) {
            const std::string sr = sesionRemota_->anexoActa();
            // El acta es del evento: sus títulos van en el idioma del evento (se
            // arma cada vez que se genera el acta).
            if (!sr.empty())
                t += QString::fromStdString(ba::i18n::traducirEvento("AsambleaViewModel", "## Banca virtual") +
                                            "\n\n```\n" + sr + "```\n\n");
        }
        // La transcripción de la sesión, con la huella de cada archivo (se puede verificar después).
        const QStringList archivos = p_.archivosDeSesion ? p_.archivosDeSesion() : QStringList{};
        if (!archivos.isEmpty()) {
            t += QString::fromStdString(ba::i18n::traducirEvento("AsambleaViewModel", "## Transcripción") + "\n\n| " +
                                        ba::i18n::traducirEvento("AsambleaViewModel", "Archivo") +
                                        " | SHA-256 |\n|---|---|\n");
            for (const QString& a : archivos) {
                QFile f(a);
                QString h = "—";
                if (f.open(QIODevice::ReadOnly)) {
                    QCryptographicHash c(QCryptographicHash::Sha256);
                    c.addData(&f);
                    h = QString::fromLatin1(c.result().toHex());
                }
                t += "| " + a + " | " + h + " |\n";
            }
            t += "\n_" +
                 QString::fromStdString(ba::i18n::traducirEvento(
                     "AsambleaViewModel",
                     "La transcripción es automática: puede tener errores; la versión taquigráfica es la oficial.")) +
                 "_\n\n";
        }
        return t;
    }
}

std::string AsambleaViewModel::acta() const {
    return sesion_->anexoActa() + ordenDia_->anexoActa(remotosPalabra()) + quorum_->anexoActa();
}

void AsambleaViewModel::armarInformes() {
    // El resultado de la sesión en PDF, con plantillas (asamblea/InformesResultado): lo que
    // se rellena sale del cuerpo, el quórum, el orden del día, las votaciones oficiales,
    // el padrón y el uso de la palabra. Los textos en el idioma del evento.
    informes_ = std::make_unique<asamblea::InformesResultado>(
        p_.rt.dataRoot(),
        [this]() {
            using nlohmann::json;
            const auto T = [](const char* t) { return ba::i18n::traducirEvento("asamblea", t); };
            json d = json::object();
            d["cuerpo"] = cuerpo_ ? cuerpo_->cuerpo().nombre() : std::string();
            if (p_.evento) {
                const QVariantMap g = p_.evento->guionVm().guion();
                d["evento"] = g.value("nombre").toString().toStdString();
                d["fecha"] = g.value("fecha").toString().toStdString();
                d["hora"] = g.value("inicio").toString().toStdString();
                const QVariantMap r = p_.evento->padronVm().resumenPadron();
                d["padron"] = {{"presentes", r.value("presentes").toInt()}, {"total", r.value("total").toInt()},
                               {"con_voto", r.value("conVoto").toInt()}, {"voto_presentes", r.value("votoPresente").toInt()}};
                json presentes = json::array();
                for (const QVariant& v : p_.evento->padronVm().padron()) {
                    const QVariantMap a = v.toMap();
                    const qint64 llego = a.value("llegoMs").toLongLong();
                    if (llego <= 0 && a.value("estado").toString() != "llego") continue;
                    presentes.push_back({{"nombre", a.value("nombre").toString().toStdString()},
                                         {"papel", a.value("papel").toString().toStdString()},
                                         {"por_donde", a.value("porDonde").toString().toStdString()},
                                         {"hora", llego > 0 ? QDateTime::fromMSecsSinceEpoch(llego).toString("HH:mm").toStdString() : std::string()}});
                }
                d["presentes"] = presentes;
            }
            // Con la sesión llevada en la mesa, el informe es su acta entera, con el día y la hora en que se abrió.
            d["titulo"] = T(QT_TRANSLATE_NOOP("asamblea", "Resultado de la sesión"));
            if (sesion_ && sesionAbrioMs() > 0) {
                d["titulo"] = T(QT_TRANSLATE_NOOP("asamblea", "Acta de la sesión"));
                d["acta"] = acta();
                const QDateTime abrio = QDateTime::fromMSecsSinceEpoch(sesionAbrioMs());
                d["fecha"] = abrio.toString("dd/MM/yyyy").toStdString();
                d["hora"] = abrio.toString("HH:mm").toStdString();
            }
            if (quorum_) {
                const json q = quorum_->estado();
                d["quorum"] = {{"presentes", q.value("presentes", 0)}, {"necesarios", q.value("necesarios", 0)},
                               {"miembros", q.value("miembros", 0)}, {"hay", q.value("hay_quorum", false)},
                               {"estado", q.value("hay_quorum", false) ? T(QT_TRANSLATE_NOOP("asamblea", "Hay quórum")) : T(QT_TRANSLATE_NOOP("asamblea", "Sin quórum"))}};
                json vs = json::array();
                for (const auto& o : quorum_->publicos())
                    vs.push_back({{"asunto", o.value("asunto", std::string())}, {"afirmativos", o.value("afirmativos", 0)},
                                  {"negativos", o.value("negativos", 0)}, {"abstenciones", o.value("abstenciones", 0)},
                                  {"presentes", o.value("presentes", 0)}, {"mayoria", asamblea::Quorum::nombreMayoria(o.value("mayoria", std::string()))},
                                  {"aprobado", o.value("aprobado", false)},
                                  {"resultado", o.value("aprobado", false) ? T(QT_TRANSLATE_NOOP("asamblea", "APROBADO")) : T(QT_TRANSLATE_NOOP("asamblea", "RECHAZADO"))}});
                d["votaciones"] = vs;
            }
            if (ordenDia_) {
                const std::map<std::string, std::string> estados{{"pendiente", T(QT_TRANSLATE_NOOP("asamblea", "pendiente"))}, {"en_tratamiento", T(QT_TRANSLATE_NOOP("asamblea", "en tratamiento"))},
                                                                 {"tratado", T(QT_TRANSLATE_NOOP("asamblea", "tratado"))},
                                                                 {"votado", T(QT_TRANSLATE_NOOP("asamblea", "votado"))}, {"comision", T(QT_TRANSLATE_NOOP("asamblea", "a comisión"))},
                                                                 {"retirado", T(QT_TRANSLATE_NOOP("asamblea", "retirado"))},
                                                                 {"reservado", T(QT_TRANSLATE_NOOP("asamblea", "en sesión reservada"))}};
                json ps = json::array();
                for (const auto& pt : ordenDia_->puntos()) {
                    const bool callar = pt.value("reservado", false) && !pt.value("por_votacion", false);
                    const std::string e = callar ? "reservado" : pt.value("estado", std::string());
                    ps.push_back({{"n", pt.value("n", 0)}, {"expediente", pt.value("expediente", std::string())},
                                  {"titulo", pt.value("titulo", std::string())},
                                  {"estado", estados.count(e) ? estados.at(e) : e}, {"resultado", callar ? std::string() : pt.value("resultado", std::string())}});
                }
                d["puntos"] = ps;
                json pal = json::array();
                for (const auto& t : ordenDia_->tiemposPalabra(remotosPalabra())) {
                    const long long seg = t.value("segundos", 0LL);
                    pal.push_back({{"nombre", t.value("nombre", std::string())}, {"segundos", seg},
                                   {"tiempo", QString("%1:%2").arg(seg / 60).arg(seg % 60, 2, 10, QChar('0')).toStdString()}});
                }
                d["palabra"] = pal;
            }
            return d;
        },
        [this]() { return p_.evento ? p_.evento->carpetaEvento() : std::filesystem::path(); },
        [](const QString& md, const QString& titulo, const QString& destino) { return APdf::texto(md, "markdown", titulo, destino); });
    connect(informes_.get(), &asamblea::InformesResultado::notify, this, &AsambleaViewModel::notify);
}

QObject* AsambleaViewModel::cuerpoQml() const { return deCpp(cuerpo_.get()); }
QObject* AsambleaViewModel::recintoQml() const { return deCpp(recinto_.get()); }
QObject* AsambleaViewModel::sesionQml() const { return deCpp(sesion_.get()); }
QObject* AsambleaViewModel::bancasQml() const { return deCpp(bancas_.get()); }
QObject* AsambleaViewModel::debateQml() const { return deCpp(debate_.get()); }
QObject* AsambleaViewModel::dcnQml() const { return deCpp(dcn_.get()); }
QObject* AsambleaViewModel::sesionRemotaQml() const { return deCpp(sesionRemota_.get()); }
QObject* AsambleaViewModel::votacionesQml() const { return deCpp(votaciones_.get()); }
QObject* AsambleaViewModel::seguirMicrofonoQml() const { return deCpp(seguirMic_.get()); }
QObject* AsambleaViewModel::microfonosQml() const { return deCpp(microfonos_.get()); }
QObject* AsambleaViewModel::ordenDelDiaQml() const { return deCpp(ordenDia_.get()); }
QObject* AsambleaViewModel::informesQml() const { return deCpp(informes_.get()); }
QObject* AsambleaViewModel::quorumQml() const { return deCpp(quorum_.get()); }

bool AsambleaViewModel::presidenciaHabla() const { return presidencia_ && presidencia_->presidenciaHabla(); }

bool AsambleaViewModel::hablarARemoto(const QString& integrante, bool activo) {
    if (!presidencia_) return sinError(tr("La sesión remota no está andando."));
    return sinError(QString::fromStdString(presidencia_->hablarARemoto(integrante.toStdString(), activo)));
}

void AsambleaViewModel::silenciarTodos() {
    if (!presidencia_) return;
    QPointer<AsambleaViewModel> yo(this);
    presidencia_->silenciarTodos("operador", [yo](const std::string& e) {
        if (yo && !e.empty()) emit yo->notify(QString::fromStdString(e), "error");
    });
}

void AsambleaViewModel::hablaPresidencia(bool activo) {
    if (!presidencia_) return;
    QPointer<AsambleaViewModel> yo(this);
    presidencia_->hablaPresidencia(activo, "operador", [yo](const std::string& e) {
        if (yo && !e.empty()) emit yo->notify(QString::fromStdString(e), "error");
    });
}

nlohmann::json AsambleaViewModel::remotosPalabra() const {
    nlohmann::json out = nlohmann::json::array();
    const QJsonObject snap = p_.sala.client().snapshot();
    for (const QJsonValue& v : snap.value("participants").toArray()) {
        const QJsonObject pa = v.toObject();
        if (pa.value("prueba").toBool()) continue; // la prueba de sala no va al acta
        const qint64 ms = static_cast<qint64>(pa.value("usedMs").toDouble());
        if (ms > 0) out.push_back({{"nombre", pa.value("name").toString().toStdString()}, {"segundos", ms / 1000}});
    }
    return out;
}

void AsambleaViewModel::tic() {
    if (sesion_ && sesion_->vigilar())
        emit notify(sesion_->reservada() ? tr("La sesión es reservada: se volvió a cerrar lo que se había abierto. Se destapa con «Volver a pública».")
                                         : tr("La sesión está en cuarto intermedio: se volvió a tapar. Se destapa con «Reanudar»."), "error");
    // El tiempo del que tiene la palabra (presencial o remoto), una vez por segundo:
    // a un minuto y al terminar, aviso al operador, en el celular del remoto y en la
    // unidad de su banca si está la central (Bosch DCN), que además lleva el reloj.
    if (!bancas_) return;
    const nlohmann::json j = bancas_->estadoJson();
    const nlohmann::json al = j.value("al_aire", nlohmann::json());
    if (!al.is_object()) {
        dcnOrador_.clear();
        return;
    }
    const std::string id = al.value("id", std::string()), banca = al.value("banca", std::string());
    const std::string nombre = al.value("nombre", std::string());
    const int asignado = j.value("asignado_s", 0), usado = static_cast<int>(j.value("usado_s", 0LL));
    if (asignado <= 0) return;
    const bool remoto = sesionRemota_ && sesionRemota_->tienePalabra(id);
    const bool central = !remoto && dcn_ && dcn_->conectada() && !banca.empty() && dcn_->tieneUnidad(banca);
    const std::string clave = id + "@" + std::to_string(j.value("desde_ms", 0LL));
    const auto ignorar = [](bool, const nlohmann::json&, const std::string&) {};
    if (clave != dcnOrador_) {
        dcnOrador_ = clave;
        dcnAvisos_ = 0;
        if (central) dcn_->control("tiempo", {{"limite_min", (asignado + 59) / 60}, {"reloj", true}}, ignorar);
    }
    const int restante = asignado - usado;
    // El aviso queda en la bitácora del evento: en reserva no lleva el nombre.
    const bool reservada = sesion_ && sesion_->reservada();
    const QString quien = reservada ? tr("Quien habla") : banca.empty() ? QString::fromStdString(nombre)
                                        : tr("%1 (banca %2)").arg(QString::fromStdString(nombre), QString::fromStdString(banca));
    if (restante <= 60 && restante > 0 && !(dcnAvisos_ & 1)) {
        dcnAvisos_ |= 1;
        emit notify(tr("%1: queda 1 minuto").arg(quien), "warn");
        if (remoto) sesionRemota_->avisoTiempo(id, "ultimo_minuto");
        if (central) dcn_->control("tiempo", {{"banca", banca}, {"aviso", "ultimo_minuto"}}, ignorar);
        if (!reservada) p_.bus.publicar("oradores/tiempo", {{"id", id}, {"banca", banca}, {"aviso", "ultimo_minuto"}});
    }
    if (restante <= 0 && !(dcnAvisos_ & 2)) {
        dcnAvisos_ |= 3;
        emit notify(tr("%1: se terminó su tiempo").arg(quien), "error");
        if (remoto) sesionRemota_->avisoTiempo(id, "terminado");
        if (central) dcn_->control("tiempo", {{"banca", banca}, {"aviso", "terminado"}}, ignorar);
        if (!reservada) p_.bus.publicar("oradores/tiempo", {{"id", id}, {"banca", banca}, {"aviso", "terminado"}});
    }
}

void AsambleaViewModel::actualizarRanurasBanca(bool forzar) {
    if (!bancas_ || !cuerpo_) return;
    // Quién va en cada ranura: en un debate, A y B; si no, quien tiene la palabra. Al
    // que habla desde el navegador no se le pone cámara (tiene la suya: el remoto).
    std::vector<std::string> ids;
    if (debate_ && debate_->activo()) {
        // Los de la sala, en orden (ranura 1 y 2): con uno remoto, el de la sala va en
        // la 1 (la escena «sala y remoto» es banca 1 + el remoto).
        if (!debate_->aEsRemoto()) ids.push_back(debate_->idA());
        if (!debate_->bEsRemoto()) ids.push_back(debate_->idB());
    } else {
        const std::string id = bancas_->alAireId();
        bool remoto = false;
        if (sesionRemota_ && !id.empty()) {
            const std::vector<std::string> conPalabra = sesionRemota_->conPalabraTodos();
            remoto = std::find(conPalabra.begin(), conPalabra.end(), id) != conPalabra.end();
        }
        ids.push_back(remoto ? std::string() : id);
    }
    if (ids.size() > static_cast<std::size_t>(ApiMotor::kRanurasBanca)) ids.resize(ApiMotor::kRanurasBanca);
    std::vector<ApiMotor::RanuraBanca> ranuras;
    for (const std::string& id : ids) {
        ApiMotor::RanuraBanca r;
        const nlohmann::json i = id.empty() ? nlohmann::json::object() : cuerpo_->cuerpo().buscar(id);
        const nlohmann::json t = i.value("preset_ptz", nlohmann::json::object()); // la toma de su banca
        const QString camara = QString::fromStdString(t.value("camara", std::string()));
        if (!camara.isEmpty()) {
            r.entrada = camara.toStdString();
            const QVariantMap d = p_.camaras.datosPosicion(camara, QString::fromStdString(t.value("posicion", std::string())));
            // Digital (sin motor): la ventana de la posición, recortada de la toma entera.
            // Motorizada: la cámara entera (la cabeza ya fue a la posición al dar la palabra).
            if (d.value("existe").toBool() && d.value("digital").toBool() && !d.value("motorizada").toBool()) {
                const double z = std::max(1.0, d.value("zoom").toDouble());
                const double x = d.value("x").toDouble(), y = d.value("y").toDouble(), m = 0.5 / z;
                r.entera = d.value("recorteDigital").toBool();
                r.recorte[0] = static_cast<float>(std::max(0.0, x - m));
                r.recorte[1] = static_cast<float>(std::max(0.0, y - m));
                r.recorte[2] = static_cast<float>(std::max(0.0, 1.0 - (x + m)));
                r.recorte[3] = static_cast<float>(std::max(0.0, 1.0 - (y + m)));
            }
        }
        ranuras.push_back(r);
    }
    p_.ventanilla.pedir("asamblea_ranuras", [&rt = p_.rt, ranuras = std::move(ranuras), forzar]() mutable {
        rt.engine().setRanurasBanca(std::move(ranuras), forzar);
    });
}

nlohmann::json AsambleaViewModel::paraLaWeb() const {
    nlohmann::json sala = nlohmann::json::object();
    const auto publicoDe = [](const nlohmann::json& i) {
        nlohmann::json pu{{"nombre", i.value("nombre", std::string())}};
        for (const char* k : {"bloque", "cargo"})
            if (i.contains(k) && i[k].is_string() && !i[k].get<std::string>().empty()) pu[k] = i[k];
        return pu;
    };
    // Reservada: la página no dice quién habla ni de qué se habla. Levantada tampoco: nadie habla ya, y
    // si se levantó en reserva, lo último que quedó puesto es reservado.
    // De un ensayo no cuenta nada: ni quién habla, ni en qué está.
    const bool ensayo = sesion_->ensayo();
    const bool reservada = ensayo || sesion_->reservada() || sesion_->situacion() == "levantada";
    if (!reservada) {
        const nlohmann::json b = bancas_->estadoJson();
        nlohmann::json fila = nlohmann::json::array();
        // Quien se sentó desde los micrófonos de mesa no es del cuerpo: su nombre lo cuenta el oficio.
        const auto deMicrofono = [this](const nlohmann::json& i) {
            return asamblea::Cuerpo::esDeMicrofono(cuerpo_->cuerpo().buscar(i.value("id", std::string())));
        };
        for (const auto& i : b.value("cola", nlohmann::json::array()))
            if (!deMicrofono(i)) fila.push_back(publicoDe(i));
        nlohmann::json alAire = b.value("al_aire", nlohmann::json());
        if (alAire.is_object() && deMicrofono(alAire)) alAire = nullptr;
        if (alAire.is_object() || !fila.empty()) {
            nlohmann::json o{{"fila", fila}};
            if (alAire.is_object()) {
                o["habla"] = publicoDe(alAire);
                o["asignadoSeg"] = b.value("asignado_s", 0);
                // Cuándo se le termina el tiempo (hora absoluta): la página cuenta sola.
                o["hastaMs"] = b.value("desde_ms", 0LL) + b.value("asignado_s", 0LL) * 1000;
            }
            sala["oradores"] = o;
        }
    }
    {
        nlohmann::json puntos = nlohmann::json::array();
        for (const auto& pt : ensayo ? ordenDia_->sinTratar() : ordenDia_->publicos(sesion_->situacion() == "levantada"))
            puntos.push_back({{"n", pt.value("n", 0)}, {"titulo", pt.value("titulo", std::string())},
                              {"expediente", pt.value("expediente", std::string())},
                              {"estado", pt.value("estado", std::string())},
                              {"resultado", pt.value("resultado", std::string())}});
        if (!puntos.empty()) sala["ordenDelDia"] = puntos;
    }
    {
        const nlohmann::json q = quorum_->estado();
        if (q.value("configurado", false) && !ensayo)
            sala["quorum"] = {{"configurado", true}, {"presentes", q.value("presentes", 0)},
                              {"necesarios", q.value("necesarios", 0)}, {"hay", q.value("hay_quorum", false)}};
    }
    // La asamblea: el cuerpo, quién está presente (conectado desde el navegador y
    // habilitado, o presente en su banca según la central), quién habla, el quórum,
    // el punto en tratamiento y los resultados oficiales. La página solo lo muestra si
    // el evento es una asamblea.
    std::set<std::string> remotos;
    for (const auto& b : sesionRemota_->presentesBancas()) remotos.insert(b);
    const nlohmann::json porBanca = hijoObjeto(hijoObjeto(dcn_->estado(), "asistencia"), "por_banca");
    const std::string hablaId = reservada ? std::string() : hijoObjeto(bancas_->estadoJson(), "al_aire").value("id", std::string());
    const std::vector<std::string> enBanca = ensayo ? std::vector<std::string>{} : sesion_->presentes();
    nlohmann::json integrantes = nlohmann::json::array();
    nlohmann::json porId = nlohmann::json::object(); // id → lo público del integrante (para el recinto)
    std::map<std::string, std::pair<int, int>> bloques; // bloque → {presentes, total}
    int presentes = 0;
    for (const auto& i : cuerpo_->cuerpo().integrantes()) {
        if (asamblea::Cuerpo::esDeMicrofono(i)) continue;
        const std::string banca = i.value("banca", std::string());
        const bool remoto = !banca.empty() && remotos.count(banca);
        const bool enSala = !banca.empty() && ((porBanca.is_object() && porBanca.value(banca, false)) ||
                                               (!remoto && std::find(enBanca.begin(), enBanca.end(), i.value("id", std::string())) != enBanca.end()));
        nlohmann::json pu{{"nombre", i.value("nombre", std::string())}, {"banca", banca},
                          {"presente", remoto || enSala}, {"lugar", remoto ? "remoto" : enSala ? "sala" : ""},
                          {"habla", !hablaId.empty() && i.value("id", std::string()) == hablaId}};
        for (const char* k : {"bloque", "cargo"})
            if (i.contains(k) && i[k].is_string() && !i[k].get<std::string>().empty()) pu[k] = i[k];
        if (remoto || enSala) ++presentes;
        auto& bl = bloques[i.value("bloque", std::string())];
        ++bl.second;
        if (remoto || enSala) ++bl.first;
        if (i.contains("id") && i["id"].is_string()) porId[i["id"].get<std::string>()] = pu;
        integrantes.push_back(pu);
    }
    nlohmann::json asam{{"cuerpo", cuerpo_->cuerpo().nombre()}, {"integrantes", integrantes},
                        {"presentes", presentes}, {"total", static_cast<int>(integrantes.size())}};
    // Los bloques (para ver de un vistazo cuántos de cada uno están).
    nlohmann::json bjs = nlohmann::json::array();
    for (const auto& [nombre, n] : bloques)
        if (!nombre.empty()) bjs.push_back({{"bloque", nombre}, {"presentes", n.first}, {"total", n.second}});
    asam["bloques"] = bjs;
    // El recinto: dónde está sentado cada uno (fila 0 la de adelante, la más cerca de
    // la presidencia; columna 0 la de la izquierda vista desde la cabina) y cómo se
    // dibuja (grilla, hemiciclo o lista). Solo lo público: sin presets ni micrófonos.
    {
        const nlohmann::json r = cuerpo_->cuerpo().recinto(true);
        // (x, y: ubicada a mano en el hemiciclo; la presidencia va en la mesa.)
        const auto publico = [&porId](const nlohmann::json& l) {
            nlohmann::json x{{"banca", l.value("banca", std::string())}, {"fila", l.value("fila", 0)},
                             {"columna", l.value("columna", 0)}};
            for (const char* k : {"x", "y"})
                if (l.contains(k)) x[k] = l[k];
            const std::string id = hijoObjeto(l, "integrante").value("id", std::string());
            if (!id.empty() && porId.contains(id)) {
                const auto& pu = porId[id];
                for (const char* k : {"nombre", "bloque", "cargo", "presente", "lugar", "habla"})
                    if (pu.contains(k)) x[k] = pu[k];
            }
            return x;
        };
        nlohmann::json lugares = nlohmann::json::array();
        for (const auto& l : r.value("bancas", nlohmann::json::array())) lugares.push_back(publico(l));
        if (!lugares.empty()) {
            asam["recinto"] = {{"distribucion", r.value("distribucion", std::string("grilla"))},
                               {"filas", r.value("filas", 0)}, {"columnas", r.value("columnas", 0)},
                               {"bancas", lugares}};
            if (r.contains("presidencia")) asam["recinto"]["presidencia"] = publico(r["presidencia"]);
        }
    }
    {
        const nlohmann::json q = quorum_->estado();
        if (q.value("configurado", false) && !ensayo)
            asam["quorum"] = {{"presentes", q.value("presentes", 0)}, {"necesarios", q.value("necesarios", 0)},
                              {"hay", q.value("hay_quorum", false)}, {"miembros", q.value("miembros", 0)}};
        nlohmann::json vots = nlohmann::json::array();
        for (const auto& o : ensayo ? nlohmann::json::array() : quorum_->publicos())
            vots.push_back({{"asunto", o.value("asunto", std::string())}, {"punto", o.value("punto", 0)},
                            {"afirmativos", o.value("afirmativos", 0)}, {"negativos", o.value("negativos", 0)},
                            {"abstenciones", o.value("abstenciones", 0)}, {"aprobado", o.value("aprobado", false)}});
        for (std::size_t k = 0; k < vots.size(); ++k)
            if (const nlohmann::json of = quorum_->publicos(); of[k].contains("desempate")) vots[k]["desempate"] = of[k]["desempate"];
        asam["votaciones"] = vots;
    }
    {
        const nlohmann::json a = ordenDia_->actualPublico();
        if (!reservada && a.is_object() && a.value("n", 0) > 0)
            asam["punto"] = {{"n", a.value("n", 0)}, {"titulo", a.value("titulo", std::string())},
                             {"expediente", a.value("expediente", std::string())}};
    }
    if (sesion_->situacion() != "sin_abrir" && !ensayo) {
        const nlohmann::json s = sesion_->estado();
        asam["sesion"] = {{"estado", s.value("estado", std::string())}, {"desdeMs", s.value("desde_ms", 0LL)},
                          {"vuelveMs", s.value("vuelve_ms", 0LL)}};
        // Qué se está votando, sin cómo va: el resultado se publica cuando se proclama.
        if (const nlohmann::json v = s.value("votacion", nlohmann::json()); !reservada && v.is_object())
            asam["sesion"]["vota"] = v.value("asunto", std::string());
    }
    sala["asamblea"] = asam;
    return sala;
}

nlohmann::json AsambleaViewModel::expedientesPublico() const {
    const bool ensayo = sesion_->ensayo();
    const nlohmann::json oficiales = ensayo ? nlohmann::json::array() : quorum_->publicos();
    nlohmann::json l = nlohmann::json::array();
    for (const auto& p : ensayo ? ordenDia_->sinTratar() : ordenDia_->publicos(sesion_->situacion() == "levantada")) {
        const int n = p.value("n", 0);
        nlohmann::json e{{"id", "p" + std::to_string(n)}, {"numero", p.value("expediente", std::string())}, {"votos", nullptr}};
        for (const char* k : {"titulo", "autor", "comision", "mayoria", "resumen", "estado", "resultado"}) e[k] = p.value(k, std::string());
        e["inicio_ms"] = p.value("inicio_ms", 0LL); // conVideo lo cambia por el momento del video
        // La última votación que vale de este punto (en particular, después de en general).
        for (const auto& o : oficiales) {
            if (o.value("punto", 0) != n) continue;
            e["votos"] = {{"si", o.value("afirmativos", 0)}, {"no", o.value("negativos", 0)}, {"abstenciones", o.value("abstenciones", 0)}};
            e["aprobado"] = o.value("aprobado", false);
            e["mayoria"] = o.value("mayoria", std::string());
            e.erase("nominal");
            e.erase("desempate");
            if (o.contains("desempate")) e["desempate"] = o["desempate"];
            // Solo la votación nominal es pública voto por voto (no una planilla ni los celulares).
            if (o.value("metodo", std::string()) != "nominal") continue;
            nlohmann::json nominal = nlohmann::json::array();
            for (const auto& x : o.value("nominal", nlohmann::json::array())) {
                const std::string v = x.value("voto", std::string());
                nominal.push_back({{"nombre", x.value("nombre", std::string())}, {"bloque", x.value("bloque", std::string())},
                                   {"banca", x.value("banca", std::string())},
                                   {"voto", v == "afirmativo" ? "si" : v == "negativo" ? "no" : v}});
            }
            e["nominal"] = nominal;
        }
        l.push_back(e);
    }
    return {{"expedientes", decisiones_->conVideo(sesionAbrioMs(), std::move(l))}};
}

nlohmann::json AsambleaViewModel::quorumEstado() const { return quorum_->estado(); }
nlohmann::json AsambleaViewModel::sesionEstado() const { return sesion_->estadoSinReservados(); }
bool AsambleaViewModel::sesionLevantada() const { return sesion_->situacion() == "levantada"; }
nlohmann::json AsambleaViewModel::rotulos(const std::string& tema, const std::string& colores) const {
    return asamblea::rotulosDeSesion(sesion_->estado(), quorum_->oficiales(), ordenDia_->actualPublico(), tema, cuerpo_->cuerpo().lugares(), colores);
}

std::string AsambleaViewModel::sesionAccion(const nlohmann::json& a) {
    const std::string acc = a.value("accion", std::string()), motivo = a.value("motivo", std::string());
    if (acc == "abrir") return sesion_->abrir(motivo);
    if (acc == "cuarto_intermedio") return sesion_->intermedio(a.value("minutos", 0));
    if (acc == "reservar") return sesion_->reservar(motivo);
    if (acc == "reanudar") return sesion_->reanudar();
    if (acc == "levantar") return sesion_->levantar();
    if (acc == "reabrir") return sesion_->reabrir();
    if (acc == "sacar_placa") return sesion_->destapar();
    if (acc == "motivo_reserva") return sesion_->motivoReserva(motivo);
    if (acc == "ensayo") return sesion_->ponerEnsayo(a.value("ensayo", true));
    if (acc == "nota") return sesion_->nota({{"texto", a.value("texto", std::string())}, {"punto", a.value("punto", 0)}, {"orador", a.value("orador", std::string())}});
    if (acc == "nueva") return sesion_->nueva(a.value("con_pendientes", false));
    if (acc == "publicar" || acc == "retirar") return publicarDecisiones(acc == "publicar");
    return sesion_->presente(a.value("integrante", std::string()), acc == "presente");
}

std::string AsambleaViewModel::sesionVotacion(const nlohmann::json& a, nlohmann::json& queda) {
    const std::string acc = a.value("accion", std::string());
    std::string e;
    if (acc == "abrir") e = sesion_->votacionAbrir(a);
    else if (acc == "votar") e = sesion_->votar(a.value("integrante", std::string()), a.value("voto", std::string()));
    else if (acc == "contar") e = sesion_->contar(a);
    else if (acc == "proclamar") e = sesion_->proclamar(a.value("desempate", std::string()), a.value("motivo", std::string()));
    else e = sesion_->votacionAnular(a.value("motivo", std::string()));
    if (!e.empty()) return e;
    queda = {{"votacion", sesion_->estadoSinReservados()["votacion"]}};
    if (acc == "proclamar") queda["resultado"] = quorum_->sinReservados().back();
    return {};
}

std::int64_t AsambleaViewModel::sesionAbrioMs() const { return sesion_->estado().value("abrio_ms", 0LL); }

bool AsambleaViewModel::decisionesPublicadas() const { return decisiones_->publicada(sesionAbrioMs()); }

nlohmann::json AsambleaViewModel::temasDelDia() const {
    nlohmann::json l = nlohmann::json::array();
    for (const auto& p : ordenDia_->puntos())
        l.push_back({{"n", p.value("n", 0)}, {"titulo", p.value("titulo", std::string())}, {"expediente", p.value("expediente", std::string())}});
    return l;
}

void AsambleaViewModel::seguirDocumentos() {
    nlohmann::json ahora = temasDelDia();
    if (ahora == temas_) return;
    // Sin temas (se está por cargar otro orden del día) todavía no se sabe a dónde van.
    if (ahora.empty()) return;
    const std::map<int, int> van = asamblea::adondeFueron(temas_, ahora);
    temas_ = std::move(ahora);
    evento::Documentos docs(p_.rt.dataRoot());
    for (const auto& d : docs.lista()) {
        const nlohmann::json antes = d.value("puntos", nlohmann::json::array());
        nlohmann::json puntos = nlohmann::json::array();
        for (const auto& n : antes)
            if (n.is_number_integer() && van.contains(n.get<int>())) puntos.push_back(van.at(n.get<int>()));
        if (puntos != antes) docs.editar(d.value("id", std::string()), {{"puntos", puntos}});
    }
}

void AsambleaViewModel::guardarDecisiones() {
    const std::int64_t abrio = sesionAbrioMs();
    nlohmann::json expedientes = expedientesPublico().value("expedientes", nlohmann::json::array());
    // Sus papeles, por id: la página los muestra mientras sigan siendo públicos.
    for (const auto& d : evento::Documentos(p_.rt.dataRoot()).publicos())
        for (const auto& n : d.value("puntos", nlohmann::json::array()))
            for (auto& x : expedientes)
                if (n.is_number_integer() && x.value("id", std::string()) == "p" + std::to_string(n.get<int>())) x["documentos"].push_back(d["id"]);
    const QString nombre = p_.evento ? p_.evento->guionVm().guion().value("nombre").toString() : QString();
    decisiones_->publicar(abrio, QDateTime::fromMSecsSinceEpoch(abrio).toString("yyyy-MM-dd").toStdString(), nombre.toStdString(),
                          expedientes);
}

QVariantList AsambleaViewModel::sesionesGuardadas() const {
    // El índice que deja `archivar` (las de antes de este cambio no guardaban su acta: no están).
    QVariantList l;
    const nlohmann::json indice = config::leerObjeto(p_.rt.dataRoot() / "Config" / "sesiones" / "indice.json").value("sesiones", nlohmann::json::array());
    for (auto it = indice.rbegin(); it != indice.rend(); ++it) {
        const std::int64_t a = it->value("abrio", 0LL);
        l.push_back(QVariantMap{{"abrio", QVariant::fromValue<qint64>(a)},
                                {"fecha", QDateTime::fromMSecsSinceEpoch(a).toString("dd/MM/yyyy HH:mm")},
                                {"nombre", QString::fromStdString(it->value("nombre", std::string()))},
                                {"conActa", true}});
    }
    return l;
}

QString AsambleaViewModel::rehacerActa(qint64 abrio) {
    const auto mal = [this](const QString& e) {
        emit notify(e, "warn");
        return QString();
    };
    if (p_.evento == nullptr) return mal(tr("Abrí el evento para guardar el acta en su carpeta."));
    const nlohmann::json j = config::leerObjeto(p_.rt.dataRoot() / "Config" / "sesiones" / (std::to_string(abrio) + ".json"));
    if (j.empty()) return mal(tr("No encontré esa sesión guardada."));
    if (!j.contains("acta"))
        return mal(tr("Esa sesión se guardó con una versión anterior, que no guardaba el acta: solo quedan sus puntos y sus votaciones."));
    using ba::i18n::traducirEvento;
    const std::string nombre = j.value("nombre", std::string());
    const QString fecha = QDateTime::fromMSecsSinceEpoch(abrio).toString("dd/MM/yyyy");
    // El acta es del evento: va en su idioma.
    QString texto = "# " + QString::fromStdString(nombre.empty() ? traducirEvento("AsambleaViewModel", "Acta de la sesión") : nombre) + "\n\n" +
                    QString::fromStdString(ba::i18n::llenar(traducirEvento("AsambleaViewModel", "Sesión del %1."), {fecha.toStdString()})) + "\n\n" +
                    QString::fromStdString(j.value("acta", std::string())) + "---\n\n_" +
                    QString::fromStdString(ba::i18n::llenar(traducirEvento("AsambleaViewModel", "Rehecha el %1 con lo que se guardó al terminar la sesión."),
                                                            {QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm").toStdString()})) +
                    "_\n";
    const QString archivo = p_.evento->informeVm().guardarActa(texto);
    if (archivo.isEmpty()) return mal(tr("No hay una carpeta del evento donde guardar el acta."));
    return archivo;
}

std::string AsambleaViewModel::publicarDecisiones(bool si) {
    if (sesion_->situacion() != "levantada")
        return ba::i18n::traducir("asamblea", "Lo decidido se publica cuando la presidencia levanta la sesión.");
    if (si && sesion_->ensayo()) return ba::i18n::traducir("asamblea", "Fue un ensayo: no hay nada para publicar.");
    if (si) guardarDecisiones();
    else decisiones_->retirar(sesionAbrioMs());
    escribirDecisiones();
    emit decisionesCambio();
    return {};
}

bool AsambleaViewModel::publicarDecisionesUi(bool si) {
    const std::string e = publicarDecisiones(si);
    if (!e.empty()) emit notify(QString::fromStdString(e), "warn");
    return e.empty();
}

void AsambleaViewModel::escribirDecisiones() {
    const QString dir = p_.carpetaWeb ? p_.carpetaWeb() : QString();
    if (dir.isEmpty()) return;
    // La sesión de hoy ya está en la página: acá van las otras.
    const nlohmann::json j = decisiones_->paraLaWeb(sesionAbrioMs());
    const std::string firma = dir.toStdString() + "\n" + j.dump();
    if (firma == decisionesEscritas_) return;
    decisionesEscritas_ = firma;
    ba::persist::guardarJsonEnCola(std::filesystem::path(dir.toStdWString()) / "decisiones.json", j, -1);
}

// --- La sesión del cuerpo (asamblea/Sesion) ---------------------------------------------

void AsambleaViewModel::armarSesionDelCuerpo() {
    asamblea::Sesion::Ganchos g;
    g.integrantes = [this]() { return cuerpo_->cuerpo().integrantes(); };
    g.conectados = [this]() {
        std::vector<std::string> ids = sesionRemota_->presentesIds();
        // La central simulada (la de la plantilla de ejemplo) da presentes a todos: esa no cuenta.
        if (!dcn_->conectada() || dcn_->simulada()) return ids;
        const nlohmann::json porBanca = hijoObjeto(hijoObjeto(dcn_->estado(), "asistencia"), "por_banca");
        for (const auto& i : cuerpo_->cuerpo().integrantes())
            if (const std::string b = i.value("banca", std::string()); !b.empty() && porBanca.value(b, false))
                ids.push_back(i.value("id", std::string()));
        return ids;
    };
    g.quorum = [this]() { return quorum_->estado(); };
    g.tapar = [this](bool t, const std::string& texto) { taparSalidas(t, texto); };
    g.reservar = [this](bool r) {
        // El turno que venía de la reserva se termina, sin tocar los micrófonos: si siguiera, la página
        // y el rótulo dirían quién tenía la palabra ahí adentro y hace cuánto.
        if (!r) bancas_->dejarDeSeguir();
        mcp::Traza::callar(r);
        ordenDia_->reservar(r);
        // Con la sesión ya levantada no se vuelve a grabar solo.
        if (!r && sesion_->situacion() != "abierta") olvidarFrenadas();
        frenarGuardado(r, true);
    };
    g.pausar = [this](bool p) {
        if (!p && sesion_->situacion() != "abierta") olvidarFrenadas();
        frenarGuardado(p, false);
    };
    g.algoAbierto = [this](bool reservada) { return algoSinTapar(reservada); };
    g.cargarOficial = [this](const nlohmann::json& r) { return votaciones_->cargarOficial(r); };
    g.celulares = [this](const std::string& tema) {
        // Con la central conectada, los celulares la siguen a ella.
        if (dcn_->conectada()) return;
        if (!tema.empty()) {
            votosVistos_.clear();
            if (const std::string e = votaciones_->abrirEnCelulares(tema, "si_no_abstencion", 0); !e.empty() && sesionRemota_->presentes() > 0)
                emit notify(QString::fromStdString(e), "warn");
            return;
        }
        const nlohmann::json v = sesionRemota_->votacion();
        const std::string est = v.value("estado", std::string());
        if (v.value("origen", std::string()) != "app" || (est != "abierta" && est != "pausada")) return;
        sesionRemota_->cerrarVotacion();
        // Los celulares ven el resultado de toda la sala, no solo el suyo. Si se anuló, ninguno.
        const nlohmann::json of = quorum_->publicos();
        if (!of.empty() && of.back().value("asunto", std::string()) == v.value("tema", std::string()))
            sesionRemota_->mostrarResultado({{"afirmativo", of.back().value("afirmativos", 0)},
                                             {"negativo", of.back().value("negativos", 0)},
                                             {"abstencion", of.back().value("abstenciones", 0)}});
    };
    g.levantado = [this](bool l) { ordenDia_->levantar(l); };
    g.archivar = [this](std::int64_t abrio) {
        // La sesión entera queda guardada aparte (sin esto pasaría al acta y a la página de la que sigue): lo
        // votado, la asistencia, las horas y las notas, y el anexo del acta como estaba, para poder rehacerla.
        // Es el disco de la mesa: lo reservado va como se guarda hoy en Config, y el anexo es el público.
        ba::persist::guardarJsonEnCola(p_.rt.dataRoot() / "Config" / "sesiones" / (std::to_string(abrio) + ".json"),
                                       {{"puntos", ordenDia_->puntos()}, {"votaciones", quorum_->oficiales()},
                                        {"sesion", sesion_->estado()}, {"acta", anexoDelActa().toStdString()},
                                        {"nombre", p_.evento ? p_.evento->guionVm().guion().value("nombre").toString().toStdString() : std::string()}});
        const std::filesystem::path indice = p_.rt.dataRoot() / "Config" / "sesiones" / "indice.json";
        nlohmann::json l = config::leerObjeto(indice).value("sesiones", nlohmann::json::array());
        l.push_back({{"abrio", abrio}, {"nombre", p_.evento ? p_.evento->guionVm().guion().value("nombre").toString().toStdString() : std::string()}});
        ba::persist::guardarJsonEnCola(indice, {{"sesiones", l}});
    };
    g.deCero = [this](std::int64_t, bool conPendientes) {
        quorum_->limpiarOficiales();
        if (conPendientes) ordenDia_->dejarSinTratar();
        else ordenDia_->volverAlComienzo();
        // Un tema agregado en reserva sigue oculto en la que viene: que la mesa decida si se dice.
        int ocultos = 0;
        for (const auto& p : ordenDia_->puntos()) ocultos += p.value("oculto", false) ? 1 : 0;
        if (ocultos > 0)
            emit notify(tr("Pasan %1 temas agregados en sesión reservada: la página no los muestra hasta que se traten en público "
                           "o los muestres desde el orden del día.").arg(ocultos), "warn");
    };
    sesion_ = std::make_unique<asamblea::Sesion>(p_.rt.dataRoot(), std::move(g));
    quorum_->setReservada([this]() { return sesion_->reservada(); });
    sesionRemota_->setReservada([this]() { return sesion_ && sesion_->reservada(); });
    quorum_->setPresentesAlLevantar([this]() { return sesion_->presentesAlLevantar(); });
    connect(sesion_.get(), &asamblea::Sesion::notify, this, &AsambleaViewModel::notify);
    // La asistencia de la sesión es la del quórum; y lo que cambia el quórum, cambia la sesión.
    connect(sesion_.get(), &asamblea::Sesion::cambio, quorum_.get(), &asamblea::Quorum::cambio);
    connect(sesionRemota_.get(), &asamblea::SesionRemota::cambio, sesion_.get(), [this]() {
        sumarVotosDeCelulares();
        sesion_->refrescar();
    });
    connect(dcn_.get(), &asamblea::ConferenciaDcn::cambio, sesion_.get(), &asamblea::Sesion::refrescar);
    connect(cuerpo_.get(), &asamblea::CuerpoViewModel::cambio, sesion_.get(), &asamblea::Sesion::refrescar);
    // Cada votación oficial deja su resultado en el punto que se votó.
    const auto resultados = [this]() {
        std::map<int, std::string> r, enReserva;
        for (const auto& o : quorum_->oficiales()) {
            const int n = o.value("punto", 0);
            if (n <= 0 || o.contains("anulada")) continue;
            // Va al acta y a la página: en el idioma del evento. Lo votado en reserva, solo a la mesa.
            (o.value("reservada", false) ? enReserva : r)[n] = asamblea::Quorum::enPalabras(o);
        }
        ordenDia_->resultados(r, enReserva);
        // Se corrigió algo de una sesión ya publicada (una votación anulada): la página también.
        if (sesion_->situacion() == "levantada" && decisiones_ && decisionesPublicadas()) guardarDecisiones();
    };
    connect(quorum_.get(), &asamblea::Quorum::oficialesCambio, this, resultados);
    decisiones_ = std::make_unique<asamblea::Decisiones>(p_.rt.dataRoot());
    connect(ordenDia_.get(), &asamblea::OrdenDelDia::cambio, this, [this]() {
        if (p_.video && sesion_->situacion() != "sin_abrir") decisiones_->anotarVideo(sesionAbrioMs(), p_.video());
        seguirDocumentos();
    });
    temas_ = temasDelDia();
    connect(sesion_.get(), &asamblea::Sesion::cambio, this, [this]() {
        // Se reabrió una sesión ya publicada: lo decidido puede cambiar, se vuelve a publicar al levantar.
        if (sesion_->situacion() != "levantada" && sesion_->situacion() != "sin_abrir" && decisionesPublicadas()) decisiones_->retirar(sesionAbrioMs());
        escribirDecisiones(); // con otra sesión, la anterior pasa a las ya decididas
        emit decisionesCambio();
    });
    // El programa se cerró con la sesión tapada: lo primero es volver a cerrar todo.
    if (sesion_->reservada()) ordenDia_->reservar(true);
    mcp::Traza::callar(sesion_->reservada());
    QTimer::singleShot(0, this, [this]() { sesion_->retomar(); });
}

void AsambleaViewModel::sumarVotosDeCelulares() {
    const nlohmann::json v = sesionRemota_->votacion();
    const nlohmann::json mia = sesion_->estado().value("votacion", nlohmann::json());
    if (!mia.is_object() || mia.value("metodo", std::string()) != "nominal") return;
    if (v.value("origen", std::string()) != "app" || v.value("tema", std::string()) != mia.value("asunto", std::string())) return;
    // Cada voto se suma una vez: si después la mesa lo corrige, el viejo no lo pisa.
    for (const auto& x : v.value("votos", nlohmann::json::array())) {
        const std::string id = x.value("id", std::string());
        const std::int64_t ms = x.value("ms", 0LL);
        if (id.empty() || votosVistos_[id] == ms) continue;
        votosVistos_[id] = ms;
        sesion_->votar(id, x.value("opcion", std::string()), "celular");
    }
}

nlohmann::json AsambleaViewModel::oradorPublico() const {
    // En reserva no se dice; levantada, nadie habla ya (y lo último que quedó puesto puede ser reservado).
    if (sesion_ && (sesion_->reservada() || sesion_->situacion() == "levantada")) return nlohmann::json::object();
    return bancas_->oradorParaZocalo();
}

void AsambleaViewModel::taparSalidas(bool tapar, const std::string& texto) {
    std::vector<std::string> salidas;
    for (const FotoMotor::Salida& s : p_.ventanilla.foto().salidas) salidas.push_back(s.porOmision ? std::string() : s.id);
    if (salidas.empty()) salidas.emplace_back();
    // La placa es de la sesión: ni «Salir en vivo», ni los botones, ni el asistente la sacan. Con la
    // sesión levantada queda puesta, pero la puede sacar cualquiera.
    const std::string situacion = sesion_->situacion();
    const std::string porque = situacion == "intermedio" ? tr("La sesión está en cuarto intermedio: se destapa con «Reanudar».").toStdString()
                                                         : tr("La sesión está reservada: se destapa con «Volver a pública».").toStdString();
    p_.ventanilla.pedir(
        this, "sesion_placa",
        [&rt = p_.rt, salidas, tapar, texto, porque, suelta = situacion == "levantada", reservada = situacion == "reservada"]() {
            emision::SeguridadAire aire(rt);
            std::string error;
            for (const std::string& s : salidas)
                // Al tapar, de golpe: durante un fundido todavía se vería.
                if (const std::string e = aire.placa(tapar, texto, {}, tapar ? 0 : 600, s, "bajar", {"sesion", porque, true, reservada}); !e.empty()) error = e;
                else if (tapar && suelta) aire.soltarPlaca("sesion", s);
            return error;
        },
        [this](const std::string& e) {
            if (!e.empty()) emit notify(tr("La placa no se pudo cambiar: %1").arg(QString::fromStdString(e)), "error");
        });
}

bool AsambleaViewModel::algoSinTapar(bool reservada) const {
    const FotoMotor& f = p_.ventanilla.foto();
    for (const FotoMotor::Salida& s : f.salidas) {
        if (reservada && (s.grabando || s.grabacionPendiente)) return true;
        if (s.sale && !(s.placa.value("placa", false) && s.placa.value("placa_audio", false))) return true;
    }
    return !f.isos.empty() || f.limpia.value("activa", false) || (reservada && hijoObjeto(f.grabacion, "replay").value("activa", false));
}

void AsambleaViewModel::olvidarFrenadas() {
    frenadas_.clear();
    frenadasAparte_.clear();
    frenadaRepeticion_.clear();
}

void AsambleaViewModel::frenarGuardado(bool frenar, bool todo) {
    if (p_.pausarTranscripcion) p_.pausarTranscripcion(frenar);
    const FotoMotor& f = p_.ventanilla.foto();
    if (frenar) {
        for (const FotoMotor::Salida& s : f.salidas)
            if (todo && s.grabando && std::find(frenadas_.begin(), frenadas_.end(), s.id) == frenadas_.end()) frenadas_.push_back(s.id);
        for (const auto& i : f.isos)
            if (const std::string n = i.value("fuente", std::string());
                std::find(frenadasAparte_.begin(), frenadasAparte_.end(), n) == frenadasAparte_.end())
                frenadasAparte_.push_back(n);
        if (f.limpia.value("activa", false))
            emit notify(tr("Se cortó la señal limpia: salía sin la placa. Prendela de nuevo cuando siga la sesión."), "warn");
        std::vector<std::string> salidas;
        for (const FotoMotor::Salida& s : f.salidas) salidas.push_back(s.id);
        p_.ventanilla.pedir(
            this, "sesion_reservar",
            [&rt = p_.rt, salidas, todo]() {
                std::map<std::string, int> repeticion;
                for (const std::string& s : salidas) {
                    rt.detenerSenalLimpia(s);
                    // La grabación principal lleva la placa: en el cuarto intermedio sigue.
                    if (!todo) continue;
                    rt.stopRecording(s);
                    // La repetición guarda los últimos minutos aunque nadie grabe.
                    const nlohmann::json r = rt.engine().replayEstado(s);
                    if (!r.value("activa", false)) continue;
                    repeticion[s] = r.value("segundos", 0);
                    rt.engine().setReplay(0, {}, {}, s);
                }
                rt.stopAllSourceRecordings();
                return repeticion;
            },
            [this](const std::map<std::string, int>& r) { frenadaRepeticion_.insert(r.begin(), r.end()); });
        return;
    }
    p_.ventanilla.pedir(
        this, "sesion_publica",
        [&rt = p_.rt, grabar = std::exchange(frenadas_, {}), aparte = std::exchange(frenadasAparte_, {}),
         repeticion = std::exchange(frenadaRepeticion_, {})]() {
            std::string error;
            // Vuelve lo que ya se estaba grabando, con la placa todavía puesta (se saca después).
            rt.reglasAire().soltarGuardado("sesion");
            const salidas::ReglasAire::Retoma retoma(rt.reglasAire());
            for (const std::string& s : grabar)
                if (!rt.startRecording(s)) error = rt.lastError();
            for (const std::string& s : aparte)
                if (const std::string e = rt.grabarAparte(s); !e.empty()) error = e;
            for (const auto& [s, segundos] : repeticion)
                if (const std::string e = rt.ponerReplay(segundos, s); !e.empty()) error = e;
            return error;
        },
        [this](const std::string& e) {
            if (!e.empty()) emit notify(tr("La grabación no volvió a empezar: %1").arg(QString::fromStdString(e)), "error");
        });
}

void AsambleaViewModel::completarVinculos(QJsonObject& ctx) const {
    // El punto del orden del día que se está tratando: {punto.texto}, {punto.n}…
    {
        const nlohmann::json pt = ordenDia_->actualPublico();
        if (!pt.empty())
            ctx["punto"] = QJsonObject{{"n", pt.value("n", 0)},
                                       {"titulo", QString::fromStdString(pt.value("titulo", std::string()))},
                                       {"expediente", QString::fromStdString(pt.value("expediente", std::string()))},
                                       // Sale al aire (rótulos): en el idioma del evento. El
                                       // contexto se arma en cada vuelta de los vínculos.
                                       {"texto", QString::fromStdString(ba::i18n::llenar(
                                                     ba::i18n::traducirEvento("AsambleaViewModel", "Punto %1: %2"),
                                                     {std::to_string(pt.value("n", 0)), pt.value("titulo", std::string())}))}};
    }
    // Un orador presencial (banca) al aire manda sobre el de la sala.
    {
        const nlohmann::json b = oradorPublico();
        if (!b.empty())
            ctx["orador"] = QJsonDocument::fromJson(QByteArray::fromStdString(b.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).object();
    }
    // El quórum de ahora y la última votación oficial (asamblea/Quorum), para
    // las placas de la asamblea: {quorum.texto}, {votacion.resultado}…
    {
        const nlohmann::json q = quorum_->estado();
        if (q.value("configurado", false))
            ctx["quorum"] = QJsonObject{
                {"presentes", q.value("presentes", 0)},
                {"necesarios", q.value("necesarios", 0)},
                {"miembros", q.value("miembros", 0)},
                {"hay", q.value("hay_quorum", false)},
                {"estado", QString::fromStdString(q.value("hay_quorum", false)
                                                      ? ba::i18n::traducirEvento("AsambleaViewModel", "CON QUÓRUM")
                                                      : ba::i18n::traducirEvento("AsambleaViewModel", "SIN QUÓRUM"))},
                {"texto", QString::fromStdString(ba::i18n::llenar(ba::i18n::traducirEvento("AsambleaViewModel", "%1 presentes de %2"),
                                                                  {std::to_string(q.value("presentes", 0)),
                                                                   std::to_string(q.value("miembros", 0))}))}};
        if (const nlohmann::json v = quorum_->ultimaPublica(); !v.empty()) {
            ctx["votacion"] = QJsonObject{
                {"asunto", QString::fromStdString(v.value("asunto", std::string()))},
                {"afirmativos", v.value("afirmativos", 0)},
                {"negativos", v.value("negativos", 0)},
                {"abstenciones", v.value("abstenciones", 0)},
                {"presentes", v.value("presentes", 0)},
                {"necesarios", v.value("necesarios", 0)},
                {"resultado", QString::fromStdString(v.value("aprobado", false)
                                                         ? ba::i18n::traducirEvento("AsambleaViewModel", "APROBADO")
                                                         : ba::i18n::traducirEvento("AsambleaViewModel", "RECHAZADO"))},
                {"color", v.value("aprobado", false) ? "#2e7d32" : "#c62828"}};
        }
    }
    // Campos vivos (T43): el cronómetro del orador. Acá van desde cuándo habla y lo que
    // tiene asignado; {orador.cronometro} y {orador.restante} los calcula Vinculos con la
    // hora de cada vuelta (también su reloj, fuera de la interfaz).
    const nlohmann::json b = bancas_->estadoJson();
    if (!b.value("al_aire", nlohmann::json()).is_null()) {
        QJsonObject o = ctx.value("orador").toObject();
        o["desde_ms"] = static_cast<double>(b.value("desde_ms", 0LL));
        o["asignado_s"] = static_cast<double>(b.value("asignado_s", 0LL));
        ctx["orador"] = o;
    }
}

} // namespace ba::app

#include "moc_AsambleaViewModel.cpp"
