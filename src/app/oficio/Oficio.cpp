// src/app/oficio/Oficio.cpp — ver Oficio.hpp
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <sstream>

namespace ba::app::oficio {

const std::vector<Oficio>& oficios() {
    static const std::vector<Oficio> t{torneo(), clase(),    acuerdos(),  cancionero(), acreditacion(),
                                       agenda(), programa(), cartelera(), nombres()};
    return t;
}

const Oficio* buscar(const std::string& tipo) {
    for (const Oficio& o : oficios())
        if (tipo == o.tipo) return &o;
    return nullptr;
}

std::string hacer(const Oficio& o, json& d, const std::string& accion, const json& a, const Momento& m) {
    json copia = d;
    std::string e;
    try {
        e = o.aplicar(copia, accion, a.is_object() ? a : json::object(), m);
    } catch (const json::exception&) {
        // Un campo con otro tipo que el esperado (lo mandó el asistente, o el archivo está tocado).
        e = ba::i18n::traducir("oficio", "Los datos no tienen la forma que pide esa acción.");
    }
    if (e.empty()) d = std::move(copia);
    return e;
}

std::string Mesa::hacer(const std::string& accion, const json& a, const Momento& m) {
    if (accion == "deshacer") {
        if (antes_.empty()) return ba::i18n::traducir("oficio", "No hay nada para deshacer.");
        if (const std::string e = noVuelve(m); !e.empty()) return e;
        d_ = std::move(antes_.back());
        antes_.pop_back();
        return {};
    }
    json antes = d_;
    std::string e = oficio::hacer(*o_, d_, accion, a, m);
    if (!e.empty() || antes == d_ || logico(a, "sinDeshacer")) return e;
    antes_.push_back(std::move(antes));
    if (antes_.size() > 30) antes_.erase(antes_.begin());
    return e;
}

json Mesa::vista(const Momento& m) const {
    json v = o_->vista(d_, m);
    v["privado"]["puedeDeshacer"] = puedeDeshacer(m);
    return v;
}

std::filesystem::path Mesa::guardarArchivo(const std::filesystem::path& carpeta, const std::string& cual,
                                           const Momento& m) const {
    if (o_->archivo == nullptr) return {};
    try {
        const json a = o_->archivo(d_, cual, m);
        // Solo el nombre: el tipo no elige la carpeta.
        const std::string escrito = a.is_object() ? a.value("nombre", std::string()) : std::string();
        const std::filesystem::path nombre =
            std::filesystem::path(std::u8string(escrito.begin(), escrito.end())).filename();
        if (nombre.empty()) return {};
        const std::filesystem::path ruta = carpeta / nombre;
        return ba::persist::escribir(ruta, a.value("texto", std::string())) ? ruta : std::filesystem::path{};
    } catch (const json::exception&) {
        return {};
    }
}

json publico(json vista) {
    if (vista.is_object()) vista.erase("privado");
    return vista;
}

json completar(const Oficio& o, json d) {
    json v = o.vacio();
    if (!d.is_object()) return v;
    for (auto it = v.begin(); it != v.end(); ++it) {
        const auto x = d.find(it.key());
        const bool numeros = x != d.end() && x->is_number() && it->is_number();
        if (x == d.end() || (!it->is_null() && x->type() != it->type() && !numeros)) d[it.key()] = *it;
    }
    return d;
}

std::string recortar(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string texto(const json& a, const char* clave) {
    const auto it = a.find(clave);
    if (it == a.end()) return {};
    if (it->is_string()) return recortar(it->get<std::string>());
    if (it->is_number() || it->is_boolean()) return it->dump();
    return {};
}

int entero(const json& a, const char* clave, int otro) {
    const auto it = a.find(clave);
    if (it == a.end()) return otro;
    if (it->is_number()) return static_cast<int>(it->get<double>());
    if (!it->is_string()) return otro;
    const std::string s = recortar(it->get<std::string>());
    int n = 0;
    const auto r = std::from_chars(s.data(), s.data() + s.size(), n);
    return r.ec == std::errc() && r.ptr == s.data() + s.size() ? n : otro;
}

bool logico(const json& a, const char* clave, bool otro) {
    const auto it = a.find(clave);
    return it != a.end() && it->is_boolean() ? it->get<bool>() : otro;
}

std::vector<std::string> lineas(const std::string& t) {
    std::vector<std::string> out;
    std::istringstream is(t);
    for (std::string l; std::getline(is, l);)
        if (l = recortar(l); !l.empty()) out.push_back(l);
    return out;
}

std::vector<std::string> columnas(const std::string& linea) {
    char sep = '\0';
    for (const char c : {'\t', ';', '|'})
        if (linea.find(c) != std::string::npos) {
            sep = c;
            break;
        }
    if (sep == '\0') return {recortar(linea)};
    std::vector<std::string> out;
    std::istringstream is(linea);
    for (std::string c; std::getline(is, c, sep);)
        out.push_back(recortar(c));
    return out;
}

std::string idNuevo(const json& lista, const std::string& prefijo) {
    int mayor = 0;
    for (const auto& x : lista) {
        const std::string id = texto(x, "id");
        if (id.rfind(prefijo, 0) != 0) continue;
        int n = 0;
        std::from_chars(id.data() + prefijo.size(), id.data() + id.size(), n);
        mayor = std::max(mayor, n);
    }
    return prefijo + std::to_string(mayor + 1);
}

const json* porId(const json& lista, const std::string& id) {
    if (id.empty()) return nullptr;
    for (const auto& x : lista)
        if (texto(x, "id") == id) return &x;
    return nullptr;
}
json* porId(json& lista, const std::string& id) { return const_cast<json*>(porId(std::as_const(lista), id)); }

json* pedirPorId(json& lista, const json& a, std::string& error) {
    json* x = porId(lista, texto(a, "id"));
    if (x == nullptr)
        error =
            ba::i18n::llenar(ba::i18n::traducir("oficio", "No encontré «%1» en la lista."), {texto(a, "id")});
    return x;
}

bool quitarPorId(json& lista, const std::string& id) {
    for (auto it = lista.begin(); it != lista.end(); ++it)
        if (texto(*it, "id") == id) {
            lista.erase(it);
            return true;
        }
    return false;
}

void mover(json& lista, const std::string& id, int lugares) {
    int i = 0;
    const int n = static_cast<int>(lista.size());
    while (i < n && texto(lista[static_cast<std::size_t>(i)], "id") != id)
        ++i;
    if (i == n) return;
    const int j = std::clamp(i + lugares, 0, n - 1);
    const json x = lista[static_cast<std::size_t>(i)];
    lista.erase(lista.begin() + i);
    lista.insert(lista.begin() + j, x);
}

void copiarTextos(json& item, const json& a, std::initializer_list<const char*> claves) {
    for (const char* c : claves)
        if (a.contains(c)) item[c] = texto(a, c);
}

bool avanzar(json& lista, std::int64_t ahoraMs) {
    bool habia = false;
    for (auto& x : lista) {
        if (texto(x, "estado") == "actual") {
            x["estado"] = "hecho";
            x["terminoMs"] = ahoraMs;
            habia = true;
        }
    }
    for (auto& x : lista)
        if (texto(x, "estado") == "pendiente") {
            x["estado"] = "actual";
            x["empezoMs"] = ahoraMs;
            return true;
        }
    return habia;
}

bool retroceder(json& lista, std::int64_t ahoraMs) {
    json* anterior = nullptr;
    for (auto& x : lista) {
        if (texto(x, "estado") == "actual") {
            x["estado"] = "pendiente";
            x["empezoMs"] = 0;
            break;
        }
        if (texto(x, "estado") == "hecho") anterior = &x;
    }
    if (anterior == nullptr) return false;
    (*anterior)["estado"] = "actual";
    (*anterior)["empezoMs"] = ahoraMs;
    return true;
}

std::string noConozco(const std::string& accion) {
    return ba::i18n::llenar(
        ba::i18n::traducir("oficio", "No conozco la acción «%1». Con «ver» salen las que hay."), {accion});
}

std::string mmss(std::int64_t seg) {
    if (seg < 0) seg = 0;
    char b[32];
    if (seg >= 3600)
        std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", static_cast<long long>(seg / 3600),
                      static_cast<long long>(seg / 60 % 60), static_cast<long long>(seg % 60));
    else
        std::snprintf(b, sizeof b, "%lld:%02lld", static_cast<long long>(seg / 60),
                      static_cast<long long>(seg % 60));
    return b;
}

} // namespace ba::app::oficio
