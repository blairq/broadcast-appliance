// SPDX-License-Identifier: GPL-2.0-or-later
#include "oficio/Nombres.hpp"

#include "i18n/I18nTexto.hpp"
#include "oficio/Oficio.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>

namespace ba::app::oficio::llamado {

using ba::i18n::traducir;

namespace {

// --- Letras ------------------------------------------------------------------------
using Letras = std::u32string;

Letras aLetras(const std::string& s) {
    Letras out;
    for (std::size_t i = 0; i < s.size();) {
        const auto b = static_cast<unsigned char>(s[i]);
        const int n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
        char32_t c = n == 1 ? b : n == 2 ? b & 0x1F : n == 3 ? b & 0x0F : b & 0x07;
        bool bien = n > 0 && i + static_cast<std::size_t>(n) <= s.size();
        for (int k = 1; bien && k < n; ++k) {
            const auto x = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
            bien = (x >> 6) == 2;
            c = (c << 6) | (x & 0x3F);
        }
        out.push_back(bien ? c : 0xFFFD);
        i += bien ? static_cast<std::size_t>(n) : 1;
    }
    return out;
}

std::string aTexto(const Letras& l) {
    std::string s;
    for (const char32_t c : l) {
        if (c < 0x80)
            s += static_cast<char>(c);
        else if (c < 0x800) {
            s += static_cast<char>(0xC0 | (c >> 6));
            s += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            s += static_cast<char>(0xE0 | (c >> 12));
            s += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            s += static_cast<char>(0xF0 | (c >> 18));
            s += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            s += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return s;
}

char32_t minuscula(char32_t c) {
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return c | 1;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c % 2 ? c + 1 : c;
    if (c == 0x178) return 0xFF;
    return c;
}
char32_t mayuscula(char32_t c) {
    if (c >= U'a' && c <= U'z') return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    if ((c >= 0x100 && c <= 0x137 && c != 0x131) || (c >= 0x14A && c <= 0x177)) return c & ~char32_t{1};
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c % 2 ? c : c - 1;
    if (c == 0xFF) return 0x178;
    return c;
}
bool esLetra(char32_t c) {
    return (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') ||
           (c >= 0xC0 && c != 0xD7 && c != 0xF7 && c < 0x2000);
}

struct Compuesta {
    char32_t base, marca, junta;
};
// Lo que combina en los nombres que llegan de una Mac («e» + tilde suelta).
constexpr Compuesta kCompuestas[] = {
    {U'a', 0x301, 0xE1},  {U'e', 0x301, 0xE9},  {U'i', 0x301, 0xED},  {U'o', 0x301, 0xF3},
    {U'u', 0x301, 0xFA},  {U'y', 0x301, 0xFD},  {U'a', 0x300, 0xE0},  {U'e', 0x300, 0xE8},
    {U'i', 0x300, 0xEC},  {U'o', 0x300, 0xF2},  {U'u', 0x300, 0xF9},  {U'a', 0x302, 0xE2},
    {U'e', 0x302, 0xEA},  {U'i', 0x302, 0xEE},  {U'o', 0x302, 0xF4},  {U'u', 0x302, 0xFB},
    {U'a', 0x308, 0xE4},  {U'e', 0x308, 0xEB},  {U'i', 0x308, 0xEF},  {U'o', 0x308, 0xF6},
    {U'u', 0x308, 0xFC},  {U'y', 0x308, 0xFF},  {U'n', 0x303, 0xF1},  {U'a', 0x303, 0xE3},
    {U'o', 0x303, 0xF5},  {U'c', 0x327, 0xE7},  {U'c', 0x301, 0x107}, {U'n', 0x301, 0x144},
    {U's', 0x301, 0x15B}, {U'z', 0x301, 0x17A}, {U'z', 0x307, 0x17C}, {U'c', 0x30C, 0x10D},
    {U's', 0x30C, 0x161}, {U'z', 0x30C, 0x17E}, {U'r', 0x30C, 0x159}, {U'e', 0x30C, 0x11B},
    {U'a', 0x328, 0x105}, {U'e', 0x328, 0x119},
};

/// Las tildes sueltas, juntas con su letra; los espacios raros y repetidos, uno solo.
Letras prolijo(const Letras& l) {
    Letras out;
    for (char32_t c : l) {
        if (c == 0x200B || c == 0xFEFF) continue;
        if (c == 0xA0 || c == U'\t' || c == U'\r' || c == U'\n' || (c >= 0x2000 && c <= 0x200A)) c = U' ';
        if (c == U' ' && (out.empty() || out.back() == U' ')) continue;
        if (c >= 0x300 && c <= 0x36F && !out.empty()) {
            const char32_t baja = minuscula(out.back());
            const auto* k = std::find_if(std::begin(kCompuestas), std::end(kCompuestas),
                                         [&](const Compuesta& x) { return x.base == baja && x.marca == c; });
            if (k != std::end(kCompuestas)) {
                out.back() = baja == out.back() ? k->junta : mayuscula(k->junta);
                continue;
            }
        }
        out.push_back(c);
    }
    while (!out.empty() && out.back() == U' ')
        out.pop_back();
    return out;
}
std::string prolijo(const std::string& s) { return aTexto(prolijo(aLetras(s))); }

char32_t sinTilde(char32_t c) {
    c = minuscula(c);
    for (const Compuesta& k : kCompuestas)
        if (k.junta == c) return k.base;
    return c == 0x142 ? U'l' : c == 0xF8 ? U'o' : c;
}

std::vector<Letras> palabras(const Letras& l) {
    std::vector<Letras> out(1);
    for (const char32_t c : l) {
        if (c != U' ')
            out.back().push_back(c);
        else if (!out.back().empty())
            out.emplace_back();
    }
    if (out.back().empty()) out.pop_back();
    return out;
}
Letras unir(const std::vector<Letras>& p, std::size_t desde = 0, std::size_t hasta = std::string::npos) {
    Letras out;
    for (std::size_t i = desde; i < std::min(hasta, p.size()); ++i) {
        if (!out.empty()) out.push_back(U' ');
        out += p[i];
    }
    return out;
}

bool todoMayusculas(const Letras& p) {
    int n = 0;
    for (const char32_t c : p) {
        if (!esLetra(c)) continue;
        if (minuscula(c) == c) return false;
        ++n;
    }
    return n > 1;
}

/// «DE LA FUENTE» → «de la Fuente»; «O'CONNOR» → «O'Connor».
Letras conMayusculaInicial(const Letras& nombre) {
    static const std::set<Letras> kChicas = {U"de", U"del", U"la",  U"las", U"los", U"y",   U"e",  U"da",
                                             U"do", U"dos", U"das", U"van", U"von", U"der", U"den"};
    std::vector<Letras> ps = palabras(nombre);
    for (std::size_t i = 0; i < ps.size(); ++i) {
        bool inicio = true;
        for (char32_t& c : ps[i]) {
            c = inicio ? mayuscula(c) : minuscula(c);
            inicio = !esLetra(c);
        }
        Letras baja = ps[i];
        for (char32_t& c : baja)
            c = minuscula(c);
        if (i > 0 && kChicas.count(baja)) ps[i] = baja;
    }
    return unir(ps);
}

/// Los que casi siempre llevan tilde o eñe. Solo para avisar: hay familias que no la usan.
const std::map<std::string, std::string>& conTilde() {
    static const std::map<std::string, std::string> m = [] {
        std::map<std::string, std::string> r;
        for (const char* n : {"Pérez",        "González", "Rodríguez", "Martínez",        "Gómez",
                              "Fernández",    "López",    "Díaz",      "Sánchez",         "Ramírez",
                              "Álvarez",      "Giménez",  "Jiménez",   "Gutiérrez",       "Benítez",
                              "Suárez",       "Vázquez",  "Domínguez", "Hernández",       "García",
                              "Núñez",        "Muñoz",    "Peña",      "Ibáñez",          "Ordóñez",
                              "Yáñez",        "Cáceres",  "Cárdenas",  "Márquez",         "Méndez",
                              "Velázquez",    "Juárez",   "Chávez",    "Peralta Ramírez", "Rolón",
                              "Leguizamón",   "Farías",   "Ríos",      "Sofía",           "María",
                              "Lucía",        "José",     "Tomás",     "Nicolás",         "Sebastián",
                              "Julián",       "Andrés",   "Iván",      "Ramón",           "Raúl",
                              "Ángel",        "Ángeles",  "Mónica",    "Verónica",        "Belén",
                              "Rocío",        "Matías",   "Martín",    "Agustín",         "Joaquín",
                              "Valentín",     "Fermín",   "Simón",     "Damián",          "Adrián",
                              "Germán",       "César",    "Víctor",    "Héctor",          "Inés",
                              "Bárbara",      "Débora",   "Fabián",    "Hernán",          "Gastón",
                              "Esteban Raúl", "Anahí",    "Ámbar"}) {
            if (std::string(n).find(' ') == std::string::npos) r[clave(n)] = n;
        }
        return r;
    }();
    return m;
}

bool esNumero(const Letras& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char32_t c) {
        return (c >= U'0' && c <= U'9') || c == U'.' || c == U'-' || c == U'º' || c == U'°' || c == U')' ||
               c == U' ';
    });
}

// --- La lista -----------------------------------------------------------------------
std::string txt(const json& j, const char* k) {
    const auto it = j.find(k);
    if (it == j.end()) return {};
    if (it->is_string()) return it->get<std::string>();
    return it->is_number_integer() ? std::to_string(it->get<std::int64_t>()) : std::string();
}
std::int64_t num(const json& j, const char* k, std::int64_t d = 0) {
    const auto it = j.find(k);
    return it != j.end() && it->is_number() ? it->get<std::int64_t>() : d;
}
bool si(const json& j, const char* k, bool d = false) {
    const auto it = j.find(k);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : d;
}

struct Lugar {
    json* grupo = nullptr;
    std::size_t i = 0;
    json& persona() const { return (*grupo)["personas"][i]; }
    explicit operator bool() const { return grupo != nullptr; }
};
Lugar buscar(json& d, const std::string& id) {
    if (!id.empty())
        for (json& g : d["grupos"])
            for (std::size_t i = 0; i < g["personas"].size(); ++i)
                if (txt(g["personas"][i], "id") == id) return {&g, i};
    return {};
}
struct Visto {
    const json *grupo = nullptr, *persona = nullptr;
    explicit operator bool() const { return persona != nullptr; }
};
Visto ver(const json& d, const std::string& id) {
    if (!id.empty())
        for (const json& g : d["grupos"])
            for (const json& p : g["personas"])
                if (txt(p, "id") == id) return {&g, &p};
    return {};
}
json* grupoDe(json& d, const std::string& id) {
    for (json& g : d["grupos"])
        if (txt(g, "id") == id) return &g;
    return nullptr;
}
bool seLlaman(const json& g) { return txt(g, "clase") != "autoridades"; }

json persona(json& d, const Leido& l) {
    const std::int64_t n = num(d, "proximo", 1);
    d["proximo"] = n + 1;
    return {{"id", "p" + std::to_string(n)},
            {"nombre", l.nombre},
            {"apellido", l.apellido},
            {"mencion", l.mencion},
            {"pronunciacion", l.pronunciacion},
            {"nota", ""},
            {"imagen", ""},
            {"estado", "pendiente"},
            {"revisado", false},
            {"llamadoMs", 0},
            {"grabaSeg", -1},
            {"vivoSeg", -1},
            {"grabaArchivo", ""}};
}
json& nuevoGrupo(json& d, const std::string& titulo, const std::string& clase) {
    const std::int64_t n = num(d, "proximoGrupo", 1);
    d["proximoGrupo"] = n + 1;
    json g = {{"id", "g" + std::to_string(n)},
              {"titulo", titulo},
              {"clase", clase == "autoridades" ? clase : "egresados"},
              {"personas", json::array()}};
    // Las autoridades van primero: se las nombra al abrir.
    auto& gs = d["grupos"];
    if (clase == "autoridades") return *gs.insert(gs.begin(), g);
    gs.push_back(g);
    return gs.back();
}

/// Los que se llaman, en orden.
std::vector<const json*> fila(const json& d) {
    std::vector<const json*> out;
    for (const json& g : d["grupos"])
        if (seLlaman(g))
            for (const json& p : g["personas"])
                out.push_back(&p);
    return out;
}
/// Los que faltan, en el orden en que les toca: desde el último que se llamó para adelante y
/// después los que quedaron atrás (el que se salteó o llegó tarde).
std::vector<const json*> pendientes(const json& d) {
    const auto f = fila(d);
    const std::string desde = txt(d, "ultimo");
    std::size_t i = 0;
    for (std::size_t k = 0; k < f.size(); ++k)
        if (txt(*f[k], "id") == desde) i = k + 1;
    std::vector<const json*> out;
    for (std::size_t k = 0; k < f.size(); ++k)
        if (const json* p = f[(i + k) % f.size()]; txt(*p, "estado") == "pendiente") out.push_back(p);
    return out;
}

void llamar(json& d, const Lugar& l, const Momento& m) {
    json& p = l.persona();
    if (seLlaman(*l.grupo)) {
        // Volver a mostrar a alguien no le cambia el minuto: el del video es el primero.
        if (txt(p, "estado") != "llamado") {
            p["llamadoMs"] = m.ahoraMs;
            p["grabaSeg"] = m.grabaDesdeMs > 0 ? (m.ahoraMs - m.grabaDesdeMs) / 1000 : -1;
            p["vivoSeg"] = m.transmiteDesdeMs > 0 ? (m.ahoraMs - m.transmiteDesdeMs) / 1000 : -1;
            p["grabaArchivo"] = m.grabaDesdeMs > 0 ? m.grabaArchivo : "";
        }
        p["estado"] = "llamado";
        d["ultimo"] = p["id"];
    }
    d["actual"] = p["id"];
}
void sinLlamar(json& p) {
    p["estado"] = "pendiente";
    p["llamadoMs"] = 0;
    p["grabaSeg"] = p["vivoSeg"] = -1;
    p["grabaArchivo"] = "";
}

// --- Pegar --------------------------------------------------------------------------
/// Las mismas palabras en cualquier orden: «Pérez Juan» y «Juan Pérez» son uno.
std::string claveSinOrden(const std::string& n) {
    std::istringstream in(clave(n));
    std::vector<std::string> ps;
    for (std::string p; in >> p;)
        ps.push_back(p);
    std::sort(ps.begin(), ps.end());
    std::string s;
    for (const auto& p : ps)
        s += p + " ";
    return s;
}

/// Los que había en los grupos que se pegan, con el grupo del que salen: quien cambia de
/// curso también conserva lo suyo.
struct Habia {
    std::string grupo;
    json persona;
};

json* grupoTitulado(json& d, const std::string& titulo) {
    for (json& g : d["grupos"])
        if (clave(txt(g, "titulo")) == clave(titulo)) return &g;
    return nullptr;
}
/// Dónde va una lista pegada sin decir de qué grupo es: el que se eligió, el único que hay de
/// esa clase, o uno nuevo.
json* grupoParaPegar(json& d, const json& a) {
    if (!txt(a, "grupo").empty()) return grupoDe(d, txt(a, "grupo"));
    const bool autoridades = txt(a, "clase") == "autoridades";
    json* unico = nullptr;
    for (json& g : d["grupos"]) {
        if (seLlaman(g) == autoridades) continue;
        if (unico) return &nuevoGrupo(d, prolijo(txt(a, "titulo")), txt(a, "clase"));
        unico = &g;
    }
    const std::string titulo = prolijo(txt(a, "titulo"));
    if (unico && (titulo.empty() || clave(titulo) == clave(txt(*unico, "titulo")))) return unico;
    return &nuevoGrupo(d, titulo, txt(a, "clase"));
}

json pegar(json& d, const json& a, std::string& error) {
    const auto leidos = leer(txt(a, "texto"));
    json cambios = {{"nuevos", json::array()},
                    {"faltan", json::array()},
                    {"cambian", json::array()},
                    {"total", leidos.size()}};
    if (leidos.empty()) {
        error =
            traducir("oficio", "No encontré nombres. Pegá uno por renglón, o las columnas de la planilla.");
        return cambios;
    }
    // Cada lista con su grupo, en el orden en que aparecen.
    std::vector<std::pair<std::string, std::vector<Leido>>> listas; // id del grupo → sus nombres
    for (const Leido& l : leidos) {
        json* g = l.grupo.empty() ? grupoParaPegar(d, a) : grupoTitulado(d, l.grupo);
        if (!g && l.grupo.empty()) {
            error = traducir("oficio", "Ese grupo ya no está.");
            return cambios;
        }
        if (!g) g = &nuevoGrupo(d, l.grupo, txt(a, "clase"));
        const std::string id = txt(*g, "id");
        auto it = std::find_if(listas.begin(), listas.end(), [&](const auto& x) { return x.first == id; });
        if (it == listas.end()) it = listas.insert(listas.end(), {id, {}});
        it->second.push_back(l);
    }
    const bool sumar = txt(a, "modo") == "sumar";
    std::vector<Habia> habia;
    if (!sumar)
        for (const auto& [id, ls] : listas) {
            json& ps = (*grupoDe(d, id))["personas"];
            for (const json& p : ps)
                habia.push_back({id, p});
            ps = json::array();
        }
    const auto tomar = [&](const std::string& id, const auto& coincide) {
        auto it = std::find_if(habia.begin(), habia.end(),
                               [&](const Habia& h) { return h.grupo == id && coincide(h.persona); });
        if (it == habia.end())
            it =
                std::find_if(habia.begin(), habia.end(), [&](const Habia& h) { return coincide(h.persona); });
        json p;
        if (it != habia.end()) {
            p = it->persona;
            habia.erase(it);
        }
        return p;
    };
    // Primero los que están escritos igual, para que nadie se quede con lo de un tocayo.
    std::map<const Leido*, json> estaban;
    for (const auto& [id, ls] : listas)
        for (const Leido& l : ls)
            estaban[&l] = tomar(id, [&](const json& p) { return txt(p, "nombre") == l.nombre; });
    for (const auto& [id, ls] : listas)
        for (const Leido& l : ls) {
            json p = estaban[&l];
            if (p.is_null()) {
                const std::string k = claveSinOrden(l.nombre);
                p = tomar(id, [&](const json& x) { return claveSinOrden(txt(x, "nombre")) == k; });
            }
            if (p.is_null()) {
                p = persona(d, l);
                cambios["nuevos"].push_back(l.nombre);
            } else if (txt(p, "nombre") != l.nombre) {
                cambios["cambian"].push_back(
                    {{"de", txt(p, "nombre")}, {"a", l.nombre}, {"revisado", si(p, "revisado")}});
                p["nombre"] = l.nombre;
                p["revisado"] = false; // otra escritura: hay que volver a leerla
            }
            if (!l.apellido.empty()) p["apellido"] = l.apellido;
            if (!l.mencion.empty()) p["mencion"] = l.mencion;
            if (!l.pronunciacion.empty()) p["pronunciacion"] = l.pronunciacion;
            (*grupoDe(d, id))["personas"].push_back(p);
        }
    for (const Habia& h : habia) {
        // A quien ya se nombró no lo borra una planilla: su minuto está en el video.
        if (txt(h.persona, "estado") == "llamado")
            (*grupoDe(d, h.grupo))["personas"].push_back(h.persona);
        else
            cambios["faltan"].push_back(txt(h.persona, "nombre"));
    }
    return cambios;
}

// --- Archivos para la familia ---------------------------------------------------------
std::string celda(const std::string& s) {
    // Una celda que empieza así la planilla la toma como fórmula.
    std::string t = !s.empty() && std::string("=+-@").find(s[0]) != std::string::npos ? "'" + s : s;
    if (t.find_first_of(";\"\n") == std::string::npos) return t;
    std::string o = "\"";
    for (const char c : t)
        o += c == '"' ? "\"\"" : std::string(1, c);
    return o + "\"";
}
std::string hms(std::int64_t s) {
    char b[72];
    std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", static_cast<long long>(s / 3600),
                  static_cast<long long>(s / 60 % 60), static_cast<long long>(s % 60));
    return b;
}
/// En qué segundo del video publicado está esa persona (-1 = no se sabe).
std::int64_t segEnVideo(const json& d, const json& p) {
    const std::int64_t base = num(p, "vivoSeg", -1) >= 0 ? num(p, "vivoSeg") : num(p, "grabaSeg", -1);
    if (base < 0 || txt(p, "estado") != "llamado") return -1;
    return std::max<std::int64_t>(0, base + num(d["video"], "corre") - num(d["opciones"], "antesSeg", 8));
}
std::string enlace(const json& d, const json& p) {
    const std::string url = txt(d["video"], "url");
    const std::int64_t s = segEnVideo(d, p);
    if (url.empty() || s < 0) return {};
    if (url.find("youtu") == std::string::npos) return url;
    return url + (url.find('?') == std::string::npos ? "?t=" : "&t=") + std::to_string(s) + "s";
}

} // namespace

// --- Lo que se prueba suelto -----------------------------------------------------------
std::string clave(const std::string& s) {
    Letras out;
    for (const char32_t c : prolijo(aLetras(s))) {
        if (esLetra(c) || (c >= U'0' && c <= U'9'))
            out.push_back(sinTilde(c));
        else if (!out.empty() && out.back() != U' ' && c != U'\'' && c != 0x2019)
            out.push_back(U' ');
    }
    while (!out.empty() && out.back() == U' ')
        out.pop_back();
    return aTexto(out);
}

std::vector<Aviso> avisosDe(const std::string& nombre) {
    std::vector<Aviso> out;
    const Letras l = aLetras(nombre);
    const auto ps = palabras(l);
    const auto raro = [&](char32_t c) {
        return c == 0xFFFD || c == U'?' || c == U'_' || c == U'*' || c == U'|' || (c >= U'0' && c <= U'9') ||
               c < 0x20;
    };
    bool roto = std::any_of(l.begin(), l.end(), raro);
    // «PÃ©rez»: un archivo leído con otra codificación.
    for (std::size_t i = 0; i + 1 < l.size(); ++i)
        if ((l[i] == 0xC3 || l[i] == 0xC2) && l[i + 1] >= 0x80 && l[i + 1] <= 0xBF) roto = true;
    if (roto) out.push_back({"raro", ""});
    if (ps.size() < 2) out.push_back({"incompleto", ""});

    Letras base = l;
    bool mayus = false;
    for (const Letras& p : ps)
        mayus = mayus || todoMayusculas(p);
    const bool minus =
        !ps.empty() && std::all_of(l.begin(), l.end(), [](char32_t c) { return minuscula(c) == c; });
    if (mayus || minus) base = conMayusculaInicial(l);
    auto bs = palabras(base);
    bool tilde = false;
    for (Letras& p : bs) {
        const auto it = conTilde().find(clave(aTexto(p)));
        if (it == conTilde().end() || aLetras(it->second) == p) continue;
        // Solo si está sin ninguna tilde: «Ángel» y «Angél» no se tocan entre sí.
        Letras lisa = p;
        for (char32_t& c : lisa)
            c = sinTilde(c);
        Letras baja = p;
        for (char32_t& c : baja)
            c = minuscula(c);
        if (lisa != baja) continue;
        p = aLetras(it->second);
        tilde = true;
    }
    const std::string propuesta = aTexto(unir(bs));
    if (mayus || minus)
        out.push_back({"mayusculas", propuesta});
    else if (tilde)
        out.push_back({"tilde", propuesta});
    if (l.size() > 34) out.push_back({"largo", ""});
    return out;
}

std::vector<Leido> leer(const std::string& texto) {
    std::vector<Leido> out;
    std::vector<std::string> columnas; // qué es cada una, si hay encabezado
    std::string grupo;
    std::istringstream in(texto);
    for (std::string renglon; std::getline(in, renglon);) {
        if (prolijo(renglon).empty()) continue;
        const char sep = renglon.find('\t') != std::string::npos  ? '\t'
                         : renglon.find(';') != std::string::npos ? ';'
                                                                  : '\0';
        std::vector<std::string> cs;
        if (sep) {
            std::string c;
            bool comillas = false;
            for (const char x : renglon) {
                if (x == '"')
                    comillas = !comillas;
                else if (x == sep && !comillas) {
                    cs.push_back(prolijo(c));
                    c.clear();
                } else
                    c += x;
            }
            cs.push_back(prolijo(c));
        } else {
            cs.push_back(prolijo(renglon));
        }

        if (sep && columnas.empty()) {
            std::vector<std::string> que;
            bool hay = false;
            for (const auto& c : cs) {
                const std::string k = clave(c);
                const auto es = [&](std::initializer_list<const char*> v) {
                    return std::any_of(v.begin(), v.end(), [&](const char* x) { return k == x; });
                };
                que.push_back(
                    es({"apellido", "apellidos", "surname", "last name", "family name"}) ? "apellido"
                    : es({"nombre", "nombres", "name", "first name", "given name"})      ? "nombre"
                    : es({"apellido y nombre", "apellidos y nombres", "nombre y apellido", "nombre completo",
                          "full name", "alumno", "egresado", "student", "graduate"})
                        ? "completo"
                    : es({"mencion", "distincion", "cargo", "honors", "honours", "award", "title", "role"})
                        ? "mencion"
                    : es({"pronunciacion", "se dice", "como se dice", "pronunciation"}) ? "pronunciacion"
                    : es({"curso", "division", "grupo", "carrera", "seccion", "group", "class", "course",
                          "program"})
                        ? "grupo"
                        : "");
                hay = hay || !que.back().empty();
            }
            if (hay) {
                columnas = que;
                continue;
            }
        }

        Leido l;
        l.grupo = grupo;
        std::string completo;
        if (!columnas.empty()) {
            std::string nombre;
            for (std::size_t i = 0; i < cs.size() && i < columnas.size(); ++i) {
                const std::string& q = columnas[i];
                if (q == "apellido")
                    l.apellido = cs[i];
                else if (q == "nombre")
                    nombre = cs[i];
                else if (q == "completo")
                    completo = cs[i];
                else if (q == "mencion")
                    l.mencion = cs[i];
                else if (q == "pronunciacion")
                    l.pronunciacion = cs[i];
                else if (q == "grupo" && !cs[i].empty())
                    l.grupo = cs[i];
            }
            if (completo.empty() && !l.apellido.empty())
                l.nombre = prolijo(nombre + " " + l.apellido);
            else if (completo.empty())
                completo = nombre;
        } else {
            // Sin encabezado: el número de orden se saltea, la primera es el nombre y la segunda la mención.
            std::vector<std::string> v;
            for (const auto& c : cs)
                if (!c.empty() && !esNumero(aLetras(c))) v.push_back(c);
            if (v.empty()) continue;
            completo = v[0];
            if (v.size() > 1) l.mencion = v[1];
        }

        if (!completo.empty()) {
            // «12. Ana Paz», «12) Ana Paz», «- Ana Paz»
            Letras c = aLetras(completo);
            std::size_t i = 0;
            while (i < c.size() && c[i] >= U'0' && c[i] <= U'9')
                ++i;
            if (i > 0 && i < c.size()) {
                if (c[i] == U'.' || c[i] == U')' || c[i] == U'-')
                    ++i;
                else if (c[i] != U' ')
                    i = 0;
            } else if (i == 0 && (c[0] == U'-' || c[0] == 0x2022 || c[0] == U'*')) {
                i = 1;
            }
            c = prolijo(c.substr(i));
            // «6.º A:» o «# 6.º A» solo en su renglón es el título de un grupo.
            const std::string entero = prolijo(completo);
            if (!sep && (entero.back() == ':' || entero[0] == '#')) {
                std::string t = entero[0] == '#' ? entero.substr(entero.find_first_not_of('#'))
                                                 : entero.substr(0, entero.size() - 1);
                grupo = prolijo(t);
                continue;
            }
            const std::size_t coma = c.find(U',');
            const auto ps = palabras(c);
            std::size_t altas = 0;
            while (altas < ps.size() && todoMayusculas(ps[altas]))
                ++altas;
            if (coma != Letras::npos) {
                l.apellido = aTexto(prolijo(c.substr(0, coma)));
                l.nombre = prolijo(aTexto(c.substr(coma + 1)) + " " + l.apellido);
            } else if (altas > 0 && altas < ps.size() && !todoMayusculas(ps.back())) { // «PÉREZ LUNA Juan»
                l.apellido = aTexto(unir(ps, 0, altas));
                l.nombre = aTexto(unir(ps, altas)) + " " + l.apellido;
            } else {
                l.nombre = aTexto(c);
                altas = 0;
                while (altas < ps.size() && todoMayusculas(ps[ps.size() - 1 - altas]))
                    ++altas;
                if (altas > 0 && altas < ps.size())
                    l.apellido = aTexto(unir(ps, ps.size() - altas)); // «Juan PÉREZ LUNA»
            }
        }
        if (!prolijo(l.nombre).empty()) out.push_back(l);
    }
    return out;
}

namespace {

/// Lo que lee el locutor: quién está en pantalla y quiénes siguen, con cómo se dice cada uno.
std::string lectura(const json& d) {
    const auto renglon = [&](const json& p, bool todo) {
        std::string s = txt(p, "nombre");
        if (!txt(p, "pronunciacion").empty()) s += "\n[" + txt(p, "pronunciacion") + "]";
        if (todo && !txt(p, "mencion").empty()) s += "\n" + txt(p, "mencion");
        return s;
    };
    std::string t;
    const Visto x = ver(d, txt(d, "actual"));
    if (x) t += traducir("oficio", "EN PANTALLA") + "\n" + renglon(*x.persona, true) + "\n\n";
    const auto ps = pendientes(d);
    std::string grupo;
    for (std::size_t i = 0; i < ps.size() && i < 4; ++i) {
        const Visto p = ver(d, txt(*ps[i], "id"));
        if (i == 0) t += traducir("oficio", "SIGUE") + "\n";
        if (i == 1) t += traducir("oficio", "DESPUÉS") + "\n";
        // Cambia el curso: el locutor lo tiene que anunciar.
        const std::string g = txt(*p.grupo, "id");
        const std::string antes = i == 0 ? [&] {
            const Visto u = ver(d, txt(d, "ultimo"));
            return u ? txt(*u.grupo, "id") : std::string();
        }()
                                         : grupo;
        if (g != antes && !txt(*p.grupo, "titulo").empty()) t += "— " + txt(*p.grupo, "titulo") + " —\n";
        grupo = g;
        t += renglon(*ps[i], i == 0) + "\n" + (i == 0 ? "\n" : "");
    }
    if (ps.empty() && !fila(d).empty()) t += traducir("oficio", "No queda nadie por nombrar.") + "\n";
    while (!t.empty() && t.back() == '\n')
        t.pop_back();
    return t;
}

/// La parte de la grabación de cada uno, para separar su video: hasta que se nombra a quien sigue.
json cortes(const json& d) {
    const std::int64_t antes = num(d["opciones"], "antesSeg", 8);
    const std::int64_t largo = num(d["opciones"], "segundosPorNombre", 40) + 20;
    std::vector<std::pair<const json*, const json*>> l; // persona, grupo
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (seLlaman(g) && !txt(p, "grabaArchivo").empty()) l.emplace_back(&p, &g);
    std::stable_sort(l.begin(), l.end(), [](const auto& x, const auto& y) {
        return num(*x.first, "llamadoMs") < num(*y.first, "llamadoMs");
    });
    const auto trasSinPermiso = [&l](std::size_t i) {
        return i > 0 && txt(*l[i - 1].first, "imagen") == "no" &&
               txt(*l[i - 1].first, "grabaArchivo") == txt(*l[i].first, "grabaArchivo");
    };
    json salida = json::array();
    for (std::size_t i = 0; i < l.size(); ++i) {
        const json& p = *l[i].first;
        const std::int64_t desde = num(p, "grabaSeg");
        // Con una pausa larga en el medio, o si es el último, un rato más y listo.
        std::int64_t hasta = desde + 2 * largo;
        if (i + 1 == l.size() || txt(*l[i + 1].first, "grabaArchivo") != txt(p, "grabaArchivo"))
            hasta = desde + largo;
        else
            hasta = std::min(hasta, num(*l[i + 1].first, "grabaSeg"));
        salida.push_back({{"id", p["id"]},
                          {"nombre", p["nombre"]},
                          {"grupo", (*l[i].second)["titulo"]},
                          {"imagen", p["imagen"]},
                          {"archivo", p["grabaArchivo"]},
                          {"nombrado", desde},
                          // Quien pasó antes y no tiene permiso de imagen no puede quedar en el video de otro.
                          {"desde", trasSinPermiso(i) ? desde : std::max<std::int64_t>(0, desde - antes)},
                          {"hasta", hasta}});
    }
    return salida;
}

/// Cómo se ve el mural: lo mismo para la escena (assets/graficos/mural-egresados) y para la página.
json mural(const json& d) {
    const json& o = d["opciones"];
    const std::string tema = txt(o, "muralTema");
    return {{"titulo", txt(o, "muralTitulo")},
            {"tema", tema.empty() ? "igual" : tema},
            {"quienes", txt(o, "muralQuienes") == "todos" ? "todos" : "nombrados"},
            {"grupo", txt(o, "muralGrupo")},
            {"columnas", num(o, "muralColumnas")}};
}

/// Lo que ve quien opera: cada persona con sus avisos, quién va y quiénes siguen.
json delOperador(const json& d) {
    std::map<std::string, int> veces;
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            ++veces[claveSinOrden(txt(p, "nombre"))];
    int van = 0, total = 0, ausentes = 0, conAviso = 0, sinRevisar = 0, sinImagen = 0;
    json salida = {{"grupos", json::array()},
                   {"opciones", d["opciones"]},
                   {"video", d["video"]},
                   {"ensayo", !d["ensayo"].is_null()},
                   {"atril", si(d, "atril")},
                   {"cambios", d["cambios"]}};
    std::map<std::string, json> porId;
    for (const json& g : d["grupos"]) {
        json gg = {{"id", g["id"]},
                   {"titulo", txt(g, "titulo")},
                   {"clase", txt(g, "clase")},
                   {"personas", json::array()}};
        int n = 0;
        for (const json& p : g["personas"]) {
            json v = p;
            v["n"] = ++n;
            v["seLlama"] = seLlaman(g);
            v["grupo"] = txt(g, "titulo");
            v["avisos"] = json::array();
            for (const Aviso& a : avisosDe(txt(p, "nombre"))) {
                // Una tilde que alguien ya leyó y dejó así está bien así.
                if (si(p, "revisado") && a.tipo != "raro" && a.tipo != "largo") continue;
                v["avisos"].push_back({{"tipo", a.tipo}, {"propone", a.propone}});
            }
            if (veces[claveSinOrden(txt(p, "nombre"))] > 1 && seLlaman(g))
                v["avisos"].push_back({{"tipo", "repetido"}, {"propone", ""}});
            v["seg"] = segEnVideo(d, p);
            v["enlace"] = enlace(d, p);
            if (seLlaman(g)) {
                ++total;
                van += txt(p, "estado") == "llamado";
                ausentes += txt(p, "estado") == "ausente";
                sinImagen += txt(p, "imagen") == "no";
            }
            conAviso += !v["avisos"].empty();
            sinRevisar += !si(p, "revisado");
            porId[txt(p, "id")] = v;
            gg["personas"].push_back(v);
        }
        salida["grupos"].push_back(gg);
    }
    const auto ps = pendientes(d);
    salida["actual"] = porId.count(txt(d, "actual")) ? porId[txt(d, "actual")] : json(nullptr);
    salida["siguiente"] = ps.empty() ? json(nullptr) : porId[txt(*ps[0], "id")];
    salida["despues"] = json::array();
    for (std::size_t i = 1; i < ps.size() && i < 5; ++i)
        salida["despues"].push_back(porId[txt(*ps[i], "id")]);
    salida["van"] = van;
    salida["total"] = total;
    salida["ausentes"] = ausentes;
    salida["conAviso"] = conAviso;
    salida["sinRevisar"] = sinRevisar;
    salida["sinImagen"] = sinImagen;
    salida["faltanSeg"] = static_cast<std::int64_t>(ps.size()) * num(d["opciones"], "segundosPorNombre", 40);
    salida["lectura"] = lectura(d);
    salida["cortes"] = cortes(d);
    salida["mural"] = mural(d);
    return salida;
}

/// Lo que ve la familia. Los nombres salen según `publicar` y nunca los de quien no dio permiso de
/// imagen. Un ausente sale como pendiente: que alguien faltó no se publica.
json publica(const json& d) {
    const bool ensayo = !d["ensayo"].is_null();
    const std::string como = txt(d["opciones"], "publicar");
    std::map<std::string, int> faltan;
    int k = 0;
    if (!ensayo)
        for (const json* p : pendientes(d))
            faltan[txt(*p, "id")] = ++k;
    else
        for (const json* p : fila(d))
            faltan[txt(*p, "id")] = ++k;
    json grupos = json::array();
    int total = 0, van = 0;
    for (const json& g : d["grupos"]) {
        if (!seLlaman(g)) continue;
        json gg = {{"id", g["id"]}, {"titulo", txt(g, "titulo")}, {"personas", json::array()}};
        for (const json& p : g["personas"]) {
            const bool ya = !ensayo && txt(p, "estado") == "llamado";
            std::string nombre;
            if (txt(p, "imagen") != "no" && (como == "completo" || como == "inicial")) {
                nombre = txt(p, "nombre");
                if (como == "inicial") {
                    const auto ps = palabras(aLetras(nombre));
                    // El apellido, si se sabe cuál es; si no, la última palabra.
                    const auto as = palabras(aLetras(txt(p, "apellido")));
                    const Letras ap = !as.empty() ? as[0] : ps.size() > 1 ? ps.back() : Letras();
                    nombre = ps.empty()
                                 ? ""
                                 : aTexto(ps[0]) +
                                       (ap.empty() ? "" : " " + aTexto(Letras(1, mayuscula(ap[0]))) + ".");
                }
            }
            const auto f = faltan.find(txt(p, "id"));
            gg["personas"].push_back(
                {{"id", p["id"]},
                 {"nombre", nombre},
                 {"mencion", nombre.empty() ? "" : txt(p, "mencion")},
                 {"estado", ya ? "llamado" : "pendiente"},
                 // Un ausente va como el último: decir otra cosa sería publicar que faltó.
                 {"faltan", ya                  ? 0
                            : f == faltan.end() ? k + 1
                                                : f->second},
                 {"seg", ya && !nombre.empty() ? segEnVideo(d, p) : -1}});
            ++total;
            van += ya;
        }
        grupos.push_back(gg);
    }
    const Visto x = ver(d, txt(d, "actual"));
    return {{"grupos", grupos},
            {"actual", !ensayo && x && seLlaman(*x.grupo) ? json(txt(d, "actual")) : json(nullptr)},
            {"total", total},
            {"van", van},
            {"segundosPorNombre", num(d["opciones"], "segundosPorNombre", 40)},
            {"mural", mural(d)},
            {"video", txt(d["video"], "url")}};
}

// --- El oficio -----------------------------------------------------------------------------
json vacio() {
    return {{"grupos", json::array()},
            {"proximo", 1},
            {"proximoGrupo", 1},
            {"actual", ""},
            {"ultimo", ""},
            {"ensayo", nullptr},
            {"atril", false},
            {"cambios", nullptr},
            {"video", {{"url", ""}, {"corre", 0}}},
            {"opciones",
             {{"publicar", "nada"},
              {"segundosPorNombre", 40},
              {"escenaEntrega", ""},
              {"escenaSinImagen", ""},
              {"pagina", ""},
              {"locutor", true},
              {"antesSeg", 8}}}};
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    const auto noEsta = [] { return traducir("oficio", "Esa persona ya no está en la lista."); };
    const auto sinGrupo = [] { return traducir("oficio", "Ese grupo ya no está."); };
    const Lugar l = buscar(d, txt(a, "id"));
    d["cambios"] = nullptr; // lo que dijo la acción de antes

    if (accion == "pegar" || accion == "comparar") {
        json otra = d;
        std::string error;
        const json cambios = pegar(otra, a, error);
        if (!error.empty()) return error;
        if (accion == "pegar") d = std::move(otra);
        d["cambios"] = cambios;
        if (!buscar(d, txt(d, "actual"))) d["actual"] = "";
    } else if (accion == "agregar") {
        Leido n;
        n.nombre = prolijo(txt(a, "nombre"));
        n.mencion = prolijo(txt(a, "mencion"));
        n.pronunciacion = prolijo(txt(a, "pronunciacion"));
        if (n.nombre.empty()) return traducir("oficio", "Falta el nombre.");
        const std::string vecino = txt(a, a.contains("antesDe") ? "antesDe" : "despuesDe");
        const std::string vecinoGrupo = [&] {
            const Lugar v = buscar(d, vecino);
            return v ? txt(*v.grupo, "id") : std::string();
        }();
        if (!vecino.empty() && vecinoGrupo.empty()) return noEsta();
        if (!txt(a, "grupo").empty() && !grupoDe(d, txt(a, "grupo"))) return sinGrupo();
        json p = persona(d, n);
        p["nota"] = prolijo(txt(a, "nota"));
        if (txt(a, "imagen") == "si" || txt(a, "imagen") == "no") p["imagen"] = txt(a, "imagen");
        if (const Lugar v = buscar(d, vecino)) {
            auto& ps = (*v.grupo)["personas"];
            ps.insert(ps.begin() + static_cast<std::ptrdiff_t>(v.i + (a.contains("antesDe") ? 0 : 1)), p);
        } else {
            json* g = grupoDe(d, txt(a, "grupo"));
            if (!g)
                for (json& x : d["grupos"])
                    if (seLlaman(x)) g = &x;
            if (!g) g = &nuevoGrupo(d, "", "");
            (*g)["personas"].push_back(p);
        }
    } else if (accion == "editar" || accion == "aceptar") {
        if (!l) return noEsta();
        json& p = l.persona();
        json cambios = a;
        if (accion == "aceptar") {
            cambios = json::object();
            for (const Aviso& av : avisosDe(txt(p, "nombre")))
                if (!av.propone.empty()) cambios["nombre"] = av.propone;
            if (cambios.empty()) return traducir("oficio", "Ese nombre no tiene ninguna propuesta.");
        }
        if (cambios.contains("nombre")) {
            const std::string n = prolijo(txt(cambios, "nombre"));
            if (n.empty()) return traducir("oficio", "Falta el nombre.");
            // Quien lo corrige lo está leyendo; aceptar una propuesta no alcanza para darlo por leído.
            if (n != txt(p, "nombre")) p["revisado"] = false;
            p["nombre"] = n;
            // El apellido que se sabía deja de valer si ya no está en el nombre.
            if ((" " + clave(n) + " ").find(" " + clave(txt(p, "apellido")) + " ") == std::string::npos)
                p["apellido"] = "";
        }
        for (const char* k : {"mencion", "pronunciacion", "nota", "apellido"})
            if (cambios.contains(k)) p[k] = prolijo(txt(cambios, k));
        if (cambios.contains("imagen")) {
            const std::string v = txt(cambios, "imagen");
            p["imagen"] = v == "si" || v == "no" ? v : "";
        }
    } else if (accion == "revisar") {
        const bool v = si(a, "si", true);
        if (a.contains("id")) {
            if (!l) return noEsta();
            l.persona()["revisado"] = v;
        } else {
            for (json& g : d["grupos"])
                if (txt(a, "grupo").empty() || txt(a, "grupo") == txt(g, "id"))
                    for (json& p : g["personas"])
                        p["revisado"] = v;
        }
    } else if (accion == "quitar") {
        if (!l) return noEsta();
        if (txt(d, "actual") == txt(a, "id")) d["actual"] = "";
        if (txt(d, "ultimo") == txt(a, "id")) { // el orden sigue desde el de antes
            const auto f = fila(d);
            std::string antes;
            for (const json* p : f) {
                if (txt(*p, "id") == txt(a, "id")) break;
                antes = txt(*p, "id");
            }
            d["ultimo"] = antes;
        }
        (*l.grupo)["personas"].erase(l.i);
    } else if (accion == "mover") {
        if (!l) return noEsta();
        json* destino = a.contains("grupo") ? grupoDe(d, txt(a, "grupo")) : l.grupo;
        if (!destino) return sinGrupo();
        const json p = l.persona();
        const auto antes = static_cast<std::int64_t>(l.i);
        (*l.grupo)["personas"].erase(l.i);
        auto& ps = (*destino)["personas"];
        const auto n = static_cast<std::int64_t>(ps.size());
        const std::int64_t lugar = a.contains("lugar")  ? num(a, "lugar")
                                   : destino == l.grupo ? antes + num(a, "paso")
                                                        : n;
        ps.insert(ps.begin() + static_cast<std::ptrdiff_t>(std::clamp<std::int64_t>(lugar, 0, n)), p);
    } else if (accion == "ordenar") {
        json* g = grupoDe(d, txt(a, "grupo"));
        if (!g) return sinGrupo();
        const auto por = [](const json& p) {
            const std::string nombre = txt(p, "nombre");
            if (!txt(p, "apellido").empty()) return clave(txt(p, "apellido")) + "\x01" + clave(nombre);
            const auto ps = palabras(aLetras(nombre));
            return clave(ps.empty() ? "" : aTexto(ps.back())) + "\x01" + clave(nombre);
        };
        std::vector<json> ps((*g)["personas"].begin(), (*g)["personas"].end());
        json supuestos = json::array(); // los que se ordenaron por la última palabra
        for (const json& p : ps)
            if (txt(p, "apellido").empty() && palabras(aLetras(txt(p, "nombre"))).size() > 2)
                supuestos.push_back(txt(p, "nombre"));
        std::stable_sort(ps.begin(), ps.end(), [&](const json& x, const json& y) { return por(x) < por(y); });
        (*g)["personas"] = ps;
        d["cambios"] = {{"supuestos", supuestos}};
    } else if (accion == "grupo") {
        if (a.contains("id")) {
            json* g = grupoDe(d, txt(a, "id"));
            if (!g) return sinGrupo();
            if (a.contains("titulo")) (*g)["titulo"] = prolijo(txt(a, "titulo"));
            if (a.contains("clase"))
                (*g)["clase"] = txt(a, "clase") == "autoridades" ? "autoridades" : "egresados";
            if (a.contains("lugar")) {
                auto& gs = d["grupos"];
                const json copia = *g;
                gs.erase(static_cast<std::size_t>(g - &gs[0]));
                gs.insert(gs.begin() + static_cast<std::ptrdiff_t>(std::clamp<std::int64_t>(
                                           num(a, "lugar"), 0, static_cast<std::int64_t>(gs.size()))),
                          copia);
            }
        } else {
            nuevoGrupo(d, prolijo(txt(a, "titulo")), txt(a, "clase"));
        }
    } else if (accion == "quitar_grupo") {
        json* g = grupoDe(d, txt(a, "id"));
        if (!g) return sinGrupo();
        for (const json& p : (*g)["personas"])
            if (txt(p, "id") == txt(d, "actual")) {
                d["actual"] = "";
                break;
            }
        d["grupos"].erase(static_cast<std::size_t>(g - &d["grupos"][0]));
    } else if (accion == "atril") {
        d["atril"] = si(a, "si", true);
    } else if (accion == "siguiente") {
        d["atril"] = true;
        const auto ps = pendientes(d);
        if (!ps.empty())
            llamar(d, buscar(d, txt(*ps[0], "id")), m);
        else if (txt(d, "actual").empty())
            return traducir("oficio", "Ya se nombró a todos.");
        else
            d["actual"] = "";
    } else if (accion == "llamar") {
        if (!l) return noEsta();
        llamar(d, l, m);
    } else if (accion == "anterior") {
        // Se apretó de más: el que está vuelve a estar pendiente y se muestra al de antes.
        const Lugar x = buscar(d, txt(d, "ultimo"));
        if (!x) return traducir("oficio", "Todavía no se nombró a nadie.");
        const std::int64_t este = num(x.persona(), "llamadoMs");
        std::string antes;
        std::int64_t cuando = -1;
        for (const json* p : fila(d)) {
            const std::int64_t ms = num(*p, "llamadoMs");
            if (txt(*p, "estado") == "llamado" && txt(*p, "id") != txt(x.persona(), "id") && ms <= este &&
                ms >= cuando) {
                cuando = ms;
                antes = txt(*p, "id");
            }
        }
        sinLlamar(x.persona());
        if (const Lugar y = buscar(d, antes)) {
            llamar(d, y, m);
        } else {
            d["ultimo"] = "";
            d["actual"] = "";
        }
    } else if (accion == "ocultar") {
        d["actual"] = "";
    } else if (accion == "ausente") {
        const Lugar x = a.contains("id") ? l : buscar(d, txt(d, "actual"));
        if (!x) return a.contains("id") ? noEsta() : traducir("oficio", "No hay ningún nombre en pantalla.");
        json& p = x.persona();
        sinLlamar(p);
        p["estado"] = "ausente";
        if (txt(d, "actual") == txt(p, "id")) d["actual"] = "";
    } else if (accion == "llego") {
        if (!l) return noEsta();
        json p = l.persona();
        sinLlamar(p);
        const std::string gid = txt(*l.grupo, "id");
        (*l.grupo)["personas"].erase(l.i);
        const Lugar u = txt(a, "cuando") == "ahora" ? buscar(d, txt(d, "ultimo")) : Lugar{};
        if (u) {
            auto& ps = (*u.grupo)["personas"];
            ps.insert(ps.begin() + static_cast<std::ptrdiff_t>(u.i + 1), p);
        } else {
            auto& ps = (*grupoDe(d, gid))["personas"];
            if (txt(a, "cuando") == "ahora")
                ps.insert(ps.begin(), p);
            else
                ps.push_back(p);
        }
    } else if (accion == "ensayo") {
        if (si(a, "si", true)) {
            if (d["ensayo"].is_null()) {
                json antes = {{"ultimo", d["ultimo"]}, {"estados", json::object()}};
                for (json& g : d["grupos"])
                    for (json& p : g["personas"]) {
                        antes["estados"][txt(p, "id")] = {p["estado"], p["llamadoMs"], p["grabaSeg"],
                                                          p["vivoSeg"], txt(p, "grabaArchivo")};
                        sinLlamar(p);
                    }
                d["ultimo"] = "";
                d["ensayo"] = antes;
            }
        } else if (!d["ensayo"].is_null()) {
            const json antes = d["ensayo"];
            for (json& g : d["grupos"])
                for (json& p : g["personas"]) {
                    sinLlamar(p);
                    const auto it = antes["estados"].find(txt(p, "id"));
                    if (it == antes["estados"].end()) continue;
                    p["estado"] = (*it)[0];
                    p["llamadoMs"] = (*it)[1];
                    p["grabaSeg"] = (*it)[2];
                    p["vivoSeg"] = (*it)[3];
                    p["grabaArchivo"] = it->size() > 4 ? (*it)[4] : json("");
                }
            d["ultimo"] = antes["ultimo"];
            d["ensayo"] = nullptr;
        }
        d["actual"] = "";
    } else if (accion == "reiniciar") {
        for (json& g : d["grupos"])
            for (json& p : g["personas"])
                sinLlamar(p);
        d["ultimo"] = "";
        d["ensayo"] = nullptr;
        d["actual"] = "";
        d["atril"] = false;
    } else if (accion == "video") {
        if (a.contains("url")) d["video"]["url"] = prolijo(txt(a, "url"));
        if (a.contains("id")) {
            if (!l) return noEsta();
            const json& p = l.persona();
            const std::int64_t base = num(p, "vivoSeg", -1) >= 0 ? num(p, "vivoSeg") : num(p, "grabaSeg", -1);
            if (base < 0)
                return traducir("oficio",
                                "De esa persona no quedó el minuto: no se estaba grabando ni transmitiendo.");
            d["video"]["corre"] = num(a, "seg") - base;
        }
    } else if (accion == "opciones") {
        json& o = d["opciones"];
        if (a.contains("publicar")) {
            const std::string v = txt(a, "publicar");
            if (v != "nada" && v != "inicial" && v != "completo")
                return traducir("oficio", "publicar: nada, inicial o completo.");
            o["publicar"] = v;
        }
        for (const char* k : {"escenaEntrega", "escenaSinImagen", "pagina"})
            if (a.contains(k)) o[k] = prolijo(txt(a, k));
        if (a.contains("segundosPorNombre"))
            o["segundosPorNombre"] = std::clamp<std::int64_t>(num(a, "segundosPorNombre"), 5, 600);
        if (a.contains("antesSeg")) o["antesSeg"] = std::clamp<std::int64_t>(num(a, "antesSeg"), 0, 60);
        if (a.contains("locutor")) o["locutor"] = si(a, "locutor", true);
    } else if (accion == "mural") {
        json& o = d["opciones"];
        if (a.contains("tema")) {
            const std::string v = txt(a, "tema");
            if (v != "igual" && v != "patio" && v != "otono" && v != "primavera" && v != "gala")
                return traducir("oficio", "tema: igual, patio, otono, primavera o gala.");
            o["muralTema"] = v;
        }
        if (a.contains("quienes")) o["muralQuienes"] = txt(a, "quienes") == "todos" ? "todos" : "nombrados";
        if (a.contains("titulo")) o["muralTitulo"] = prolijo(txt(a, "titulo"));
        if (a.contains("columnas")) o["muralColumnas"] = std::clamp<std::int64_t>(num(a, "columnas"), 0, 8);
        if (a.contains("grupo")) {
            const std::string v = txt(a, "grupo");
            if (!v.empty() && std::none_of(d["grupos"].begin(), d["grupos"].end(),
                                           [&](const json& g) { return seLlaman(g) && txt(g, "id") == v; }))
                return traducir("oficio", "Ese grupo no está.");
            o["muralGrupo"] = v;
        }
    } else {
        return noConozco(accion);
    }
    return {};
}

json archivo(const json& d, const std::string& cual, const Momento&) {
    if (cual == "planilla") {
        std::string t = "\xEF\xBB\xBF";
        for (const std::string& x :
             {traducir("oficio", "Grupo"), traducir("oficio", "Nº"),
              traducir("oficio", "Nombre como va a salir en pantalla"), traducir("oficio", "Cómo se dice"),
              traducir("oficio", "Mención"), traducir("oficio", "¿Está bien escrito? Firma")})
            t += celda(x) + ";";
        t += "\r\n";
        for (const json& g : d["grupos"]) {
            int n = 0;
            for (const json& p : g["personas"])
                t += celda(txt(g, "titulo")) + ";" + std::to_string(++n) + ";" + celda(txt(p, "nombre")) +
                     ";" + celda(txt(p, "pronunciacion")) + ";" + celda(txt(p, "mencion")) + ";;\r\n";
        }
        return {{"nombre", traducir("oficio", "Nombres para revisar") + ".csv"}, {"texto", t}};
    }
    if (cual == "minutos") {
        std::string t = "\xEF\xBB\xBF";
        for (const std::string& x :
             {traducir("oficio", "Grupo"), traducir("oficio", "Nombre"),
              traducir("oficio", "Minuto en la grabación"), traducir("oficio", "Minuto en el video"),
              traducir("oficio", "Enlace")})
            t += celda(x) + ";";
        t += "\r\n";
        int n = 0;
        for (const json& g : d["grupos"])
            for (const json& p : g["personas"]) {
                if (txt(p, "estado") != "llamado") continue;
                ++n;
                const std::int64_t gr = num(p, "grabaSeg", -1), v = segEnVideo(d, p);
                t += celda(txt(g, "titulo")) + ";" + celda(txt(p, "nombre")) + ";" + (gr < 0 ? "" : hms(gr)) +
                     ";" + (v < 0 ? "" : hms(v)) + ";" + celda(enlace(d, p)) + ";\r\n";
            }
        if (n == 0) return nullptr;
        return {{"nombre", traducir("oficio", "Minuto de cada egresado") + ".csv"}, {"texto", t}};
    }
    if (cual == "enlaces") {
        const std::string pagina = txt(d["opciones"], "pagina");
        if (pagina.empty()) return nullptr;
        std::string t = "\xEF\xBB\xBF";
        for (const std::string& x : {traducir("oficio", "Grupo"), traducir("oficio", "Nombre"),
                                     traducir("oficio", "Enlace para su familia")})
            t += celda(x) + ";";
        t += "\r\n";
        for (const json& g : d["grupos"])
            if (seLlaman(g))
                for (const json& p : g["personas"])
                    t += celda(txt(g, "titulo")) + ";" + celda(txt(p, "nombre")) + ";" +
                         celda(pagina + (pagina.find('#') == std::string::npos ? "#p=" : "&p=") +
                               txt(p, "id")) +
                         ";\r\n";
        return {{"nombre", traducir("oficio", "Enlace de cada familia") + ".csv"}, {"texto", t}};
    }
    return nullptr;
}

json vista(const json& d, const Momento& m) {
    json v = publica(d);
    v["privado"] = delOperador(d);
    v["privado"]["tema"] = m.tema;
    return v;
}

json rotulos(const json& v) {
    const json &pr = v["privado"], &p = pr["actual"];
    json r = json::array();
    if (p.is_object()) {
        const std::string abajo = txt(p, "mencion").empty() ? txt(p, "grupo") : txt(p, "mencion");
        // Sin permiso de imagen se ve el plano general mientras pasa.
        const std::string escena =
            si(p, "seLlama")
                ? txt(pr["opciones"], txt(p, "imagen") == "no" ? "escenaSinImagen" : "escenaEntrega")
                : "";
        if (!escena.empty()) r.push_back({{"escena", escena}, {"para", p["id"]}});
        r.push_back({{"grafico", "zocalo"}, {"valores", {{"nombre", p["nombre"]}, {"cargo", abajo}}}});
    } else {
        r.push_back({{"ocultar", "zocalo"}});
    }
    // El mural se dibuja solo si una escena lo tiene. En un ensayo también: es para verlo.
    if (num(pr, "total") > 0) {
        json personas = json::array();
        for (const json& g : pr["grupos"])
            for (const json& q : g["personas"])
                if (si(q, "seLlama"))
                    personas.push_back({{"n", q["nombre"]}, {"g", g["id"]}, {"t", g["titulo"]},
                                        {"ya", txt(q, "estado") == "llamado"}, {"id", q["id"]}});
        json valores = pr["mural"];
        if (txt(valores, "tema") == "igual") valores["tema"] = txt(pr, "tema");
        valores["columnas"] = std::to_string(num(valores, "columnas"));
        valores["personas"] = personas.dump(-1, ' ', false, json::error_handler_t::replace);
        valores["actual"] = p.is_object() && si(p, "seLlama") ? txt(p, "id") : "";
        r.push_back({{"grafico", "mural-egresados"}, {"valores", valores}});
    }
    // El locutor lee siempre lo mismo que se ve. Hasta que se lo pasan, el atril tiene sus palabras de apertura.
    if (si(pr["opciones"], "locutor", true) && si(pr, "atril") && num(pr, "total") > 0)
        r.push_back({{"prompter", pr["lectura"]}, {"titulo", traducir("oficio", "Los nombres")}});
    return r;
}

json acciones() {
    return {
        {"pegar", "texto: un nombre por renglón o las columnas de una planilla (apellido, nombre, curso, "
                  "mención, pronunciación); "
                  "«6.º A:» solo en su renglón empieza un grupo. Pone la lista al día sin perder lo de quien "
                  "ya estaba. "
                  "Opcional: grupo (id), titulo, clase (egresados|autoridades), modo (actualizar|sumar)"},
        {"comparar", "texto, grupo: dice en `cambios` quién entra, quién sale y a quién le cambia la "
                     "escritura, sin tocar nada"},
        {"agregar",
         "nombre; opcional: grupo, mencion, pronunciacion, nota, imagen (si|no), antesDe o despuesDe (id)"},
        {"editar", "id y lo que cambia: nombre, apellido, mencion, pronunciacion, nota (no sale al aire), "
                   "imagen (si|no)"},
        {"aceptar", "id: deja el nombre como lo propone su aviso. Solo si una persona lo confirmó"},
        {"revisar", "id o grupo (sin nada, todos), si: alguien de la institución lo leyó y está bien"},
        {"quitar", "id"},
        {"mover", "id y lugar (desde 0) o paso (-1, 1); grupo para pasarlo a otro"},
        {"ordenar", "grupo: por apellido. En `cambios.supuestos`, de quiénes no se sabía cuál es"},
        {"grupo", "titulo, clase; con id lo cambia, con lugar lo mueve"},
        {"quitar_grupo", "id"},
        {"atril", "si: pasa los nombres al teleprompter del locutor antes del primero (después van solos)"},
        {"siguiente", "nombra al que toca y lo pone en pantalla"},
        {"anterior", "se apretó de más: vuelve al de antes"},
        {"ocultar", "saca el nombre de la pantalla"},
        {"llamar", "id"},
        {"ausente", "id (sin id, el que está en pantalla): lo saltea"},
        {"llego", "id, cuando (ahora|final)"},
        {"ensayo", "si: al terminar, todo vuelve a como estaba"},
        {"reiniciar", "nadie nombrado todavía"},
        {"video", "url del video publicado; id y seg (en qué segundo aparece esa persona) corrigen el minuto "
                  "de todos"},
        {"mural", "cómo se ve el mural de egresados, en la escena y en la página: titulo, tema (igual al elegido, "
                  "patio, otono, primavera o gala), quienes (nombrados: se van sumando; todos: los que faltan, "
                  "apagados), grupo (id, o vacío para todos), columnas (0 = solas)"},
        {"opciones", "publicar (nada|inicial|completo: qué nombres ve la familia en la página), "
                     "segundosPorNombre, antesSeg, locutor, "
                     "escenaEntrega, escenaSinImagen, pagina"}};
}

} // namespace
} // namespace ba::app::oficio::llamado

namespace ba::app::oficio {
Oficio nombres() {
    return {"nombres", llamado::vacio,  llamado::aplicar, llamado::vista, llamado::rotulos, llamado::acciones,
            "",        llamado::archivo};
}
} // namespace ba::app::oficio
