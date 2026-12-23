// ============================================================================
// src/app/oficio/Torneo.cpp — el torneo: equipos, partidos, resultados, tablas y la llave
//
// Un partido no guarda «juega Norte»: guarda de dónde sale cada lado ({equipo}, {gana: p3},
// {pierde: p3}, {grupo, puesto} o {libre}), y quién es se calcula cada vez. Así corregir un
// resultado corrige lo que sigue, y no hay dos verdades.
//
// Lo que no se permite: que una corrección cambie quién jugó un partido que ya empezó. Se
// compara antes y después (`jugados`) y, si cambia, la acción devuelve el error.
<<<<<<< HEAD
//
// Los nombres de quienes juegan son del operador: con «mostrarNombres» apagado (de fábrica; en
// inferiores juegan menores) al público, en la página y en la imagen, le llega «Nº 9». La lista
// de jugadores y las tarjetas no salen nunca.
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    return {{"nombre", ""},
            {"deporte", "futbol"},
            {"formato", "eliminacion"},
            {"minutos", 45},
            {"clasifican", 2},
            {"vueltas", 1},
            {"mostrarNombres", false},
            {"puntos", nullptr},
            {"desempate", "diferencia"},
            {"equipos", json::array()},
            {"partidos", json::array()},
            {"enJuego", ""},
=======
    return {{"nombre", ""},         {"deporte", "futbol"},      {"formato", "eliminacion"},  {"minutos", 45},
            {"clasifican", 2},      {"equipos", json::array()}, {"partidos", json::array()}, {"enJuego", ""},
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        // Lo que vale cada resultado: lo del deporte, o lo que diga el reglamento de esta liga.
        const json reglas = d.value("puntos", json(nullptr));
        const auto puntos = [&](const char* k, int fabrica) {
            return reglas.is_object() ? entero(reglas, k, fabrica) : fabrica;
        };
        const int gana = puntos("gana", dep.gana), empata = puntos("empata", dep.empata),
                  pierde = puntos("pierde", dep.pierde);
        const bool primeroEntre = texto(d, "desempate") == "entre";
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
                l->pts += empata, v->pts += empata;
            } else {
                Fila *g = tl > tv ? l : v, *q = tl > tv ? v : l;
                ++g->g, ++q->p;
                g->pts += gana, q->pts += pierde;
=======
                l->pts += dep.empata, v->pts += dep.empata;
            } else {
                Fila *g = tl > tv ? l : v, *q = tl > tv ? v : l;
                ++g->g, ++q->p;
                g->pts += dep.gana, q->pts += dep.pierde;
>>>>>>> origin/claude/project-thread-ef9bw1
            }
        }
        const auto igual = [](const Fila& a, const Fila& b) {
            return a.pts == b.pts && a.gf - a.gc == b.gf - b.gc && a.gf == b.gf;
        };
