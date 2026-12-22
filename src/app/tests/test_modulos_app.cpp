// ============================================================================
// src/app/tests/test_modulos_app.cpp — lo que un módulo apagado se lleva de la app
//
// El registro solo (dependencias, perfiles, archivo) lo prueba src/core/tests/test_modulos.
// Acá, que lo que declara EXISTE en la app y que apagado de verdad no está:
//   1. Cada página, tarjeta y nombre declarados son de los que la app conoce (un id mal
//      escrito no apagaría nada, y no lo notaría nadie).
//   2. Con el perfil «switcher»: el riel no tiene las páginas apagadas ni se piden por id.
//   3. El tablero no crea sus tarjetas, y la disposición guardada las conserva en su lugar.
//   4. El MCP no registra sus herramientas, y contesta qué módulo hay que prender.
// ============================================================================
#include "persist/ColaEscritura.hpp"
#include "McpPrueba.hpp"

#include "modulos/Modulos.hpp"
#include "pantallas/Tarjetas.hpp"
#include "ui/DashboardModel.hpp"
#include "ui/RielConfig.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>

using namespace ba::app::mcp::prueba;
using namespace ba::app;
namespace mod = ba::modulos;

namespace {
QJsonArray tarjetasDe(const QString& archivo) {
    ba::persist::cola().vaciar(); // la escribe otro hilo
    QFile f(archivo);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("cards").toArray();
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    const std::filesystem::path datos = dir.path().toStdString();
    CHECK(mod::guardar(datos / "modulos.json", mod::perfilPorId("switcher")->apagados), "escribir el archivo");
    CHECK(mod::iniciar(datos / "modulos.json").empty(), "el perfil se lee sin avisos");
    CHECK(!mod::prendido("asistente") && mod::prendido(""), "switcher: sin asistente, el núcleo sí");

    // 1) Lo declarado existe.
    const QStringList paginas = RielConfig::idsDeFabrica();
    const auto hayTarjeta = [](const std::string& id) {
        return std::any_of(std::begin(tarjetas::kTipos), std::end(tarjetas::kTipos),
                           [&](const tarjetas::Tipo& t) { return id == t.id; });
    };
    for (const mod::Modulo& m : mod::catalogo()) {
        for (const auto& p : m.paginas)
            CHECK(paginas.contains(QString::fromStdString(p)), (std::string(m.id) + " declara una página que no hay: " + p).c_str());
        for (const auto& t : m.tarjetas)
            CHECK(hayTarjeta(t), (std::string(m.id) + " declara una tarjeta que no hay: " + t).c_str());
    }

    // 2) El riel.
    RielConfig riel(datos / "riel.json");
    const QStringList hay = RielConfig::idsDePaginas();
    CHECK(hay.contains("dashboard") && hay.contains("configuracion"), "las del núcleo siguen");
    for (const mod::Modulo& m : mod::catalogo())
        for (const auto& p : m.paginas) {
            if (mod::prendido(m.id)) continue;
            const QString id = QString::fromStdString(p);
            CHECK(!hay.contains(id) && !riel.paginaPorId().contains(id), ("la página apagada está en el riel: " + p).c_str());
        }
    CHECK(hay.size() + riel.paginasApagadas().size() == paginas.size(), "cada página está o está apagada");

    // 3) El tablero.
    const QString ui = dir.filePath("ui.json");
    {
        const QJsonObject carr{{"kind", "carrusel"}, {"x", 0.1}, {"y", 0.2}, {"w", 0.3}, {"h", 0.4}, {"source", ""}};
        QJsonObject mixer = carr, aire = carr;
        mixer["kind"] = "mixer";
        aire["kind"] = "aire";
        QFile f(ui);
        CHECK(f.open(QIODevice::WriteOnly), "escribir ui.json");
        f.write(QJsonDocument(QJsonObject{{"cards", QJsonArray{mixer, carr, aire}}}).toJson());
    }
    DashboardModel m(std::filesystem::path(ui.toStdString()));
    CHECK(m.rowCount() == 2, "la tarjeta del módulo apagado no se crea");
    CHECK(!m.cardKinds().contains("carrusel") && m.cardKinds().contains("mixer"), "ni se ofrece");
    m.addCard("carrusel", {});
    CHECK(m.rowCount() == 2 && !m.alternarTarjeta("carrusel"), "ni se agrega a mano");
    m.addCard("health", {});
    const QJsonArray g = tarjetasDe(ui);
    CHECK(g.size() == 4 && g[1].toObject().value("kind") == "carrusel" && g[1].toObject().value("w").toDouble() == 0.3,
          "su lugar en la disposición guardada no se pierde");

    // 4) El MCP.
    McpCore core;
    const auto nueva = [&core](const char* nombre) {
        Tool t;
        t.name = nombre;
        t.category = "prueba";
        t.description = "de prueba";
        t.inputSchema = json{{"type", "object"}, {"properties", json::object()}};
        t.clase = Clase::Lectura;
        t.run = [](const json&, Done done) { done(ToolResult::ok("anda")); };
        core.addTool(std::move(t));
    };
    nueva("record_status");
    nueva("totem_listar");
    CHECK(core.findTool("record_status") != nullptr, "la del núcleo se registra");
    CHECK(core.findTool("totem_listar") == nullptr && core.moduloApagadoDe("totem_listar") == "totems", "la apagada, no");
    const json r = call(core, req(1, "tools/call", {{"name", "totem_listar"}, {"arguments", json::object()}}));
    const std::string texto = textOf(r.value("result", json::object()));
    if (ba::modulos::excluidos().count("totems") != 0)
        CHECK(r["result"]["structuredContent"].value("modulo_no_incluido", "") == "totems", "contesta que esta versión no lo trae");
    else
        CHECK(texto.find("modulos_poner") != std::string::npos && texto.find("totems") != std::string::npos,
              "contesta qué módulo hay que prender");

    std::printf(g_failures == 0 ? "OK modulos_app\n" : "%d fallos\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
