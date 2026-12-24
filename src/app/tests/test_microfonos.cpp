// test_microfonos.cpp — los micrófonos de mesa: las reglas y la vista, con un equipo de mentira.
#include "asamblea/Bancas.hpp"
#include "asamblea/ConferenciaDcn.hpp"
#include "asamblea/CuerpoViewModel.hpp"
#include "asamblea/MicrofonosReglas.hpp"
#include "asamblea/MicrofonosSala.hpp"
#include "asamblea/SeguirMicrofono.hpp"
#include "control/BusEventos.hpp"
#include "plugins/Plugins.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>
#include <set>

using namespace ba::app;
using json = nlohmann::json;
namespace mic = asamblea::microfonos;

// La central de verdad se maneja con un plugin, y eso es de ba-app: acá no hay ninguno.
namespace ba::app::plugins {
json Plugins::estado(const std::string&) const { return json::object(); }
json Plugins::aprobar(const std::string&, const std::string&) { return json::object(); }
bool Plugins::aprobadoVigente(const std::string&) const { return false; }
std::string Plugins::desdeEjemplo(const std::string&, const std::string&) { return "-"; }
void Plugins::activar(const std::string&, bool, std::function<void(json)>) {}
void Plugins::pedir(const std::string&, const std::string&, const json&, std::function<void(json)>, int) {}
} // namespace ba::app::plugins

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                             \
    do {                                                        \
        if (!(c)) {                                             \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__); \
            ++g_fallas;                                         \
        } else {                                                \
            std::printf("ok: %s\n", m);                         \
        }                                                       \
    } while (0)

void esperar(int ms) {
    QEventLoop l;
    QTimer::singleShot(ms, &l, &QEventLoop::quit);
    l.exec();
}

/// La central, sin plugin: contesta como el simulador (assets/plugins/bosch-dcn).
class Equipo : public asamblea::ConferenciaDcn {
   public:
    Equipo(control::BusEventos& b, const std::filesystem::path& d) : ConferenciaDcn({}, b, d), bus(b) {}
    QString pluginUi() const override { return prendido ? "corriendo" : "apagado"; }
    json configJson() const override { return config; }
    void prender(std::function<void(const std::string&)> listo, bool persona) override {
        prendido = true;
        aprobado = aprobado || persona;
        listo({});
    }
    void control(const std::string& n, const json& a, Listo listo, int) override {
        pedidos.push_back(n);
        if (n == "conectar") {
            config.update(a);
            if (config.value("host", std::string()) == "10.0.0.9") return listo(false, {}, "timed out");
            conectado = true;
            publicar();
        } else if (n == "desconectar") {
            conectado = false;
            bus.publicar("plugin/bosch-dcn/dcn/estado", {{"enlace", "caido"}, {"motivo", "desconectada"}}, true);
        } else if (n == "simular_boton") {
            boton(a.value("unidad", 0));
        }
        listo(true, json::object(), {});
    }
    void publicar() {
        json u = json::array(), ab = json::array();
        for (int i = 1; i <= 6; ++i) u.push_back({{"unidad", i}, {"conectada", true}});
        for (int i : abiertos) ab.push_back(i);
        bus.publicar("plugin/bosch-dcn/dcn/estado",
                     {{"enlace", "ok"}, {"motivo", ""}, {"unidades", u}, {"abiertos_unidades", ab}, {"solo_escuchar", config.value("solo_escuchar", true)}}, true);
    }
    void boton(int u) {
        const bool abre = !abiertos.count(u);
        abre ? (void)abiertos.insert(u) : (void)abiertos.erase(u);
        bus.publicar("plugin/bosch-dcn/conferencia/microfono", {{"banca", ""}, {"unidad", u}, {"abierto", abre}, {"origen", "sala"}});
        publicar();
    }
    control::BusEventos& bus;
    json config = json::object();
    std::set<int> abiertos;
    std::vector<std::string> pedidos;
    bool prendido = false, conectado = false, aprobado = false;
};

