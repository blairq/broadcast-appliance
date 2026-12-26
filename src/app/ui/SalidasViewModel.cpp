// src/app/ui/SalidasViewModel.cpp — ver el .hpp

#include "ui/SalidasViewModel.hpp"
#include "comun/Restante.hpp"

#include "arranque/RuntimeMotor.hpp"
#include "arranque/InterfazConfig.hpp"
#include "control/BusEventos.hpp"
#include "control/Dsk.hpp"
#include "emision/SalidasConfig.hpp"
#include "emision/SeguridadAire.hpp"
#include "emision/VentanillaMotor.hpp"
#include "escenas/Conmutador.hpp"
#include "i18n/I18nTexto.hpp"
#include "ui/ConferenceViewModel.hpp" // JsonListModel
#include "ui/ListModels.hpp"
#include "ui/EstadoAireViewModel.hpp"
#include "ui/RecursosViewModel.hpp"

#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace ba::app {

namespace {

QString qs(const std::string& s) { return QString::fromStdString(s); }

/// La salida que maneja esta interfaz, en Config/interfaz.json ("" = la por omisión).
constexpr const char* kClaveActiva = "salida_activa";

QVariantMap mapaDe(const nlohmann::json& j) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)))
        .object()
        .toVariantMap();
}

} // namespace

SalidasViewModel::SalidasViewModel(Partes p, QObject* parent) : QObject(parent), p_(std::move(p)) {
    // El FTB y la placa son del modelo (el dueño los usa con el turno): acá se muestran de
    // la foto (la placa de cada salida).
    seguridadAire_ = std::make_unique<emision::SeguridadAire>(p_.rt);
    // El conmutador de escenas es del modelo (uno por salida) y vive en el dueño del motor:
    // se crea acá y se muda (sin padre: lo borra este área cuando vuelve, al cerrar). Lo que
    // muestra (la escena al aire, la armada, el AFV, la T-bar) llega en la foto.
    {
        std::vector<std::string> ids;
        for (const FotoMotor::Salida& s : p_.ventanilla.foto().salidas) ids.push_back(s.id);
        conmutadores_ = std::make_unique<escenas::Conmutadores>(p_.rt, ids);
    }
    conmutador_ = &conmutadores_->porOmision();
    p_.ventanilla.adoptar(conmutadores_.get());
    // Ya en el dueño: lo que haya cambiado entre la foto y la mudanza.
    p_.ventanilla.pedir("conmutadores", [c = conmutadores_.get()]() { c->sincronizar(); });
    lista_ = std::make_unique<JsonListModel>(QStringList{"id", "nombre", "color", "porOmision", "alAire", "armada",
                                                         "transmitiendo", "grabando", "archivo", "destinos", "programa",
                                                         "codificador", "cuidado"},
                                             this);
    p_.ventanilla.escuchar(this, [this](unsigned partes) { alCambiar(partes); });
    // La máquina se pone justa (o se alivia): cambia el aviso de crear otra salida.
    connect(&p_.recursos, &RecursosViewModel::cambio, this, &SalidasViewModel::revisarNueva);
    // Lo que sale de la por omisión (sus pastillas) y los relojes de aire, al segundo.
    connect(&p_.aire, &EstadoAireViewModel::aireChanged, this, &SalidasViewModel::revisarAire);
    // Lo de la activa y la por omisión, como está ahora (para avisar solo lo que cambie).
    const FotoMotor& f = p_.ventanilla.foto();
    if (const FotoMotor::Salida* s = f.salida({})) {
        alAireActivaAntes_ = alAirePorOmisionAntes_ = s->alAire;
        armadaActivaAntes_ = armadaPorOmisionAntes_ = s->armada;
        afvActivaAntes_ = s->afv;
        placaAntes_ = s->placa;
    }
    aire_ = aire();
    textosPlaca_ = textosPlacaDe(f);
}

SalidasViewModel::~SalidasViewModel() = default;

