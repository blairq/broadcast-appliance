// ============================================================================
// src/app/oficio/ProgramaChat.hpp — el chat juega: votaciones y sorteos del programa
//
// Votar es escribir el número (o la opción) en el chat de cualquier plataforma; anotarse en un
// sorteo, escribir una palabra. Cada persona cuenta una vez por plataforma: si vota de nuevo,
// vale lo último. Hay una sola cosa por vez, votación o sorteo, en `d["juego"]`.
//
// Los mensajes los pasa el programa (StudioViewModel) con la acción `contar`, solo los nuevos.
// Lo que se ve es lo mismo en la escena (el gráfico «votacion»), la página y la ventana.
// ============================================================================
#pragma once

#include "oficio/Oficio.hpp"

#include <optional>

namespace ba::app::oficio::chat {

/// nullopt si la acción no es de acá; si no, "" o el error.
std::optional<std::string> aplicar(json& d, const std::string& accion, const json& a, const Momento& m);
/// Lo que se muestra, o null si no hay nada: {tipo, estado, titulo, total, hastaMs, opciones, palabra, ganador}.
json vista(const json& d, const Momento& m);
/// Los valores del gráfico «votacion» (o que se esconda), con los colores de `d["colores"]`.
json rotulo(const json& vista, const json& colores);
/// Hay algo abierto que cuenta mensajes.
bool escucha(const json& d);
json acciones();

} // namespace ba::app::oficio::chat
