#include "graficos/DeFabrica.hpp"

#include "persist/Escritor.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace ba::app::graficos {
namespace fs = std::filesystem;

namespace {

bool leer(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return !f.bad();
}

} // namespace

std::string huella(const std::string& contenido) {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (const char c : contenido) {
        if (c == '\r') continue;
        h ^= static_cast<unsigned char>(c);
        h *= 0x100000001b3ULL;
    }
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(h));
    return hex;
}

std::vector<std::string> actualizarDeFabrica(const fs::path& fabrica, const fs::path& propia) {
    std::vector<std::string> hechos;
    std::error_code ec;
    if (fabrica.empty() || propia.empty() || !fs::is_directory(fabrica, ec) || !fs::is_directory(propia, ec)) return hechos;
    if (fs::equivalent(fabrica, propia, ec)) return hechos;
    for (const fs::directory_entry& d : fs::directory_iterator(fabrica, ec)) {
        std::string lista, nuevo, viejo;
        if (!d.is_directory(ec) || !leer(d.path() / "anteriores.txt", lista) || !leer(d.path() / "grafico.qml", nuevo)) continue;
        const fs::path suyo = propia / d.path().filename() / "grafico.qml";
        if (!leer(suyo, viejo)) continue;
        const std::string h = huella(viejo);
        if (h == huella(nuevo)) continue;
        std::set<std::string> anteriores;
        std::istringstream renglones(lista);
        for (std::string r; std::getline(renglones, r);) {
            r = r.substr(0, r.find('#')); // lo que sigue a «#» es un comentario: de qué versión es
            while (!r.empty() && (r.back() == ' ' || r.back() == '\r' || r.back() == '\t')) r.pop_back();
            if (!r.empty()) anteriores.insert(r);
        }
        if (anteriores.count(h) == 0) continue;
        // Temporal y cambio de nombre: si se corta a la mitad, queda la copia de antes entera.
        if (ba::persist::escribir(suyo, nuevo)) hechos.push_back(d.path().filename().string());
    }
    return hechos;
}

} // namespace ba::app::graficos