void SalidasViewModel::revisarAire() {
    if (const QVariantMap a = aire(); a != aire_) {
        aire_ = a;
        emit aireCambio();
    }
}

void SalidasViewModel::revisarTextosPlaca() {
    if (const QStringList t = textosPlacaDe(p_.ventanilla.foto()); t != textosPlaca_) {
        textosPlaca_ = t;
        emit textosPlacaCambio();
    }
}

void SalidasViewModel::revisarNueva() {
    if (const QVariantMap n = nueva(); n != nuevaAntes_) {
        nuevaAntes_ = n;
        emit nuevaCambio();
    }
}

bool SalidasViewModel::rehacerFilas(QJsonArray* alGateway) {
    const FotoMotor& f = p_.ventanilla.foto();
    QJsonArray filas;
    for (const FotoMotor::Salida& s : f.salidas) {
        QJsonArray suyos; // los destinos que salen con el programa de esta
        for (const auto& d : s.destinos)
            suyos.append(QJsonObject{{"id", qs(d.value("id", std::string()))},
                                     {"nombre", qs(d.value("nombre", std::string()))},
                                     {"activo", d.value("activo", false)},
                                     {"reconectando", d.value("reconectando", false)},
                                     {"respaldo", d.value("respaldo", false)}});
        const QJsonObject fila{{"id", qs(s.id)},
                               {"nombre", qs(s.nombre)},
                               {"color", qs(s.color)},
                               {"porOmision", s.porOmision},
                               {"alAire", qs(s.alAire)},
                               {"armada", qs(s.armada)},
                               {"archivo", qs(s.archivo)},
                               {"destinos", suyos},
                               // La clave de FrameService de su programa (la por omisión, la de siempre).
                               {"programa", s.porOmision ? QStringLiteral("program") : "program:" + qs(s.id)},
                               {"codificador", qs(s.codificador)},
                               {"cuidado", QJsonDocument::fromJson(QByteArray::fromStdString(s.cuidado.dump())).object()},
                               {"transmitiendo", s.transmitiendo},
                               {"grabando", s.grabando}};
        if (alGateway != nullptr)
            alGateway->append(QJsonObject{{"id", fila["id"]}, {"nombre", fila["nombre"]}, {"color", fila["color"]}, {"porOmision", fila["porOmision"]}});
        filas.append(fila);
        avisarCuidado(s.id, s.transmitiendo, s.cuidado);
    }
    const bool cambiaron = filas != lista_->items() || f.tope != tope_;
    tope_ = f.tope;
    if (filas != lista_->items()) lista_->setItems(filas);
    return cambiaron;
}

void SalidasViewModel::avisarCuidado(const std::string& id, bool transmitiendo, const nlohmann::json& cuidado) {
    // La gente está viendo un cuadro tapado entero: quien maneja la salida tiene que saberlo.
    const nlohmann::json ahora = cuidado.value("ahora", nlohmann::json::object());
    const std::string estado = ahora.value("estado", std::string());
    std::string& antes = cuidadoAntes_[id];
    const bool mal = transmitiendo && (estado == "entero" || estado == "caido");
    if (mal && antes != "mal")
        emit notify(tr("«Ocultar rostros» no puede mirar la imagen y por seguridad tapa todo lo que sale (%1)").arg(qs(ahora.value("motivo", std::string()))), "error");
    else if (!mal && antes == "mal" && transmitiendo)
        emit notify(tr("«Ocultar rostros» volvió a mirar la imagen: se ve de nuevo, con las caras tapadas"), "ok");
    antes = mal ? "mal" : "";
}

void SalidasViewModel::publicar() {
    QJsonArray alGateway;
    const bool cambiaron = rehacerFilas(&alGateway);
    // Las claves «program:<id>», sus nombres y sus colores (el monitor); el gateway sabe
    // qué salidas hay para que la sesión remota y el cast elijan; el control web.
    alGatewayAntes_ = alGateway;
    emit listaCambio(alGateway);
    if (cambiaron) emit cambio();
    revisarNueva();
}

