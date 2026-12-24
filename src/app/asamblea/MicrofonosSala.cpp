// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/MicrofonosSala.hpp"

#include "arranque/ArchivoConfig.hpp"
#include "asamblea/Bancas.hpp"
#include "asamblea/ConferenciaDcn.hpp"
#include "asamblea/Cuerpo.hpp"
#include "asamblea/CuerpoViewModel.hpp"
#include "asamblea/SeguirMicrofono.hpp"
#include "i18n/I18nTexto.hpp"
#include "modulos/Modulos.hpp"
#include "ui/CapturaError.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>

#include <cstdlib>

namespace ba::app::asamblea {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
json deQv(const QVariantMap& m) {
    const json j = json::parse(QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact).toStdString(), nullptr, false);
    return j.is_object() ? j : json::object();
}
std::string texto(const json& j, const char* k) {
    const auto it = j.is_object() ? j.find(k) : j.end();
    return j.is_object() && it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
int unidadDe(const json& i) { return std::atoi(texto(i, "dcn_unidad").c_str()); }
} // namespace

MicrofonosSala::MicrofonosSala(ConferenciaDcn& dcn, SeguirMicrofono& seguir, Bancas& bancas, CuerpoViewModel& cuerpo,
                               std::filesystem::path equipo, QObject* parent)
    : QObject(parent), dcn_(dcn), seguir_(seguir), bancas_(bancas), cuerpo_(cuerpo),
      archivo_(std::move(equipo) / "Config" / "microfonos-equipo.json") {
    equipo_ = config::leerObjeto(archivo_);
    // Varios avisos juntos (la central manda ráfagas), un solo cálculo.
    tarde_.setSingleShot(true);
    tarde_.setInterval(30);
    connect(&tarde_, &QTimer::timeout, this, &MicrofonosSala::recalcular);
    const auto luego = [this]() { tarde_.start(); };
    connect(&dcn_, &ConferenciaDcn::cambio, this, luego);
    connect(&seguir_, &SeguirMicrofono::cambio, this, luego);
    connect(&bancas_, &Bancas::cambio, this, luego);
    connect(&cuerpo_, &CuerpoViewModel::cambio, this, luego);
    // La placa, la pausa y la sesión no avisan acá: con el equipo en uso se miran cada tanto.
    vigia_.setInterval(500);
    connect(&vigia_, &QTimer::timeout, this, &MicrofonosSala::recalcular);
    subMic_ = dcn_.escuchar("microfono",
                             [this](const json& v) { alAbrir(v, false); });
    subPedido_ = dcn_.escuchar("pedido",
                                [this](const json& v) { alAbrir(v, true); });
    seguir_.setFreno([this]() { return freno(); });
    seguir_.setRotular([this](const std::string& banca) {
        const std::string quien = banca.empty() ? std::string() : cuerpo_.cuerpo().buscar(banca).value("nombre", std::string());
        if (a_.hacer && tipo() == "agenda") a_.hacer("habla", {{"nombre", quien}, {"sinDeshacer", true}});
    });
    recalcular();
}

MicrofonosSala::~MicrofonosSala() {
    dcn_.dejarDeEscuchar(subMic_);
    dcn_.dejarDeEscuchar(subPedido_);
    seguir_.setFreno({});
    seguir_.setRotular({});
}

void MicrofonosSala::setAfuera(Afuera a) {
    a_ = std::move(a);
    recalcular();
}

std::string MicrofonosSala::tipo() const { return a_.tipo ? a_.tipo() : std::string(); }

bool MicrofonosSala::conBancas() const {
    const std::string t = tipo();
    return t.empty() || t == "expedientes";
}

bool MicrofonosSala::enUso() const {
    return modulos::prendido("microfonos") && estado_.contains("equipo") && texto(estado_["equipo"], "estado") != "sin_equipo";
}

