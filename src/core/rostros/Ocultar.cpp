// ============================================================================
// src/core/rostros/Ocultar.cpp — ver Ocultar.hpp
// ============================================================================
#include "rostros/Ocultar.hpp"

#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace ba::rostros {
namespace {

/// Dos análisis más separados que esto no cubren lo que hay en el medio.
constexpr std::int64_t kHuecoMaxNs = 700'000'000;

CajaF juntas(const CajaF& a, const CajaF& b) {
    const double x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.ancho, b.x + b.ancho) - x, std::max(a.y + a.alto, b.y + b.alto) - y};
}

CajaF agrandada(const CajaF& c, double lados) {
    // Más arriba que abajo: la caja del detector va de las cejas al mentón, y se tapa también la frente.
    const double dx = c.ancho * lados, arriba = c.alto * (lados + 0.1), abajo = c.alto * lados * 0.7;
    const double x0 = std::max(0.0, c.x - dx), y0 = std::max(0.0, c.y - arriba);
    const double x1 = std::min(1.0, c.x + c.ancho + dx), y1 = std::min(1.0, c.y + c.alto + abajo);
    return {x0, y0, std::max(0.0, x1 - x0), std::max(0.0, y1 - y0)};
}

double cruce(const CajaF& a, const CajaF& b) {
    const double w = std::min(a.x + a.ancho, b.x + b.ancho) - std::max(a.x, b.x);
    const double h = std::min(a.y + a.alto, b.y + b.alto) - std::max(a.y, b.y);
    return w > 0 && h > 0 ? w * h : 0;
}

/// Lo lejos que quedaron dos cajas, en tamaños de cara (> 1 = no es la misma).
double lejos(const CajaF& a, const CajaF& b) {
    // De una mirada a la otra una cara no se agranda tanto: es otra cosa, y tiene que ganarse sola la confianza.
    if (std::max(a.alto, b.alto) > 2 * std::min(a.alto, b.alto)) return 9;
    const double dx = (a.x + a.ancho / 2 - b.x - b.ancho / 2) / std::max({a.ancho, b.ancho, 1e-6});
    const double dy = (a.y + a.alto / 2 - b.y - b.alto / 2) / std::max({a.alto, b.alto, 1e-6});
    return std::hypot(dx, dy);
}

} // namespace

std::vector<CajaF> leerCajas(const std::string& texto) {
    std::vector<CajaF> out;
    std::stringstream todo(texto);
    for (std::string una; std::getline(todo, una, ';');) {
        std::replace(una.begin(), una.end(), ',', ' ');
        std::istringstream s(una);
        s.imbue(std::locale::classic());
        CajaF c;
        if (s >> c.x >> c.y >> c.ancho >> c.alto && c.ancho > 0 && c.alto > 0) out.push_back(c);
    }
    return out;
}

void Ocultador::olvidar() {
    pistas_.clear();
    miradas_.clear();
    ultima_ = -1;
    cantidad_ = 0;
}

void Ocultador::visto(std::int64_t t, const std::vector<Vista>& caras) {
    if (t <= ultima_) olvidar(); // la hora volvió atrás: es otro video
    std::vector<bool> usada(pistas_.size(), false);
    cantidad_ = 0;
    for (const Vista& v : caras) {
        int mejor = -1;
        double dmin = 1.0;
        for (std::size_t i = 0; i < usada.size(); ++i) {
            if (usada[i] || t - pistas_[i].pasos.back().t > a_.sostenerNs) continue;
            const double d = lejos(v.caja, pistas_[i].pasos.back().caja);
            if (d < dmin) dmin = d, mejor = static_cast<int>(i);
        }
        if (v.confianza < (mejor >= 0 ? a_.confianzaSeguir : a_.confianza)) continue;
        ++cantidad_;
        if (mejor >= 0) {
            usada[static_cast<std::size_t>(mejor)] = true;
            pistas_[static_cast<std::size_t>(mejor)].pasos.push_back({t, v.caja});
        } else {
            pistas_.push_back({{{t, v.caja}}});
        }
    }
    miradas_.push_back(t);
    ultima_ = t;
    // Lo que ya no puede hacer falta. El doble: los cuadros que esperan son más viejos que `t`.
    const std::int64_t viejo = t - 2 * a_.sostenerNs - 2 * a_.anticiparNs - 2 * kHuecoMaxNs;
    while (miradas_.size() > 2 && miradas_[1] < viejo) miradas_.pop_front();
    for (Pista& p : pistas_)
        while (p.pasos.size() > 1 && p.pasos[1].t < viejo) p.pasos.pop_front();
    std::erase_if(pistas_, [&](const Pista& p) { return p.pasos.back().t < viejo; });
}

void Ocultador::zonas(std::vector<CajaF> libres, std::vector<CajaF> tapadas, std::int64_t desde) {
    libres_ = std::move(libres);
    tapadas_ = std::move(tapadas);
    zonasDesde_ = desde;
}

bool Ocultador::mostrada(const CajaF& cara, std::int64_t t) const {
    if (t < zonasDesde_) return false;
    const double area = cara.ancho * cara.alto;
    for (const CajaF& z : tapadas_)
        if (cruce(cara, z) > 0) return false;
    for (const CajaF& z : libres_)
        if (cruce(cara, z) >= 0.8 * area) return true;
    return false;
}

Ocultador::Decision Ocultador::decidir(std::int64_t t) const {
    Decision d;
    // ¿Se miró antes y después de este cuadro, y seguido?
    const auto despues = std::lower_bound(miradas_.begin(), miradas_.end(), t);
    const bool justo = despues != miradas_.end() && *despues == t;
    if (despues == miradas_.end() || (!justo && (despues == miradas_.begin() || *despues - *(despues - 1) > kHuecoMaxNs))) {
        d.entero = true;
        return d;
    }
    for (const Pista& p : pistas_) {
        CajaF c;
        double lados = a_.margen;
        const Paso &primero = p.pasos.front(), &ultimo = p.pasos.back();
        if (t < primero.t) {
            if (primero.t - t > a_.anticiparNs) continue;
            c = primero.caja;
            lados += 0.5 * static_cast<double>(primero.t - t) / static_cast<double>(std::max<std::int64_t>(1, a_.anticiparNs));
        } else if (t > ultimo.t) {
            if (t - ultimo.t > a_.sostenerNs) continue;
            c = ultimo.caja;
            lados += static_cast<double>(t - ultimo.t) / static_cast<double>(std::max<std::int64_t>(1, a_.sostenerNs));
        } else {
            const auto b = std::lower_bound(p.pasos.begin(), p.pasos.end(), t, [](const Paso& x, std::int64_t h) { return x.t < h; });
            c = b == p.pasos.begin() ? b->caja : juntas((b - 1)->caja, b->caja);
        }
        if (mostrada(c, t)) continue;
        d.cajas.push_back(agrandada(c, lados));
    }
    return d;
}

} // namespace ba::rostros