void SalidasViewModel::alCambiar(unsigned partes) {
    if ((partes & FotoMotor::Salidas) == 0) return;
    const FotoMotor& f = p_.ventanilla.foto();
    QJsonArray alGateway;
    const bool cambiaron = rehacerFilas(&alGateway);
    if (alGateway != alGatewayAntes_) {
        alGatewayAntes_ = alGateway;
        emit listaCambio(alGateway);
    }
    // La activa se borró: la interfaz vuelve a la por omisión.
    if (!activa_.empty() && f.salida(activa_) == nullptr) {
        activa_.clear();
        p_.interfaz.guardar(kClaveActiva, activa_);
        emit activaElegida();
        emit cambio();
    } else if (cambiaron) {
        emit cambio();
    }
    revisarNueva();
    // Lo que sale de la activa (desde cuándo lo anota el dueño en la foto) y la placa usada.
    revisarAire();
    revisarTextosPlaca();
    // Lo de la activa (escenas, fuentes, el AFV, la placa) y lo de la por omisión (las
    // pantallas de tally de la sala, el monitor «armada»): solo lo que cambió.
    static const FotoMotor::Salida kNinguna;
    const FotoMotor::Salida* activa = f.salida(activa_);
    const FotoMotor::Salida& a = activa != nullptr ? *activa : kNinguna;
    const FotoMotor::Salida* omision = f.salida({});
    const FotoMotor::Salida& o = omision != nullptr ? *omision : kNinguna;
    if (a.alAire != alAireActivaAntes_) emit alAireActivaCambio(qs(alAireActivaAntes_ = a.alAire));
    if (a.armada != armadaActivaAntes_) emit armadaActivaCambio(qs(armadaActivaAntes_ = a.armada));
    if (a.afv != afvActivaAntes_) {
        afvActivaAntes_ = a.afv;
        emit afvActivaCambio();
    }
    if (a.placa != placaAntes_) {
        placaAntes_ = a.placa;
        emit placaCambio();
    }
    if (o.alAire != alAirePorOmisionAntes_) {
        alAirePorOmisionAntes_ = o.alAire;
        emit alAirePorOmisionCambio();
    }
    if (o.armada != armadaPorOmisionAntes_) emit armadaPorOmisionCambio(qs(armadaPorOmisionAntes_ = o.armada));
}

void SalidasViewModel::retomarActiva() {
    if (const nlohmann::json v = p_.interfaz.valor(kClaveActiva); v.is_string() && !v.get<std::string>().empty())
        setActiva(qs(v.get<std::string>()));
}

