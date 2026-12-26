// src/app/oficio/Oficio.cpp — ver Oficio.hpp
#include "oficio/Oficio.hpp"
#include "oficio/Vuelta.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <iterator>
#include <optional>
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
    } catch (const std::exception&) {
        // Cualquier otro tropiezo de un oficio (un número fuera de rango, un texto que no se
        // entiende): se niega la acción y los datos quedan como estaban; el programa sigue.
        e = ba::i18n::traducir("oficio", "Los datos no tienen la forma que pide esa acción.");
    }
    if (e.empty()) d = std::move(copia);
    return e;
}

std::string Mesa::hacer(const std::string& accion, const json& a, const Momento& m) {
    if (accion == "deshacer")
        return deshacer(a.is_object() ? entero(a, "paso") : 0, m, a.is_object() && a.value("soloDeAfuera", false) == true);
    const json antes = d_;
    const std::string e = oficio::hacer(*o_, d_, accion, a, m);
    if (!e.empty()) return e;
    if (a.is_object() && logico(a, "sinVuelta")) {
        pasos_.clear();
        return e;
    }
    if (antes == d_) return e;
    const bool solo = a.is_object() && logico(a, "sinDeshacer");
    std::string que = solo || o_->dice == nullptr ? std::string() : o_->dice(accion, a, antes, d_);
    if (!solo && que.empty()) que = deQueHabla(antes, d_);
    anotar({siguiente_++, accion, std::move(que), m.ahoraMs, json::diff(d_, antes), solo, m.deAfuera});
    return e;
}

void Mesa::anotar(Paso p) {
    // Lo que la ventana hace sola, seguido, es un solo paso.
    if (p.solo && !pasos_.empty() && pasos_.back().solo) {
        const json antes = d_.patch(p.vuelta).patch(pasos_.back().vuelta);
        pasos_.back().vuelta = json::diff(d_, antes);
        return;
    }
    pasos_.push_back(std::move(p));
    if (pasos_.size() > 60) pasos_.erase(pasos_.begin());
}

const Mesa::Paso* Mesa::ultimo() const {
    const auto it = std::find_if(pasos_.rbegin(), pasos_.rend(), [](const Paso& p) { return !p.solo; });
    return it != pasos_.rend() ? &*it : nullptr;
}

json Mesa::sinElUltimo(std::vector<Paso>::const_iterator cual) const {
    json despues = d_;
    for (auto it = pasos_.end(); --it != cual;) despues = despues.patch(it->vuelta);
    return *sinEsePaso(d_, despues.patch(cual->vuelta), despues, true);
}

bool Mesa::puedeDeshacer(const Momento& m) const {
    const Paso* u = ultimo();
    if (u == nullptr) return false;
    return o_->noVuelve == nullptr || noVuelve(sinElUltimo(pasos_.begin() + (u - pasos_.data())), m).empty();
}

