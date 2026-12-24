// ============================================================================
// src/app/oficio/Torneo.cpp — el torneo: equipos, partidos, resultados, tablas y la llave
//
// Un partido no guarda «juega Norte»: guarda de dónde sale cada lado ({equipo}, {gana: p3},
// {pierde: p3}, {grupo, puesto} o {libre}), y quién es se calcula cada vez. Así corregir un
// resultado corrige lo que sigue, y no hay dos verdades.
//
// Lo que no se permite: que una corrección cambie quién jugó un partido que ya empezó. Se
// compara antes y después (`jugados`) y, si cambia, la acción devuelve el error.
//
// Los nombres de quienes juegan son del operador: con «mostrarNombres» apagado (de fábrica; en
// inferiores juegan menores) al público, en la página y en la imagen, le llega «Nº 9». La lista
// de jugadores y las tarjetas no salen nunca.
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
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
    int extra;             ///< minutos de cada tiempo extra
    int retiro;            ///< los tantos del rival cuando un equipo no se presenta
    bool sets = false;     ///< se juega a ganar sets: los puntos no son el resultado
};
const std::vector<Deporte>& deportes() {
    static const std::vector<Deporte> t{
        {"futbol", {"1T", "ET", "2T", "Final"}, 45, 3, 1, 0, {1}, 15, 3},
        {"futsal", {"1T", "ET", "2T", "Final"}, 20, 3, 1, 0, {1}, 5, 3},
        {"handbol", {"1T", "ET", "2T", "Final"}, 30, 2, 1, 0, {1}, 5, 10},
        {"hockey", {"1C", "2C", "ET", "3C", "4C", "Final"}, 15, 3, 1, 0, {1}, 7, 3},
        {"basquet", {"1C", "2C", "ET", "3C", "4C", "Final"}, 10, 2, 0, 1, {1, 2, 3}, 5, 20},
        {"rugby", {"1T", "ET", "2T", "Final"}, 40, 4, 2, 0, {5, 2, 3}, 10, 28},
        {"voley", {"1S", "2S", "3S", "4S", "5S", "Final"}, 0, 3, 0, 0, {1}, 0, 3, true},
        {"otro", {"1T", "ET", "2T", "Final"}, 0, 3, 1, 0, {1}, 0, 3}};
    return t;
}
const Deporte& deporteDe(const json& d) {
    const std::string id = texto(d, "deporte");
    for (const Deporte& x : deportes())
        if (id == x.id) return x;
    return deportes().front();
}

/// Cuántos sets hay que ganar: los tiempos son el máximo que se puede jugar.
int setsParaGanar(const Deporte& dep) { return static_cast<int>(dep.tiempos.size()) / 2; }

json vacio() {
    return {{"nombre", ""},
            {"deporte", "futbol"},
            {"formato", "eliminacion"},
            {"minutos", 45},
            {"clasifican", 2},
            {"vueltas", 1},
            {"mostrarNombres", false},
            {"acompana", true},
            {"carteles", true},
            {"vivoPorPartido", false},
            {"puntos", nullptr},
            {"desempate", "diferencia"},
            // Cómo se ve la llave, en la imagen y en la página. tema: "" sigue al de la ventana.
            {"arbol",
             {{"tema", ""},
              {"fondo", "#0a1a3a"},
              {"acento", "#facc15"},
              {"forma", "auto"},
              {"desde", 0},
              {"tercero", true},
              {"escudos", true},
              {"horarios", true},
              {"nombres", "auto"},
              {"resaltar", ""}}},
            {"armado", json::object()},     // con qué se armó: el formulario abre con eso
            {"calendario", json::object()}, // lo último que se pidió en «horarios»
            {"equipos", json::array()},
            {"partidos", json::array()},
            {"enJuego", ""},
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
            // Iguales en todo: hasta que se cargue el sorteo, no se sabe quién es.
            const json& fila = it->second[static_cast<std::size_t>(puesto - 1)];
            if (logico(fila, "sortear")) return {};
            return texto(fila, "equipo");
        }
        return {};
    }
    bool retirado(const std::string& id) const {
        const json* e = id.empty() ? nullptr : porId(d["equipos"], id);
        return e != nullptr && logico(*e, "retirado");
    }
    /// Qué lado se retiró del torneo sin jugar este partido, o "". Si fueron los dos, da igual quién pasa:
    /// el que sigue gana también el próximo.
    std::string seRetiro(const json& p) const {
        if (libre(p) || texto(p, "estado") != "pendiente") return {};
        const std::string local = equipo(p["local"]), visitante = equipo(p["visitante"]);
        if (local.empty() || visitante.empty()) return {}; // sin rival todavía, no lo ganó nadie
        if (retirado(visitante)) return "visitante";
        if (retirado(local)) return "local";
        return {};
    }
    std::string estado(const json& p) const { return seRetiro(p).empty() ? texto(p, "estado") : "final"; }
    /// Los tantos de un lado; los de un partido que no se jugó son los del reglamento.
    int tantos(const json& p, const char* lado) const {
        if (const std::string q = seRetiro(p); !q.empty()) return q == lado ? 0 : deporteDe(d).retiro;
        return entero(p, std::string(lado) == "local" ? "tantosLocal" : "tantosVisitante");
    }
    static bool libre(const json& p) {
        return p["local"].contains("libre") || p["visitante"].contains("libre");
    }
    /// La ida de esa vuelta, o nullptr: ese cruce se define en un solo partido.
    const json* ida(const json& vuelta) const {
        const auto it = partidos.find(texto(vuelta, "ida"));
        return it != partidos.end() ? it->second : nullptr;
    }
    /// Los tantos de la serie, desde el lado de `vuelta`. En la ida los lados están al revés.
    std::pair<int, int> global(const json& vuelta) const {
        const json* i = ida(vuelta);
        return {tantos(vuelta, "local") + (i != nullptr ? tantos(*i, "visitante") : 0),
                tantos(vuelta, "visitante") + (i != nullptr ? tantos(*i, "local") : 0)};
    }
    /// «local», «visitante», «empate» o "" (no terminó). En una vuelta, quién ganó la serie.
    std::string ganador(const json& p) const {
        if (p["visitante"].contains("libre")) return "local";
        if (p["local"].contains("libre")) return "visitante";
        if (const std::string q = seRetiro(p); !q.empty()) return q == "local" ? "visitante" : "local";
        if (texto(p, "estado") != "final") return {};
        if (const json* i = ida(p); i != nullptr && estado(*i) != "final") return {};
        const auto [l, v] = global(p);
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
        // Lo que vale cada resultado: lo del deporte, o lo que diga el reglamento de esta liga.
        const json reglas = d.value("puntos", json(nullptr));
        const auto puntos = [&](const char* k, int fabrica) {
            return reglas.is_object() ? entero(reglas, k, fabrica) : fabrica;
        };
        const int gana = puntos("gana", dep.gana), empata = puntos("empata", dep.empata),
                  pierde = puntos("pierde", dep.pierde);
        // Vóley: un partido que se definió en el último set suele repartir distinto (2 y 1).
        const int ganaAlFinal = dep.sets ? puntos("ganaAlFinal", 2) : gana,
                  pierdeAlFinal = dep.sets ? puntos("pierdeAlFinal", 1) : pierde;
        const auto alFinal = [&](int tl, int tv) {
            return dep.sets && std::max(tl, tv) == setsParaGanar(dep) && std::min(tl, tv) == setsParaGanar(dep) - 1;
        };
        const bool primeroEntre = texto(d, "desempate") == "entre";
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
            if (estado(p) != "final") {
                completo = false;
                continue;
            }
            Fila* l = fila(texto(p["local"], "equipo"));
            Fila* v = fila(texto(p["visitante"], "equipo"));
            if (l == nullptr || v == nullptr) continue;
            jugados.push_back(&p);
            const int tl = tantos(p, "local"), tv = tantos(p, "visitante");
            ++l->pj, ++v->pj;
            l->gf += tl, l->gc += tv, v->gf += tv, v->gc += tl;
            if (tl == tv) {
                ++l->e, ++v->e;
                l->pts += empata, v->pts += empata;
            } else {
                Fila *g = tl > tv ? l : v, *q = tl > tv ? v : l;
                ++g->g, ++q->p;
                const bool cerrado = alFinal(tl, tv) && seRetiro(p).empty();
                g->pts += cerrado ? ganaAlFinal : gana, q->pts += cerrado ? pierdeAlFinal : pierde;
            }
        }
        const auto igual = [](const Fila& a, const Fila& b) {
            return a.pts == b.pts && a.gf - a.gc == b.gf - b.gc && a.gf == b.gf;
        };
        // Lo jugado entre los que siguen iguales en puntos, diferencia y tantos; o solo en puntos, si el
        // reglamento mira primero el resultado entre ellos.
        for (const json* p : jugados) {
            Fila* l = fila(texto((*p)["local"], "equipo"));
            Fila* v = fila(texto((*p)["visitante"], "equipo"));
            if (primeroEntre ? l->pts != v->pts : !igual(*l, *v)) continue;
            const int dif = tantos(*p, "local") - tantos(*p, "visitante");
            l->entre += dif > 0 ? 1 : dif < 0 ? -1 : 0;
            v->entre += dif < 0 ? 1 : dif > 0 ? -1 : 0;
        }
        std::sort(f.begin(), f.end(), [primeroEntre](const Fila& a, const Fila& b) {
            const int da = a.gf - a.gc, db = b.gf - b.gc;
            if (a.pts != b.pts) return a.pts > b.pts;
            if (primeroEntre && a.entre != b.entre) return a.entre > b.entre;
            if (da != db) return da > db;
            if (a.gf != b.gf) return a.gf > b.gf;
            if (a.entre != b.entre) return a.entre > b.entre;
            if (a.sorteo != b.sorteo) return a.sorteo > b.sorteo;
            return a.orden < b.orden;
        });
        const bool pasan = texto(d, "formato") == "grupos";
        // El que se bajó con el grupo sin terminar no pasa a la llave: va al final y entra el que sigue. En una
        // liga, el que se retiró no puede salir campeón: va al final con lo que sumó.
        const auto fuera = [&](const Fila& x) {
            const json* e = porId(d["equipos"], x.equipo);
            return e != nullptr && logico(*e, "retirado") && (!pasan || logico(*e, "sinLlave"));
        };
        std::stable_partition(f.begin(), f.end(), [&](const Fila& x) { return !fuera(x); });
        const int clasifican = entero(d, "clasifican", 2);
        json out = json::array();
        std::size_t desde = 0; ///< el primero de los que están iguales a este
        for (std::size_t i = 0; i < f.size(); ++i) {
            const Fila& x = f[i];
            const auto iguala = [&](std::size_t j) {
                return j < f.size() && fuera(f[j]) == fuera(x) && igual(f[j], x) && f[j].entre == x.entre &&
                       f[j].sorteo == x.sorteo;
            };
            if (i == 0 || !iguala(i - 1)) desde = i;
            const bool empatado = completo && x.pj > 0 && ((i > 0 && iguala(i - 1)) || iguala(i + 1));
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
                 {"clasifica", pasan && !fuera(x) && static_cast<int>(i) < clasifican},
                 {"retirado", fuera(x)},
                 // Nada los separa: el orden es el de carga hasta que se sortee.
                 {"empatado", empatado},
                 // Y ese orden define algo (quién pasa y en qué puesto, o el campeón): hay que sortear.
                 {"sortear", empatado && !fuera(x) &&
                                 (pasan ? static_cast<int>(desde) < clasifican : desde == 0 && f.size() > 1)}});
        }
        return out;
    }
};

/// Ese partido ya tiene algo jugado: terminó, se está jugando, o se suspendió con tiempo jugado, tantos o
/// tarjetas. Un suspendido vuelve a «pendiente», pero lo jugado cuenta.
bool empezado(const json& p) {
    if (texto(p, "estado") != "pendiente") return true;
    const auto hay = [&p](const char* k) { return p.contains(k) && p[k].is_array() && !p[k].empty(); };
    return p.value("empezoMs", std::int64_t{0}) > 0 || hay("tantos") || hay("tarjetas") || hay("sets") ||
           entero(p, "tantosLocal") > 0 || entero(p, "tantosVisitante") > 0 || entero(p, "puntosLocal") > 0 ||
           entero(p, "puntosVisitante") > 0;
}

/// Quiénes jugaron cada partido que ya empezó: no puede cambiar por corregir otro.
std::map<std::string, std::string> jugados(const json& d) {
    const Calculo c(d);
    std::map<std::string, std::string> out;
    for (const auto& p : d["partidos"])
        if (!Calculo::libre(p) && empezado(p))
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
                  {"sorteo", 0},
                  {"jugadores", json::array()}};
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
            {"motivo", ""},
            {"video", ""},
            {"empezoMs", 0},
            {"terminoMs", 0},
            {"vivoSeg", nullptr}, ///< en qué segundo del vivo y de la grabación empezó
            {"videoSeg", nullptr},
            {"vivoDesdeMs", 0}, ///< el vivo en el que empezó, para saber en qué minuto del video está
            {"tiempo", ""},
            {"tantos", json::array()},
            {"tarjetas", json::array()},
            {"sets", json::array()}, ///< los que ya cerraron: {local, visitante}
            {"puntosLocal", 0},      ///< los del set que se juega
            {"puntosVisitante", 0},
            {"extra", 0},             ///< tiempos extra que se empezaron
            {"tanda", json::array()}, ///< los penales, uno por uno: {lado, gol}
            {"tocado", false},        ///< le cambiaron el horario a mano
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

/// El partido de ida de `vuelta`: los mismos lados, en la otra cancha.
void sumarIda(json& d, json& vuelta) {
    json i = partidoNuevo(d, "ida", entero(vuelta, "ronda"), vuelta["visitante"], vuelta["local"]);
    vuelta["ida"] = i["id"];
    d["partidos"].push_back(std::move(i));
    vuelta["id"] = idNuevo(d["partidos"], "p");
}