void SalidasViewModel::publicarEnBus(control::BusEventos& bus, control::Dsk& dsk, bool transmitiendo, bool grabando) {
    const FotoMotor& foto = p_.ventanilla.foto();
    static const FotoMotor::Salida kNinguna;
    const FotoMotor::Salida* po = foto.salida({});
    const FotoMotor::Salida& omision = po != nullptr ? *po : kNinguna;
    // Lo del BusEventos es de la por omisión (los temas por salida son de la etapa 4).
    const QString aire = qs(omision.alAire);
    const QString armada = qs(omision.armada);
    const auto fuentesDe = [&foto](const QString& escena) {
        nlohmann::json out = nlohmann::json::array();
        if (!escena.isEmpty())
            for (const std::string& f : foto.fuentesDe(escena.toStdString())) out.push_back(f);
        return out;
    };
    bus.publicar("aire/escena", {{"escena", aire.toStdString()}});
    bus.publicar("aire/armada", {{"escena", armada.toStdString()}});
    nlohmann::json fuentesAire = fuentesDe(aire);
    for (const std::string& f : omision.dsk)
        if (std::find(fuentesAire.begin(), fuentesAire.end(), f) == fuentesAire.end()) fuentesAire.push_back(f);
    {
        // Para el multiview: el tally de la salida activa (rojo al aire, verde armada) y, con
        // varias salidas, en cuáles está al aire cada fuente (las demás con su color).
        const auto alAireEn = [&foto](const std::string& salida) {
            QStringList out;
            const FotoMotor::Salida* s = foto.salida(salida);
            if (s == nullptr) return out;
            for (const std::string& f : foto.fuentesDe(s->alAire)) out << qs(f);
            for (const std::string& f : s->dsk)
                if (!out.contains(qs(f))) out << qs(f);
            return out;
        };
        const QStringList aireQ = alAireEn(activa_);
        QStringList armadaQ;
        if (const FotoMotor::Salida* s = foto.salida(activa_))
            for (const std::string& f : foto.fuentesDe(s->armada)) armadaQ << qs(f);
        QVariantMap borde, enSalidas;
        for (const QString& f : armadaQ) borde[f] = QStringLiteral("#2ecc71");
        for (const QString& f : aireQ) borde[f] = QStringLiteral("#e53935");
        if (varias())
            for (const FotoMotor::Salida& s : foto.salidas) {
                const QVariantMap marca{{"nombre", qs(s.nombre)}, {"color", qs(s.color)}};
                for (const QString& f : alAireEn(s.id)) {
                    enSalidas[f] = enSalidas.value(f).toList() << marca;
                    if (!borde.contains(f)) borde[f] = marca.value("color");
                }
            }
        const QVariantMap t{{"aire", aireQ}, {"armada", armadaQ}, {"borde", borde}, {"salidas", enSalidas}};
        if (t != tally_) {
            tally_ = t;
            emit tallyCambio();
        }
    }
    // Lo que se reproduce al aire en una salida (con las fuentes que muestra) y cuánto le
    // queda, al segundo: [{fuente, restante_s, duracion_s}].
    const auto mediosEn = [&foto](const nlohmann::json& fuentes) {
        nlohmann::json out = nlohmann::json::array();
        for (const auto& m : foto.medios) {
            const std::int64_t dur = m.value("duracion_ms", std::int64_t{0}), t = m.value("tiempo_ms", std::int64_t{0});
            if (m.value("estado", std::string()) != "playing" || dur <= 0) continue;
            if (std::find(fuentes.begin(), fuentes.end(), m.value("fuente", std::string())) == fuentes.end()) continue;
            const int restante = static_cast<int>((dur - t + 999) / 1000);
            out.push_back({{"fuente", m.value("fuente", std::string())},
                           {"restante_s", restante},
                           {"estado", estadoRestante(restante)},
                           {"duracion_s", static_cast<int>(dur / 1000)}});
        }
        return out;
    };
    {
        const nlohmann::json mediosJ = mediosEn(fuentesAire);
        QVariantList medios;
        for (const auto& m : mediosJ)
            medios.append(QVariantMap{{"fuente", qs(m.value("fuente", std::string()))},
                                      {"restante_s", m.value("restante_s", 0)},
                                      {"estado", qs(m.value("estado", std::string()))},
                                      {"duracion_s", m.value("duracion_s", 0)}});
        if (medios != mediosAlAire_) {
            mediosAlAire_ = medios;
            emit mediosCambio();
            bus.publicar("aire/medios", mediosJ);
        }
    }
    bus.publicar("aire/tbar", {{"hacia", omision.manualHacia}, {"posicion", omision.tbar}});
    bus.publicar("aire/tally", {{"programa", aire.toStdString()},
                                {"preview", armada.toStdString()},
                                {"fuentes_programa", fuentesAire},
                                {"fuentes_preview", fuentesDe(armada)},
                                {"transmitiendo", transmitiendo},
                                {"grabando", grabando}});
    // Lo mismo de cada salida (aire/<id>/…, salida/<id>/…): las superficies que
    // manejan otra salida leen los suyos (PLAN-SALIDAS, etapa 4).
    nlohmann::json ss = nlohmann::json::array();
    for (const FotoMotor::Salida& s : foto.salidas) {
        nlohmann::json fa = fuentesDe(qs(s.alAire));
        for (const std::string& d : s.dsk)
            if (std::find(fa.begin(), fa.end(), d) == fa.end()) fa.push_back(d);
        ss.push_back({{"id", s.id},
                      {"medios", mediosEn(fa)},
                      {"dsk", dsk.capas(s.id)},
                      {"tbar", {{"hacia", s.manualHacia}, {"posicion", s.tbar}}},
                      {"nombre", s.nombre},
                      {"color", s.color},
                      {"por_omision", s.porOmision},
                      {"escena", s.alAire},
                      {"armada", s.armada},
                      {"fuentes_programa", fa},
                      {"fuentes_preview", fuentesDe(qs(s.armada))},
                      {"transmitiendo", s.transmitiendo},
                      {"grabando", s.grabando}});
    }
    bus.publicarSalidas(ss);
}

