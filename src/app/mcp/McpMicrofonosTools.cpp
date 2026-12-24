// ============================================================================
// src/app/mcp/McpMicrofonosTools.cpp — los micrófonos de mesa, por MCP
//
// Lo mismo que la vista «Micrófonos» de OurCouncil, OurAssembly, OurSummit y OurMeet
// (asamblea/MicrofonosSala): conectar el equipo Bosch, de quién es cada micrófono, qué pasa cuando
// uno se abre, probarlo sin que cambie lo que sale y dar la palabra a mano. En palabras de quien
// organiza: los controles del equipo uno por uno son las dcn_* (mcp/McpDcnTools.cpp).
// ============================================================================

#include "asamblea/MicrofonosSala.hpp"
#include "i18n/I18nTexto.hpp"
#include "mcp/InterfazMcp.hpp"
#include "mcp/McpService.hpp"
#include "mcp/McpToolsCommon.hpp"

namespace ba::app::mcp {

namespace {
ToolResult como(const std::string& error, const json& datos) { return error.empty() ? ToolResult().data(datos) : ToolResult::error(error); }
} // namespace

void McpService::registerMicrofonosTools() {
    auto& mic = vm_.microfonos();
    core_.addCategory("microfonos", ba::i18n::traducir("mcp", "Micrófonos de mesa"),
                      ba::i18n::traducir("mcp", "Los micrófonos de la mesa (equipo Bosch): conectarlos, de quién es cada uno, su cámara, y qué pasa "
                      "cuando uno se abre."));
    const json unidad = {{"type", "integer"}, {"minimum", 1}, {"description", QT_TRANSLATE_NOOP("mcp", "El número del micrófono (microfonos_estado los da).")}};
    const json quien = {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "La persona, como está cargada en el programa (`personas` de microfonos_estado).")}};
    const json banca = {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "En un concejo, la banca, que ya tiene a su persona.")}};
    {
        Tool t;
        t.name = "microfonos_estado";
        t.title = ba::i18n::traducir("mcp", "Cómo están los micrófonos de mesa");
        t.category = "microfonos";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Si el equipo está conectado (`equipo`, con el motivo si no), de quién es cada micrófono y con qué cámara "
                        "(`asientos`), los que no son de nadie (`sueltos`), a quién falta darle uno (`personas` sin `banca`), cuáles "
                        "están abiertos, qué pasa al abrirse (`hace`) y por qué ahora no cambian nada (`freno`).");
        t.run = [&mic](const json&, Done done) { done(ToolResult().data(mic.alDia())); };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "microfonos_conectar";
        t.title = ba::i18n::traducir("mcp", "Conectar los micrófonos de mesa");
        t.category = "microfonos";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "`como`: red (`donde`: la dirección del equipo), cable (`donde`: el puerto), siempre (el último que se usó en "
                        "esta computadora), ejemplo (uno de mentira, para practicar sin el equipo) o soltar (deja de usarlo: la sala sigue "
                        "sola). Tarda unos segundos: cómo quedó lo dice microfonos_estado. El programa empieza solo escuchando; `manejar: "
                        "true`, con el equipo ya conectado y si la persona lo pide, lo deja además abrir y cerrar micrófonos.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"como", {{"type", "string"}, {"enum", {"red", "cable", "siempre", "ejemplo", "soltar"}}}},
                           {"donde", {{"type", "string"}}},
                           {"manejar", {{"type", "boolean"}}}}}};
        t.run = [&mic](const json& a, Done done) {
            const std::string c = a.value("como", std::string());
            if (c.empty() && a.contains("manejar")) return done(como(mic.manejar(a.value("manejar", false)), {{"hecho", true}}));
            done(como(c == "soltar" ? mic.desconectar() : mic.conectar(a), {{"en_curso", c != "soltar"}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "microfonos_asignar";
        t.title = ba::i18n::traducir("mcp", "De quién es cada micrófono");
        t.category = "microfonos";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Con `unidad` y la persona (`nombre`, o `banca` en un concejo), ese micrófono queda suyo; con `unidad` sola, de "
                        "nadie. Sin `unidad`, espera al próximo botón que se apriete en la sala y ese es el suyo. `camara` (y `posicion`) dice "
                        "qué cámara mostrar cuando hable.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"unidad", unidad}, {"nombre", quien}, {"banca", banca}, {"cargo", {{"type", "string"}}}, {"camara", {{"type", "string"}}}, {"posicion", {{"type", "string"}}}}}};
        t.run = [&mic](const json& a, Done done) {
            std::string e;
            // Solo la cámara de quien ya tiene su micrófono.
            const bool soloCamara = a.contains("camara") && !a.contains("unidad");
            if (!soloCamara) e = a.contains("unidad") ? mic.asignar(a) : mic.esperar(a);
            if (e.empty() && a.contains("camara")) {
                const std::string lugar = mic.lugarDe(a);
                e = lugar.empty() ? ba::i18n::traducir("mcp", "Esa persona todavía no tiene micrófono: asignáselo primero con `unidad`.")
                                  : mic.camara(lugar, a.value("camara", std::string()), a.value("posicion", std::string()));
            }
            done(como(e, {{"esperando_boton", !soloCamara && !a.contains("unidad")}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "microfonos_seguir";
        t.title = ba::i18n::traducir("mcp", "Qué pasa cuando se abre un micrófono");
        t.category = "microfonos";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "hace que un micrófono que se abre en la sala cambie la cámara y el nombre que se ven");
        t.description = QT_TRANSLATE_NOOP("mcp", "`modo`: mano (nada cambia solo), avisa (propone a quien abrió su micrófono y una persona acepta) o solo (le da la "
                        "palabra). `rotulo` y `camara` dicen si además pone el nombre en pantalla y elige la cámara. En una sesión reservada, con una "
                        "placa o en una pausa no cambia nada, con cualquier modo.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"modo", {{"type", "string"}, {"enum", {"mano", "avisa", "solo"}}}}, {"rotulo", {{"type", "boolean"}}}, {"camara", {{"type", "boolean"}}}}}};
        t.run = [&mic](const json& a, Done done) { done(como(mic.configurar(a), {{"hecho", true}})); };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "microfonos_probar";
        t.title = ba::i18n::traducir("mcp", "Probar los micrófonos de mesa");
        t.category = "microfonos";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "`activo: true` empieza la prueba: cada micrófono que se abre queda como probado y se dice qué haría (`ultimo` de "
                        "microfonos_estado), sin cambiar nada de lo que sale. `activo: false` la termina. Con el equipo de ejemplo, `unidad` "
                        "aprieta el botón de ese micrófono.");
        t.inputSchema = {{"type", "object"}, {"properties", {{"activo", {{"type", "boolean"}}}, {"unidad", unidad}}}};
        t.run = [&mic](const json& a, Done done) {
            std::string e;
            if (a.contains("activo")) e = mic.probar(a.value("activo", false));
            if (e.empty() && a.contains("unidad")) e = mic.apretar(a.value("unidad", 0));
            done(como(e, {{"hecho", true}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "microfonos_palabra";
        t.title = ba::i18n::traducir("mcp", "Darle la palabra a un micrófono de la mesa");
        t.category = "microfonos";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "cambia quién tiene la palabra: su nombre y su cámara salen en pantalla");
        t.description = QT_TRANSLATE_NOOP("mcp", "Le da la palabra a mano a quien tiene ese micrófono (`unidad`, `nombre` o `banca`): su nombre y su cámara, según "
                        "microfonos_seguir. No abre ni cierra micrófonos. `descartar: true` no acepta al que estaba propuesto.");
        t.inputSchema = {{"type", "object"}, {"properties", {{"unidad", unidad}, {"nombre", quien}, {"banca", banca}, {"descartar", {{"type", "boolean"}}}}}};
        t.run = [&mic](const json& a, Done done) {
            if (a.value("descartar", false)) {
                mic.descartar();
                return done(ToolResult().data({{"hecho", true}}));
            }
            const std::string lugar = mic.lugarDe(a);
            if (lugar.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "Nadie tiene ese micrófono. microfonos_estado dice de quién es cada uno.")));
            done(como(mic.darPalabra(lugar), {{"hecho", true}}));
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
