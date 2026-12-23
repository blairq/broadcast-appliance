// ============================================================================
// src/core/programa/PromptPropio.hpp — lo que el asistente sabe del oficio de esta versión
//
// El prompt general (assets/idiomas/<idioma>/prompts/asistente.md) es el mismo para todas las
// versiones. Cada una le suma, al final, quién es el asistente en ese oficio y su flujo de
// trabajo: versiones/<id>/asistente/<idioma>/prompt.md y workflow.json. Acá se arma ese
// agregado, sin Qt; los archivos los lee comun/PromptDeVersion.hpp.
// ============================================================================
#pragma once

#include <string>
#include <vector>

namespace ba::programa {

/// El flujo de un workflow.json, en Markdown: los roles y los pasos de cada etapa. Vacío si no
/// es un flujo.
std::string flujoEnTexto(const std::string& workflowJson);

/// El agregado entero. `marco` es prompts/sistema.md: %1 el nombre, %2 el prompt del oficio, %3 el
/// flujo, %4 lo que la versión no trae. Vacío si falta el marco, el prompt o el flujo.
std::string promptPropio(const std::string& marco, const std::string& nombre, const std::string& prompt,
                         const std::string& workflowJson, const std::vector<std::string>& noTrae);

} // namespace ba::programa
