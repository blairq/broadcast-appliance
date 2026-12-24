// SPDX-License-Identifier: GPL-2.0-or-later
#include "oficio/Nombres.hpp"

#include "i18n/I18nTexto.hpp"
#include "oficio/Oficio.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <random>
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
/// No hay dato y nadie eligió cómo contarlo. Decir que autorizaron vale para quienes ya estaban (`autorizo`): los que
/// se suman después vuelven a preguntar.
bool porElegir(const json& d, const json& p) {
    return txt(p, "imagen").empty() && txt(d["opciones"], "sinDato") != "no" && !si(p, "autorizo");
}
/// A quien hay que cuidar de la cámara: no dio permiso o, si no se sabe, nadie dijo que lo haya dado. Suelen ser menores.
bool sinPermiso(const json& d, const json& p) {
    return txt(p, "imagen") == "no" || (txt(p, "imagen").empty() && !(si(p, "autorizo") && txt(d["opciones"], "sinDato") != "no"));
}

/// Lo que identifica a cada uno en la página y en el enlace de su familia: no se adivina cambiando un número.
std::string clavePublica() {
    static std::random_device azar;
    static const char kLetras[] = "abcdefghijkmnpqrstuvwxyz23456789";
    std::string s;
    for (int i = 0; i < 10; ++i)
        s += kLetras[azar() % (sizeof kLetras - 1)];
    return s;
}
/// La de quien la tiene; las listas de antes no la traían y se les pone la primera vez que se toca algo.
std::string publicoDe(const json& p) { return txt(p, "clave").empty() ? txt(p, "id") : txt(p, "clave"); }

