// SPDX-License-Identifier: GPL-2.0-or-later
//
// Tablero: lo que sale en la escena durante la sesión, armado con lo que ya se cargó.
// Devuelve los rótulos de OficioViewModel: {grafico, valores} o {ocultar}. Los reciben las
// escenas que tienen esos gráficos (assets/graficos/tablero-votacion y punto-orden-del-dia).
#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace ba::app::asamblea {

/// `sesion`: Sesion::estado. `oficiales`: Quorum::publicos. `punto`: OrdenDelDia::actual.
/// `tema`: el elegido en la ventana. Con la sesión reservada, todo se oculta.
nlohmann::json rotulosDeSesion(const nlohmann::json& sesion, const nlohmann::json& oficiales, const nlohmann::json& punto,
                               const std::string& tema);

} // namespace ba::app::asamblea