<<<<<<< HEAD
        // Lo jugado entre los que siguen iguales en puntos, diferencia y tantos; o solo en puntos, si el
        // reglamento mira primero el resultado entre ellos.
        for (const json* p : jugados) {
            Fila* l = fila(texto((*p)["local"], "equipo"));
            Fila* v = fila(texto((*p)["visitante"], "equipo"));
            if (primeroEntre ? l->pts != v->pts : !igual(*l, *v)) continue;
=======
        // Lo jugado entre los que siguen iguales en puntos, diferencia y tantos.
        for (const json* p : jugados) {
            Fila* l = fila(texto((*p)["local"], "equipo"));
            Fila* v = fila(texto((*p)["visitante"], "equipo"));
            if (!igual(*l, *v)) continue;
>>>>>>> origin/claude/project-thread-ef9bw1
            const int dif = entero(*p, "tantosLocal") - entero(*p, "tantosVisitante");
            l->entre += dif > 0 ? 1 : dif < 0 ? -1 : 0;
            v->entre += dif < 0 ? 1 : dif > 0 ? -1 : 0;
        }
<<<<<<< HEAD
        std::sort(f.begin(), f.end(), [primeroEntre](const Fila& a, const Fila& b) {
            const int da = a.gf - a.gc, db = b.gf - b.gc;
            if (a.pts != b.pts) return a.pts > b.pts;
            if (primeroEntre && a.entre != b.entre) return a.entre > b.entre;
=======
        std::sort(f.begin(), f.end(), [](const Fila& a, const Fila& b) {
            const int da = a.gf - a.gc, db = b.gf - b.gc;
            if (a.pts != b.pts) return a.pts > b.pts;
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
            const auto iguala = [&](std::size_t j) {
=======
            const auto empata = [&](std::size_t j) {
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
                 {"empatado", completo && x.pj > 0 && ((i > 0 && iguala(i - 1)) || iguala(i + 1))}});
=======
                 {"empatado", completo && x.pj > 0 && ((i > 0 && empata(i - 1)) || empata(i + 1))}});
>>>>>>> origin/claude/project-thread-ef9bw1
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

<<<<<<< HEAD
/// Los de una lista pegada: «9 Martina», «9; Martina» o solo «Martina».
json jugadoresDe(const std::string& t) {
    json out = json::array();
    for (const std::string& l : lineas(t)) {
        std::size_t n = 0;
        while (n < l.size() && n < 3 && l[n] >= '0' && l[n] <= '9')
            ++n;
        const auto letra = l.find_first_not_of(" \t;|,.-)", n);
        out.push_back(
            {{"numero", l.substr(0, n)}, {"nombre", letra == std::string::npos ? "" : l.substr(letra)}});
        if (out.size() == 60) break;
    }
    return out;
}

=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
                  {"sorteo", 0},
                  {"jugadores", json::array()}};
=======
                  {"sorteo", 0}};
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
            {"motivo", ""},
            {"video", ""},
            {"empezoMs", 0},
            {"terminoMs", 0},
            {"vivoDesdeMs", 0}, ///< el vivo en el que empezó, para saber en qué minuto del video está
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    const std::size_t n = ids.size(), vueltas = static_cast<std::size_t>(entero(d, "vueltas", 1));
    for (std::size_t fecha = 0; fecha < (n - 1) * vueltas; ++fecha) {
        for (std::size_t i = 0; i < n / 2; ++i) {
            std::string l = ids[i], v = ids[n - 1 - i];
            if (l.empty() || v.empty()) continue;
            const std::size_t deLaVuelta = fecha % (n - 1);
            if (i == 0 && deLaVuelta % 2 != 0) std::swap(l, v); // que el fijo no sea siempre local
            if (fecha >= n - 1) std::swap(l, v);                // en la revancha se cambia de cancha
=======
    const std::size_t n = ids.size();
    for (std::size_t fecha = 0; fecha + 1 < n; ++fecha) {
        for (std::size_t i = 0; i < n / 2; ++i) {
            std::string l = ids[i], v = ids[n - 1 - i];
            if (l.empty() || v.empty()) continue;
            if (i == 0 && fecha % 2 != 0) std::swap(l, v); // que el fijo no sea siempre local
>>>>>>> origin/claude/project-thread-ef9bw1
            json p = partidoNuevo(d, "grupo", static_cast<int>(fecha), {{"equipo", l}}, {{"equipo", v}});
            p["grupo"] = grupo;
            d["partidos"].push_back(std::move(p));
        }
        std::rotate(ids.begin() + 1, ids.end() - 1, ids.end());
    }
}

<<<<<<< HEAD
/// El número de cada partido, en el orden en que se juegan: por horario si lo tienen; si no, los
/// grupos por fecha y después la llave.
=======
/// El número de cada partido, en el orden en que se juegan: los grupos por fecha y después la llave.
>>>>>>> origin/claude/project-thread-ef9bw1
void numerar(json& d) {
    std::vector<json*> v;
    for (auto& p : d["partidos"])
        if (!Calculo::libre(p)) v.push_back(&p);
    const auto clave = [](const json* p) {
<<<<<<< HEAD
        const std::string dia = texto(*p, "dia");
        return std::make_tuple(dia.empty() ? "9999" : dia, texto(*p, "hora"), texto(*p, "fase") != "grupo",
                               entero(*p, "ronda"), texto(*p, "fase") == "llave");
=======
        return std::make_tuple(texto(*p, "fase") != "grupo", entero(*p, "ronda"),
                               texto(*p, "fase") == "llave");
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    json eq;
    if (a.contains("equipos")) {
        eq = equiposDe(a);
        // La misma lista otra vez: el que sigue conserva sus jugadores.
        for (auto& e : eq)
            for (const auto& x : d["equipos"])
                if (texto(x, "nombre") == texto(e, "nombre"))
                    e["jugadores"] = x.value("jugadores", json::array());
    } else { // cambiar cómo se juega, con los que ya están
        eq = d["equipos"];
        for (auto& e : eq)
            e["grupo"] = "", e["sorteo"] = 0;
    }
=======
    json eq = equiposDe(a);
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    n["vueltas"] = formato == "eliminacion" ? 1 : std::clamp(entero(a, "vueltas", 1), 1, 2);
    for (const char* k : {"mostrarNombres", "puntos", "desempate"})
        n[k] = d[k];
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
/// quede antes que el que lo define. Si se puede, nadie juega dos seguidos. Con «fechaPorDia»,
/// cada fecha (o ronda) va en un día distinto; «cadaDias» es lo que hay entre uno y otro: 7 para
/// los que juegan todos los sábados.
std::string horarios(json& d, const json& a, const Momento& m) {
    const int desde = minutosDe(texto(a, "desde")), cada = entero(a, "cadaMin", 60);
    const int hasta = a.contains("hasta") ? minutosDe(texto(a, "hasta")) : 22 * 60;
    const int cadaDias = std::clamp(entero(a, "cadaDias", 1), 1, 60);
    const bool fechaPorDia = logico(a, "fechaPorDia");
=======
/// quede antes que el que lo define.
std::string horarios(json& d, const json& a, const Momento& m) {
    const int desde = minutosDe(texto(a, "desde")), cada = entero(a, "cadaMin", 60);
    const int hasta = a.contains("hasta") ? minutosDe(texto(a, "hasta")) : 22 * 60;
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    const auto fecha = [](const json* p) {
        return std::make_pair(texto(*p, "fase") != "grupo", entero(*p, "ronda"));
    };
    std::set<std::string> cansados; // los que jugaron en el turno anterior
    auto fechaDelDia = faltan.empty() ? std::make_pair(false, 0) : fecha(faltan.front());
    for (int turno = 0, corridos = 0, dias = 0; !faltan.empty(); ++turno) {
        int minuto = desde + (turno - corridos) * cada;
        auto siguiente = fecha(faltan.front());
        for (const json* p : faltan)
            siguiente = std::min(siguiente, fecha(p));
        const bool otraFecha = fechaPorDia && siguiente != fechaDelDia;
        fechaDelDia = siguiente;
        if (minuto > hasta || otraFecha) {
            dias += cadaDias;
            cansados.clear();
=======
    for (int turno = 0, corridos = 0, dias = 0; !faltan.empty(); ++turno) {
        int minuto = desde + (turno - corridos) * cada;
        if (minuto > hasta) {
            ++dias;
>>>>>>> origin/claude/project-thread-ef9bw1
            corridos = turno;
            minuto = desde;
        }
        std::set<std::string> ocupados;
        std::vector<json*> quedan;
        std::size_t lugar = 0;
<<<<<<< HEAD
        const auto descansado = [&](const json* p) {
            return cansados.count(texto((*p)["local"], "equipo")) == 0 &&
                   cansados.count(texto((*p)["visitante"], "equipo")) == 0;
        };
        std::vector<json*> enOrden = faltan;
        std::stable_partition(enOrden.begin(), enOrden.end(), descansado);
        for (json* p : enOrden) {
=======
        for (json* p : faltan) {
>>>>>>> origin/claude/project-thread-ef9bw1
            const std::string l = texto((*p)["local"], "equipo"), v = texto((*p)["visitante"], "equipo");
            const bool choca =
                (!l.empty() && ocupados.count(l) != 0) || (!v.empty() && ocupados.count(v) != 0);
            const bool espera = std::any_of(faltan.begin(), faltan.end(), [&](const json* o) {
                return define((*p)["local"], *o) || define((*p)["visitante"], *o);
            });
<<<<<<< HEAD
            if (lugar >= lugares.size() || choca || espera || (fechaPorDia && fecha(p) != fechaDelDia)) {
=======
            if (lugar >= lugares.size() || choca || espera) {
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
            (*p)["motivo"] = "";
        }
        if (quedan.size() == faltan.size()) break; // no puede pasar; antes que dar vueltas para siempre
        std::stable_sort(quedan.begin(), quedan.end(),
                         [](const json* x, const json* y) { return entero(*x, "n") < entero(*y, "n"); });
        faltan = quedan;
        cansados = ocupados;
    }
    // Todavía nadie anotó «el partido 3»: que los números sigan al horario.
    if (!hayResultados(d)) numerar(d);
    return {};
}

/// «Vamos atrasados»: corre la hora de lo que falta jugar ese día.
std::string correr(json& d, const json& a, const Momento& m) {
    const int cuanto = entero(a, "minutos");
    const std::string dia = texto(a, "dia").empty() ? m.dia : texto(a, "dia");
    std::vector<json*> v;
    for (auto& p : d["partidos"])
        if (texto(p, "estado") == "pendiente" && texto(p, "dia") == dia && minutosDe(texto(p, "hora")) >= 0) {
            const int h = minutosDe(texto(p, "hora")) + cuanto;
            if (h < 0 || h >= 24 * 60)
                return traducir("oficio", "Con ese cambio, un partido pasaría a otro día.");
            v.push_back(&p);
        }
    if (cuanto == 0 || v.empty()) return traducir("oficio", "No hay partidos de hoy para correr de hora.");
    for (json* p : v) {
        const int h = minutosDe(texto(*p, "hora")) + cuanto;
        char b[16];
        std::snprintf(b, sizeof b, "%02d:%02d", h / 60 % 24, h % 60);
        (*p)["hora"] = b;
=======
        }
        if (quedan.size() == faltan.size()) break; // no puede pasar; antes que dar vueltas para siempre
        faltan = quedan;
>>>>>>> origin/claude/project-thread-ef9bw1
    }
    return {};
}

<<<<<<< HEAD
/// El que sigue: por horario si lo tiene, si no por número; que ya se sepa quiénes juegan y no esté
/// suspendido. "" si no queda.
std::string proximoDe(const json& d, const Calculo& c) {
    const auto cuando = [](const json& p) {
        return std::make_tuple(texto(p, "dia").empty(), texto(p, "dia"), texto(p, "hora"), entero(p, "n"));
    };
    const json* mejor = nullptr;
    for (const auto& p : d["partidos"])
        if (!Calculo::libre(p) && texto(p, "estado") == "pendiente" && texto(p, "motivo").empty() &&
            !c.equipo(p["local"]).empty() && !c.equipo(p["visitante"]).empty() &&
            (mejor == nullptr || cuando(p) < cuando(*mejor)))
            mejor = &p;
    return mejor != nullptr ? texto(*mejor, "id") : std::string();
}

=======
>>>>>>> origin/claude/project-thread-ef9bw1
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

<<<<<<< HEAD
void ponerTiempo(json& d, json& p, const std::string& t, const Momento& m) {
    const Deporte& dep = deporteDe(d);
    const std::int64_t ahora = m.ahoraMs;
    if (p.value("empezoMs", 0LL) == 0) p["empezoMs"] = ahora, p["vivoDesdeMs"] = m.transmiteDesdeMs;
=======
void ponerTiempo(json& d, json& p, const std::string& t, std::int64_t ahora) {
    const Deporte& dep = deporteDe(d);
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    if (p.value("empezoMs", 0LL) > 0 && p.value("terminoMs", 0LL) == 0) p["terminoMs"] = ahora;
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        if (const std::string v = texto(a, "video"); !v.empty() && v.rfind("https://", 0) != 0)
            return traducir("oficio", "El enlace del video empieza con https://");
        if (texto(a, "dia") != texto(p, "dia") && !texto(a, "dia").empty())
            p["motivo"] = ""; // tiene fecha nueva
        copiarTextos(p, a, {"dia", "hora", "lugar", "video"});
        return {};
    }
    if (accion == "suspender") { // lo jugado queda: se sigue otro día desde ahí
        if (texto(p, "estado") == "final") return traducir("oficio", "Ese partido ya terminó.");
        const std::string motivo = texto(a, "motivo");
        pararReloj(p, m.ahoraMs);
        p["estado"] = "pendiente";
        p["motivo"] = motivo.empty() ? traducirEvento("oficio", "Suspendido") : motivo;
        if (texto(d, "enJuego") == texto(p, "id")) d["enJuego"] = "";
=======
        copiarTextos(p, a, {"dia", "hora", "lugar"});
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        p["motivo"] = "";
        d["enJuego"] = p["id"];
        if (logico(a, "arranca") && texto(p, "tiempo").empty()) ponerTiempo(d, p, dep.tiempos.front(), m);
=======
        d["enJuego"] = p["id"];
>>>>>>> origin/claude/project-thread-ef9bw1
        return {};
    }
    if (accion == "resultado") {
        const int l = entero(a, "tantosLocal", -1), v = entero(a, "tantosVisitante", -1);
        if (l < 0 || v < 0 || l > 999 || v > 999)
            return traducir("oficio", "Faltan los tantos de los dos equipos.");
        p["tantosLocal"] = l;
        p["tantosVisitante"] = v;
<<<<<<< HEAD
        p["motivo"] = texto(a, "motivo"); // «No se presentó»
=======
>>>>>>> origin/claude/project-thread-ef9bw1
        if (a.contains("tantos") && a["tantos"].is_array()) {
            p["tantos"] = json::array();
            for (const auto& t : a["tantos"])
                p["tantos"].push_back({{"lado", texto(t, "lado") == "visitante" ? "visitante" : "local"},
                                       {"quien", texto(t, "quien")},
                                       {"minuto", texto(t, "minuto")},
<<<<<<< HEAD
                                       {"tipo", texto(t, "tipo")},
                                       {"vale", std::max(1, entero(t, "vale", 1))}});
        }
        // Si se corrigió para abajo, los goles anotados que sobran se van: los últimos.
        for (const auto& [lado, tope] : {std::pair<std::string, int>{"local", l}, {"visitante", v}}) {
            int suma = 0;
            for (const auto& t : p["tantos"])
                if (texto(t, "lado") == lado) suma += std::max(1, entero(t, "vale", 1));
            for (std::size_t i = p["tantos"].size(); i-- > 0 && suma > tope;)
                if (texto(p["tantos"][i], "lado") == lado) {
                    suma -= std::max(1, entero(p["tantos"][i], "vale", 1));
                    p["tantos"].erase(p["tantos"].begin() + static_cast<std::ptrdiff_t>(i));
                }
        }
=======
                                       {"vale", std::max(1, entero(t, "vale", 1))}});
        }
>>>>>>> origin/claude/project-thread-ef9bw1
        return terminar(d, p, a, m.ahoraMs);
    }
    if (accion == "borrar_resultado") {
        const json limpio = partidoNuevo(d, "", 0, {}, {});
<<<<<<< HEAD
        for (const char* k : {"estado", "tantosLocal", "tantosVisitante", "penales", "motivo", "empezoMs",
                              "terminoMs", "vivoDesdeMs", "tiempo", "tantos", "tarjetas", "reloj"})
=======
        for (const char* k :
             {"estado", "tantosLocal", "tantosVisitante", "penales", "tiempo", "tantos", "tarjetas", "reloj"})
>>>>>>> origin/claude/project-thread-ef9bw1
            p[k] = limpio[k];
        if (d["enJuego"] == p["id"]) d["enJuego"] = "";
        return {};
    }
    if (accion == "terminar") return terminar(d, p, a, m.ahoraMs);

    // Lo que sigue es del partido andando.
    if (accion == "quien") { // completar quién hizo el último tanto (o el `cual`, desde 0)
        const int n = static_cast<int>(p["tantos"].size()), cual = entero(a, "cual", n - 1);
        if (cual < 0 || cual >= n) return traducir("oficio", "Ese partido no tiene tantos cargados.");
<<<<<<< HEAD
        copiarTextos(p["tantos"][static_cast<std::size_t>(cual)], a, {"quien", "minuto", "tipo"});
=======
        copiarTextos(p["tantos"][static_cast<std::size_t>(cual)], a, {"quien", "minuto"});
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        p["tantos"].push_back({{"lado", lado},
                               {"quien", texto(a, "quien")},
                               {"minuto", minuto},
                               {"tipo", texto(a, "tipo")},
                               {"vale", vale}});
=======
        p["tantos"].push_back(
            {{"lado", lado}, {"quien", texto(a, "quien")}, {"minuto", minuto}, {"vale", vale}});
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        ponerTiempo(d, p, t, m);
=======
        ponerTiempo(d, p, t, m.ahoraMs);
>>>>>>> origin/claude/project-thread-ef9bw1
        return {};
    }
    if (accion == "reloj") {
        if (a.contains("minuto"))
            p["reloj"] = {
                {"corre", p["reloj"]["corre"]},
                {"desdeMs", m.ahoraMs},
                {"acumuladoMs", static_cast<std::int64_t>(std::max(0, entero(a, "minuto"))) * 60000}};
<<<<<<< HEAD
        if (a.contains("sumaSeg"))
            p["reloj"]["acumuladoMs"] = std::max<std::int64_t>(
                p["reloj"].value("acumuladoMs", 0LL) + static_cast<std::int64_t>(entero(a, "sumaSeg")) * 1000,
                p["reloj"].value("acumuladoMs", 0LL) - jugadoMs(p, m.ahoraMs));
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        if (a.contains("mostrarNombres")) d["mostrarNombres"] = logico(a, "mostrarNombres");
        if (a.contains("puntos")) {
            const json x = a["puntos"];
            d["puntos"] = !x.is_object()
                              ? json(nullptr)
                              : json{{"gana", std::clamp(entero(x, "gana", deporteDe(d).gana), 0, 10)},
                                     {"empata", std::clamp(entero(x, "empata", deporteDe(d).empata), 0, 10)},
                                     {"pierde", std::clamp(entero(x, "pierde", deporteDe(d).pierde), 0, 10)}};
        }
        if (a.contains("desempate"))
            d["desempate"] = texto(a, "desempate") == "entre" ? "entre" : "diferencia";
        return {};
    }
    if (accion == "correr") return correr(d, a, m);
    if (accion == "jugadores") {
        std::string e;
        json* q = pedirPorId(d["equipos"], a, e);
        if (q != nullptr) (*q)["jugadores"] = jugadoresDe(texto(a, "texto"));
        return e;
    }
    if (accion == "siguiente") {
        if (const json* p = porId(d["partidos"], texto(d, "enJuego"));
            p != nullptr && texto(*p, "estado") == "en_juego" && !texto(*p, "tiempo").empty())
            return traducir("oficio", "Primero terminá el partido que se está jugando.");
        const std::string id = proximoDe(d, Calculo(d));
        if (id.empty()) return traducir("oficio", "No quedan partidos por jugar.");
        json b = a;
        b["id"] = id;
        return enPartido(d, "jugar", b, m);
    }
=======
        return {};
    }
>>>>>>> origin/claude/project-thread-ef9bw1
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

<<<<<<< HEAD
/// Quién es, para el operador: «9 Martina», si está en la lista; si no, lo que se anotó.
std::string quienEs(const json& d, const std::string& equipo, const std::string& quien) {
    if (const json* e = porId(d["equipos"], equipo); e != nullptr && e->contains("jugadores"))
        for (const auto& j : (*e)["jugadores"])
            if (!quien.empty() && texto(j, "numero") == quien)
                return recortar(quien + " " + texto(j, "nombre"));
    return quien;
}
/// Quién es, para el público: el nombre solo si se decidió mostrarlo; si no, el número.
std::string quienSeVe(const json& d, const std::string& equipo, const std::string& quien) {
    const auto cifra = [](char x) { return x >= '0' && x <= '9'; };
    const std::string todo = quienEs(d, equipo, quien);
    std::size_t n = 0;
    while (n < todo.size() && cifra(todo[n]))
        ++n;
    const std::string nombre = recortar(todo.substr(n));
    if (logico(d, "mostrarNombres") && !nombre.empty()) return nombre;
    return n > 0 ? llenar(traducirEvento("oficio", "Nº %1"), {todo.substr(0, n)}) : std::string();
}

/// Los minutos de cada partido en el video del último vivo, como los lee YouTube en la descripción.
std::string capitulos(const json& d, const Calculo& c) {
    std::int64_t vivo = 0;
    std::vector<const json*> v;
    for (const auto& p : d["partidos"])
        vivo = std::max(vivo, p.value("vivoDesdeMs", std::int64_t{0}));
    if (vivo == 0) return {};
    for (const auto& p : d["partidos"])
        if (p.value("vivoDesdeMs", std::int64_t{0}) == vivo) v.push_back(&p);
    std::stable_sort(v.begin(), v.end(), [](const json* a, const json* b) {
        return a->value("empezoMs", std::int64_t{0}) < b->value("empezoMs", std::int64_t{0});
    });
    std::string out;
    for (const json* p : v) {
        const std::int64_t seg = (p->value("empezoMs", std::int64_t{0}) - vivo) / 1000;
        // YouTube pide que el primero sea 0:00 y que cada uno dure al menos diez segundos.
        if (out.empty() && seg >= 10) out = "0:00 " + traducirEvento("oficio", "Comienzo");
        out += (out.empty() ? "" : "\n") + (out.empty() ? "0:00" : mmss(seg)) + " " +
               c.escrito((*p)["local"]) + " - " + c.escrito((*p)["visitante"]);
    }
    return out;
}

=======
>>>>>>> origin/claude/project-thread-ef9bw1
json vista(const json& d, const Momento& m) {
    const Calculo c(d);
    const Deporte& dep = deporteDe(d);
    std::map<std::string, json> sigue;
    for (const auto& p : d["partidos"])
        for (const char* lado : {"local", "visitante"})
            if (p[lado].contains("gana"))
                sigue[texto(p[lado], "gana")] = {{"partido", p["id"]}, {"lado", lado}};
    const auto oNulo = [](const std::string& s) { return s.empty() ? json(nullptr) : json(s); };
<<<<<<< HEAD
    json tarjetas = json::object(), anotados = json::object();
    const auto partido = [&](const json& p) {
        const std::string id = texto(p, "id");
        const auto conNombre = [&](const json& lista) {
            json out = lista;
            for (auto& x : out)
                x["nombre"] = quienEs(
                    d,
                    c.equipo(
                        p[(texto(x, "lado") == "local") != (texto(x, "tipo") == "en_contra") ? "local"
                                                                                             : "visitante"]),
                    texto(x, "quien"));
            return out;
        };
        if (!p["tarjetas"].empty()) tarjetas[id] = conNombre(p["tarjetas"]);
        json tantos = json::array();
        if (!p["tantos"].empty()) anotados[id] = conNombre(p["tantos"]);
        for (json t : p["tantos"]) {
            const bool contra = texto(t, "tipo") == "en_contra"; // lo hizo uno del otro equipo
            const char* suyo = (texto(t, "lado") == "local") != contra ? "local" : "visitante";
            t["quien"] = quienSeVe(d, c.equipo(p[suyo]), texto(t, "quien"));
            t["tipo"] = texto(t, "tipo");
            tantos.push_back(t);
        }
=======
    json tarjetas = json::object();
    const auto partido = [&](const json& p) {
        const std::string id = texto(p, "id");
        if (!p["tarjetas"].empty()) tarjetas[id] = p["tarjetas"];
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
                    {"tantos", tantos},
                    {"motivo", texto(p, "motivo")},
                    {"video", texto(p, "video")},
=======
                    {"tantos", p["tantos"]},
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    // Goleadores, tarjetas por jugador y vallas: se cuentan de lo cargado, nunca se escriben.
    json goleadores = json::array(), sanciones = json::array(), vallas = json::array();
    const auto delJugador = [&](json& lista, const std::string& equipo, const std::string& quien) -> json& {
        for (auto& x : lista)
            if (texto(x, "equipo") == equipo && texto(x, "clave") == quien) return x;
        lista.push_back({{"equipo", equipo},
                         {"clave", quien},
                         {"nombre", quienEs(d, equipo, quien)},
                         {"quien", quienSeVe(d, equipo, quien)}});
        return lista.back();
    };
    for (const auto& e : d["equipos"])
        vallas.push_back({{"equipo", e["id"]}, {"pj", 0}, {"gc", 0}, {"enCero", 0}});
    for (const auto& p : d["partidos"]) {
        if (Calculo::libre(p)) continue;
        for (const auto& t : p["tantos"]) {
            if (texto(t, "quien").empty() || texto(t, "tipo") == "en_contra") continue;
            json& x = delJugador(goleadores, c.equipo(p[texto(t, "lado")]), texto(t, "quien"));
            x["goles"] = entero(x, "goles") + std::max(1, entero(t, "vale", 1));
        }
        for (const auto& t : p["tarjetas"]) {
            if (texto(t, "quien").empty()) continue;
            json& x = delJugador(sanciones, c.equipo(p[texto(t, "lado")]), texto(t, "quien"));
            const std::string color = texto(t, "color");
            x[color] = entero(x, color.c_str()) + 1;
        }
        if (texto(p, "estado") != "final") continue;
        for (auto& x : vallas)
            for (const bool local : {true, false})
                if (texto(x, "equipo") == c.equipo(p[local ? "local" : "visitante"])) {
                    const int gc = entero(p, local ? "tantosVisitante" : "tantosLocal");
                    x["pj"] = entero(x, "pj") + 1, x["gc"] = entero(x, "gc") + gc;
                    x["enCero"] = entero(x, "enCero") + (gc == 0 ? 1 : 0);
                }
    }
    std::stable_sort(goleadores.begin(), goleadores.end(),
                     [](const json& x, const json& y) { return entero(x, "goles") > entero(y, "goles"); });
    std::stable_sort(sanciones.begin(), sanciones.end(), [](const json& x, const json& y) {
        return std::make_pair(entero(x, "roja"), entero(x, "amarilla")) >
               std::make_pair(entero(y, "roja"), entero(y, "amarilla"));
    });
    // La menos vencida es por partido: el que jugó menos no gana por eso.
    std::stable_sort(vallas.begin(), vallas.end(), [](const json& x, const json& y) {
        const int a = entero(x, "pj"), b = entero(y, "pj");
        if (a == 0 || b == 0) return a > b;
        return entero(x, "gc") * b < entero(y, "gc") * a;
    });
    json losQueSeVen = json::array();
    for (const auto& g : goleadores)
        if (!texto(g, "quien").empty())
            losQueSeVen.push_back({{"equipo", g["equipo"]}, {"quien", g["quien"]}, {"goles", g["goles"]}});
    json planteles = json::object();
    for (const auto& e : d["equipos"])
        planteles[texto(e, "id")] = e.value("jugadores", json::array());
=======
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
>>>>>>> origin/claude/project-thread-ef9bw1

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
<<<<<<< HEAD
            {"goleadores", losQueSeVen},
=======
>>>>>>> origin/claude/project-thread-ef9bw1
            {"privado",
             {{"deporte", dep.id},
              {"minutos", d["minutos"]},
              {"tiempos", dep.tiempos},
              {"vale", dep.vale},
              {"jugados", jugadosN},
              {"total", totalN},
<<<<<<< HEAD
              {"proximo", proximoDe(d, c)},
              {"ultimo", pj != nullptr ? enJuego : ""},
              {"reloj", reloj},
              {"tarjetas", tarjetas},
              {"tantos", anotados},
              {"jugadores", planteles},
              {"goleadores", goleadores},
              {"sanciones", sanciones},
              {"vallas", vallas},
              {"mostrarNombres", logico(d, "mostrarNombres")},
              {"puntos", d.value("puntos", json(nullptr))},
              {"desempate", d.value("desempate", "diferencia")},
              {"vueltas", d.value("vueltas", 1)},
              {"clasifican", d.value("clasifican", 2)},
              {"capitulos", capitulos(d, c)},
=======
              {"proximo", proximo},
              {"ultimo", pj != nullptr ? enJuego : ""},
              {"reloj", reloj},
              {"tarjetas", tarjetas},
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    const auto color = [&](const json& id) {
        const json* e = id.is_string() ? porId(v["equipos"], id.get<std::string>()) : nullptr;
        return e != nullptr ? texto(*e, "color") : std::string();
    };
    std::vector<json> todos;
    const auto sumar = [&](json p, const json& donde) {
        p["donde"] = donde;
        if (!logico(p, "libre")) todos.push_back(std::move(p));
    };
    for (const auto& g : v["grupos"])
        for (const auto& p : g["partidos"])
            sumar(p, v["grupos"].size() > 1 ? g["nombre"] : json(""));
    for (const auto& r : v["rondas"])
        for (const auto& p : r["partidos"])
            sumar(p, r["nombre"]);
    if (v["tercero"].is_object()) sumar(v["tercero"], traducirEvento("oficio", "Tercer puesto"));
=======
    std::vector<json> todos;
    for (const auto& g : v["grupos"])
        for (const auto& p : g["partidos"])
            todos.push_back(p);
    for (const auto& r : v["rondas"])
        for (const auto& p : r["partidos"])
            if (!logico(p, "libre")) todos.push_back(p);
    if (v["tercero"].is_object()) todos.push_back(v["tercero"]);
>>>>>>> origin/claude/project-thread-ef9bw1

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
<<<<<<< HEAD
                         {"colorLocal", color(p["local"])},
                         {"colorVisitante", color(p["visitante"])},
                         {"tiempo", t}}}});
        // El resultado en grande: en el entretiempo y al terminar, con lo que sigue.
        const auto autores = [&](const char* lado) {
            std::string out;
            for (const auto& x : p["tantos"]) {
                const std::string quien = texto(x, "quien"), minuto = texto(x, "minuto");
                if (texto(x, "lado") != lado || quien.empty()) continue;
                std::string uno = quien + (minuto.empty() ? "" : " " + minuto + "'");
                if (texto(x, "tipo") == "en_contra")
                    uno = llenar(traducirEvento("oficio", "%1 (en contra)"), {uno});
                out += (out.empty() ? "" : "\n") + uno;
            }
            return out;
        };
        std::string abajo = texto(p, "donde");
        for (const auto& x : todos)
            if (texto(p, "estado") == "final" && texto(x, "id") == texto(pr, "proximo"))
                abajo = llenar(traducirEvento("oficio", "Sigue: %1 - %2"),
                               {texto(x, "localTexto"), texto(x, "visitanteTexto")}) +
                        (texto(x, "hora").empty() ? "" : " · " + texto(x, "hora"));
        out.push_back(
            {{"grafico", "resultado"},
             {"valores",
              {{"titulo", texto(p, "estado") == "final" ? traducirEvento("oficio", "Final del partido")
                          : texto(p, "tiempo") == "ET"  ? traducirEvento("oficio", "Entretiempo")
                                                        : traducirEvento("oficio", "Así van")},
               {"local", p["localTexto"]},
               {"visitante", p["visitanteTexto"]},
               {"colorLocal", color(p["local"])},
               {"colorVisitante", color(p["visitante"])},
               {"golesLocal", p["tantosLocal"]},
               {"golesVisitante", p["tantosVisitante"]},
               {"penales", p["penales"].is_object()
                               ? llenar(traducirEvento("oficio", "%1 - %2 en penales"),
                                        {texto(p["penales"], "local"), texto(p["penales"], "visitante")})
                               : std::string()},
               {"autoresLocal", autores("local")},
               {"autoresVisitante", autores("visitante")},
               {"bajada", abajo}}}});
=======
                         {"tiempo", t}}}});
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
                         : !texto(p, "motivo").empty() ? texto(p, "motivo")
                                                       : texto(p, "hora")));
=======
                             : texto(p, "hora")));
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
    if (!v["goleadores"].empty()) {
        std::string r;
        int n = 0;
        for (const auto& g : v["goleadores"]) {
            if (++n > 8) break;
            r += (r.empty() ? "" : "\n") + texto(g, "quien") + " (" + sigla(g["equipo"]) + ") | " +
                 texto(g, "goles");
        }
        out.push_back({{"grafico", "goleadores"}, {"valores", {{"renglones", r}}}});
    }
