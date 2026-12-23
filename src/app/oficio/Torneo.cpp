// ============================================================================
// src/app/oficio/Torneo.cpp — el torneo: equipos, partidos, resultados, tablas y la llave
//
// Un partido no guarda «juega Norte»: guarda de dónde sale cada lado ({equipo}, {gana: p3},
// {pierde: p3}, {grupo, puesto} o {libre}), y quién es se calcula cada vez. Así corregir un
// resultado corrige lo que sigue, y no hay dos verdades.
//
// Lo que no se permite: que una corrección cambie quién jugó un partido que ya empezó. Se
// compara antes y después (`jugados`) y, si cambia, la acción devuelve el error.
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>

namespace ba::app::oficio {
namespace {

using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

const char* const kColores[] = {"#137a3e", "#c81e2b", "#0f62a8", "#f2b705", "#6b2fa0", "#e8641b",
                                "#0e8c8c", "#17202e", "#d6417e", "#7a4b22", "#5b8c1e", "#5a6b7b"};

struct Deporte {
    const char* id;
    std::vector<std::string> tiempos; ///< en orden; el último es el final
    int minutos;                      ///< lo que dura cada tiempo jugado (0 = sin reloj)
    int gana, empata, pierde;
    std::vector<int> vale; ///< lo que puede sumar un tanto
};
const std::vector<Deporte>& deportes() {
    static const std::vector<Deporte> t{
        {"futbol", {"1T", "ET", "2T", "Final"}, 45, 3, 1, 0, {1}},
        {"futsal", {"1T", "ET", "2T", "Final"}, 20, 3, 1, 0, {1}},
        {"handbol", {"1T", "ET", "2T", "Final"}, 30, 2, 1, 0, {1}},
        {"hockey", {"1C", "2C", "ET", "3C", "4C", "Final"}, 15, 3, 1, 0, {1}},
        {"basquet", {"1C", "2C", "ET", "3C", "4C", "Final"}, 10, 2, 0, 1, {1, 2, 3}},
        {"rugby", {"1T", "ET", "2T", "Final"}, 40, 4, 2, 0, {5, 2, 3}},
        {"voley", {"1S", "2S", "3S", "4S", "5S", "Final"}, 0, 3, 0, 0, {1}},
        {"otro", {"1T", "ET", "2T", "Final"}, 0, 3, 1, 0, {1}}};
    return t;
}
const Deporte& deporteDe(const json& d) {
    const std::string id = texto(d, "deporte");
    for (const Deporte& x : deportes())
        if (id == x.id) return x;
    return deportes().front();
}

json vacio() {
    return {{"nombre", ""},         {"deporte", "futbol"},      {"formato", "eliminacion"},  {"minutos", 45},
            {"clasifican", 2},      {"equipos", json::array()}, {"partidos", json::array()}, {"enJuego", ""},
            {"grupoEnPantalla", ""}};
}

// --- Quién juega ------------------------------------------------------------------------

struct Calculo {
    const json& d;
    std::map<std::string, const json*> partidos;
    std::map<std::string, json> tablas;  ///< grupo → filas en orden
    std::map<std::string, bool> cerrado; ///< grupo → se jugaron todos

    explicit Calculo(const json& doc) : d(doc) {
        for (const auto& p : d["partidos"])
            partidos[texto(p, "id")] = &p;
        for (const auto& p : d["partidos"])
            if (texto(p, "fase") == "grupo") cerrado.emplace(texto(p, "grupo"), true);
        for (auto& [g, c] : cerrado)
            tablas[g] = tabla(g, c);
    }

    /// El id del equipo de ese lado, o "" si todavía no se sabe.
    std::string equipo(const json& lado) const {
        if (lado.contains("equipo")) return texto(lado, "equipo");
        if (lado.contains("gana") || lado.contains("pierde")) {
            const bool gana = lado.contains("gana");
            const auto it = partidos.find(texto(lado, gana ? "gana" : "pierde"));
            if (it == partidos.end()) return {};
            const std::string g = ganador(*it->second);
            if (g != "local" && g != "visitante") return {};
            return equipo((*it->second)[(g == "local") == gana ? "local" : "visitante"]);
        }
        if (lado.contains("grupo")) {
            const auto it = tablas.find(texto(lado, "grupo"));
            const int puesto = entero(lado, "puesto", 1);
            if (it == tablas.end() || !cerrado.at(it->first) || puesto > static_cast<int>(it->second.size()))
                return {};
            return texto(it->second[static_cast<std::size_t>(puesto - 1)], "equipo");
        }
        return {};
    }
    static bool libre(const json& p) {
        return p["local"].contains("libre") || p["visitante"].contains("libre");
    }
    /// «local», «visitante», «empate» o "" (no terminó).
    static std::string ganador(const json& p) {
        if (p["visitante"].contains("libre")) return "local";
        if (p["local"].contains("libre")) return "visitante";
        if (texto(p, "estado") != "final") return {};
        const int l = entero(p, "tantosLocal"), v = entero(p, "tantosVisitante");
        if (l != v) return l > v ? "local" : "visitante";
        if (p["penales"].is_object())
            return entero(p["penales"], "local") > entero(p["penales"], "visitante") ? "local" : "visitante";
        return "empate";
    }
    std::string nombre(const std::string& id, const char* clave = "nombre") const {
        const json* e = porId(d["equipos"], id);
        return e != nullptr ? texto(*e, clave) : std::string();
    }
    /// Lo que se escribe en ese lado: el equipo, o de dónde va a salir.
    std::string escrito(const json& lado) const {
        if (const std::string e = equipo(lado); !e.empty()) return nombre(e);
        if (lado.contains("libre")) return traducirEvento("oficio", "Libre");
        if (lado.contains("gana") || lado.contains("pierde")) {
            const bool gana = lado.contains("gana");
            const auto it = partidos.find(texto(lado, gana ? "gana" : "pierde"));
            const std::string n = it == partidos.end() ? "?" : texto(*it->second, "n");
            return llenar(gana ? traducirEvento("oficio", "Ganador del partido %1")
                               : traducirEvento("oficio", "Perdedor del partido %1"),
                          {n});
        }
        if (lado.contains("grupo"))
            return llenar(traducirEvento("oficio", "%1.º del grupo %2"),
                          {texto(lado, "puesto"), texto(lado, "grupo")});
        return {};
    }

