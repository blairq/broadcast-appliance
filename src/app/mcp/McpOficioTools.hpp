// ============================================================================
// src/app/mcp/McpOficioTools.hpp — ver McpOficioTools.cpp
// ============================================================================
#pragma once

namespace ba::app {
class InterfazMcp;
} // namespace ba::app

namespace ba::app::mcp {
class McpCore;

/// La herramienta central de la versión: el torneo, el cancionero, la agenda…
void registerOficioTools(McpCore& core, InterfazMcp& vm);

} // namespace ba::app::mcp