std::string Mesa::deshacer(int id, const Momento& m, bool soloDeAfuera) {
    const Paso* u = ultimo();
    if (u == nullptr) return ba::i18n::traducir("oficio", "No hay nada para deshacer.");
    const auto cual = std::find_if(pasos_.begin(), pasos_.end(), [&](const Paso& p) { return !p.solo && p.id == (id <= 0 ? u->id : id); });
    if (cual == pasos_.end()) return ba::i18n::traducir("oficio", "Eso ya no se puede deshacer.");
    // Un teléfono no vuelve atrás lo que se hizo en la computadora: la pila es una sola (ControlWeb
    // pone `soloDeAfuera` a las páginas con permisos propios; el asistente sí puede).
    if (soloDeAfuera && !cual->deAfuera)
        return ba::i18n::traducir("oficio", "Eso se hizo en la computadora: se deshace ahí.");
    if (cual->id == u->id) {
        // Lo que vino después lo hizo la ventana sola: queda, salvo lo que le puso a esto mismo.
        json queda = sinElUltimo(cual);
        if (const std::string e = noVuelve(queda, m); !e.empty()) return e;
        json antes = d_;
        for (auto it = pasos_.end(); it != cual;) antes = antes.patch((--it)->vuelta);
        pasos_.erase(cual, pasos_.end());
        d_ = std::move(queda);
        if (d_ != antes) anotar({siguiente_++, {}, {}, m.ahoraMs, json::diff(d_, antes), true});
        return {};
    }
    // De ahora para atrás, hasta el documento que dejó ese paso.
    std::vector<json> estados{d_}; // el de ahora, el de un paso antes…
    for (auto it = pasos_.end(); it != cual;)
        estados.push_back(estados.back().patch((--it)->vuelta));
    const json &antes = estados.back(), &despues = estados[estados.size() - 2];
    std::optional<json> queda = sinEsePaso(d_, antes, despues);
    if (!queda) return ba::i18n::traducir("oficio", "Después cambiaste algo de lo mismo: deshacé primero eso.");
    if (const std::string e = noVuelve(*queda, m); !e.empty()) return e;
    // Los pasos que siguen, contados desde un documento sin ese: si alguno no se puede contar así, se
    // olvida lo de más atrás.
    std::vector<Paso> quedan(pasos_.begin(), cual);
    std::vector<Paso> nuevos;
    json hasta = *queda;
    std::size_t n = 0;
    for (auto it = pasos_.end(); --it != cual; ++n) {
        const std::optional<json> previo = sinEsePaso(hasta, estados[n + 1], estados[n]);
        if (!previo) {
            quedan.clear();
            break;
        }
        Paso p = *it;
        p.vuelta = json::diff(hasta, *previo);
        nuevos.push_back(std::move(p));
        hasta = *previo;
    }
    if (!quedan.empty() && hasta != antes) quedan.clear();
    quedan.insert(quedan.end(), std::make_move_iterator(nuevos.rbegin()), std::make_move_iterator(nuevos.rend()));
    pasos_ = std::move(quedan);
    d_ = std::move(*queda);
    return {};
}

json Mesa::pasos(std::size_t hasta) const {
    json l = json::array();
    for (auto it = pasos_.rbegin(); it != pasos_.rend() && l.size() < hasta; ++it)
        if (!it->solo) l.push_back({{"id", it->id}, {"accion", it->accion}, {"que", it->que}, {"ms", it->ms}});
    return l;
}

json Mesa::vista(const Momento& m) const {
    json v = o_->vista(d_, m);
    v["privado"]["puedeDeshacer"] = puedeDeshacer(m);
    v["privado"]["pasos"] = puedeDeshacer(m) ? pasos() : json::array();
    return v;
}

namespace {
std::string huella(const json& d) {
    // FNV-1a de 64 bits: solo dice si el documento es el mismo, no protege nada.
    std::uint64_t h = 1469598103934665603ULL;
    for (const char c : d.dump(-1, ' ', false, json::error_handler_t::replace))
        h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    return std::to_string(h);
}
constexpr std::int64_t kPasosValenMs = 12LL * 3600 * 1000;
} // namespace

json Mesa::paraGuardar() const {
    json l = json::array();
    for (const Paso& p : pasos_)
        l.push_back({{"accion", p.accion}, {"que", p.que}, {"ms", p.ms}, {"vuelta", p.vuelta}, {"solo", p.solo}});
    return {{"tipo", o_->tipo}, {"huella", huella(d_)}, {"pasos", std::move(l)}};
}

void Mesa::retomar(const json& g, std::int64_t ahoraMs) {
    pasos_.clear();
    if (!g.is_object() || texto(g, "tipo") != o_->tipo || texto(g, "huella") != huella(d_)) return;
    try {
        for (const json& p : g.at("pasos"))
            pasos_.push_back({siguiente_++, texto(p, "accion"), texto(p, "que"), p.at("ms").get<std::int64_t>(), p.at("vuelta"), logico(p, "solo")});
        // Que se puedan recorrer de verdad, y sin los viejos.
        json d = d_;
        std::size_t valen = 0;
        for (auto it = pasos_.rbegin(); it != pasos_.rend() && ahoraMs - it->ms < kPasosValenMs; ++it, ++valen)
            d = d.patch(it->vuelta);
        pasos_.erase(pasos_.begin(), pasos_.end() - static_cast<std::ptrdiff_t>(valen));
    } catch (const json::exception&) {
        pasos_.clear();
    }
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