/// Un sistema entero, del tipo que se pida.
struct Caso {
    QTemporaryDir dir, equipoDir;
    std::string tipo;
    json vista = json::object();
    mic::Salida salida;
    std::vector<std::pair<std::string, json>> hechas;
    std::vector<std::string> cortes, micros;
    control::BusEventos bus;
    std::unique_ptr<asamblea::CuerpoViewModel> cuerpo;
    std::unique_ptr<asamblea::Bancas> bancas;
    std::unique_ptr<asamblea::SeguirMicrofono> seguir;
    std::unique_ptr<Equipo> dcn;
    std::unique_ptr<asamblea::MicrofonosSala> sala;
    explicit Caso(std::string t) : tipo(std::move(t)) {
        const std::filesystem::path d = dir.path().toStdString();
        cuerpo = std::make_unique<asamblea::CuerpoViewModel>(d);
        asamblea::Bancas::Ganchos g;
        g.microfono = [this](const std::string& f, bool) { micros.push_back(f); };
        g.microfonoBanca = [this](const std::string& b, bool, bool) { return micros.push_back(b), true; };
        g.escenaDe = [](const std::string& c) { return "Escena " + c; };
        g.cortar = [this](const std::string& e) { cortes.push_back(e); };
        g.armar = [this](const std::string& e) { cortes.push_back("armada " + e); };
        bancas = std::make_unique<asamblea::Bancas>(cuerpo->cuerpo(), g);
        seguir = std::make_unique<asamblea::SeguirMicrofono>(d, bus, cuerpo->cuerpo(), *bancas);
        dcn = std::make_unique<Equipo>(bus, d);
        armar();
    }
    void armar() {
        sala = std::make_unique<asamblea::MicrofonosSala>(*dcn, *seguir, *bancas, *cuerpo, bus, equipoDir.path().toStdString());
        sala->setAfuera({.tipo = [this]() { return tipo; },
                         .vista = [this]() { return vista; },
                         .padron = []() { return json::array({{{"nombre", "Luz Invitada"}}}); },
                         .camaras = []() { return json::array({{{"nombre", "Mesa"}, {"posiciones", json::array()}}, {{"nombre", "Atril"}, {"posiciones", json::array({"Cerca"})}}}); },
                         .salida = [this]() { return salida; },
                         .hacer = [this](const std::string& a, const json& x) { hechas.emplace_back(a, x); }});
    }
    json est() {
        sala->refrescar();
        esperar(60);
        return sala->estado();
    }
    json asiento(const std::string& nombre) {
        const json e = est();
        for (const json& a : e["asientos"])
            if (a["nombre"] == nombre) return a;
        return json::object();
    }
    std::string alAire() const { return bancas->bancaAlAire(); }
};

void reglas() {
    mic::Momento m;
    m.ahora = 10000;
    m.sostenerMs = 800;
    CHECK(mic::aQuien(m).empty(), "sin micrófonos no se sigue a nadie");
    m.mics["1"] = {true, 5000};
    CHECK(mic::aQuien(m) == "1", "el que se abrió");
    m.mics["2"] = {true, 9900};
    CHECK(mic::aQuien(m) == "1", "el que recién se abrió todavía no (un toque de más)");
    m.mics["2"] = {true, 8000};
    CHECK(mic::aQuien(m) == "2", "con dos abiertos, el último");
    m.alAire = "2", m.porMicrofono = true;
    CHECK(mic::aQuien(m).empty(), "y ahí se queda: no va y viene entre los dos");
    m.aManoDesde = 9000, m.porMicrofono = false, m.alAire = "5";
    CHECK(mic::aQuien(m).empty(), "lo que decidió una persona manda sobre lo que ya estaba abierto");
    m = {};
    m.mics["1"] = {false, 1000}, m.alAire = "1", m.porMicrofono = true, m.ahora = 3000;
    CHECK(!mic::termino(m, 2500) && mic::termino(m, 1500), "termina un rato después de cerrar");
    m.porMicrofono = false;
    CHECK(!mic::termino(m, 1500), "al que le dio la palabra una persona no se la saca su micrófono");

    mic::Salida s;
    CHECK(mic::freno(s).empty(), "nada que frene");
    for (const char* e : {"reservada", "intermedio", "levantada"}) {
        s = {}, s.sesion = e;
        CHECK(!mic::freno(s).empty(), e);
    }
    s = {}, s.sesion = "abierta";
    CHECK(mic::freno(s).empty(), "con la sesión abierta, sigue");
    s.tapada = true;
    CHECK(!mic::freno(s).empty(), "con la placa puesta, no");
    s = {}, s.ejemplo = true;
    CHECK(mic::freno(s).empty(), "el de ejemplo se puede practicar");
    s.saliendo = true;
    CHECK(!mic::freno(s).empty(), "pero no toca una transmisión de verdad");

    CHECK(mic::conexion("no_instalado", {}, {})["estado"] == "sin_equipo", "sin instalar no hay equipo, y no es un error");
    CHECK(mic::conexion("corriendo", {{"enlace", "caido"}, {"motivo", "falta elegir el puerto"}}, {{"transporte", "serie"}})["estado"] == "sin_equipo",
          "prendido y sin configurar, tampoco");
    const json c = mic::conexion("corriendo", {{"enlace", "caido"}, {"motivo", "timed out"}}, {{"transporte", "tcp"}, {"host", "10.0.0.2"}});
    CHECK(c["estado"] == "sin_conexion" && c["motivo"].get<std::string>().find("timed") == std::string::npos, "el motivo, en palabras");
}

