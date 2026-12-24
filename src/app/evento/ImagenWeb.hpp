// ============================================================================
// src/app/evento/ImagenWeb.hpp — una imagen que se carga para la página del evento
//
// El logo de un auspiciante, la foto de un orador: la persona elige un archivo y queda en Web/,
// que se publica entera. Por eso no se copia tal cual: se abre y se vuelve a escribir. Así una
// foto del celular no lleva dónde se sacó, y un SVG (que puede traer código) queda dibujado
// como PNG. Un WebP, que este Qt no abre, se copia solo si no trae esos datos.
// ============================================================================
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace ba::evento {

constexpr std::uintmax_t kTopeImagenWeb = 15 * 1024 * 1024; ///< una foto de celular entra
constexpr int kLadoImagenWeb = 1200;                        ///< el lado mayor, ya en la página
constexpr int kLadoFotoPantalla = 1920;                     ///< el de una foto que llena una tele
constexpr std::uintmax_t kTopeImagenGuardada = 2 * 1024 * 1024; ///< lo que no llega así sale como JPG

struct ImagenWeb {
    std::string archivo; ///< el nombre en Web/
    std::string error;   ///< ya traducido
};

/// Deja `origen` (SVG, PNG, JPG o WebP) en `carpetaWeb` como `<nombre>-<huella>.<ext>` y saca la
/// que había con ese `nombre` (letras sin acento, números y guiones). La huella cambia con el
/// contenido: el navegador nunca muestra la anterior. `lado`: el mayor, hasta kLadoFotoPantalla. Puede tardar: va fuera de la interfaz.
ImagenWeb guardarImagenWeb(const std::filesystem::path& origen, const std::filesystem::path& carpetaWeb, const std::string& nombre,
                           int lado = kLadoImagenWeb);

} // namespace ba::evento
