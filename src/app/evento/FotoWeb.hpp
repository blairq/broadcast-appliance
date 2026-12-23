// ============================================================================
// src/app/evento/FotoWeb.hpp — una foto de un teléfono o una cámara, para la página
// ============================================================================
#pragma once

#include "evento/TemaEvento.hpp"

#include <filesystem>

namespace ba::evento {

/// El lado mayor de una foto en la página (alcanza para una tele Full HD).
constexpr int kLadoFotoWeb = 1920;

/// Deja en Web/ una copia de la foto (JPG o PNG) derecha, de hasta kLadoFotoWeb y menos de kTopeLogo:
/// siempre un JPG nuevo, sin los datos de la cámara (dónde y cuándo se sacó). Un WebP va tal cual, con las
/// reglas de copiarImagenWeb: el programa no trae con qué abrirlo. El archivo queda «foto-<huella>.jpg».
RecursoCopiado copiarFotoWeb(const std::filesystem::path& carpetaEvento, const std::filesystem::path& origen);

} // namespace ba::evento
