// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/SeguirMicrofono.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "i18n/I18nTexto.hpp"
#include "modulos/Modulos.hpp"

#include "control/BusEventos.hpp"
#include "asamblea/Bancas.hpp"
#include "asamblea/Cuerpo.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

#include <fstream>
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

namespace ba::app::asamblea {

using json = nlohmann::json;
namespace fs = std::filesystem;

SeguirMicrofono::SeguirMicrofono(const fs::path& datos, control::BusEventos& bus, Cuerpo& cuerpo, Bancas& bancas,
                                 QObject* parent)
    : QObject(parent), archivo_(datos / "Config" / "seguir-microfono.json"), bus_(bus), cuerpo_(cuerpo), bancas_(bancas) {
    const json j = config::leerObjeto(archivo_);
    if (!j.empty()) {
        activo_ = j.value("activo", false) && (modulos::prendido("asamblea") || modulos::prendido("microfonos"));
        modo_ = j.value("modo", std::string("proponer"));
        fuente_ = j.value("fuente", std::string("niveles"));
        umbralDb_ = j.value("umbral_db", -30.0);
        sostenerMs_ = j.value("sostener_ms", 800);
        soltarMs_ = j.value("soltar_ms", 2500);
        corte_ = j.value("corte", std::string("armar"));
        que_.camara = j.value("camara", true);
        que_.rotulo = j.value("rotulo", true);
    }
    connect(&reloj_, &QTimer::timeout, this, &SeguirMicrofono::mirar);
    // Solo corre con la función prendida (apagada eran 10 despertadas por segundo para nada).
    reloj_.setInterval(100);
    if (activo_) reloj_.start();
    // El sistema de conferencia del recinto (un plugin publica «conferencia/microfono» {banca, abierto}).
    sub_ = bus_.suscribir("plugin/+/conferencia/microfono", [this](const std::string&, const json& v) {
        if (!v.is_object()) return;
        // De quién es la unidad lo dice el Cuerpo: el plugin puede no haberse enterado del último cambio.
        std::string banca = v.value("banca", std::string());
        if (const auto u = v.find("unidad"); u != v.end() && u->is_number()) {
            const std::string unidad = std::to_string(u->get<int>());
            for (const json& i : cuerpo_.integrantes())
                if (i.value("dcn_unidad", std::string()) == unidad) banca = i.value("banca", std::string());
        }
        if (banca.empty()) return;
        microfonos::Mic& m = conferencia_[banca];
        // La central repite el aviso: solo cuenta cuando cambia.
        if (const bool abierto = v.value("abierto", false); abierto != m.abierto || m.desde == 0) m = {abierto, QDateTime::currentMSecsSinceEpoch()};
    });
    // Lo que decide una persona (dar la palabra, terminar) manda sobre lo que ya estaba abierto.
    connect(&bancas_, &Bancas::cambio, this, [this]() {
        const std::string ahora = bancas_.alAireId();
        if (ahora == alAireVisto_) return;
        alAireVisto_ = ahora;
        if (siguiendo_) return;
        porMicrofono_ = false;
        desdeAhora();
    });
    pedirNiveles();
}

SeguirMicrofono::~SeguirMicrofono() {
    bus_.desuscribir(sub_);
    if (interesNiveles_ != 0) bus_.desinteresar(interesNiveles_);
}

void SeguirMicrofono::pedirNiveles() {
    const bool quiere = activo_ && fuente_ == "niveles";
    if (quiere && interesNiveles_ == 0) interesNiveles_ = bus_.interesar("audio/nivel/#");
    if (!quiere && interesNiveles_ != 0) {
        bus_.desinteresar(interesNiveles_);
        interesNiveles_ = 0;
    }
}

void SeguirMicrofono::guardar() const {
    config::guardar(archivo_, {{"activo", activo_}, {"modo", modo_}, {"fuente", fuente_}, {"umbral_db", umbralDb_},
                               {"sostener_ms", sostenerMs_}, {"soltar_ms", soltarMs_}, {"corte", corte_},
                               {"camara", que_.camara}, {"rotulo", que_.rotulo}});
}

json SeguirMicrofono::estado() const {
    json abiertos = json::array();
    for (const auto& [f, m] : mics_)
        if (m.abierto) abiertos.push_back(f);
    return {{"activo", activo_},     {"modo", modo_},  {"fuente", fuente_}, {"umbral_db", umbralDb_}, {"sostener_ms", sostenerMs_},
            {"soltar_ms", soltarMs_}, {"propuesta", propuesta_}, {"abiertos", abiertos},
            {"corte", corte_},       {"camara", que_.camara}, {"rotulo", que_.rotulo}};
}

std::string SeguirMicrofono::configurar(const json& c) {
    if (c.contains("modo")) {
        const std::string m = c.value("modo", std::string());
        if (m != "proponer" && m != "automatico") return ba::i18n::traducir("asamblea", "modo: proponer o automatico");
        modo_ = m;
    }
    if (c.contains("fuente")) {
        const std::string f = c.value("fuente", std::string());
        if (f != "niveles" && f != "conferencia") return ba::i18n::traducir("asamblea", "fuente: niveles o conferencia");
        fuente_ = f;
    }
    if (c.contains("corte")) {
        const std::string k = c.value("corte", std::string());
        if (k != "armar" && k != "directo") return ba::i18n::traducir("asamblea", "corte: armar o directo");
        corte_ = k;
    }
    if (c.contains("camara")) que_.camara = c.value("camara", true);
    if (c.contains("rotulo")) que_.rotulo = c.value("rotulo", true);
    if (c.contains("umbral_db")) umbralDb_ = std::clamp(c.value("umbral_db", -30.0), -60.0, 0.0);
    if (c.contains("sostener_ms")) sostenerMs_ = std::clamp(c.value("sostener_ms", 800), 100, 10000);
    if (c.contains("soltar_ms")) soltarMs_ = std::clamp(c.value("soltar_ms", 2500), 200, 30000);
    if (c.contains("activo")) {
        const bool antes = activo_;
        activo_ = c.value("activo", false);
        if (activo_ && !antes) desdeAhora();
        if (!activo_) propuesta_ = nullptr;
        if (activo_) reloj_.start();
        else reloj_.stop();
    }
    pedirNiveles();
    guardar();
    emit cambio();
    return {};
}

std::string SeguirMicrofono::aceptar() {
    if (!propuesta_.is_object()) return ba::i18n::traducir("asamblea", "no hay ninguna propuesta");
    if (fuente_ == "conferencia") {
        if (const std::string e = seguirA(propuesta_.value("banca", std::string())); !e.empty()) return e;
    } else {
        const QString e = errorDe([&] { bancas_.alAire(QString::fromStdString(propuesta_.value("banca", std::string())), QString::fromStdString(corte_)); });
        if (!e.isEmpty()) return e.toStdString();
        descartada_ = propuesta_.value("fuente", std::string());
    }
    propuesta_ = nullptr;
    publicarPropuesta();
    emit cambio();
    return {};
}

void SeguirMicrofono::descartar() {
    if (!propuesta_.is_object()) return;
    descartada_ = propuesta_.value("fuente", std::string());
    if (fuente_ == "conferencia") descartadas_.insert(propuesta_.value("banca", std::string()));
    propuesta_ = nullptr;
    publicarPropuesta();
    emit cambio();
}

void SeguirMicrofono::desdeAhora() { aManoDesde_ = QDateTime::currentMSecsSinceEpoch(); }

std::string SeguirMicrofono::seguirA(const std::string& banca) {
    if (const std::string f = freno_ ? freno_() : std::string(); !f.empty()) return f;
    siguiendo_ = true;
    const std::string e = bancas_.seguir(banca, corte_, que_);
    siguiendo_ = false;
    if (!e.empty()) return e;
    porMicrofono_ = true;
    if (rotular_ && que_.rotulo) rotular_(banca);
    if (propuesta_.is_object() && propuesta_.value("banca", std::string()) == banca) proponer(nullptr);
    return {};
}

void SeguirMicrofono::publicarPropuesta() {
    bus_.publicar("oradores/propuesta", freno_ && !freno_().empty() ? json(nullptr) : propuesta_);
}

void SeguirMicrofono::proponer(json p) {
    if (p == propuesta_) return;
    propuesta_ = std::move(p);
    publicarPropuesta();
    emit cambio();
}

void SeguirMicrofono::mirarConferencia() {
    // El sistema dice qué micrófono está abierto: no hay que medir niveles.
    bool cambio_ = false;
    for (const auto& [banca, e] : conferencia_) {
        Mic& m = mics_["conferencia:" + banca];
        if (m.abierto != e.abierto) cambio_ = true;
        m.abierto = e.abierto;
        if (!e.abierto) descartadas_.erase(banca);
    }
    if (cambio_) emit cambio();
    // Reservada, con la placa, en la pausa o probando: no se sigue a nadie, y lo que se abrió mientras
    // tanto tampoco cuenta después.
    if (const std::string f = freno_ ? freno_() : std::string(); !f.empty()) {
        desdeAhora();
        proponer(nullptr);
        return;
    }
    microfonos::Momento m;
    m.mics = conferencia_;
    m.alAire = bancas_.bancaAlAire();
    m.porMicrofono = porMicrofono_;
    m.aManoDesde = aManoDesde_;
    m.descartadas = descartadas_;
    m.ahora = QDateTime::currentMSecsSinceEpoch();
    const bool solo = modo_ == "automatico";
    m.sostenerMs = solo ? sostenerMs_ : 0;
    const std::string quien = microfonos::aQuien(m);
    if (quien.empty()) {
        proponer(nullptr);
        if (solo && microfonos::termino(m, soltarMs_)) {
            siguiendo_ = true;
            bancas_.dejarDeSeguir();
            siguiendo_ = false;
            porMicrofono_ = false;
            if (rotular_ && que_.rotulo) rotular_({});
        }
        return;
    }
    if (solo) {
        // Una banca sin nadie sentado no se puede seguir: se deja pasar hasta que se cierre.
        if (!seguirA(quien).empty()) descartadas_.insert(quien);
        proponer(nullptr);
        emit cambio();
        return;
    }
    const json i = cuerpo_.buscar(quien);
    proponer({{"banca", i.value("banca", quien)},
              {"nombre", i.value("nombre", ba::i18n::llenar(ba::i18n::traducir("asamblea", "Banca %1"), {quien}))},
              {"bloque", i.value("bloque", std::string())},
              {"fuente", "conferencia:" + quien},
              {"desde_ms", conferencia_[quien].desde}});
}

void SeguirMicrofono::mirar() {
    if (!activo_) return;
    if (fuente_ == "conferencia") {
        mirarConferencia();
        return;
    }
    // Micrófono -> integrante (el que tenga esa fuente como micrófono de su banca).
    std::map<std::string, json> porFuente;
    for (const auto& i : cuerpo_.integrantes()) {
        const std::string f = i.value("microfono", json::object()).value("fuente", std::string());
        if (!f.empty() && !i.value("banca", std::string()).empty()) porFuente[f] = i;
    }
    if (porFuente.empty()) return;
    const std::int64_t ahora = QDateTime::currentMSecsSinceEpoch();
    const std::string alAire = bancas_.bancaAlAire();
    std::string mejor;
    double mejorDb = -1000;
    bool cambio_ = false;
    for (const auto& [fuente, integrante] : porFuente) {
        const json u = bus_.ultimo("audio/nivel/" + fuente);
        if (!u.is_object()) continue;
        const json v = u["valor"];
        const double db = v.value("mudo", false) ? -100.0 : v.value("pico_db", -100.0);
        Mic& m = mics_[fuente];
        if (db >= umbralDb_) {
            m.abajoDesde = 0;
            if (m.arribaDesde == 0) m.arribaDesde = ahora;
            if (!m.abierto && ahora - m.arribaDesde >= sostenerMs_) {
                m.abierto = true;
                cambio_ = true;
            }
        } else {
            m.arribaDesde = 0;
            if (m.abajoDesde == 0) m.abajoDesde = ahora;
            if (m.abierto && ahora - m.abajoDesde >= soltarMs_) {
                m.abierto = false;
                cambio_ = true;
                if (descartada_ == fuente) descartada_.clear();
                if (propuesta_.is_object() && propuesta_.value("fuente", std::string()) == fuente) {
                    propuesta_ = nullptr;
                    publicarPropuesta();
                }
            }
        }
        // El más fuerte de los abiertos que no es el que ya está al aire.
        if (m.abierto && integrante.value("banca", std::string()) != alAire && fuente != descartada_ && db > mejorDb) {
            mejor = fuente;
            mejorDb = db;
        }
    }
    if (!mejor.empty() && (!propuesta_.is_object() || propuesta_.value("fuente", std::string()) != mejor)) {
        const json& i = porFuente[mejor];
        propuesta_ = {{"banca", i.value("banca", std::string())},
                      {"nombre", i.value("nombre", std::string())},
                      {"bloque", i.value("bloque", std::string())},
                      {"fuente", mejor},
                      {"desde_ms", ahora}};
        publicarPropuesta();
        cambio_ = true;
        if (modo_ == "automatico") aceptar();
    }
    if (cambio_) emit cambio();
}

QVariantMap SeguirMicrofono::estadoUi() const {
    return QJsonDocument::fromJson(QByteArray::fromStdString(estado().dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).object().toVariantMap();
}

void SeguirMicrofono::configurarUi(const QVariantMap& c) {
    const json j = json::parse(QJsonDocument(QJsonObject::fromVariantMap(c)).toJson(QJsonDocument::Compact).toStdString(),
                               nullptr, false);
    avisarError(QString::fromStdString(configurar(j)));
}

} // namespace ba::app::asamblea

#include "moc_SeguirMicrofono.cpp"