std::string MicrofonosSala::freno() const {
    microfonos::Salida s = a_.salida ? a_.salida() : microfonos::Salida{};
    s.probando = prueba_;
    s.ejemplo = dcn_.simulada();
    s.enPausa = a_.vista && microfonos::enPausa(tipo(), a_.vista());
    return microfonos::freno(s);
}

bool MicrofonosSala::conectado() const {
    return microfonos::conexion(dcn_.pluginUi().toStdString(), dcn_.estado(), dcn_.configJson())["estado"] == "conectado";
}

json MicrofonosSala::hace() const {
    const json s = seguir_.estado();
    const bool activo = s.value("activo", false) && s.value("fuente", std::string()) == "conferencia";
    return {{"modo", !activo ? "mano" : s.value("modo", std::string()) == "automatico" ? "solo" : "avisa"},
            {"rotulo", s.value("rotulo", true)},
            {"camara", s.value("camara", true)}};
}

void MicrofonosSala::recalcular() {
    if (!modulos::prendido("microfonos")) return;
    const bool bancas = conBancas();
    json e = microfonos::mesa(cuerpo_.cuerpo().integrantes(), dcn_.estado(), probados_, !bancas);
    json con = microfonos::conexion(dcn_.pluginUi().toStdString(), dcn_.estado(), dcn_.configJson());
    if (conectando_ && con["estado"] != "conectado") con["estado"] = "conectando";
    else if (!error_.empty() && con["estado"] != "conectado") {
        con["estado"] = "sin_conexion";
        con["motivo"] = error_;
    }
    const bool conectado = con["estado"] == "conectado";
    // Sin conexión, lo último que dijo el equipo ya no vale: ningún micrófono figura abierto.
    json abiertos = json::array();
    const std::string alAire = bancas_.bancaAlAire();
    for (json& a : e["asientos"]) {
        if (!conectado) a["abierto"] = false, a["pide"] = 0, a["conectada"] = false;
        a["alAire"] = !alAire.empty() && a["banca"] == alAire;
        if (a["abierto"] == true) abiertos.push_back({{"banca", a["banca"]}, {"nombre", a["nombre"]}, {"unidad", a["unidad"]}, {"alAire", a["alAire"]}});
    }
    if (!conectado) e["sueltos"] = json::array();
    e["equipo"] = con;
    e["bancas"] = bancas;
    e["hace"] = hace();
    e["abiertos"] = abiertos;
    const json propuesta = seguir_.estado().value("propuesta", json());
    e["propuesta"] = conectado && propuesta.is_object() ? propuesta : json();
    e["freno"] = con["estado"] == "sin_equipo" ? std::string() : freno();
    e["prueba"] = prueba_;
    e["ultimo"] = ultimo_;
    e["esperando"] = espera_;
    e["puertos"] = puertos_;
    e["buscando"] = buscando_;
    e["camaras"] = a_.camaras ? a_.camaras() : json::array();
    json personas = json::array();
    if (!bancas)
        for (json& p : microfonos::personas(tipo(), a_.vista ? a_.vista() : json(), a_.padron ? a_.padron() : json())) {
            for (const json& a : e["asientos"])
                if (a["nombre"] == p["nombre"]) p["banca"] = a["banca"];
            personas.push_back(p);
        }
    e["personas"] = personas;
    const json siempre = equipo_.value("conexion", json());
    e["siempre"] = siempre.is_object() ? json{{"como", siempre.value("como", std::string())}, {"donde", siempre.value("donde", std::string())}} : json();
    if (conectado) guardarEquipo();
    const bool vigilar = con["estado"] != "sin_equipo";
    if (vigilar != vigia_.isActive()) vigilar ? vigia_.start() : vigia_.stop();
    if (e == estado_) return;
    estado_ = std::move(e);
    emit cambio();
}

