// ============================================================================
// src/app/oficio/Vuelta.hpp — deshacer UNA cosa, aunque después se haya hecho otra
//
// Cada paso del oficio es el documento de antes y el de después. Volver el último es poner el de antes;
// volver uno de más atrás (el precio equivocado, no el turno que se llamó recién) es sacar de lo de
// AHORA solo lo que ese paso cambió. Si algo posterior tocó lo mismo, no se puede sin adivinar: se dice.
//
// Con `deTodosModos`, lo posterior lo hizo la ventana sola: lo que tocó lo mismo se va con el paso (la cámara
// del momento que se sacó) y el resto queda (los votos que siguieron llegando).
//
// Las listas con «id» se comparan por id; las otras, por lo que tienen.
// ============================================================================
#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

namespace ba::app::oficio {

/// `actual` sin lo que cambió de `antes` a `despues`. Vacío si lo de después tocó lo mismo (nunca, con
/// `deTodosModos`).
std::optional<nlohmann::json> sinEsePaso(const nlohmann::json& actual, const nlohmann::json& antes,
                                         const nlohmann::json& despues, bool deTodosModos = false);

/// De qué habla un cambio: el nombre de lo primero que quedó distinto («Marina Funes», «Milanesa»), o "".
std::string deQueHabla(const nlohmann::json& antes, const nlohmann::json& despues);

} // namespace ba::app::oficio
