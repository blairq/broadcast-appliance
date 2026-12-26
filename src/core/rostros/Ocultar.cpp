// ============================================================================
// src/core/rostros/Ocultar.cpp — ver Ocultar.hpp
// ============================================================================
#include "rostros/Ocultar.hpp"

#include <algorithm>
#include <cmath>
#include <locale>
#include <numeric>
#include <sstream>

namespace ba::rostros {
namespace {

/// Dos análisis más separados que esto no cubren lo que hay en el medio.
constexpr std::int64_t kHuecoMaxNs = 700'000'000;
/// Si pasa más que esto sin volver a averiguar quién es, se empieza de nuevo.
constexpr std::int64_t kSinSaberMaxNs = 600'000'000;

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

void Ocultador::dudarDeTodas() {
    for (Pista& p : pistas_)
        for (Paso& x : p.pasos) x.duda = 1, x.racha = 0, x.segura = false;
}

void Ocultador::averiguado(std::int64_t t, const std::vector<Vista>& caras) {
    for (const Vista& v : caras) {
        if (v.duda < 0) continue;
        for (Pista& p : pistas_) {
            const auto x = std::find_if(p.pasos.begin(), p.pasos.end(), [&](const Paso& q) { return q.t == t; });
            if (x == p.pasos.end() || x->caja.x != v.caja.x || x->caja.y != v.caja.y || x->caja.ancho != v.caja.ancho || x->caja.alto != v.caja.alto) continue;
            if (x->duda < 0) x->duda = v.duda;
            repasar(p.pasos);
            break;
        }
    }
}

void Ocultador::repasar(std::deque<Paso>& pasos) const {
    int racha = 0;
    std::int64_t antes = 0;
    std::deque<double> dudas;
    for (Paso& p : pasos) {
        if (!p.seguida) racha = 0;
        p.segura = false;
        if (p.duda >= 0) {
            if (racha > 0 && p.t - antes > kSinSaberMaxNs) racha = 0;
            racha = p.duda <= a_.dudaMax ? racha + 1 : 0;
            antes = p.t;
            dudas.push_back(p.duda);
            if (static_cast<int>(dudas.size()) > a_.confirmar) dudas.pop_front();
            p.segura = racha >= a_.confirmar && std::accumulate(dudas.begin(), dudas.end(), 0.0) <= a_.dudaMedia * a_.confirmar;
        }
        p.racha = racha;
    }
}

int Ocultador::pistaDe(const CajaF& cara, std::int64_t t, const std::vector<bool>& usada) const {
    int mejor = -1;
    double dmin = 1.0;
    for (std::size_t i = 0; i < usada.size(); ++i) {
        if (usada[i] || t - pistas_[i].pasos.back().t > a_.sostenerNs) continue;
        const double d = lejos(cara, pistas_[i].pasos.back().caja);
        if (d < dmin) dmin = d, mejor = static_cast<int>(i);
    }
    return mejor;
}

std::vector<std::size_t> Ocultador::orden(std::int64_t t, const std::vector<Vista>& caras) const {
    // Vuelta por vuelta, empezando cada vez por otra: con muchas caras les llega el turno a todas.
    const std::size_t n = caras.size();
    std::vector<std::pair<int, std::size_t>> o;
    const std::vector<bool> libres(pistas_.size(), false);
    for (std::size_t i = 0; i < n; ++i) {
        const int p = pistaDe(caras[i].caja, t, libres);
        const int racha = p >= 0 ? pistas_[static_cast<std::size_t>(p)].pasos.back().racha : 0;
        const std::size_t turno = (i + n - (vuelta_ % n)) % n;
        o.emplace_back(racha > 0 ? -racha : 1 + static_cast<int>(turno), i);
    }
    std::sort(o.begin(), o.end());
    std::vector<std::size_t> out;
    for (const auto& [k, i] : o) out.push_back(i);
    return out;
}

void Ocultador::visto(std::int64_t t, const std::vector<Vista>& caras) {
    if (t <= ultima_) olvidar(); // la hora volvió atrás: es otro video
    std::vector<bool> usada(pistas_.size(), false);
    cantidad_ = 0;
    for (const Vista& v : caras) {
        const int mejor = pistaDe(v.caja, t, usada);
        if (v.confianza < (mejor >= 0 ? a_.confianzaSeguir : a_.confianza)) continue;
        ++cantidad_;
        if (mejor >= 0) {
            usada[static_cast<std::size_t>(mejor)] = true;
            auto& pasos = pistas_[static_cast<std::size_t>(mejor)].pasos;
            // Si en el medio se la perdió, la que volvió puede ser otra: se empieza de nuevo.
            const bool seguida = !miradas_.empty() && pasos.back().t == miradas_.back();
            pasos.push_back({t, v.caja, v.duda, seguida});
            repasar(pasos);
        } else {
            pistas_.emplace_back();
            pistas_.back().pasos.push_back({t, v.caja, v.duda});
            repasar(pistas_.back().pasos);
        }
    }
    miradas_.push_back(t);
    ultima_ = t;
    ++vuelta_;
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
            // A la vista solo entre dos veces seguidas en que se averiguó, las dos con certeza.
            const auto sabe = [](const Paso& x) { return x.duda >= 0; };
            const auto sig = std::find_if(b, p.pasos.end(), sabe);
            const auto ant = std::find_if(std::make_reverse_iterator(b->t == t && sabe(*b) ? b + 1 : b), p.pasos.rend(), sabe);
            if (sig != p.pasos.end() && ant != p.pasos.rend() && ant->segura && (sig->t == ant->t || sig->racha == ant->racha + 1)) {
                ++d.aLaVista;
                continue;
            }
        }
        if (mostrada(c, t)) continue;
        d.cajas.push_back(agrandada(c, lados));
    }
    return d;
}

Ocultador::Decision Ocultador::decidirYa(std::int64_t t) const {
    Decision d;
    if (ultima_ < 0 || t - ultima_ > kHuecoMaxNs) {
        d.entero = true;
        return d;
    }
    for (const Pista& p : pistas_) {
        const Paso& u = p.pasos.back();
        if (t - u.t > a_.sostenerNs) continue;
        if (u.t == ultima_ && u.segura) {
            ++d.aLaVista;
            continue;
        }
        const CajaF c = p.pasos.size() > 1 ? juntas(u.caja, p.pasos[p.pasos.size() - 2].caja) : u.caja;
        if (mostrada(c, t)) continue;
        const double hace = static_cast<double>(std::max<std::int64_t>(0, t - u.t)) / static_cast<double>(std::max<std::int64_t>(1, a_.sostenerNs));
        d.cajas.push_back(agrandada(c, a_.margen + 0.15 + hace));
    }
    return d;
}

} // namespace ba::rostros