void concejo() {
    Caso k("expedientes");
    k.cuerpo->cuerpo().guardar({{"nombre", "Ana Pérez"}, {"banca", "3"}}, nullptr);
    k.cuerpo->cuerpo().guardar({{"nombre", "Juan Gómez"}, {"banca", "7"}}, nullptr);
    json e = k.est();
    CHECK(e["equipo"]["estado"] == "sin_equipo" && e["bancas"] == true && e["asientos"].size() == 2, "sin equipo: las bancas ya están, nada falla");
    CHECK(!k.sala->enUso() && k.dcn->pedidos.empty() && e["freno"] == "", "y nadie le habla a ningún equipo");
    CHECK(!k.sala->esperar({{"banca", "3"}}).empty() && !k.sala->probar(true).empty(), "sin equipo no se espera un botón ni se prueba");
    CHECK(!k.sala->conectar({{"como", "red"}}).empty(), "por la red falta la dirección");
    CHECK(!k.sala->conectar({{"como", "siempre"}}).empty(), "el de siempre, si hubo uno");

    CHECK(k.sala->conectar({{"como", "red"}, {"donde", "10.0.0.9"}}, true).empty(), "conectar al que no contesta");
    e = k.est();
    CHECK(e["equipo"]["estado"] == "sin_conexion" && !e["equipo"]["motivo"].get<std::string>().empty(), "se dice que no contesta");
    CHECK(k.sala->conectar({{"como", "red"}, {"donde", "10.0.0.5"}}, true).empty(), "conectar por la red");
    e = k.est();
    CHECK(e["equipo"]["estado"] == "conectado" && e["equipo"]["escucha"] == true && k.dcn->aprobado, "conectado, solo escuchando");
    CHECK(e["sueltos"].size() == 6, "los seis micrófonos son de nadie");
    CHECK(k.sala->asignar({{"unidad", 1}, {"banca", "99"}}) != "", "a una banca que no hay, no");

    // Apretando el botón en el salón, banca por banca.
    CHECK(k.sala->esperar({{"todas", true}}).empty(), "todas las bancas");
    k.dcn->boton(4);
    CHECK(k.asiento("Ana Pérez")["unidad"] == 4, "la primera, con el botón que se apretó");
    CHECK(k.est()["esperando"]["banca"] == "7", "sigue la otra");
    k.dcn->boton(4), k.dcn->boton(4);
    CHECK(k.est()["esperando"].value("ocupado", std::string()) == "Ana Pérez", "el de otro no se lo saca");
    k.dcn->boton(2);
    CHECK(k.asiento("Juan Gómez")["unidad"] == 2 && k.est()["esperando"].is_null(), "terminó");
    CHECK(k.alAire().empty() && k.cortes.empty(), "asignar no cambió lo que sale");
    CHECK(k.sala->camara("3", "Mesa", "").empty() && k.sala->camara("7", "Atril", "Cerca").empty(), "una cámara fija y otra con posición");

    // La prueba: se marca y se dice qué haría, y nada cambia.
    CHECK(k.sala->configurar({{"modo", "solo"}}).empty() && k.sala->probar(true).empty(), "solo, y a probar");
    k.dcn->boton(4), k.dcn->boton(2), k.dcn->boton(4), k.dcn->boton(2); // cierra y vuelve a abrir
    esperar(1300);
    e = k.est();
    CHECK(k.alAire().empty() && k.cortes.empty(), "probando no cambia nada");
    CHECK(k.asiento("Ana Pérez")["probado"] == true && e["ultimo"].is_object() && !e["ultimo"]["que"].get<std::string>().empty(), "y se dice qué haría");
    k.sala->probar(false);
    esperar(1300);
    CHECK(k.alAire().empty(), "lo que quedó abierto de la prueba no cuenta después");
    while (!k.dcn->abiertos.empty()) k.dcn->boton(*k.dcn->abiertos.begin());

    // En la sesión.
    k.salida.sesion = "abierta";
    k.dcn->boton(4);
    esperar(1200);
    CHECK(k.alAire() == "3" && k.cortes == std::vector<std::string>{"Escena Mesa"}, "abre: la palabra y la cámara");
    CHECK(k.bancas->oradorParaZocalo().value("nombre", std::string()) == "Ana Pérez", "y su nombre");
    CHECK(k.micros.empty(), "sin tocar ningún micrófono");
    // Reservada: nada de lo que se abra se cuenta, ni entonces ni al volver.
    k.salida.sesion = "reservada";
    k.dcn->boton(2);
    esperar(1200);
    CHECK(k.alAire() == "3" && k.cortes.size() == 1 && !k.est()["freno"].get<std::string>().empty(), "reservada: no cambia nada");
    CHECK(!k.sala->darPalabra("7").empty(), "ni a mano desde acá");
    k.salida.sesion = "abierta";
    esperar(1200);
    CHECK(k.alAire() == "3", "al volver, lo que se abrió en reserva no destapa a nadie");
    k.salida.tapada = true;
    k.dcn->boton(2), k.dcn->boton(2);
    esperar(1200);
    CHECK(k.alAire() == "3" && k.cortes.size() == 1, "con la placa tampoco");
    k.salida.tapada = false;
    esperar(200);

    // Solo avisar: propone y una persona acepta o descarta.
    CHECK(k.sala->configurar({{"modo", "avisa"}, {"camara", false}}).empty(), "solo avisar, sin cámara");
    k.dcn->boton(2), k.dcn->boton(2);
    esperar(300);
    e = k.est();
    CHECK(e["propuesta"].is_object() && e["propuesta"]["banca"] == "7" && k.alAire() == "3", "avisa y espera");
    CHECK(k.sala->darPalabra("7").empty() && k.alAire() == "7" && k.cortes.size() == 1, "aceptado: la palabra, sin cambiar la cámara");
    CHECK(k.est()["propuesta"].is_null(), "ya no hay nada que aceptar");
    k.sala->configurar({{"modo", "solo"}});
    k.sala->terminar();
    esperar(1200);
    CHECK(k.alAire().empty() && k.micros.empty(), "terminar a mano: con el micrófono todavía abierto no vuelve solo");

    // Sin conexión, nada figura abierto; y el de siempre vuelve con sus cámaras.
    k.sala->desconectar();
    e = k.est();
    CHECK(e["equipo"]["estado"] == "sin_equipo" && e["abiertos"].empty() && e["siempre"]["donde"] == "10.0.0.5", "suelto, y se acuerda");
    k.cuerpo->cuerpo().setToma("3", "", "");
    k.sala->asignar({{"unidad", 4}});
    CHECK(k.asiento("Ana Pérez")["unidad"] == 0, "sin nadie, el micrófono queda suelto y la banca sigue");
    CHECK(k.sala->conectar({{"como", "siempre"}}).empty(), "el de siempre");
    k.sala->asignar({{"unidad", 4}, {"banca", "3"}});
    CHECK(k.asiento("Ana Pérez")["camara"] == "Mesa", "con la cámara que lo enfocaba");
}

