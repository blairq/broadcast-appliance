// src/gateway/Intentos.hpp — cuántos códigos distintos puede probar una misma dirección
//
// El código de una persona (el de su invitación) alcanza para votar o para avisar que llegó: sin un tope,
// una computadora los prueba todos. Se cuentan los DISTINTOS que no sirvieron: el teléfono que pregunta
// cada segundo con el suyo no suma, y una sala entera detrás del mismo wifi entra holgada.
// Pasado el tope, la dirección no queda cerrada: puede probar uno cada `pasoMs` (de a uno, sin
// juntar). Así quien tiene un código bueno vota aunque otro del mismo wifi haya gastado el tope,
// y probar al azar sigue siendo inútil: uno cada tres segundos son 28.800 por día, contra mil
// millones de códigos posibles.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>

namespace ba::gateway {

class Intentos {
   public:
    explicit Intentos(std::size_t tope, std::int64_t ventanaMs = 600000, std::int64_t pasoMs = 3000)
        : tope_(tope), ventanaMs_(ventanaMs), pasoMs_(pasoMs) {}

    /// ¿Puede probar ese código? El que ya se le contó, sí: no gasta otro. Pasado el tope, uno
    /// cada `pasoMs`, sea bueno o no (si los buenos pasaran siempre, la respuesta diría cuál es).
    bool deja(std::uint32_t ip, const std::string& codigo, std::int64_t ahoraMs) {
        std::lock_guard<std::mutex> g(m_);
        const auto it = de_.find(ip);
        if (it == de_.end() || ahoraMs - it->second.desdeMs > ventanaMs_ || it->second.codigos.size() < tope_ ||
            it->second.codigos.count(codigo) > 0)
            return true;
        if (ahoraMs - it->second.ultimoMs < pasoMs_) return false;
        it->second.ultimoMs = ahoraMs;
        return true;
    }
    /// ¿Esa dirección ya gastó el tope? (para decirlo en la ventana y en el teléfono)
    bool lleno(std::uint32_t ip, std::int64_t ahoraMs) {
        std::lock_guard<std::mutex> g(m_);
        const auto it = de_.find(ip);
        return it != de_.end() && ahoraMs - it->second.desdeMs <= ventanaMs_ && it->second.codigos.size() >= tope_;
    }
    /// Probó ese código y no sirvió.
    void anotar(std::uint32_t ip, const std::string& codigo, std::int64_t ahoraMs) {
        std::lock_guard<std::mutex> g(m_);
        for (auto it = de_.begin(); it != de_.end();) it = ahoraMs - it->second.desdeMs > ventanaMs_ ? de_.erase(it) : std::next(it);
        auto& x = de_[ip];
        if (x.codigos.empty()) x.desdeMs = ahoraMs;
        if (x.codigos.size() < tope_) x.codigos.insert(codigo);
    }

   private:
    struct Uno {
        std::int64_t desdeMs = 0;
        std::int64_t ultimoMs = 0; ///< el último que pasó por el paso lento
        std::set<std::string> codigos;
    };
    std::size_t tope_;
    std::int64_t ventanaMs_;
    std::int64_t pasoMs_;
    std::mutex m_;
    std::map<std::uint32_t, Uno> de_;
};

} // namespace ba::gateway