void MicrofonosSala::guardarEquipo() {
    if (dcn_.simulada()) return;
    const json c = dcn_.configJson(), con = microfonos::conexion("corriendo", dcn_.estado(), c);
    json n = equipo_;
    n["conexion"] = {{"como", con["como"]},
                     {"donde", con["donde"]},
                     {"velocidad", c.value("velocidad", 115200)},
                     {"protocolo", c.value("protocolo", std::string("full"))},
                     {"manejar", !c.value("solo_escuchar", true)}};
    for (const json& i : cuerpo_.cuerpo().integrantes())
        if (const int u = unidadDe(i); u > 0) {
            const json t = i.value("preset_ptz", json());
            if (t.is_object()) n["camaras"][std::to_string(u)] = t;
        }
    if (n == equipo_) return;
    equipo_ = n;
    config::guardar(archivo_, equipo_);
}

// --- La conexión --------------------------------------------------------------------------------

std::string MicrofonosSala::conectar(const json& pedido, bool persona) {
    json c = pedido;
    const bool siempre = texto(c, "como") == "siempre";
    const json guardada = equipo_.value("conexion", json::object());
    if (siempre) {
        if (guardada.empty()) return traducir("asamblea", "En esta computadora todavía no se conectó ningún equipo de micrófonos.");
        c = guardada;
    }
    // Con la dirección sola, es por la red.
    if (!c.contains("como") && c.contains("donde")) c["como"] = "red";
    const std::string como = texto(c, "como"), donde = texto(c, "donde");
    json cfg;
    if (como == "red") {
        if (donde.empty()) return traducir("asamblea", "Falta la dirección del equipo. La sabe quien lo instaló: son cuatro números con puntos.");
        cfg = {{"transporte", "tcp"}, {"host", donde}};
    } else if (como == "cable") {
        if (donde.empty()) return traducir("asamblea", "Elegí a qué cable está conectado.");
        cfg = {{"transporte", "serie"}, {"puerto", donde}};
        if (c.contains("velocidad")) cfg["velocidad"] = c["velocidad"];
        if (c.contains("protocolo")) cfg["protocolo"] = c["protocolo"];
    } else if (como == "ejemplo") {
        // El botón abre el micrófono, sin que nadie se lo habilite: es lo que se quiere practicar.
        cfg = {{"transporte", "simulador"}, {"simulador_modo", "delegado_lista"}};
    } else {
        return traducir("asamblea", "¿Cómo está conectado? Por la red, por cable o el de ejemplo.");
    }
    // Un equipo de verdad empieza escuchando: nadie le cierra el micrófono a una sala por conectarse.
    // El que ya se manejaba en esta computadora, sigue igual.
    const bool elMismo = texto(guardada, "como") == como && texto(guardada, "donde") == donde;
    cfg["solo_escuchar"] = como != "ejemplo" && !(elMismo && guardada.value("manejar", false));
    error_.clear();
    conectando_ = true;
    probados_.clear();
    ultimo_ = nullptr;
    tarde_.start();
    QPointer<MicrofonosSala> yo(this);
    dcn_.conectar(
        cfg,
        [yo](bool ok, const json&, const std::string& e) {
            if (!yo) return;
            yo->conectando_ = false;
            yo->error_ = ok ? std::string() : microfonos::enPalabras(e);
            yo->tarde_.start();
        },
        persona);
    return {};
}

std::string MicrofonosSala::desconectar() {
    error_.clear();
    espera_ = nullptr;
    prueba_ = false;
    dcn_.control("desconectar", json::object(), [](bool, const json&, const std::string&) {});
    tarde_.start();
    return {};
}

std::string MicrofonosSala::manejar(bool si) {
    if (!conectado()) return traducir("asamblea", "Primero conectá el equipo de micrófonos.");
    QPointer<MicrofonosSala> yo(this);
    dcn_.conectar({{"solo_escuchar", !si}}, [yo](bool ok, const json&, const std::string& e) {
        if (yo && !ok) emit yo->notify(QString::fromStdString(microfonos::enPalabras(e)), "error");
    });
    return {};
}

