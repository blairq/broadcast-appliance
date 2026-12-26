// SPDX-License-Identifier: GPL-2.0-or-later
//
// Tablero: lo que sale en la escena durante la sesión, armado con lo que ya se cargó.
// Devuelve los rótulos de OficioViewModel: {grafico, valores} o {ocultar}. Los reciben las
// escenas que tienen esos gráficos (assets/graficos/tablero-votacion y punto-orden-del-dia).
#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace ba::app::asamblea {

/// `sesion`: Sesion::estado. `oficiales`: Quorum::oficiales, todas (si la última que vale para el público se
/// anuló, no se muestra ninguna: la de antes parecería la de ahora). `punto`: OrdenDelDia::actual.
/// `tema`: el elegido en la ventana, y `colores`, los suyos ({fondo, tinta, tenue, linea, acento}).
/// `lugares`: dónde se sienta cada banca (Cuerpo::lugares), para dibujar la sala como es.
/// Con la sesión reservada, todo se oculta.
nlohmann::json rotulosDeSesion(const nlohmann::json& sesion, const nlohmann::json& oficiales, const nlohmann::json& punto,
                               const std::string& tema, const nlohmann::json& lugares = nlohmann::json::object(),
                               const std::string& colores = {});

} // namespace ba::app::asamblea
