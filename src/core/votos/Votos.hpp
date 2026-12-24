// ============================================================================
// src/core/votos/Votos.hpp — con qué mayoría se aprueba, y la huella de una votación
//
// Lo usan la urna (gateway/Votacion) y la asamblea (app/oficio/Acreditacion): la urna cuenta, y en una
// secreta dice solo qué se decidió; en las demás lo saca la asamblea de las cuentas. Una sola regla, para
// que las dos no puedan decir cosas distintas.
// ============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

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

/// Una forma de contar (por cabeza, por coeficiente): cuánto tuvo cada opción, y sobre cuánto.
struct Medida {
    std::vector<std::int64_t> cuanto;
    std::int64_t presentes = 0, miembros = 0;
};

/// Una propuesta (a favor, en contra, abstención): aprobada si gana en todas las medidas.
inline std::string decidir(const std::string& mayoria, const std::vector<Medida>& medidas) {
    bool si = !medidas.empty(), empate = false;
    for (const Medida& m : medidas) {
        const auto x = [&m](std::size_t i) { return i < m.cuanto.size() ? m.cuanto[i] : std::int64_t{0}; };
        si = si && alcanza(mayoria, {x(0), x(1), m.presentes, m.miembros});
        empate = empate || (mayoria == "simple" && x(0) == x(1) && x(0) > 0);
    }
    return si ? "aprobado" : empate ? "empate" : "rechazado";
}

/// Una elección: la opción más votada, o las que empataron. El voto en `blanco` no gana.
inline std::vector<std::size_t> primeros(const std::vector<std::int64_t>& cuanto, int blanco) {
    std::int64_t mejor = 0;
    for (std::size_t i = 0; i < cuanto.size(); ++i)
        if (static_cast<int>(i) != blanco && cuanto[i] > mejor) mejor = cuanto[i];
    std::vector<std::size_t> out;
    for (std::size_t i = 0; mejor > 0 && i < cuanto.size(); ++i)
        if (static_cast<int>(i) != blanco && cuanto[i] == mejor) out.push_back(i);
    return out;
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
