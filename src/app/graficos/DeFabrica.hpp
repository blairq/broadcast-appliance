// src/app/graficos/DeFabrica.hpp — los gráficos de fábrica que un proyecto copió y quedaron viejos.
//
// Un proyecto nuevo se lleva una copia de los gráficos de fábrica (Graficos/ del bundle, o el de su plantilla) y
// desde ahí usa la suya: una versión nueva del programa no la toca. Si la copia de fábrica tenía una falla, el
// proyecto la conserva. Cada gráfico de fábrica puede listar en `anteriores.txt` las huellas de sus grafico.qml
// viejos: una copia igual a una de ellas no la cambió nadie y se reemplaza por la de ahora. Una que alguien
// editó no está en la lista y queda como está. Sin Qt.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace ba::app::graficos {

/// La huella de un grafico.qml: FNV-1a de 64 bits en hexadecimal, sin los «\r» (un archivo con fin de línea de
/// Windows es el mismo).
std::string huella(const std::string& contenido);

/// Cambia por el de fábrica cada grafico.qml de `propia` que sea una copia sin tocar de una versión anterior
/// (su huella está en `fabrica/<gráfico>/anteriores.txt`). Devuelve los gráficos que actualizó. No falla: lo que
/// no se puede leer o escribir queda como estaba.
std::vector<std::string> actualizarDeFabrica(const std::filesystem::path& fabrica, const std::filesystem::path& propia);

} // namespace ba::app::graficos