/// La llave con esos lados en orden de siembra. Los que sobran pasan libres. Con «idaYVuelta», cada
/// cruce son dos partidos, salvo la final y el tercer puesto.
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
        if (logico(d, "idaYVuelta") && tamano > 2 && !Calculo::libre(p)) sumarIda(d, p);
        antes.push_back(texto(p, "id"));
        d["partidos"].push_back(std::move(p));
    }
    for (int ronda = 1; antes.size() > 1; ++ronda) {
        const bool semis = antes.size() == 2;
        std::vector<std::string> ahora;
        // Con tres equipos, uno pasa solo a la final y nadie pierde esa semifinal: no hay con quién jugarlo.
        const bool deVerdad = semis && std::ranges::all_of(antes, [&](const std::string& id) {
                                  return !Calculo::libre(*porId(d["partidos"], id));
                              });
        if (deVerdad && tercero && tamano >= 4) {
            json t = partidoNuevo(d, "tercero", ronda, {{"pierde", antes[0]}}, {{"pierde", antes[1]}});
            d["partidos"].push_back(std::move(t));
        }
        for (std::size_t i = 0; i + 1 < antes.size(); i += 2) {
            json p = partidoNuevo(d, "llave", ronda, {{"gana", antes[i]}}, {{"gana", antes[i + 1]}});
            if (logico(d, "idaYVuelta") && !semis) sumarIda(d, p);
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
    const std::size_t n = ids.size(), vueltas = static_cast<std::size_t>(entero(d, "vueltas", 1));
    for (std::size_t fecha = 0; fecha < (n - 1) * vueltas; ++fecha) {
        for (std::size_t i = 0; i < n / 2; ++i) {
            std::string l = ids[i], v = ids[n - 1 - i];
            if (l.empty() || v.empty()) continue;
            const std::size_t deLaVuelta = fecha % (n - 1);
            if (i == 0 && deLaVuelta % 2 != 0) std::swap(l, v); // que el fijo no sea siempre local
            if (fecha >= n - 1) std::swap(l, v);                // en la revancha se cambia de cancha
            json p = partidoNuevo(d, "grupo", static_cast<int>(fecha), {{"equipo", l}}, {{"equipo", v}});
            p["grupo"] = grupo;
            d["partidos"].push_back(std::move(p));
        }
        std::rotate(ids.begin() + 1, ids.end() - 1, ids.end());
    }
}

/// El número de cada partido, en el orden en que se juegan: por horario si lo tienen; si no, los
/// grupos por fecha y después la llave.
void numerar(json& d) {
    std::vector<json*> v;
    for (auto& p : d["partidos"])
        if (!Calculo::libre(p)) v.push_back(&p);
    const auto clave = [](const json* p) {
        const std::string dia = texto(*p, "dia");
        return std::make_tuple(dia.empty() ? "9999" : dia, texto(*p, "hora"), texto(*p, "fase") != "grupo",
                               entero(*p, "ronda"), texto(*p, "fase") != "ida", texto(*p, "fase") == "llave");
    };
    std::stable_sort(v.begin(), v.end(), [&](const json* a, const json* b) { return clave(a) < clave(b); });
    int n = 0;
    for (json* p : v)
        (*p)["n"] = ++n;
}

bool hayResultados(const json& d) {
    return std::any_of(d["partidos"].begin(), d["partidos"].end(), [](const json& p) { return empezado(p); });
}

int horariosTocados(const json& d) {
    return static_cast<int>(std::count_if(d["partidos"].begin(), d["partidos"].end(),
                                          [](const json& p) { return logico(p, "tocado"); }));
}

std::string armar(json& d, const json& a, const Momento& m) {
    if (!hayResultados(d) && horariosTocados(d) > 0 && !logico(a, "reemplazar"))
        return traducir("oficio",
                        "Hay horarios cambiados a mano. Para armarlo de nuevo hay que confirmar que "
                        "se pierden.");
    if (hayResultados(d) && !logico(a, "reemplazar"))
        return traducir(
            "oficio",
            "Este torneo ya tiene resultados. Para armarlo de nuevo hay que confirmar que se borran.");
    json eq;
    if (a.contains("equipos")) {
        eq = equiposDe(a);
        // La misma lista otra vez: el que sigue conserva sus jugadores.
        for (auto& e : eq)
            for (const auto& x : d["equipos"])
                if (texto(x, "nombre") == texto(e, "nombre")) {
                    e["jugadores"] = x.value("jugadores", json::array());
                    e["escudo"] = texto(x, "escudo");
                }
        for (auto& e : eq)
            e.erase("retirado"), e.erase("sinLlave");
    } else { // cambiar cómo se juega, con los que ya están
        eq = d["equipos"];
        for (auto& e : eq)
            e["grupo"] = "", e["sorteo"] = 0, e.erase("retirado"), e.erase("sinLlave");
    }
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
    n["vueltas"] = formato == "eliminacion" ? 1 : std::clamp(entero(a, "vueltas", 1), 1, 2);
    n["idaYVuelta"] = formato != "liga" && logico(a, "idaYVuelta");
    for (const char* k :
         {"mostrarNombres", "acompana", "carteles", "vivoPorPartido", "puntos", "desempate", "arbol"})
        n[k] = d[k];
    n["arbol"]["desde"] = 0, n["arbol"]["resaltar"] = ""; // eran de la llave anterior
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
    for (const char* k : {"formato", "grupos", "clasifican", "vueltas", "idaYVuelta", "tercerPuesto"})
        if (a.contains(k)) n["armado"][k] = a[k];
    n["calendario"] = d["calendario"];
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
/// quede antes que el que lo define. Si se puede, nadie juega dos seguidos. Con «fechaPorDia»,
/// cada fecha (o ronda) va en un día distinto; «cadaDias» es lo que hay entre uno y otro: 7 para
/// los que juegan todos los sábados.
std::string horarios(json& d, const json& a, const Momento& m) {
    const Calculo c(d);
    const int desde = minutosDe(texto(a, "desde")), cada = entero(a, "cadaMin", 60);
    // Hasta qué hora se empieza un partido. Sin decirlo, las 22, o la del primero si es más tarde: un
    // torneo nocturno no pasa partidos a otro día porque sí.
    const bool conHasta = !texto(a, "hasta").empty();
    const int hasta = conHasta ? minutosDe(texto(a, "hasta")) : std::min(23 * 60 + 59, std::max(22 * 60, desde + 3 * 60));
    const int cadaDias = std::clamp(entero(a, "cadaDias", 1), 1, 60);
    const bool fechaPorDia = logico(a, "fechaPorDia");
    const std::string dia = texto(a, "dia").empty() ? m.dia : diaMas(texto(a, "dia"), 0);
    if (dia.empty()) return traducir("oficio", "El día va así: 2026-10-25.");
    if (desde < 0) return traducir("oficio", "La hora del primer partido va así: 15:00.");
    if (cada < 5) return traducir("oficio", "Entre un partido y otro tiene que haber al menos 5 minutos.");
    if (hasta < 0) return traducir("oficio", "La hora límite va así: 22:00.");
    if (hasta < desde)
        return llenar(traducir("oficio", "El primer partido (%1) queda después de la hora límite (%2)."),
                      {texto(a, "desde"), texto(a, "hasta")});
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
        if (!Calculo::libre(p) && c.estado(p) == "pendiente") faltan.push_back(&p);
    std::stable_sort(faltan.begin(), faltan.end(),
                     [](const json* x, const json* y) { return entero(*x, "n") < entero(*y, "n"); });
    const auto esSuIda = [](const json& p, const json& otro) {
        return !texto(p, "ida").empty() && texto(p, "ida") == texto(otro, "id");
    };
    const auto define = [&](const json& lado, const json& otro) { // ¿`otro` tiene que jugarse antes?
        return texto(lado, "gana") == texto(otro, "id") || texto(lado, "pierde") == texto(otro, "id") ||
               (lado.contains("grupo") && texto(otro, "fase") == "grupo" &&
                texto(otro, "grupo") == texto(lado, "grupo"));
    };
    const auto fecha = [](const json* p) {
        // La ida y la vuelta de una ronda son dos fechas.
        return std::make_pair(texto(*p, "fase") != "grupo",
                              entero(*p, "ronda") * 2 + (texto(*p, "ida").empty() ? 0 : 1));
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
            corridos = turno;
            minuto = desde;
        }
        std::set<std::string> ocupados;
        std::vector<json*> quedan;
        std::size_t lugar = 0;
        const auto descansado = [&](const json* p) {
            return cansados.count(texto((*p)["local"], "equipo")) == 0 &&
                   cansados.count(texto((*p)["visitante"], "equipo")) == 0;
        };
        std::vector<json*> enOrden = faltan;
        std::stable_partition(enOrden.begin(), enOrden.end(), descansado);
        for (json* p : enOrden) {
            const std::string l = texto((*p)["local"], "equipo"), v = texto((*p)["visitante"], "equipo");
            const bool choca =
                (!l.empty() && ocupados.count(l) != 0) || (!v.empty() && ocupados.count(v) != 0);
            const bool espera = std::any_of(faltan.begin(), faltan.end(), [&](const json* o) {
                return define((*p)["local"], *o) || define((*p)["visitante"], *o) || esSuIda(*p, *o);
            });
            if (lugar >= lugares.size() || choca || espera || (fechaPorDia && fecha(p) != fechaDelDia)) {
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
            (*p)["motivo"] = "";
            (*p)["tocado"] = false;
        }
        if (quedan.size() == faltan.size()) break; // no puede pasar; antes que dar vueltas para siempre
        std::stable_sort(quedan.begin(), quedan.end(),
                         [](const json* x, const json* y) { return entero(*x, "n") < entero(*y, "n"); });
        faltan = quedan;
        cansados = ocupados;
    }
    // Los que no entraron en el día hasta esa hora y pasaron a otro: la ventana lo dice.
    int otroDia = 0;
    if (!fechaPorDia)
        for (const auto& p : d["partidos"])
            if (!Calculo::libre(p) && c.estado(p) == "pendiente" && !texto(p, "dia").empty() && texto(p, "dia") != dia)
                ++otroDia;
    d["calendario"] = {{"dia", dia},
                       {"desde", texto(a, "desde")},
                       {"cadaMin", cada},
                       {"lugares", lugares},
                       {"fechaPorDia", fechaPorDia},
                       {"cadaDias", cadaDias},
                       {"hasta", conHasta ? texto(a, "hasta") : std::string()},
                       {"otroDia", otroDia}};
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
        (*p)["tocado"] = true;
    }
    return {};
}

/// Sumar o sacar equipos antes de jugar: se arma otra vez, igual que la última, con los mismos horarios.
std::string cambiarEquipos(json& d, const std::string& accion, const json& a, const Momento& m) {
    if (hayResultados(d))
        return accion == "sumar_equipos"
                   ? traducir("oficio", "Ya se jugó algún partido: no se pueden sumar equipos.")
                   : traducir("oficio", "Ya se jugó algún partido: en vez de sacarlo, marcá que se retiró.");
    if (accion == "sumar_equipos") {
        for (json e : equiposDe(a)) {
            if (std::any_of(d["equipos"].begin(), d["equipos"].end(),
                            [&](const json& x) { return texto(x, "nombre") == texto(e, "nombre"); }))
                continue;
            e["id"] = idNuevo(d["equipos"], "e");
            // Lo que se elige solo, sin repetir a los que ya están.
            const std::string base = texto(e, "sigla");
            for (int n = 2;
                 std::any_of(d["equipos"].begin(), d["equipos"].end(),
                             [&](const json& x) { return texto(x, "sigla") == texto(e, "sigla"); });
                 ++n)
                e["sigla"] = base.substr(0, 2) + std::to_string(n);
            for (const char* k : kColores)
                if (std::none_of(d["equipos"].begin(), d["equipos"].end(),
                                 [&](const json& x) { return texto(x, "color") == k; })) {
                    e["color"] = k;
                    break;
                }
            d["equipos"].push_back(std::move(e));
        }
    } else {
        std::string e;
        const json* q = pedirPorId(d["equipos"], a, e);
        if (q == nullptr) return e;
        const std::string id = texto(*q, "id");
        std::erase_if(d["equipos"].get_ref<json::array_t&>(),
                      [&](const json& x) { return texto(x, "id") == id; });
        if (texto(d["arbol"], "resaltar") == id) d["arbol"]["resaltar"] = "";
    }
    json pedido = d["armado"];
    pedido["formato"] = d["formato"];
    if (!pedido.contains("idaYVuelta")) pedido["idaYVuelta"] = logico(d, "idaYVuelta");
    if (!pedido.contains("vueltas")) pedido["vueltas"] = entero(d, "vueltas", 1);
    pedido["minutos"] = d["minutos"];
    pedido["reemplazar"] = logico(a, "reemplazar");
    if (const std::string e = armar(d, pedido, m); !e.empty()) return e;
    json cuando = d["calendario"];
    if (cuando.empty()) return {};
    if (texto(cuando, "hasta").empty()) cuando.erase("hasta");
    return horarios(d, cuando, m);
}

/// El que sigue: por horario si lo tiene, si no por número; que ya se sepa quiénes juegan y no esté
/// suspendido. Uno de un día que ya pasó y quedó sin cargar va después de los de hoy. "" si no queda.
std::string proximoDe(const json& d, const Calculo& c, const std::string& hoy) {
    const auto cuando = [&hoy](const json& p) {
        const std::string dia = texto(p, "dia");
        return std::make_tuple(!dia.empty() && !hoy.empty() && dia < hoy, dia.empty(), dia, texto(p, "hora"),
                               entero(p, "n"));
    };
    const auto faltaLaIda = [&c](const json& p) {
        const json* i = c.ida(p);
        return i != nullptr && c.estado(*i) != "final";
    };
    const json* mejor = nullptr;
    for (const auto& p : d["partidos"])
        if (!Calculo::libre(p) && c.estado(p) == "pendiente" && texto(p, "motivo").empty() &&
            !faltaLaIda(p) && !c.equipo(p["local"]).empty() && !c.equipo(p["visitante"]).empty() &&
            (mejor == nullptr || cuando(p) < cuando(*mejor)))
            mejor = &p;
    return mejor != nullptr ? texto(*mejor, "id") : std::string();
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

/// «1E» es el primer tiempo extra. 0 si ese tiempo no es uno.
int cualExtra(const std::string& t) {
    return t.size() == 2 && t[1] == 'E' && t[0] >= '1' && t[0] <= '9' ? t[0] - '0' : 0;
}
bool esBasquet(const json& d) { return std::string(deporteDe(d).id) == "basquet"; }
/// Las tarjetas que usa cada deporte. En básquet no hay: se cobran faltas.
std::vector<std::string> coloresDe(const Deporte& dep) {
    const std::string id = dep.id;
    if (id == "basquet") return {};
    if (id == "hockey") return {"verde", "amarilla", "roja"};
    if (id == "handbol") return {"amarilla", "roja", "azul"};
    if (id == "otro") return {"amarilla", "roja", "verde", "azul"};
    return {"amarilla", "roja"};
}
/// Cómo se define un empate que no puede quedar: «penales», «suplementario» (básquet) o «» (vóley: no empata).
std::string desempateDe(const Deporte& dep) {
    if (dep.sets) return {};
    return std::string(dep.id) == "basquet" ? "suplementario" : "penales";
}
/// Ese partido no puede quedar empatado, y así como va, queda. En básquet no hay empate nunca: también en
/// la liga y en los grupos se juega el suplementario.
bool hayQueDefinir(const Calculo& c, const json& p) {
    if (texto(p, "fase") == "ida" || deporteDe(c.d).sets) return false;
    if (texto(p, "fase") == "grupo" && !esBasquet(c.d)) return false;
    const auto [l, v] = c.global(p);
    return l == v;
}
/// Los tiempos de este partido: los del deporte, y los extra y los penales si se llegó a eso. En básquet los
/// extra son los que hagan falta; en los demás, dos.
std::vector<std::string> tiemposDe(const Deporte& dep, const json& p) {
    std::vector<std::string> t(dep.tiempos.begin(), dep.tiempos.end() - 1);
    const int van = entero(p, "extra"), extra = van == 0 || std::string(dep.id) == "basquet" ? van : 2;
    for (int i = 1; i <= extra; ++i)
        t.push_back(std::to_string(i) + "E");
    if (texto(p, "tiempo") == "PEN" || (p.contains("tanda") && !p["tanda"].empty())) t.emplace_back("PEN");
    t.push_back(dep.tiempos.back());
    return t;
}

/// Cómo va la tanda. Definida: el que va abajo ya no llega, o se acabaron las cinco y hay diferencia.
struct Tanda {
    int local = 0, visitante = 0, tirosLocal = 0, tirosVisitante = 0;
    bool definida = false;
};
/// Los tiros de cada uno en la tanda: cinco, o tres en algunas categorías infantiles.
int tirosDe(const json& d) { return entero(d, "tiros", 5) == 3 ? 3 : 5; }
Tanda tandaDe(const json& p, int tiros) {
    Tanda t;
    if (!p.contains("tanda")) return t;
    for (const auto& x : p["tanda"]) {
        const bool local = texto(x, "lado") == "local";
        ++(local ? t.tirosLocal : t.tirosVisitante);
        if (logico(x, "gol")) ++(local ? t.local : t.visitante);
    }
    const int serie = std::max({tiros, t.tirosLocal, t.tirosVisitante});
    t.definida =
        t.local > t.visitante + serie - t.tirosVisitante || t.visitante > t.local + serie - t.tirosLocal;
    return t;
}

/// Cierra el set que se juega: lo gana quien lleva más puntos.
void cerrarSet(json& p) {
    const int l = entero(p, "puntosLocal"), v = entero(p, "puntosVisitante");
    if (l == v) return;
    p["sets"].push_back({{"local", l}, {"visitante", v}});
    const char* k = l > v ? "tantosLocal" : "tantosVisitante";
    p[k] = entero(p, k) + 1;
    p["puntosLocal"] = 0, p["puntosVisitante"] = 0;
}

/// El minuto que se dice: 23, o «45+2» si el tiempo se pasó. "" sin reloj.
std::string minutoDe(const json& d, const json& p, std::int64_t ahora);

/// Cuántos tiempos jugados (sin el entretiempo) hay antes de `tiempo`.
int tiemposAntes(const Deporte& dep, const std::string& tiempo) {
    int n = 0;
    for (const std::string& t : dep.tiempos) {
        if (t == tiempo) return n;
        if (t != "ET" && t != "Final") ++n;
    }
    return n;
}
std::int64_t empiezaEnMs(const json& d, const std::string& t) {
    const Deporte& dep = deporteDe(d);
    return (static_cast<std::int64_t>(tiemposAntes(dep, t)) * entero(d, "minutos") +
            static_cast<std::int64_t>(std::max(0, cualExtra(t) - 1)) * dep.extra) *
           60000;
}
std::string minutoDe(const json& d, const json& p, std::int64_t ahora) {
    const std::string t = texto(p, "tiempo");
    const std::int64_t va = jugadoMs(p, ahora);
    if (entero(d, "minutos") <= 0 || va <= 0 || t.empty()) return {};
    const std::int64_t minuto = va / 60000 + 1;
    if (t == "ET" || t == "PEN" || t == deporteDe(d).tiempos.back()) return std::to_string(minuto);
    const std::int64_t tope =
        empiezaEnMs(d, t) / 60000 + (cualExtra(t) > 0 ? deporteDe(d).extra : entero(d, "minutos"));
    return minuto <= tope ? std::to_string(minuto)
                          : std::to_string(tope) + "+" + std::to_string(minuto - tope);
}

/// En qué segundo del vivo y de la grabación pasó esto: la página abre el video ahí. Con el vivo y la
/// grabación de ese momento: si el vivo se cortó y se salió con otro, los segundos son de ese otro.
void enElVideo(json& x, const Momento& m) {
    const auto seg = [&](std::int64_t desde) {
        return desde > 0 && m.ahoraMs >= desde ? json((m.ahoraMs - desde) / 1000) : json(nullptr);
    };
    x["vivoSeg"] = seg(m.transmiteDesdeMs);
    x["videoSeg"] = seg(m.grabaDesdeMs);
    x["vivoDesdeMs"] = m.transmiteDesdeMs;
    x["grabaDesdeMs"] = m.grabaDesdeMs;
}

/// Un rato de juego seguido: el partido entero, o lo que se jugó antes y después de una suspensión.
void abrirTramo(json& p, const Momento& m) {
    if (!p.contains("tramos") || !p["tramos"].is_array()) p["tramos"] = json::array();
    if (!p["tramos"].empty() && p["tramos"].back().value("hastaMs", std::int64_t{0}) == 0) return;
    json t = {{"desdeMs", m.ahoraMs}, {"hastaMs", 0}};
    enElVideo(t, m);
    p["tramos"].push_back(std::move(t));
}
void cerrarTramo(json& p, std::int64_t ahora) {
    if (!p.contains("tramos") || !p["tramos"].is_array() || p["tramos"].empty()) return;
    json& t = p["tramos"].back();
    if (t.value("hastaMs", std::int64_t{0}) == 0) t["hastaMs"] = ahora;
}

void ponerTiempo(json& d, json& p, const std::string& t, const Momento& m) {
    const Deporte& dep = deporteDe(d);
    const std::int64_t ahora = m.ahoraMs;
    if (p.value("empezoMs", 0LL) == 0) {
        p["empezoMs"] = ahora;
        p["vivoDesdeMs"] = m.transmiteDesdeMs;
        enElVideo(p, m);
        p.erase("grabaDesdeMs");
        abrirTramo(p, m);
    }
    pararReloj(p, ahora);
    if (dep.sets && t != texto(p, "tiempo")) cerrarSet(p);
    p["tiempo"] = t;
    p["extra"] = std::max(entero(p, "extra"), cualExtra(t));
    if (t == "ET" || t == "PEN" || t == dep.tiempos.back()) return;
    // El segundo tiempo arranca en 45: el minuto que se dice y que va con cada gol.
    p["reloj"]["acumuladoMs"] = empiezaEnMs(d, t);
    if (entero(d, "minutos") > 0) correrReloj(p, ahora);
}

std::string terminar(const json& d, json& p, const json& a, std::int64_t ahora) {
    const Calculo c(d);
    if (c.equipo(p["local"]).empty() || c.equipo(p["visitante"]).empty())
        return traducir("oficio", "Todavía no se sabe quiénes juegan ese partido.");
    if (const json* i = c.ida(p); i != nullptr && c.estado(*i) != "final")
        return traducir("oficio", "Primero cargá el partido de ida.");
    if (deporteDe(d).sets) cerrarSet(p);
    const auto [l, v] = c.global(p);
    const bool define = texto(p, "fase") != "grupo" && texto(p, "fase") != "ida";
    // Corregir la ida no puede dejar empatada una serie que ya se definió, ni dejar unos penales que ya no
    // hacían falta (y que dirían otro ganador).
    if (texto(p, "fase") == "ida")
        for (const auto& w : d["partidos"]) {
            if (texto(w, "ida") != texto(p, "id") || texto(w, "estado") != "final") continue;
            const bool empata = c.global(w).first == c.global(w).second, conPenales = w["penales"].is_object();
            if (empata && !conPenales)
                return traducir("oficio", "Con ese resultado la serie queda empatada y la vuelta ya se jugó. "
                                          "Borrá primero el resultado de la vuelta.");
            if (!empata && conPenales)
                return traducir("oficio", "Con ese resultado la serie ya no queda empatada, y la vuelta se definió "
                                          "por penales. Borrá primero el resultado de la vuelta.");
        }
    if (l == v && esBasquet(d) && texto(p, "fase") != "ida")
        return traducir("oficio", "En básquet no hay empate: falta el suplementario.");
    p["penales"] = nullptr;
    if (l == v && define) {
        const Tanda t = tandaDe(p, tirosDe(d));
        const bool hubo = !p["tanda"].empty();
        const int pl = entero(a, "penalesLocal", hubo ? t.local : -1),
                  pv = entero(a, "penalesVisitante", hubo ? t.visitante : -1);
        if (pl < 0 || pv < 0 || pl == pv)
            return traducir("oficio", "Empataron y alguien tiene que pasar: cargá el desempate por penales.");
        p["penales"] = {{"local", pl}, {"visitante", pv}};
    }
    pararReloj(p, ahora);
    if (p.value("empezoMs", 0LL) > 0 && p.value("terminoMs", 0LL) == 0) p["terminoMs"] = ahora;
    cerrarTramo(p, ahora);
    p["estado"] = "final";
    p["tiempo"] = deporteDe(d).tiempos.back();
    return {};
}

/// Cuántas letras tiene (UTF-8).
std::size_t letras(const std::string& s) {
    return static_cast<std::size_t>(
        std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
constexpr std::size_t kNombreMax = 60, kMotivoMax = 80, kMinutoMax = 8;
/// Lo que se escribe a mano tiene tope: un nombre, el minuto, el motivo y el tipo de un tanto.
std::string revisarTextos(const json& a) {
    if (letras(texto(a, "quien")) > kNombreMax)
        return llenar(traducir("oficio", "El nombre puede tener hasta %1 letras."), {std::to_string(kNombreMax)});
    if (letras(texto(a, "minuto")) > kMinutoMax) return traducir("oficio", "El minuto va así: 23, o 45+2.");
    if (letras(texto(a, "motivo")) > kMotivoMax)
        return llenar(traducir("oficio", "El motivo puede tener hasta %1 letras."), {std::to_string(kMotivoMax)});
    if (const std::string t = texto(a, "tipo"); a.contains("tipo") && !t.empty() && t != "penal" && t != "en_contra")
        return traducir("oficio", "El tipo de un tanto es «penal» o «en_contra».");
    return {};
}
/// "" si `vale` es lo que puede valer un tanto en este deporte: 1; 1, 2 o 3 en básquet; 5, 2 o 3 en rugby.
std::string revisarVale(const Deporte& dep, int vale) {
    if (std::find(dep.vale.begin(), dep.vale.end(), vale) != dep.vale.end()) return {};
    std::string l;
    for (std::size_t i = 0; i < dep.vale.size(); ++i)
        l += (i == 0 ? "" : i + 1 == dep.vale.size() ? " o " : ", ") + std::to_string(dep.vale[i]);
    return llenar(traducir("oficio", "En este deporte un tanto vale %1."), {l});
}
/// Un id para un gol o una tarjeta de esa lista, que no vuelve a salir aunque se quite el último: lleva la
/// hora en que se cargó. No se guarda un contador aparte: dos pasos que lo tocaran no se podrían deshacer
/// uno sin el otro.
std::string idEnLaLista(const json& lista, const char* prefijo, std::int64_t ahoraMs) {
    const std::string base = prefijo + std::to_string(ahoraMs % 100000000000LL);
    std::string id = base;
    for (int n = 2; std::any_of(lista.begin(), lista.end(), [&](const json& x) { return texto(x, "id") == id; }); ++n)
        id = base + "-" + std::to_string(n);
    return id;
}
/// El gol o la tarjeta que pide `a`: por su id (`clave`), o por su lugar (`cual`, desde 0); sin ninguno de
/// los dos, el último.
json* elDeLaLista(json& lista, const json& a, const char* clave) {
    if (a.contains(clave)) {
        for (auto& x : lista)
            if (texto(x, "id") == texto(a, clave)) return &x;
        return nullptr;
    }
    const int n = static_cast<int>(lista.size()), cual = entero(a, "cual", n - 1);
    return cual >= 0 && cual < n ? &lista[static_cast<std::size_t>(cual)] : nullptr;
}
/// Se sigue un partido que se había suspendido: un tramo nuevo y, si lleva reloj, el reloj andando.
void retomar(const json& d, json& p, const Momento& m) {
    if (p.value("empezoMs", std::int64_t{0}) == 0 || texto(p, "tiempo").empty()) return;
    abrirTramo(p, m);
    const std::string t = texto(p, "tiempo");
    if (entero(d, "minutos") > 0 && t != "ET" && t != "PEN" && t != deporteDe(d).tiempos.back() &&
        !logico(p["reloj"], "corre"))
        correrReloj(p, m.ahoraMs);
}
/// Vóley: vuelve al set que se acaba de cerrar, con sus puntos. Solo si el que se juega va 0 a 0.
bool reabrirSet(json& p) {
    if (!p["sets"].is_array() || p["sets"].empty() || entero(p, "puntosLocal") != 0 ||
        entero(p, "puntosVisitante") != 0)
        return false;
    const json s = p["sets"].back();
    p["sets"].erase(p["sets"].end() - 1);
    const int l = entero(s, "local"), v = entero(s, "visitante");
    p["puntosLocal"] = l, p["puntosVisitante"] = v;
    const char* k = l > v ? "tantosLocal" : "tantosVisitante";
    p[k] = std::max(0, entero(p, k) - 1);
    p["tiempo"] = std::to_string(p["sets"].size() + 1) + "S";
    return true;
}

std::string enPartido(json& d, const std::string& accion, const json& a, const Momento& m) {
    if (std::string e = revisarTextos(a); !e.empty()) return e;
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
    if (!Calculo(d).seRetiro(p).empty())
        return traducir("oficio", "Uno de los dos se retiró: ese partido es del rival. Si volvió, marcalo en "
                                  "los equipos.");
    const Deporte& dep = deporteDe(d);

    if (accion == "partido") {
        if (a.contains("hora") && !texto(a, "hora").empty() && minutosDe(texto(a, "hora")) < 0)
            return traducir("oficio", "La hora va así: 15:30.");
        if (a.contains("dia") && !texto(a, "dia").empty() && diaMas(texto(a, "dia"), 0).empty())
            return traducir("oficio", "El día va así: 2026-10-25.");
        if (const std::string v = texto(a, "video"); !v.empty() && v.rfind("https://", 0) != 0)
            return traducir("oficio", "El enlace del video empieza con https://");
        // Con día u hora nuevos, el suspendido vuelve a la lista (también si se sigue el mismo día).
        if (texto(p, "estado") == "pendiente" &&
            ((!texto(a, "dia").empty() && texto(a, "dia") != texto(p, "dia")) ||
             (!texto(a, "hora").empty() && texto(a, "hora") != texto(p, "hora"))))
            p["motivo"] = "";
        for (const char* k : {"dia", "hora", "lugar"})
            if (a.contains(k) && texto(a, k) != texto(p, k)) p["tocado"] = true;
        copiarTextos(p, a, {"dia", "hora", "lugar", "video"});
        return {};
    }
    if (accion == "suspender") { // lo jugado queda: se sigue otro día desde ahí
        if (texto(p, "estado") == "final") return traducir("oficio", "Ese partido ya terminó.");
        const std::string motivo = texto(a, "motivo");
        pararReloj(p, m.ahoraMs);
        cerrarTramo(p, m.ahoraMs);
        p["estado"] = "pendiente";
        p["motivo"] = motivo.empty() ? traducirEvento("oficio", "Suspendido") : motivo;
        if (texto(d, "enJuego") == texto(p, "id")) d["enJuego"] = "";
        return {};
    }
    if (accion == "jugar") {
        const Calculo c(d);
        if (c.equipo(p["local"]).empty() || c.equipo(p["visitante"]).empty())
            return traducir("oficio", "Todavía no se sabe quiénes juegan ese partido.");
        if (const json* i = c.ida(p); i != nullptr && c.estado(*i) != "final")
            return traducir("oficio", "Primero cargá el partido de ida.");
        if (texto(p, "estado") == "final")
            return traducir("oficio",
                            "Ese partido ya terminó. Para volver a jugarlo, borrá primero el resultado.");
        const json* alAire = porId(d["partidos"], texto(d, "enJuego"));
        const bool otroAlAire = alAire != nullptr && alAire != &p && texto(*alAire, "estado") == "en_juego";
        // Un teléfono no saca del marcador al partido que se está jugando: el suyo se lleva aparte.
        if (otroAlAire && (logico(a, "otraCancha") || (m.porTelefono && !texto(*alAire, "tiempo").empty()))) {
            // Se lleva aparte: el marcador y la imagen siguen con el otro.
            p["estado"] = "en_juego";
            p["motivo"] = "";
            if (texto(p, "tiempo").empty())
                ponerTiempo(d, p, dep.tiempos.front(), m);
            else
                retomar(d, p, m);
            return {};
        }
        // El que estaba elegido y nunca arrancó vuelve a la lista; uno empezado sigue en juego (otra cancha).
        if (json* antes = porId(d["partidos"], texto(d, "enJuego"));
            antes != nullptr && antes != &p && texto(*antes, "estado") == "en_juego" &&
            texto(*antes, "tiempo").empty() && (*antes)["tantos"].empty())
            (*antes)["estado"] = "pendiente";
        p["estado"] = "en_juego";
        p["motivo"] = "";
        d["enJuego"] = p["id"];
        if (logico(a, "arranca") && texto(p, "tiempo").empty())
            ponerTiempo(d, p, dep.tiempos.front(), m);
        else if (logico(a, "arranca"))
            retomar(d, p, m); // se había suspendido: sigue desde donde quedó
        return {};
    }
    if (accion == "resultado") {
        const int l = entero(a, "tantosLocal", -1), v = entero(a, "tantosVisitante", -1);
        if (l < 0 || v < 0 || l > 999 || v > 999)
            return traducir("oficio", "Faltan los tantos de los dos equipos.");
        p["tantosLocal"] = l;
        p["tantosVisitante"] = v;
        p["motivo"] = texto(a, "motivo"); // «No se presentó»
        p["puntosLocal"] = 0, p["puntosVisitante"] = 0;
        if (l + v != static_cast<int>(p["sets"].size())) p["sets"] = json::array(); // ya no son esos
        p["tanda"] = json::array();
        if (a.contains("tantos") && a["tantos"].is_array()) {
            if (a["tantos"].size() > static_cast<std::size_t>(l + v))
                return traducir("oficio", "Hay más goles en la lista que en el resultado.");
            p["tantos"] = json::array();
            for (const auto& t : a["tantos"]) {
                const int vale = entero(t, "vale", dep.vale.front());
                if (std::string e = revisarTextos(t); !e.empty()) return e;
                if (std::string e = revisarVale(dep, vale); !e.empty()) return e;
                p["tantos"].push_back({{"id", idEnLaLista(p["tantos"], "g", m.ahoraMs)},
                                       {"lado", texto(t, "lado") == "visitante" ? "visitante" : "local"},
                                       {"quien", texto(t, "quien")},
                                       {"minuto", texto(t, "minuto")},
                                       {"tipo", texto(t, "tipo")},
                                       {"vale", vale}});
            }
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
        return terminar(d, p, a, m.ahoraMs);
    }
    if (accion == "borrar_resultado") {
        for (const auto& w : d["partidos"])
            if (texto(w, "ida") == texto(p, "id") && texto(w, "estado") != "pendiente")
                return traducir("oficio", "La vuelta de esa serie ya se jugó. Borrá primero su resultado.");
        const json limpio = partidoNuevo(d, "", 0, {}, {});
        for (const char* k :
             {"estado", "tantosLocal", "tantosVisitante", "penales", "motivo", "empezoMs", "terminoMs",
              "vivoDesdeMs", "vivoSeg", "videoSeg", "tiempo", "tantos", "tarjetas", "sets", "puntosLocal",
              "puntosVisitante", "extra", "tanda", "reloj"})
            p[k] = limpio[k];
        p.erase("tramos");
        if (d["enJuego"] == p["id"]) d["enJuego"] = "";
        return {};
    }
    if (accion == "terminar") return terminar(d, p, a, m.ahoraMs);

    // Quién hizo un gol ya cargado: el de `tanto` (su id), el `cual` (desde 0) o el último.
    if (accion == "quien") {
        if (p["tantos"].empty()) return traducir("oficio", "Ese partido no tiene tantos cargados.");
        json* t = elDeLaLista(p["tantos"], a, "tanto");
        if (t == nullptr) return traducir("oficio", "Ese gol ya no está: se quitó o se deshizo.");
        copiarTextos(*t, a, {"quien", "minuto", "tipo"});
        return {};
    }
    const std::string lado = texto(a, "lado");
    const bool andando = texto(p, "estado") == "en_juego";
    const std::string minuto =
        a.contains("minuto") ? texto(a, "minuto") : andando ? minutoDe(d, p, m.ahoraMs) : std::string();
    // Las tarjetas se cargan, se cambian y se quitan también con el partido terminado: la planilla que va
    // a la liga tiene que decir la verdad.
    const std::vector<std::string> colores = coloresDe(deporteDe(d));
    const auto revisarColor = [&](const std::string& c) {
        if (colores.empty()) return traducir("oficio", "En este deporte no hay tarjetas.");
        if (std::ranges::find(colores, c) != colores.end()) return std::string();
        std::string lista;
        for (std::size_t i = 0; i < colores.size(); ++i)
            lista += (i == 0 ? "" : i + 1 == colores.size() ? " | " : ", ") + colores[i];
        return llenar(traducir("oficio", "En este deporte la tarjeta es %1."), {lista});
    };
    if (accion == "tarjeta" || accion == "quitar_tarjeta" || accion == "cambiar_tarjeta") {
        if (!empezado(p)) return traducir("oficio", "Ese partido todavía no empezó.");
        if (accion == "tarjeta") {
            if (lado != "local" && lado != "visitante")
                return traducir("oficio", "Falta el lado: «local» o «visitante».");
            const std::string color = texto(a, "color");
            if (std::string e = revisarColor(color); !e.empty()) return e;
            p["tarjetas"].push_back({{"id", idEnLaLista(p["tarjetas"], "t", m.ahoraMs)},
                                     {"lado", lado},
                                     {"quien", texto(a, "quien")},
                                     {"color", color},
                                     {"minuto", minuto}});
            return {};
        }
        if (!a.contains("tarjeta") && !a.contains("cual"))
            return traducir("oficio", "Falta cuál tarjeta: su id («tarjeta») o su lugar («cual», desde 0).");
        json* t = elDeLaLista(p["tarjetas"], a, "tarjeta");
        if (t == nullptr) return traducir("oficio", "Esa tarjeta ya no está.");
        if (accion == "quitar_tarjeta") {
            p["tarjetas"].erase(p["tarjetas"].begin() + (t - &p["tarjetas"][0]));
            return {};
        }
        if (a.contains("lado")) {
            if (lado != "local" && lado != "visitante")
                return traducir("oficio", "Falta el lado: «local» o «visitante».");
            (*t)["lado"] = lado;
        }
        if (a.contains("color")) {
            if (std::string e = revisarColor(texto(a, "color")); !e.empty()) return e;
            (*t)["color"] = texto(a, "color");
        }
        copiarTextos(*t, a, {"quien", "minuto"});
        return {};
    }
    // Lo que sigue es del partido andando.
    if (!andando) return traducir("oficio", "Ese partido no está en juego.");
    if (accion == "tanto") {
        if (lado != "local" && lado != "visitante")
            return traducir("oficio", "Falta el lado: «local» o «visitante».");
        const int vale = entero(a, "vale", dep.vale.front());
        if (std::string e = revisarVale(dep, vale); !e.empty()) return e;
        if (texto(p, "tiempo") == "PEN")
            return traducir("oficio", "Están en los penales: cargá cada tiro en la tanda.");
        if (dep.sets) { // un punto: el resultado son los sets
            const char* k = lado == "local" ? "puntosLocal" : "puntosVisitante";
            p[k] = entero(p, k) + vale;
            return {};
        }
        const char* cuenta = lado == "local" ? "tantosLocal" : "tantosVisitante";
        p[cuenta] = entero(p, cuenta) + vale;
        p["tantos"].push_back({{"id", idEnLaLista(p["tantos"], "g", m.ahoraMs)},
                               {"lado", lado},
                               {"quien", texto(a, "quien")},
                               {"minuto", minuto},
                               {"tipo", texto(a, "tipo")},
                               {"vale", vale}});
        enElVideo(p["tantos"].back(), m);
        return {};
    }
    if (accion == "penal" || accion == "quitar_penal") {
        if (esBasquet(d)) return traducir("oficio", "En básquet no hay penales: se juega otro suplementario.");
        if (!hayQueDefinir(Calculo(d), p))
            return traducir("oficio", "Los penales son para un partido empatado en el que alguien tiene que "
                                      "pasar.");
        if (accion == "quitar_penal") {
            if (p["tanda"].empty()) return traducir("oficio", "No hay ningún penal cargado.");
            p["tanda"].erase(p["tanda"].end() - 1);
        } else {
            if (lado != "local" && lado != "visitante")
                return traducir("oficio", "Falta el lado: «local» o «visitante».");
            if (tandaDe(p, tirosDe(d)).definida) return traducir("oficio", "La tanda ya está definida.");
            if (texto(p, "tiempo") != "PEN") ponerTiempo(d, p, "PEN", m);
            p["tanda"].push_back({{"lado", lado}, {"gol", logico(a, "gol", true)}});
        }
        const Tanda t = tandaDe(p, tirosDe(d));
        p["penales"] =
            p["tanda"].empty() ? json(nullptr) : json{{"local", t.local}, {"visitante", t.visitante}};
        return {};
    }
    if (accion == "quitar_tanto") {
        if (dep.sets) {
            const char* k = lado == "visitante" ? "puntosVisitante" : "puntosLocal";
            // El set recién cerrado, con el que sigue 0 a 0: se vuelve a ese y se le quita el punto ahí.
            if (entero(p, k) == 0) {
                json prueba = p;
                if (!reabrirSet(prueba) || entero(prueba, k) == 0)
                    return traducir("oficio", "Ese equipo no tiene tantos para quitar.");
                p = std::move(prueba);
            }
            p[k] = entero(p, k) - 1;
            return {};
        }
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
        const bool define = cualExtra(t) > 0 || t == "PEN";
        if (define ? cualExtra(t) > 0 && (dep.sets || cualExtra(t) > entero(p, "extra") + 1)
                   : std::find(dep.tiempos.begin(), dep.tiempos.end(), t) == dep.tiempos.end())
            return traducir("oficio", "Ese tiempo no es de este deporte.");
        if (t == "PEN" && esBasquet(d))
            return traducir("oficio", "En básquet no hay penales: se juega otro suplementario.");
        if (dep.sets && t != dep.tiempos.back() && t != texto(p, "tiempo") && !texto(p, "tiempo").empty()) {
            const auto lugar = [&](const std::string& x) {
                return std::find(dep.tiempos.begin(), dep.tiempos.end(), x) - dep.tiempos.begin();
            };
            const auto ahora = lugar(texto(p, "tiempo")), va = lugar(t);
            if (va < ahora) { // corregir: volver al set que se acaba de cerrar
                if (va + 1 != ahora || !reabrirSet(p))
                    return traducir("oficio", "Se puede volver solo al set anterior, y con el que se juega 0 a 0. "
                                              "Quitá primero esos puntos.");
                return {};
            }
            if (entero(p, "puntosLocal") == entero(p, "puntosVisitante"))
                return traducir("oficio", "Este set va empatado: cargá los puntos antes de pasar al otro.");
        }
        // El segundo tiempo extra se juega aunque ya no estén empatados (en básquet no: es otro suplementario).
        if (define && (cualExtra(t) != 2 || esBasquet(d)) && t != texto(p, "tiempo") && !hayQueDefinir(Calculo(d), p))
            return traducir("oficio", "El tiempo extra y los penales son para un partido empatado en el que "
                                      "alguien tiene que pasar.");
        if (t == dep.tiempos.back()) return terminar(d, p, a, m.ahoraMs);
        ponerTiempo(d, p, t, m);
        return {};
    }
    if (accion == "reloj") {
        if (a.contains("minuto"))
            p["reloj"] = {
                {"corre", p["reloj"]["corre"]},
                {"desdeMs", m.ahoraMs},
                {"acumuladoMs", static_cast<std::int64_t>(std::max(0, entero(a, "minuto"))) * 60000}};
        if (a.contains("sumaSeg"))
            p["reloj"]["acumuladoMs"] = std::max<std::int64_t>(
                p["reloj"].value("acumuladoMs", 0LL) + static_cast<std::int64_t>(entero(a, "sumaSeg")) * 1000,
                p["reloj"].value("acumuladoMs", 0LL) - jugadoMs(p, m.ahoraMs));
        if (!a.contains("corre")) return {};
        if (!logico(a, "corre"))
            pararReloj(p, m.ahoraMs);
        else if (!logico(p["reloj"], "corre"))
            correrReloj(p, m.ahoraMs);
        return {};
    }
    return noConozco(accion);
}

// --- Cómo se ve la llave --------------------------------------------------------------------

/// El nombre de un archivo que dejó `subirImagen` en la carpeta Web del evento, no una ruta.
bool esImagenDeLaWeb(const std::string& n) {
    if (n.size() > 160 || n.find_first_of("/\\:?#%\"<>|") != std::string::npos) return false;
    const auto punto = n.rfind('.');
    if (punto == std::string::npos || punto == 0) return false;
    std::string e = n.substr(punto + 1);
    for (char& c : e)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e == "png" || e == "jpg" || e == "jpeg" || e == "webp";
}

/// Los colores de la llave. Los primeros son los de la ventana (qml/interfaces/Deportes.qml);
/// tests/test_arbol_de_resultados.py avisa si dejan de ser iguales.
struct Tema {
    const char *id, *fondo, *tinta, *tenue, *principal, *sobrePrincipal, *acento, *sobreAcento, *tarjeta,
        *linea;
};
constexpr Tema kTemas[] = {
    {"cancha", "#ffffff", "#0c2416", "#48604f", "#137a3e", "#ffffff", "#ffe14a", "#0c2416", "#eff7f1",
     "#cfe3d5"},
    {"ladrillo", "#fffcfa", "#2e160c", "#6d5347", "#b5502a", "#fff5ef", "#ffd84d", "#2e1f02", "#faf0ea",
     "#ecd6ca"},
    {"azul", "#fbfdff", "#0c2136", "#4a6076", "#0f62a8", "#f2f9ff", "#ffd23f", "#1f1902", "#edf5fc",
     "#cbdff0"},
    {"estadio", "#0a1410", "#eef7f1", "#9db8a9", "#14402b", "#effaf3", "#c8f542", "#131c02", "#11211a",
     "#264536"},
    {"noche", "#0a1a3a", "#ffffff", "#c3d3ee", "#2563eb", "#ffffff", "#facc15", "#1c1600", "#142a57",
     "#2f4a80"},
    {"pizarra", "#16181d", "#f5f5f2", "#b4b6bd", "#3a3f4b", "#ffffff", "#ff8a3d", "#241000", "#22252d",
     "#434855"},
};

struct Rgb {
    double r = 0, g = 0, b = 0;
};
bool esColor(const std::string& s) {
    return s.size() == 7 && s[0] == '#' &&
           s.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
}
Rgb aRgb(const std::string& s) {
    const auto n = static_cast<unsigned>(std::stoul(s.substr(1), nullptr, 16));
    return {static_cast<double>(n >> 16 & 255U), static_cast<double>(n >> 8 & 255U),
            static_cast<double>(n & 255U)};
}
std::string mezcla(const std::string& a, const std::string& b, double cuanto) {
    const Rgb x = aRgb(a), y = aRgb(b);
    const auto c = [cuanto](double p, double q) {
        return static_cast<unsigned>(std::lround(p + (q - p) * cuanto));
    };
    char t[8];
    std::snprintf(t, sizeof t, "#%02x%02x%02x", c(x.r, y.r) & 255U, c(x.g, y.g) & 255U, c(x.b, y.b) & 255U);
    return t;
}
double contraste(const std::string& a, const std::string& b) {
    const auto luz = [](const std::string& s) {
        const Rgb x = aRgb(s);
        const auto c = [](double v) {
            v /= 255.0;
            return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * c(x.r) + 0.7152 * c(x.g) + 0.0722 * c(x.b);
    };
    const double x = luz(a), y = luz(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
std::string encima(const std::string& fondo) {
    return contraste(fondo, "#ffffff") >= contraste(fondo, "#111111") ? "#ffffff" : "#111111";
}

/// Ese color o, si se confunde con el fondo, el más parecido que se distingue.
std::string separado(const std::string& color, const std::string& fondo, const std::string& tinta) {
    for (int i = 0; i < 20; ++i)
        if (const std::string c = mezcla(color, tinta, i / 20.0); contraste(c, fondo) >= 3.0) return c;
    return tinta;
}

/// Los nueve colores de ese tema y «fuerte», el que se lee sobre las tarjetas (los tantos, las líneas).
json coloresDelArbol(const json& arbol, const std::string& deLaVentana) {
    const std::string id = texto(arbol, "tema").empty() ? deLaVentana : texto(arbol, "tema");
    json c;
    if (id == "propio" && esColor(texto(arbol, "fondo")) && esColor(texto(arbol, "acento"))) {
        const std::string f = texto(arbol, "fondo"), t = encima(f),
                          a = separado(texto(arbol, "acento"), f, t);
        c = {{"fondo", f},
             {"tinta", t},
             {"tenue", mezcla(f, t, 0.72)},
             {"principal", a},
             {"sobrePrincipal", encima(a)},
             {"acento", a},
             {"sobreAcento", encima(a)},
             {"tarjeta", mezcla(f, t, 0.08)},
             {"linea", mezcla(f, t, 0.26)}};
    } else {
        const Tema* t = &kTemas[4]; // sin ventana que seguir (el asistente solo, otra versión)
        for (const Tema& x : kTemas)
            if (id == x.id) t = &x;
        c = {{"fondo", t->fondo},
             {"tinta", t->tinta},
             {"tenue", t->tenue},
             {"principal", t->principal},
             {"sobrePrincipal", t->sobrePrincipal},
             {"acento", t->acento},
             {"sobreAcento", t->sobreAcento},
             {"tarjeta", t->tarjeta},
             {"linea", t->linea}};
    }
    const std::string tarjeta = texto(c, "tarjeta");
    c["fuerte"] = contraste(texto(c, "acento"), tarjeta) >= 3.0      ? c["acento"]
                  : contraste(texto(c, "principal"), tarjeta) >= 3.0 ? c["principal"]
                                                                     : c["tinta"];
    return c;
}

std::string cambiarArbol(json& d, const json& a) {
    json& x = d["arbol"];
    if (a.contains("tema")) {
        const std::string t = texto(a, "tema");
        if (!t.empty() && t != "propio" &&
            std::none_of(std::begin(kTemas), std::end(kTemas), [&](const Tema& k) { return t == k.id; }))
            return traducir("oficio", "Ese tema del árbol no existe.");
        x["tema"] = t;
    }
    for (const char* k : {"fondo", "acento"})
        if (a.contains(k)) {
            if (!esColor(texto(a, k))) return traducir("oficio", "El color va así: #137a3e.");
            x[k] = texto(a, k);
        }
    if (a.contains("forma")) {
        const std::string f = texto(a, "forma");
        if (f != "auto" && f != "derecha" && f != "centro")
            return traducir("oficio", "La forma del árbol es «auto», «derecha» o «centro».");
        x["forma"] = f;
    }
    if (a.contains("nombres")) {
        const std::string n = texto(a, "nombres");
        if (n != "auto" && n != "siglas")
            return traducir("oficio", "Los nombres del árbol son «auto» o «siglas».");
        x["nombres"] = n;
    }
    if (a.contains("desde")) x["desde"] = std::clamp(entero(a, "desde"), 0, 5);
    for (const char* k : {"tercero", "escudos", "horarios"})
        if (a.contains(k)) x[k] = logico(a, k);
    if (a.contains("resaltar")) {
        const std::string r = texto(a, "resaltar");
        if (!r.empty() && porId(d["partidos"], r) == nullptr && porId(d["equipos"], r) == nullptr)
            return traducir("oficio", "No encuentro ese partido ni ese equipo.");
        x["resaltar"] = r;
    }
    return {};
}

/// Los puntos, el desempate y lo demás que se elige del torneo. Lo que cambia la tabla pasa por el mismo
/// control que una corrección (`aplicar`): no puede cambiar quién jugó un partido que ya se jugó.
std::string ajustes(json& d, const json& a) {
    const Deporte& dep = deporteDe(d);
    if (a.contains("nombre")) d["nombre"] = texto(a, "nombre");
    if (a.contains("minutos")) d["minutos"] = std::clamp(entero(a, "minutos"), 0, 120);
    for (const char* k : {"mostrarNombres", "acompana", "carteles", "vivoPorPartido"})
        if (a.contains(k)) d[k] = logico(a, k);
    if (a.contains("puntos")) {
        const json x = a["puntos"];
        const json antes = d.value("puntos", json(nullptr));
        const auto de = [&](const char* k, int fabrica) {
            return std::clamp(entero(x, k, antes.is_object() ? entero(antes, k, fabrica) : fabrica), 0, 10);
        };
        d["puntos"] = !x.is_object() ? json(nullptr)
                                     : json{{"gana", de("gana", dep.gana)},
                                            {"empata", de("empata", dep.empata)},
                                            {"pierde", de("pierde", dep.pierde)}};
        // Vóley: lo que da un partido que se definió en el último set (3-2): 2 y 1, o 3 y 0.
        if (dep.sets && x.is_object()) {
            d["puntos"]["ganaAlFinal"] = de("ganaAlFinal", 2);
            d["puntos"]["pierdeAlFinal"] = de("pierdeAlFinal", 1);
        }
    }
    if (a.contains("desempate")) d["desempate"] = texto(a, "desempate") == "entre" ? "entre" : "diferencia";
    if (a.contains("tiros")) {
        if (entero(a, "tiros") != 3 && entero(a, "tiros") != 5)
            return traducir("oficio", "La tanda de penales es de 5 o de 3 tiros.");
        d["tiros"] = entero(a, "tiros");
    }
    return {};
}

/// Pedidos que ya se hicieron: un teléfono que no supo si llegó lo manda otra vez con el mismo número, y no
/// cuenta dos veces.
constexpr std::size_t kPedidosQueSeRecuerdan = 40;
bool yaSeHizo(const json& d, const json& a) {
    const std::string n = texto(a, "pedido");
    if (n.empty() || !d.contains("pedidos") || !d["pedidos"].is_array()) return false;
    return std::any_of(d["pedidos"].begin(), d["pedidos"].end(), [&](const json& x) { return x == n; });
}
void anotarPedido(json& d, const json& a) {
    const std::string n = texto(a, "pedido");
    if (n.empty() || n.size() > 64) return;
    if (!d.contains("pedidos") || !d["pedidos"].is_array()) d["pedidos"] = json::array();
    d["pedidos"].push_back(n);
    while (d["pedidos"].size() > kPedidosQueSeRecuerdan)
        d["pedidos"].erase(d["pedidos"].begin());
}

std::string aplicarUna(json& d, const std::string& accion, const json& a, const Momento& m);

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    if (yaSeHizo(d, a)) return {}; // llegó dos veces: la primera ya está
    const std::string e = aplicarUna(d, accion, a, m);
    if (e.empty()) anotarPedido(d, a);
    return e;
}

std::string aplicarUna(json& d, const std::string& accion, const json& a, const Momento& m) {
    if (accion == "sumar_equipos" || accion == "quitar_equipo") return cambiarEquipos(d, accion, a, m);
    if (accion == "armar") return armar(d, a, m);
    if (accion == "vaciar") {
        if (hayResultados(d) && !logico(a, "reemplazar"))
            return traducir(
                "oficio",
                "Este torneo ya tiene resultados. Para armarlo de nuevo hay que confirmar que se borran.");
        d = vacio();
        return {};
    }
    if (accion == "arbol") return cambiarArbol(d, a);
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
        const Calculo c(d);
        const std::string id = proximoDe(d, c, m.dia);
        if (id.empty()) {
            // Lo que falta espera un sorteo: se dice, en vez de «no quedan».
            for (const auto& [g, filas] : c.tablas)
                for (const auto& f : filas)
                    if (logico(f, "sortear"))
                        return llenar(texto(d, "formato") == "liga"
                                          ? traducir("oficio", "Quedaron iguales en todo arriba de la tabla: falta "
                                                               "cargar quién ganó el sorteo, en «Posiciones».")
                                          : traducir("oficio", "En el grupo %1 quedaron iguales en todo: falta cargar "
                                                               "quién ganó el sorteo, en «Posiciones»."),
                                      {g});
            return traducir("oficio", "No quedan partidos por jugar.");
        }
        json b = a;
        b["id"] = id;
        return enPartido(d, "jugar", b, m);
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
        if (a.contains("escudo") && !texto(a, "escudo").empty() && !esImagenDeLaWeb(texto(a, "escudo")))
            return traducir("oficio", "El escudo es una imagen: PNG, JPG o WEBP.");
        copiarTextos(*q, a, {"nombre", "sigla", "color", "escudo"});
        return {};
    }
    const auto antes = jugados(d);
    std::string e;
    if (accion == "ajustes") {
        e = ajustes(d, a);
    } else if (accion == "desempatar") { // el sorteo: ese equipo queda arriba de los que están iguales
        json* q = pedirPorId(d["equipos"], a, e);
        if (q == nullptr) return e;
        int mayor = 0;
        for (const auto& x : d["equipos"])
            mayor = std::max(mayor, entero(x, "sorteo"));
        (*q)["sorteo"] = mayor + 1;
    } else if (accion == "retirar") { // sus partidos sin jugar quedan para el rival; `vuelve` lo deshace
        json* q = pedirPorId(d["equipos"], a, e);
        if (q == nullptr) return e;
        const Calculo c(d);
        for (const auto& p : d["partidos"])
            if (texto(p, "estado") == "en_juego" &&
                (c.equipo(p["local"]) == texto(*q, "id") || c.equipo(p["visitante"]) == texto(*q, "id")))
                return traducir("oficio", "Ese equipo está jugando: primero terminá el partido.");
        const bool vuelve = logico(a, "vuelve");
        if (vuelve)
            q->erase("sinLlave");
        else if (!logico(*q, "retirado")) {
            const auto g = c.cerrado.find(texto(*q, "grupo"));
            (*q)["sinLlave"] = g != c.cerrado.end() && !g->second;
        }
        (*q)["retirado"] = !vuelve;
    } else {
        e = enPartido(d, accion, a, m);
    }
    if (!e.empty()) return e;
    const auto despues = jugados(d);
    for (const auto& [id, quienes] : antes) {
        const auto it = despues.find(id);
        if (it == despues.end() || it->second == quienes) continue; // it == end: es el que se borró
        return llenar(accion == "ajustes"
                          ? traducir("oficio", "Con esa regla, el partido %1 lo habrían jugado otros equipos, y ya "
                                               "se jugó. Para cambiarla, borrá primero el resultado de ese.")
                          : traducir("oficio", "Con ese cambio, el partido %1 lo habrían jugado otros equipos, y "
                                               "ya se jugó. Borrá primero el resultado de ese."),
                      {texto(*porId(d["partidos"], id), "n")});
    }
    return {};
}

/// Desde un teléfono, «Deshacer» vuelve solo lo que el teléfono mismo podría haber hecho: lo del partido (los
/// tantos, las tarjetas, el reloj, el tiempo y el resultado). Nunca los equipos, los nombres de los jugadores,
/// mostrarlos o no, el armado, los horarios ni los ajustes: eso es de la computadora, y se deshace allá.
std::string noVuelve(const json& ahora, const json& antes, const Momento& m) {
    if (!m.porTelefono) return {};
    static const std::set<std::string> delDocumento = {"partidos", "enJuego", "pedidos"};
    static const std::set<std::string> delPartido = {
        "estado",   "tantosLocal", "tantosVisitante", "penales", "empezoMs", "terminoMs",      "vivoDesdeMs",
        "vivoSeg",  "videoSeg",    "grabaDesdeMs",    "tiempo",  "tantos",   "tarjetas",       "sets",
        "extra",    "tanda",       "reloj",           "tramos",  "puntosLocal", "puntosVisitante"};
    const auto distinto = [](const json& a, const json& b, const std::string& k) {
        return a.contains(k) != b.contains(k) || (a.contains(k) && a[k] != b[k]);
    };
    const auto soloEstas = [&](const json& a, const json& b, const std::set<std::string>& se) {
        for (const json* x : {&a, &b})
            for (const auto& [k, v] : x->items())
                if (se.count(k) == 0 && distinto(a, b, k)) return false;
        return true;
    };
    const std::string no = traducir("oficio", "Eso lo cambió la computadora: se deshace allá.");
    if (!ahora.is_object() || !antes.is_object() || !soloEstas(ahora, antes, delDocumento)) return no;
    const json &pa = ahora["partidos"], &pb = antes["partidos"];
    if (!pa.is_array() || !pb.is_array() || pa.size() != pb.size()) return no;
    for (std::size_t i = 0; i < pa.size(); ++i)
        if (texto(pa[i], "id") != texto(pb[i], "id") || !soloEstas(pa[i], pb[i], delPartido)) return no;
    return {};
}

/// Lo que se acaba de hacer, para que «Deshacer» diga qué deshace. "" en lo que no hace falta nombrar.
std::string dice(const std::string& accion, const json& a, const json& /*antes*/, const json& d) {
    const std::string id = texto(a, "id").empty() ? texto(d, "enJuego") : texto(a, "id");
    if (const json* e = porId(d["equipos"], texto(a, "id")); e != nullptr) {
        if (accion == "retirar")
            return llenar(logico(a, "vuelve") ? traducir("oficio", "la vuelta de %1")
                                              : traducir("oficio", "el retiro de %1"),
                          {texto(*e, "nombre")});
        return llenar(traducir("oficio", "el cambio en %1"), {texto(*e, "nombre")});
    }
    if (accion == "quitar_equipo" || accion == "sumar_equipos" || accion == "armar")
        return traducir("oficio", "el armado de los partidos");
    if (accion == "correr" || accion == "horarios") return traducir("oficio", "el cambio de horarios");
    const json* p = porId(d["partidos"], id);
    if (p == nullptr) return {};
    const Calculo c(d);
    const auto de = [&](const std::string& lado) {
        return c.escrito((*p)[lado == "visitante" ? "visitante" : "local"]);
    };
    const std::string lado = texto(a, "lado"), los = de("local") + " - " + de("visitante");
    if (accion == "tanto")
        return llenar(deporteDe(d).vale.size() > 1 || deporteDe(d).sets
                          ? traducir("oficio", "los puntos de %1")
                          : traducir("oficio", "el gol de %1"),
                      {de(lado)});
    if (accion == "quitar_tanto")
        return llenar(traducir("oficio", "haberle quitado un gol a %1"), {de(lado)});
    if (accion == "tarjeta") return llenar(traducir("oficio", "la tarjeta a %1"), {de(lado)});
    if (accion == "penal") return llenar(traducir("oficio", "el penal de %1"), {de(lado)});
    if (accion == "quien") return traducir("oficio", "quién lo hizo");
    if (accion == "tiempo") return traducir("oficio", "el cambio de tiempo");
    if (accion == "reloj") return traducir("oficio", "el cambio del reloj");
    if (accion == "jugar" || accion == "siguiente")
        return llenar(traducir("oficio", "el comienzo de %1"), {los});
    if (accion == "terminar") return llenar(traducir("oficio", "el final de %1"), {los});
    if (accion == "resultado" || accion == "borrar_resultado")
        return llenar(traducir("oficio", "el resultado de %1"), {los});
    if (accion == "suspender") return llenar(traducir("oficio", "la suspensión de %1"), {los});
    if (accion == "partido") return llenar(traducir("oficio", "el cambio en %1"), {los});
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

/// En minúsculas, también las vocales con tilde, la ñ y la ü: para comparar lo que se escribió a mano.
std::string minusculas(std::string s) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c >= 'A' && c <= 'Z') {
            s[i] = static_cast<char>(c + 32);
        } else if (c == 0xC3 && i + 1 < s.size()) { // À…Þ → à…þ, menos ×
            const auto x = static_cast<unsigned char>(s[i + 1]);
            if (x >= 0x80 && x <= 0x9E && x != 0x97) s[i + 1] = static_cast<char>(x + 0x20);
            ++i;
        }
    }
    return s;
}

/// A quién de la lista del equipo se refiere lo anotado: «9», «9 Martina», «Martina» y «martina» son la misma
/// si en la lista está «9 Martina». Devuelve su número (o su nombre, si no tiene), o lo anotado si no está en
/// la lista o podría ser más de uno.
std::string claveDe(const json& d, const std::string& equipo, const std::string& quien) {
    const std::string q = recortar(quien);
    const json* e = porId(d["equipos"], equipo);
    if (q.empty() || e == nullptr || !e->contains("jugadores") || !(*e)["jugadores"].is_array()) return q;
    const json& lista = (*e)["jugadores"];
    std::size_t n = 0;
    while (n < q.size() && q[n] >= '0' && q[n] <= '9')
        ++n;
    const std::string numero = q.substr(0, n), nombre = minusculas(recortar(q.substr(n)));
    const auto suya = [](const json& j) { return texto(j, "numero").empty() ? texto(j, "nombre") : texto(j, "numero"); };
    if (!numero.empty()) {
        for (const auto& j : lista)
            if (texto(j, "numero") == numero) return numero;
        return q;
    }
    // Por el nombre entero; si no, por el primer nombre, si nadie más se llama así.
    for (const bool entero : {true, false}) {
        const json* uno = nullptr;
        int cuantos = 0;
        for (const auto& j : lista) {
            const std::string todo = minusculas(texto(j, "nombre"));
            if (todo == nombre || (!entero && todo.substr(0, todo.find(' ')) == nombre)) uno = &j, ++cuantos;
        }
        if (cuantos == 1) return suya(*uno);
        if (cuantos > 1) return q;
    }
    return q;
}

/// Quién es, para el operador: «9 Martina», si está en la lista; si no, lo que se anotó.
std::string quienEs(const json& d, const std::string& equipo, const std::string& quien) {
    const std::string k = claveDe(d, equipo, quien);
    if (const json* e = porId(d["equipos"], equipo); e != nullptr && e->contains("jugadores") && !k.empty())
        for (const auto& j : (*e)["jugadores"])
            if (texto(j, "numero") == k || (texto(j, "numero").empty() && texto(j, "nombre") == k))
                return recortar(texto(j, "numero") + " " + texto(j, "nombre"));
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

/// Los ratos jugados de un partido: {desdeMs, hastaMs, vivoDesdeMs, vivoSeg, videoSeg}. Uno de antes de que
/// se guardaran los tramos es uno solo, con lo del partido.
json tramosDe(const json& p) {
    if (p.contains("tramos") && p["tramos"].is_array() && !p["tramos"].empty()) return p["tramos"];
    if (p.value("empezoMs", std::int64_t{0}) == 0) return json::array();
    return json::array({{{"desdeMs", p["empezoMs"]},
                         {"hastaMs", p.value("terminoMs", std::int64_t{0})},
                         {"vivoDesdeMs", p.value("vivoDesdeMs", std::int64_t{0})},
                         {"vivoSeg", p.value("vivoSeg", json(nullptr))},
                         {"videoSeg", p.value("videoSeg", json(nullptr))}}});
}

/// El vivo más reciente en el que se jugó algo: es el que muestra la página.
std::int64_t elUltimoVivo(const json& d) {
    std::int64_t vivo = 0;
    for (const auto& p : d["partidos"]) {
        vivo = std::max(vivo, p.value("vivoDesdeMs", std::int64_t{0}));
        for (const auto& t : tramosDe(p))
            vivo = std::max(vivo, t.value("vivoDesdeMs", std::int64_t{0}));
        for (const auto& t : p["tantos"])
            vivo = std::max(vivo, t.value("vivoDesdeMs", std::int64_t{0}));
    }
    return vivo;
}

/// «Norte - Sur», o «Norte - Sur (continuación)» para lo que se jugó después de una suspensión.
std::string tituloDelTramo(const Calculo& c, const json& p, std::size_t i) {
    const std::string t = c.escrito(p["local"]) + " - " + c.escrito(p["visitante"]);
    return i == 0 ? t : llenar(traducirEvento("oficio", "%1 (continuación)"), {t});
}

/// Los minutos de cada partido en el video del último vivo, como los lee YouTube en la descripción.
std::string capitulos(const json& d, const Calculo& c) {
    const std::int64_t vivo = elUltimoVivo(d);
    if (vivo == 0) return {};
    std::vector<std::pair<std::int64_t, std::string>> v;
    for (const auto& p : d["partidos"]) {
        const json tramos = tramosDe(p);
        for (std::size_t i = 0; i < tramos.size(); ++i)
            if (tramos[i].value("vivoDesdeMs", std::int64_t{0}) == vivo)
                v.emplace_back(tramos[i].value("desdeMs", std::int64_t{0}), tituloDelTramo(c, p, i));
    }
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::string out;
    for (const auto& [ms, titulo] : v) {
        const std::int64_t seg = (ms - vivo) / 1000;
        // YouTube pide que el primero sea 0:00 y que cada uno dure al menos diez segundos.
        if (out.empty() && seg >= 10) out = "0:00 " + traducirEvento("oficio", "Comienzo");
        out += (out.empty() ? "" : "\n") + (out.empty() ? "0:00" : mmss(seg)) + " " + titulo;
    }
    return out;
}

/// Lo que lleva el dibujo del árbol (assets/plugins/arbol-resultados/arbol.qml), en la escena y en la
/// ventana. null sin llave.
json dibujoDeLaLlave(const json& v) {
    if (v["rondas"].empty()) return nullptr;
    const json& pr = v["privado"];
    const auto delEquipo = [&v](const json& id, const char* clave) {
        const json* e = id.is_string() ? porId(v["equipos"], id.get<std::string>()) : nullptr;
        return e != nullptr ? texto(*e, clave) : std::string();
    };
    const auto sigla = [&](const json& id) { return delEquipo(id, "sigla"); };
    const auto color = [&](const json& id) { return delEquipo(id, "color"); };
    const json& ar = v["arbol"];
    const auto escudo = [&](const json& id) {
        return logico(ar, "escudos") ? delEquipo(id, "escudo") : std::string();
    };
    const auto cruce = [&](const json& p, bool primera) {
        // Después de la primera ronda, el que falta queda en blanco: de dónde sale lo dice la línea.
        const auto quien = [&](const char* lado, const char* escrito) {
            return p[lado].is_null() && !primera ? json("") : p[escrito];
        };
        const json* ida = nullptr;
        for (const auto& r : v["rondas"])
            for (const auto& x : r["idas"])
                if (p["ida"].is_string() && x["id"] == p["ida"]) ida = &x;
        const bool empezo =
            texto(p, "estado") != "pendiente" || (ida != nullptr && texto(*ida, "estado") != "pendiente");
        const auto tantos = [&](const char* lado, const char* suyos) {
            return !empezo ? json("") : p["global"].is_object() ? p["global"][lado] : p[suyos];
        };
        // La hora del que falta jugar: primero la ida.
        const json& falta = ida != nullptr && texto(*ida, "estado") == "pendiente" ? *ida : p;
        const auto esta = [&](const json& id) {
            return std::find(ar["resaltados"].begin(), ar["resaltados"].end(), id) != ar["resaltados"].end();
        };
        // Un partido que no se jugó se nota: «Se retiró» va en el lugar de los tantos del que perdió.
        const std::string noJugo = !p["retiro"].is_null()          ? traducirEvento("oficio", "Se retiró")
                                   : texto(p, "estado") == "final" ? texto(p, "motivo")
                                                                   : "";
        return json{{"l", quien("local", "localTexto")},
                    {"v", quien("visitante", "visitanteTexto")},
                    {"sl", sigla(p["local"])},
                    {"sv", sigla(p["visitante"])},
                    {"tl", tantos("local", "tantosLocal")},
                    {"tv", tantos("visitante", "tantosVisitante")},
                    {"cl", color(p["local"])},
                    {"cv", color(p["visitante"])},
                    {"el", escudo(p["local"])},
                    {"ev", escudo(p["visitante"])},
                    {"pl", p["penales"].is_object() ? p["penales"]["local"] : json(nullptr)},
                    {"pv", p["penales"].is_object() ? p["penales"]["visitante"] : json(nullptr)},
                    {"h", logico(ar, "horarios") ? falta["hora"] : json("")},
                    {"g", p["ganador"]},
                    {"libre", p["libre"]},
                    {"m", noJugo},
                    {"r", esta(p["id"])},
                    {"juega", texto(p, "estado") == "en_juego" ||
                                  (ida != nullptr && texto(*ida, "estado") == "en_juego")}};
    };
    json r = json::array();
    for (auto i = static_cast<std::size_t>(entero(ar, "desde")); i < v["rondas"].size(); ++i) {
        json ps = json::array();
        for (const auto& p : v["rondas"][i]["partidos"])
            ps.push_back(cruce(p, i == 0));
        r.push_back({{"n", v["rondas"][i]["nombre"]}, {"p", ps}});
    }
    json valores = {
        {"titulo", v["nombre"]},
        {"llave", r.dump()},
        {"campeon", delEquipo(v["campeon"], "nombre")},
        {"escudoCampeon", escudo(v["campeon"])},
        {"tercero",
         logico(ar, "tercero") && v["tercero"].is_object() ? cruce(v["tercero"], false).dump() : ""},
        {"textoCampeon", traducirEvento("oficio", "Campeón")},
        {"textoTercero", traducirEvento("oficio", "Tercer puesto")},
        // En la imagen, con los nombres enteros, «la que entre mejor» es siempre de corrido.
        {"forma", texto(pr["arbol"], "forma") == "auto" && texto(pr["arbol"], "nombres") != "siglas"
                      ? json("derecha")
                      : ar["forma"]},
        {"siglas", texto(pr["arbol"], "nombres") == "siglas" ? "si" : ""},
        {"carpeta", pr["carpetaWeb"]}};
    for (const auto& [k, x] : pr["coloresDelArbol"].items())
        valores[k] = x;
    return valores;
}

/// Los partidos grabados de la última jornada, para sacar un video de cada uno: {titulo, desde_ms, hasta_ms},
/// lo que espera el plugin «videos-por-parte». Con un minuto antes, por la entrada de los equipos, y medio
/// después, por los que festejan. Un partido que se suspendió y se siguió otro día son dos partes: la de cada día.
json partesDeLaGrabacion(const json& d, const Calculo& c) {
    constexpr std::int64_t kJornada = 18LL * 3600 * 1000;
    struct Parte {
        std::int64_t desde, hasta;
        std::string titulo;
    };
    std::vector<Parte> grabadas;
    std::int64_t ultimo = 0;
    for (const auto& p : d["partidos"]) {
        const json tramos = tramosDe(p);
        for (std::size_t i = 0; i < tramos.size(); ++i) {
            const json& t = tramos[i];
            const std::int64_t desde = t.value("desdeMs", std::int64_t{0}), hasta = t.value("hastaMs", std::int64_t{0});
            if (!t.contains("videoSeg") || !t["videoSeg"].is_number() || hasta <= desde) continue;
            grabadas.push_back({desde, hasta, tituloDelTramo(c, p, i)});
            ultimo = std::max(ultimo, desde);
        }
    }
    std::erase_if(grabadas, [&](const Parte& x) { return x.desde < ultimo - kJornada; });
    std::ranges::sort(grabadas, {}, &Parte::desde);
    json out = json::array();
    for (const Parte& x : grabadas)
        out.push_back({{"titulo", x.titulo}, {"desde_ms", x.desde - 60000}, {"hasta_ms", x.hasta + 30000}});
    return out;
}

/// Los que ya se jugaron ese día y no tienen video: se cargó solo el resultado, o no se estaba grabando.
json sinVideo(const json& d, const Calculo& c, const std::string& dia) {
    json out = json::array();
    for (const auto& p : d["partidos"])
        if (!Calculo::libre(p) && texto(p, "estado") == "final" && texto(p, "dia") == dia &&
            (!p.contains("videoSeg") || !p["videoSeg"].is_number() ||
             p.value("terminoMs", std::int64_t{0}) <= p.value("empezoMs", std::int64_t{0})))
            out.push_back(c.escrito(p["local"]) + " - " + c.escrito(p["visitante"]));
    return out;
}

json vista(const json& d, const Momento& m) {
    const Calculo c(d);
    const Deporte& dep = deporteDe(d);
    std::map<std::string, json> sigue;
    for (const auto& p : d["partidos"])
        for (const char* lado : {"local", "visitante"})
            if (p[lado].contains("gana") && texto(p, "fase") != "ida") // la que lo define es la vuelta
                sigue[texto(p[lado], "gana")] = {{"partido", p["id"]}, {"lado", lado}};
    const auto oNulo = [](const std::string& s) { return s.empty() ? json(nullptr) : json(s); };
    json tarjetas = json::object(), anotados = json::object();
    // El video que muestra la página es el del último vivo: los minutos de una fecha anterior, o de un vivo
    // que se cortó, no son de ese.
    const std::int64_t ultimoVivo = elUltimoVivo(d);
    const auto delUltimoVivo = [&](const json& p) {
        return p.value("vivoDesdeMs", std::int64_t{0}) == ultimoVivo;
    };
    /// Dónde empieza el partido en el último vivo: su primer tramo en ese vivo.
    const auto tramoDelUltimo = [&](const json& p) -> json {
        if (p.contains("tramos") && p["tramos"].is_array())
            for (const auto& t : p["tramos"])
                if (t.value("vivoDesdeMs", std::int64_t{0}) == ultimoVivo && ultimoVivo > 0) return t;
        return delUltimoVivo(p) ? p : json::object();
    };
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
            // Cada gol sabe en qué vivo se cargó; uno de antes de eso, por el del partido.
            const bool deEsteVivo = t.contains("vivoDesdeMs") ? t.value("vivoDesdeMs", std::int64_t{0}) == ultimoVivo && ultimoVivo > 0
                                                        : delUltimoVivo(p);
            for (const char* k : {"vivoSeg", "videoSeg"})
                t[k] = deEsteVivo ? t.value(k, json(nullptr)) : json(nullptr);
            t.erase("vivoDesdeMs");
            t.erase("grabaDesdeMs");
            tantos.push_back(t);
        }
        const std::string retiro = c.seRetiro(p);
        const bool juega = texto(p, "estado") == "en_juego";
        return json{{"id", id},
                    {"n", p["n"]},
                    {"local", oNulo(c.equipo(p["local"]))},
                    {"visitante", oNulo(c.equipo(p["visitante"]))},
                    {"localTexto", c.escrito(p["local"])},
                    {"visitanteTexto", c.escrito(p["visitante"])},
                    {"estado", c.estado(p)},
                    {"tantosLocal", c.tantos(p, "local")},
                    {"tantosVisitante", c.tantos(p, "visitante")},
                    {"minuto", juega && texto(p, "tiempo") != "ET" && texto(p, "tiempo") != "PEN"
                                   ? minutoDe(d, p, m.ahoraMs)
                                   : ""},
                    {"sets", p.value("sets", json::array())},
                    {"puntos", juega && dep.sets ? json{{"local", entero(p, "puntosLocal")},
                                                        {"visitante", entero(p, "puntosVisitante")}}
                                                 : json(nullptr)},
                    {"penales", p["penales"]},
                    {"ganador", oNulo(c.ganador(p))},
                    {"ida", oNulo(texto(p, "ida"))},
                    {"global", c.ida(p) == nullptr
                                   ? json(nullptr)
                                   : json{{"local", c.global(p).first}, {"visitante", c.global(p).second}}},
                    {"libre", Calculo::libre(p)},
                    {"dia", p["dia"]},
                    {"hora", p["hora"]},
                    {"lugar", p["lugar"]},
                    {"tiempo", p["tiempo"]},
                    {"tantos", tantos},
                    {"motivo", retiro.empty() ? texto(p, "motivo")
                                              : llenar(traducirEvento("oficio", "Se retiró %1"),
                                                       {c.escrito(p[retiro])})},
                    {"retiro", oNulo(retiro)},
                    {"video", texto(p, "video")},
                    {"vivoSeg", tramoDelUltimo(p).value("vivoSeg", json(nullptr))},
                    {"videoSeg", tramoDelUltimo(p).value("videoSeg", json(nullptr))},
                    // Suspendido con algo jugado: el resultado parcial vale y se muestra.
                    {"empezado", empezado(p)},
                    {"sigue", sigue.count(id) ? sigue[id] : json(nullptr)}};
    };
    json rondas = json::array(), grupos = json::array(), tercero = nullptr, equipos = json::array();
    for (const auto& e : d["equipos"])
        equipos.push_back({{"id", e["id"]},
                           {"nombre", e["nombre"]},
                           {"sigla", e["sigla"]},
                           {"color", e["color"]},
                           {"escudo", texto(e, "escudo")},
                           {"retirado", logico(e, "retirado")}});
    int jugadosN = 0, totalN = 0;
    std::vector<json> todos;
    for (const auto& p : d["partidos"]) {
        const json x = partido(p);
        if (!Calculo::libre(p)) {
            ++totalN;
            if (c.estado(p) == "final") ++jugadosN;
            todos.push_back(x);
        }
        const std::string fase = texto(p, "fase");
        if (fase == "tercero") tercero = x;
        if (fase != "llave" && fase != "ida") continue;
        const auto r = static_cast<std::size_t>(entero(p, "ronda"));
        while (rondas.size() <= r)
            rondas.push_back({{"id", "r" + std::to_string(rondas.size() + 1)},
                              {"nombre", ""},
                              {"partidos", json::array()},
                              {"idas", json::array()}});
        rondas[r][fase == "ida" ? "idas" : "partidos"].push_back(x);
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
               !logico(grupos[0]["tabla"][0], "sortear") && !logico(grupos[0]["tabla"][0], "retirado")) {
        campeon = texto(grupos[0]["tabla"][0], "equipo");
    }
    // Goleadores, tarjetas por jugador y vallas: se cuentan de lo cargado, nunca se escriben.
    json goleadores = json::array(), sanciones = json::array(), vallas = json::array();
    const auto delJugador = [&](json& lista, const std::string& equipo, const std::string& anotado) -> json& {
        const std::string quien = claveDe(d, equipo, anotado); // «9», «Martina» y «9 Martina»: la misma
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

    // La llave como se eligió verla. A la página le va resuelta; `colores` es null si sigue su tema.
    const json& ar = d["arbol"];
    json arbol = {{"tema", texto(ar, "tema")},
                  {"colores", texto(ar, "tema").empty() ? json(nullptr) : coloresDelArbol(ar, m.tema)},
                  {"desde", rondas.empty()
                                ? 0
                                : std::clamp(entero(ar, "desde"), 0, static_cast<int>(rondas.size()) - 1)},
                  {"tercero", logico(ar, "tercero", true)},
                  {"escudos", logico(ar, "escudos", true)},
                  {"horarios", logico(ar, "horarios", true)},
                  {"resaltados", json::array()}};
    const auto primera = static_cast<std::size_t>(entero(arbol, "desde"));
    arbol["forma"] = texto(ar, "forma") != "auto"                                ? texto(ar, "forma")
                     : !rondas.empty() && rondas[primera]["partidos"].size() > 4 ? "centro"
                                                                                 : "derecha";
    if (const std::string r = texto(ar, "resaltar"); !r.empty())
        for (const auto& p : d["partidos"])
            if (texto(p, "id") == r || texto(p, "ida") == r ||
                (texto(p, "fase") == "llave" && (c.equipo(p["local"]) == r || c.equipo(p["visitante"]) == r)))
                arbol["resaltados"].push_back(p["id"]);

    const std::string enJuego = texto(d, "enJuego");
    const json* pj = porId(d["partidos"], enJuego);
    json reloj = nullptr;
    if (pj != nullptr)
        reloj = {{"corre", (*pj)["reloj"]["corre"]},
                 {"desdeMs", (*pj)["reloj"]["desdeMs"]},
                 {"acumuladoMs", (*pj)["reloj"]["acumuladoMs"]},
                 {"jugadoMs", jugadoMs(*pj, m.ahoraMs)}};
    // Cada uno de los que se juegan, por si hay más de una cancha: su reloj, sus tiempos y su tanda.
    json enVivo = json::object();
    for (const auto& p : d["partidos"]) {
        if (texto(p, "estado") != "en_juego") continue;
        const Tanda t = tandaDe(p, tirosDe(d));
        const int van = entero(p, "extra");
        enVivo[texto(p, "id")] = {
            {"reloj",
             {{"corre", p["reloj"]["corre"]},
              {"desdeMs", p["reloj"]["desdeMs"]},
              {"acumuladoMs", p["reloj"]["acumuladoMs"]}}},
            {"tiempos", tiemposDe(dep, p)},
            // Empatado y alguien tiene que pasar: lo que se puede elegir.
            {"define", hayQueDefinir(c, p)},
            {"extra",
             dep.sets || (van >= 2 && std::string(dep.id) != "basquet") || texto(p, "tiempo") == "PEN"
                 ? ""
                 : std::to_string(van + 1) + "E"},
            {"penales", desempateDe(dep) == "penales"}, // en básquet se define con otro suplementario
            {"tanda", p.value("tanda", json::array())},
            {"definida", t.definida},
            // Con el set que va ganando, ¿alguien ya llega? Entonces no hay otro set.
            {"ultimoSet",
             dep.sets && std::max(entero(p, "tantosLocal") +
                                      (entero(p, "puntosLocal") > entero(p, "puntosVisitante") ? 1 : 0),
                                  entero(p, "tantosVisitante") +
                                      (entero(p, "puntosVisitante") > entero(p, "puntosLocal") ? 1 : 0)) >=
                             setsParaGanar(dep)}};
    }
    json v = {
        {"nombre", d["nombre"]},
        {"formato", d["formato"]},
        {"equipos", equipos},
        {"rondas", rondas},
        {"tercero", tercero},
        {"grupos", grupos},
        {"enJuego", pj != nullptr && texto(*pj, "estado") == "en_juego" ? json(enJuego) : json(nullptr)},
        {"campeon", oNulo(campeon)},
        {"goleadores", losQueSeVen},
        {"arbol", arbol},
        {"privado",
         {{"deporte", dep.id},
          {"minutos", d["minutos"]},
          {"tiempos", pj != nullptr ? tiemposDe(dep, *pj) : dep.tiempos},
          {"porSets", dep.sets},
          {"enVivo", enVivo},
          {"armado", d.value("armado", json::object())},
          {"calendario", d.value("calendario", json::object())},
          {"tocados", hayResultados(d) ? 0 : horariosTocados(d)},
          {"vale", dep.vale},
          {"tiros", tirosDe(d)},
          {"colores", coloresDe(dep)},
          {"desempate", desempateDe(dep)},
          {"jugados", jugadosN},
          {"total", totalN},
          {"proximo", proximoDe(d, c, m.dia)},
          {"ultimo", pj != nullptr ? enJuego : ""},
          {"reloj", reloj},
          {"tarjetas", tarjetas},
          {"tantos", anotados},
          {"jugadores", planteles},
          {"goleadores", goleadores},
          {"sanciones", sanciones},
          {"vallas", vallas},
          {"mostrarNombres", logico(d, "mostrarNombres")},
          {"acompana", logico(d, "acompana", true)},
          {"carteles", logico(d, "carteles", true)},
          {"vivoPorPartido", logico(d, "vivoPorPartido")},
          {"puntos", d.value("puntos", json(nullptr))},
          {"desempate", d.value("desempate", "diferencia")},
          {"vueltas", d.value("vueltas", 1)},
          {"clasifican", d.value("clasifican", 2)},
          {"idaYVuelta", logico(d, "idaYVuelta")},
          {"arbol", ar},
          {"coloresDelArbol", coloresDelArbol(ar, m.tema)},
          {"carpetaWeb", m.carpetaWeb},
          {"capitulos", capitulos(d, c)},
          {"partes", partesDeLaGrabacion(d, c)},
          {"sinVideo", sinVideo(d, c, m.dia)},
          {"grupoEnPantalla", d["grupoEnPantalla"]},
          {"dia", m.dia}}}};
    v["privado"]["dibujo"] = dibujoDeLaLlave(v);
    return v;
}

/// El tiempo, como se escribe en el marcador en el idioma del evento.
std::string tiempoEscrito(const std::string& t) {
    static const char* const kTiempos[] = {
        QT_TRANSLATE_NOOP("oficio", "1T"),  QT_TRANSLATE_NOOP("oficio", "2T"),
        QT_TRANSLATE_NOOP("oficio", "ET"),  QT_TRANSLATE_NOOP("oficio", "1C"),
        QT_TRANSLATE_NOOP("oficio", "2C"),  QT_TRANSLATE_NOOP("oficio", "3C"),
        QT_TRANSLATE_NOOP("oficio", "4C"),  QT_TRANSLATE_NOOP("oficio", "1S"),
        QT_TRANSLATE_NOOP("oficio", "2S"),  QT_TRANSLATE_NOOP("oficio", "3S"),
        QT_TRANSLATE_NOOP("oficio", "4S"),  QT_TRANSLATE_NOOP("oficio", "5S"),
        QT_TRANSLATE_NOOP("oficio", "1E"),  QT_TRANSLATE_NOOP("oficio", "2E"),
        QT_TRANSLATE_NOOP("oficio", "3E"),  QT_TRANSLATE_NOOP("oficio", "4E"),
        QT_TRANSLATE_NOOP("oficio", "PEN"), QT_TRANSLATE_NOOP("oficio", "Final")};
    for (const char* k : kTiempos)
        if (t == k) return traducirEvento("oficio", k);
    return t;
}

json rotulos(const json& v) {
    json out = json::array();
    if (v["equipos"].empty()) return out;
    const json& pr = v["privado"];
    const auto sigla = [&](const json& id) {
        const json* e = id.is_string() ? porId(v["equipos"], id.get<std::string>()) : nullptr;
        return e != nullptr ? texto(*e, "sigla") : std::string();
    };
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
        for (const char* k : {"idas", "partidos"})
            for (const auto& p : r[k])
                sumar(p, r["nombre"]);
    if (v["tercero"].is_object()) sumar(v["tercero"], traducirEvento("oficio", "Tercer puesto"));

    // El marcador, con el partido en juego (o el que recién terminó, hasta elegir otro).
    // Los gráficos del partido siguen los colores de la llave: el marcador lleva la franja del tema, y las
    // placas de pantalla entera, su fondo.
    const json& col = pr["coloresDelArbol"];
    const bool propio = texto(pr["arbol"], "tema") == "propio";
    const json delMarcador = {{"panel", col[propio ? "fondo" : "principal"]},
                              {"texto", col[propio ? "tinta" : "sobrePrincipal"]},
                              {"acento2", col["acento"]},
                              {"sobreAcento2", col["sobreAcento"]}};
    const json deLaPlaca = {{"panel", col["fondo"]},
                            {"texto", col["tinta"]},
                            {"texto2", col["tenue"]},
                            {"acento", col["principal"]},
                            {"acento2", col["fuerte"]}};
    const auto conColores = [](json valores, const json& colores) {
        valores.update(colores);
        return valores;
    };
    for (const auto& p : todos) {
        if (texto(p, "id") != texto(pr, "ultimo")) continue;
        std::string t = tiempoEscrito(texto(p, "tiempo"));
        if (!texto(p, "minuto").empty()) t += " " + texto(p, "minuto") + "'";
        if (texto(p, "estado") == "en_juego" && p["penales"].is_object())
            t += " " + texto(p["penales"], "local") + " - " + texto(p["penales"], "visitante");
        if (p["puntos"].is_object())
            t += " · " + texto(p["puntos"], "local") + " - " + texto(p["puntos"], "visitante");
        out.push_back({{"grafico", "marcador"},
                       {"valores", conColores({{"local", sigla(p["local"])},
                                               {"visitante", sigla(p["visitante"])},
                                               {"golesLocal", p["tantosLocal"]},
                                               {"golesVisitante", p["tantosVisitante"]},
                                               {"colorLocal", color(p["local"])},
                                               {"colorVisitante", color(p["visitante"])},
                                               {"tiempo", t}},
                                              delMarcador)}});
        // El resultado en grande: en el entretiempo y al terminar, con lo que sigue.
        const auto autores = [&](const char* lado) {
            std::string out;
            for (const auto& x : p["tantos"]) {
                const std::string quien = texto(x, "quien"), minuto = texto(x, "minuto");
                if (texto(x, "lado") != lado || quien.empty()) continue;
                std::string uno = quien + (minuto.empty() ? "" : " (" + minuto + "')");
                if (texto(x, "tipo") == "en_contra")
                    uno = llenar(traducirEvento("oficio", "%1 (en contra)"), {uno});
                out += (out.empty() ? "" : "\n") + uno;
            }
            return out;
        };
        // Cómo va la serie, en la vuelta, y los penales.
        const auto deLaSerie = [](const json& x) {
            std::string s;
            if (x["global"].is_object())
                s = llenar(traducirEvento("oficio", "Global: %1 - %2"),
                           {texto(x["global"], "local"), texto(x["global"], "visitante")});
            if (x["penales"].is_object())
                s += (s.empty() ? "" : " · ") +
                     llenar(traducirEvento("oficio", "%1 - %2 en penales"),
                            {texto(x["penales"], "local"), texto(x["penales"], "visitante")});
            return s;
        };
        std::string abajo = texto(p, "donde");
        for (const auto& x : todos)
            if (texto(p, "estado") == "final" && texto(x, "id") == texto(pr, "proximo"))
                abajo = llenar(traducirEvento("oficio", "Sigue: %1 - %2"),
                               {texto(x, "localTexto"), texto(x, "visitanteTexto")}) +
                        (texto(x, "hora").empty() ? "" : " · " + texto(x, "hora"));
        out.push_back({{"grafico", "resultado"},
                       {"valores", conColores({{"titulo", texto(p, "estado") == "final"
                                                              ? traducirEvento("oficio", "Final del partido")
                                                          : texto(p, "tiempo") == "ET"
                                                              ? traducirEvento("oficio", "Entretiempo")
                                                              : traducirEvento("oficio", "Así van")},
                                               {"local", p["localTexto"]},
                                               {"visitante", p["visitanteTexto"]},
                                               {"colorLocal", color(p["local"])},
                                               {"colorVisitante", color(p["visitante"])},
                                               {"golesLocal", p["tantosLocal"]},
                                               {"golesVisitante", p["tantosVisitante"]},
                                               {"penales", deLaSerie(p)},
                                               {"autoresLocal", autores("local")},
                                               {"autoresVisitante", autores("visitante")},
                                               {"bajada", abajo}},
                                              deLaPlaca)}});
    }
    // Sin ningún partido empezado: en lugar del «‹LOC› 0 - 0 ‹VIS›» de la plantilla, los que siguen.
    if (out.empty()) {
        const auto p = std::find_if(todos.begin(), todos.end(),
                                    [&](const json& x) { return texto(x, "id") == texto(pr, "proximo"); });
        const bool hay = p != todos.end();
        out.push_back({{"grafico", "marcador"},
                       {"valores", json::object()},
                       {"deEjemplo", {{"local", hay ? sigla((*p)["local"]) : ""},
                                      {"visitante", hay ? sigla((*p)["visitante"]) : ""},
                                      {"golesLocal", 0},
                                      {"golesVisitante", 0},
                                      {"tiempo", ""}}}});
    }
    if (v["grupos"].empty()) {
        // Una llave sola no tiene tabla: los equipos de ejemplo no quedan a la vista.
        out.push_back({{"grafico", "posiciones"}, {"valores", json::object()}, {"deEjemplo", {{"renglones", ""}, {"bajada", ""}}}});
    } else {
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
                       {"valores", conColores({{"titulo", (*g)["nombre"]},
                                               {"renglones", r},
                                               {"bajada", traducirEvento("oficio", "Puntos")}},
                                              deLaPlaca)}});
    }
    // El fixture: los del día que se está jugando (o el próximo con fecha), con el resultado o la hora.
    std::stable_sort(todos.begin(), todos.end(), [](const json& a, const json& b) {
        return std::make_tuple(texto(a, "dia"), texto(a, "hora"), entero(a, "n")) <
               std::make_tuple(texto(b, "dia"), texto(b, "hora"), entero(b, "n"));
    });
    // El día que se está jugando: el del partido en juego; si no, hoy, si hay algo para hoy; si no, el
    // próximo con algo sin jugar. Un suspendido de una fecha que ya pasó no se lleva la placa.
    const std::string hoy = texto(pr, "dia");
    std::string dia;
    for (const auto& p : todos)
        if (dia.empty() && texto(p, "estado") == "en_juego") dia = texto(p, "dia");
    for (const auto& p : todos)
        if (dia.empty() && !hoy.empty() && texto(p, "dia") == hoy) dia = hoy;
    for (const auto& p : todos)
        if (dia.empty() && texto(p, "estado") != "final" && (hoy.empty() || texto(p, "dia") >= hoy))
            dia = texto(p, "dia");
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
                         : !texto(p, "motivo").empty() ? texto(p, "motivo")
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
    out.push_back({{"grafico", "fixture"},
                   {"valores", conColores({{"renglones", f}, {"bajada", v["nombre"]}}, deLaPlaca)}});
    if (!v["goleadores"].empty()) {
        std::string r;
        int n = 0;
        for (const auto& g : v["goleadores"]) {
            if (++n > 8) break;
            r += (r.empty() ? "" : "\n") + texto(g, "quien") + " (" + sigla(g["equipo"]) + ") | " +
                 texto(g, "goles");
        }
        out.push_back({{"grafico", "goleadores"}, {"valores", conColores({{"renglones", r}}, deLaPlaca)}});
    }
    if (pr["dibujo"].is_object()) {
        out.push_back({{"grafico", "llave"}, {"valores", pr["dibujo"]}});
        // El mismo dibujo, en un proyecto que lo tomó del plugin (assets/plugins/arbol-resultados).
        out.push_back({{"grafico", "plugin-arbol-resultados-arbol"}, {"valores", pr["dibujo"]}});
    }
    return out;
}

json acciones() {
    return {
        {"armar",
         "equipos (lista de nombres o {nombre, sigla, color}), formato: eliminacion | liga | "
         "grupos, nombre, deporte: futbol | futsal | handbol | hockey | basquet | rugby | voley | "
         "otro, grupos, clasifican, vueltas (2: ida y vuelta), tercerPuesto, sortear, minutos (de cada "
         "tiempo), idaYVuelta: true (cada cruce de la llave, a dos partidos; la final a uno); sin equipos "
         "usa los que ya están; reemplazar: true si ya hay resultados (los borra)"},
        {"horarios",
         "dia (AAAA-MM-DD), desde (HH:MM), cadaMin, hasta (HH:MM: el último partido empieza antes de esa hora; "
         "sin decirla, las 22 o tres horas después del primero), lugares: [canchas], fechaPorDia: true para una "
         "fecha por día, cadaDias (7: todas las semanas). Reparte lo que falta jugar; privado.calendario.otroDia "
         "dice cuántos no entraron y pasaron a otro día"},
        {"correr", "minutos (negativo para adelantar), dia: corre la hora de lo que falta jugar hoy"},
        {"partido", "id, dia, hora, lugar, video (el enlace https del partido)"},
        {"suspender",
         "id (sin id, el que está en juego), motivo. Lo jugado queda y cuenta. Con un día o una hora nuevos en "
         "«partido» vuelve a la lista; al jugarlo con arranca: true, sigue el reloj desde donde quedó"},
        {"equipo", "id, nombre, sigla, color, escudo (una imagen de la carpeta Web del evento)"},
        {"arbol",
         "cómo se ve la llave en la imagen y en la página. tema: \"\" (sigue al de la ventana) | cancha | "
         "ladrillo | azul | estadio | noche | pizarra | propio (con fondo y acento, «#137a3e»); forma: auto "
         "| "
         "derecha | centro (las dos mitades se juntan en la final); desde: la primera ronda que se muestra "
         "(0 es la primera); nombres: auto (enteros; si son muchos equipos, la imagen va pasando por partes) "
         "| "
         "siglas; tercero, escudos, horarios: true | false; resaltar: el id de un partido o de un "
         "equipo (todo su camino), o \"\""},
        {"jugadores", "id del equipo, texto: uno por línea, «9 Martina». Es del operador"},
        {"sumar_equipos",
         "equipos (como en armar): los agrega y arma otra vez los partidos, igual que antes. "
         "Solo si no se jugó nada; reemplazar: true si hay horarios cambiados a mano"},
        {"quitar_equipo",
         "id: lo saca y arma otra vez. Solo si no se jugó nada; reemplazar, igual que arriba"},
        {"retirar", "id del equipo que se bajó con el torneo empezado: lo que no jugó queda para el rival. "
                    "vuelve: true para deshacerlo"},
        {"jugar",
         "id: ese partido pasa al marcador; arranca: true para que empiece ya; otraCancha: true para "
         "llevarlo aparte, sin sacar del marcador al que se está jugando"},
        {"siguiente", "el próximo partido pasa al marcador; arranca: true para que empiece ya"},
        {"tiempo",
         "tiempo: uno de privado.tiempos; el último termina el partido. Empatados y alguien tiene que "
         "pasar: «1E» y «2E» (tiempo extra) o «PEN»"},
        {"penal", "lado, gol: true | false: un tiro de la tanda. Al definirse, terminar"},
        {"quitar_penal", "saca el último tiro cargado"},
        {"tanto",
         "lado: local | visitante (a quién se le suma), quien (el número o el nombre, hasta 60 letras), minuto, "
         "vale (uno de privado.vale), tipo: penal | en_contra. Cada tanto queda con su id. pedido: un número propio; "
         "si llega dos veces, cuenta una"},
        {"quien", "tanto (el id del tanto) o cual (su lugar, desde 0), quien, minuto, tipo: de quién fue un tanto "
                  "ya cargado. Sin tanto ni cual, el último"},
        {"quitar_tanto", "lado. En vóley, con el set que se juega 0 a 0, vuelve al set anterior y le quita ahí"},
        {"tarjeta", "lado, quien, color (los del deporte, en privado.colores: fútbol amarilla | roja; hockey verde | "
                    "amarilla | roja; handbol amarilla | roja | azul; básquet no tiene), minuto. También con el "
                    "partido terminado"},
        {"quitar_tarjeta", "id del partido, tarjeta (el id de la tarjeta) o cual (su lugar, desde 0)"},
        {"cambiar_tarjeta", "id del partido, tarjeta o cual, y lo que cambia: lado, quien, color, minuto"},
        {"reloj", "corre: true | false, minuto, sumaSeg"},
        {"terminar",
         "id (sin id, el que está en juego), penalesLocal y penalesVisitante si empataron en la llave"},
        {"resultado", "id, tantosLocal, tantosVisitante, penalesLocal, penalesVisitante, motivo («No se "
                      "presentó»), tantos: [{lado, quien, minuto, vale, tipo}]"},
        {"borrar_resultado", "id"},
        {"desempatar", "id del equipo que ganó el sorteo entre los que quedaron iguales (en la tabla, «sortear»: "
                       "hasta cargarlo, ese puesto de la llave no tiene equipo)"},
        {"grupo_en_pantalla", "grupo: el que muestra el gráfico de posiciones"},
        {"ajustes",
         "nombre, minutos, mostrarNombres (apagado, el público ve «Nº 9»), acompana (la imagen cambia sola), "
         "vivoPorPartido, puntos: {gana, empata, pierde; en vóley también ganaAlFinal y pierdeAlFinal, lo de "
         "un 3-2: 2 y 1, o 3 y 0} o null para los del deporte, desempate: diferencia | entre (primero lo jugado "
         "entre ellos), tiros: 5 | 3 (penales de cada uno en la tanda). Si con eso un partido ya jugado lo "
         "habrían jugado otros, no se cambia"},
        {"vaciar", "reemplazar: true si ya hay resultados"}};
}

} // namespace

Oficio torneo() {
    Oficio o{"torneo", vacio, aplicar, vista, rotulos, acciones, ""};
    o.dice = dice;
    o.noVuelve = noVuelve;
    return o;
}

} // namespace ba::app::oficio