=======
>>>>>>> origin/claude/project-thread-ef9bw1
    if (!v["rondas"].empty()) {
        json r = json::array();
        for (const auto& x : v["rondas"]) {
            json ps = json::array();
            for (const auto& p : x["partidos"])
                ps.push_back({{"l", p["localTexto"]},
                              {"v", p["visitanteTexto"]},
                              {"tl", texto(p, "estado") == "pendiente" ? json("") : p["tantosLocal"]},
                              {"tv", texto(p, "estado") == "pendiente" ? json("") : p["tantosVisitante"]},
<<<<<<< HEAD
                              {"cl", color(p["local"])},
                              {"cv", color(p["visitante"])},
                              {"pl", p["penales"].is_object() ? p["penales"]["local"] : json(nullptr)},
                              {"pv", p["penales"].is_object() ? p["penales"]["visitante"] : json(nullptr)},
                              {"h", p["hora"]},
=======
>>>>>>> origin/claude/project-thread-ef9bw1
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
<<<<<<< HEAD
        {"armar",
         "equipos (lista de nombres o {nombre, sigla, color}), formato: eliminacion | liga | "
         "grupos, nombre, deporte: futbol | futsal | handbol | hockey | basquet | rugby | voley | "
         "otro, grupos, clasifican, vueltas (2: ida y vuelta), tercerPuesto, sortear, minutos (de cada "
         "tiempo); sin equipos usa los que ya están; reemplazar: true si ya hay resultados (los borra)"},
        {"horarios",
         "dia (AAAA-MM-DD), desde (HH:MM), cadaMin, hasta, lugares: [canchas], fechaPorDia: true para una "
         "fecha por día, cadaDias (7: todas las semanas). Reparte lo que falta jugar"},
        {"correr", "minutos (negativo para adelantar), dia: corre la hora de lo que falta jugar hoy"},
        {"partido", "id, dia, hora, lugar, video (el enlace https del partido)"},
        {"suspender",
         "id (sin id, el que está en juego), motivo. Con un día nuevo en «partido» vuelve a la lista"},
        {"equipo", "id, nombre, sigla, color"},
        {"jugadores", "id del equipo, texto: uno por línea, «9 Martina». Es del operador"},
        {"jugar", "id: ese partido pasa al marcador; arranca: true para que empiece ya"},
        {"siguiente", "el próximo partido pasa al marcador; arranca: true para que empiece ya"},
        {"tiempo", "tiempo: uno de privado.tiempos; el último termina el partido"},
        {"tanto",
         "lado: local | visitante (a quién se le suma), quien (el número o el nombre), minuto, vale, tipo: "
         "penal | en_contra"},
        {"quien", "quien, minuto, tipo, cual: de quién fue un tanto ya cargado (sin cual, el último)"},
        {"quitar_tanto", "lado"},
        {"tarjeta", "lado, quien, color: amarilla | roja | verde | azul, minuto"},
        {"reloj", "corre: true | false, minuto, sumaSeg"},
        {"terminar",
         "id (sin id, el que está en juego), penalesLocal y penalesVisitante si empataron en la llave"},
        {"resultado", "id, tantosLocal, tantosVisitante, penalesLocal, penalesVisitante, motivo («No se "
                      "presentó»), tantos: [{lado, quien, minuto, vale, tipo}]"},
        {"borrar_resultado", "id"},
        {"desempatar", "id del equipo que ganó el sorteo entre los que quedaron iguales"},
        {"grupo_en_pantalla", "grupo: el que muestra el gráfico de posiciones"},
        {"ajustes",
         "nombre, minutos, mostrarNombres (apagado, el público ve «Nº 9»), puntos: {gana, empata, pierde} o "
         "null para los del deporte, desempate: diferencia | entre (primero lo jugado entre ellos)"},
=======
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
>>>>>>> origin/claude/project-thread-ef9bw1
        {"vaciar", "reemplazar: true si ya hay resultados"}};
}

} // namespace

Oficio torneo() { return {"torneo", vacio, aplicar, vista, rotulos, acciones, ""}; }

} // namespace ba::app::oficio
