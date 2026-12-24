// ============================================================================
// src/gateway/Superficies.cpp — ver Superficies.hpp
// ============================================================================
#include "Superficies.hpp"

#include <algorithm>
#include <chrono>

namespace ba::gateway {
namespace {

using json = nlohmann::json;

std::int64_t ahoraMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string ipTexto(std::uint32_t redes) {
    const auto b = reinterpret_cast<const unsigned char*>(&redes);
    return std::to_string(b[0]) + "." + std::to_string(b[1]) + "." + std::to_string(b[2]) + "." +
           std::to_string(b[3]);
}

/// Lo que viene de afuera se recorta: es texto que va a terminar en la
/// pantalla del operador.
std::string corto(std::string s, std::size_t max) {
    if (s.size() > max) s.resize(max);
    return s;
}

} // namespace

bool Superficies::latido(const std::string& tipo, const std::string& id, const std::string& que,
                         std::uint32_t ip, bool conocida) {
    if (id.empty() || id.size() > 64) return false;
    std::lock_guard<std::mutex> lock(m_);
    const std::int64_t ahora = ahoraMs();
    // Se limpia al anotar: no hay temporizador acá y lo viejo se va solo.
    for (auto it = por_.begin(); it != por_.end();)
        it = ahora - it->second.vistaMs > kVivaMs() * 20 ? por_.erase(it) : std::next(it);
    // Una desconocida no habla en nombre de una conocida.
    if (const auto ya = por_.find(id); ya != por_.end() && ya->second.conocida && !conocida) return false;
    if (por_.size() >= kMax && por_.find(id) == por_.end()) {
        // Sale la más vieja de las desconocidas; una conocida, solo para hacerle lugar a otra conocida.
        auto viejo = por_.end();
        for (auto it = por_.begin(); it != por_.end(); ++it)
            if ((!it->second.conocida || conocida) && (viejo == por_.end() || it->second.vistaMs < viejo->second.vistaMs)) viejo = it;
        if (viejo == por_.end()) return false;
        por_.erase(viejo);
    }
    Viva& v = por_[id];
    v.conocida = v.conocida || conocida;
    if (v.desdeMs == 0) v.desdeMs = ahora;
    v.tipo = corto(tipo, 32);
    v.que = corto(que, 160);
    v.ip = ipTexto(ip);
    v.vistaMs = ahora;
    ++v.latidos;
    if ((v.tipo != "programa" && v.tipo != "escena") || ahora - v.anotadaMs < 30000) return false;
    v.anotadaMs = ahora;
    return true;
}

json Superficies::vivas() const {
    std::lock_guard<std::mutex> lock(m_);
    const std::int64_t ahora = ahoraMs();
    json out = json::array();
    for (const auto& [id, v] : por_) {
        const std::int64_t hace = ahora - v.vistaMs;
        if (hace > kVivaMs()) continue;
        out.push_back(json{{"id", id},
                           {"tipo", v.tipo},
                           {"que", v.que},
                           {"ip", v.ip},
                           {"haceMs", hace},
                           {"desdeSeg", (ahora - v.desdeMs) / 1000},
                           {"latidos", v.latidos},
                           {"conocida", v.conocida}});
    }
    return out;
}

void Superficies::conectar(const std::string& pid, const std::string& tipo, const std::string& id, std::uint32_t ip,
                           const json& extra, bool conocida) {
    if (pid.empty()) return;
    {
        std::lock_guard<std::mutex> lock(m_);
        Conectada c{pid, corto(tipo, 32), "", ip != 0 ? ipTexto(ip) : std::string(), ahoraMs(), json::object(), conocida};
        if (extra.is_object())
            for (const auto& [k, v] : extra.items())
                if (c.extra.size() < 8 && v.is_string()) c.extra[corto(k, 16)] = corto(v.get<std::string>(), 64);
        canal_[pid] = std::move(c);
    }
    // Una conectada también late: así aparece en la lista de vivas sin tener
    // que mirar dos lugares distintos.
    latido(tipo, id.empty() ? pid : id, "", ip, conocida);
}

bool Superficies::conocida(const std::string& pid) const {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = canal_.find(pid);
    return it != canal_.end() && it->second.conocida;
}

void Superficies::ponerExtra(const std::string& pid, const std::string& clave, const std::string& valor) {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = canal_.find(pid);
    if (it != canal_.end() && (it->second.extra.contains(clave) || it->second.extra.size() < 8))
        it->second.extra[corto(clave, 16)] = corto(valor, 64);
}

std::vector<Superficies::Conectada> Superficies::conectadas(const std::string& tipo) const {
    std::lock_guard<std::mutex> lock(m_);
    std::vector<Conectada> out;
    for (const auto& [pid, c] : canal_)
        if (c.tipo == tipo) out.push_back(c);
    return out;
}

void Superficies::desconectar(const std::string& pid) {
    std::lock_guard<std::mutex> lock(m_);
    canal_.erase(pid);
}

void Superficies::dice(const std::string& pid, const std::string& que) {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = canal_.find(pid);
    if (it != canal_.end()) it->second.que = corto(que, 160);
}

std::string Superficies::conexionDe(const std::string& id) const {
    std::lock_guard<std::mutex> lock(m_);
    for (const auto& [pid, c] : canal_)
        if (pid == id) return pid;
    return {};
}

std::vector<std::string> Superficies::conexionesDe(const std::string& tipo) const {
    std::lock_guard<std::mutex> lock(m_);
    std::vector<std::string> out;
    for (const auto& [pid, c] : canal_)
        if (tipo.empty() || c.tipo == tipo) out.push_back(pid);
    return out;
}

std::string Superficies::tipoDe(const std::string& pid) const {
    std::lock_guard<std::mutex> lock(m_);
    const auto it = canal_.find(pid);
    return it == canal_.end() ? std::string() : it->second.tipo;
}

} // namespace ba::gateway