QObject* SalidasViewModel::lista() const { return lista_.get(); }
const QJsonArray& SalidasViewModel::filas() const { return lista_->items(); }

escenas::Conmutador& SalidasViewModel::conmutadorActivo() const {
    escenas::Conmutador* c = activaId().empty() ? nullptr : conmutadores_->de(activaId());
    return c != nullptr ? *c : *conmutador_;
}

QString SalidasViewModel::activa() const {
    return qs(activaId().empty() ? std::string(ApiMotor::kSalidaPorOmision) : activaId());
}

void SalidasViewModel::setActiva(const QString& id) {
    // La por omisión se anota "" (todo lo que pregunta «¿es otra?» es un empty()).
    const FotoMotor::Salida* s = p_.ventanilla.foto().salida(id.toStdString());
    if (s == nullptr) return; // no existe
    const std::string nueva = s->porOmision ? std::string() : s->id;
    if (nueva == activa_) return;
    activa_ = nueva;
    // Vuelve con ella al arrancar (Config/interfaz.json: es de esta interfaz, no del aire).
    p_.interfaz.guardar(kClaveActiva, activa_);
    alAireActivaAntes_ = s->alAire;
    armadaActivaAntes_ = s->armada;
    afvActivaAntes_ = s->afv;
    placaAntes_ = s->placa;
    emit activaElegida();
    emit cambio();
    emit placaCambio();
    revisarAire();
}

QVariantMap SalidasViewModel::activaDatos() const {
    const QString id = activa();
    for (const auto& v : lista_->items())
        if (v.toObject().value("id").toString() == id) return v.toObject().toVariantMap();
    return {};
}

bool SalidasViewModel::varias() const { return lista_->count() > 1; }

QString SalidasViewModel::claveProgramaActiva() const {
    return activaId().empty() ? QStringLiteral("program") : "program:" + qs(activaId());
}

QString SalidasViewModel::claveArmadaActiva() const {
    return activaId().empty() ? QStringLiteral("armada") : "armada:" + qs(activaId());
}

QVariantMap SalidasViewModel::nueva() const {
    // El tope lo pone el operador; que la máquina dé abasto lo dicen los recursos (la
    // tarjeta Sistema, sistema_recursos): justa, se puede igual pero se avisa.
    if (lista_->count() >= tope_) return {{"puede", false}, {"aviso", tr("Ya hay %n salida, que es el tope.", "", tope_)}};
    const QString estado = p_.recursos.estado();
    if (estado == "critico")
        return {{"puede", true},
                {"aviso", tr("La máquina está al límite (%1): otra salida es otro programa, otro preview y otra mezcla.")
                              .arg(p_.recursos.limita())}};
    if (estado == "aviso")
        return {{"puede", true}, {"aviso", tr("La máquina está justa (%1): mirá la tarjeta Sistema antes de sumar otra.").arg(p_.recursos.limita())}};
    return {{"puede", true}, {"aviso", QString()}};
}