json persona(json& d, const Leido& l) {
    const std::int64_t n = num(d, "proximo", 1);
    d["proximo"] = n + 1;
    return {{"id", "p" + std::to_string(n)},
            {"clave", clavePublica()},
            {"nombre", l.nombre},
            {"apellido", l.apellido},
            {"mencion", l.mencion},
            {"pronunciacion", l.pronunciacion},
            {"frase", l.frase},
            {"foto", ""},
            {"nota", ""},
            {"imagen", l.imagen},
            {"estado", "pendiente"},
            {"revisado", false},
            {"llamadoMs", 0},
            {"grabaSeg", -1},
            {"vivoSeg", -1},
            {"sacadoSeg", -1},
            {"turno", 0},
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
/// Los que faltan, en el orden en que les toca: quien llegó tarde y sube ahora, después los demás en el orden de la
/// lista, y al final quienes llegaron tarde y pasan al final. Es el orden de la lista y nada más: mover a alguien que
/// ya pasó no cambia quién sigue, y subir a uno que espera nunca lo manda detrás de los otros.
std::vector<const json*> pendientes(const json& d) {
    const auto f = fila(d);
    std::vector<const json*> out;
    for (const json* p : f)
        if (txt(*p, "estado") == "pendiente" && num(*p, "turno") > 0) out.push_back(p);
    std::stable_sort(out.begin(), out.end(),
                     [](const json* x, const json* y) { return num(*x, "turno") < num(*y, "turno"); });
    for (const bool alFinal : {false, true})
        for (const json* p : f)
            if (txt(*p, "estado") == "pendiente" && num(*p, "turno") == 0 && si(*p, "alFinal") == alFinal) out.push_back(p);
    return out;
}

/// Saca de la pantalla a quien está, y anota hasta cuándo se lo vio: ahí termina su video.
void sacar(json& d, const Momento& m) {
    if (const Lugar x = buscar(d, txt(d, "actual")); x && seLlaman(*x.grupo)) {
        json& p = x.persona();
        // Se saca el nombre, pero quien no tiene permiso sigue en la tarima: el plano general lo sostiene hasta que baje.
        if (sinPermiso(d, p) && m.ahoraMs > 0) {
            d["cuidarHasta"] = std::max(num(d, "cuidarHasta"), m.ahoraMs + num(d["opciones"], "esperaSeg", 10) * 1000);
            d["cuidando"] = p["id"];
        }
        if (num(p, "sacadoSeg", -1) < 0 && num(p, "grabaSeg", -1) >= 0 && m.grabaDesdeMs > 0 &&
            m.grabaArchivo == txt(p, "grabaArchivo"))
            p["sacadoSeg"] = (m.ahoraMs - m.grabaDesdeMs) / 1000;
        d["sacadoMs"] = m.ahoraMs;
    }
    d["actual"] = "";
}

void llamar(json& d, const Lugar& l, const Momento& m) {
    json& p = l.persona();
    if (seLlaman(*l.grupo)) {
        // Quien pasó recién y no tiene permiso todavía está en la tarima: el primer plano espera.
        const Lugar u = buscar(d, txt(d, "ultimo"));
        const std::int64_t espera = num(d["opciones"], "esperaSeg", 10) * 1000;
        if (u && txt(u.persona(), "id") != txt(p, "id") && sinPermiso(d, u.persona()) &&
            (txt(d, "actual") == txt(d, "ultimo") || m.ahoraMs - num(d, "sacadoMs") < espera))
            d["cuidarHasta"] = m.ahoraMs + espera;
        if (txt(d, "actual") != txt(p, "id")) sacar(d, m);
        d["ultimoNuevo"] = txt(p, "estado") != "llamado";
        if (sinPermiso(d, p)) d["cuidando"] = p["id"];
        // Volver a mostrar a alguien no le cambia el minuto: el del video es el primero.
        if (txt(p, "estado") != "llamado") {
            p["llamadoMs"] = m.ahoraMs;
            p["grabaSeg"] = m.grabaDesdeMs > 0 ? (m.ahoraMs - m.grabaDesdeMs) / 1000 : -1;
            p["vivoSeg"] = m.transmiteDesdeMs > 0 ? (m.ahoraMs - m.transmiteDesdeMs) / 1000 : -1;
            p["grabaArchivo"] = m.grabaDesdeMs > 0 ? m.grabaArchivo : "";
            // De qué salida en vivo es su segundo: si se corta y se vuelve a salir, es otro video.
            p["vivoDesdeMs"] = m.transmiteDesdeMs > 0 ? m.transmiteDesdeMs : 0;
        }
        p["estado"] = "llamado";
        d["ultimo"] = p["id"];
        // Quien llegó tarde no corre la fila: después sigue quien seguía.
        if (num(p, "turno") == 0) d["desde"] = p["id"];
    }
    d["prueba"] = "";
    d["actual"] = p["id"];
}
/// Desde dónde sigue la fila, cuando se deshace un nombre: el último que se llamó en su lugar.
void volverADesde(json& d) {
    std::int64_t cuando = -1;
    d["desde"] = "";
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (seLlaman(g) && txt(p, "estado") == "llamado" && num(p, "turno") == 0 &&
                num(p, "llamadoMs") >= cuando) {
                cuando = num(p, "llamadoMs");
                d["desde"] = p["id"];
            }
}
void sinLlamar(json& p) {
    p["estado"] = "pendiente";
    p["llamadoMs"] = 0;
    p["grabaSeg"] = p["vivoSeg"] = p["sacadoSeg"] = -1;
    p["grabaArchivo"] = "";
    p.erase("vivoDesdeMs");
    p.erase("separado");
    p.erase("pie");
}
/// Lo que un ensayo guarda y devuelve de cada persona.
constexpr const char* kDelEnsayo[] = {"estado", "llamadoMs",    "grabaSeg", "vivoSeg", "sacadoSeg",  "turno",
                                      "grabaArchivo", "separado", "pie", "alFinal", "vivoDesdeMs"};
/// La lista vuelve al orden y a los cursos de `orden` ([[curso, [personas]]]). Quien no figura queda donde está.
void volverAlOrden(json& d, const json& orden) {
    std::map<std::string, json> gente, grupos;
    std::map<std::string, std::string> donde;
    std::vector<std::string> sueltos, cursos;
    for (const json& o : orden)
        for (const json& id : o[1])
            donde[id.get<std::string>()] = o[0].get<std::string>();
    for (const json& g : d["grupos"])
        grupos[txt(g, "id")] = g;
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"]) {
            const std::string id = txt(p, "id");
            gente[id] = p;
            if (!donde.count(id) || !grupos.count(donde[id])) donde[id] = txt(g, "id"), sueltos.push_back(id);
        }
    for (auto& [id, g] : grupos)
        g["personas"] = json::array();
    for (const json& o : orden) {
        const std::string g = o[0].get<std::string>();
        if (!grupos.count(g)) continue;
        cursos.push_back(g);
        for (const json& x : o[1])
            if (const auto it = gente.find(x.get<std::string>()); it != gente.end() && donde[it->first] == g)
                grupos[g]["personas"].push_back(it->second);
    }
    for (const json& g : d["grupos"])
        if (std::find(cursos.begin(), cursos.end(), txt(g, "id")) == cursos.end()) cursos.push_back(txt(g, "id"));
    for (const std::string& id : sueltos)
        grupos[donde[id]]["personas"].push_back(gente[id]);
    d["grupos"] = json::array();
    for (const std::string& g : cursos)
        d["grupos"].push_back(grupos[g]);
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

/// Cuántas letras hay que cambiar para pasar de una a otra («Sosa» y «Soza»: 1).
std::size_t distancia(const Letras& x, const Letras& y) {
    std::vector<std::size_t> antes(y.size() + 1), ahora(y.size() + 1);
    for (std::size_t j = 0; j <= y.size(); ++j)
        antes[j] = j;
    for (std::size_t i = 1; i <= x.size(); ++i) {
        ahora[0] = i;
        for (std::size_t j = 1; j <= y.size(); ++j)
            ahora[j] = std::min({antes[j] + 1, ahora[j - 1] + 1, antes[j - 1] + (x[i - 1] == y[j - 1] ? 0 : 1)});
        std::swap(antes, ahora);
    }
    return antes[y.size()];
}
/// Otra escritura de la misma persona: una o dos letras distintas, según lo largo del nombre.
bool parecidos(const std::string& a, const std::string& b) {
    const Letras x = aLetras(clave(a)), y = aLetras(clave(b));
    const std::size_t n = std::min(x.size(), y.size());
    if (n < 5 || x == y) return false;
    return distancia(x, y) <= (n <= 9 ? 1u : 2u);
}

/// Pone la lista al día. `bloqueo`: lo que hay que resolver antes de usarla (con «comparar» se muestra, con «pegar»
/// no deja seguir); `error`: no hay nada que mostrar.
json pegar(json& d, const json& a, std::string& error, std::string& bloqueo) {
    using ba::i18n::llenar;
    Lectura lec;
    lec.como = txt(a, "columnas");
    lec.imagen = txt(a, "columnaImagen");
    lec.nombre = txt(a, "columnaNombre");
    const auto leidos = leer(txt(a, "texto"), lec);
    json cambios = {{"nuevos", json::array()},
                    {"faltan", json::array()},
                    {"cambian", json::array()},
                    {"muestra", json::array()},
                    {"columnas", lec.como},
                    {"total", leidos.size()}};
    for (std::size_t i = 0; i < leidos.size() && i < 3; ++i)
        cambios["muestra"].push_back({{"nombre", leidos[i].nombre},
                                      {"grupo", leidos[i].grupo},
                                      {"mencion", leidos[i].mencion},
                                      {"pronunciacion", leidos[i].pronunciacion},
                                      {"frase", leidos[i].frase},
                                      {"imagen", leidos[i].imagen}});
    // El permiso de todos, contado: la muestra son tres y el que importa puede estar en el renglón cuarenta.
    {
        int si_ = 0, no = 0, sinDato = 0;
        for (const Leido& l : leidos)
            (l.imagen == "si" ? si_ : l.imagen == "no" ? no : sinDato)++;
        json dudas = json::array();
        for (const std::string& x : lec.dudas)
            if (dudas.size() < 8 && std::find(dudas.begin(), dudas.end(), json(x)) == dudas.end()) dudas.push_back(x);
        cambios["imagen"] = {{"si", si_},
                             {"no", no},
                             {"sinDato", sinDato},
                             {"columna", lec.imagenUsada},
                             {"columnas", lec.imagenes},
                             {"dudas", dudas},
                             {"cuantasDudas", lec.dudas.size()}};
    }
    if (lec.sinNombre) {
        cambios["sinNombre"] = true;
        cambios["titulos"] = lec.titulos;
        bloqueo = traducir("oficio", "La planilla trae títulos, pero ninguno dice cuál es el nombre. Elegí la columna que lo trae.");
        return cambios;
    }
    if (leidos.empty()) {
        error =
            traducir("oficio", "No encontré nombres. Pegá uno por renglón, o las columnas de la planilla.");
        return cambios;
    }
    if (lec.imagenes.size() > 1 && lec.imagenUsada.empty()) {
        cambios["elegirImagen"] = lec.imagenes;
        std::string cuales;
        for (const std::string& t : lec.imagenes)
            cuales += (cuales.empty() ? "«" : ", «") + t + "»";
        bloqueo = llenar(traducir("oficio", "Más de una columna puede ser el permiso de imagen: %1. Elegí cuál es."), {cuales});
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
    // Quién es quién. Nunca por el orden: dos tocayas que cambian de lugar no se cambian el permiso.
    std::map<const Leido*, json> estaban;
    std::map<const Leido*, std::string> grupoDeLeido;
    std::vector<const Leido*> todos;
    for (const auto& [id, ls] : listas)
        for (const Leido& l : ls)
            todos.push_back(&l), grupoDeLeido[&l] = id;
    const auto libre = [&](const Leido* l) { return !estaban.count(l); };
    const auto tomar = [&](const Leido* l, std::size_t i) {
        estaban[l] = habia[i].persona;
        habia.erase(habia.begin() + static_cast<std::ptrdiff_t>(i));
    };
    // Lo de una persona que importa si se cruza con otra.
    const auto suyo = [](const json& p) {
        json x = json::object();
        for (const char* k : {"imagen", "nota", "pronunciacion", "frase", "foto", "mencion", "estado", "documento"})
            x[k] = txt(p, k);
        return x;
    };
    json tocayos = json::array();
    // Empareja por una clave: los que la comparten en el mismo grupo (o, si no hay, en otro: cambió de curso).
    const auto emparejar = [&](const auto& claveDe, const auto& claveDePersona) {
        std::vector<const Leido*> pendientes;
        for (const Leido* l : todos)
            if (libre(l) && !claveDe(*l).empty()) pendientes.push_back(l);
        std::set<const Leido*> hechos;
        for (const Leido* l : pendientes) {
            if (hechos.count(l)) continue;
            const std::string k = claveDe(*l), g = grupoDeLeido[l];
            std::vector<const Leido*> iguales;
            for (const Leido* x : pendientes)
                if (!hechos.count(x) && grupoDeLeido[x] == g && claveDe(*x) == k) iguales.push_back(x);
            for (const Leido* x : iguales)
                hechos.insert(x);
            std::vector<std::size_t> cand;
            for (std::size_t i = 0; i < habia.size(); ++i)
                if (habia[i].grupo == g && claveDePersona(habia[i].persona) == k) cand.push_back(i);
            if (cand.empty())
                for (std::size_t i = 0; i < habia.size(); ++i)
                    if (claveDePersona(habia[i].persona) == k) cand.push_back(i);
            if (cand.empty()) continue;
            if (cand.size() == 1 && iguales.size() == 1) {
                tomar(iguales[0], cand[0]);
                continue;
            }
            // Tocayos: la mención los distingue.
            std::vector<const Leido*> quedan;
            for (const Leido* x : iguales) {
                std::size_t justo = std::string::npos, n = 0;
                for (const std::size_t i : cand)
                    if (!x->mencion.empty() && clave(txt(habia[i].persona, "mencion")) == clave(x->mencion)) justo = i, ++n;
                if (n == 1) {
                    tomar(x, justo);
                    for (std::size_t& i : cand)
                        if (i > justo) --i;
                    cand.erase(std::find(cand.begin(), cand.end(), justo));
                } else {
                    quedan.push_back(x);
                }
            }
            if (quedan.empty() || cand.empty()) continue;
            // Si no hay nada suyo que los distinga, da lo mismo cuál es cuál.
            const bool igual = std::all_of(cand.begin(), cand.end(), [&](std::size_t i) { return suyo(habia[i].persona) == suyo(habia[cand[0]].persona); });
            if (igual && cand.size() >= quedan.size()) {
                for (std::size_t n = 0; n < quedan.size() && !cand.empty(); ++n) {
                    tomar(quedan[n], cand[0]);
                    cand.erase(cand.begin());
                    for (std::size_t& i : cand)
                        --i;
                }
                continue;
            }
            tocayos.push_back(quedan[0]->nombre);
            for (const Leido* x : quedan)
                estaban[x] = nullptr; // no se adivina: ni el de uno ni el de otro
        }
    };
    // Primero el documento, si la planilla lo trae; después lo escrito igual; después las mismas palabras en otro orden.
    const auto documento = [](const std::string& x) { return x.empty() ? std::string() : "#" + clave(x); };
    emparejar([&](const Leido& l) { return documento(l.documento); }, [&](const json& p) { return documento(txt(p, "documento")); });
    emparejar([](const Leido& l) { return l.nombre; }, [](const json& p) { return txt(p, "nombre"); });
    emparejar([](const Leido& l) { return claveSinOrden(l.nombre); }, [](const json& p) { return claveSinOrden(txt(p, "nombre")); });
    // Lo que quedó sin pareja: otra escritura de alguien del mismo grupo («Sosa» y «Soza») es la misma persona,
    // salvo que quien mira diga que no.
    std::set<std::string> distintos;
    if (a.contains("distintos") && a["distintos"].is_array())
        for (const json& x : a["distintos"])
            if (x.is_string()) distintos.insert(x.get<std::string>());
    std::map<const Leido*, std::size_t> deOtraForma;
    for (bool cambio = true; cambio;) {
        cambio = false;
        for (const Leido* l : todos) {
            if (!libre(l)) continue;
            std::vector<std::size_t> cand;
            for (std::size_t i = 0; i < habia.size(); ++i)
                if (habia[i].grupo == grupoDeLeido[l] && !distintos.count(txt(habia[i].persona, "id")) &&
                    parecidos(l->nombre, txt(habia[i].persona, "nombre")))
                    cand.push_back(i);
            if (cand.size() != 1) continue;
            // Y del otro lado, nadie más que se le parezca.
            const std::string viejo = txt(habia[cand[0]].persona, "nombre");
            const auto otros = std::count_if(todos.begin(), todos.end(), [&](const Leido* x) {
                return libre(x) && grupoDeLeido[x] == grupoDeLeido[l] && parecidos(x->nombre, viejo);
            });
            if (otros != 1) continue;
            tomar(l, cand[0]);
            deOtraForma[l] = 1;
            cambio = true;
        }
    }
    for (const auto& [id, ls] : listas)
        for (const Leido& l : ls) {
            json p = estaban.count(&l) ? estaban[&l] : json(nullptr);
            if (p.is_null()) {
                p = persona(d, l);
                cambios["nuevos"].push_back(l.nombre);
            } else if (txt(p, "nombre") != l.nombre) {
                cambios["cambian"].push_back({{"de", txt(p, "nombre")},
                                              {"a", l.nombre},
                                              {"revisado", si(p, "revisado")},
                                              {"id", p["id"]},
                                              {"parecido", deOtraForma.count(&l) > 0},
                                              {"imagen", txt(p, "imagen")}});
                p["nombre"] = l.nombre;
                p["revisado"] = false; // otra escritura: hay que volver a leerla
            }
            if (!l.apellido.empty()) p["apellido"] = l.apellido;
            if (!l.mencion.empty()) p["mencion"] = l.mencion;
            if (!l.pronunciacion.empty()) p["pronunciacion"] = l.pronunciacion;
            if (!l.frase.empty()) p["frase"] = l.frase;
            if (!l.imagen.empty()) p["imagen"] = l.imagen;
            if (!l.documento.empty()) p["documento"] = l.documento;
            (*grupoDe(d, id))["personas"].push_back(p);
        }
    json salenSinPermiso = json::array();
    for (const Habia& h : habia) {
        // A quien ya se nombró no lo borra una planilla: su minuto está en el video.
        if (txt(h.persona, "estado") == "llamado") {
            (*grupoDe(d, h.grupo))["personas"].push_back(h.persona);
            continue;
        }
        cambios["faltan"].push_back(txt(h.persona, "nombre"));
        if (txt(h.persona, "imagen") == "no") salenSinPermiso.push_back(txt(h.persona, "nombre"));
    }
    cambios["salenSinPermiso"] = salenSinPermiso;
    cambios["tocayos"] = tocayos;
    if (!tocayos.empty() && bloqueo.empty())
        bloqueo = llenar(traducir("oficio", "Hay dos «%1» en el mismo grupo y la lista nueva no dice cuál es cuál, y no tienen "
                                            "lo mismo anotado (permiso, nota, pronunciación). Sumá una columna con la mención o el "
                                            "documento, o cambialos a mano en la lista."),
                         {tocayos[0].get<std::string>()});
    if (!salenSinPermiso.empty() && !si(a, "aunqueSalgan") && bloqueo.empty()) {
        std::string quienes;
        for (const json& n : salenSinPermiso)
            quienes += (quienes.empty() ? "" : ", ") + n.get<std::string>();
        bloqueo = llenar(traducir("oficio", "Sin permiso de imagen y no está en la lista nueva: %1. Si es la misma persona escrita "
                                            "de otra forma, corregí el nombre antes de pegar; si ya no va, confirmalo."),
                         {quienes});
        cambios["confirmarSalen"] = true;
    }
    return cambios;
}

// --- Las fotos de la lámina -----------------------------------------------------------
/// De quién es cada foto, por el nombre del archivo: «Acosta Abril 6A.jpg». Si dos pueden ser de la misma persona, o
/// una puede ser de dos, no se adivina: una cara con el nombre de otro es peor que ninguna.
/// Por cada nombre, su archivo ("" = no se sabe); en `dudosas`, los que podían ser de alguien y no se usaron.
std::vector<std::string> casar(const std::vector<std::string>& nombres, const std::vector<std::string>& archivos,
                               std::vector<std::string>& dudosas) {
    const auto separar = [](const std::string& s) {
        std::set<std::string> r;
        std::istringstream in(clave(s));
        for (std::string p; in >> p;)
            if (p.find_first_of("0123456789") == std::string::npos) r.insert(p);
        return r;
    };
    const auto esta = [](const std::set<std::string>& a, const std::set<std::string>& b) {
        return !a.empty() && std::includes(b.begin(), b.end(), a.begin(), a.end());
    };
    std::vector<std::set<std::string>> gente, fotos;
    for (const std::string& n : nombres)
        gente.push_back(separar(n));
    for (const std::string& f : archivos)
        fotos.push_back(separar(f.substr(0, f.rfind('.'))));
    // 3: las mismas palabras; 2: el archivo dice algo más; 1: le falta un nombre («Abril Acosta» por «Abril Luz Acosta»).
    const auto parecido = [&](std::size_t g, std::size_t f) {
        if (gente[g].empty()) return 0;
        if (gente[g] == fotos[f]) return 3;
        if (gente[g].size() > 1 && esta(gente[g], fotos[f])) return 2;
        return fotos[f].size() > 1 && esta(fotos[f], gente[g]) ? 1 : 0;
    };
    // Una foto que nombra a dos personas de la lista («Malena Sosa y Juan Pérez.jpg») no es de ninguna: va a dudosas.
    // «Ana Paz» dentro de «Ana Paz Rey» es la misma persona, no dos.
    std::vector<bool> deDos(fotos.size());
    for (std::size_t f = 0; f < fotos.size(); ++f) {
        std::vector<std::size_t> estan;
        for (std::size_t g = 0; g < gente.size(); ++g)
            if (gente[g].size() > 1 && esta(gente[g], fotos[f])) estan.push_back(g);
        for (const std::size_t x : estan)
            for (const std::size_t y : estan)
                if (gente[x] != gente[y] && !esta(gente[x], gente[y]) && !esta(gente[y], gente[x])) deDos[f] = true;
    }
    std::vector<int> deGente(gente.size()), deFoto(fotos.size());
    for (std::size_t g = 0; g < gente.size(); ++g)
        for (std::size_t f = 0; f < fotos.size(); ++f) {
            const int x = deDos[f] ? 0 : parecido(g, f);
            deGente[g] = std::max(deGente[g], x);
            deFoto[f] = std::max(deFoto[f], x);
        }
    std::vector<std::vector<std::size_t>> suyas(gente.size());
    std::vector<int> cuantos(fotos.size());
    for (std::size_t g = 0; g < gente.size(); ++g)
        for (std::size_t f = 0; f < fotos.size(); ++f)
            if (const int x = deDos[f] ? 0 : parecido(g, f); x > 0 && x == deGente[g] && x == deFoto[f])
                suyas[g].push_back(f), ++cuantos[f];
    std::vector<std::string> r(gente.size());
    std::vector<bool> usada(fotos.size());
    for (std::size_t g = 0; g < gente.size(); ++g)
        if (suyas[g].size() == 1 && cuantos[suyas[g][0]] == 1) r[g] = archivos[suyas[g][0]], usada[suyas[g][0]] = true;
    for (std::size_t f = 0; f < fotos.size(); ++f)
        if ((deFoto[f] > 0 || deDos[f]) && !usada[f]) dudosas.push_back(archivos[f]);
    return r;
}

std::string buscarFotos(json& d, const std::string& carpeta) {
    namespace fs = std::filesystem;
    const auto ruta = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
    const auto texto = [](const fs::path& p) {
        const std::u8string s = p.generic_u8string();
        return std::string(s.begin(), s.end());
    };
    std::vector<std::string> archivos;
    int otras = 0; // las del iPhone (.heic) y parecidas: el programa no las abre
    if (!carpeta.empty()) {
        std::error_code e;
        fs::directory_iterator it(ruta(carpeta), e);
        if (e) return traducir("oficio", "No pude abrir esa carpeta.");
        for (int n = 0; it != fs::directory_iterator() && n < 5000; it.increment(e), ++n) {
            const std::string f = texto(it->path().filename());
            std::string ext = clave(texto(it->path().extension()));
            if (f.empty() || f[0] == '.') continue;
            if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "webp") archivos.push_back(f);
            else if (ext == "heic" || ext == "heif" || ext == "tif" || ext == "tiff") ++otras;
        }
        std::sort(archivos.begin(), archivos.end());
        if (archivos.empty())
            return otras ? traducir("oficio", "Esas fotos no se pueden abrir: guardalas como JPG o PNG.")
                         : traducir("oficio", "En esa carpeta no hay fotos JPG ni PNG.");
    }
    std::vector<json*> gente;
    std::vector<std::string> nombres, dudosas;
    std::set<const json*> reciben; // a una autoridad no le falta la foto
    for (json& g : d["grupos"])
        for (json& p : g["personas"]) {
            gente.push_back(&p), nombres.push_back(txt(p, "nombre"));
            if (seLlaman(g)) reciben.insert(&p);
        }
    const auto suya = casar(nombres, archivos, dudosas);
    json sin = json::array();
    int con = 0;
    for (std::size_t i = 0; i < gente.size(); ++i) {
        // Volver a buscar no saca la que alguien eligió a mano.
        if (!suya[i].empty()) (*gente[i])["foto"] = texto(ruta(carpeta) / ruta(suya[i]));
        else if (carpeta.empty()) (*gente[i])["foto"] = "";
        if (!txt(*gente[i], "foto").empty()) ++con;
        else if (reciben.count(gente[i])) sin.push_back(nombres[i]);
    }
    d["fotos"] = carpeta.empty() ? json(nullptr)
                                 : json{{"carpeta", carpeta}, {"con", con}, {"sin", sin}, {"dudosas", dudosas}, {"otras", otras}};
    return {};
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
/// De qué video es el minuto de esa persona: «v…» una salida en vivo, «g…» un archivo de la grabación; "" ninguno.
std::string fuenteDe(const json& p, bool vivo) {
    if (vivo) return num(p, "vivoSeg", -1) >= 0 ? "v" + std::to_string(num(p, "vivoDesdeMs")) : std::string();
    return num(p, "grabaSeg", -1) >= 0 ? "g" + txt(p, "grabaArchivo") : std::string();
}
/// El video publicado: el que eligió quien corrigió un minuto o, si no, la salida en vivo (o el archivo) donde se nombró
/// a más gente. Quien quedó en otro no está en ese video.
std::string fuentePublicada(const json& d) {
    const std::string elegida = txt(d["video"], "fuente");
    if (!elegida.empty()) return elegida;
    bool vivo = false;
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            vivo = vivo || (txt(p, "estado") == "llamado" && num(p, "vivoSeg", -1) >= 0);
    std::map<std::string, int> cuantos;
    std::string mejor;
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (const std::string f = fuenteDe(p, vivo); txt(p, "estado") == "llamado" && !f.empty())
                if (++cuantos[f] > cuantos[mejor] || mejor.empty()) mejor = f;
    return mejor;
}
/// En qué segundo del video publicado está esa persona (-1 = no se sabe, o no está en ese video).
std::int64_t segEnVideo(const json& d, const json& p, const std::string& fuente) {
    if (txt(p, "estado") != "llamado" || fuente.empty() || fuenteDe(p, fuente[0] == 'v') != fuente) return -1;
    const std::int64_t base = fuente[0] == 'v' ? num(p, "vivoSeg", -1) : num(p, "grabaSeg", -1);
    if (base < 0) return -1;
    return std::max<std::int64_t>(0, base + num(d["video"], "corre") + num(d["video"], "ajuste") -
                                         num(d["opciones"], "antesSeg", 8));
}
std::string enlace(const json& d, const json& p, const std::string& fuente) {
    const std::string url = txt(d["video"], "url");
    const std::int64_t s = segEnVideo(d, p, fuente);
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

namespace {

/// Qué trae una columna, por su título. "" = ninguno conocido. «completo?»: un título que habla del alumno sin decir
/// cómo («Alumno/a», «Apellido y Nombre del alumno»): vale si no hay otro mejor. «imagen-»: el permiso dicho al revés
/// («No autoriza imagen», «Sin permiso de imagen»): una cruz ahí es un no.
std::string columnaDe(const std::string& titulo) {
    const std::string k = clave(titulo);
    const auto es = [&](std::initializer_list<const char*> v) {
        return std::any_of(v.begin(), v.end(), [&](const char* x) { return k == x; });
    };
    const auto tiene = [&](std::initializer_list<const char*> v) {
        return std::any_of(v.begin(), v.end(), [&](const char* x) { return k.find(x) != std::string::npos; });
    };
    if (k.empty()) return {};
    if (es({"apellido", "apellidos", "surname", "last name", "family name"})) return "apellido";
    if (es({"nombre", "nombres", "name", "first name", "given name"})) return "nombre";
    if (es({"apellido y nombre", "apellidos y nombres", "nombre y apellido", "nombres y apellidos", "nombre completo",
            "full name", "alumno", "alumna", "alumno a", "egresado", "egresada", "egresado a", "estudiante", "student",
            "graduate"}))
        return "completo";
    if (es({"mencion", "distincion", "cargo", "honors", "honours", "award", "title", "role"})) return "mencion";
    if (es({"pronunciacion", "se dice", "como se dice", "pronunciation", "how to say it"})) return "pronunciacion";
    if (es({"frase", "dedicatoria", "mensaje", "agradecimiento", "quote", "message", "dedication"})) return "frase";
    if (es({"curso", "division", "grupo", "carrera", "seccion", "group", "class", "course", "program"}))
        return "grupo";
    if (es({"dni", "documento", "legajo", "matricula", "cuil", "cuit", "id", "student id", "id number"}) ||
        tiene({"documento", "dni ", "legajo"}))
        return "documento";
    // El permiso de imagen: tiene que hablar de imagen. «Autoriza a retirarse solo» no es esto.
    const bool habla =
        tiene({"imagen", "image", "filma", "filmac", "video", "media release"}) ||
        (tiene({"foto", "photo"}) && tiene({"autoriz", "permis", "consent", "publica", "uso", "allow"})) ||
        es({"autoriza", "autorizacion", "autorizo", "permiso", "consentimiento", "consent", "permission"});
    if (k.size() < 60 && habla) {
        const bool alReves = k.rfind("no ", 0) == 0 ||
                             tiene({"no autoriz", "sin permiso", "sin autoriz", "no permite", "no consient", "no consent",
                                    "niega", "deneg", "rechaz", "no se puede", "do not", "dont", "opt out", "no publicar",
                                    "no filmar", "no fotograf", "sin imagen", "not allowed", "no image", "no photo"});
        return alReves ? "imagen-" : "imagen";
    }
    if (tiene({"nombre", "alumn", "estudiante", "egresad", "name", "student", "graduate"})) return "completo?";
    return {};
}
/// «Sí», «no autoriza», «x»… → si | no | "" (no dice). `alReves`: la columna dice «No autoriza»: marcarla es un no.
/// `entendida` queda en false si la celda dice algo y no se sabe qué: se lista para que alguien la lea.
std::string siONo(const std::string& celda, bool alReves = false, bool* entendida = nullptr) {
    if (entendida) *entendida = true;
    const auto con = [&](std::initializer_list<const char*> v) {
        return std::any_of(v.begin(), v.end(), [&](const char* x) { return celda.find(x) != std::string::npos; });
    };
    const std::string k = clave(celda);
    const auto tiene = [&](std::initializer_list<const char*> v) {
        return std::any_of(v.begin(), v.end(), [&](const char* x) { return (" " + k + " ").find(x) != std::string::npos; });
    };
    const auto empieza = [&](std::initializer_list<const char*> v) {
        return std::any_of(v.begin(), v.end(), [&](const char* x) { return k == x || k.rfind(std::string(x) + " ", 0) == 0; });
    };
    bool no = con({"\xE2\x9C\x97", "\xE2\x9C\x98", "\xC3\x97", "\xE2\x9D\x8C"}); // ✗ ✘ × ❌
    bool si_ = con({"\xE2\x9C\x93", "\xE2\x9C\x94", "\xE2\x98\x91", "\xE2\x9C\x85"}); // ✓ ✔ ☑ ✅
    if (k.empty() && !no && !si_) {
        if (!prolijo(celda).empty() && entendida) *entendida = false; // un signo solo, como «?» o «-»
        return {};
    }
    no = no || k == "n" || k == "0" || k == "false" || k == "falso" || k.rfind("no", 0) == 0 ||
         tiene({"rechaz", "deneg", "negativ", "niega", "sin permiso", "sin autoriz", " not ", "declin", "refus", "denied"});
    si_ = si_ || empieza({"si", "s", "yes", "y", "x", "1", "true", "ok", "verdadero", "autoriza", "autorizado", "autorizada",
                          "autorizo", "acepta", "aceptado", "aceptada", "firmado", "firmada", "firmo", "allowed", "granted"});
    // «Sí, pero no de cerca»: lo que pone una condición se cuida como un no.
    if (si_ && !no && tiene({" pero ", " excepto ", " salvo ", " solo ", " except ", " but ", " only "})) no = true;
    if (si_ && no) si_ = false;
    if (!si_ && !no) {
        if (entendida) *entendida = false;
        return {};
    }
    if (!alReves) return si_ ? "si" : "no";
    // Al revés, una marca es un no; un «no» en «No autoriza» es una doble negación: que lo lea una persona.
    if (si_) return "no";
    if (entendida) *entendida = false;
    return {};
}

/// Los renglones de lo pegado. Una celda entre comillas puede tener renglones adentro (una frase de dos líneas en
/// Excel): queda entera, en el renglón de su persona.
std::vector<std::string> renglonesDe(const std::string& texto) {
    const auto simples = [&] {
        std::vector<std::string> out;
        std::istringstream in(texto);
        for (std::string r; std::getline(in, r);)
            out.push_back(r);
        return out;
    };
    std::vector<std::string> out;
    std::string r;
    bool comillas = false, inicio = true;
    for (std::size_t i = 0; i < texto.size(); ++i) {
        const char c = texto[i];
        if (comillas) {
            if (c == '"' && i + 1 < texto.size() && texto[i + 1] == '"') r += "\"\"", ++i;
            else if (c == '"') comillas = false, r += c;
            else r += c;
            continue;
        }
        if (c == '"' && inicio) {
            comillas = true;
            inicio = false;
            r += c;
        } else if (c == '\n') {
            if (!r.empty() && r.back() == '\r') r.pop_back();
            out.push_back(r);
            r.clear();
            inicio = true;
        } else {
            r += c;
            inicio = c == '\t' || c == ';' || c == ',';
        }
    }
    if (comillas) return simples(); // unas comillas que no cierran: eran parte de un nombre
    if (!r.empty()) out.push_back(r);
    return out;
}

std::vector<std::string> partir(const std::string& renglon, char sep) {
    if (!sep) return {prolijo(renglon)};
    std::vector<std::string> cs;
    std::string c;
    bool comillas = false;
    for (std::size_t i = 0; i < renglon.size(); ++i) {
        const char x = renglon[i];
        if (x == '"' && comillas && i + 1 < renglon.size() && renglon[i + 1] == '"')
            c += '"', ++i;
        else if (x == '"')
            comillas = !comillas;
        else if (x == sep && !comillas) {
            cs.push_back(prolijo(c));
            c.clear();
        } else
            c += x;
    }
    cs.push_back(prolijo(c));
    return cs;
}

/// Una planilla sin fila de títulos: qué es cada columna, por lo que trae. `como` es lo que vino primero;
/// si llega escrito, manda.
std::vector<std::string> adivinar(const std::vector<std::vector<std::string>>& filas, std::string& como) {
    std::size_t n = 0;
    for (const auto& f : filas)
        n = std::max(n, f.size());
    std::vector<std::string> que(n);
    std::vector<std::size_t> letras; // las que son texto y no se reconocieron
    for (std::size_t i = 0; i < n; ++i) {
        std::size_t con = 0, numeros = 0, cifras = 0, sino = 0;
        std::set<std::string> distintos;
        for (const auto& f : filas) {
            if (i >= f.size() || f[i].empty()) continue;
            ++con;
            distintos.insert(clave(f[i]));
            numeros += esNumero(aLetras(f[i]));
            cifras += f[i].find_first_of("0123456789") != std::string::npos;
            const std::string k = clave(f[i]);
            sino += k == "si" || k == "no" || k == "yes" || k == "x";
        }
        if (con == 0 || numeros == con) continue;
        if (sino == con)
            que[i] = "imagen";
        else if (cifras == con || (letras.size() >= 2 && con >= 4 && distintos.size() * 3 <= con))
            que[i] = "grupo"; // «6.º A», o pocos valores que se repiten
        else
            letras.push_back(i);
    }
    if (letras.empty()) return que;
    const auto palabrasDe = [&](std::size_t i) {
        double t = 0, con = 0;
        for (const auto& f : filas)
            if (i < f.size() && !f[i].empty()) t += static_cast<double>(palabras(aLetras(f[i])).size()), ++con;
        return con > 0 ? t / con : 0;
    };
    // «Ana Paz | Escolta» o «Acosta | Abril»: la segunda es una mención si casi nadie la tiene, si dice un
    // cargo, o si la primera ya trae el nombre entero.
    const auto pareceMencion = [&](std::size_t i) {
        static const char* const kCargos[] = {"abander", "escolta", "direct",  "rector", "secret", "president",
                                              "docente", "profes",  "inspect", "promedio", "medalla", "honor",
                                              "flag",    "principal", "head",  "teacher", "award",  "mencion"};
        std::size_t vacias = 0, cargos = 0;
        for (const auto& f : filas) {
            const std::string k = i < f.size() ? clave(f[i]) : "";
            vacias += k.empty();
            cargos += std::any_of(std::begin(kCargos), std::end(kCargos),
                                  [&](const char* c) { return k.find(c) != std::string::npos; });
        }
        return vacias > 0 || cargos > 0;
    };
    const bool conComa = std::any_of(filas.begin(), filas.end(), [&](const auto& f) {
        return letras[0] < f.size() && f[letras[0]].find(',') != std::string::npos;
    });
    if (como != "apellido" && como != "nombre" && como != "completo")
        como = letras.size() < 2 || conComa || pareceMencion(letras[1]) || palabrasDe(letras[0]) >= 2
                   ? "completo"
                   : "apellido";
    std::size_t sigue = 1;
    que[letras[0]] = como;
    if (como != "completo" && letras.size() > 1) {
        que[letras[1]] = como == "apellido" ? "nombre" : "apellido";
        sigue = 2;
    }
    for (const char* k : {"mencion", "pronunciacion"})
        if (sigue < letras.size()) que[letras[sigue++]] = k;
    if (letras.size() < 2) como.clear(); // no hubo nada que suponer
    return que;
}

} // namespace

std::vector<Leido> leer(const std::string& texto, std::string* como) {
    Lectura l;
    if (como) l.como = *como;
    auto out = leer(texto, l);
    if (como) *como = l.como;
    return out;
}

std::vector<Leido> leer(const std::string& texto, Lectura& lec) {
    std::vector<Leido> out;
    std::vector<std::string> renglones;
    for (const std::string& r : renglonesDe(texto))
        if (!prolijo(r).empty()) renglones.push_back(r);
    // Las comas separan columnas solo si hay dos o más en cada renglón, o si el primero son títulos:
    // «Pérez, Ana» es un nombre.
    const auto comas = [](const std::string& r) { return std::count(r.begin(), r.end(), ','); };
    bool porComas = !renglones.empty();
    for (const std::string& r : renglones)
        porComas = porComas && r.find_first_of("\t;") == std::string::npos && comas(r) >= 2;
    if (!renglones.empty() && renglones[0].find_first_of("\t;") == std::string::npos && comas(renglones[0]) > 0) {
        const auto t = partir(renglones[0], ',');
        porComas = porComas ||
                   std::all_of(t.begin(), t.end(), [](const std::string& c) { return !columnaDe(c).empty(); });
    }
    const auto separador = [&](const std::string& r) {
        return r.find('\t') != std::string::npos  ? '\t'
               : r.find(';') != std::string::npos ? ';'
               : porComas                         ? ','
                                                  : '\0';
    };

    std::vector<std::string> columnas; // qué es cada una
    std::string supuesto = lec.como;
    bool conTitulos = false;
    {
        std::vector<std::vector<std::string>> filas;
        for (const std::string& r : renglones)
            if (const char sep = separador(r)) filas.push_back(partir(r, sep));
        if (!filas.empty()) {
            for (const std::string& c : filas[0])
                columnas.push_back(columnaDe(c));
            conTitulos = std::any_of(columnas.begin(), columnas.end(), [](const auto& c) { return !c.empty(); });
            if (!conTitulos) columnas = adivinar(filas, supuesto);
        }
        lec.como = conTitulos || filas.empty() ? std::string() : supuesto;
        if (conTitulos) {
            lec.titulos = filas[0];
            const auto esNombre = [](const std::string& q) {
                return q == "apellido" || q == "nombre" || q == "completo";
            };
            // Quien mira dijo cuál trae el nombre: esa, y ninguna otra.
            const std::string elegida = clave(lec.nombre);
            if (!elegida.empty())
                for (std::size_t i = 0; i < columnas.size(); ++i)
                    if (clave(filas[0][i]) == elegida) {
                        for (std::string& q : columnas)
                            if (esNombre(q) || q == "completo?") q.clear();
                        columnas[i] = "completo";
                        break;
                    }
            // «Alumno/a» vale solo si no hay una columna que diga claramente el nombre.
            const bool hayNombre = std::any_of(columnas.begin(), columnas.end(), esNombre);
            for (std::string& q : columnas)
                if (q == "completo?") q = hayNombre ? "" : "completo";
            // De cada cosa, la primera columna: «Nombre del alumno» y «Nombre del padre» no se pisan.
            std::set<std::string> vistas;
            for (std::string& q : columnas) {
                if (q.empty() || q.rfind("imagen", 0) == 0) continue;
                if (!vistas.insert(q).second) q.clear();
            }
            lec.sinNombre = !std::any_of(columnas.begin(), columnas.end(), esNombre);
            // El permiso: si hay dos columnas que pueden serlo, no se adivina cuál.
            std::vector<std::size_t> permisos;
            for (std::size_t i = 0; i < columnas.size(); ++i)
                if (columnas[i].rfind("imagen", 0) == 0) permisos.push_back(i), lec.imagenes.push_back(filas[0][i]);
            std::size_t vale = permisos.size() == 1 ? permisos[0] : std::string::npos;
            for (const std::size_t i : permisos)
                if (permisos.size() > 1 && !lec.imagen.empty() && clave(filas[0][i]) == clave(lec.imagen)) vale = i;
            for (const std::size_t i : permisos)
                if (i != vale) columnas[i].clear();
            if (vale != std::string::npos) lec.imagenUsada = filas[0][vale];
        } else {
            for (std::size_t i = 0; i < columnas.size(); ++i)
                if (columnas[i] == "imagen") lec.imagenUsada = "#" + std::to_string(i + 1);
        }
    }

    std::string grupo;
    for (const std::string& renglon : renglones) {
        const char sep = separador(renglon);
        const std::vector<std::string> cs = partir(renglon, sep);
        if (sep && conTitulos) {
            conTitulos = false; // la fila de títulos no es una persona
            continue;
        }
        Leido l;
        l.grupo = grupo;
        std::string completo;
        if (sep) {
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
                else if (q == "frase")
                    l.frase = cs[i];
                else if (q == "imagen" || q == "imagen-") {
                    bool entendida = true;
                    l.imagen = siONo(cs[i], q == "imagen-", &entendida);
                    if (!entendida) lec.dudas.push_back(cs[i]);
                } else if (q == "documento")
                    l.documento = cs[i];
                else if (q == "grupo" && !cs[i].empty())
                    l.grupo = cs[i];
            }
            if (completo.empty() && !l.apellido.empty())
                l.nombre = prolijo(nombre + " " + l.apellido);
            else if (completo.empty())
                completo = nombre;
        } else {
            completo = cs[0];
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
                // «#» o «##» solos no dicen ningún grupo: el renglón no cuenta.
                const std::size_t desde = entero[0] == '#' ? entero.find_first_not_of('#') : 0;
                if (desde == std::string::npos) continue;
                std::string t = entero[0] == '#' ? entero.substr(desde) : entero.substr(0, entero.size() - 1);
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

/// La parte de la grabación de cada uno, para separar su video y sus fotos: hasta que se saca su nombre
/// o se nombra a quien sigue. `vecino` = pasó pegado a alguien sin permiso de imagen: hay que mirarlo.
json cortes(const json& d) {
    const json& o = d["opciones"];
    const std::int64_t antes = num(o, "antesSeg", 8), margen = num(o, "margenSeg", 6);
    const std::int64_t largo = num(o, "segundosPorNombre", 40) + 20;
    // Quien toca siempre tarde (o temprano) corre a todos por igual.
    const std::int64_t ajuste = num(d["video"], "ajuste");
    struct Uno {
        const json *p, *g;
        std::size_t n;
    };
    std::vector<Uno> l;
    std::map<std::string, int> veces;
    for (const json& g : d["grupos"]) {
        std::size_t n = 0;
        for (const json& p : g["personas"]) {
            ++n;
            if (!seLlaman(g)) continue;
            ++veces[txt(g, "titulo") + "\x01" + clave(txt(p, "nombre"))];
            if (!txt(p, "grabaArchivo").empty()) l.push_back({&p, &g, n});
        }
    }
    std::stable_sort(l.begin(), l.end(), [](const Uno& x, const Uno& y) {
        return num(*x.p, "llamadoMs") < num(*y.p, "llamadoMs");
    });
    // Cuándo estuvo cada uno en la tarima, en la hora de la computadora: sirve aunque la grabación se haya cortado
    // entre uno y otro. Se cuenta a todos los nombrados, grabados o no.
    std::vector<const json*> todos;
    for (const json& g : d["grupos"])
        if (seLlaman(g))
            for (const json& p : g["personas"])
                if (txt(p, "estado") == "llamado") todos.push_back(&p);
    std::stable_sort(todos.begin(), todos.end(),
                     [](const json* x, const json* y) { return num(*x, "llamadoMs") < num(*y, "llamadoMs"); });
    struct Paso {
        std::int64_t desde, hasta; // ms
        std::string id;
    };
    std::vector<Paso> sinPermisoPasos;
    for (std::size_t k = 0; k < todos.size(); ++k) {
        const json& p = *todos[k];
        if (!sinPermiso(d, p)) continue;
        const std::int64_t ini = num(p, "llamadoMs");
        std::int64_t fin = ini + 2 * largo * 1000;
        if (k + 1 < todos.size()) fin = std::min(fin, num(*todos[k + 1], "llamadoMs"));
        if (const std::int64_t sac = num(p, "sacadoSeg", -1); sac >= 0 && num(p, "grabaSeg", -1) >= 0)
            fin = std::min(fin, ini + std::max<std::int64_t>(sac - num(p, "grabaSeg"), 15) * 1000);
        sinPermisoPasos.push_back({ini, fin, txt(p, "id")});
    }
    json salida = json::array();
    for (std::size_t i = 0; i < l.size(); ++i) {
        const json& p = *l[i].p;
        const std::int64_t nombrado = num(p, "grabaSeg"), sacado = num(p, "sacadoSeg", -1);
        const bool ultimo =
            i + 1 == l.size() || txt(*l[i + 1].p, "grabaArchivo") != txt(p, "grabaArchivo");
        // Con una pausa larga en el medio, o si es el último, un rato más y listo.
        std::int64_t hasta = nombrado + (ultimo ? largo : 2 * largo);
        if (!ultimo) hasta = std::min(hasta, num(*l[i + 1].p, "grabaSeg"));
        // Si sacaron su nombre, ahí terminó; pero el nombre a veces se saca enseguida y la persona sigue.
        if (sacado >= 0) hasta = std::min(hasta, std::max(sacado, nombrado + 15));
        std::int64_t desde = nombrado - antes;
        // Quien no tiene permiso de imagen no puede quedar en el video de otro: ni el de al lado, ni uno que pasó
        // rápido dos lugares antes, ni el que estaba cuando se cortó la grabación. Su paso, con el margen, se recorta.
        bool tras = false, ante = false;
        if (!sinPermiso(d, p)) {
            const std::int64_t cero = num(p, "llamadoMs") - nombrado * 1000; // el segundo 0 de su archivo, en ms
            for (const Paso& x : sinPermisoPasos) {
                if (x.id == txt(p, "id")) continue;
                const std::int64_t a0 = cero + desde * 1000, a1 = cero + hasta * 1000;
                if (x.hasta + margen * 1000 <= a0 || x.desde - margen * 1000 >= a1) continue;
                if (x.desde <= num(p, "llamadoMs")) {
                    tras = true;
                    desde = std::max(desde, (x.hasta - cero + 999) / 1000 + margen);
                } else {
                    ante = true;
                    hasta = std::min(hasta, (x.desde - cero) / 1000 - margen);
                }
            }
            if (hasta < desde) hasta = desde; // no queda nada sin esa persona: el plugin lo da por muy rápido
        }
        const std::string grupo = txt(*l[i].g, "titulo"), nombre = txt(p, "nombre");
        std::string archivo = grupo.empty() ? nombre : grupo + " - " + nombre;
        // Dos con el mismo nombre en el mismo curso: su número en la lista los distingue.
        if (veces[grupo + "\x01" + clave(nombre)] > 1)
            archivo += " (" + traducir("oficio", "n.º") + " " + std::to_string(l[i].n) + ")";
        const auto corrido = [&](std::int64_t s) { return std::max<std::int64_t>(0, s + ajuste); };
        json c = {{"id", p["id"]},
                  {"nombre", nombre},
                  {"grupo", grupo},
                  {"salida", archivo},
                  {"imagen", sinPermiso(d, p) ? "no" : txt(p, "imagen")},
                  {"vecino", tras || ante},
                  {"tras", tras},
                  {"ante", ante},
                  {"margen", margen},
                  {"archivo", p["grabaArchivo"]},
                  {"nombrado", corrido(nombrado)},
                  {"desde", corrido(desde)},
                  {"hasta", corrido(hasta)},
                  {"hecho", nullptr}};
        // Lo ya separado vale mientras el tramo sea el mismo.
        if (const auto s = p.find("separado"); s != p.end() && s->is_object() &&
                                               num(*s, "desde", -1) == c["desde"] && num(*s, "hasta", -1) == c["hasta"])
            c["hecho"] = *s;
        // Ya hay una carpeta suya (aunque los segundos hayan cambiado): si ahora no tiene permiso, hay que borrarla.
        if (const auto s = p.find("separado"); s != p.end() && s->is_object())
            c["quedo"] = !txt(*s, "video").empty() || num(*s, "fotos") > 0;
        salida.push_back(c);
    }
    return salida;
}

/// Los que se nombraron sin que se estuviera grabando: no hay de dónde sacar su video.
json sinGrabar(const json& d) {
    json l = json::array();
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (seLlaman(g) && txt(p, "estado") == "llamado" && txt(p, "grabaArchivo").empty())
                l.push_back({{"id", p["id"]}, {"nombre", p["nombre"]}, {"grupo", txt(g, "titulo")}});
    return l;
}

/// Un nombre como sale en la página de las familias, según lo que eligió la escuela.
std::string nombrePublico(const json& d, const json& p) {
    const std::string como = txt(d["opciones"], "publicar"), nombre = txt(p, "nombre");
    if (como == "completo") return nombre;
    if (como != "inicial") return {};
    const auto ps = palabras(aLetras(nombre));
    // El apellido, si se sabe cuál es; si no, la última palabra.
    const auto as = palabras(aLetras(txt(p, "apellido")));
    const Letras ap = !as.empty() ? as[0] : ps.size() > 1 ? ps.back() : Letras();
    if (ps.empty()) return {};
    return aTexto(ps[0]) + (ap.empty() ? "" : " " + aTexto(Letras(1, mayuscula(ap[0]))) + ".");
}
/// Un nombre como sale en el mural: la misma regla para la escena y para la página. En la escena puede ir
/// entero aunque en la página no; quien no tiene permiso de imagen, solo si la escuela lo eligió.
std::string nombreEnMural(const json& d, const json& p, bool enEscena) {
    const json& o = d["opciones"];
    if (sinPermiso(d, p) && txt(o, "muralSinImagen") != "si") return {};
    return enEscena && txt(o, "muralNombres") != "pagina" ? txt(p, "nombre") : nombrePublico(d, p);
}

/// Cómo se ve el mural: lo mismo para la escena (assets/graficos/mural-egresados) y para la página.
json mural(const json& d) {
    const json& o = d["opciones"];
    const std::string tema = txt(o, "muralTema");
    return {{"titulo", txt(o, "muralTitulo")},
            {"tema", tema.empty() ? "igual" : tema},
            {"quienes", txt(o, "muralQuienes") == "todos" ? "todos" : "nombrados"},
            {"grupo", txt(o, "muralGrupo")},
            {"nombres", txt(o, "muralNombres") == "pagina" ? "pagina" : "completo"},
            {"sinImagen", txt(o, "muralSinImagen") == "si" ? "si" : "no"},
            // Ya no queda nadie por nombrar: el mural se enciende entero. Quién faltó no se muestra.
            {"termino", !fila(d).empty() && pendientes(d).empty()},
            {"columnas", num(o, "muralColumnas")}};
}

/// La lámina de quien recibe el diploma (assets/graficos/lamina-egresado).
json lamina(const json& d) {
    const json& o = d["opciones"];
    const std::string tema = txt(o, "laminaTema");
    return {{"titulo", txt(o, "laminaTitulo")},
            {"tema", tema.empty() ? "igual" : tema},
            {"forma", txt(o, "laminaForma") == "costado" ? "costado" : "completa"},
            {"foto", si(o, "laminaFoto", true)},
            {"frase", si(o, "laminaFrase", true)}};
}

/// Lo que ve quien opera: cada persona con sus avisos, quién va y quiénes siguen.
json delOperador(const json& d, const Momento& m) {
    const std::string fuente = fuentePublicada(d);
    std::map<std::string, int> veces;
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            ++veces[claveSinOrden(txt(p, "nombre"))];
    int van = 0, total = 0, ausentes = 0, conAviso = 0, sinRevisar = 0, sinImagen = 0, sinDato = 0, sinElegir = 0;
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
                // Lo que alguien ya leyó y dejó así está bien así.
                if (si(p, "revisado")) continue;
                v["avisos"].push_back({{"tipo", a.tipo}, {"propone", a.propone}});
            }
            if (veces[claveSinOrden(txt(p, "nombre"))] > 1 && seLlaman(g) && !si(p, "revisado"))
                v["avisos"].push_back({{"tipo", "repetido"}, {"propone", ""}});
            v["porElegir"] = seLlaman(g) && porElegir(d, p);
            // De una autoridad sin dato no se pregunta: no se la esconde.
            v["cuidar"] = sinPermiso(d, p) && (seLlaman(g) || !porElegir(d, p));
            v["seg"] = segEnVideo(d, p, fuente);
            v["enlace"] = enlace(d, p, fuente);
            if (seLlaman(g)) {
                ++total;
                van += txt(p, "estado") == "llamado";
                ausentes += txt(p, "estado") == "ausente";
                sinImagen += txt(p, "imagen") == "no";
                sinDato += txt(p, "imagen").empty();
                sinElegir += porElegir(d, p);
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
    salida["sinDato"] = sinDato;
    // Hasta que una persona lo elija van como sin permiso, y se avisa.
    salida["sinDatoPorElegir"] = sinElegir;
    salida["prueba"] = porId.count(txt(d, "prueba")) ? porId[txt(d, "prueba")] : json(nullptr);
    // El primer plano espera a que baje quien no tiene permiso.
    // Aunque ya no haya nombre en pantalla: quien no tiene permiso puede seguir en la tarima.
    salida["esperando"] = m.ahoraMs < num(d, "cuidarHasta") &&
                          (!salida["actual"].is_object() || si(salida["actual"], "seLlama"));
    salida["cuidando"] = txt(d, "cuidando");
    // Lo que puso quien opera con el botón de lejos: queda hasta que toque «Volver a …».
    salida["lejosFijo"] = si(d, "lejos");
    salida["pausa"] = si(d, "pausa");
    salida["ultimaAccion"] = txt(d, "hizo");
    salida["sinGrabar"] = sinGrabar(d);
    salida["faltanSeg"] = static_cast<std::int64_t>(ps.size()) * num(d["opciones"], "segundosPorNombre", 40);
    salida["lectura"] = lectura(d);
    salida["cortes"] = cortes(d);
    salida["mural"] = mural(d);
    salida["lamina"] = lamina(d);
    salida["fotos"] = d.contains("fotos") ? d["fotos"] : json(nullptr);
    // Los del mural de la escena, con el nombre que corresponde.
    salida["enMural"] = json::array();
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (const std::string n = nombreEnMural(d, p, true); seLlaman(g) && !n.empty())
                salida["enMural"].push_back({{"id", p["id"]},
                                             {"n", n},
                                             {"g", g["id"]},
                                             {"t", txt(g, "titulo")},
                                             {"ya", txt(p, "estado") == "llamado"}});
    return salida;
}

/// Lo que ve la familia. Los nombres salen según `publicar` y nunca los de quien no dio permiso de
/// imagen. Un ausente sale como pendiente: que alguien faltó no se publica.
json publica(const json& d) {
    const std::string fuente = fuentePublicada(d);
    const bool ensayo = !d["ensayo"].is_null();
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
        std::map<std::string, int> iguales;
        for (const json& p : g["personas"])
            ++iguales[nombrePublico(d, p)];
        int n = 0;
        for (const json& p : g["personas"]) {
            ++n;
            const bool ya = !ensayo && txt(p, "estado") == "llamado";
            const std::string nombre = sinPermiso(d, p) ? std::string() : nombrePublico(d, p);
            const auto f = faltan.find(txt(p, "id"));
            gg["personas"].push_back(
                {{"id", publicoDe(p)},
                 {"nombre", nombre},
                 // Dos que se leen igual se distinguen por su número en la lista.
                 {"n", !nombre.empty() && iguales[nombre] > 1 ? n : 0},
                 {"mural", nombreEnMural(d, p, false)},
                 {"mencion", nombre.empty() ? "" : txt(p, "mencion")},
                 {"estado", ya ? "llamado" : "pendiente"},
                 // De un ausente no se publica que faltó, y tampoco se le dice que es el próximo: «todavía no».
                 {"faltan", ya || f == faltan.end() ? 0 : f->second},
                 // Con el enlace propio anda aunque no se publique ningún nombre.
                 {"seg", ya && !sinPermiso(d, p) ? segEnVideo(d, p, fuente) : -1}});
            ++total;
            van += ya;
        }
        grupos.push_back(gg);
    }
    const Visto x = ver(d, txt(d, "actual"));
    return {{"grupos", grupos},
            {"actual", !ensayo && x && seLlaman(*x.grupo) ? json(publicoDe(*x.persona)) : json(nullptr)},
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
            {"desde", ""},
            {"prueba", ""},
            {"tocadoMs", 0},
            {"sacadoMs", 0},
            {"cuidarHasta", 0},
            {"pausa", false},
            {"hizo", ""},
            {"ensayo", nullptr},
            {"atril", false},
            {"cambios", nullptr},
            {"video", {{"url", ""}, {"corre", 0}, {"ajuste", 0}}},
            {"opciones",
             {{"publicar", "nada"},
              {"segundosPorNombre", 40},
              {"escenaEntrega", ""},
              {"escenaSinImagen", ""},
              {"pagina", ""},
              {"locutor", true},
              {"sinDato", ""},
              {"esperaSeg", 10},
              {"margenSeg", 6},
              {"solemnes", nullptr},
              {"muralNombres", "completo"},
              {"muralSinImagen", "no"},
              {"antesSeg", 8}}}};
}

std::string hacer(json& d, const std::string& accion, const json& a, const Momento& m) {
    const auto noEsta = [] { return traducir("oficio", "Esa persona ya no está en la lista."); };
    const auto esTema = [](const std::string& v) {
        return v == "igual" || v == "patio" || v == "otono" || v == "primavera" || v == "gala";
    };
    const auto noEsTema = [] { return traducir("oficio", "tema: igual, patio, otono, primavera o gala."); };
    const auto sinGrupo = [] { return traducir("oficio", "Ese grupo ya no está."); };
    const Lugar l = buscar(d, txt(a, "id"));
    d["cambios"] = nullptr; // lo que dijo la acción de antes

    if (accion == "pegar" || accion == "comparar") {
        json otra = d;
        std::string error, bloqueo;
        json cambios = pegar(otra, a, error, bloqueo);
        if (!error.empty()) return error;
        // Lo que falta resolver se muestra al comparar; pegar no sigue hasta que se resuelva.
        if (!bloqueo.empty() && accion == "pegar") return bloqueo;
        cambios["bloqueo"] = bloqueo;
        if (accion == "pegar") d = std::move(otra);
        d["cambios"] = cambios;
        if (!buscar(d, txt(d, "actual"))) d["actual"] = "";
        if (!buscar(d, txt(d, "prueba"))) d["prueba"] = "";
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
        p["frase"] = prolijo(txt(a, "frase"));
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
        for (const char* k : {"mencion", "pronunciacion", "nota", "apellido", "frase", "foto"})
            if (cambios.contains(k)) p[k] = prolijo(txt(cambios, k));
        if (cambios.contains("imagen")) {
            const std::string v = txt(cambios, "imagen");
            p["imagen"] = v == "si" || v == "no" ? v : "";
            p.erase("autorizo"); // si vuelve a no saberse, se pregunta de nuevo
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
        for (const char* k : {"ultimo", "desde"}) {
            if (txt(d, k) != txt(a, "id")) continue; // el orden sigue desde el de antes
            std::string antes;
            for (const json* p : fila(d)) {
                if (txt(*p, "id") == txt(a, "id")) break;
                antes = txt(*p, "id");
            }
            d[k] = antes;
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
            if (!seLlaman(*g) && txt(d["opciones"], "muralGrupo") == txt(*g, "id")) d["opciones"]["muralGrupo"] = "";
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
        // El mural de ese curso vuelve a ser de todos: no queda apuntando a uno que no está.
        if (txt(d["opciones"], "muralGrupo") == txt(a, "id")) d["opciones"]["muralGrupo"] = "";
        d["grupos"].erase(static_cast<std::size_t>(g - &d["grupos"][0]));
    } else if (accion == "lejos") {
        // El botón de lejos, en la entrega: queda puesto aunque se nombre a otros, hasta «Volver a …».
        d["lejos"] = si(a, "si", true);
    } else if (accion == "atril") {
        d["atril"] = si(a, "si", true);
    } else if (accion == "siguiente") {
        // La barra apretada de más, o un doble toque: dos nombres en un segundo no son de verdad.
        const std::int64_t hace = m.ahoraMs - num(d, "tocadoMs");
        if (m.ahoraMs > 0 && num(d, "tocadoMs") > 0 && hace >= 0 && hace < 1000) return {};
        const auto ps = pendientes(d);
        // El botón dice a quién nombra: si mientras tanto la fila cambió (alguien no vino, alguien llegó), no se nombra
        // a otro.
        if (a.contains("id") && (ps.empty() || txt(*ps[0], "id") != txt(a, "id"))) {
            if (ps.empty()) return traducir("oficio", "Cambió la fila: ya no queda nadie por nombrar.");
            return ba::i18n::llenar(traducir("oficio", "Cambió la fila: ahora sigue %1. Tocá de nuevo para nombrarlo."),
                                    {txt(*ps[0], "nombre")});
        }
        d["tocadoMs"] = m.ahoraMs;
        d["atril"] = true;
        d["pausa"] = false;
        if (!ps.empty())
            llamar(d, buscar(d, txt(*ps[0], "id")), m);
        else if (txt(d, "actual").empty())
            return traducir("oficio", "Ya se nombró a todos.");
        else
            sacar(d, m);
    } else if (accion == "llamar") {
        if (!l) return noEsta();
        // Nombrar a alguien salteando a otros: los salteados no se pierden, quedan para el final.
        if (seLlaman(*l.grupo) && txt(l.persona(), "estado") == "pendiente" && num(l.persona(), "turno") == 0 &&
            !si(l.persona(), "alFinal")) {
            std::vector<std::string> antes;
            for (const json* p : pendientes(d)) {
                if (txt(*p, "id") == txt(a, "id")) break;
                if (num(*p, "turno") == 0 && !si(*p, "alFinal")) antes.push_back(txt(*p, "id"));
            }
            for (const std::string& id : antes)
                buscar(d, id).persona()["alFinal"] = true;
        }
        llamar(d, buscar(d, txt(a, "id")), m);
    } else if (accion == "probar") {
        // Ver cómo entra un nombre, sin que cuente: ni el minuto, ni la página, ni el mural.
        if (a.contains("id") && !l) return noEsta();
        if (a.contains("id") && !txt(d, "actual").empty())
            return traducir("oficio", "Hay un nombre en pantalla: sacalo primero.");
        d["prueba"] = txt(a, "id");
    } else if (accion == "pausa") {
        // Un número o unas palabras entre curso y curso: se saca el nombre y la fila espera.
        d["pausa"] = si(a, "si", true);
        if (si(d, "pausa")) sacar(d, m);
    } else if (accion == "bajo") {
        d["cuidarHasta"] = 0;
    } else if (accion == "anterior") {
        // Se apretó de más: el que está vuelve a estar pendiente y se muestra al de antes.
        const Lugar x = buscar(d, txt(d, "ultimo"));
        if (!x) return traducir("oficio", "Todavía no se nombró a nadie.");
        // Sin nadie en pantalla (se sacó el nombre), o con alguien que se volvió a mostrar: se vuelve a mostrar al
        // último, sin tocar el minuto de nadie. Solo un nombre recién puesto se deshace.
        if (txt(d, "actual").empty() || txt(d, "actual") != txt(d, "ultimo") || !si(d, "ultimoNuevo", true)) {
            std::string ver = txt(d, "actual").empty() ? txt(d, "ultimo") : std::string();
            std::int64_t cuando = -1;
            if (ver.empty())
                for (const json* p : fila(d))
                    if (txt(*p, "estado") == "llamado" && txt(*p, "id") != txt(d, "actual") && num(*p, "llamadoMs") >= cuando)
                        cuando = num(*p, "llamadoMs"), ver = txt(*p, "id");
            const Lugar y = buscar(d, ver);
            if (!y || txt(y.persona(), "estado") != "llamado") return traducir("oficio", "Todavía no se nombró a nadie.");
            const std::string ultimo = txt(d, "ultimo");
            llamar(d, y, m);
            d["ultimo"] = ultimo; // volver a mostrar no lo hace el último nombrado
            d["ultimoNuevo"] = false;
            d["tocadoMs"] = 0;
            return {};
        }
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
        if (const Lugar y = buscar(d, antes)) {
            llamar(d, y, m);
            y.persona()["sacadoSeg"] = -1; // en realidad no se fue
        } else {
            d["ultimo"] = "";
            d["actual"] = "";
        }
        sinLlamar(x.persona());
        volverADesde(d);
        d["ultimoNuevo"] = false;
        d["tocadoMs"] = 0;
    } else if (accion == "ocultar") {
        sacar(d, m);
        d["prueba"] = "";
    } else if (accion == "ausente") {
        const Lugar x = a.contains("id") ? l : buscar(d, txt(d, "actual"));
        if (!x) return a.contains("id") ? noEsta() : traducir("oficio", "No hay ningún nombre en pantalla.");
        json& p = x.persona();
        sinLlamar(p);
        p["estado"] = "ausente";
        p["turno"] = 0;
        p.erase("alFinal");
        if (txt(d, "actual") == txt(p, "id")) d["actual"] = "";
        if (txt(d, "ultimo") == txt(p, "id")) {
            // «Anterior» después de «No subió» muestra a quien pasó antes, no lo devuelve a la fila.
            std::int64_t cuando = -1;
            d["ultimo"] = "";
            for (const json* q : fila(d))
                if (txt(*q, "estado") == "llamado" && num(*q, "llamadoMs") >= cuando)
                    cuando = num(*q, "llamadoMs"), d["ultimo"] = (*q)["id"];
            d["ultimoNuevo"] = false;
        }
    } else if (accion == "llego") {
        if (!l) return noEsta();
        json& p = l.persona();
        sinLlamar(p);
        if (txt(a, "cuando") == "ahora") {
            // Sigue en su curso: solo pasa primero.
            std::int64_t t = 0;
            for (const json* x : fila(d))
                t = std::max(t, num(*x, "turno"));
            p["turno"] = t + 1;
            p.erase("alFinal");
        } else {
            const json copia = [&] { json x = p; x["turno"] = 0; x["alFinal"] = true; return x; }();
            auto& ps = (*l.grupo)["personas"];
            ps.erase(l.i);
            ps.push_back(copia);
        }
    } else if (accion == "pie") {
        // Lo marca con su teléfono quien ordena la fila al pie de la tarima. Nunca toca a quien ya se nombró.
        if (!l) return noEsta();
        const std::string que = txt(a, "que");
        const json p = l.persona();
        const std::string estado = txt(p, "estado");
        if (!seLlaman(*l.grupo) || estado == "llamado") return traducir("oficio", "Ya se lo nombró.");
        // El teléfono marca solo a quienes muestra: los cinco que siguen y quienes no vinieron.
        if (estado == "pendiente") {
            const auto ps = pendientes(d);
            bool ve = false;
            for (std::size_t i = 0; i < ps.size() && i < 5; ++i)
                ve = ve || txt(*ps[i], "id") == txt(p, "id");
            if (!ve) return traducir("oficio", "Desde el teléfono se marca solo a los que siguen.");
        }
        if (que == "esta" || que == "falta") {
            if (estado != "pendiente") return traducir("oficio", "Está entre quienes no vinieron.");
            l.persona()["pie"] = que == "esta" ? "esta" : "";
        } else if (que == "no_vino") {
            if (const std::string e = hacer(d, "ausente", {{"id", p["id"]}}, m); !e.empty()) return e;
            buscar(d, txt(p, "id")).persona()["pie"] = "no_vino";
        } else if (que == "llego_ahora" || que == "llego_final") {
            if (estado != "ausente") return traducir("oficio", "Sigue en la fila: no estaba entre quienes no vinieron.");
            if (const std::string e = hacer(d, "llego", {{"id", p["id"]}, {"cuando", que == "llego_ahora" ? "ahora" : "final"}}, m); !e.empty())
                return e;
            buscar(d, txt(p, "id")).persona()["pie"] = "esta";
        } else {
            return traducir("oficio", "que: esta, falta, no_vino, llego_ahora o llego_final.");
        }
    } else if (accion == "pie_volver") {
        // La cabina devuelve a la fila a todos los que se marcaron desde el teléfono como que no vinieron.
        int n = 0;
        for (json& g : d["grupos"])
            for (json& p : g["personas"])
                if (seLlaman(g) && txt(p, "estado") == "ausente" && txt(p, "pie") == "no_vino") {
                    sinLlamar(p);
                    p["turno"] = 0;
                    ++n;
                }
        if (n == 0) return traducir("oficio", "Nadie quedó marcado desde el teléfono.");
    } else if (accion == "ensayo") {
        if (si(a, "si", true)) {
            if (d["ensayo"].is_null()) {
                json antes = {{"ultimo", d["ultimo"]},
                              {"desde", d["desde"]},
                              {"orden", json::array()},
                              {"estados", json::object()}};
                for (json& g : d["grupos"]) {
                    json ids = json::array();
                    for (json& p : g["personas"]) {
                        json e = json::object();
                        for (const char* k : kDelEnsayo)
                            if (p.contains(k)) e[k] = p[k];
                        antes["estados"][txt(p, "id")] = e;
                        ids.push_back(p["id"]);
                        sinLlamar(p);
                        p["turno"] = 0;
                        p.erase("alFinal");
                    }
                    antes["orden"].push_back({g["id"], ids});
                }
                d["ultimo"] = d["desde"] = "";
                d["ensayo"] = antes;
            }
        } else if (!d["ensayo"].is_null() && si(a, "anotar")) {
            // Era de verdad: lo nombrado en el ensayo queda, con su minuto; lo de antes del ensayo, también.
            const json antes = d["ensayo"];
            for (json& g : d["grupos"])
                for (json& p : g["personas"])
                    if (txt(p, "estado") != "llamado")
                        if (const auto it = antes["estados"].find(txt(p, "id")); it != antes["estados"].end()) {
                            sinLlamar(p);
                            p.update(*it);
                        }
            d["ensayo"] = nullptr;
            d["prueba"] = "";
            return {};
        } else if (!d["ensayo"].is_null()) {
            // Se nombró a gente con la grabación andando: puede que no fuera un ensayo. Se pregunta antes de borrarlo.
            int grabados = 0;
            for (const json* p : fila(d))
                grabados += txt(*p, "estado") == "llamado" && num(*p, "grabaSeg", -1) >= 0;
            if (grabados > 0 && !si(a, "descartar"))
                return ba::i18n::llenar(traducir("oficio", "En el ensayo se nombró a %1 con la grabación andando. Si era de verdad, "
                                                           "anotalo (anotar); si era un ensayo, confirmá que se borra (descartar)."),
                                        {std::to_string(grabados)});
            const json antes = d["ensayo"];
            for (json& g : d["grupos"])
                for (json& p : g["personas"]) {
                    sinLlamar(p);
                    p["turno"] = 0;
                    p.erase("alFinal");
                    if (const auto it = antes["estados"].find(txt(p, "id")); it != antes["estados"].end())
                        p.update(*it);
                }
            volverAlOrden(d, antes["orden"]);
            d["ultimo"] = antes["ultimo"];
            d["desde"] = antes["desde"];
            d["ensayo"] = nullptr;
        }
        d["prueba"] = "";
        d["pausa"] = false;
        d["cuidarHasta"] = d["tocadoMs"] = 0;
        d["actual"] = "";
    } else if (accion == "reiniciar" && a.contains("lista") && !si(a, "lista", true)) {
        // Repetir el acto con otra gente: quedan las escenas, el mural y la lámina. Ni la gente, ni su video, ni la
        // carpeta, ni la página, ni las fotos, ni lo que se eligió sobre el permiso de quien no contestó.
        const json o = d["opciones"];
        d = vacio();
        for (const char* k : {"segundosPorNombre", "escenaEntrega", "escenaSinImagen", "locutor", "esperaSeg", "margenSeg",
                              "solemnes", "taparCaras", "antesSeg", "muralTema", "muralQuienes", "muralNombres",
                              "muralSinImagen", "muralTitulo", "muralColumnas", "laminaTema", "laminaForma", "laminaTitulo",
                              "laminaFoto", "laminaFrase"})
            if (o.contains(k)) d["opciones"][k] = o[k];
    } else if (accion == "reiniciar") {
        // Con la misma gente: sin marcas de quién pasó. Si es para otro acto (lista: true), tampoco el video de este.
        if (a.contains("lista")) {
            d["video"] = vacio()["video"];
            d.erase("carpetaVideos");
        }
        for (json& g : d["grupos"])
            for (json& p : g["personas"]) {
                sinLlamar(p);
                p["turno"] = 0;
                p.erase("alFinal");
            }
        d["ultimo"] = d["desde"] = d["actual"] = d["prueba"] = "";
        d["ensayo"] = nullptr;
        d["cuidarHasta"] = d["tocadoMs"] = 0;
        d["atril"] = d["pausa"] = false;
    } else if (accion == "video") {
        if (a.contains("url")) d["video"]["url"] = prolijo(txt(a, "url"));
        if (a.contains("ajuste"))
            d["video"]["ajuste"] = std::clamp<std::int64_t>(num(a, "ajuste"), -60, 60);
        if (a.contains("id")) {
            if (!l) return noEsta();
            const json& p = l.persona();
            // El video publicado es el de esa persona: la salida en vivo, o la grabación si se dice («de»).
            const bool vivo = txt(a, "de") != "grabacion" && num(p, "vivoSeg", -1) >= 0;
            const std::int64_t base = vivo ? num(p, "vivoSeg") : num(p, "grabaSeg", -1);
            if (base < 0)
                return traducir("oficio",
                                "De esa persona no quedó el minuto: no se estaba grabando ni transmitiendo.");
            d["video"]["corre"] = num(a, "seg") - base - num(d["video"], "ajuste");
            d["video"]["fuente"] = fuenteDe(p, vivo);
        }
    } else if (accion == "separado") {
        if (!a.contains("lista") || !a["lista"].is_array()) return traducir("oficio", "Falta la lista.");
        for (const json& x : a["lista"])
            if (const Lugar p = buscar(d, txt(x, "id")); p && si(x, "borrado"))
                p.persona().erase("separado"); // se borró su carpeta
            else if (p)
                p.persona()["separado"] = {{"desde", num(x, "desde", -1)},
                                           {"hasta", num(x, "hasta", -1)},
                                           {"video", txt(x, "video")},
                                           {"fotos", num(x, "fotos")},
                                           {"problema", txt(x, "problema")},
                                           {"mirar", si(x, "mirar")}};
        if (a.contains("carpeta")) d["carpetaVideos"] = txt(a, "carpeta");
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
        if (a.contains("esperaSeg")) o["esperaSeg"] = std::clamp<std::int64_t>(num(a, "esperaSeg"), 0, 60);
        if (a.contains("margenSeg")) o["margenSeg"] = std::clamp<std::int64_t>(num(a, "margenSeg"), 0, 30);
        if (a.contains("sinDato")) {
            o["sinDato"] = txt(a, "sinDato") == "no" ? "no" : "si";
            // Queda cuándo se dijo que autorizaron y de cuántos: es una decisión sobre menores.
            int cuantos = 0;
            for (json& g : d["grupos"])
                for (json& p : g["personas"]) {
                    if (txt(o, "sinDato") == "no") p.erase("autorizo");
                    else if (seLlaman(g) && porElegir(d, p)) p["autorizo"] = true, ++cuantos;
                }
            if (txt(o, "sinDato") == "no") o["autorizaron"] = json::array();
            else if (cuantos > 0) o["autorizaron"].push_back({{"ms", m.ahoraMs}, {"cuantos", cuantos}});
        }
        if (a.contains("solemnes")) o["solemnes"] = a["solemnes"].is_array() ? a["solemnes"] : json(nullptr);
        if (a.contains("taparCaras")) o["taparCaras"] = si(a, "taparCaras");
        if (a.contains("locutor")) o["locutor"] = si(a, "locutor", true);
    } else if (accion == "fotos") {
        return buscarFotos(d, txt(a, "carpeta"));
    } else if (accion == "lamina") {
        json& o = d["opciones"];
        if (a.contains("tema")) {
            if (!esTema(txt(a, "tema"))) return noEsTema();
            o["laminaTema"] = txt(a, "tema");
        }
        if (a.contains("forma")) o["laminaForma"] = txt(a, "forma") == "costado" ? "costado" : "completa";
        if (a.contains("titulo")) o["laminaTitulo"] = prolijo(txt(a, "titulo"));
        if (a.contains("foto")) o["laminaFoto"] = si(a, "foto", true);
        if (a.contains("frase")) o["laminaFrase"] = si(a, "frase", true);
    } else if (accion == "mural") {
        json& o = d["opciones"];
        if (a.contains("tema")) {
            if (!esTema(txt(a, "tema"))) return noEsTema();
            o["muralTema"] = txt(a, "tema");
        }
        if (a.contains("quienes")) o["muralQuienes"] = txt(a, "quienes") == "todos" ? "todos" : "nombrados";
        if (a.contains("nombres")) o["muralNombres"] = txt(a, "nombres") == "pagina" ? "pagina" : "completo";
        if (a.contains("sinImagen")) o["muralSinImagen"] = txt(a, "sinImagen") == "si" ? "si" : "no";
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

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    const json antes = d;
    std::string error;
    for (json& g : d["grupos"])
        for (json& p : g["personas"])
            if (txt(p, "clave").empty()) p["clave"] = clavePublica();
    try {
        error = hacer(d, accion, a, m);
    } catch (const json::exception&) {
        throw; // eso lo explica Oficio.cpp
    } catch (const std::exception&) {
        // Algo que no se esperaba en lo pegado no puede cerrar el programa en pleno acto: queda todo como estaba.
        d = antes;
        return traducir("oficio", "No se pudo hacer eso con estos datos. No cambió nada.");
    }
    // Para que «Deshacer» pueda decir qué va a deshacer.
    if (error.empty() && d != antes) d["hizo"] = accion;
    return error;
}

json archivo(const json& d, const std::string& cual, const Momento&) {
    const auto permiso = [](const json& p) {
        return txt(p, "imagen") == "si"   ? traducir("oficio", "Sí")
               : txt(p, "imagen") == "no" ? traducir("oficio", "No")
                                          : traducir("oficio", "Sin dato");
    };
    if (cual == "planilla") {
        std::string t = "\xEF\xBB\xBF";
        for (const std::string& x :
             {traducir("oficio", "Grupo"), traducir("oficio", "Nº"),
              traducir("oficio", "Nombre como va a salir en pantalla"), traducir("oficio", "Cómo se dice"),
              traducir("oficio", "Mención"), traducir("oficio", "Permiso de imagen"),
              traducir("oficio", "¿Está bien escrito? Firma")})
            t += celda(x) + ";";
        t += "\r\n";
        for (const json& g : d["grupos"]) {
            int n = 0;
            for (const json& p : g["personas"])
                t += celda(txt(g, "titulo")) + ";" + std::to_string(++n) + ";" + celda(txt(p, "nombre")) +
                     ";" + celda(txt(p, "pronunciacion")) + ";" + celda(txt(p, "mencion")) + ";" +
                     permiso(p) + ";;\r\n";
        }
        return {{"nombre", traducir("oficio", "Nombres para revisar") + ".csv"}, {"texto", t}};
    }
    if (cual == "sin_permiso") {
        // Para quien saca fotos y para la cabina: a quién no mostrar de cerca, y de quién no se sabe.
        std::string t = "\xEF\xBB\xBF";
        for (const std::string& x : {traducir("oficio", "Grupo"), traducir("oficio", "Nº"),
                                     traducir("oficio", "Nombre"), traducir("oficio", "Permiso de imagen")})
            t += celda(x) + ";";
        t += "\r\n";
        for (const json& g : d["grupos"]) {
            int n = 0;
            for (const json& p : g["personas"]) {
                ++n;
                if (seLlaman(g) && txt(p, "imagen") != "si")
                    t += celda(txt(g, "titulo")) + ";" + std::to_string(n) + ";" + celda(txt(p, "nombre")) +
                         ";" + permiso(p) + ";\r\n";
            }
        }
        return {{"nombre", traducir("oficio", "Sin permiso de imagen") + ".csv"}, {"texto", t}};
    }
    if (cual == "minutos") {
        const std::string fuente = fuentePublicada(d);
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
                const std::int64_t gr = num(p, "grabaSeg", -1), v = segEnVideo(d, p, fuente);
                t += celda(txt(g, "titulo")) + ";" + celda(txt(p, "nombre")) + ";" + (gr < 0 ? "" : hms(gr)) +
                     ";" + (v < 0 ? "" : hms(v)) + ";" + celda(enlace(d, p, fuente)) + ";\r\n";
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
                               publicoDe(p)) +
                         ";\r\n";
        return {{"nombre", traducir("oficio", "Enlace de cada familia") + ".csv"}, {"texto", t}};
    }
    return nullptr;
}

json vista(const json& d, const Momento& m) {
    json v = publica(d);
    v["privado"] = delOperador(d, m);
    v["privado"]["carpetaVideos"] = txt(d, "carpetaVideos");
    v["privado"]["tema"] = m.tema;
    return v;
}

json rotulos(const json& v) {
    const json &pr = v["privado"], &p = pr["actual"];
    // Una prueba muestra el nombre y nada más.
    const json& visto = p.is_object() ? p : pr["prueba"];
    json r = json::array();
    if (visto.is_object()) {
        const std::string abajo = txt(visto, "mencion").empty() ? txt(visto, "grupo") : txt(visto, "mencion");
        if (p.is_object() && si(p, "seLlama")) {
            // Sin permiso de imagen se ve el plano general mientras pasa, y hasta que baja. Lo demás es un solo pedido
            // para toda la entrega: si alguien pone otra escena a mano, el nombre siguiente no se la pisa.
            const bool cuidar = si(p, "cuidar") || si(pr, "esperando");
            const bool lejos = cuidar || si(pr, "lejosFijo");
            const std::string escena = txt(pr["opciones"], lejos ? "escenaSinImagen" : "escenaEntrega");
            const std::string para = cuidar ? (si(p, "cuidar") ? txt(p, "id") : txt(pr, "cuidando")) + " lejos"
                                     : lejos ? std::string("a mano") : std::string("entrega");
            if (!escena.empty()) r.push_back({{"escena", escena}, {"para", para}, {"cuidar", cuidar}});
        }
        r.push_back({{"grafico", "zocalo"}, {"valores", {{"nombre", visto["nombre"]}, {"cargo", abajo}}}});
    } else {
        r.push_back({{"ocultar", "zocalo"}});
    }
    // Se sacó el nombre, se hizo una pausa o terminó la entrega, y quien no tiene permiso todavía no bajó.
    if (!(p.is_object() && si(p, "seLlama")) && si(pr, "esperando") && !txt(pr["opciones"], "escenaSinImagen").empty())
        r.insert(r.begin(), json::object({{"escena", txt(pr["opciones"], "escenaSinImagen")},
                                          {"para", txt(pr, "cuidando") + " lejos"},
                                          {"cuidar", true}}));
    // El mural se dibuja solo si una escena lo tiene. En un ensayo también: es para verlo. Sin nadie, vacío.
    const json& mu = pr["mural"];
    const std::string tema = txt(mu, "tema");
    r.push_back({{"grafico", "mural-egresados"},
                 {"valores",
                  {{"titulo", mu["titulo"]},
                   {"tema", tema == "igual" ? txt(pr, "tema") : tema},
                   {"quienes", mu["quienes"]},
                   {"grupo", mu["grupo"]},
                   {"termino", si(mu, "termino") ? "si" : ""},
                   {"columnas", std::to_string(num(mu, "columnas"))},
                   {"personas", pr["enMural"].dump(-1, ' ', false, json::error_handler_t::replace)},
                   {"actual", p.is_object() && si(p, "seLlama") ? txt(p, "id") : ""}}}});
    // La lámina: su foto y su frase mientras está; entre uno y otro, el título solo.
    const json& la = pr["lamina"];
    const std::string temaLamina = txt(la, "tema");
    const bool hay = visto.is_object();
    r.push_back({{"grafico", "lamina-egresado"},
                 {"valores",
                  {{"titulo", la["titulo"]},
                   {"tema", temaLamina == "igual" ? txt(pr, "tema") : temaLamina},
                   {"forma", la["forma"]},
                   {"nombre", hay ? txt(visto, "nombre") : ""},
                   {"mencion", hay ? txt(visto, "mencion") : ""},
                   {"curso", hay ? txt(visto, "grupo") : ""},
                   {"frase", hay && si(la, "frase", true) ? txt(visto, "frase") : ""},
                   // Sin permiso de imagen no hay foto, elija lo que elija la escuela.
                   {"foto", hay && si(la, "foto", true) && !si(visto, "cuidar") ? txt(visto, "foto") : ""}}}});
    // El locutor lee siempre lo mismo que se ve. Hasta que se lo pasan, el atril tiene sus palabras de apertura.
    if (si(pr["opciones"], "locutor", true) && si(pr, "atril") && num(pr, "total") > 0)
        r.push_back({{"prompter", pr["lectura"]}, {"titulo", traducir("oficio", "Los nombres")}});
    return r;
}

json acciones() {
    return {
        {"pegar", "texto: un nombre por renglón o las columnas de una planilla (apellido, nombre, curso, "
                  "mención, pronunciación, frase, permiso de imagen); "
                  "«6.º A:» solo en su renglón empieza un grupo. Pone la lista al día sin perder lo de quien "
                  "ya estaba. "
                  "Opcional: grupo (id), titulo, clase (egresados|autoridades), modo (actualizar|sumar), columnas "
                  "(sin fila de títulos: apellido, nombre o completo), columnaImagen y columnaNombre (el título de la "
                  "columna, si `cambios` pide elegirla), distintos (ids que no son la misma persona que la otra escritura "
                  "parecida), aunqueSalgan (true: confirma que sale alguien sin permiso de imagen). Si `cambios.bloqueo` "
                  "dice algo, no se pega hasta resolverlo: comparar antes"},
        {"comparar", "lo mismo que pegar, sin tocar nada: en `cambios` quién entra, quién sale, a quién le cambia la "
                     "escritura (parecido: se tomó como la misma persona), cuántos Sí, No y sin dato de permiso hay, las "
                     "celdas del permiso que no se entendieron y `bloqueo`, lo que hay que resolver antes de pegar"},
        {"agregar",
         "nombre; opcional: grupo, mencion, pronunciacion, nota, frase, imagen (si|no), antesDe o despuesDe (id)"},
        {"editar", "id y lo que cambia: nombre, apellido, mencion, pronunciacion, nota (no sale al aire), "
                   "imagen (si|no), frase y foto (ruta de una imagen de esta computadora) para su lámina"},
        {"aceptar", "id: deja el nombre como lo propone su aviso. Solo si una persona lo confirmó"},
        {"revisar", "id o grupo (sin nada, todos), si: alguien de la institución lo leyó y está bien"},
        {"quitar", "id"},
        {"mover", "id y lugar (desde 0) o paso (-1, 1); grupo para pasarlo a otro"},
        {"ordenar", "grupo: por apellido. En `cambios.supuestos`, de quiénes no se sabía cuál es"},
        {"grupo", "titulo, clase; con id lo cambia, con lugar lo mueve"},
        {"quitar_grupo", "id"},
        {"atril", "si: pasa los nombres al teleprompter del locutor antes del primero (después van solos)"},
        {"siguiente", "nombra al que toca y lo pone en pantalla. Con id, solo si ese es el que toca (si la fila cambió, "
                      "no nombra a nadie y dice quién sigue)"},
        {"anterior", "se apretó de más: vuelve al de antes. Sin nadie en pantalla, vuelve a mostrar al último sin tocar su minuto"},
        {"lejos", "si: la escena de quien no tiene permiso queda puesta para todos, aunque se nombre a otros, hasta si: false"},
        {"pie_volver", "devuelve a la fila a todos los que se marcaron desde el teléfono como que no vinieron"},
        {"ocultar", "saca el nombre de la pantalla"},
        {"llamar", "id: lo nombra ahora, aunque no le toque"},
        {"probar", "id: muestra ese nombre en pantalla para ver cómo entra, sin que cuente; sin id, lo saca"},
        {"bajo", "quien no tiene permiso de imagen ya bajó: vuelve el primer plano sin esperar"},
        {"ausente", "id (sin id, el que está en pantalla): lo saltea"},
        {"pausa", "si: corta la entrega entre curso y curso; sigue con «siguiente»"},
        {"llego", "id, cuando (ahora|final): sigue en su curso; ahora = pasa primero"},
        {"pie", "lo que marca desde su teléfono quien ordena la fila al pie de la tarima (plugin «fila-egresados»): id, "
                "que (esta, falta, no_vino, llego_ahora, llego_final). No toca a quien ya se nombró"},
        {"ensayo", "si: al terminar, todo vuelve a como estaba, también el orden. Si en el ensayo se nombró a alguien con la "
                   "grabación andando, al apagarlo hay que decir anotar (era de verdad: queda) o descartar (se borra)"},
        {"reiniciar", "nadie nombrado todavía. lista: false (repetir el acto con otra gente): sin la gente, el video, la "
                      "carpeta, la página ni las fotos; quedan las escenas, el mural y la lámina"},
        {"video", "url del video publicado; id y seg (en qué segundo aparece esa persona) corrigen el minuto "
                  "de todos en ese video; ajuste (segundos, -60 a 60): se tocó siempre tarde o temprano, corre "
                  "también los videos y las fotos"},
        {"separado", "lo anota el plugin «fotos-egresados» al terminar"},
        {"mural", "cómo se ve el mural de egresados, en la escena y en la página: titulo, tema (igual al elegido, "
                  "patio, otono, primavera o gala), quienes (nombrados: se van sumando; todos: los que faltan, "
                  "apagados hasta que termina), grupo (id, o vacío para todos), columnas (0 = solas), nombres "
                  "(completo; pagina: igual que en la página), sinImagen (no: quien no dio permiso no está; si)"},
        {"fotos", "carpeta: busca ahí la foto de cada uno por el nombre del archivo («Acosta Abril.jpg»). En `fotos` "
                  "dice quién quedó sin foto y qué archivos no se sabe de quién son. No copia nada; vacía, las saca"},
        {"lamina", "cómo se ve la lámina de quien recibe el diploma (gráfico «lamina-egresado»): forma (completa: toda "
                   "la pantalla; costado: sobre la cámara), tema (como el mural), titulo (se ve entre uno y otro), "
                   "foto y frase (si van). Quien no dio permiso de imagen sale siempre sin foto"},
        {"opciones", "publicar (nada|inicial|completo: qué nombres ve la familia en la página), "
                     "segundosPorNombre, antesSeg, locutor, sinDato (si|no: cómo cuenta quien no contestó por el "
                     "permiso; `si` vale para quienes ya están. `sinDatoPorElegir` dice de cuántos nadie eligió: van como sin "
                     "permiso; preguntalo), esperaSeg (hasta volver al primer plano), margenSeg (alrededor de quien no dio "
                     "permiso, en videos y fotos), taparCaras (en la transmisión se tapan todas mientras pasa quien no tiene permiso; "
                     "antes de salir en vivo), solemnes (nombres de momentos sin nombres en pantalla), "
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