   private:
    json tabla(const std::string& grupo, bool& completo) const {
        const Deporte& dep = deporteDe(d);
        struct Fila {
            std::string equipo;
            int orden = 0, pj = 0, g = 0, e = 0, p = 0, gf = 0, gc = 0, pts = 0, entre = 0, sorteo = 0;
        };
        std::vector<Fila> f;
        const auto fila = [&f](const std::string& id) -> Fila* {
            for (Fila& x : f)
                if (x.equipo == id) return &x;
            return nullptr;
        };
        for (const auto& eq : d["equipos"])
            if (texto(eq, "grupo") == grupo) {
                Fila x;
                x.equipo = texto(eq, "id");
                x.orden = static_cast<int>(f.size());
                x.sorteo = entero(eq, "sorteo");
                f.push_back(x);
            }
        std::vector<const json*> jugados;
        completo = true;
        for (const auto& p : d["partidos"]) {
            if (texto(p, "fase") != "grupo" || texto(p, "grupo") != grupo) continue;
            if (texto(p, "estado") != "final") {
                completo = false;
                continue;
            }
            Fila* l = fila(texto(p["local"], "equipo"));
            Fila* v = fila(texto(p["visitante"], "equipo"));
            if (l == nullptr || v == nullptr) continue;
            jugados.push_back(&p);
            const int tl = entero(p, "tantosLocal"), tv = entero(p, "tantosVisitante");
            ++l->pj, ++v->pj;
            l->gf += tl, l->gc += tv, v->gf += tv, v->gc += tl;
            if (tl == tv) {
                ++l->e, ++v->e;
                l->pts += dep.empata, v->pts += dep.empata;
            } else {
                Fila *g = tl > tv ? l : v, *q = tl > tv ? v : l;
                ++g->g, ++q->p;
                g->pts += dep.gana, q->pts += dep.pierde;
            }
        }
        const auto igual = [](const Fila& a, const Fila& b) {
            return a.pts == b.pts && a.gf - a.gc == b.gf - b.gc && a.gf == b.gf;
        };
        // Lo jugado entre los que siguen iguales en puntos, diferencia y tantos.
        for (const json* p : jugados) {
            Fila* l = fila(texto((*p)["local"], "equipo"));
            Fila* v = fila(texto((*p)["visitante"], "equipo"));
            if (!igual(*l, *v)) continue;
            const int dif = entero(*p, "tantosLocal") - entero(*p, "tantosVisitante");
            l->entre += dif > 0 ? 1 : dif < 0 ? -1 : 0;
            v->entre += dif < 0 ? 1 : dif > 0 ? -1 : 0;
        }
        std::sort(f.begin(), f.end(), [](const Fila& a, const Fila& b) {
            const int da = a.gf - a.gc, db = b.gf - b.gc;
            if (a.pts != b.pts) return a.pts > b.pts;
            if (da != db) return da > db;
            if (a.gf != b.gf) return a.gf > b.gf;
            if (a.entre != b.entre) return a.entre > b.entre;
            if (a.sorteo != b.sorteo) return a.sorteo > b.sorteo;
            return a.orden < b.orden;
        });
        const bool pasan = texto(d, "formato") == "grupos";
        const int clasifican = entero(d, "clasifican", 2);
        json out = json::array();
        for (std::size_t i = 0; i < f.size(); ++i) {
            const Fila& x = f[i];
            const auto empata = [&](std::size_t j) {
                return j < f.size() && igual(f[j], x) && f[j].entre == x.entre && f[j].sorteo == x.sorteo;
            };
            out.push_back(
                {{"pos", static_cast<int>(i) + 1},
                 {"equipo", x.equipo},
                 {"pj", x.pj},
                 {"g", x.g},
                 {"e", x.e},
                 {"p", x.p},
                 {"gf", x.gf},
                 {"gc", x.gc},
                 {"dif", x.gf - x.gc},
                 {"pts", x.pts},
                 {"clasifica", pasan && static_cast<int>(i) < clasifican},
                 // Nada los separa: el orden es el de carga hasta que se sortee.
                 {"empatado", completo && x.pj > 0 && ((i > 0 && empata(i - 1)) || empata(i + 1))}});
        }
        return out;
    }
};

/// Quiénes jugaron cada partido que ya empezó: no puede cambiar por corregir otro.
std::map<std::string, std::string> jugados(const json& d) {
    const Calculo c(d);
    std::map<std::string, std::string> out;
    for (const auto& p : d["partidos"])
        if (!Calculo::libre(p) && texto(p, "estado") != "pendiente")
            out[texto(p, "id")] = c.equipo(p["local"]) + "/" + c.equipo(p["visitante"]);
    return out;
}

// --- Armar --------------------------------------------------------------------------------

/// «San Martín del Sur» → «SMS»; «Los Ceibos» → «CEI»; «Ñandú» → «ÑAN».
std::string siglaDe(const std::string& nombre) {
    std::vector<std::vector<std::string>> palabras(1);
    for (std::size_t i = 0; i < nombre.size();) {
        const auto b = static_cast<unsigned char>(nombre[i]);
        const std::size_t n = b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4;
        std::string l = nombre.substr(i, n);
        i += n;
        if (l == " " || l == "-" || l == ".") {
            if (!palabras.back().empty()) palabras.emplace_back();
            continue;
        }
        if (n == 1 && l[0] >= 'a' && l[0] <= 'z') l[0] = static_cast<char>(l[0] - 32);
        // à…þ → À…Þ (menos ÷): el segundo byte, 0x20 menos.
        else if (n == 2 && b == 0xC3 && static_cast<unsigned char>(l[1]) >= 0xA0 &&
                 static_cast<unsigned char>(l[1]) != 0xB7)
            l[1] = static_cast<char>(l[1] - 0x20);
        palabras.back().push_back(l);
    }
    if (palabras.back().empty()) palabras.pop_back();
    if (palabras.empty()) return {};
    std::string s;
    if (palabras.size() >= 3) {
        for (std::size_t i = 0; i < 3; ++i)
            s += palabras[i][0];
        return s;
    }
    // De dos palabras, la primera que no sea un artículo.
    const auto& p = palabras.size() == 2 && palabras[0].size() <= 3 ? palabras[1] : palabras[0];
    for (std::size_t i = 0; i < p.size() && i < 3; ++i)
        s += p[i];
    return s;
}

json equiposDe(const json& a) {
    json crudos = json::array();
    if (a.contains("equipos") && a["equipos"].is_array())
        crudos = a["equipos"];
    else
        for (const std::string& l : lineas(texto(a, "equipos")))
            crudos.push_back(l);
    json out = json::array();
    std::set<std::string> siglas;
    for (const auto& c : crudos) {
        json e = {{"id", "e" + std::to_string(out.size() + 1)},
                  {"nombre", ""},
                  {"sigla", ""},
                  {"color", ""},
                  {"grupo", ""},
                  {"sorteo", 0}};
        if (c.is_string()) {
            const auto k = columnas(c.get<std::string>());
            e["nombre"] = k[0];
            if (k.size() > 1) e["sigla"] = k[1];
            if (k.size() > 2) e["color"] = k[2];
        } else if (c.is_object()) {
            copiarTextos(e, c, {"nombre", "sigla", "color"});
        }
        if (texto(e, "nombre").empty()) continue;
        std::string s = texto(e, "sigla").empty() ? siglaDe(texto(e, "nombre")) : texto(e, "sigla");
        // Dos «San Martín»: SAN y SA2.
        if (texto(e, "sigla").empty())
            for (int n = 2; siglas.count(s) != 0 && n < 100; ++n)
                s = siglaDe(texto(e, "nombre")).substr(0, 2) + std::to_string(n);
        siglas.insert(s);
        e["sigla"] = s;
        if (texto(e, "color").empty()) e["color"] = kColores[out.size() % std::size(kColores)];
        out.push_back(e);
    }
    return out;
}

json partidoNuevo(const json& d, const char* fase, int ronda, json local, json visitante) {
    return {{"id", idNuevo(d["partidos"], "p")},
            {"n", 0},
            {"fase", fase},
            {"ronda", ronda},
            {"grupo", ""},
            {"local", std::move(local)},
            {"visitante", std::move(visitante)},
            {"estado", "pendiente"},
            {"tantosLocal", 0},
            {"tantosVisitante", 0},
            {"penales", nullptr},
            {"dia", ""},
            {"hora", ""},
            {"lugar", ""},
            {"tiempo", ""},
            {"tantos", json::array()},
            {"tarjetas", json::array()},
            {"reloj", {{"corre", false}, {"desdeMs", 0}, {"acumuladoMs", 0}}}};
}

/// El orden de los lugares de una llave para que los primeros se crucen lo más tarde posible:
/// 1,8,4,5,2,7,3,6.
std::vector<int> siembra(int tamano) {
    std::vector<int> s{1};
    while (static_cast<int>(s.size()) < tamano) {
        const int suma = static_cast<int>(s.size()) * 2 + 1;
        std::vector<int> n;
        for (const int x : s)
            n.push_back(x), n.push_back(suma - x);
        s = n;
    }
    return s;
}
int potencia(int n) {
    int t = 1;
    while (t < n)
        t *= 2;
    return t;
}

/// La llave con esos lados en orden de siembra. Los que sobran pasan libres.
void armarLlave(json& d, const std::vector<json>& lados, bool tercero) {
    const int tamano = potencia(static_cast<int>(lados.size()));
    const auto lado = [&](int s) {
        return s <= static_cast<int>(lados.size()) ? lados[static_cast<std::size_t>(s - 1)]
                                                   : json{{"libre", true}};
    };
    const std::vector<int> orden = siembra(tamano);
    std::vector<std::string> antes;
    for (std::size_t i = 0; i + 1 < orden.size(); i += 2) {
        json p = partidoNuevo(d, "llave", 0, lado(orden[i]), lado(orden[i + 1]));
        antes.push_back(texto(p, "id"));
        d["partidos"].push_back(std::move(p));
    }
    for (int ronda = 1; antes.size() > 1; ++ronda) {
        const bool semis = antes.size() == 2;
        std::vector<std::string> ahora;
        if (semis && tercero && ronda > 0 && tamano >= 4) {
            json t = partidoNuevo(d, "tercero", ronda, {{"pierde", antes[0]}}, {{"pierde", antes[1]}});
            d["partidos"].push_back(std::move(t));
        }
        for (std::size_t i = 0; i + 1 < antes.size(); i += 2) {
            json p = partidoNuevo(d, "llave", ronda, {{"gana", antes[i]}}, {{"gana", antes[i + 1]}});
            ahora.push_back(texto(p, "id"));
            d["partidos"].push_back(std::move(p));
        }
        antes = ahora;
    }
}

/// Los clasificados en orden de siembra: los primeros, los segundos… Cada tanda se corre para que
/// dos del mismo grupo no se crucen en la primera ronda y, si se puede, recién en la final.
std::vector<json> clasificados(const std::vector<std::string>& grupos, int cuantos) {
    const int g = static_cast<int>(grupos.size());
    const std::vector<int> orden = siembra(potencia(g * cuantos));
    const auto armar = [&](const std::vector<int>& corrida) {
        std::vector<json> l;
        for (int puesto = 0; puesto < cuantos; ++puesto)
            for (int i = 0; i < g; ++i)
                l.push_back(
                    {{"grupo",
                      grupos[static_cast<std::size_t>((i + corrida[static_cast<std::size_t>(puesto)]) % g)]},
                     {"puesto", puesto + 1}});
        return l;
    };
    const auto choques = [&](const std::vector<json>& l) {
        int malo = 0;
        const auto grupoEn = [&](std::size_t i) {
            const std::size_t s = static_cast<std::size_t>(orden[i] - 1);
            return s < l.size() ? texto(l[s], "grupo") : "-" + std::to_string(i);
        };
        for (std::size_t i = 0; i < orden.size(); ++i)
            for (std::size_t j = i + 1; j < orden.size(); ++j)
                if (grupoEn(i) == grupoEn(j))
                    malo += i / 2 == j / 2 ? 1000 : (i < orden.size() / 2) == (j < orden.size() / 2) ? 1 : 0;
        return malo;
    };
    std::vector<int> corrida(static_cast<std::size_t>(cuantos), 0);
    for (std::size_t p = 1; p < corrida.size(); ++p) {
        int mejor = 0, menos = -1;
        for (int r = 0; r < g; ++r) {
            corrida[p] = r;
            const int m = choques(armar(corrida));
            if (menos < 0 || m < menos) menos = m, mejor = r;
        }
        corrida[p] = mejor;
    }
    return armar(corrida);
}

/// Todos contra todos, por fechas (el método del círculo).
void armarGrupo(json& d, const std::string& grupo, std::vector<std::string> ids) {
    if (ids.size() % 2 != 0) ids.emplace_back();
    const std::size_t n = ids.size();
    for (std::size_t fecha = 0; fecha + 1 < n; ++fecha) {
        for (std::size_t i = 0; i < n / 2; ++i) {
            std::string l = ids[i], v = ids[n - 1 - i];
            if (l.empty() || v.empty()) continue;
            if (i == 0 && fecha % 2 != 0) std::swap(l, v); // que el fijo no sea siempre local
            json p = partidoNuevo(d, "grupo", static_cast<int>(fecha), {{"equipo", l}}, {{"equipo", v}});
            p["grupo"] = grupo;
            d["partidos"].push_back(std::move(p));
        }
        std::rotate(ids.begin() + 1, ids.end() - 1, ids.end());
    }
}

/// El número de cada partido, en el orden en que se juegan: los grupos por fecha y después la llave.
void numerar(json& d) {
    std::vector<json*> v;
    for (auto& p : d["partidos"])
        if (!Calculo::libre(p)) v.push_back(&p);
    const auto clave = [](const json* p) {
        return std::make_tuple(texto(*p, "fase") != "grupo", entero(*p, "ronda"),
                               texto(*p, "fase") == "llave");
    };
    std::stable_sort(v.begin(), v.end(), [&](const json* a, const json* b) { return clave(a) < clave(b); });
    int n = 0;
    for (json* p : v)
        (*p)["n"] = ++n;
}

bool hayResultados(const json& d) {
    return std::any_of(d["partidos"].begin(), d["partidos"].end(),
                       [](const json& p) { return texto(p, "estado") != "pendiente"; });
}

std::string armar(json& d, const json& a, const Momento& m) {
    if (hayResultados(d) && !logico(a, "reemplazar"))
        return traducir(
            "oficio",
            "Este torneo ya tiene resultados. Para armarlo de nuevo hay que confirmar que se borran.");
    json eq = equiposDe(a);
    if (eq.size() < 2) return traducir("oficio", "Hacen falta al menos dos equipos, uno por línea.");
    if (eq.size() > 64) return traducir("oficio", "Entran hasta 64 equipos.");
    if (logico(a, "sortear")) {
        unsigned x = m.azar | 1U;
        for (std::size_t i = eq.size() - 1; i > 0; --i) {
            x = x * 1664525U + 1013904223U;
            std::swap(eq[i], eq[(x >> 16) % (i + 1)]);
        }
    }
    const std::string formato = a.contains("formato") ? texto(a, "formato") : "eliminacion";
    if (formato != "eliminacion" && formato != "liga" && formato != "grupos")
        return traducir("oficio", "El formato es «eliminacion», «liga» o «grupos».");
    json n = vacio();
    n["nombre"] = a.contains("nombre") ? texto(a, "nombre") : texto(d, "nombre");
    n["deporte"] = a.contains("deporte") ? texto(a, "deporte") : texto(d, "deporte");
    n["deporte"] = deporteDe(n).id;
    n["minutos"] = std::clamp(entero(a, "minutos", deporteDe(n).minutos), 0, 120);
    n["formato"] = formato;
    const bool tercero = logico(a, "tercerPuesto", true);
    const int total = static_cast<int>(eq.size());
    if (formato == "eliminacion") {
        n["equipos"] = eq;
        std::vector<json> lados;
        for (const auto& e : eq)
            lados.push_back({{"equipo", e["id"]}});
        armarLlave(n, lados, tercero);
    } else {
        const int grupos =
            formato == "liga" ? 1 : std::clamp(entero(a, "grupos", std::max(2, total / 4)), 2, 16);
        if (formato == "grupos" && total < grupos * 2)
            return traducir("oficio", "No alcanzan los equipos: cada grupo necesita al menos dos.");
        std::vector<std::string> nombres;
        std::vector<std::vector<std::string>> miembros(static_cast<std::size_t>(grupos));
        for (int g = 0; g < grupos; ++g)
            nombres.emplace_back(1, static_cast<char>('A' + g));
        // Repartidos en serpiente: 1-A 2-B 3-C 4-C 5-B 6-A, así los cabezas de serie quedan separados.
        for (int i = 0; i < total; ++i) {
            const int vuelta = i / grupos, x = i % grupos, g = vuelta % 2 == 0 ? x : grupos - 1 - x;
            eq[static_cast<std::size_t>(i)]["grupo"] = nombres[static_cast<std::size_t>(g)];
            miembros[static_cast<std::size_t>(g)].push_back(texto(eq[static_cast<std::size_t>(i)], "id"));
        }
        n["equipos"] = eq;
        for (int g = 0; g < grupos; ++g)
            armarGrupo(n, nombres[static_cast<std::size_t>(g)], miembros[static_cast<std::size_t>(g)]);
        if (formato == "grupos") {
            const int clasifican = std::clamp(entero(a, "clasifican", 2), 1, total / grupos);
            n["clasifican"] = clasifican;
            armarLlave(n, clasificados(nombres, clasifican), tercero);
        }
    }
    numerar(n);
    d = n;
    return {};
}

// --- El calendario ------------------------------------------------------------------------

int minutosDe(const std::string& hora) {
    int h = 0, m = 0;
    char dos = 0;
    if (std::sscanf(hora.c_str(), "%d%c%d", &h, &dos, &m) != 3 || dos != ':' || h < 0 || h > 23 || m < 0 ||
        m > 59)
        return -1;
    return h * 60 + m;
}
std::string diaMas(const std::string& dia, int dias) {
    int a = 0, m = 0, d = 0;
    if (std::sscanf(dia.c_str(), "%d-%d-%d", &a, &m, &d) != 3) return {};
    namespace c = std::chrono;
    const c::year_month_day f{c::year{a}, c::month{static_cast<unsigned>(m)},
                              c::day{static_cast<unsigned>(d)}};
    if (!f.ok()) return {};
    const c::year_month_day r{c::sys_days{f} + c::days{dias}};
    char b[40];
    std::snprintf(b, sizeof b, "%04d-%02u-%02u", static_cast<int>(r.year()), static_cast<unsigned>(r.month()),
                  static_cast<unsigned>(r.day()));
    return b;
}

/// Reparte lo que falta jugar: por turnos, sin que un equipo juegue dos a la vez ni un partido
/// quede antes que el que lo define.
std::string horarios(json& d, const json& a, const Momento& m) {
    const int desde = minutosDe(texto(a, "desde")), cada = entero(a, "cadaMin", 60);
    const int hasta = a.contains("hasta") ? minutosDe(texto(a, "hasta")) : 22 * 60;
    const std::string dia = texto(a, "dia").empty() ? m.dia : diaMas(texto(a, "dia"), 0);
    if (dia.empty() || desde < 0 || hasta < desde || cada < 5)
        return traducir(
            "oficio",
            "Faltan el día (2026-10-25), la hora del primero (15:00) o los minutos entre partidos.");
    std::vector<std::string> lugares;
    if (a.contains("lugares") && a["lugares"].is_array()) {
        for (const auto& l : a["lugares"])
            if (l.is_string()) lugares.push_back(recortar(l.get<std::string>()));
    } else {
        lugares = lineas(texto(a, "lugares"));
    }
    if (lugares.empty()) lugares.emplace_back();

    std::vector<json*> faltan;
    for (auto& p : d["partidos"])
        if (!Calculo::libre(p) && texto(p, "estado") == "pendiente") faltan.push_back(&p);
    std::stable_sort(faltan.begin(), faltan.end(),
                     [](const json* x, const json* y) { return entero(*x, "n") < entero(*y, "n"); });
    const auto define = [&](const json& lado, const json& otro) { // ¿`otro` tiene que jugarse antes?
        return texto(lado, "gana") == texto(otro, "id") || texto(lado, "pierde") == texto(otro, "id") ||
               (lado.contains("grupo") && texto(otro, "fase") == "grupo" &&
                texto(otro, "grupo") == texto(lado, "grupo"));
    };
    for (int turno = 0, corridos = 0, dias = 0; !faltan.empty(); ++turno) {
        int minuto = desde + (turno - corridos) * cada;
        if (minuto > hasta) {
            ++dias;
            corridos = turno;
            minuto = desde;
        }
        std::set<std::string> ocupados;
        std::vector<json*> quedan;
        std::size_t lugar = 0;
        for (json* p : faltan) {
            const std::string l = texto((*p)["local"], "equipo"), v = texto((*p)["visitante"], "equipo");
            const bool choca =
                (!l.empty() && ocupados.count(l) != 0) || (!v.empty() && ocupados.count(v) != 0);
            const bool espera = std::any_of(faltan.begin(), faltan.end(), [&](const json* o) {
                return define((*p)["local"], *o) || define((*p)["visitante"], *o);
            });
            if (lugar >= lugares.size() || choca || espera) {
                quedan.push_back(p);
                continue;
            }
            if (!l.empty()) ocupados.insert(l);
            if (!v.empty()) ocupados.insert(v);
            char h[16];
            std::snprintf(h, sizeof h, "%02d:%02d", minuto / 60 % 24, minuto % 60);
            (*p)["dia"] = diaMas(dia, dias);
            (*p)["hora"] = h;
            (*p)["lugar"] = lugares[lugar++];
        }
        if (quedan.size() == faltan.size()) break; // no puede pasar; antes que dar vueltas para siempre
        faltan = quedan;
    }
    return {};
}

// --- El partido ---------------------------------------------------------------------------

void pararReloj(json& p, std::int64_t ahora) {
    json& r = p["reloj"];
    if (logico(r, "corre"))
        r["acumuladoMs"] =
            r.value("acumuladoMs", 0LL) + std::max<std::int64_t>(0, ahora - r.value("desdeMs", 0LL));
    r["corre"] = false;
}
void correrReloj(json& p, std::int64_t ahora) {
    p["reloj"]["corre"] = true;
    p["reloj"]["desdeMs"] = ahora;
}
std::int64_t jugadoMs(const json& p, std::int64_t ahora) {
    const json& r = p["reloj"];
    return r.value("acumuladoMs", 0LL) +
           (logico(r, "corre") ? std::max<std::int64_t>(0, ahora - r.value("desdeMs", 0LL)) : 0);
}

/// Cuántos tiempos jugados (sin el entretiempo) hay antes de `tiempo`.
int tiemposAntes(const Deporte& dep, const std::string& tiempo) {
    int n = 0;
    for (const std::string& t : dep.tiempos) {
        if (t == tiempo) return n;
        if (t != "ET") ++n;
    }
    return n;
}

void ponerTiempo(json& d, json& p, const std::string& t, std::int64_t ahora) {
    const Deporte& dep = deporteDe(d);
    pararReloj(p, ahora);
    p["tiempo"] = t;
    if (t == "ET" || t == dep.tiempos.back()) return;
    // El segundo tiempo arranca en 45: el minuto que se dice y que va con cada gol.
    p["reloj"]["acumuladoMs"] =
        static_cast<std::int64_t>(tiemposAntes(dep, t)) * entero(d, "minutos") * 60000;
    if (entero(d, "minutos") > 0) correrReloj(p, ahora);
}

std::string terminar(const json& d, json& p, const json& a, std::int64_t ahora) {
    const Calculo c(d);
    if (c.equipo(p["local"]).empty() || c.equipo(p["visitante"]).empty())
        return traducir("oficio", "Todavía no se sabe quiénes juegan ese partido.");
    const int l = entero(p, "tantosLocal"), v = entero(p, "tantosVisitante");
    p["penales"] = nullptr;
    if (l == v && texto(p, "fase") != "grupo") {
        const int pl = entero(a, "penalesLocal", -1), pv = entero(a, "penalesVisitante", -1);
        if (pl < 0 || pv < 0 || pl == pv)
            return traducir("oficio", "Empataron y alguien tiene que pasar: cargá el desempate por penales.");
        p["penales"] = {{"local", pl}, {"visitante", pv}};
    }
    pararReloj(p, ahora);
    p["estado"] = "final";
    p["tiempo"] = deporteDe(d).tiempos.back();
    return {};
}

std::string enPartido(json& d, const std::string& accion, const json& a, const Momento& m) {
    json pedido = a;
    if (texto(a, "id").empty()) pedido["id"] = texto(d, "enJuego");
    std::string e;
    json* q = pedirPorId(d["partidos"], pedido, e);
    if (q == nullptr)
        return texto(pedido, "id").empty()
                   ? traducir("oficio", "No hay ningún partido en juego. Elegí uno con «Jugar».")
                   : e;
    json& p = *q;
    if (Calculo::libre(p)) return traducir("oficio", "Ese lugar pasa libre: no se juega.");
    const Deporte& dep = deporteDe(d);

    if (accion == "partido") {
        if (a.contains("hora") && !texto(a, "hora").empty() && minutosDe(texto(a, "hora")) < 0)
            return traducir("oficio", "La hora va así: 15:30.");
        if (a.contains("dia") && !texto(a, "dia").empty() && diaMas(texto(a, "dia"), 0).empty())
            return traducir("oficio", "El día va así: 2026-10-25.");
        copiarTextos(p, a, {"dia", "hora", "lugar"});
        return {};
    }
    if (accion == "jugar") {
        const Calculo c(d);
        if (c.equipo(p["local"]).empty() || c.equipo(p["visitante"]).empty())
            return traducir("oficio", "Todavía no se sabe quiénes juegan ese partido.");
        if (texto(p, "estado") == "final")
            return traducir("oficio",
                            "Ese partido ya terminó. Para volver a jugarlo, borrá primero el resultado.");
        // El que estaba elegido y nunca arrancó vuelve a la lista; uno empezado sigue en juego (otra cancha).
        if (json* antes = porId(d["partidos"], texto(d, "enJuego"));
            antes != nullptr && antes != &p && texto(*antes, "estado") == "en_juego" &&
            texto(*antes, "tiempo").empty() && (*antes)["tantos"].empty())
            (*antes)["estado"] = "pendiente";
        p["estado"] = "en_juego";
        d["enJuego"] = p["id"];
        return {};
    }
    if (accion == "resultado") {
        const int l = entero(a, "tantosLocal", -1), v = entero(a, "tantosVisitante", -1);
        if (l < 0 || v < 0 || l > 999 || v > 999)
            return traducir("oficio", "Faltan los tantos de los dos equipos.");
        p["tantosLocal"] = l;
        p["tantosVisitante"] = v;
        if (a.contains("tantos") && a["tantos"].is_array()) {
            p["tantos"] = json::array();
            for (const auto& t : a["tantos"])
                p["tantos"].push_back({{"lado", texto(t, "lado") == "visitante" ? "visitante" : "local"},
                                       {"quien", texto(t, "quien")},
                                       {"minuto", texto(t, "minuto")},
                                       {"vale", std::max(1, entero(t, "vale", 1))}});
        }
        return terminar(d, p, a, m.ahoraMs);
    }
    if (accion == "borrar_resultado") {
        const json limpio = partidoNuevo(d, "", 0, {}, {});
        for (const char* k :
             {"estado", "tantosLocal", "tantosVisitante", "penales", "tiempo", "tantos", "tarjetas", "reloj"})
            p[k] = limpio[k];
        if (d["enJuego"] == p["id"]) d["enJuego"] = "";
        return {};
    }
    if (accion == "terminar") return terminar(d, p, a, m.ahoraMs);

    // Lo que sigue es del partido andando.
    if (accion == "quien") { // completar quién hizo el último tanto (o el `cual`, desde 0)
        const int n = static_cast<int>(p["tantos"].size()), cual = entero(a, "cual", n - 1);
        if (cual < 0 || cual >= n) return traducir("oficio", "Ese partido no tiene tantos cargados.");
        copiarTextos(p["tantos"][static_cast<std::size_t>(cual)], a, {"quien", "minuto"});
        return {};
    }
    if (texto(p, "estado") != "en_juego") return traducir("oficio", "Ese partido no está en juego.");
    const std::string lado = texto(a, "lado");
    const std::string minuto = a.contains("minuto") ? texto(a, "minuto")
                               : entero(d, "minutos") > 0 && jugadoMs(p, m.ahoraMs) > 0
                                   ? std::to_string(jugadoMs(p, m.ahoraMs) / 60000 + 1)
                                   : "";
    if (accion == "tanto" || accion == "tarjeta") {
        if (lado != "local" && lado != "visitante")
            return traducir("oficio", "Falta el lado: «local» o «visitante».");
        if (accion == "tarjeta") {
            const std::string color = texto(a, "color");
            if (color != "amarilla" && color != "roja" && color != "verde" && color != "azul")
                return traducir("oficio", "La tarjeta es amarilla, roja, verde o azul.");
            p["tarjetas"].push_back(
                {{"lado", lado}, {"quien", texto(a, "quien")}, {"color", color}, {"minuto", minuto}});
            return {};
        }
        const int vale = std::max(1, entero(a, "vale", 1));
        const char* cuenta = lado == "local" ? "tantosLocal" : "tantosVisitante";
        p[cuenta] = entero(p, cuenta) + vale;
        p["tantos"].push_back(
            {{"lado", lado}, {"quien", texto(a, "quien")}, {"minuto", minuto}, {"vale", vale}});
        return {};
    }
    if (accion == "quitar_tanto") {
        for (std::size_t i = p["tantos"].size(); i-- > 0;) {
            const json t = p["tantos"][i];
            if (!lado.empty() && texto(t, "lado") != lado) continue;
            const char* cuenta = texto(t, "lado") == "local" ? "tantosLocal" : "tantosVisitante";
            p[cuenta] = std::max(0, entero(p, cuenta) - std::max(1, entero(t, "vale", 1)));
            p["tantos"].erase(p["tantos"].begin() + static_cast<std::ptrdiff_t>(i));
            return {};
        }
        return traducir("oficio", "Ese equipo no tiene tantos para quitar.");
    }
    if (accion == "tiempo") {
        const std::string t = texto(a, "tiempo");
        if (std::find(dep.tiempos.begin(), dep.tiempos.end(), t) == dep.tiempos.end())
            return traducir("oficio", "Ese tiempo no es de este deporte.");
        if (t == dep.tiempos.back()) return terminar(d, p, a, m.ahoraMs);
        ponerTiempo(d, p, t, m.ahoraMs);
        return {};
    }
    if (accion == "reloj") {
        if (a.contains("minuto"))
            p["reloj"] = {
                {"corre", p["reloj"]["corre"]},
                {"desdeMs", m.ahoraMs},
                {"acumuladoMs", static_cast<std::int64_t>(std::max(0, entero(a, "minuto"))) * 60000}};
        if (!a.contains("corre")) return {};
        if (!logico(a, "corre"))
            pararReloj(p, m.ahoraMs);
        else if (!logico(p["reloj"], "corre"))
            correrReloj(p, m.ahoraMs);
        return {};
    }
    return noConozco(accion);
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    if (accion == "armar") return armar(d, a, m);
    if (accion == "vaciar") {
        if (hayResultados(d) && !logico(a, "reemplazar"))
            return traducir(
                "oficio",
                "Este torneo ya tiene resultados. Para armarlo de nuevo hay que confirmar que se borran.");
        d = vacio();
        return {};
    }
    if (accion == "ajustes") {
        if (a.contains("nombre")) d["nombre"] = texto(a, "nombre");
        if (a.contains("minutos")) d["minutos"] = std::clamp(entero(a, "minutos"), 0, 120);
        return {};
    }
    if (accion == "grupo_en_pantalla") {
        d["grupoEnPantalla"] = texto(a, "grupo");
        return {};
    }
    if (accion == "horarios") return horarios(d, a, m);
    if (accion == "equipo") {
        std::string e;
        json* q = pedirPorId(d["equipos"], a, e);
        if (q == nullptr) return e;
        if (a.contains("nombre") && texto(a, "nombre").empty())
            return traducir("oficio", "El equipo necesita un nombre.");
        copiarTextos(*q, a, {"nombre", "sigla", "color"});
        return {};
    }
    const auto antes = jugados(d);
    std::string e;
    if (accion == "desempatar") { // el sorteo: ese equipo queda arriba de los que están iguales
        json* q = pedirPorId(d["equipos"], a, e);
        if (q == nullptr) return e;
        int mayor = 0;
        for (const auto& x : d["equipos"])
            mayor = std::max(mayor, entero(x, "sorteo"));
        (*q)["sorteo"] = mayor + 1;
    } else {
        e = enPartido(d, accion, a, m);
    }
    if (!e.empty()) return e;
    const auto despues = jugados(d);
    for (const auto& [id, quienes] : antes) {
        const auto it = despues.find(id);
        if (it == despues.end() || it->second == quienes) continue; // it == end: es el que se borró
        return llenar(traducir("oficio", "Con ese cambio, el partido %1 lo habrían jugado otros equipos, y "
                                         "ya se jugó. Borrá primero el resultado de ese."),
                      {texto(*porId(d["partidos"], id), "n")});
    }
    return {};
}

// --- Lo que se ve -------------------------------------------------------------------------

std::string nombreDeRonda(std::size_t partidos) {
    switch (partidos) {
        case 1: return traducirEvento("oficio", "Final");
        case 2: return traducirEvento("oficio", "Semifinales");
        case 4: return traducirEvento("oficio", "Cuartos de final");
        case 8: return traducirEvento("oficio", "Octavos de final");
        case 16: return traducirEvento("oficio", "Dieciseisavos de final");
        default: return traducirEvento("oficio", "Primera ronda");
    }
}

json vista(const json& d, const Momento& m) {
    const Calculo c(d);
    const Deporte& dep = deporteDe(d);
    std::map<std::string, json> sigue;
    for (const auto& p : d["partidos"])
        for (const char* lado : {"local", "visitante"})
            if (p[lado].contains("gana"))
                sigue[texto(p[lado], "gana")] = {{"partido", p["id"]}, {"lado", lado}};
    const auto oNulo = [](const std::string& s) { return s.empty() ? json(nullptr) : json(s); };
    json tarjetas = json::object();
    const auto partido = [&](const json& p) {
        const std::string id = texto(p, "id");
        if (!p["tarjetas"].empty()) tarjetas[id] = p["tarjetas"];
        return json{{"id", id},
                    {"n", p["n"]},
                    {"local", oNulo(c.equipo(p["local"]))},
                    {"visitante", oNulo(c.equipo(p["visitante"]))},
                    {"localTexto", c.escrito(p["local"])},
                    {"visitanteTexto", c.escrito(p["visitante"])},
                    {"estado", p["estado"]},
                    {"tantosLocal", p["tantosLocal"]},
                    {"tantosVisitante", p["tantosVisitante"]},
                    {"penales", p["penales"]},
                    {"ganador", oNulo(Calculo::ganador(p))},
                    {"libre", Calculo::libre(p)},
                    {"dia", p["dia"]},
                    {"hora", p["hora"]},
                    {"lugar", p["lugar"]},
                    {"tiempo", p["tiempo"]},
                    {"tantos", p["tantos"]},
                    {"sigue", sigue.count(id) ? sigue[id] : json(nullptr)}};
    };
    json rondas = json::array(), grupos = json::array(), tercero = nullptr, equipos = json::array();
    for (const auto& e : d["equipos"])
        equipos.push_back(
            {{"id", e["id"]}, {"nombre", e["nombre"]}, {"sigla", e["sigla"]}, {"color", e["color"]}});
    int jugadosN = 0, totalN = 0;
    std::vector<json> todos;
    for (const auto& p : d["partidos"]) {
        const json x = partido(p);
        if (!Calculo::libre(p)) {
            ++totalN;
            if (texto(p, "estado") == "final") ++jugadosN;
            todos.push_back(x);
        }
        const std::string fase = texto(p, "fase");
        if (fase == "tercero") tercero = x;
        if (fase != "llave") continue;
        const auto r = static_cast<std::size_t>(entero(p, "ronda"));
        while (rondas.size() <= r)
            rondas.push_back({{"id", "r" + std::to_string(rondas.size() + 1)},
                              {"nombre", ""},
                              {"partidos", json::array()}});
        rondas[r]["partidos"].push_back(x);
    }
    for (auto& r : rondas)
        r["nombre"] = nombreDeRonda(r["partidos"].size());
    for (const auto& [g, filas] : c.tablas) {
        json ps = json::array();
        for (const auto& p : d["partidos"])
            if (texto(p, "fase") == "grupo" && texto(p, "grupo") == g) ps.push_back(partido(p));
        grupos.push_back(
            {{"id", g},
             {"nombre", texto(d, "formato") == "liga" ? traducirEvento("oficio", "Posiciones")
                                                      : llenar(traducirEvento("oficio", "Grupo %1"), {g})},
             {"tabla", filas},
             {"partidos", ps}});
    }
    std::string campeon;
    if (!rondas.empty()) {
        const json& f = rondas.back()["partidos"][0];
        if (f["ganador"].is_string()) campeon = texto(f, f["ganador"] == "local" ? "local" : "visitante");
    } else if (!grupos.empty() && jugadosN == totalN && grupos[0]["tabla"].size() > 1 &&
               !logico(grupos[0]["tabla"][0], "empatado")) {
        campeon = texto(grupos[0]["tabla"][0], "equipo");
    }
    // Lo que sigue: por horario si lo tiene, si no por número; primero los que ya se sabe quiénes juegan.
    std::vector<json> faltan;
    for (const auto& p : todos)
        if (p["estado"] == "pendiente") faltan.push_back(p);
    const auto cuando = [](const json& p) {
        return std::make_tuple(texto(p, "dia").empty(), texto(p, "dia"), texto(p, "hora"), entero(p, "n"));
    };
    std::stable_sort(faltan.begin(), faltan.end(),
                     [&](const json& x, const json& y) { return cuando(x) < cuando(y); });
    std::string proximo;
    for (const auto& p : faltan)
        if (proximo.empty() && p["local"].is_string() && p["visitante"].is_string()) proximo = texto(p, "id");

    const std::string enJuego = texto(d, "enJuego");
    const json* pj = porId(d["partidos"], enJuego);
    json reloj = nullptr;
    if (pj != nullptr)
        reloj = {{"corre", (*pj)["reloj"]["corre"]},
                 {"desdeMs", (*pj)["reloj"]["desdeMs"]},
                 {"acumuladoMs", (*pj)["reloj"]["acumuladoMs"]},
                 {"jugadoMs", jugadoMs(*pj, m.ahoraMs)}};
    return {{"nombre", d["nombre"]},
            {"formato", d["formato"]},
            {"equipos", equipos},
            {"rondas", rondas},
            {"tercero", tercero},
            {"grupos", grupos},
            {"enJuego", pj != nullptr && texto(*pj, "estado") == "en_juego" ? json(enJuego) : json(nullptr)},
            {"campeon", oNulo(campeon)},
            {"privado",
             {{"deporte", dep.id},
              {"minutos", d["minutos"]},
              {"tiempos", dep.tiempos},
              {"vale", dep.vale},
              {"jugados", jugadosN},
              {"total", totalN},
              {"proximo", proximo},
              {"ultimo", pj != nullptr ? enJuego : ""},
              {"reloj", reloj},
              {"tarjetas", tarjetas},
              {"grupoEnPantalla", d["grupoEnPantalla"]},
              {"dia", m.dia}}}};
}

json rotulos(const json& v) {
    json out = json::array();
    if (v["equipos"].empty()) return out;
    const json& pr = v["privado"];
    const auto sigla = [&](const json& id) {
        const json* e = id.is_string() ? porId(v["equipos"], id.get<std::string>()) : nullptr;
        return e != nullptr ? texto(*e, "sigla") : std::string();
    };
    std::vector<json> todos;
    for (const auto& g : v["grupos"])
        for (const auto& p : g["partidos"])
            todos.push_back(p);
    for (const auto& r : v["rondas"])
        for (const auto& p : r["partidos"])
            if (!logico(p, "libre")) todos.push_back(p);
    if (v["tercero"].is_object()) todos.push_back(v["tercero"]);

    // El marcador, con el partido en juego (o el que recién terminó, hasta elegir otro).
    for (const auto& p : todos) {
        if (texto(p, "id") != texto(pr, "ultimo")) continue;
        std::string t = texto(p, "tiempo");
        if (pr["reloj"].is_object() && logico(pr["reloj"], "corre"))
            t += " " + std::to_string(pr["reloj"]["jugadoMs"].get<std::int64_t>() / 60000 + 1) + "'";
        out.push_back({{"grafico", "marcador"},
                       {"valores",
                        {{"local", sigla(p["local"])},
                         {"visitante", sigla(p["visitante"])},
                         {"golesLocal", p["tantosLocal"]},
                         {"golesVisitante", p["tantosVisitante"]},
                         {"tiempo", t}}}});
    }
    if (!v["grupos"].empty()) {
        const json* g = porId(v["grupos"], texto(pr, "grupoEnPantalla"));
        if (g == nullptr) g = &v["grupos"][0];
        std::string r;
        int n = 0;
        for (const auto& f : (*g)["tabla"]) {
            if (++n > 8) break;
            const json* e = porId(v["equipos"], texto(f, "equipo"));
            r += (r.empty() ? "" : "\n") + (e != nullptr ? texto(*e, "nombre") : std::string()) + " | " +
                 texto(f, "pts");
        }
        out.push_back({{"grafico", "posiciones"},
                       {"valores",
                        {{"titulo", (*g)["nombre"]},
                         {"renglones", r},
                         {"bajada", traducirEvento("oficio", "Puntos")}}}});
    }
    // El fixture: los del día que se está jugando (o el próximo con fecha), con el resultado o la hora.
    std::stable_sort(todos.begin(), todos.end(), [](const json& a, const json& b) {
        return std::make_tuple(texto(a, "dia"), texto(a, "hora"), entero(a, "n")) <
               std::make_tuple(texto(b, "dia"), texto(b, "hora"), entero(b, "n"));
    });
    std::string dia;
    for (const auto& p : todos)
        if (dia.empty() && texto(p, "estado") != "final") dia = texto(p, "dia");
    std::vector<std::string> filas;
    std::size_t faltan = 0; ///< el lugar del primero que falta: que se vea aunque haya más de ocho
    bool visto = false;
    for (const auto& p : todos) {
        if (!dia.empty() && texto(p, "dia") != dia) continue;
        const bool final = texto(p, "estado") == "final";
        if (!final && !visto) faltan = filas.size(), visto = true;
        filas.push_back(texto(p, "localTexto") + " - " + texto(p, "visitanteTexto") + " | " +
                        (final || texto(p, "estado") == "en_juego"
                             ? texto(p, "tantosLocal") + " - " + texto(p, "tantosVisitante")
                             : texto(p, "hora")));
    }
    if (filas.size() > 8) {
        const std::size_t desde = std::min(visto ? faltan : filas.size(), filas.size() - 8);
        filas = {filas.begin() + static_cast<std::ptrdiff_t>(desde),
                 filas.begin() + static_cast<std::ptrdiff_t>(desde + 8)};
    }
    std::string f;
    for (const auto& x : filas)
        f += (f.empty() ? "" : "\n") + x;
    out.push_back({{"grafico", "fixture"}, {"valores", {{"renglones", f}}}});
    if (!v["rondas"].empty()) {
        json r = json::array();
        for (const auto& x : v["rondas"]) {
            json ps = json::array();
            for (const auto& p : x["partidos"])
                ps.push_back({{"l", p["localTexto"]},
                              {"v", p["visitanteTexto"]},
                              {"tl", texto(p, "estado") == "pendiente" ? json("") : p["tantosLocal"]},
                              {"tv", texto(p, "estado") == "pendiente" ? json("") : p["tantosVisitante"]},
                              {"g", p["ganador"]},
                              {"libre", p["libre"]},
                              {"juega", texto(p, "estado") == "en_juego"}});
            r.push_back({{"n", x["nombre"]}, {"p", ps}});
        }
        const json* e =
            v["campeon"].is_string() ? porId(v["equipos"], v["campeon"].get<std::string>()) : nullptr;
        out.push_back({{"grafico", "llave"},
                       {"valores",
                        {{"titulo", v["nombre"]},
                         {"llave", r.dump()},
                         {"campeon", e != nullptr ? texto(*e, "nombre") : ""}}}});
    }
    return out;
}

json acciones() {
    return {
        {"armar", "equipos (lista de nombres o {nombre, sigla, color}), formato: eliminacion | liga | "
                  "grupos, nombre, deporte: futbol | futsal | handbol | hockey | basquet | rugby | voley | "
                  "otro, grupos, clasifican, tercerPuesto, sortear, minutos (de cada tiempo); reemplazar: "
                  "true si ya hay resultados (los borra)"},
        {"horarios",
         "dia (AAAA-MM-DD), desde (HH:MM), cadaMin, hasta, lugares: [canchas]. Reparte lo que falta jugar"},
        {"partido", "id, dia, hora, lugar"},
        {"equipo", "id, nombre, sigla, color"},
        {"jugar", "id: ese partido pasa al marcador"},
        {"tiempo", "tiempo: uno de privado.tiempos; el último termina el partido"},
        {"tanto", "lado: local | visitante, quien, minuto, vale"},
        {"quien", "quien, minuto, cual: de quién fue un tanto ya cargado (sin cual, el último)"},
        {"quitar_tanto", "lado"},
        {"tarjeta", "lado, quien, color: amarilla | roja | verde | azul, minuto"},
        {"reloj", "corre: true | false, minuto"},
        {"terminar",
         "id (sin id, el que está en juego), penalesLocal y penalesVisitante si empataron en la llave"},
        {"resultado", "id, tantosLocal, tantosVisitante, penalesLocal, penalesVisitante, tantos: [{lado, "
                      "quien, minuto, vale}]"},
        {"borrar_resultado", "id"},
        {"desempatar", "id del equipo que ganó el sorteo entre los que quedaron iguales"},
        {"grupo_en_pantalla", "grupo: el que muestra el gráfico de posiciones"},
        {"ajustes", "nombre, minutos"},
        {"vaciar", "reemplazar: true si ya hay resultados"}};
}

} // namespace

Oficio torneo() { return {"torneo", vacio, aplicar, vista, rotulos, acciones, ""}; }

} // namespace ba::app::oficio
