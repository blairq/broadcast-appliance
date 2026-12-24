// ============================================================================
// src/core/rostros/SeVe.cpp — ver SeVe.hpp
// ============================================================================
#include "rostros/SeVe.hpp"

#include <algorithm>
#include <cmath>

namespace ba::rostros {
namespace {
/// Se pregunta por los 21 y no por los 18: el modelo le suma años a los chicos.
constexpr int kEdad = 21;
constexpr double kAltoMin = 60, kGiroMax = 0.28, kConfianzaMin = 0.7, kLuzMin = 45, kLuzMax = 225;
} // namespace

bool seDistingue(const std::uint8_t* bgra, int ancho, int alto, const Cara& c, double altoPx) {
    if (bgra == nullptr || altoPx < kAltoMin || c.confianza < kConfianzaMin) return false;
    // De costado: la nariz se corre del medio de los ojos.
    const double ex = c.puntos[2] - c.puntos[0], ey = c.puntos[3] - c.puntos[1], d2 = ex * ex + ey * ey;
    if (d2 < 1) return false;
    const double giro = ((c.puntos[4] - (c.puntos[0] + c.puntos[2]) / 2) * ex + (c.puntos[5] - (c.puntos[1] + c.puntos[3]) / 2) * ey) / d2;
    if (std::abs(giro) > kGiroMax) return false;
    // Cortada por el borde.
    if (c.x < 0 || c.y < 0 || c.x + c.ancho > ancho || c.y + c.alto > alto) return false;
    long suma = 0, n = 0;
    for (int y = c.y; y < c.y + c.alto; y += 2)
        for (int x = c.x; x < c.x + c.ancho; x += 2, ++n) {
            const std::uint8_t* p = bgra + (static_cast<std::size_t>(y) * ancho + x) * 4;
            suma += (p[0] + 2 * p[1] + p[2]) / 4;
        }
    const double luz = n > 0 ? static_cast<double>(suma) / static_cast<double>(n) : 0;
    return luz >= kLuzMin && luz <= kLuzMax;
}

double dudaDeParecido(float parecido) { return parecido < 0.52f ? 1.0 : std::clamp((0.60 - parecido) / 0.5, 0.0, 1.0); }

std::vector<std::vector<float>> lasSuyas(const std::vector<std::vector<float>>& caras) {
    std::vector<std::vector<float>> out;
    for (const auto& c : caras)
        if (out.empty() || parecido(c, out.front()) >= 0.6f) out.push_back(c);
    return out;
}

void SeVe::poner(bool soloChicos, std::vector<std::vector<float>> marcadas) {
    soloChicos_ = soloChicos;
    marcadas_ = std::move(marcadas);
    std::erase_if(marcadas_, [](const auto& v) { return v.empty(); });
}

void SeVe::abrir(Motor& m, const std::string& modelos) {
    error_.clear();
    hayEdad_ = soloChicos_ && m.abrirEdad(modelos);
    if (soloChicos_ && !hayEdad_) error_ = m.error();
    hayQuien_ = !marcadas_.empty() && m.abrirDescriptor(modelos);
    if (!marcadas_.empty() && !hayQuien_) error_ = m.error();
}

double SeVe::duda(const Motor& m, const std::uint8_t* bgra, int ancho, int alto, const Cara& cara, double altoPx) const {
    if (todos() || !seDistingue(bgra, ancho, alto, cara, altoPx)) return 1;
    double d = 1;
    if (hayQuien_) {
        const std::vector<float> v = m.describir(bgra, ancho, alto, cara);
        float mejor = 0;
        for (const auto& x : marcadas_) mejor = std::max(mejor, parecido(v, x));
        d = dudaDeParecido(mejor);
    }
    if (hayEdad_ && d > 0) d = std::min(d, static_cast<double>(m.deMenos(kEdad, bgra, ancho, alto, cara)));
    return d;
}

} // namespace ba::rostros
