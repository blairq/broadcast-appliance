// test_seguir_microfono.cpp — un micrófono de banca que se abre propone su banca.
#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>

#include "control/BusEventos.hpp"
#include "asamblea/Bancas.hpp"
#include "asamblea/Cuerpo.hpp"
#include "asamblea/SeguirMicrofono.hpp"
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

using namespace ba::app;
using json = nlohmann::json;

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                                   \
    do {                                                              \
        if (!(c)) {                                                   \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__);       \
            ++g_fallas;                                               \
        } else {                                                      \
            std::printf("ok: %s\n", m);                               \
        }                                                             \
    } while (0)
void esperar(int ms) {
    QEventLoop l;
    QTimer::singleShot(ms, &l, &QEventLoop::quit);
    l.exec();
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    const std::filesystem::path d = dir.path().toStdString();
    control::BusEventos bus;
    asamblea::Cuerpo cuerpo(d / "cuerpo.json");
    std::string err;
    cuerpo.guardar({{"nombre", "Ana Pérez"}, {"banca", "3"}, {"microfono", {{"fuente", "Mic 3"}}}}, &err);
    cuerpo.guardar({{"nombre", "Juan Gómez"}, {"banca", "7"}, {"microfono", {{"fuente", "Mic 7"}}}}, &err);
    std::vector<std::pair<std::string, bool>> mics;
    asamblea::Bancas::Ganchos g;
    g.microfono = [&](const std::string& f, bool abierto) { mics.emplace_back(f, abierto); };
    asamblea::Bancas bancas(cuerpo, g);
    asamblea::SeguirMicrofono seg(d, bus, cuerpo, bancas);

    bus.publicar("audio/nivel/Mic 3", {{"pico_db", -12.0}, {"mudo", false}});
    esperar(1200);
    CHECK(seg.estado()["propuesta"].is_null(), "apagado no propone nada");
    CHECK(!bus.hayInteresEn("audio/nivel/#"), "apagado no pide los niveles al bus");

    seg.configurar({{"activo", true}, {"sostener_ms", 300}, {"soltar_ms", 400}});
    CHECK(bus.hayInteres("audio/nivel/Mic 3"), "prendido (por niveles), los pide");
    esperar(200);
    CHECK(seg.estado()["propuesta"].is_null(), "todavía no pasó el tiempo de sostener");
    esperar(400);
    const json p = seg.estado()["propuesta"];
    CHECK(p.is_object() && p.value("banca", std::string()) == "3", "propone la banca del micrófono abierto");
    CHECK(bus.ultimo("oradores/propuesta")["valor"].value("nombre", std::string()) == "Ana Pérez", "y lo publica en el bus");

    bus.publicar("audio/nivel/Mic 7", {{"pico_db", -50.0}, {"mudo", false}});
    CHECK(seg.aceptar().empty(), "aceptar");
    CHECK(bancas.oradorParaZocalo().value("banca", std::string()) == "3", "la banca 3 quedó al aire");
    esperar(300);
    CHECK(seg.estado()["propuesta"].is_null(), "no se vuelve a proponer la que ya está al aire");

    // Se cierra el 3 y se abre el 7.
    bus.publicar("audio/nivel/Mic 3", {{"pico_db", -60.0}, {"mudo", false}});
    bus.publicar("audio/nivel/Mic 7", {{"pico_db", -8.0}, {"mudo", false}});
    esperar(700);
    CHECK(seg.estado()["propuesta"].value("banca", std::string()) == "7", "el que pide la palabra después");
    seg.descartar();
    esperar(300);
    CHECK(seg.estado()["propuesta"].is_null(), "descartada no vuelve mientras siga abierto");

    // Mudo no cuenta.
    seg.configurar({{"modo", "automatico"}});
    bus.publicar("audio/nivel/Mic 7", {{"pico_db", -60.0}, {"mudo", false}});
    esperar(600);
    bus.publicar("audio/nivel/Mic 7", {{"pico_db", -8.0}, {"mudo", true}});
    esperar(600);
    CHECK(bancas.oradorParaZocalo().value("banca", std::string()) == "3", "un micrófono muteado no cuenta");
    bus.publicar("audio/nivel/Mic 7", {{"pico_db", -9.0}, {"mudo", false}});
    esperar(700);
    CHECK(bancas.oradorParaZocalo().value("banca", std::string()) == "7", "automático: la arma sola");

    // El sistema de conferencia del recinto como fuente.
    bancas.terminar();
    seg.configurar({{"modo", "proponer"}, {"fuente", "conferencia"}});
    bus.publicar("plugin/conferencia-recinto/conferencia/microfono", {{"banca", "3"}, {"abierto", true}}, true);
    esperar(300);
    CHECK(seg.estado()["propuesta"].value("banca", std::string()) == "3" &&
              seg.estado()["propuesta"].value("nombre", std::string()) == "Ana Pérez",
          "conferencia: propone la banca que abrió su micrófono");
    bus.publicar("plugin/conferencia-recinto/conferencia/microfono", {{"banca", "3"}, {"abierto", false}}, true);
    esperar(300);
    CHECK(seg.estado()["propuesta"].is_null(), "conferencia: al cerrar se va la propuesta");
    CHECK(!seg.configurar({{"fuente", "otra"}}).empty(), "fuente inválida");

    // ENFOCAR: banca, persona o posición, con la toma de la banca.
    {
        asamblea::Cuerpo cu(d / "cuerpo2.json");
        cu.guardar({{"nombre", "Pepito López"}, {"banca", "10"}}, &err);
        cu.guardar({{"nombre", "Ana López Ruiz"}, {"banca", "11"}}, &err);
        cu.guardar({{"nombre", "Julián Ferreyra"}, {"banca", "12"}}, &err);
        cu.setToma("10", "Sala", "Banca 10");
        cu.setToma("12", "Sala", "Banca 12");
        cu.setToma("20", "Sala", "Banca 20"); // vacía
        std::vector<std::pair<std::string, std::string>> movidas;
        asamblea::Bancas::Ganchos gg;
        gg.irAPosicion = [&](const std::string& c, const std::string& p) { movidas.emplace_back(c, p); return std::string(); };
        gg.camaraAlAire = [](const std::string&) { return false; };
        gg.posicionesConNombre = [](const std::string& n) {
            std::vector<std::pair<std::string, std::string>> v;
            if (n == "presidencia") v.emplace_back("Sala", "Presidencia");
            return v;
        };
        asamblea::Bancas b(cu, gg);
        CHECK(b.resolver("banca 10").value("posicion", std::string()) == "Banca 10", "enfocar: «banca 10»");
        CHECK(b.resolver("a la banca 20").value("tipo", std::string()) == "banca", "enfocar: una banca vacía con toma");
        CHECK(b.resolver("Pepito López").value("banca", std::string()) == "10", "enfocar: por el nombre");
        CHECK(b.resolver("julian").value("banca", std::string()) == "12", "enfocar: una palabra del nombre, sin tildes");
        CHECK(b.resolver("lopez").contains("candidatos"), "enfocar: «López» es de dos: pregunta cuál");
        CHECK(b.resolver("Ana López").value("error", std::string()).find("banca 11") != std::string::npos,
              "enfocar: la banca 11 sin toma lo dice");
        CHECK(b.resolver("Presidencia").value("tipo", std::string()) == "posicion", "enfocar: el nombre de una posición");
        CHECK(errorDe([&] { b.enfocar("consejero Ferreyra"); }).isEmpty() && !movidas.empty() && movidas.back().second == "Banca 12",
              "enfocar: mueve a la toma de la banca");
        // Con la fuente de banca recortando (digital), dar la palabra no mueve la cámara.
        gg.laEncuadraLaFuente = [](const std::string&, const std::string&) { return true; };
        asamblea::Bancas b2(cu, gg);
        movidas.clear();
        CHECK(errorDe([&] { b2.alAire("10"); }).isEmpty() && movidas.empty(), "con la fuente de banca, dar la palabra no mueve la cámara");
        CHECK(b2.prepararToma("12").isEmpty() && movidas.empty(), "ni prepararla para el debate");

        // Una audiencia pública: habla quien se inscribió, que no tiene banca.
        {
            asamblea::Bancas::Ganchos gp;
            gp.archivo = std::filesystem::temp_directory_path() / "ba-prueba-palabra.json";
            std::filesystem::remove(gp.archivo);
            asamblea::Bancas p(cu, gp);
            CHECK(p.agregarPersona("  Rosa   Medina ", "Club Vecinal") && !p.agregarPersona(" "), "se anota a alguien sin banca; sin nombre, no");
            p.agregarPersona("rosa medina");
            p.agregarPersona("Pepito López");
            CHECK(p.estadoJson()["cola"].size() == 2 && p.estadoJson()["cola"][1].value("banca", std::string()) == "10",
                  "no se repite, y quien tiene banca va con la suya");
            p.setAsignado(300);
            p.siguiente();
            CHECK(p.oradorParaZocalo().value("nombre", std::string()) == "Rosa Medina" && p.oradorParaZocalo().value("cargo", std::string()) == "Club Vecinal" &&
                      p.reloj().value("texto").toString() == "5:00",
                  "le toca: su rótulo y su reloj");
            p.terminar();
            CHECK(p.oradorParaZocalo().empty() && p.estadoJson()["cola"].size() == 1, "termina y sigue la fila");
            CHECK(asamblea::Bancas(cu, gp).estadoJson().value("asignado_s", 0) == 300, "el tiempo de cada turno queda guardado");
            std::filesystem::remove(gp.archivo);
        }
        // El reloj del que habla lo lleva el modelo (la tarjeta Oradores se enlaza a `reloj`).
        int avisos = 0;
        QObject::connect(&b2, &asamblea::Bancas::relojCambio, [&]() { ++avisos; });
        CHECK(b2.reloj().value("texto").toString() == "3:00" && b2.reloj().value("estado").toString() == "ok",
              "reloj: con alguien al aire, su tiempo (3:00, ok)");
        b2.sumarTiempo(60);
        CHECK(avisos == 1 && b2.reloj().value("texto").toString() == "4:00", "reloj: sumar tiempo avisa y se ve");
        b2.terminar();
        CHECK(avisos == 2 && b2.reloj().isEmpty(), "reloj: sin nadie al aire, vacío");
    }
    std::printf(g_fallas ? "\n%d fallas\n" : "\ntodo ok\n", g_fallas);
    return g_fallas ? 1 : 0;
}
