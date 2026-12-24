// src/app/oficio/Vuelta.cpp — ver Vuelta.hpp
#include "oficio/Vuelta.hpp"

#include <algorithm>

namespace ba::app::oficio {
namespace {
using json = nlohmann::json;

std::string idDe(const json& x) {
    const auto it = x.is_object() ? x.find("id") : x.end();
    return x.is_object() && it != x.end() && it->is_string() ? it->get<std::string>() : std::string();
}
bool porIds(const json& lista) {
    return std::all_of(lista.begin(), lista.end(), [](const json& x) { return !idDe(x).empty(); });
}
/// Dónde está en `lista` lo que se busca, o el final.
json::iterator busca(json& lista, const json& x, bool ids) {
    return std::find_if(lista.begin(), lista.end(), [&](const json& y) { return ids ? idDe(y) == idDe(x) : y == x; });
}
bool tiene(const json& lista, const json& x, bool ids) {
    return std::any_of(lista.begin(), lista.end(), [&](const json& y) { return ids ? idDe(y) == idDe(x) : y == x; });
}
/// Dónde vuelve a entrar lo que se sacó: detrás de lo que tenía adelante.
json::iterator lugarDe(json& lista, const json& antes, std::size_t i, bool ids) {
    while (i-- > 0)
        if (auto it = busca(lista, antes[i], ids); it != lista.end()) return it + 1;
    return lista.begin();
}
/// El mismo contenido en otro orden.
bool soloOrden(const json& a, const json& b, bool ids) {
    return a.size() == b.size() && std::all_of(a.begin(), a.end(), [&](const json& x) { return tiene(b, x, ids); });
}

std::optional<json> lista(json actual, const json& antes, const json& despues, bool igual) {
    const bool ids = porIds(actual) && porIds(antes) && porIds(despues);
    // Sin id no se sabe cuál es cuál si después cambió: por el lugar si son los mismos; si no, como estaba.
    if (igual && !ids) {
        if (std::optional<json> r = lista(actual, antes, despues, false)) return r;
        if (actual.size() != antes.size() || actual.size() != despues.size()) return antes;
        for (std::size_t i = 0; i < antes.size(); ++i) actual[i] = *sinEsePaso(actual[i], antes[i], despues[i], true);
        return actual;
    }
    // Se cambió el orden: solo si nadie sumó, sacó ni movió después.
    if (soloOrden(antes, despues, ids)) {
        bool mismoOrden = true;
        for (std::size_t i = 0; mismoOrden && i < antes.size(); ++i)
            mismoOrden = ids ? idDe(antes[i]) == idDe(despues[i]) : antes[i] == despues[i];
        const bool losMismos = soloOrden(actual, despues, ids);
        if (!mismoOrden && !losMismos && !igual) return std::nullopt;
        if (!mismoOrden && losMismos) {
            json r = json::array();
            for (const json& x : antes) {
                const auto a = busca(actual, x, ids);
                r.push_back(*a);
                actual.erase(a);
            }
            actual = std::move(r);
        }
    }
    for (const json& x : despues) {
        if (tiene(antes, x, ids)) continue;
        const auto it = busca(actual, x, ids); // lo sumó ese paso
        if (it == actual.end()) {
            if (igual) continue;
            return std::nullopt;
        }
        // Lo que se le cambió después también se iría sin avisar.
        if (*it != x && !igual) return std::nullopt;
        actual.erase(it);
    }
    for (std::size_t i = 0; i < antes.size(); ++i) {
        const json& x = antes[i];
        const auto d = std::find_if(despues.begin(), despues.end(), [&](const json& y) { return ids ? idDe(y) == idDe(x) : y == x; });
        if (d == despues.end()) { // lo sacó ese paso
            if (ids && tiene(actual, x, ids)) {
                if (igual) continue;
                return std::nullopt;
            }
            actual.insert(lugarDe(actual, antes, i, ids), json(x));
        } else if (ids && *d != x) {
            const auto it = busca(actual, x, ids);
            if (it == actual.end()) {
                if (igual) continue;
                return std::nullopt;
            }
            std::optional<json> uno = sinEsePaso(*it, x, *d, igual);
            if (!uno) return std::nullopt;
            *it = std::move(*uno);
        }
    }
    return actual;
}

std::string nombreDe(const json& x) {
    if (!x.is_object()) return {};
    for (const char* k : {"nombre", "titulo", "texto", "quien", "numero"})
        if (const auto it = x.find(k); it != x.end() && it->is_string() && !it->get_ref<const std::string&>().empty())
            return it->get<std::string>();
    return {};
}
} // namespace

std::optional<json> sinEsePaso(const json& actual, const json& antes, const json& despues, bool deTodosModos) {
    if (antes == despues) return actual;
    if (actual == despues) return antes;
    if (actual.is_array() && antes.is_array() && despues.is_array()) return lista(actual, antes, despues, deTodosModos);
    const std::optional<json> choca = deTodosModos ? std::optional<json>(antes) : std::nullopt;
    if (!actual.is_object() || !antes.is_object() || !despues.is_object()) return choca;
    json r = actual;
    for (const auto& [k, x] : antes.items()) {
        const auto d = despues.find(k);
        const auto a = r.find(k);
        if (d != despues.end() && *d == x) continue;
        if ((d == despues.end()) != (a == r.end())) { // lo puso o lo sacó otro después
            if (!deTodosModos) return std::nullopt;
            r[k] = x;
        } else if (d == despues.end()) {
            r[k] = x;
        } else {
            std::optional<json> uno = sinEsePaso(*a, x, *d, deTodosModos);
            if (!uno) return std::nullopt;
            *a = std::move(*uno);
        }
    }
    for (const auto& [k, x] : despues.items()) {
        if (antes.contains(k)) continue;
        const auto a = r.find(k);
        if (!deTodosModos && (a == r.end() || *a != x)) return std::nullopt;
        if (a != r.end()) r.erase(a);
    }
    return r;
}

std::string deQueHabla(const json& antes, const json& despues) {
    if (antes == despues) return {};
    if (antes.is_array() && despues.is_array()) {
        const bool ids = porIds(antes) && porIds(despues);
        // Lo que se sumó, lo que se sacó o lo que cambió, en ese orden.
        for (const json& x : despues)
            if (!tiene(antes, x, ids)) return nombreDe(x);
        for (const json& x : antes)
            if (!tiene(despues, x, ids)) return nombreDe(x);
        for (std::size_t i = 0; i < std::min(antes.size(), despues.size()); ++i)
            if (antes[i] != despues[i]) {
                const std::string adentro = deQueHabla(antes[i], despues[i]);
                return adentro.empty() ? nombreDe(despues[i]) : adentro;
            }
        return {};
    }
    if (!antes.is_object() || !despues.is_object()) return {};
    for (const auto& [k, x] : despues.items()) {
        const auto a = antes.find(k);
        if (a != antes.end() && *a == x) continue;
        if (const std::string s = deQueHabla(a == antes.end() ? json() : *a, x); !s.empty()) return s;
    }
    return nombreDe(despues);
}

} // namespace ba::app::oficio