void MicrofonosSala::buscarCablesUi() {
    buscando_ = true;
    puertos_ = json::array();
    error_.clear();
    recalcular();
    QPointer<MicrofonosSala> yo(this);
    const auto termina = [yo](const std::string& error) {
        if (!yo) return;
        yo->buscando_ = false;
        yo->error_ = error;
        yo->tarde_.start();
    };
    dcn_.prender(
        [yo, termina](const std::string& e) {
            if (!yo) return;
            if (!e.empty()) return termina(e);
            yo->dcn_.control("puertos", json::object(), [yo, termina](bool ok, const json& r, const std::string& error) {
                if (yo && ok) yo->puertos_ = r.value("puertos", json::array());
                termina(ok ? std::string() : error);
            });
        },
        true);
}

// --- De quién es cada micrófono --------------------------------------------------------------------

json MicrofonosSala::asiento(int unidad) const {
    for (const json& i : cuerpo_.cuerpo().integrantes())
        if (unidad > 0 && unidadDe(i) == unidad) return i;
    return json::object();
}

void MicrofonosSala::soltarUnidad(int unidad, const std::string& menosId) {
    Cuerpo& c = cuerpo_.cuerpo();
    for (const json& i : c.integrantes()) {
        const std::string id = texto(i, "id");
        if (unidadDe(i) != unidad || id == menosId) continue;
        // El que se sentó desde acá no existe sin su micrófono; una banca del cuerpo, sí.
        if (Cuerpo::esDeMicrofono(i)) c.borrar(id);
        else c.guardar({{"id", id}, {"dcn_unidad", ""}}, nullptr);
    }
}

std::string MicrofonosSala::asignar(const json& a) {
    const int unidad = a.contains("unidad") && a["unidad"].is_number() ? a["unidad"].get<int>() : std::atoi(texto(a, "unidad").c_str());
    const std::string banca = texto(a, "banca"), nombre = texto(a, "nombre");
    if (unidad <= 0) return traducir("asamblea", "¿Cuál micrófono?");
    Cuerpo& c = cuerpo_.cuerpo();
    if (banca.empty() && nombre.empty()) {
        soltarUnidad(unidad, {});
        probados_.erase(unidad);
        return {};
    }
    std::string id, lugar, error;
    if (conBancas() || nombre.empty()) {
        const json i = c.buscar(banca.empty() ? nombre : banca);
        id = texto(i, "id");
        lugar = texto(i, "banca");
        if (id.empty() || lugar.empty())
            return llenar(traducir("asamblea", "No hay nadie en la banca %1. Primero cargala en «Integrantes»."), {banca.empty() ? nombre : banca});
        soltarUnidad(unidad, id);
        c.guardar({{"id", id}, {"dcn_unidad", std::to_string(unidad)}}, &error);
    } else {
        // El asiento es el micrófono: lleva su número, y quien cambia de lugar toma la cámara de ese lugar.
        json i;
        for (const json& x : c.integrantes())
            if (Cuerpo::normalizar(texto(x, "nombre")) == Cuerpo::normalizar(nombre)) i = x;
        id = texto(i, "id");
        soltarUnidad(unidad, id);
        lugar = std::to_string(unidad);
        if (const json otro = c.buscar(lugar); !otro.empty() && texto(otro, "banca") == lugar && texto(otro, "id") != id) lugar = "M" + lugar;
        json g{{"nombre", id.empty() ? nombre : texto(i, "nombre")}, {"banca", lugar}, {"dcn_unidad", std::to_string(unidad)}};
        if (id.empty()) g["de_microfono"] = true;
        else g["id"] = id;
        if (const std::string cargo = texto(a, "cargo"); !cargo.empty()) g["cargo_oficial"] = cargo;
        id = c.guardar(g, &error);
        // El nombre ya lo cargó una persona en la lista del evento.
        if (!id.empty()) c.validar(id, "lista del evento");
    }
    if (!error.empty()) return error;
    probados_.erase(unidad);
    // La cámara que enfocaba a ese micrófono la vez pasada, si sigue estando.
    const json antes = equipo_.value("camaras", json::object()).value(std::to_string(unidad), json());
    if (antes.is_object() && c.toma(lugar).empty() && a_.camaras)
        for (const json& cam : a_.camaras())
            if (texto(cam, "nombre") == texto(antes, "camara")) c.setToma(lugar, texto(antes, "camara"), texto(antes, "posicion"), true);
    return {};
}

