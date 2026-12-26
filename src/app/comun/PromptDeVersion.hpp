// ============================================================================
// src/app/comun/PromptDeVersion.hpp — el agregado de esta versión al prompt del asistente
//
// Los archivos de versiones/<id>/asistente/ van adentro del programa (cmake/version/asistente.cmake).
// La completa no tiene: ahí el asistente usa solo el prompt general.
// ============================================================================
#pragma once

#include <string>

namespace ba::app {

/// Lo que va al final del prompt del asistente, en el idioma del operador (si el oficio no está en
/// ese idioma, en el de sus respaldos, y al final en inglés o en español). Vacío: no hay nada propio.
std::string promptDeVersion();

} // namespace ba::app
