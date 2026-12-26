// ============================================================================
// src/app/mcp/McpModulosTools.cpp — qué secciones del programa se usan (modulos_*)
//
// Lo mismo que Configuración → Módulos (comun/ModulosViewModel). Nada cambia en el acto: se
// guarda y rige al próximo arranque, así que ninguna de las dos toca lo que está al aire.
// ============================================================================
#include "mcp/McpFamilia.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "comun/ModulosViewModel.hpp"

namespace ba::app::mcp {

namespace {
/// Lo que devuelven las dos: cómo queda.
json estado(ModulosViewModel& vm) {
    return {{"perfil", vm.perfil().toStdString()},
            {"modulos", qvToJson(vm.lista())},
            {"pendiente_de_reinicio", vm.pendiente()}};
}
} // namespace

void McpService::registerModulosTools() {
    auto* vm = static_cast<ModulosViewModel*>(vm_.modulos());
    {
        Tool t;
        t.name = "modulos_listar";
        t.title = ba::i18n::traducir("mcp", "Módulos del programa");
        t.category = "config";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Las secciones del programa que se pueden apagar en este equipo (youtube, asistente, "
            "asamblea, plugins…): cuáles están prendidas ahora (`ahora`), cuáles quedan para el próximo arranque "
            "(`prendido`), qué ahorra apagar cada una, de cuáles depende y el perfil. Mirala cuando una herramienta "
            "conteste que su módulo está apagado, o si el programa anda lento en un equipo chico.");
        t.run = [vm](const json&, Done done) {
            json j = estado(*vm);
            j["perfiles"] = qvToJson(vm->perfiles());
            done(ToolResult().data(j));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "modulos_poner";
        t.title = ba::i18n::traducir("mcp", "Prender o apagar módulos");
        t.category = "config";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Prende o apaga una sección del programa en este equipo (`id` y `prendido`), o pone un "
            "`perfil` entero. NO cambia nada ahora: queda guardado y rige cuando el programa vuelva a abrir. Al prender uno "
            "se prenden los que necesita, y al apagarlo, los que dependen de él (van en `arrastrados`). No borra nada de "
            "lo que ese módulo tenía guardado. Hacelo solo si el operador lo pidió.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"id", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "El módulo (ver modulos_listar).")}}},
                           {"prendido", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "true lo prende, false lo apaga (va con `id`).")}}},
                           {"perfil",
                            {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "En vez de `id`: el perfil entero (completa, conferencia, asamblea o switcher).")}}}}}};
        t.examples = {R"({"id": "totems", "prendido": false})", R"({"perfil": "conferencia"})"};
        t.run = [vm](const json& a, Done done) {
            const std::string id = a.value("id", std::string()), perfil = a.value("perfil", std::string());
            if (id.empty() == perfil.empty())
                return done(ToolResult::error(ba::i18n::traducir("mcp", "Pasá `id` con `prendido`, o `perfil`: una de las dos cosas.")));
            if (!id.empty() && !a.contains("prendido"))
                return done(ToolResult::error(ba::i18n::traducir("mcp", "Falta `prendido`: true lo prende, false lo apaga.")));
            const QString e = id.empty() ? vm->ponerPerfil(QString::fromStdString(perfil))
                                         : vm->poner(QString::fromStdString(id), a["prendido"].get<bool>());
            if (!e.isEmpty()) return done(ToolResult::error(e.toStdString()));
            json j = estado(*vm);
            j["arrastrados"] = json::array();
            for (const QString& n : vm->arrastrados()) j["arrastrados"].push_back(n.toStdString());
            done(ToolResult::ok(vm->pendiente() ? ba::i18n::traducir("mcp", "Guardado. Rige cuando el programa vuelva a abrir.")
                                            : ba::i18n::traducir("mcp", "Guardado. Es lo que ya está andando: no hace falta reiniciar."))
                     .data(j));
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