QVariantMap SalidasViewModel::aire() const {
    const FotoMotor::Salida* s = p_.ventanilla.foto().salida(activaId());
    const bool alAireActiva = s != nullptr && s->sale;
    const EstadoAireViewModel& a = p_.aire;
    if (activaId().empty())
        return {{"transmitiendo", a.streaming()},
                {"grabando", a.recording()},
                {"reconectando", a.reconnecting()},
                {"alAire", alAireActiva},
                {"transmiteDesdeMs", a.transmiteDesdeMs()},
                {"grabaDesdeMs", a.grabaDesdeMs()}};
    static const FotoMotor::Salida kNinguna;
    const FotoMotor::Salida& x = s != nullptr ? *s : kNinguna;
    return {{"transmitiendo", x.transmitiendo},
            {"grabando", x.grabando},
            {"reconectando", x.reconectando},
            {"alAire", alAireActiva},
            {"transmiteDesdeMs", static_cast<double>(x.transmitiendo ? x.transmiteDesdeMs : 0)},
            {"grabaDesdeMs", static_cast<double>(x.grabando ? x.grabaDesdeMs : 0)}};
}

QVariantMap SalidasViewModel::placa() const {
    const FotoMotor::Salida* s = p_.ventanilla.foto().salida(activaId());
    return s != nullptr ? mapaDe(s->placa) : QVariantMap{};
}

nlohmann::json SalidasViewModel::paraSuperficies() const {
    nlohmann::json out = nlohmann::json::array();
    for (const QJsonValue& v : lista_->items()) {
        const QJsonObject f = v.toObject();
        out.push_back({{"id", f.value("id").toString().toStdString()},
                       {"nombre", f.value("nombre").toString().toStdString()},
                       {"color", f.value("color").toString().toStdString()},
                       {"por_omision", f.value("porOmision").toBool()}});
    }
    return out;
}

void SalidasViewModel::pedir(const char* que, std::function<std::string(AppRuntime&)> orden, std::function<void()> alVolver) {
    p_.ventanilla.pedir(
        this, que, [&rt = p_.rt, orden = std::move(orden)]() { return orden(rt); },
        [this, alVolver = std::move(alVolver)](const std::string& e) {
            if (!e.empty()) return emit notify(qs(e), "error");
            if (alVolver) alVolver();
        });
}

void SalidasViewModel::pedir(const char* que, std::function<std::string(AppRuntime&)> orden, Listo listo) {
    p_.ventanilla.pedir(
        this, que, [&rt = p_.rt, orden = std::move(orden)]() { return orden(rt); },
        [listo = std::move(listo)](const std::string& e) {
            if (listo) listo(e);
        });
}

bool SalidasViewModel::crear(const QString& nombre, const QString& color) {
    // El id sale del nombre (letras y números, sin acentos: va en los nombres de los
    // canales y los archivos) y no se repite; sin nada útil, «salida-<n>».
    QString base;
    for (const QChar ch : nombre.normalized(QString::NormalizationForm_D).toLower()) {
        if (ch.isLetterOrNumber() && ch.unicode() < 128) base += ch;
        else if ((ch.isSpace() || ch == '-' || ch == '_') && !base.isEmpty() && !base.endsWith('-')) base += '-';
    }
    while (base.endsWith('-')) base.chop(1);
    if (base.isEmpty()) base = QStringLiteral("salida");
    QString id = base;
    for (int n = 2; p_.ventanilla.foto().salida(id.toStdString()) != nullptr; ++n) id = QString("%1-%2").arg(base).arg(n);
    // Al volver (ya en la foto), queda como la activa.
    pedir(
        "salida_crear",
        [i = id.toStdString(), n = nombre.trimmed().toStdString(), c = color.toStdString()](AppRuntime& rt) {
            return rt.crearSalida(i, n, c);
        },
        [this, id]() { setActiva(id); });
    return true;
}

