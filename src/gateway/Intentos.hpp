// src/gateway/Intentos.hpp — cuántos códigos distintos puede probar una misma dirección
//
// El código de una persona (el de su invitación) alcanza para votar o para avisar que llegó: sin un tope,
// una computadora los prueba todos. Se cuentan los DISTINTOS que no sirvieron: el teléfono que pregunta
// cada segundo con el suyo no suma, y una sala entera detrás del mismo wifi entra holgada.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>

namespace ba::gateway {

class Intentos {
   public:
    explicit Intentos(std::size_t tope, std::int64_t ventanaMs = 600000) : tope_(tope), ventanaMs_(ventanaMs) {}

    /// ¿Puede probar ese código? El que ya se le contó, sí: no gasta otro.
    bool deja(std::uint32_t ip, const std::string& codigo, std::int64_t ahoraMs) {
        std::lock_guard<std::mutex> g(m_);
        const auto it = de_.find(ip);
        return it == de_.end() || ahoraMs - it->second.desdeMs > ventanaMs_ || it->second.codigos.size() < tope_ ||
               it->second.codigos.count(codigo) > 0;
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
        std::set<std::string> codigos;
    };
    std::size_t tope_;
    std::int64_t ventanaMs_;
    std::mutex m_;
    std::map<std::uint32_t, Uno> de_;
};

} // namespace ba::gateway
