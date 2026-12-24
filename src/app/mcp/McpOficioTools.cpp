// ============================================================================
// src/app/mcp/McpOficioTools.cpp — la herramienta central de la versión, para el asistente
//
// Una sola herramienta, `oficio`, con las mismas acciones que usa la ventana (ui/OficioViewModel):
// el que atiende puede cargar un resultado con el mouse o pedirlo, y es lo mismo. Las acciones y
// sus campos los dice cada tipo (oficio/Oficio.hpp) y salen con `ver`.
//
// TIENE SU CATEGORÍA para poder darle a un celular solo esto: los precios, los turnos, el marcador.
// ============================================================================
#include "mcp/McpOficioTools.hpp"

#include "i18n/I18nTexto.hpp"
#include "mcp/InterfazMcp.hpp"
#include "mcp/McpCore.hpp"

namespace ba::app::mcp {

void registerOficioTools(McpCore& core, InterfazMcp& vm) {
    core.addCategory(
        "oficio", ba::i18n::traducir("mcp", "La herramienta de esta versión"),
        ba::i18n::traducir("mcp",
                           "El torneo, el cancionero, la agenda, la lista de precios… según la versión del "
                           "programa."));
    Tool t;
    t.name = "oficio";
    t.title = ba::i18n::traducir("mcp", "La herramienta de esta versión");
    t.category = "oficio";
    t.clase = Clase::Escritura;
    t.description = QT_TRANSLATE_NOOP(
        "mcp", "Ver y manejar los datos propios de esta version: el torneo y sus resultados, los cantos, la "
               "agenda de charlas, los temas y las tareas, los precios y los turnos, los nombres del acto.");
    t.details = QT_TRANSLATE_NOOP(
        "mcp", "Empeza con `{\"accion\": \"ver\"}`: devuelve `tipo`, `vista` (lo que hay, ya calculado) y "
               "`acciones` (cada una con lo que hace y los campos que lleva en `datos`).\n\n"
               "Las demas van `{\"accion\": \"<accion>\", \"datos\": {…}}` y devuelven la vista nueva. Son "
               "las mismas que "
               "usa la ventana: recalculan solas las tablas, las llaves y los totales, y escriben los "
               "graficos de la escena. "
               "No escribas esos graficos a mano: la proxima accion los pisa.\n\n"
               "`deshacer` vuelve a como estaba antes de la ultima accion. Lo de `vista.privado` no sale en "
               "la pagina del "
               "evento; el resto si.");
    t.inputSchema = {
        {"type", "object"},
        {"properties",
         {{"accion",
           {{"type", "string"},
            {"description", QT_TRANSLATE_NOOP("mcp", "`ver`, `deshacer` o una de las que devuelve `ver`")}}},
          {"datos",
           {{"type", "object"}, {"description", QT_TRANSLATE_NOOP("mcp", "los campos de esa accion")}}}}},
        {"required", json::array({"accion"})}};
    t.examples = {R"({"accion": "ver"})"};
    t.run = [&vm, &core](const json& a, Done done) {
        const std::string accion = a.value("accion", std::string());
        const bool ver = accion.empty() || accion == "ver";
        if (!ver)
            if (const std::string e = vm.oficioHacer(accion, a.value("datos", json::object()),
                                                       core.contextoEnCurso().origen.starts_with("control-web:"));
                !e.empty())
                return done(ToolResult::error(e));
        ToolResult res;
        res.data(vm.oficioVer(ver));
        done(res);
    };
    core.addTool(std::move(t));
}

} // namespace ba::app::mcp
