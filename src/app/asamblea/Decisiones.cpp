// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Decisiones.hpp"
#include "arranque/ArchivoConfig.hpp"

#include <algorithm>

namespace ba::app::asamblea {

using json = nlohmann::json;

namespace {
constexpr std::size_t kSesiones = 300; ///< varios años de un concejo que sesiona todas las semanas
constexpr std::int64_t kAntes = 5000;  ///< el video se abre un poco antes, para no perder el título

bool es(const json& s, std::int64_t abrio) { return s.value("abrio", 0LL) == abrio; }
} // namespace

Decisiones::Decisiones(const std::filesystem::path& datos) : archivo_(datos / "Config" / "decisiones.json") {
    datos_ = {{"sesiones", json::array()}, {"videos", json::object()}};
    datos_.update(config::leerObjeto(archivo_));
    if (!datos_["sesiones"].is_array()) datos_["sesiones"] = json::array();
    if (!datos_["videos"].is_object()) datos_["videos"] = json::object();
}

void Decisiones::guardar() const { config::guardar(archivo_, datos_); }

bool Decisiones::anotarVideo(std::int64_t abrio, const json& video) {
    if (abrio <= 0 || !video.is_object() || video.value("id", std::string()).empty() || video.value("desde_ms", 0LL) <= 0) return false;
    json& v = datos_["videos"][std::to_string(abrio)];
    // El primero manda: si se reconecta al mismo vivo, el video sigue siendo el de antes.
    if (v.is_object() && v.value("id", std::string()) == video.value("id", std::string())) return false;
    v = video;
    guardar();
    return true;
}

json Decisiones::conVideo(std::int64_t abrio, json expedientes) const {
    const auto v = datos_["videos"].find(std::to_string(abrio));
    for (auto& e : expedientes) {
        const std::int64_t inicio = e.value("inicio_ms", 0LL);
        e.erase("inicio_ms");
        if (v == datos_["videos"].end() || inicio <= 0) continue;
        const std::int64_t desde = v->value("desde_ms", 0LL);
        // Tratado antes de salir en vivo: no está en el video.
        if (inicio >= desde)
            e["video"] = {{"youtube", v->value("id", std::string())}, {"s", std::max<std::int64_t>(0, inicio - desde - kAntes) / 1000}};
    }
    return expedientes;
}

void Decisiones::publicar(std::int64_t abrio, const std::string& dia, const std::string& nombre, const json& expedientes) {
    if (abrio <= 0) return;
    const json s{{"abrio", abrio}, {"dia", dia}, {"nombre", nombre}, {"expedientes", expedientes}};
    json& l = datos_["sesiones"];
    if (const auto it = std::find_if(l.begin(), l.end(), [&](const json& x) { return es(x, abrio); }); it != l.end()) {
        if (*it == s) return;
        *it = s;
    } else {
        l.push_back(s);
        std::sort(l.begin(), l.end(), [](const json& a, const json& b) { return a.value("abrio", 0LL) > b.value("abrio", 0LL); });
        while (l.size() > kSesiones) l.erase(l.size() - 1);
    }
    // De los videos quedan los de las sesiones publicadas y el de esta.
    for (auto it = datos_["videos"].begin(); it != datos_["videos"].end();)
        it = it.key() < std::to_string(abrio) && std::none_of(l.begin(), l.end(), [&](const json& x) { return std::to_string(x.value("abrio", 0LL)) == it.key(); })
                 ? datos_["videos"].erase(it)
                 : std::next(it);
    guardar();
}

bool Decisiones::retirar(std::int64_t abrio) {
    json& l = datos_["sesiones"];
    const auto it = std::find_if(l.begin(), l.end(), [&](const json& x) { return es(x, abrio); });
    if (it == l.end()) return false;
    l.erase(it);
    guardar();
    return true;
}

bool Decisiones::publicada(std::int64_t abrio) const {
    const json& l = datos_["sesiones"];
    return abrio > 0 && std::any_of(l.begin(), l.end(), [&](const json& x) { return es(x, abrio); });
}

json Decisiones::paraLaWeb(std::int64_t menos) const {
    json l = json::array();
    for (const auto& s : datos_["sesiones"])
        if (!es(s, menos))
            l.push_back({{"dia", s.value("dia", std::string())}, {"nombre", s.value("nombre", std::string())},
                         {"expedientes", s.value("expedientes", json::array())}});
    return {{"sesiones", l}};
}

} // namespace ba::app::asamblea