std::string MicrofonosSala::lugarDe(const json& a) const {
    if (a.contains("unidad") && a["unidad"].is_number()) return texto(asiento(a["unidad"].get<int>()), "banca");
    const std::string banca = texto(a, "banca"), nombre = Cuerpo::normalizar(texto(a, "nombre"));
    for (const json& i : cuerpo_.cuerpo().integrantes())
        if (const std::string b = texto(i, "banca"); !b.empty() && (banca.empty() ? !nombre.empty() && Cuerpo::normalizar(texto(i, "nombre")) == nombre : b == banca)) return b;
    return {};
}

std::string MicrofonosSala::camara(const std::string& banca, const std::string& cual, const std::string& posicion) {
    const std::string e = cuerpo_.cuerpo().setToma(banca, cual, posicion, true);
    tarde_.start();
    return e;
}

std::string MicrofonosSala::esperar(const json& a) {
    espera_ = nullptr;
    tarde_.start();
    if (a.empty()) return {};
    if (!conectado()) return traducir("asamblea", "Primero conectá el equipo de micrófonos.");
    if (a.value("todas", false)) {
        espera_ = {{"todas", true}};
        siguienteEspera();
        return espera_.is_null() ? traducir("asamblea", "Todas las bancas ya tienen su micrófono.") : std::string();
    }
    if (texto(a, "banca").empty() && texto(a, "nombre").empty()) return traducir("asamblea", "¿De quién es el micrófono?");
    espera_ = {{"banca", texto(a, "banca")}, {"nombre", texto(a, "nombre")}, {"cargo", texto(a, "cargo")}};
    if (conBancas() && texto(espera_, "nombre").empty()) espera_["nombre"] = texto(cuerpo_.cuerpo().buscar(texto(a, "banca")), "nombre");
    return {};
}

std::string MicrofonosSala::elegir(int unidad) {
    if (!espera_.is_object()) return traducir("asamblea", "¿De quién es el micrófono?");
    json a = espera_;
    a["unidad"] = unidad;
    const bool todas = espera_.value("todas", false);
    espera_ = nullptr;
    tarde_.start();
    const std::string e = asignar(a);
    if (e.empty() && todas) siguienteEspera();
    return e;
}

void MicrofonosSala::siguienteEspera() {
    const json m = microfonos::mesa(cuerpo_.cuerpo().integrantes(), json::object(), {}, false);
    espera_ = nullptr;
    for (const json& s : m["asientos"])
        if (s["unidad"] == 0) {
            espera_ = {{"todas", true}, {"banca", s["banca"]}, {"nombre", s["nombre"]}, {"cargo", ""}};
            return;
        }
}

