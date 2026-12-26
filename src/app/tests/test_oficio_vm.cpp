// test_oficio_vm.cpp — Studio.oficio sin motor ni sala: guarda, vuelve a abrir, deshace, publica y separa lo
// del equipo
#include "OficioPrueba.hpp"

#include "persist/ColaEscritura.hpp"
#include "ui/OficioViewModel.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>

#include <fstream>

using ba::app::OficioViewModel;

namespace {
OficioViewModel::Partes partes(const QTemporaryDir& raiz, const std::string& evento,
                               const std::string& tipo) {
    const std::filesystem::path r = raiz.path().toStdWString();
    OficioViewModel::Partes p;
    p.datos = r / evento, p.equipo = r / "equipo", p.tipo = tipo;
    p.momento = []() {
        Momento m;
        m.ahoraMs = 1'000'000'000'000LL, m.dia = "2026-10-24", m.hora = "15:00", m.diaSemana = 6;
        return m;
    };
    return p;
}
void guardado() { ba::persist::cola().vaciar(); }

void delEvento() {
    QTemporaryDir raiz;
    {
        OficioViewModel o(partes(raiz, "a", "torneo"));
        int publicado = 0;
        QObject::connect(&o, &OficioViewModel::cambioPublico, [&publicado]() { ++publicado; });
        CHECK(o.paraLaWeb().is_null() && o.disponibles().size() == 1, "vacío no se publica");
        CHECK(!o.hacer(QStringLiteral("inventada")).isEmpty() && publicado == 0, "un error no publica");
        CHECK(o.hacer(QStringLiteral("armar"), {{"nombre", "Copa"}, {"equipos", QStringList{"Uno", "Dos"}}})
                  .isEmpty(),
              "se arma desde la ventana");
        CHECK(publicado == 1 && o.vista().value("equipos").toList().size() == 2, "y se publica");
        CHECK(o.paraLaWeb()["tipo"] == "torneo" && !o.paraLaWeb()["datos"].contains("privado"),
              "sin lo privado");
        CHECK(o.puedeDeshacer() && o.deshacer().isEmpty() && o.paraLaWeb().is_null(), "deshacer");
        o.hacer(QStringLiteral("armar"), {{"nombre", "Copa"}, {"equipos", QStringList{"Uno", "Dos"}}});
        guardado();
    }
    OficioViewModel otra(partes(raiz, "a", "torneo"));
    CHECK(otra.vistaJson()["nombre"] == "Copa" && otra.puedeDeshacer(), "al volver a abrir está, y se puede deshacer");
    CHECK(otra.datosPerdidos().isEmpty(), "con sus datos, no avisa");
}

void datosPerdidos() {
    QTemporaryDir raiz;
    CHECK(OficioViewModel(partes(raiz, "nuevo", "torneo")).datosPerdidos().isEmpty(), "un proyecto nuevo no avisa");
    {
        OficioViewModel o(partes(raiz, "a", "torneo"));
        o.hacer(QStringLiteral("armar"), {{"nombre", "Copa"}, {"equipos", QStringList{"Uno", "Dos"}}});
        guardado();
    }
    const std::filesystem::path oficio = std::filesystem::path(raiz.path().toStdWString()) / "a" / "Config" / "oficio.json";
    std::filesystem::remove(oficio);
    OficioViewModel sin(partes(raiz, "a", "torneo"));
    CHECK(!sin.datosPerdidos().isEmpty() && sin.hayCopia() && sin.vistaJson()["nombre"] != "Copa",
          "uno ya usado sin su archivo avisa, y hay copia");
    CHECK(sin.recuperarDatos() && sin.vistaJson()["nombre"] == "Copa" && sin.datosPerdidos().isEmpty(), "y vuelve de la copia");
    guardado();
    std::ofstream(oficio) << "{roto";
    OficioViewModel roto(partes(raiz, "a", "torneo"));
    CHECK(!roto.datosPerdidos().isEmpty(), "roto, también avisa");
}

void delEquipo() {
    QTemporaryDir raiz;
    {
        OficioViewModel o(partes(raiz, "domingo", "cancionero"));
        CHECK(o.aplicar("ponerCanto", {{"titulo", "Canto"}, {"letra", "uno\n\ndos"}}).empty() &&
                  o.aplicar("agregar", {{"canto", o.datos()["biblioteca"].back()["id"]}}).empty(),
              "un canto");
        guardado();
    }
    OficioViewModel o(partes(raiz, "otro", "cancionero"));
    CHECK(o.datos()["biblioteca"].size() == 1, "los cantos valen para todos los eventos");
    CHECK(o.vistaJson()["orden"].empty(), "el orden de hoy, no");
}

void externo() {
    QTemporaryDir raiz;
    OficioViewModel o(partes(raiz, "a", "expedientes"));
    o.ponerExterno("expedientes", []() { return json{{"expedientes", json::array({"x"})}}; });
    CHECK(o.paraLaWeb()["datos"]["expedientes"].size() == 1 && !o.aplicar("cargar", {}).empty(),
          "un tipo de otro módulo: se lee y no se cambia acá");
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    delEvento();
    datosPerdidos();
    delEquipo();
    externo();
    return fin();
}