void mesa() {
    Caso k("agenda");
    k.vista = {{"privado",
                {{"enCurso", {{"actual", "p1"}}},
                 {"charlas",
                  {{{"id", "c0"}, {"tipo", "charla"}, {"estado", "pendiente"}, {"nombres", json::array({"Marta Ríos"})}, {"cargo", "Médica"}},
                   {{"id", "p1"}, {"tipo", "panel"}, {"estado", "actual"}, {"nombres", json::array({"Leo Paz", "Sol Vera"})}}}}}}};
    json e = k.est();
    CHECK(e["bancas"] == false && e["asientos"].empty(), "sin bancas, la mesa empieza vacía");
    CHECK(e["personas"].size() == 4 && e["personas"][0]["nombre"] == "Leo Paz", "las personas salen del programa, primero las de ahora");
    k.sala->conectar({{"como", "ejemplo"}});
    esperar(60);
    CHECK(k.sala->asignar({{"unidad", 1}, {"nombre", "Leo Paz"}}).empty() && k.sala->asignar({{"unidad", 2}, {"nombre", "Sol Vera"}}).empty(), "dos con micrófono");
    CHECK(asamblea::Cuerpo::esDeMicrofono(k.cuerpo->cuerpo().buscar("Leo Paz")), "se sientan sin contar como integrantes");
    k.sala->configurar({{"modo", "solo"}});
    k.sala->apretar(1);
    esperar(1200);
    CHECK(k.alAire() == "1" && !k.hechas.empty() && k.hechas.back().first == "habla" && k.hechas.back().second["nombre"] == "Leo Paz", "habla: el nombre lo pone la agenda");
    k.sala->apretar(1);
    esperar(2800);
    CHECK(k.alAire().empty() && k.hechas.back().second["nombre"] == "", "cierra: se saca");
    CHECK(k.sala->asignar({{"unidad", 1}, {"nombre", "Marta Ríos"}}).empty() && k.asiento("Leo Paz").empty(), "otra persona en ese lugar");
    CHECK(k.sala->asignar({{"unidad", 3}, {"nombre", "Marta Ríos"}}).empty() && k.asiento("Marta Ríos")["unidad"] == 3 && k.est()["asientos"].size() == 2,
          "una persona, un micrófono");
    CHECK(k.sala->asignar({{"unidad", 2}}).empty() && k.cuerpo->cuerpo().buscar("Sol Vera").empty(), "sin micrófono, no queda en la mesa");
    // La pausa y el ejemplo mientras se transmite.
    const std::size_t n = k.hechas.size();
    k.salida.saliendo = true;
    k.sala->apretar(3);
    esperar(1200);
    CHECK(k.alAire().empty() && k.hechas.size() == n, "el de ejemplo no toca una transmisión");
    k.salida.saliendo = false;
    k.vista["privado"]["charlas"][1]["tipo"] = "pausa";
    k.sala->apretar(3), k.sala->apretar(3);
    esperar(1200);
    CHECK(k.alAire().empty(), "en la pausa tampoco");
    CHECK(k.est()["siempre"].is_null(), "el de ejemplo no queda como el de siempre");
}

void reunion() {
    Caso k("acuerdos");
    k.vista = {{"privado", {{"presentes", json::array({"Eva Sosa"})}}}};
    k.sala->conectar({{"como", "red"}, {"donde", "10.0.0.5"}});
    esperar(60);
    CHECK(k.est()["personas"].size() == 2, "los presentes y los invitados");
    k.sala->asignar({{"unidad", 5}, {"nombre", "Luz Invitada"}});
    k.dcn->boton(5);
    CHECK(k.hechas.size() == 1 && k.hechas[0].first == "presentes" && k.hechas[0].second["nombres"] == "Luz Invitada", "quien habló estuvo");
    k.sala->probar(true);
    k.dcn->boton(5), k.dcn->boton(5);
    CHECK(k.hechas.size() == 1, "probando, no");
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    reglas();
    concejo();
    mesa();
    reunion();
    std::printf(g_fallas ? "%d fallas\n" : "todo ok\n", g_fallas);
    return g_fallas ? 1 : 0;
}
