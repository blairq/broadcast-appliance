// ============================================================================
// src/core/votos/Votos.hpp — con qué mayoría se aprueba, y la huella de una votación
//
// Lo usan la urna (gateway/Votacion) y la asamblea (app/oficio/Acreditacion): la urna cuenta, y en una
// secreta dice qué mayorías se alcanzaron sin decir con cuánto; la asamblea saca de ahí el resultado.
// Una sola cuenta, para que las dos no puedan decir cosas distintas.
// ============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

#include "crypto/Sha256.hpp"

namespace ba::votos {

inline constexpr std::array<const char*, 9> kMayorias{
    "simple",           "absoluta",            "absoluta_miembros",     "dos_tercios_presentes", "dos_tercios_miembros",
    "tres_cuartos_presentes", "tres_cuartos_miembros", "unanimidad_presentes", "unanimidad_miembros"};

/// Votos o coeficientes (en millonésimos): da igual, mientras los cuatro sean de lo mismo.
struct Cuenta {
    std::int64_t si = 0, no = 0, presentes = 0, miembros = 0;
};

inline bool alcanza(const std::string& mayoria, const Cuenta& v) {
    if (v.si <= 0) return false;
    if (mayoria == "absoluta") return v.si * 2 > v.presentes;
    if (mayoria == "absoluta_miembros") return v.si * 2 > v.miembros;
    if (mayoria == "dos_tercios_presentes") return v.si * 3 >= v.presentes * 2;
    if (mayoria == "dos_tercios_miembros") return v.si * 3 >= v.miembros * 2;
    if (mayoria == "tres_cuartos_presentes") return v.si * 4 >= v.presentes * 3;
    if (mayoria == "tres_cuartos_miembros") return v.si * 4 >= v.miembros * 3;
    if (mayoria == "unanimidad_presentes") return v.si >= v.presentes;
    if (mayoria == "unanimidad_miembros") return v.si >= v.miembros;
    return v.si > v.no;
}

/// Lo que se firma: el registro sin su huella, con las claves en orden y sin espacios.
inline std::string textoFirmado(nlohmann::json registro) {
    registro.erase("huella");
    return registro.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}
inline std::string huella(const nlohmann::json& registro) {
    const std::string t = textoFirmado(registro);
    return ba::crypto::sha256Hex(t.data(), t.size());
}

} // namespace ba::votos