void MicrofonosSala::alAbrir(const json& v, bool pedido) {
    if (!v.is_object()) return;
    const int unidad = v.contains("unidad") && v["unidad"].is_number() ? v["unidad"].get<int>() : 0;
    const bool aprieta = pedido ? texto(v, "accion") == "alta" : v.value("abierto", false);
    if (unidad <= 0 || !aprieta) return;
    if (espera_.is_object()) {
        // El de otro no se le saca a nadie por un botón apretado de más.
        if (const json de = asiento(unidad); !de.empty() && texto(de, "banca") != texto(espera_, "banca") && texto(de, "nombre") != texto(espera_, "nombre")) {
            espera_["ocupado"] = de.value("nombre", std::string());
            tarde_.start();
            return;
        }
        if (const std::string e = elegir(unidad); !e.empty()) emit notify(QString::fromStdString(e), "error");
        return;
    }
    const json quien = asiento(unidad);
    if (prueba_) {
        probados_.insert(unidad);
        ultimo_ = {{"unidad", unidad},
                   {"nombre", texto(quien, "nombre")},
                   {"que", microfonos::queHaria({{"nombre", texto(quien, "nombre")}, {"camara", texto(quien.value("preset_ptz", json::object()), "camara")}}, hace())}};
        tarde_.start();
        return;
    }
    // En una reunión, quien habló estuvo.
    if (!pedido && !quien.empty() && a_.hacer && tipo() == "acuerdos" && !dcn_.simulada() && freno().empty())
        a_.hacer("presentes", {{"nombres", texto(quien, "nombre")}, {"sumar", true}, {"sinDeshacer", true}});
}

// --- Qué pasa cuando uno se abre --------------------------------------------------------------------

std::string MicrofonosSala::configurar(const json& c) {
    json s{{"fuente", "conferencia"}, {"corte", "directo"}};
    if (c.contains("modo")) {
        const std::string m = texto(c, "modo");
        if (m != "mano" && m != "avisa" && m != "solo") return traducir("asamblea", "modo: mano, avisa o solo");
        s["activo"] = m != "mano";
        if (m != "mano") s["modo"] = m == "solo" ? "automatico" : "proponer";
    }
    for (const char* k : {"rotulo", "camara"})
        if (c.contains(k) && c[k].is_boolean()) s[k] = c[k];
    const std::string e = seguir_.configurar(s);
    tarde_.start();
    return e;
}

std::string MicrofonosSala::probar(bool si) {
    if (si && !conectado()) return traducir("asamblea", "Primero conectá el equipo de micrófonos.");
    if (si && !prueba_) probados_.clear();
    prueba_ = si;
    ultimo_ = nullptr;
    espera_ = nullptr;
    tarde_.start();
    return {};
}

std::string MicrofonosSala::apretar(int unidad) {
    if (!dcn_.simulada() || !conectado()) return traducir("asamblea", "Eso es solo con el equipo de ejemplo.");
    // El botón de una unidad abre y cierra: es un toque, como en la mesa.
    dcn_.control("simular_boton", {{"unidad", unidad}, {"quien", "interfaz"}}, [](bool, const json&, const std::string&) {});
    return {};
}

std::string MicrofonosSala::darPalabra(const std::string& banca) { return seguir_.seguirA(banca); }

void MicrofonosSala::descartar() { seguir_.descartar(); }

void MicrofonosSala::terminar() {
    bancas_.dejarDeSeguir();
    if (a_.hacer && tipo() == "agenda") a_.hacer("habla", {{"nombre", ""}, {"sinDeshacer", true}});
}

// --- Para la ventana --------------------------------------------------------------------------------

QVariantMap MicrofonosSala::estadoUi() const {
    return QJsonDocument::fromJson(QByteArray::fromStdString(estado_.dump(-1, ' ', false, json::error_handler_t::replace))).object().toVariantMap();
}

bool MicrofonosSala::sinError(const std::string& e) {
    if (!e.empty() && !::ba::app::CapturaError::tomar(QString::fromStdString(e))) emit notify(QString::fromStdString(e), "error");
    return e.empty();
}

bool MicrofonosSala::conectarUi(const QVariantMap& c) { return sinError(conectar(deQv(c), true)); }
bool MicrofonosSala::asignarUi(const QVariantMap& a) { return sinError(asignar(deQv(a))); }
bool MicrofonosSala::esperarUi(const QVariantMap& a) { return sinError(esperar(deQv(a))); }
bool MicrofonosSala::ajustarUi(const QVariantMap& c) { return sinError(configurar(deQv(c))); }

} // namespace ba::app::asamblea

#include "moc_MicrofonosSala.cpp"
