// ============================================================================
// src/app/emision/Tramos.hpp — los archivos en que queda partida una grabación
//
// Se graba de a tramos (record.tramoMin): <nombre>-00000.mkv, <nombre>-00001.mkv… Si se corta y vuelve,
// la parte nueva empieza de cero con otro nombre: <nombre>-parte2-00000.mkv. Quien anota «esto pasó en el
// segundo tal del video» lo cuenta desde que empezó su parte y nombra el primer tramo: con eso, y lo que
// dura cada uno, se encuentra después dónde quedó (oficio/Cortador, ba_plugin.herramientas.tramos).
// ============================================================================
#pragma once

#include <algorithm>
#include <string>

namespace ba::app::tramos {

/// Cuántas letras ocupa el final «-00012.mkv» de `ruta`, y dónde empieza su número; 0 si no es un tramo.
inline std::size_t finalDe(const std::string& ruta) {
    const std::size_t punto = ruta.find_last_of('.');
    if (punto == std::string::npos || punto < 6 || ruta[punto - 6] != '-') return 0;
    if (!std::all_of(ruta.begin() + static_cast<std::ptrdiff_t>(punto) - 5, ruta.begin() + static_cast<std::ptrdiff_t>(punto),
                     [](char c) { return c >= '0' && c <= '9'; }))
        return 0;
    return ruta.size() - punto + 6;
}

/// Lo que tienen en común los tramos de una misma parte («/videos/ba-1791388471»); la ruta sin
/// cambios si no es un tramo.
inline std::string base(const std::string& ruta) { return ruta.substr(0, ruta.size() - finalDe(ruta)); }

/// El primer tramo de la parte de `ruta`.
inline std::string primero(const std::string& ruta) {
    return finalDe(ruta) == 0 ? ruta : base(ruta) + "-00000" + ruta.substr(ruta.find_last_of('.'));
}

/// Qué número de tramo es (0 el primero; -1 si no es un tramo).
inline int numero(const std::string& ruta) {
    const std::size_t f = finalDe(ruta);
    return f == 0 ? -1 : std::stoi(ruta.substr(ruta.size() - f + 1, 5));
}

} // namespace ba::app::tramos