bool SalidasViewModel::setTope(int tope) {
    pedir("salidas_tope", [tope](AppRuntime& rt) { return rt.setTopeSalidas(tope); });
    return true;
}

void SalidasViewModel::grabar(const QString& id, bool grabar) {
    const FotoMotor::Salida* s = p_.ventanilla.foto().salida(id.toStdString());
    if (s == nullptr) return avisarError(tr("No hay una salida «%1».").arg(id));
    pedir("salida_grabar", [salida = s->id, grabar](AppRuntime& rt) {
        if (!grabar) {
            rt.stopRecording(salida);
            return std::string();
        }
        return rt.startRecording(salida) ? std::string() : rt.lastError();
    });
}

QString SalidasViewModel::crearSalida(const QString& id, const QString& nombre, const QString& color) {
    crearSalida(id.toStdString(), nombre.toStdString(), color.toStdString(), [this](const std::string& e) {
        if (!e.empty()) emit notify(qs(e), "error");
    });
    return {};
}

void SalidasViewModel::crearSalida(const std::string& id, const std::string& nombre, const std::string& color,
                                   Listo listo) {
    pedir("salida_crear", [id, nombre, color](AppRuntime& rt) { return rt.crearSalida(id, nombre, color); },
          std::move(listo));
}

void SalidasViewModel::editar(const QString& id, const QString& nombre, const QString& color) {
    nlohmann::json cambios = nlohmann::json::object();
    if (!nombre.isEmpty()) cambios["nombre"] = nombre.toStdString();
    if (!color.isEmpty()) cambios["color"] = color.toStdString();
    editar(id.toStdString(), cambios, -1, [this](const std::string& e) {
        if (!e.empty()) emit notify(qs(e), "error");
    });
}

void SalidasViewModel::editar(const std::string& id, const nlohmann::json& cambios, int tope, Listo listo) {
    pedir("salida_editar",
          [id, cambios, tope](AppRuntime& rt) {
              if (tope >= 0)
                  if (std::string e = rt.setTopeSalidas(tope); !e.empty()) return e;
              return cambios.empty() ? std::string() : rt.editarSalida(id, cambios);
          },
          std::move(listo));
}

bool SalidasViewModel::borrar(const QString& id, const QString& susDestinos) {
    borrar(id.toStdString(), susDestinos.toStdString(), [this](const std::string& e) {
        if (!e.empty()) emit notify(qs(e), "error");
    });
    return true;
}

void SalidasViewModel::borrar(const std::string& id, const std::string& susDestinos, Listo listo) {
    pedir("salida_borrar", [id, susDestinos](AppRuntime& rt) { return rt.borrarSalida(id, susDestinos); },
          std::move(listo));
}

void SalidasViewModel::setCodificador(const QString& id, const QString& codificador) {
    pedir("salida_codificador", [i = id.toStdString(), c = codificador.toStdString()](AppRuntime& rt) {
        return rt.editarSalida(i, {{"codificador", c}});
    });
}

void SalidasViewModel::cuidar(const QString& id, const QVariantMap& cambios) {
    const std::string j = QJsonDocument(QJsonObject::fromVariantMap(cambios)).toJson(QJsonDocument::Compact).toStdString();
    editar(id.toStdString(), nlohmann::json{{"cuidado", nlohmann::json::parse(j, nullptr, false)}}, -1, [this](const std::string& e) {
        if (!e.empty()) emit notify(qs(e), "error");
    });
}

void SalidasViewModel::ftbUi(bool activar, int ms, const QString& audio) {
    // placaCambio llega con la foto (la placa de la activa).
    pedir("aire_ftb", [&sa = *seguridadAire_, activar, ms, a = audio.toStdString(), salida = activaId()](AppRuntime&) {
        return sa.ftb(activar, ms, a, salida);
    });
}

void SalidasViewModel::ftbTodasUi(bool activar, int ms, const QString& audio) {
    std::vector<std::string> faltan;
    for (const FotoMotor::Salida& s : p_.ventanilla.foto().salidas)
        if (s.placa.value("ftb", false) != activar) faltan.push_back(s.porOmision ? std::string() : s.id);
    if (faltan.empty()) return;
    pedir("aire_ftb", [&sa = *seguridadAire_, activar, ms, a = audio.toStdString(), faltan = std::move(faltan)](AppRuntime&) {
        std::string error;
        for (const std::string& id : faltan)
            if (const std::string e = sa.ftb(activar, ms, a, id); !e.empty()) error = e; // las demás, igual
        return error;
    });
}

void SalidasViewModel::placaUi(bool activar, const QString& texto, const QString& imagen, int ms, const QString& audio) {
    pedir("aire_placa",
          [&sa = *seguridadAire_, activar, t = texto.toStdString(), i = imagen.toStdString(), ms, a = audio.toStdString(),
           salida = activaId()](AppRuntime&) {
              return sa.placa(activar, t, i, ms, salida, a);
          });
}

void SalidasViewModel::placaDelOficioUi(bool activar, const QString& texto, const QString& porque, const QString& audio, int ms) {
    std::vector<std::string> ids;
    for (const FotoMotor::Salida& s : p_.ventanilla.foto().salidas) ids.push_back(s.id);
    if (ids.empty()) ids.emplace_back();
    const salidas::ReglasAire::Dueno dueno{
        "oficio", (porque.isEmpty() ? tr("La tapó este sistema: se destapa desde donde se tapó.") : porque).toStdString()};
    // Tapar con el sonido también es no guardarlo: lo que ya salía sin la placa (la señal limpia, una
    // cámara grabada aparte) se corta, y se dice. Las reglas frenan lo que empieza, no lo que andaba.
    const FotoMotor& f = p_.ventanilla.foto();
    const bool cortar = activar && audio != "mantener" && (!f.isos.empty() || f.limpia.value("activa", false));
    if (cortar)
        emit notify(tr("Se cortó lo que salía sin la placa (la señal limpia o una cámara grabada aparte). Prendelo de nuevo en "
                       "«Avanzado…» cuando se destape."),
                    "warn");
    pedir("oficio_placa", [&sa = *seguridadAire_, ids, activar, t = texto.toStdString(), a = audio.toStdString(), ms, dueno, cortar](AppRuntime& rt) {
        std::string error;
        for (const std::string& s : ids)
            if (const std::string e = sa.placa(activar, t, {}, ms, s, a, dueno); !e.empty()) error = e;
        if (cortar && error.empty()) {
            for (const std::string& s : ids) rt.detenerSenalLimpia(s);
            rt.stopAllSourceRecordings();
        }
        return error;
    });
}

QStringList SalidasViewModel::textosPlacaDe(const FotoMotor& f) {
    const FotoMotor::Salida* s = f.salida({});
    return textosDePlaca(s != nullptr ? QString::fromStdString(s->placa.value("placa_texto", std::string())) : QString());
}

QStringList SalidasViewModel::textosDePlaca(const QString& usado) {
    // Salen al aire: en el idioma del evento (se rearman al cambiarlo, revisarTextosPlaca;
    // una placa ya al aire queda como salió).
    const auto ev = [](const std::string& s) { return QString::fromStdString(s); };
    QStringList l{ev(ba::i18n::traducirEvento("SalidasViewModel", "Volvemos enseguida")),
                  ev(ba::i18n::traducirEvento("SalidasViewModel", "Cuarto intermedio")),
                  ev(ba::i18n::traducirEvento("SalidasViewModel", "Minuto de silencio")),
                  ev(ba::i18n::traducirEvento("SalidasViewModel", "Sesión suspendida")),
                  ev(ba::i18n::traducirEvento("SalidasViewModel", "Dificultades técnicas"))};
    if (!usado.isEmpty() && !l.contains(usado)) l.prepend(usado);
    return l;
}

} // namespace ba::app

#include "moc_SalidasViewModel.cpp"
