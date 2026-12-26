// ============================================================================
// src/app/oficio/Acreditacion.cpp — la asamblea: quién está, a quién representa, cuánto suma,
// cada asunto con su mayoría, y el acta
//
// LO QUE CUENTA CADA UNO lo dice el estatuto («voto»): uno por persona (una cooperativa), uno por
// unidad, el coeficiente, o las dos cosas a la vez («doble»: se exige la mayoría en unidades y en
// coeficiente). Todo se cambia: el programa no sabe de leyes y no aconseja ninguna regla.
//
// QUIÉN CUENTA: el que está, y el que le dio poder a alguien que está. Si el apoderado se va, sus
// representados dejan de contar solos; si llega el dueño, el poder que había dado no vale más.
// Quien tiene varias unidades figura una vez por unidad con el mismo `titular`: llega una vez,
// vota con un solo código, y por persona vale uno.
//
// LA GENTE ES LA DEL PADRÓN DEL EVENTO (evento/Padron: la puerta, el QR, el rostro). No son dos
// listas: quien conecta los dos copia de la que cambió a la otra (acción «padron» y
// Padron::tomarMiembros), con los mismos ids.
//
// LO PÚBLICO va a la página del evento: números y asuntos, nunca un nombre.
//
// LO VOTADO NO SE TOCA. Un asunto votado queda cerrado: se anula con un motivo y se vota de nuevo. Una
// votación electrónica entra solo si trae la huella de la urna, y su registro se guarda tal cual vino.
// Con la asamblea empezada no cambian las reglas ni se quita a nadie, «deshacer» no pasa por encima de
// un voto, y lo que se corrige va al acta con su hora. Todo eso se puede solo en un ENSAYO, que se dice
// antes y se borra entero al terminar.
//
// EN UNA SECRETA no queda escrito cuánto coeficiente sumó cada opción: los coeficientes los conocen
// todos y la suma dice quién la votó. La urna manda solo lo que se decidió (`decision`).
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"
#include "votos/Votos.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string_view>
#include <unordered_map>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

/// Los pesos se suman en enteros (millonésimos): 33,3 + 33,3 + 33,4 tiene que dar 100.
using Peso = std::int64_t;
constexpr Peso kUno = 1000000;
constexpr std::size_t kMovimientos = 5000;

constexpr int kPocosVotos = 5; ///< con menos, en una secreta el reparto dice quién votó qué
using ba::votos::kMayorias;

bool esMayoria(const std::string& s) { return std::find(kMayorias.begin(), kMayorias.end(), s) != kMayorias.end(); }

json vacio() {
    return {{"miembros", json::array()},
            // voto "" = por coeficiente si la planilla lo trae, si no por persona. quorum "" = como el voto.
            {"estatuto", {{"voto", ""}, {"quorum", ""}, {"deudor", ""}, {"mayoria", "simple"}, {"base", ""}, {"sumas", ""}}},
            {"maxPoderes", 0},
            {"primera", {{"hora", ""}, {"porcentaje", 50}, {"masUno", true}, {"cantidad", 0}}},
            {"segunda", {{"hora", ""}, {"porcentaje", 0}, {"masUno", false}, {"cantidad", 0}}},
            {"enSegunda", false},
            {"mesa", json::object()},
            {"constituida", nullptr},
            {"cerrada", nullptr},
            {"movimientos", json::array()},
            {"votando", nullptr}, // la que está abierta en la urna: {asunto, votaron, presentes}
            {"ensayo", false},
            {"ensayoHastaMs", 0},
            {"correcciones", json::array()}, // lo que se cambió con la asamblea empezada: va al acta
            {"respaldo", nullptr},           // la carpeta de respaldo que se armó: {carpeta, constancia, hora, dia}
            {"registros", json::array()},    // cada votación como la cerró la urna, con su huella
            {"pedido", nullptr},             // lo que pidió el asistente y tiene que confirmar una persona
            {"avisoGraba", nullptr},         // se dijo en la sala que se graba: {ms, hora}
            {"asuntos", json::array()}};
}

/// «12,5» o «12.5%» → 12.5, sin depender del idioma del sistema. Negativo o ilegible: -1.
double decimal(const std::string& s) {
    double n = 0, escala = 0;
    bool hay = false;
    for (const char c : s) {
        if (c >= '0' && c <= '9') {
            hay = true;
            if (escala > 0)
                n += (c - '0') * escala, escala /= 10;
            else
                n = n * 10 + (c - '0');
        } else if ((c == ',' || c == '.') && escala == 0) {
            escala = 0.1;
        } else if (c != ' ' && c != '%') {
            return -1;
        }
    }
    return hay ? n : -1;
}
double decimal(const json& a, const char* clave) {
    const auto it = a.find(clave);
    if (it == a.end()) return 0;
    if (it->is_number()) return std::max(0.0, it->get<double>());
    return it->is_string() ? std::max(0.0, decimal(it->get<std::string>())) : 0;
}
std::int64_t largo(const json& a, const char* clave) {
    const auto it = a.find(clave);
    return it != a.end() && it->is_number() ? it->get<std::int64_t>() : 0;
}
double redondear(double x) { return std::round(x * 100) / 100; }
double aNumero(Peso p) { return static_cast<double>(p) / static_cast<double>(kUno); }

/// Para comparar: minúsculas y sin acentos (los de dos bytes del español y el portugués).
std::string aplanar(const std::string& s) {
    static const std::pair<std::string_view, char> kAcentos[] = {
        {"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ñ", 'n'}, {"ç", 'c'}, {"ã", 'a'}, {"õ", 'o'},
        {"Á", 'a'}, {"É", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ú", 'u'}, {"Ü", 'u'}, {"Ñ", 'n'}, {"Ç", 'c'}, {"Ã", 'a'}, {"Õ", 'o'}};
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto a = std::find_if(std::begin(kAcentos), std::end(kAcentos),
                                    [&](const auto& x) { return s.compare(i, x.first.size(), x.first) == 0; });
        if (a != std::end(kAcentos)) {
            out += a->second;
            i += a->first.size() - 1;
        } else if (s[i] == ' ' || s[i] == '\t') {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else if (s[i] >= 'A' && s[i] <= 'Z') {
            out += static_cast<char>(s[i] - 'A' + 'a');
        } else {
            out += s[i];
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

/// La hora «HH:mm» de un instante, con el huso que se deduce de la hora que es ahora.
std::string horaDe(std::int64_t ms, const Momento& m) {
    if (ms <= 0 || m.hora.size() < 5) return {};
    const auto piso = [](std::int64_t a, std::int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
    const std::int64_t ahora = (m.hora[0] - '0') * 600 + (m.hora[1] - '0') * 60 + (m.hora[3] - '0') * 10 + (m.hora[4] - '0');
    const std::int64_t t = ahora + piso(ms, 60000) - piso(m.ahoraMs, 60000);
    const std::int64_t min = ((t % 1440) + 1440) % 1440;
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", static_cast<int>(min / 60), static_cast<int>(min % 60));
    return b;
}

// --- La cuenta ------------------------------------------------------------------------------

bool presente(const json& x) { return logico(x, "presente"); }

/// Con qué se cuenta: una o dos medidas («doble»).
enum class Medida { Persona, Unidad, Coeficiente };

std::vector<Medida> medidas(const std::string& como) {
    if (como == "unidad") return {Medida::Unidad};
    if (como == "coeficiente") return {Medida::Coeficiente};
    if (como == "doble") return {Medida::Unidad, Medida::Coeficiente};
    return {Medida::Persona};
}

/// Todo lo que se calcula de la gente, una sola vez por vista.
struct Cuenta {
    const json& d;
    std::unordered_map<std::string, const json*> por;
    std::unordered_map<std::string, int> representa; ///< cuántas personas representa cada una
    std::string voto, quorum, deudor;

    explicit Cuenta(const json& doc) : d(doc) {
        bool coeficientes = false;
        for (const json& x : d["miembros"]) {
            por[texto(x, "id")] = &x;
            coeficientes = coeficientes || decimal(x, "coeficiente") > 0;
        }
        for (const json& x : d["miembros"])
            if (const std::string a = texto(x, "apoderado"); !a.empty() && texto(x, "titular").empty()) ++representa[a];
        const json& e = d["estatuto"];
        voto = texto(e, "voto");
        if (voto.empty()) voto = coeficientes ? "coeficiente" : "persona";
        quorum = texto(e, "quorum");
        if (quorum.empty()) quorum = voto;
        deudor = texto(e, "deudor");
    }
    const json* de(const std::string& id) const {
        const auto it = id.empty() ? por.end() : por.find(id);
        return it == por.end() ? nullptr : it->second;
    }
    /// La persona: la propia fila, o la del titular si es otra unidad suya.
    const json& persona(const json& x) const {
        const json* t = de(texto(x, "titular"));
        return t != nullptr ? *t : x;
    }
    const json* apoderado(const json& x) const { return de(texto(persona(x), "apoderado")); }
    /// Quién vota por esta fila ahora: la persona, su apoderado, o nadie.
    const json* quienVota(const json& x) const {
        const json& p = persona(x);
        if (presente(p)) return &p;
        const json* a = apoderado(x);
        return a != nullptr && presente(*a) ? a : nullptr;
    }
    bool puedeVotar(const json& x) const { return !logico(x, "invitado") && !(logico(x, "debe") && (deudor == "cuenta" || deudor == "fuera")); }
    bool enLaBase(const json& x) const { return !logico(x, "invitado") && !(logico(x, "debe") && deudor == "fuera"); }
    Peso vale(const json& x, Medida m) const {
        if (m == Medida::Persona) return texto(x, "titular").empty() ? kUno : 0;
        if (m == Medida::Unidad) return kUno;
        return std::llround(decimal(x, "coeficiente") * static_cast<double>(kUno));
    }
    /// Lo que suma la gente que `pasa`.
    template <class F>
    Peso suma(Medida m, F pasa) const {
        Peso s = 0;
        for (const json& x : d["miembros"])
            if (pasa(x)) s += vale(x, m);
        return s;
    }
};

struct EstadoQuorum {
    int total = 0, presentes = 0, representados = 0;
    double porcentaje = 0, necesario = 0;
    bool hay = false;
};

EstadoQuorum quorumDe(const Cuenta& c, bool segunda) {
    EstadoQuorum q;
    for (const json& x : c.d["miembros"]) {
        if (!c.enLaBase(x) || (c.quorum == "persona" && !texto(x, "titular").empty())) continue;
        ++q.total;
        if (presente(c.persona(x)))
            ++q.presentes;
        else if (c.quienVota(x) != nullptr)
            ++q.representados;
    }
    const json& r = c.d[segunda ? "segunda" : "primera"];
    q.necesario = decimal(r, "porcentaje");
    // Un tercio y dos tercios son fracciones: 2 de 3 son dos tercios, aunque se escriba 66,67.
    Peso num = std::llround(q.necesario * 10000), den = 1000000;
    if (std::fabs(q.necesario - 200.0 / 3) < 0.01) num = 2, den = 3;
    if (std::fabs(q.necesario - 100.0 / 3) < 0.01) num = 1, den = 3;
    const bool pasar = logico(r, "masUno"); // «la mitad más uno»: tiene que pasar el porcentaje, no solo llegar
    q.hay = q.presentes + q.representados > 0 && q.presentes + q.representados >= entero(r, "cantidad");
    bool primero = true;
    for (const Medida m : medidas(c.quorum)) {
        const Peso todos = c.suma(m, [&](const json& x) { return c.enLaBase(x); });
        const Peso hay = c.suma(m, [&](const json& x) { return c.enLaBase(x) && c.quienVota(x) != nullptr; });
        const Peso pide = todos * num;
        q.hay = q.hay && (pasar ? hay * den > pide : hay * den >= pide);
        const double p = todos > 0 ? aNumero(hay) * 100 / aNumero(todos) : 0;
        q.porcentaje = primero ? p : std::min(q.porcentaje, p); // con dos medidas, la que menos llega
        primero = false;
    }
    q.porcentaje = redondear(q.porcentaje);
    return q;
}
EstadoQuorum quorumDe(const json& d) { return quorumDe(Cuenta(d), logico(d, "enSegunda")); }

/// Quien trae más poderes que el máximo: se llega devolviendo un poder, uniendo dos filas o bajando el
/// máximo. "" si nadie. Mientras haya, no se empieza ni se vota.
std::string poderesDeMas(const Cuenta& c) {
    const int tope = entero(c.d, "maxPoderes");
    if (tope <= 0) return {};
    for (const json& x : c.d["miembros"]) {
        const auto it = c.representa.find(texto(x, "id"));
        if (it == c.representa.end() || it->second <= tope) continue;
        return llenar(traducir("oficio", "%1 representa a %2 y el máximo es %3: sobran %4. Sacale poderes en «La puerta» antes de empezar o votar."),
                      {texto(x, "nombre"), std::to_string(it->second), std::to_string(tope), std::to_string(it->second - tope)});
    }
    return {};
}

/// Lo que se le manda a la urna: cada código con sus boletas y lo que pesan.
json urna(const Cuenta& c) {
    const bool pondera = c.voto == "coeficiente" || c.voto == "doble";
    const Medida m = medidas(c.voto).back();
    std::map<std::string, json> por; // id de quien vota -> sus boletas (las propias, primero)
    int podian = 0, presentes = 0;
    Peso podianPeso = 0, presentesPeso = 0;
    for (const bool propias : {true, false})
        for (const json& x : c.d["miembros"]) {
            const Peso p = c.vale(x, m);
            if (!c.puedeVotar(x) || p <= 0) continue;
            const json* v = c.quienVota(x);
            const bool suya = v == nullptr || v == &c.persona(x);
            if (suya != propias) continue;
            ++podian, podianPeso += p;
            if (v == nullptr) continue;
            ++presentes, presentesPeso += p;
            const std::string u = texto(x, "unidad");
            json& bs = por[texto(*v, "id")];
            if (!bs.is_array()) bs = json::array();
            bs.push_back({{"id", texto(x, "id")},
                          {"nombre", u.empty() ? texto(x, "nombre") : texto(x, "nombre") + " (" + u + ")"},
                          {"peso", pondera ? aNumero(p) : 1.0},
                          {"poder", !suya}});
        }
    json hs = json::array();
    for (auto& [id, boletas] : por) {
        const json* v = c.de(id);
        if (texto(*v, "codigo").empty()) continue;
        hs.push_back({{"codigo", texto(*v, "codigo")}, {"nombre", texto(*v, "nombre")}, {"boletas", boletas}});
    }
    return {{"habilitados", hs},          {"podian", podian},
            {"podianPeso", pondera ? aNumero(podianPeso) : podian},
            {"presentes", presentes},     {"presentesPeso", pondera ? aNumero(presentesPeso) : presentes},
            {"ponderada", pondera}};
}

// --- El resultado de un asunto ----------------------------------------------------------------

/// «De todos los miembros»: cuántos son. Si los que deben no votan, el estatuto dice si igual se cuentan.
json reglaDe(const json& d, const Cuenta& c, const json& x, const std::string& may, int blanco) {
    json r{{"asunto", x["id"]}, {"mayoria", may}, {"tipo", x["tipo"]}, {"voto", c.voto}, {"reservarPocos", true}};
    if (texto(d["estatuto"], "sumas") == "si") r["sumas"] = true;
    if (blanco >= 0) r["blanco"] = blanco;
    if (texto(d["estatuto"], "base") == "todos") {
        const auto todos = [](const json& m) { return !logico(m, "invitado"); };
        const std::vector<Medida> ms = medidas(c.voto);
        r["base"] = "todos";
        r["miembros"] = aNumero(c.suma(ms.front() == Medida::Coeficiente ? Medida::Unidad : ms.front(), todos));
        if (ms.back() == Medida::Coeficiente) r["miembrosPeso"] = aNumero(c.suma(Medida::Coeficiente, todos));
    }
    return r;
}

/// Una secreta por coeficiente: decir cuánto sumó cada opción es decir quién la votó, porque los
/// coeficientes los conocen todos. Se dice solo si el estatuto lo exige (y ahí deja de ser secreta).
bool sinSumas(const json& v) {
    return logico(v, "secreta") && logico(v, "ponderada") && !logico(v.value("regla", json::object()), "sumas");
}
/// Cuántas personas votaron: quien vota por poder emite varias boletas, y el reparto de pocas personas dice
/// quién votó qué aunque haya muchas boletas.
int personasQueVotaron(const json& v) {
    const json qs = v.value("quienes", json::array());
    if (!qs.is_array() || static_cast<int>(qs.size()) != entero(v, "votaron")) return entero(v, "votaron"); // sin la lista entera, las boletas
    std::set<std::string> ps;
    // La boleta propia dice «Nombre (unidad)»; la que se vota por poder, el nombre de quien la vota.
    const auto persona = [](std::string n) {
        if (const auto i = n.rfind(" ("); i != std::string::npos && !n.empty() && n.back() == ')') n.erase(i);
        return n;
    };
    for (const json& q : qs) ps.insert(texto(q, "por").empty() ? persona(texto(q, "nombre")) : texto(q, "por"));
    return static_cast<int>(ps.size());
}
/// Con muy pocos votos secretos (de personas, no de boletas), tampoco cuántos tuvo cada una.
bool sinReparto(const json& v) { return logico(v, "secreta") && std::min(entero(v, "votaron"), personasQueVotaron(v)) < kPocosVotos; }

/// La votación sin lo que no se puede escribir en ningún lado.
void reservar(json& v) {
    const bool sumas = sinSumas(v), reparto = sinReparto(v);
    if (v.contains("resultado"))
        for (json& o : v["resultado"]) {
            if (sumas) o.erase("peso");
            if (reparto) o.erase("votos");
        }
    if (sumas) v["pesoReservado"] = true;
    if (reparto) v["repartoReservado"] = true;
}

/// De una votación cerrada: qué se decidió. Una propuesta lleva las opciones en este orden: a favor, en
/// contra, abstención. En una secreta ya lo dice la urna (`decision`), que no manda las cuentas.
json evaluar(const std::string& mayoria, const std::string& voto, bool eleccion, const json& v) {
    const json opciones = v.value("resultado", json::array()), regla = v.value("regla", json::object());
    const json dicho = v.value("decision", json::object());
    const auto cuanto = [](const json& de, const char* clave) { return std::llround(decimal(de, clave) * static_cast<double>(kUno)); };
    std::vector<ba::votos::Medida> medidas;
    const auto medir = [&](const char* clave, const char* presentes, const char* base, const char* podian) {
        ba::votos::Medida m;
        for (const json& o : opciones) m.cuanto.push_back(cuanto(o, clave));
        m.presentes = cuanto(v, presentes), m.miembros = regla.contains(base) ? cuanto(regla, base) : cuanto(v, podian);
        medidas.push_back(std::move(m));
    };
    if (!logico(v, "ponderada") || voto == "doble") medir("votos", "presentes", "miembros", "podian");
    if (logico(v, "ponderada")) medir("peso", "presentesPeso", "miembrosPeso", "podianPeso");
    json r = json::object();
    if (!eleccion) {
        r["veredicto"] = dicho.contains("veredicto") ? texto(dicho, "veredicto") : ba::votos::decidir(mayoria, medidas);
        // Solo abstenciones, con «más votos a favor que en contra»: la regla no decide nada. No se aprobó,
        // pero tampoco se rechazó. Las otras mayorías sí lo resuelven (no alcanzan los votos a favor). Hace
        // falta la cuenta: si el reparto se reservó, queda lo que dijo la urna.
        const bool hayCuenta = opciones.size() >= 3 && std::all_of(opciones.begin(), opciones.end(), [](const json& o) { return o.is_object() && o.contains("votos"); });
        if ((mayoria == "simple" || mayoria.empty()) && texto(r, "veredicto") != "aprobado" && hayCuenta && entero(opciones[0], "votos") == 0 &&
            entero(opciones[1], "votos") == 0 && entero(opciones[2], "votos") > 0)
            r["veredicto"] = "abstenciones";
        return r;
    }
    json primeros = dicho.value("primeros", json::array());
    if (dicho.empty())
        for (const std::size_t i : ba::votos::primeros(medidas.back().cuanto, entero(regla, "blanco", -1))) primeros.push_back(texto(opciones[i], "opcion"));
    r["veredicto"] = primeros.empty() ? (entero(v, "votaron") > 0 ? "nadie" : "sin_votos") : primeros.size() > 1 ? "empate" : "elegido";
    if (primeros.size() == 1) r["elegido"] = primeros[0];
    if (primeros.size() > 1) r["empatados"] = primeros;
    return r;
}

/// Sobre qué coeficiente se dan los porcentajes de una votación: el mismo con que decide su mayoría
/// (ver baseTexto). Con «_miembros», el de los miembros (o todos, deban o no); si no, el de los presentes o
/// representados. La ventana, el tablero, la página y el acta usan este, y dicen cuál es.
struct BasePeso {
    double peso = 0;
    std::string de; // "presentes", "miembros" o "todos"
};
BasePeso basePeso(const json& v) {
    if (texto(v, "mayoria").find("_miembros") == std::string::npos) return {decimal(v, "presentesPeso"), "presentes"};
    const json r = v.value("regla", json::object());
    return {r.contains("miembrosPeso") ? decimal(r, "miembrosPeso") : decimal(v, "podianPeso"), texto(r, "base") == "todos" ? "todos" : "miembros"};
}
std::string baseDelPesoTexto(const std::string& de) {
    return de == "todos"      ? traducirEvento("oficio", "del coeficiente de todos los miembros, deban o no")
           : de == "miembros" ? traducirEvento("oficio", "del coeficiente de los miembros que pueden votar")
                              : traducirEvento("oficio", "del coeficiente de los presentes o representados");
}
/// Los porcentajes de una votación por coeficiente, sobre su base. Nada si no pesa o si es reservado.
json porcentajesDe(const json& v) {
    const BasePeso b = basePeso(v);
    if (!logico(v, "ponderada") || logico(v, "pesoReservado") || logico(v, "repartoReservado") || b.peso <= 0) return nullptr;
    const json os = v.value("resultado", json::array());
    const auto de = [&](std::size_t i) { return i < os.size() ? redondear(decimal(os[i], "peso") * 100 / b.peso) : 0.0; };
    return {{"si", de(0)}, {"no", de(1)}, {"abstenciones", de(2)}, {"sobre", b.de}};
}

/// El registro de la urna es el que cerró: su huella todavía da lo mismo.
bool intacto(const json& registro) { return !texto(registro, "huella").empty() && ba::votos::huella(registro) == texto(registro, "huella"); }

bool votado(const json& x) { return x["votacion"].is_object(); }
bool hayVotos(const json& d) {
    return !d["registros"].empty() || std::any_of(d["asuntos"].begin(), d["asuntos"].end(), [](const json& x) { return votado(x) || !x["anteriores"].empty(); });
}

/// El resultado guardado de un asunto votado se vuelve a sacar de lo votado: el veredicto, el elegido, la
/// mayoría aplicada y el desempate tienen que dar lo mismo que la cuenta. Si no, se cambió en el archivo.
bool resultadoNoCuadra(const json& d, const json& x) {
    if (!votado(x)) return false;
    const json& v = x["votacion"];
    const bool eleccion = texto(x, "tipo") == "eleccion";
    if (!texto(x, "resultado").empty()) return true; // lo votado no lleva un resultado escrito a mano
    std::string calculado, elegido;
    if (texto(v, "modo") == "mano") {
        if (!v.contains("sello")) return false; // anotada antes de que lo contado a mano llevara sello
        json sin = v;
        sin.erase("sello");
        if (ba::votos::huella(sin) != texto(v, "sello")) return true;
        calculado = texto(v, "veredicto"), elegido = texto(v, "elegido");
    } else {
        const json* reg = nullptr;
        for (const json& r : d["registros"])
            if (r["huella"] == v.value("huella", json())) reg = &r;
        if (reg == nullptr || !intacto(*reg)) return true;
        const json regla = reg->value("regla", json::object());
        if (regla.is_object() && esMayoria(texto(regla, "mayoria")) && texto(regla, "mayoria") != texto(v, "mayoria")) return true;
        if (regla.is_object() && !texto(regla, "voto").empty() && texto(regla, "voto") != texto(v, "voto")) return true;
        const json r = evaluar(texto(v, "mayoria"), texto(v, "voto"), eleccion, *reg);
        calculado = texto(r, "veredicto"), elegido = texto(r, "elegido");
    }
    const std::string dice = texto(x, "veredicto");
    if (x.contains("desempate")) {
        if (calculado != "empate") return true;
        if (!eleccion) return dice != "aprobado" && dice != "rechazado";
        const json es = v.value("resultado", json::array());
        return dice != "elegido" || !std::any_of(es.begin(), es.end(), [&](const json& o) { return texto(o, "opcion") == texto(x, "elegido"); });
    }
    return calculado != dice || (dice == "elegido" && elegido != texto(x, "elegido"));
}

/// Alguna votación guardada (acá o en la urna del evento) ya no es la que cerró.
bool tocadoPorAfuera(const json& d) {
    return logico(d, "cadenaRota") || d.contains("cadenaCorta") || !std::all_of(d["registros"].begin(), d["registros"].end(), intacto);
}

std::string T(const char* s) { return traducirEvento("oficio", s); }
std::string T(const char* s, std::initializer_list<std::string> v) { return llenar(traducirEvento("oficio", s), v); }

bool empezada(const json& d) { return !d["constituida"].is_null() && !logico(d, "ensayo"); }
/// Lo que se cambia con la asamblea empezada queda en el acta, con su hora.
void corregido(json& d, const Momento& m, const std::string& que) {
    if (!d["constituida"].is_null()) d["correcciones"].push_back({{"ms", m.ahoraMs}, {"hora", m.hora}, {"que", que}});
}
/// Con la asamblea terminada se completan los datos del acta: qué dato, qué decía y qué dice. Cada cambio deja su renglón.
void completado(json& d, const Momento& m, const std::string& dato, std::string era, std::string es) {
    std::replace(era.begin(), era.end(), '\n', ' '), std::replace(es.begin(), es.end(), '\n', ' ');
    corregido(d, m, era.empty()  ? T("Con la asamblea terminada se completó «%1»: «%2».", {dato, es})
                    : es.empty() ? T("Con la asamblea terminada se borró «%1», que decía «%2».", {dato, era})
                                 : T("Con la asamblea terminada, «%1» decía «%2» y pasó a decir «%3».", {dato, era, es}));
}
std::string nombreDelDato(const std::string& k) {
    if (k == "entidad") return T("De quién es la asamblea");
    if (k == "tipo") return T("Tipo de asamblea");
    if (k == "lugar") return T("Lugar");
    if (k == "convocatoria") return T("Cómo y cuándo se convocó");
    if (k == "preside") return T("Quién preside");
    if (k == "secretaria") return T("Secretaria o secretario");
    if (k == "firmantes") return T("Quiénes firman");
    if (k == "fecha") return T("Fecha");
    return T("Observaciones");
}
/// Ya se lo recibió: desde acá, un teléfono de la puerta no muestra más su código.
void yaEstuvo(json& x, const Momento& m) {
    if (largo(x, "codigoVistoMs") == 0) x["codigoVistoMs"] = m.ahoraMs;
}
std::string yaTermino() { return traducir("oficio", "La asamblea ya terminó. Si falta algo, tocá «La terminé por error» y seguí."); }
bool hayGente(const json& d) { return std::any_of(d["miembros"].begin(), d["miembros"].end(), presente); }
std::string yaSeVoto() { return traducir("oficio", "Ese asunto ya se votó y no se cambia. Si algo estuvo mal, anulá la votación con un motivo y voten de nuevo."); }

// --- Las acciones -----------------------------------------------------------------------------

/// En qué columna está cada dato, si la planilla trae títulos; -1 = no está.
struct Columnas {
    int unidad = -1, nombre = -1, coeficiente = -1, contacto = -1, debe = -1;
    bool titulos = false;
};

Columnas columnasDe(const std::vector<std::string>& c) {
    Columnas k;
    const auto es = [](const std::string& s, std::initializer_list<std::string_view> xs) {
        return std::any_of(xs.begin(), xs.end(), [&](std::string_view x) { return s.rfind(x, 0) == 0; });
    };
    for (std::size_t i = 0; i < c.size(); ++i) {
        const std::string s = aplanar(c[i]);
        const int n = static_cast<int>(i);
        if (k.nombre < 0 && es(s, {"nombre", "apellido", "socio", "propietari", "titular", "member", "name", "owner"})) k.nombre = n;
        else if (k.unidad < 0 && es(s, {"unidad", "uf", "depto", "departamento", "lote", "piso", "matricula", "numero", "nro", "n.", "unit", "lot"})) k.unidad = n;
        else if (k.coeficiente < 0 && es(s, {"coef", "porcentaje", "porcentual", "%", "prorrateo", "share", "percent", "weight"})) k.coeficiente = n;
        else if (k.contacto < 0 && es(s, {"correo", "mail", "e-mail", "email", "telefono", "celular", "contacto", "phone", "contact"})) k.contacto = n;
        else if (k.debe < 0 && es(s, {"debe", "deuda", "moros", "owes", "debt", "arrears"})) k.debe = n;
    }
    // Una fila es de títulos si el nombre no trae números («Socio 101» es un socio) y el resto también lo
    // parece: otra columna conocida, o ninguna celda con números.
    const auto conNumero = [](const std::string& s) { return std::any_of(s.begin(), s.end(), [](char x) { return x >= '0' && x <= '9'; }); };
    const bool otra = k.unidad >= 0 || k.coeficiente >= 0 || k.contacto >= 0 || k.debe >= 0;
    k.titulos = k.nombre >= 0 && c.size() > 1 && !conNumero(c[static_cast<std::size_t>(k.nombre)]) && (otra || std::none_of(c.begin(), c.end(), conNumero));
    if (!k.titulos) { // sin títulos, por el orden: unidad; nombre; coeficiente; contacto; debe
        const int n = static_cast<int>(c.size());
        k = {n > 1 ? 0 : -1, n > 1 ? 1 : 0, n > 2 ? 2 : -1, n > 3 ? 3 : -1, n > 4 ? 4 : -1, false};
    }
    return k;
}

json miembroNuevo(const json& lista, const std::string& nombre) {
    return {{"id", idNuevo(lista, "m")}, {"unidad", ""},   {"nombre", nombre}, {"coeficiente", 0.0}, {"contacto", ""},
            {"codigo", ""},              {"presente", false}, {"como", ""},    {"llegoMs", 0},       {"seFueMs", 0},
            {"apoderado", ""},           {"titular", ""},  {"debe", false},    {"invitado", false}};
}

/// Dos filas con el mismo nombre pueden ser una persona con dos unidades o dos personas: eso no se
/// adivina. La segunda queda con `parecido` (el id de la primera) hasta que alguien contesta con
/// «misma_persona»; mientras tanto cuentan por separado, así nadie vota por otro.
void agrupar(json& miembros) {
    std::map<std::string, std::string> primero;
    for (json& x : miembros) {
        x["parecido"] = "";
        if (!texto(x, "titular").empty() && porId(miembros, texto(x, "titular")) == nullptr) x["titular"] = "";
        const auto [it, nuevo] = primero.emplace(aplanar(texto(x, "nombre")), texto(x, "id"));
        if (!nuevo && !logico(x, "separado") && texto(x, "titular").empty()) x["parecido"] = it->second;
    }
}

bool soloDigitos(const std::string& s) { return !s.empty() && std::all_of(s.begin(), s.end(), [](char x) { return x >= '0' && x <= '9'; }); }

/// Una línea separada por comas (sin punto y coma, tabulador ni barra en toda la planilla): respeta las
/// comillas («"García, Marta"») y vuelve a juntar «4,25».
std::vector<std::string> conComas(const std::string& l) {
    std::vector<std::string> c(1);
    bool comillas = false;
    for (const char x : l) {
        if (x == '"') comillas = !comillas;
        else if (x == ',' && !comillas) c.emplace_back();
        else c.back() += x;
    }
    for (std::string& x : c) x = recortar(x);
    for (std::size_t i = 0; i + 1 < c.size();) // un decimal con coma: dos números seguidos, el segundo corto
        if (soloDigitos(c[i]) && soloDigitos(c[i + 1]) && c[i + 1].size() <= 6) {
            c[i] += "," + c[i + 1];
            c.erase(c.begin() + static_cast<std::ptrdiff_t>(i) + 1);
        } else {
            ++i;
        }
    return c;
}

/// Lo que se entiende de la planilla, sin tocar la lista: cuántos, qué columnas y las primeras filas.
json previa(const Columnas& k, const json& filas, int cuantos) {
    json cols = json::array();
    const auto col = [&](int i, const char* que) { if (i >= 0) cols.push_back({{"columna", i + 1}, {"que", que}}); };
    col(k.unidad, "unidad"), col(k.nombre, "nombre"), col(k.coeficiente, "coeficiente"), col(k.contacto, "contacto"), col(k.debe, "debe");
    std::sort(cols.begin(), cols.end(), [](const json& a, const json& b) { return a["columna"] < b["columna"]; });
    int sinCoeficiente = 0;
    for (const json& f : filas) sinCoeficiente += decimal(f, "coeficiente") > 0 ? 0 : 1;
    return {{"cuantos", cuantos}, {"titulos", k.titulos}, {"columnas", cols}, {"primeras", filas}, {"sinCoeficiente", k.coeficiente < 0 ? -1 : sinCoeficiente}};
}

std::string cargar(json& d, const json& a, const Momento& m) {
    if (empezada(d) && !logico(a, "sumar"))
        return traducir("oficio", "La asamblea ya empezó: la lista no se reemplaza. Corregí a cada persona en «La puerta»; queda en el acta.");
    if (d["votando"].is_object()) return traducir("oficio", "Se está votando: la lista no se cambia hasta cerrar la votación.");
    const std::vector<std::string> ls = lineas(texto(a, "texto"));
    const bool comas = std::none_of(ls.begin(), ls.end(), [](const std::string& l) { return l.find_first_of("\t;|") != std::string::npos; }) &&
                       std::any_of(ls.begin(), ls.end(), [](const std::string& l) { return l.find(',') != std::string::npos; });
    std::vector<std::vector<std::string>> filas;
    for (const std::string& l : ls) filas.push_back(comas ? conComas(l) : columnas(l));
    if (comas && !filas.empty()) {
        // Lo que sobra respecto de los títulos (o de la fila más corta) es una coma dentro del nombre.
        std::size_t cuantas = filas[0].size();
        if (!columnasDe(filas[0]).titulos)
            for (const auto& f : filas) cuantas = std::min(cuantas, f.size());
        for (auto& f : filas) {
            const int nombre = std::max(0, columnasDe(filas[0]).titulos ? columnasDe(filas[0]).nombre : (cuantas > 1 ? 1 : 0));
            while (f.size() > cuantas && static_cast<std::size_t>(nombre) + 1 < f.size()) {
                f[static_cast<std::size_t>(nombre)] += ", " + f[static_cast<std::size_t>(nombre) + 1];
                f.erase(f.begin() + nombre + 1);
            }
        }
    }
    const bool probar = logico(a, "probar");
    json vistas = json::array();
    int leidas = 0;
    json n = logico(a, "sumar") ? d["miembros"] : json::array();
    const std::size_t antes = n.size();
    // Ya empezada, cada alta y cada coeficiente cambiado queda en el acta.
    std::vector<std::string> cambios;
    Columnas k;
    int numero = 0;
    for (const std::vector<std::string>& c : filas) {
        if (++numero == 1 && (k = columnasDe(c)).titulos) continue;
        if (!k.titulos) k = columnasDe(c), k.titulos = false;
        const auto dato = [&c](int i) { return i >= 0 && static_cast<std::size_t>(i) < c.size() ? c[static_cast<std::size_t>(i)] : std::string(); };
        const std::string nombre = dato(k.nombre), unidad = dato(k.unidad), coef = dato(k.coeficiente);
        if (nombre.empty()) continue;
        const double peso = coef.empty() ? 0 : decimal(coef);
        if (peso < 0)
            return llenar(traducir("oficio", "En la línea %1 el coeficiente «%2» no es un número. No cargué nada."),
                          {std::to_string(numero), coef});
        ++leidas;
        if (vistas.size() < 3) vistas.push_back({{"unidad", unidad}, {"nombre", nombre}, {"coeficiente", peso}});
        // El que ya estaba conserva su código, su poder y si llegó: se puede volver a pegar la
        // planilla corregida con la puerta abierta.
        json x = nullptr;
        for (const json& viejo : d["miembros"])
            if (aplanar(texto(viejo, "nombre")) == aplanar(nombre) && aplanar(texto(viejo, "unidad")) == aplanar(unidad)) x = viejo;
        if (x.is_null()) {
            json todos = d["miembros"];
            for (const json& y : n) todos.push_back(y);
            x = miembroNuevo(todos, nombre);
            if (empezada(d)) cambios.push_back(T("Se agregó a %1 a la lista.", {nombre}));
        } else if (json* ya = porId(n, texto(x, "id")); ya != nullptr) { // ya en la lista (al sumar), o la misma fila dos veces
            if (k.coeficiente >= 0 && decimal(*ya, "coeficiente") != peso) {
                if (empezada(d)) cambios.push_back(T("El coeficiente de %1 pasó de %2 a %3.", {nombre, json(decimal(*ya, "coeficiente")).dump(), json(peso).dump()}));
                (*ya)["coeficiente"] = peso;
            }
            continue;
        }
        x["unidad"] = unidad, x["nombre"] = nombre;
        if (k.coeficiente >= 0) x["coeficiente"] = peso;
        if (const std::string t = dato(k.contacto); !t.empty()) x["contacto"] = t;
        if (k.debe >= 0) {
            const std::string s = aplanar(dato(k.debe));
            x["debe"] = !s.empty() && s != "no" && s != "0" && s != "-" && s != "al dia" && s != "false";
        }
        n.push_back(x);
    }
    if (n.empty() || (logico(a, "sumar") && n.size() == antes && cambios.empty()))
        return traducir("oficio", "Pegá la lista, una persona por línea: «1.º A; Marta García; 4,25».");
    if (probar) { // antes de aceptar, lo que se entendió
        d["previa"] = previa(k, vistas, leidas);
        return {};
    }
    d["previa"] = nullptr;
    agrupar(n);
    for (json& x : n) // un poder a alguien que ya no está en la lista no vale
        if (!texto(x, "apoderado").empty() && porId(n, texto(x, "apoderado")) == nullptr) x["apoderado"] = "";
    d["miembros"] = n;
    for (const std::string& c : cambios) corregido(d, m, c);
    return {};
}

/// La lista de la puerta manda en el nombre, el código y quién está. Al que se marcó solo (abrió el
/// enlace de su invitación) no se lo da por presente: queda en `diceMs` hasta que la mesa lo vea.
void tomarPadron(json& d, const json& gente, const Momento& m) {
    if (empezada(d) && !d["cerrada"].is_null()) { // terminó: quién estuvo, y cómo se llama, ya no cambia
        for (const json& g : gente)
            if (json* x = porId(d["miembros"], texto(g, "id")); x != nullptr) (*x)["codigo"] = texto(g, "codigo");
        return;
    }
    std::set<std::string> estan;
    for (const json& g : gente) {
        const std::string id = texto(g, "id");
        json* x = porId(d["miembros"], id);
        if (id.empty() || (x == nullptr && (!logico(g, "vota") || texto(g, "nombre").starts_with("‹")))) continue; // «‹Asociado 1›»: los de la plantilla
        if (x == nullptr) {
            json n = miembroNuevo(json::array(), texto(g, "nombre"));
            n["id"] = id;
            d["miembros"].push_back(n);
            x = &d["miembros"].back();
        }
        estan.insert(id);
        (*x)["nombre"] = texto(g, "nombre");
        (*x)["codigo"] = texto(g, "codigo");
        if (!texto(g, "contacto").empty()) (*x)["contacto"] = texto(g, "contacto");
        bool llego = texto(g, "estado") == "llego";
        if (llego && !presente(*x) && texto(g, "porDonde") == "qr") {
            if (largo(*x, "diceMs") == 0) (*x)["diceMs"] = m.ahoraMs;
            llego = false;
        }
        if (llego && !presente(*x)) {
            (*x)["llegoMs"] = largo(g, "llegoMs");
            (*x)["apoderado"] = "";
        }
        if (llego) (*x)["como"] = texto(g, "canal") == "online" || texto(g, "porDonde") == "lobby" ? "remoto" : "sala";
        (*x)["presente"] = llego;
    }
    // Las otras unidades de alguien van con él: en la puerta la persona está una sola vez.
    for (const json& x : d["miembros"])
        if (!texto(x, "titular").empty() && estan.count(texto(x, "titular")) > 0) estan.insert(texto(x, "id"));
    json quedan = json::array();
    for (const json& x : d["miembros"])
        if (estan.count(texto(x, "id")) > 0 || empezada(d)) quedan.push_back(x), estan.insert(texto(x, "id"));
    d["miembros"] = quedan;
    for (json& x : d["miembros"])
        for (const char* k : {"apoderado", "titular"})
            if (!texto(x, k).empty() && estan.count(texto(x, k)) == 0) x[k] = "";
}

std::string darPoder(json& d, const json& a) { // `id` le da su voto a `a`
    std::string e;
    json* x = pedirPorId(d["miembros"], a, e);
    if (x == nullptr) return e;
    const Cuenta c(d);
    const std::string id = texto(c.persona(*x), "id");
    x = porId(d["miembros"], id);
    if (texto(a, "a").empty()) {
        (*x)["apoderado"] = "";
        return {};
    }
    const json* r = c.de(texto(a, "a"));
    if (r == nullptr) return llenar(traducir("oficio", "No encontré «%1» en la lista."), {texto(a, "a")});
    r = &c.persona(*r);
    if (texto(*r, "id") == id) return traducir("oficio", "Nadie puede representarse a sí mismo.");
    if (presente(*x)) return traducir("oficio", "Está presente: no necesita que lo representen.");
    if (!texto(*r, "apoderado").empty()) return traducir("oficio", "Esa persona ya le dio su poder a otra.");
    if (c.representa.count(id) > 0) return traducir("oficio", "Esa persona representa a otras: su poder no se puede pasar.");
    int lleva = 0;
    for (const json& o : d["miembros"])
        lleva += texto(o, "id") != id && texto(o, "titular").empty() && texto(o, "apoderado") == texto(*r, "id") ? 1 : 0;
    if (const int tope = entero(d, "maxPoderes"); tope > 0 && lleva >= tope)
        return llenar(traducir("oficio", "Ya representa a %1, que es el máximo."), {std::to_string(lleva)});
    (*x)["apoderado"] = texto(*r, "id");
    return {};
}

/// «19:30» o «9:30» → minutos desde la medianoche; -1 si no es una hora.
int minutos(const std::string& h) {
    const auto dos = h.find(':');
    if (dos == std::string::npos || dos == 0 || dos > 2 || h.size() < dos + 3) return -1;
    int hh = 0, mm = 0;
    for (std::size_t i = 0; i < dos; ++i) {
        if (h[i] < '0' || h[i] > '9') return -1;
        hh = hh * 10 + (h[i] - '0');
    }
    for (std::size_t i = dos + 1; i < dos + 3; ++i) {
        if (h[i] < '0' || h[i] > '9') return -1;
        mm = mm * 10 + (h[i] - '0');
    }
    return hh < 24 && mm < 60 ? hh * 60 + mm : -1;
}

/// Ya es la hora de la segunda convocatoria. Si es más temprano que la primera, es del día siguiente
/// (primera a las 23:30, segunda a las 00:30): antes de medianoche todavía no llegó.
bool horaDeLaSegunda(const json& d, const Momento& m) {
    const int dos = minutos(texto(d["segunda"], "hora")), uno = minutos(texto(d["primera"], "hora")), ahora = minutos(m.hora);
    if (dos < 0 || ahora < 0) return true;
    const std::string fecha = texto(d["mesa"], "fecha");
    if (!fecha.empty() && !m.dia.empty() && m.dia > fecha) return true; // ya es otro día
    if (uno < 0 || dos >= uno) return ahora >= dos;
    return ahora >= dos && ahora < uno;
}

std::string reglas(json& d, const json& a) {
    if (empezada(d)) return traducir("oficio", "La asamblea ya empezó: las reglas no se cambian.");
    const auto elegir = [&](const char* clave, std::initializer_list<std::string_view> valen) {
        if (!a.contains(clave)) return true;
        const std::string v = texto(a, clave);
        if (std::find(valen.begin(), valen.end(), v) == valen.end()) return false;
        d["estatuto"][clave] = v;
        return true;
    };
    if (!elegir("voto", {"", "persona", "unidad", "coeficiente", "doble"}) || !elegir("quorum", {"", "persona", "unidad", "coeficiente", "doble"}) ||
        !elegir("deudor", {"", "vota", "cuenta", "fuera"}) || !elegir("base", {"", "pueden", "todos"}) || !elegir("sumas", {"", "no", "si"}))
        return traducir("oficio", "Esa regla no existe.");
    if (a.contains("mayoria")) {
        if (!esMayoria(texto(a, "mayoria"))) return traducir("oficio", "Esa mayoría no existe.");
        d["estatuto"]["mayoria"] = texto(a, "mayoria");
    }
    if (a.contains("maxPoderes")) d["maxPoderes"] = std::clamp(entero(a, "maxPoderes"), 0, 1000);
    for (const char* k : {"primera", "segunda"})
        if (a.contains(k) && a[k].is_object()) {
            if (a[k].contains("hora")) d[k]["hora"] = texto(a[k], "hora");
            if (a[k].contains("porcentaje")) {
                if (a[k]["porcentaje"].is_string() && decimal(texto(a[k], "porcentaje")) < 0) return traducir("oficio", "El porcentaje tiene que ser un número.");
                d[k]["porcentaje"] = std::clamp(redondear(decimal(a[k], "porcentaje")), 0.0, 100.0);
            }
            if (a[k].contains("cantidad")) d[k]["cantidad"] = std::clamp(entero(a[k], "cantidad"), 0, 100000);
            if (a[k].contains("masUno")) d[k]["masUno"] = logico(a[k], "masUno");
        }
    return {};
}

std::string fecha(const std::string& dia);

/// Empezar otro día que el convocado, o antes de la hora: "" si está en hora.
std::string fueraDeHora(const json& d, const Momento& m) {
    if (logico(d, "ensayo")) return {};
    const std::string convocada = texto(d["mesa"], "fecha"), hora = texto(d[logico(d, "enSegunda") ? "segunda" : "primera"], "hora");
    if (!convocada.empty() && !m.dia.empty() && m.dia != convocada)
        return T("La asamblea estaba convocada para el %1 y empezó el %2.", {fecha(convocada), fecha(m.dia)});
    if (minutos(hora) >= 0 && minutos(m.hora) >= 0 && (logico(d, "enSegunda") ? !horaDeLaSegunda(d, m) : minutos(m.hora) < minutos(hora)))
        return T("La asamblea estaba convocada para las %1 y empezó a las %2, antes de hora.", {hora, m.hora});
    return {};
}

std::string constituir(json& d, const Momento& m, const json& a) {
    if (!d["constituida"].is_null()) return traducir("oficio", "La asamblea ya está constituida.");
    if (const std::string e = poderesDeMas(Cuenta(d)); !e.empty()) return e;
    const bool segunda = logico(d, "enSegunda");
    const EstadoQuorum q = quorumDe(d);
    if (!q.hay)
        return llenar(traducir("oficio", "Todavía no hay quórum: están %1 de %2 (%3 %)."),
                      {std::to_string(q.presentes + q.representados), std::to_string(q.total), json(q.porcentaje).dump()});
    const std::string fuera = fueraDeHora(d, m);
    if (!fuera.empty() && !logico(a, "confirmar")) return fuera + " " + traducir("oficio", "Si igual empieza, confirmalo: queda en el acta.");
    d["constituida"] = {{"ms", m.ahoraMs},          {"hora", m.hora},      {"dia", m.dia},
                        {"segunda", segunda},       {"total", q.total},    {"presentes", q.presentes},
                        {"representados", q.representados}, {"porcentaje", q.porcentaje}, {"necesario", q.necesario}};
    if (!fuera.empty()) corregido(d, m, fuera);
    return {};
}

/// Lo que salió de una votación (de la urna o contada en la sala) pasa a su asunto.
void anotarVotacion(json& d, json& x, json v, const std::string& may, const std::string& voto, const Momento& m) {
    // Nadie votó: no se decidió nada. Queda en el acta y el asunto sigue abierto para votarlo de nuevo.
    // La urna no pudo leer una secreta (se siguió con otra clave, o el archivo se tocó): no hay resultado.
    // Igual que sin votos, el asunto sigue abierto para repetirla, y el acta lo dice.
    if (logico(v, "ilegible") || (v.contains("decision") && v["decision"].is_object() && texto(v["decision"], "veredicto") == "ilegible")) {
        v["mayoria"] = may, v["voto"] = voto, v["ilegible"] = true, v["anotadaMs"] = m.ahoraMs;
        v.erase("faltanVotar");
        reservar(v);
        x["anteriores"].push_back(std::move(v));
        return;
    }
    if (entero(v, "votaron") == 0) {
        v["mayoria"] = may, v["voto"] = voto, v["sinVotos"] = true, v["anotadaMs"] = m.ahoraMs;
        v.erase("faltanVotar");
        reservar(v);
        x["anteriores"].push_back(std::move(v));
        return;
    }
    const bool eleccion = texto(x, "tipo") == "eleccion";
    const json res = evaluar(may, voto, eleccion, v);
    v.erase("faltanVotar");
    v["mayoria"] = may, v["voto"] = voto;
    v["hayQuorum"] = quorumDe(d).hay;
    reservar(v);
    if (votado(x)) x["anteriores"].push_back(x["votacion"]);
    x["veredicto"] = res["veredicto"], x["elegido"] = texto(res, "elegido"), x["empatados"] = res.value("empatados", json::array());
    x.erase("desempate"), x.erase("descartar");
    x["votadoMs"] = m.ahoraMs, x["estado"] = "votado", x["resultado"] = "", x["mayoria"] = may;
    x["secreta"] = logico(v, "secreta");
    x["votos"] = nullptr;
    if (!eleccion && !logico(v, "repartoReservado")) {
        const json os = v.value("resultado", json::array());
        const auto cuantos = [&](std::size_t i, const char* k) { return i < os.size() ? decimal(os[i], k) : 0.0; };
        x["votos"] = {{"si", static_cast<int>(cuantos(0, "votos"))}, {"no", static_cast<int>(cuantos(1, "votos"))},
                      {"abstenciones", static_cast<int>(cuantos(2, "votos"))}};
        if (const json pc = porcentajesDe(v); pc.is_object()) x["votos"]["porcentajes"] = pc;
    }
    // Lo contado a mano no trae la huella de la urna: lleva la suya, con lo que se decidió, para que el
    // acta note si alguien lo cambió en el archivo.
    if (texto(v, "modo") == "mano") {
        v["veredicto"] = res["veredicto"], v["elegido"] = texto(res, "elegido");
        v["sello"] = ba::votos::huella(v);
    }
    x["votacion"] = std::move(v);
}

std::string mayoriaDe(const json& d, const json& x) { return texto(x, "mayoria").empty() ? texto(d["estatuto"], "mayoria") : texto(x, "mayoria"); }

/// Las opciones que se votan. En una elección, los candidatos y el voto en blanco.
json opcionesDe(const json& x) {
    if (texto(x, "tipo") != "eleccion") return {traducirEvento("oficio", "A favor"), traducirEvento("oficio", "En contra"), traducirEvento("oficio", "Abstención")};
    json os = x["opciones"];
    if (!os.empty()) os.push_back(traducirEvento("oficio", "En blanco"));
    return os;
}
json reglaDe(const json& d, const Cuenta& c, const json& x) {
    return reglaDe(d, c, x, mayoriaDe(d, x), texto(x, "tipo") == "eleccion" && !x["opciones"].empty() ? static_cast<int>(x["opciones"].size()) : -1);
}

/// Contada en la sala: a mano alzada o en papel. `conteo`: por opción, cuántos votos y, si se vota por
/// coeficiente, cuánto suman.
std::string aMano(json& d, const json& a, const Momento& m) {
    std::string e;
    json* x = pedirPorId(d["asuntos"], a, e);
    if (x == nullptr) return e;
    if (votado(*x)) return yaSeVoto();
    if (d["votando"].is_object() && texto(d["votando"], "asunto") == texto(*x, "id")) return traducir("oficio", "Se está votando con los teléfonos: cerrá esa votación primero.");
    if (texto(*x, "tipo") == "informe") return traducir("oficio", "Un informe no se vota.");
    if (d["constituida"].is_null() && !logico(d, "ensayo")) return traducir("oficio", "La asamblea todavía no empezó: no se vota ni se cuenta antes de «Empezar la asamblea».");
    const Cuenta c(d);
    if (const std::string b = poderesDeMas(c); !b.empty()) return b;
    const json u = urna(c), opciones = opcionesDe(*x);
    const bool pondera = logico(u, "ponderada");
    const json conteo = a.value("conteo", json::array());
    json res = json::array();
    int suman = 0;
    double pesan = 0;
    for (std::size_t i = 0; i < opciones.size(); ++i) {
        const json o = i < conteo.size() && conteo[i].is_object() ? conteo[i] : json::object();
        const int n = entero(o, "votos");
        const double p = decimal(o, "peso");
        if (n < 0) return traducir("oficio", "Los votos no pueden ser menos que cero.");
        if (pondera && (n > 0) != (p > 0)) return traducir("oficio", "Se vota por coeficiente: en cada opción hacen falta cuántos votos y cuánto suman.");
        json una{{"opcion", opciones[i]}, {"votos", n}};
        if (pondera) una["peso"] = p;
        res.push_back(una);
        suman += n, pesan += p;
    }
    if (suman == 0) return traducir("oficio", "Escribí cuántos votos tuvo cada opción.");
    if (suman > entero(u, "presentes"))
        return llenar(traducir("oficio", "Son %1 votos y pueden votar %2: revisá la cuenta."), {std::to_string(suman), std::to_string(entero(u, "presentes"))});
    if (pondera && pesan > decimal(u, "presentesPeso") + 0.01)
        return llenar(traducir("oficio", "Suman %1 y los que están tienen %2: revisá la cuenta."), {json(redondear(pesan)).dump(), json(redondear(decimal(u, "presentesPeso"))).dump()});
    json v{{"hubo", true}, {"abierta", false}, {"modo", "mano"}, {"vinculante", true}, {"secreta", logico(*x, "secreta")}, {"ponderada", pondera},
           {"pregunta", (*x)["titulo"]}, {"opciones", opciones}, {"resultado", res}, {"regla", reglaDe(d, c, *x)}, {"votaron", suman},
           {"presentes", u["presentes"]}, {"podian", u["podian"]}, {"presentesPeso", u["presentesPeso"]}, {"podianPeso", u["podianPeso"]},
           {"desdeMs", m.ahoraMs}, {"hastaMs", m.ahoraMs}, {"cerro", m.hora}, {"conto", texto(a, "conto")}};
    anotarVotacion(d, *x, std::move(v), mayoriaDe(d, *x), c.voto, m);
    return {};
}

std::string asunto(json& d, const json& a, const Momento& m) { // lo que se trata: antes se carga, después trae el resultado
    std::string e;
    if (a.contains("mayoria") && !texto(a, "mayoria").empty() && !esMayoria(texto(a, "mayoria")))
        return traducir("oficio", "Esa mayoría no existe.");
    if (a.contains("si") || a.contains("no")) { // la forma corta de contar a mano una propuesta
        const auto n = [&a](const char* k) { return json{{"votos", entero(a, k)}}; };
        return aMano(d, {{"id", texto(a, "id")}, {"conteo", {n("si"), n("no"), n("abstenciones")}}, {"conto", texto(a, "conto")}}, m);
    }
    json* x = nullptr;
    const bool nuevo = texto(a, "id").empty();
    if (nuevo) {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
        d["asuntos"].push_back({{"id", idNuevo(d["asuntos"], "a")}, {"titulo", ""}, {"texto", ""}, {"notas", ""}, {"tipo", "propuesta"},
                                {"mayoria", ""}, {"secreta", false}, {"opciones", json::array()}, {"estado", "pendiente"},
                                {"resultado", ""}, {"veredicto", ""}, {"votos", nullptr}, {"votacion", nullptr}, {"anteriores", json::array()}});
        x = &d["asuntos"].back();
    } else if (x = pedirPorId(d["asuntos"], a, e); x == nullptr) {
        return e;
    }
    json antes = *x;
    const std::string titulo = texto(*x, "titulo"), notas = texto(*x, "notas");
    copiarTextos(*x, a, {"titulo", "resultado", "texto", "notas", "mayoria"});
    if (const std::string t = texto(a, "tipo"); t == "propuesta" || t == "eleccion" || t == "informe") (*x)["tipo"] = t;
    if (a.contains("secreta")) (*x)["secreta"] = logico(a, "secreta");
    if (a.contains("opciones") && a["opciones"].is_array()) {
        json os = json::array();
        std::set<std::string> ya;
        for (const json& o : a["opciones"])
            if (o.is_string() && !recortar(o.get<std::string>()).empty()) {
                if (!ya.insert(aplanar(recortar(o.get<std::string>()))).second)
                    return llenar(traducir("oficio", "«%1» está dos veces entre los candidatos."), {recortar(o.get<std::string>())});
                os.push_back(recortar(o.get<std::string>()));
            }
        // La urna lleva hasta diez opciones, y el voto en blanco es una.
        if (os.size() > 9) return llenar(traducir("oficio", "Son %1 candidatos y van hasta nueve: con el voto en blanco son diez opciones."), {std::to_string(os.size())});
        (*x)["opciones"] = os;
    }
    // Votado (o con la urna abierta), solo se puede seguir escribiendo lo que se dijo.
    const bool abierto = d["votando"].is_object() && texto(d["votando"], "asunto") == texto(*x, "id");
    antes["notas"] = (*x)["notas"];
    if ((votado(*x) || abierto) && antes != *x) return abierto ? traducir("oficio", "Se está votando: el asunto no se cambia hasta cerrar.") : yaSeVoto();
    if (!d["cerrada"].is_null() && (*x)["notas"] != notas)
        corregido(d, m, notas.empty() ? T("Con la asamblea terminada se completó lo que se dijo en «%1».", {titulo}) : T("Con la asamblea terminada se corrigió lo que se dijo en «%1».", {titulo}));
    if (nuevo)
        corregido(d, m, T("Se agregó el asunto «%1».", {texto(*x, "titulo")}));
    else if (texto(*x, "titulo") != titulo)
        corregido(d, m, T("El asunto «%1» pasó a decir «%2».", {titulo, texto(*x, "titulo")}));
    else if ((*x)["mayoria"] != antes["mayoria"] || (*x)["secreta"] != antes["secreta"] || (*x)["tipo"] != antes["tipo"] || (*x)["opciones"] != antes["opciones"])
        corregido(d, m, T("Se cambió cómo se vota «%1».", {titulo}));
    if (!texto(a, "resultado").empty() && ((*x)["estado"] == "pendiente" || (*x)["estado"] == "actual")) (*x)["estado"] = "tratado";
    return {};
}

/// La urna cerró: el resultado va a su asunto (el de `regla.asunto`; si no lo dice, uno nuevo).
std::string votacion(json& d, const json& a, const Momento& m) {
    const json v = a.value("votacion", json::object());
    if (!v.is_object() || texto(v, "modo") != "formal" || logico(v, "abierta") || !logico(v, "vinculante", true))
        return traducir("oficio", "Solo va al acta una votación formal ya cerrada.");
    if (!intacto(v)) return traducir("oficio", "Esa votación no salió de la urna: su huella no coincide. No va al acta.");
    d["votando"] = nullptr;
    // La del ensayo se reconoce por su huella (se guardan al terminarlo), no por el reloj: con el reloj
    // atrasado, una de verdad parecería del ensayo. Si solo el reloj lo dice, se avisa.
    for (const json& hh : d.value("huellasEnsayo", json::array()))
        if (hh == v["huella"]) return {};
    if (largo(v, "desdeMs") > 0 && largo(v, "desdeMs") <= largo(d, "ensayoHastaMs"))
        return traducir("oficio", "Esa votación tiene una hora anterior al fin del ensayo: o es del ensayo, o el reloj de la computadora está atrasado.");
    if (!d["cerrada"].is_null() && largo(v, "desdeMs") > largo(d["cerrada"], "ms")) return yaTermino(); // se abrió después
    for (const json& y : d["registros"])
        if (y["huella"] == v["huella"]) return {}; // ya estaba
    const json r = v.value("regla", json::object());
    json* x = r.is_object() ? porId(d["asuntos"], texto(r, "asunto")) : nullptr;
    if (x != nullptr && logico(*x, "descartar") && entero(v, "votaron") == 0) { // se abrió por error y nadie votó
        x->erase("descartar");
        return {};
    }
    if (x == nullptr) {
        if (const std::string e = asunto(d, {{"titulo", texto(v, "pregunta").empty() ? "—" : texto(v, "pregunta")}}, m); !e.empty()) return e;
        x = &d["asuntos"].back();
    }
    if (r.is_object() && !texto(r, "tipo").empty()) (*x)["tipo"] = texto(r, "tipo");
    std::string may = r.is_object() ? texto(r, "mayoria") : std::string();
    if (!esMayoria(may)) may = v.contains("decision") && !texto(v["decision"], "mayoria").empty() ? texto(v["decision"], "mayoria") : mayoriaDe(d, *x);
    json guardada = v;
    guardada["abrio"] = horaDe(largo(v, "desdeMs"), m), guardada["cerro"] = horaDe(largo(v, "hastaMs"), m);
    // Lo que la urna ya cerró no se pierde, pero si la asamblea no había empezado, el acta lo dice.
    if (d["constituida"].is_null() && !logico(d, "ensayo")) guardada["antesDeEmpezar"] = true;
    d["registros"].push_back(v);
    anotarVotacion(d, *x, std::move(guardada), may, r.is_object() && !texto(r, "voto").empty() ? texto(r, "voto") : Cuenta(d).voto, m);
    return {};
}

/// Hubo empate: lo decide quien puede, y se dice por qué puede. Se corrige hasta pasar a otro asunto.
std::string desempatar(json& d, const json& a) {
    std::string e;
    json* x = pedirPorId(d["asuntos"], a, e);
    if (x == nullptr) return e;
    if (texto(*x, "veredicto") != "empate" && !x->contains("desempate")) return traducir("oficio", "Ese asunto no está empatado.");
    for (const json& o : d["asuntos"])
        if (texto(o, "estado") == "actual" || largo(o, "votadoMs") > largo(*x, "votadoMs"))
            return traducir("oficio", "Ya se pasó a otro asunto: el desempate no se cambia.");
    if (texto(*x, "tipo") == "eleccion") {
        const json es = x->value("empatados", json::array());
        if (std::find(es.begin(), es.end(), json(texto(a, "elegido"))) == es.end()) return traducir("oficio", "Falta decir quién queda, entre los que empataron.");
        (*x)["veredicto"] = "elegido", (*x)["elegido"] = texto(a, "elegido");
    } else {
        (*x)["veredicto"] = logico(a, "aFavor") ? "aprobado" : "rechazado";
    }
    (*x)["desempate"] = texto(a, "como");
    return {};
}

/// Una elección empatada se vuelve a votar, solo entre los que empataron.
std::string segundaVuelta(json& d, const json& a) {
    std::string e;
    json* x = pedirPorId(d["asuntos"], a, e);
    if (x == nullptr) return e;
    if (texto(*x, "veredicto") != "empate" || texto(*x, "tipo") != "eleccion") return traducir("oficio", "Ese asunto no está empatado.");
    json v = (*x)["votacion"];
    v["empato"] = true;
    (*x)["anteriores"].push_back(v);
    if (!x->contains("candidatos")) (*x)["candidatos"] = (*x)["opciones"]; // los de la primera, para repetir el ensayo
    (*x)["opciones"] = (*x)["empatados"], (*x)["empatados"] = json::array();
    (*x)["votacion"] = nullptr, (*x)["votos"] = nullptr, (*x)["veredicto"] = "";
    for (json& o : d["asuntos"])
        if (texto(o, "estado") == "actual") o["estado"] = "tratado";
    (*x)["estado"] = "actual";
    return {};
}

std::string aplicarUna(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "cargar") return cargar(d, a, m);
    if (accion == "padron") {
        tomarPadron(d, a.value("gente", json::array()), m);
        return {};
    }
    if (accion == "agregar") { // uno que no estaba en la lista; invitado: representa a otros y no vota por sí
        if (texto(a, "nombre").empty()) return traducir("oficio", "Falta el nombre.");
        json x = miembroNuevo(d["miembros"], texto(a, "nombre"));
        copiarTextos(x, a, {"unidad", "contacto"});
        x["coeficiente"] = decimal(a, "coeficiente");
        x["invitado"] = logico(a, "invitado");
        x["sumadoMs"] = m.ahoraMs;
        d["miembros"].push_back(x);
        corregido(d, m, logico(a, "invitado") ? T("Se anotó a %1, que trae poderes.", {texto(x, "nombre")}) : T("Se agregó a %1 a la lista.", {texto(x, "nombre")}));
        return {};
    }
    if (accion == "corregir") {
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        const json antes = *x;
        if (a.contains("coeficiente") && a["coeficiente"].is_string() && decimal(texto(a, "coeficiente")) < 0)
            return llenar(traducir("oficio", "El coeficiente «%1» no es un número."), {texto(a, "coeficiente")});
        // Con la urna abierta, lo que pesa un voto o quién puede votar no cambia: la boleta ya votada
        // seguiría valiendo lo de antes y la base no, y eso da vuelta un resultado.
        const bool cambiaCoeficiente = a.contains("coeficiente") && decimal(a, "coeficiente") != decimal(antes, "coeficiente");
        const bool cambiaVoto = cambiaCoeficiente || (a.contains("debe") && logico(a, "debe") != logico(antes, "debe")) ||
                                (a.contains("invitado") && logico(a, "invitado") != logico(antes, "invitado"));
        if (cambiaVoto && d["votando"].is_object())
            return traducir("oficio", "Se está votando: el coeficiente, la deuda y si solo trae poderes no se cambian hasta cerrar la votación.");
        copiarTextos(*x, a, {"nombre", "unidad", "contacto"});
        if (a.contains("coeficiente")) (*x)["coeficiente"] = decimal(a, "coeficiente");
        for (const char* k : {"debe", "invitado"})
            if (a.contains(k)) (*x)[k] = logico(a, k);
        const std::string quien = texto(antes, "nombre");
        if (logico(*x, "debe") != logico(antes, "debe"))
            corregido(d, m, logico(*x, "debe") ? T("%1 quedó como que debe.", {quien}) : T("%1 quedó al día.", {quien}));
        if (decimal(*x, "coeficiente") != decimal(antes, "coeficiente"))
            corregido(d, m, T("El coeficiente de %1 pasó de %2 a %3.", {quien, json(decimal(antes, "coeficiente")).dump(), json(decimal(*x, "coeficiente")).dump()}));
        if (texto(*x, "nombre") != quien || texto(*x, "unidad") != texto(antes, "unidad"))
            corregido(d, m, T("«%1» pasó a figurar como «%2».", {quien + " " + texto(antes, "unidad"), texto(*x, "nombre") + " " + texto(*x, "unidad")}));
        if (logico(*x, "invitado") != logico(antes, "invitado"))
            corregido(d, m, logico(*x, "invitado") ? T("%1 quedó como que solo trae poderes.", {quien}) : T("%1 quedó como miembro.", {quien}));
        return {};
    }
    if (accion == "llego" || accion == "se_fue") {
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        if (empezada(d) && !d["cerrada"].is_null()) return traducir("oficio", "La asamblea ya terminó.");
        x = porId(d["miembros"], texto(Cuenta(d).persona(*x), "id"));
        (*x)["diceMs"] = 0, (*x)["corteMs"] = 0;
        if (accion == "se_fue") {
            (*x)["enSala"] = "";
            if (presente(*x)) yaEstuvo(*x, m);
        }
        if (accion == "llego") {
            if (presente(*x)) return {}; // en la puerta se marca de nuevo por las dudas: la hora es la primera
            // En un teléfono de la puerta se ve el código de quien se está recibiendo, la primera vez que llega,
            // lo marque quien lo marque: sacando y volviendo a poner no se juntan los de todos. Otra vez, en la ventana.
            if (m.deAfuera && largo(*x, "codigoVistoMs") == 0) d["atendido"] = {{"id", (*x)["id"]}, {"ms", m.ahoraMs}};
            yaEstuvo(*x, m);
            (*x)["como"] = texto(a, "como") == "remoto" ? "remoto" : "sala";
            if (largo(*x, "llegoMs") == 0) (*x)["llegoMs"] = m.ahoraMs;
            (*x)["poderAntes"] = (*x)["apoderado"];
            (*x)["apoderado"] = "";
        }
        (*x)["presente"] = accion == "llego";
        return {};
    }
    if (accion == "poder") return darPoder(d, a);
    if (accion == "misma_persona") { // `id` es otra unidad de `de`; con `de` vacío, son personas distintas
        if (logico(a, "todos")) { // todos los nombres repetidos son de una sola persona
            for (const json& x : json(d["miembros"]))
                if (!texto(x, "parecido").empty())
                    if (const std::string f = aplicarUna(d, accion, {{"id", x["id"]}, {"de", x["parecido"]}}, m); !f.empty()) return f;
            return {};
        }
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        const json* t = porId(d["miembros"], texto(a, "de"));
        if (!texto(a, "de").empty() && (t == nullptr || t == x || !texto(*t, "titular").empty()))
            return traducir("oficio", "Elegí a la persona que figura primero en la lista.");
        const std::string de = t == nullptr ? std::string() : texto(*t, "id"), id = texto(*x, "id");
        if (!de.empty()) {
            // Si la primera fila dio su poder y a la otra le dieron poderes, quedarían en cadena: nadie los vota.
            const bool traePoderes = std::any_of(d["miembros"].begin(), d["miembros"].end(), [&](const json& o) { return texto(o, "apoderado") == id; });
            if (traePoderes && !texto(*t, "apoderado").empty() && !presente(*x))
                return llenar(traducir("oficio", "%1 dio su poder a otra persona, y a su otra unidad le dieron poderes: resolvé esos poderes antes de unirlas."), {texto(*t, "nombre")});
        }
        corregido(d, m, de.empty() ? T("%1 (%2) quedó como otra persona con el mismo nombre.", {texto(*x, "nombre"), texto(*x, "unidad")}) : T("%1 (%2) quedó como otra unidad de la misma persona.", {texto(*x, "nombre"), texto(*x, "unidad")}));
        const bool estaba = presente(*x);
        const json fila = *x;
        (*x)["titular"] = de, (*x)["separado"] = de.empty(), (*x)["parecido"] = "", (*x)["apoderado"] = "";
        if (!de.empty()) {
            (*x)["presente"] = false;
            for (json& o : d["miembros"]) // lo que colgaba de esta fila pasa a la primera
                for (const char* k : {"titular", "apoderado"})
                    if (texto(o, k) == id) o[k] = texto(o, "id") == de ? "" : de;
            // La persona llegó por cualquiera de sus filas: sigue presente, con la primera hora, y vota con
            // el código de la primera fila (que se muestra en la puerta, como al recibirla).
            json* p = porId(d["miembros"], de);
            if (estaba && p != nullptr) {
                if (!presente(*p)) (*p)["presente"] = true, (*p)["como"] = fila["como"], (*p)["apoderado"] = "", (*p)["seFueMs"] = 0;
                const std::int64_t llego = largo(fila, "llegoMs"), ya = largo(*p, "llegoMs");
                if (llego > 0 && (ya == 0 || llego < ya)) (*p)["llegoMs"] = llego;
                d["atendido"] = {{"id", de}, {"ms", m.ahoraMs}};
            }
        }
        return {};
    }
    if (accion == "reglas") {
        if (const std::string r = reglas(d, a); !r.empty()) return r;
        if (logico(d, "ensayo")) d["enEnsayo"].push_back({{"que", T("Mientras era ensayo se cambiaron las reglas, a las %1.", {m.hora})}});
        return {};
    }
    if (accion == "mesa") {
        const json antes = d["mesa"];
        copiarTextos(d["mesa"], a, {"entidad", "tipo", "lugar", "convocatoria", "preside", "secretaria", "firmantes", "observaciones", "fecha", "logo"});
        if (!d["cerrada"].is_null())
            for (const auto& [k, y] : d["mesa"].items())
                if (const std::string era = texto(antes, k.c_str()); k != "logo" && y != json(era))
                    completado(d, m, nombreDelDato(k), era, texto(d["mesa"], k.c_str()));
        return {};
    }
    if (accion == "convocatoria") {
        if (!d["constituida"].is_null()) return traducir("oficio", "La asamblea ya está constituida.");
        const std::string hora = texto(d["segunda"], "hora");
        if (logico(a, "segunda") && !hora.empty() && !horaDeLaSegunda(d, m))
            return llenar(traducir("oficio", "La segunda convocatoria es a las %1."), {hora});
        d["enSegunda"] = logico(a, "segunda");
        return {};
    }
    if (accion == "constituir") return constituir(d, m, a);
    if (accion == "cerrar") {
        if (d["constituida"].is_null()) return traducir("oficio", "La asamblea todavía no está constituida.");
        if (d["votando"].is_object()) return traducir("oficio", "Se está votando: cerrá la votación primero.");
        if (!d["cerrada"].is_null()) return traducir("oficio", "La asamblea ya terminó.");
        for (json& x : d["asuntos"]) // lo que quedó a medias no se trató: el acta lo dice
            if (texto(x, "estado") == "actual") x["estado"] = "pendiente";
        d["cerrada"] = {{"ms", m.ahoraMs}, {"hora", m.hora}};
        return {};
    }
    if (accion == "reabrir") { // se terminó por error: queda dicho en el acta
        if (d["cerrada"].is_null()) return traducir("oficio", "La asamblea no está terminada.");
        corregido(d, m, T("Se había dado por terminada a las %1 y siguió.", {texto(d["cerrada"], "hora")}));
        d["cerrada"] = nullptr;
        return {};
    }
    if (accion == "asunto") return asunto(d, a, m);
    if (accion == "a_mano") return aMano(d, a, m);
    if (accion == "desempatar") return desempatar(d, a);
    if (accion == "segunda_vuelta") return segundaVuelta(d, a);
    if (accion == "error_votacion") { // se abrió sin querer: si nadie votó, al cerrarla no va al acta
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        if (!d["votando"].is_object() || texto(d["votando"], "asunto") != texto(*x, "id")) return traducir("oficio", "Ese asunto no se está votando.");
        if (entero(d["votando"], "votaron") > 0) return traducir("oficio", "Ya hay votos: cerrala y, si no vale, anulala con un motivo.");
        (*x)["descartar"] = true;
        return {};
    }
    if (accion == "ensayo") { // antes de empezar se dice que es un ensayo; «es de verdad» se puede decir siempre
        if (logico(a, "si") && !d["constituida"].is_null()) return traducir("oficio", "La asamblea ya empezó: no puede pasar a ser un ensayo.");
        const bool eraEnsayo = logico(d, "ensayo");
        if (!logico(a, "si") && eraEnsayo && hayVotos(d) && !logico(a, "insistir"))
            return traducir("oficio", "El ensayo ya tiene votos: lo mejor es terminarlo con «Borrar las llegadas del ensayo» y empezar limpio. Si igual era la asamblea, confirmalo: el acta va a decir qué se votó y qué se cambió mientras era ensayo.");
        d["ensayo"] = logico(a, "si");
        if (!logico(a, "si") && eraEnsayo) {
            // Va al acta aunque no se hubiera empezado: lo votado y lo cambiado mientras era ensayo.
            const auto decir = [&](const std::string& que) { d["correcciones"].push_back({{"ms", m.ahoraMs}, {"hora", m.hora}, {"que", que}}); };
            decir(T("Se había marcado como ensayo y se dijo que era la asamblea."));
            for (const json& x : d["asuntos"])
                if (votado(x)) decir(T("«%1» se votó mientras era ensayo, a las %2.", {texto(x, "titulo"), texto(x["votacion"], "cerro")}));
            for (const json& c : d.value("enEnsayo", json::array())) decir(texto(c, "que"));
            d.erase("enEnsayo");
        }
        return {};
    }
    if (accion == "en_la_sala") { // quién es, de los que entraron por video: así se ve si se le corta
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        x = porId(d["miembros"], texto(Cuenta(d).persona(*x), "id"));
        (*x)["enSala"] = texto(a, "nombre"), (*x)["corteMs"] = 0;
        return {};
    }
    if (accion == "conectados") { // los nombres que hay ahora en la sala de video (lo manda la ventana)
        std::set<std::string> hay;
        for (const json& n : a.value("nombres", json::array()))
            if (n.is_string()) hay.insert(aplanar(n.get<std::string>()));
        for (json& x : d["miembros"]) {
            if (!presente(x) || texto(x, "como") != "remoto") continue;
            if (texto(x, "enSala").empty() && hay.count(aplanar(texto(x, "nombre"))) > 0) x["enSala"] = x["nombre"];
            if (texto(x, "enSala").empty()) continue;
            const bool esta = hay.count(aplanar(texto(x, "enSala"))) > 0;
            if (esta) x["corteMs"] = 0;
            else if (largo(x, "corteMs") == 0) x["corteMs"] = m.ahoraMs;
        }
        return {};
    }
    if (accion == "nombres_al_aire") { // el tablero dice quién salió elegido: se ve en la transmisión
        d["nombresAlAire"] = logico(a, "si");
        return {};
    }
    if (accion == "aviso_graba") { // antes de grabar se dice en voz alta: queda en el acta, con la hora
        d["avisoGraba"] = {{"ms", m.ahoraMs}, {"hora", m.hora}};
        return {};
    }
    if (accion == "respaldo") { // dónde quedó la carpeta: el código no se guarda, el que vale está en el papel
        d["respaldo"] = {{"hora", m.hora}, {"dia", m.dia}};
        copiarTextos(d["respaldo"], a, {"carpeta", "constancia"});
        return {};
    }
    if (accion == "cadena") { // la urna guardada en el evento: `intacta` false si alguien tocó el archivo
        d["cadenaRota"] = !logico(a, "intacta", true);
        // `n` y `huella`: la última que guarda la urna. Si la que se vio la vez anterior ya no está
        // (`completa` false), le borraron el final: queda anotado para siempre, aunque después siga intacta.
        if (!logico(a, "completa", true) && d.value("cadenaFin", json()).is_object() && !d.contains("cadenaCorta")) d["cadenaCorta"] = d["cadenaFin"];
        if (entero(a, "n") > 0) d["cadenaFin"] = {{"n", entero(a, "n")}, {"huella", texto(a, "huella")}, {"primera", texto(a, "primera")}, {"hora", m.hora}};
        return {};
    }
    if (accion == "mover") {
        if (pedirPorId(d["asuntos"], a, e) == nullptr) return e;
        mover(d["asuntos"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "tratar") { // este es el que se está tratando
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        if (!d["cerrada"].is_null()) return traducir("oficio", "La asamblea ya terminó.");
        if (d["votando"].is_object()) return traducir("oficio", "Se está votando: cerrá la votación primero.");
        if (votado(*x)) return yaSeVoto();
        for (json& o : d["asuntos"])
            if (texto(o, "estado") == "actual") o["estado"] = logico(a, "dejar") ? "pendiente" : "tratado";
        (*x)["estado"] = "actual";
        return {};
    }
    if (accion == "votacion") {
        if (const std::string e = votacion(d, a, m); !e.empty()) return e;
        d["noEntro"] = nullptr;
        return {};
    }
    if (accion == "no_entro") { // la urna cerró y la asamblea no la aceptó: se guarda para mostrarlo y reintentar
        d["noEntro"] = {{"votacion", a.value("votacion", json::object())}, {"error", texto(a, "error")}, {"hora", m.hora}};
        return {};
    }
    if (accion == "reintentar") {
        if (!d.contains("noEntro") || !d["noEntro"].is_object()) return traducir("oficio", "No hay ninguna votación para volver a anotar.");
        const json v = d["noEntro"]["votacion"];
        if (logico(a, "descartar")) { // la persona la deja afuera: queda dicho
            corregido(d, m, T("La votación «%1» no entró al acta: %2", {texto(v, "pregunta"), texto(d["noEntro"], "error")}));
            d["noEntro"] = nullptr;
            return {};
        }
        return aplicarUna(d, "votacion", {{"votacion", v}}, m);
    }
    if (accion == "votando") { // cuántos van, nunca qué: eso no lo dice nadie hasta que cierra
        if (texto(a, "asunto").empty())
            d["votando"] = nullptr;
        else
            d["votando"] = {{"asunto", texto(a, "asunto")}, {"votaron", std::max(0, entero(a, "votaron"))}, {"presentes", std::max(0, entero(a, "presentes"))}};
        return {};
    }
    if (accion == "anular") { // la votación no vale: queda en el acta con el motivo, y se puede votar de nuevo
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        if (texto(a, "motivo").empty()) return traducir("oficio", "Escribí por qué se anula: va al acta.");
        if (!(*x)["votacion"].is_object()) return traducir("oficio", "Ese asunto no tiene ninguna votación.");
        if (!d["cerrada"].is_null()) return traducir("oficio", "La asamblea ya terminó: lo votado no se anula.");
        json v = (*x)["votacion"];
        v["anulada"] = texto(a, "motivo"), v["anulo"] = m.hora;
        // Una secreta anulada no publica su reparto: comparado con el de la que se repite, puede decir qué
        // votó quien se fue entre una y otra. Quedan el motivo, la hora, cuántos votaron y los comprobantes.
        if (logico(v, "secreta")) {
            for (json& o : v["resultado"]) o.erase("votos"), o.erase("peso");
            v["repartoReservado"] = true, v["pesoReservado"] = true;
            v.erase("sello"); // lo contado a mano ya no es lo que se selló
        }
        (*x)["anteriores"].push_back(v);
        (*x)["votacion"] = nullptr, (*x)["votos"] = nullptr, (*x)["veredicto"] = "", (*x)["resultado"] = "", (*x)["elegido"] = "";
        x->erase("desempate");
        (*x)["estado"] = "pendiente";
        return {};
    }
    if (accion == "quitar") {
        const std::string id = texto(a, "id");
        if (const json* x = porId(d["asuntos"], id); x != nullptr) {
            if ((*x)["votacion"].is_object() || !(*x)["anteriores"].empty())
                return traducir("oficio", "Ese asunto ya se votó: se puede anular, pero no borrar.");
            if (d["votando"].is_object() && texto(d["votando"], "asunto") == id) return traducir("oficio", "Se está votando: cerrá la votación primero.");
            const std::string titulo = texto(*x, "titulo");
            quitarPorId(d["asuntos"], id);
            corregido(d, m, T("Se sacó el asunto «%1», que no se había votado.", {titulo}));
            return {};
        }
        if (const json* x = porId(d["miembros"], id); x != nullptr && empezada(d)) {
            // Solo a quien se sumó por error después de empezar, y todavía no llegó.
            if (largo(*x, "sumadoMs") <= largo(d["constituida"], "ms") || largo(*x, "llegoMs") > 0)
                return traducir("oficio", "La asamblea ya empezó: no se saca a nadie de la lista. Si se fue, marcá «Se fue».");
            corregido(d, m, T("Se sacó a %1, que se había agregado por error.", {texto(*x, "nombre")}));
        }
        if (const json* x = porId(d["miembros"], id); x != nullptr && logico(d, "ensayo"))
            d["enEnsayo"].push_back({{"que", T("Mientras era ensayo se sacó a %1 de la lista, a las %2.", {texto(*x, "nombre"), m.hora})}});
        if (!quitarPorId(d["miembros"], id)) pedirPorId(d["miembros"], a, e);
        for (json& x : d["miembros"])
            for (const char* k : {"apoderado", "titular"})
                if (texto(x, k) == id) x[k] = "";
        return e;
    }
    if (accion == "todos_afuera") { // después del ensayo: la lista, las reglas y los asuntos quedan
        const bool hayVotos = std::any_of(d["asuntos"].begin(), d["asuntos"].end(), [](const json& x) { return votado(x) || !x["anteriores"].empty(); });
        if (!logico(d, "ensayo") && (!d["constituida"].is_null() || hayVotos))
            return traducir("oficio", "Esta es la asamblea, no un ensayo: las llegadas y los votos no se borran.");
        for (json& x : d["miembros"])
            x["presente"] = false, x["como"] = "", x["llegoMs"] = 0, x["seFueMs"] = 0, x["diceMs"] = 0, x["corteMs"] = 0, x["enSala"] = "", x["codigoVistoMs"] = 0;
        for (json& x : d["asuntos"]) {
            x["estado"] = "pendiente", x["resultado"] = "", x["veredicto"] = "", x["elegido"] = "", x["votos"] = nullptr,
            x["votacion"] = nullptr, x["anteriores"] = json::array(), x["empatados"] = json::array();
            if (x.contains("candidatos")) x["opciones"] = x["candidatos"];
            x.erase("desempate"), x.erase("descartar"), x.erase("candidatos");
        }
        d["enSegunda"] = false, d["constituida"] = nullptr, d["cerrada"] = nullptr, d["votando"] = nullptr, d["ensayo"] = false;
        for (const json& r : d["registros"]) d["huellasEnsayo"].push_back(r["huella"]);
        d["movimientos"] = d["correcciones"] = d["registros"] = json::array(), d["respaldo"] = d["avisoGraba"] = nullptr;
        d.erase("enEnsayo");
        d["ensayoHastaMs"] = m.ahoraMs;
        return {};
    }
    if (accion == "reiniciar") { // la del año que viene: quedan el estatuto, el lugar y los asuntos para corregir
        if (m.ahoraMs > 0) return traducir("oficio", "Una asamblea no se vacía: se repite en otra nueva, y ésta queda como está.");
        json n = vacio();
        for (const char* k : {"estatuto", "maxPoderes", "primera", "segunda"}) n[k] = d[k];
        copiarTextos(n["mesa"], d["mesa"], {"entidad", "tipo", "lugar", "preside", "secretaria", "logo"});
        for (const json& x : d["asuntos"]) {
            json y = json::object();
            for (const char* k : {"titulo", "texto", "tipo", "mayoria", "secreta"})
                if (x.contains(k)) y[k] = x[k];
            if (e = aplicarUna(n, "asunto", y, m); !e.empty()) return e;
        }
        // Ni códigos, ni poderes, ni deudas de la anterior: un papelito viejo no vota.
        if (logico(a, "lista"))
            for (json x : d["miembros"]) {
                if (logico(x, "invitado")) continue;
                json y = miembroNuevo(json::array(), texto(x, "nombre"));
                for (const char* k : {"id", "unidad", "coeficiente", "contacto", "titular", "parecido"})
                    if (x.contains(k)) y[k] = x[k];
                n["miembros"].push_back(y);
            }
        d = n;
        return {};
    }
    return noConozco(accion);
}

/// Lo que decide una persona mirando la ventana: el asistente y los teléfonos lo pueden pedir. Borrar, cambiar
/// la lista o las reglas y empezar, desde que hay gente marcada; lo demás, con la asamblea empezada.
bool decideUnaPersona(const json& d, const std::string& accion, const json& a) {
    static const std::set<std::string_view> conGente{"todos_afuera", "cargar", "reglas", "quitar", "constituir", "convocatoria", "ensayo"};
    static const std::set<std::string_view> empezada_{"anular", "desempatar", "segunda_vuelta", "cerrar", "reabrir", "misma_persona"};
    if (accion == "cargar" && logico(a, "probar")) return false; // solo mira la planilla: no cambia nada
    const bool resuelve = accion == "a_mano" || (accion == "asunto" && (a.contains("resultado") || a.contains("si") || a.contains("no")));
    if (conGente.count(accion) > 0) return hayGente(d) || !d["constituida"].is_null();
    if (accion == "aviso_graba") return true; // lo sabe quien está en la sala
    if (accion == "nombres_al_aire" && logico(a, "si")) return true; // publicar nombres lo decide una persona
    // Cuánto pesa un voto, o si alguien vota, no se cambia desde un teléfono sin que lo vea la mesa.
    if (accion == "corregir" && empezada(d) && (a.contains("coeficiente") || a.contains("invitado"))) return true;
    // Sumar a alguien con la asamblea empezada: cuenta y vota, así que lo confirma la ventana antes. Marcar
    // la llegada de quien ya está en la lista, no.
    if (accion == "agregar" && empezada(d)) return true;
    if (resuelve && !logico(d, "ensayo")) return hayGente(d) || empezada(d);
    return empezada(d) && empezada_.count(accion) > 0;
}

/// Con la asamblea terminada: seguirla, completar los datos del acta y lo que anota el programa.
bool despuesDeTerminar(const std::string& accion, const json& a) {
    static const std::set<std::string_view> van{"pedido", "reabrir", "mesa", "respaldo", "ensayo", "todos_afuera", "reiniciar", "votacion", "votando", "padron", "conectados", "cadena", "no_entro", "reintentar",
                                               "llego", "se_fue", "cerrar", "tratar", "anular"}; // (estas últimas dicen lo suyo)
    if (accion == "asunto") return std::all_of(a.items().begin(), a.items().end(), [](const auto& x) { return x.key() == "id" || x.key() == "notas"; }) && !texto(a, "id").empty();
    return van.count(accion) > 0;
}

/// Se marcó a otro: nunca llegó, y no queda como que entró y salió. Si ya se contó con su llegada
/// (se empezó o se votó), no se borra: se marca que se fue.
std::string noLlego(json& d, const json& a, const Momento& m) {
    std::string e;
    json* x = pedirPorId(d["miembros"], a, e);
    if (x == nullptr) return e;
    x = porId(d["miembros"], texto(Cuenta(d).persona(*x), "id"));
    (*x)["diceMs"] = 0; // decía que había llegado, y no está
    if (!presente(*x)) return {};
    // Con la urna abierta ya cuenta en la base, y puede haber votado: el programa no sabe quién votó en
    // una secreta. Si votó, su voto quedaría sin su llegada.
    if (d["votando"].is_object() && !logico(d, "ensayo"))
        return traducir("oficio", "Se está votando y puede que ya haya votado: su llegada no se borra. Cerrá la votación; si votó quien no era, anulala con un motivo y voten de nuevo. Si se fue, marcá «Se fue».");
    yaEstuvo(*x, m);
    const std::int64_t desde = largo(*x, "llegoMs");
    bool contado = !d["constituida"].is_null() && largo(d["constituida"], "ms") >= desde;
    for (const json& s : d["asuntos"]) contado = contado || (s["votacion"].is_object() && largo(s["votacion"], "hastaMs") >= desde);
    if (contado) return traducir("oficio", "Ya se contó con su llegada. Marcá que se fue.");
    const std::string id = texto(*x, "id");
    std::erase_if(d["movimientos"].get_ref<json::array_t&>(), [&](const json& y) { return texto(y, "id") == id && largo(y, "ms") >= desde; });
    // El poder que había dado vuelve, si quien lo tenía sigue sin dárselo a otro.
    const std::string poder = texto(*x, "poderAntes");
    const json* r = porId(d["miembros"], poder);
    (*x)["presente"] = false, (*x)["llegoMs"] = 0, (*x)["seFueMs"] = 0, (*x)["como"] = "";
    if (r != nullptr && texto(*r, "apoderado").empty()) (*x)["apoderado"] = poder;
    return {};
}

/// Cada acción, y después lo que cambió en la sala: quién entró o salió y cómo quedó el quórum.
std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    static const std::set<std::string_view> delPrograma{"votacion", "votando", "padron", "conectados", "cadena", "no_entro"};
    if (m.deAfuera && delPrograma.count(accion) > 0) return traducir("oficio", "Eso lo anota el programa solo: lo que pasa en la urna, en la puerta y en la sala de video.");
    if (accion == "pedido") { // la respuesta de la persona a lo que pidió el asistente
        const json p = d["pedido"];
        if (m.deAfuera || !p.is_object()) return traducir("oficio", "No hay nada para confirmar.");
        d["pedido"] = nullptr;
        return logico(a, "si") ? aplicar(d, texto(p, "accion"), p.value("datos", json::object()), m) : std::string();
    }
    if (!d["cerrada"].is_null() && !despuesDeTerminar(accion, a)) return yaTermino();
    if (m.deAfuera && decideUnaPersona(d, accion, a)) {
        json prueba = d;
        Momento adentro = m;
        adentro.deAfuera = false;
        if (const std::string e = aplicar(prueba, accion, a, adentro); !e.empty()) return e; // ni confirmándolo
        d["pedido"] = {{"accion", accion}, {"datos", a}, {"ms", m.ahoraMs}, {"telefono", m.porTelefono}};
        if (accion == "cargar" && logico(a, "sumar")) { // lo que va a pasar, no «reemplazar»
            const std::size_t suma = prueba["miembros"].size() - std::min(prueba["miembros"].size(), d["miembros"].size());
            int coeficientes = 0;
            for (const json& x : prueba["miembros"])
                if (const json* y = porId(d["miembros"], texto(x, "id")); y != nullptr && decimal(*y, "coeficiente") != decimal(x, "coeficiente")) ++coeficientes;
            d["pedido"]["suma"] = suma, d["pedido"]["coeficientes"] = coeficientes;
        }
        return {};
    }
    if (accion == "se_fue" && logico(a, "error")) return empezada(d) && !d["cerrada"].is_null() ? yaTermino() : noLlego(d, a, m);
    std::map<std::string, std::pair<bool, std::string>> antes;
    for (const json& x : d["miembros"]) antes[texto(x, "id")] = {presente(x), texto(x, "apoderado")};
    if (const std::string e = aplicarUna(d, accion, a, m); !e.empty()) return e;
    if (accion == "todos_afuera") return {};
    json nuevos = json::array();
    for (json& x : d["miembros"]) {
        const auto it = antes.find(texto(x, "id"));
        const bool estaba = it != antes.end() && it->second.first;
        const std::string apoderado = it != antes.end() ? it->second.second : std::string();
        const auto anotar = [&](const char* que, const std::string& por) {
            nuevos.push_back({{"ms", m.ahoraMs}, {"hora", m.hora}, {"id", x["id"]}, {"nombre", x["nombre"]}, {"que", que}, {"por", por}});
        };
        // Unir dos filas de una persona no es que una llegó y otra se fue: la presencia pasa a la primera.
        if (accion == "misma_persona") {
        } else if (presente(x) && !estaba) {
            x["seFueMs"] = 0;
            yaEstuvo(x, m); // también quien se marcó solo o en la recepción
            anotar("llego", "");
        } else if (!presente(x) && estaba) {
            x["seFueMs"] = m.ahoraMs;
            anotar("se_fue", "");
        }
        if (const std::string ahora = texto(x, "apoderado"); ahora != apoderado) {
            const json* r = porId(d["miembros"], ahora);
            if (r != nullptr) anotar("poder", texto(*r, "nombre"));
            else if (!presente(x)) anotar("sin_poder", "");
        }
    }
    if (nuevos.empty()) return {};
    const EstadoQuorum q = quorumDe(d);
    for (json& x : nuevos) {
        x["cuentan"] = q.presentes + q.representados, x["porcentaje"] = q.porcentaje, x["hayQuorum"] = q.hay;
        d["movimientos"].push_back(x);
    }
    if (d["movimientos"].size() > kMovimientos) // el acta guarda la constitución aparte
        d["movimientos"].erase(d["movimientos"].begin(),
                               d["movimientos"].begin() + static_cast<std::ptrdiff_t>(d["movimientos"].size() - kMovimientos));
    return {};
}

// --- Lo que se ve -------------------------------------------------------------------------------

std::string resultadoTexto(const json& x, bool conNombres) {
    if (!texto(x, "resultado").empty()) return texto(x, "resultado");
    const std::string v = texto(x, "veredicto");
    if (v == "aprobado") return traducirEvento("oficio", "Aprobado");
    if (v == "rechazado") return traducirEvento("oficio", "Rechazado");
    if (v == "empate") return traducirEvento("oficio", "Empate");
    if (v == "sin_votos") return traducirEvento("oficio", "Sin votos");
    if (v == "abstenciones")
        return llenar(traducirEvento("oficio", "No se aprobó: no hubo votos a favor ni en contra, y hubo %1 abstenciones."),
                      {std::to_string(x["votos"].is_object() ? entero(x["votos"], "abstenciones") : 0)});
    if (v == "nadie") return traducirEvento("oficio", "Nadie resultó elegido");
    if (v == "elegido")
        return conNombres ? llenar(traducirEvento("oficio", "Resultó elegido: %1"), {texto(x, "elegido")}) : traducirEvento("oficio", "Elección hecha: el nombre está en el resumen para los miembros");
    return texto(x, "estado") == "tratado" ? traducirEvento("oficio", "Tratado, sin votación") : std::string();
}

json avisos(const Cuenta& c, const EstadoQuorum& q) {
    json out = json::array();
    const auto decir = [&out](const char* que, const std::string& t) { out.push_back({{"que", que}, {"texto", t}}); };
    int sinCoeficiente = 0, deben = 0, parecidos = 0;
    double suma = 0;
    for (const json& x : c.d["miembros"]) {
        if (logico(x, "invitado")) continue;
        const double k = decimal(x, "coeficiente");
        sinCoeficiente += k > 0 ? 0 : 1, suma += k;
        deben += logico(x, "debe") ? 1 : 0;
        parecidos += texto(x, "parecido").empty() ? 0 : 1;
    }
    const bool pesa = c.voto == "coeficiente" || c.voto == "doble" || c.quorum == "coeficiente" || c.quorum == "doble";
    if (pesa && sinCoeficiente > 0)
        decir("sin_coeficiente", llenar(traducir("oficio", "%1 no tienen coeficiente: no suman ni pueden votar."), {std::to_string(sinCoeficiente)}));
    const auto cerca = [&](double x) { return std::fabs(suma - x) <= x * 0.001; };
    if (pesa && suma > 0 && !cerca(100) && !cerca(1) && !cerca(1000))
        decir("suma", llenar(traducir("oficio", "Los coeficientes suman %1, no 100. Revisá la planilla."), {json(redondear(suma)).dump()}));
    if (deben > 0 && c.deudor.empty())
        decir("deben", llenar(traducir("oficio", "%1 deben y falta decir si votan: mientras tanto, votan."), {std::to_string(deben)}));
    if (parecidos > 0)
        decir("repetidos", traducir("oficio", "Hay nombres repetidos en la lista: falta decir si son la misma persona. Mientras tanto, cuentan por separado."));
    if (c.voto == "coeficiente" || c.voto == "doble")
        for (const json& x : c.d["asuntos"])
            if (logico(x, "secreta") && !votado(x)) {
                decir("secreta", texto(c.d["estatuto"], "sumas") == "si"
                                     ? traducir("oficio", "Elegiste decir cuánto suma cada opción: con los coeficientes a la vista, un voto secreto deja de serlo.")
                                     : traducir("oficio", "En un voto secreto por coeficiente se dice cuántos votos tuvo cada opción, pero no cuánto sumaron: se sabría quién votó qué."));
                break;
            }
    if (deben > 0 && (c.deudor == "cuenta" || c.deudor == "fuera") && texto(c.d["estatuto"], "base").empty())
        for (const json& x : c.d["asuntos"])
            if (!votado(x) && mayoriaDe(c.d, x).find("_miembros") != std::string::npos) {
                decir("base", traducir("oficio", "Falta decir si «todos los miembros» cuenta a los que deben: mientras tanto, no se cuentan."));
                break;
            }
    int dicen = 0, cortados = 0;
    for (const json& x : c.d["miembros"]) dicen += largo(x, "diceMs") > 0 && !presente(x), cortados += largo(x, "corteMs") > 0 && presente(x);
    if (dicen > 0) decir("dicen", llenar(traducir("oficio", "%1 avisaron que llegaron y falta que alguien lo confirme en «La puerta»."), {std::to_string(dicen)}));
    if (cortados > 0)
        decir("cortados", llenar(traducir("oficio", "%1 que están a distancia no están conectados y siguen contando como presentes."), {std::to_string(cortados)}));
    for (const json& x : c.d["asuntos"])
        if (resultadoNoCuadra(c.d, x)) {
            decir("resultado", llenar(traducir("oficio", "El resultado guardado de «%1» no es el que sale de su votación: el archivo se cambió después de cerrarla."), {texto(x, "titulo")}));
            break;
        }
    if (const std::string b = poderesDeMas(c); !b.empty()) decir("poderes", b);
    for (const json& x : c.d["asuntos"]) // la última se cerró sin poder leerse: hay que repetirla
        if (!votado(x) && !x["anteriores"].empty() && logico(x["anteriores"].back(), "ilegible")) {
            decir("ilegible", llenar(traducir("oficio", "«%1» no se pudo contar: la urna no pudo leer los votos. Hay que repetir la votación."), {texto(x, "titulo")}));
            break;
        }
    if (c.d.contains("noEntro") && c.d["noEntro"].is_object())
        decir("no_entro", llenar(traducir("oficio", "La votación «%1», que cerró la urna, no entró al acta: %2"), {texto(c.d["noEntro"]["votacion"], "pregunta"), texto(c.d["noEntro"], "error")}));
    for (const char* k : {"primera", "segunda"}) // las guardadas antes de que dos tercios fuera una fracción
        if (decimal(c.d[k], "porcentaje") == 67 && c.d["constituida"].is_null()) {
            decir("dos_tercios", traducir("oficio", "El quórum pide el 67 %: con eso, 2 de 3 no alcanzan. Si el estatuto dice dos tercios, elegí «Dos tercios» de nuevo en «Reglas»."));
            break;
        }
    if (c.d.contains("cadenaCorta"))
        decir("huella", llenar(traducir("oficio", "Faltan votaciones guardadas en este evento: la número %1 ya no está en la urna."), {std::to_string(entero(c.d["cadenaCorta"], "n"))}));
    else if (tocadoPorAfuera(c.d)) decir("huella", traducir("oficio", "El archivo de esta asamblea se tocó por afuera: el registro de una votación ya no coincide con su huella."));
    if (!c.d["constituida"].is_null() && c.d["cerrada"].is_null() && !q.hay)
        decir("sin_quorum", traducir("oficio", "Se perdió el quórum: fijate si pueden seguir votando."));
    return out;
}

/// Lo que toca ahora, para el botón principal de la ventana.
json siguiente(const json& d, const EstadoQuorum& q, bool tocaSegunda) {
    if (d["miembros"].empty()) return {{"que", "cargar"}};
    if (d["constituida"].is_null()) return {{"que", q.hay ? "constituir" : tocaSegunda ? "segunda" : "esperar"}};
    if (!d["cerrada"].is_null()) return {{"que", logico(d, "ensayo") ? "fin_ensayo" : "acta"}};
    for (const json& x : d["asuntos"])
        if (texto(x, "estado") == "actual") return {{"que", texto(x, "tipo") == "informe" ? "tratado" : "votar"}, {"id", x["id"]}};
    for (const json& x : d["asuntos"])
        if (texto(x, "veredicto") == "empate" && texto(x, "tipo") == "eleccion") return {{"que", "segunda_vuelta"}, {"id", x["id"]}};
    for (const json& x : d["asuntos"])
        if (texto(x, "estado") == "pendiente") return {{"que", "tratar"}, {"id", x["id"]}};
    return {{"que", "cerrar"}};
}

std::string mayoriaTexto(const std::string& s) {
    if (s == "absoluta") return T("más de la mitad de los presentes");
    if (s == "absoluta_miembros") return T("más de la mitad de todos los miembros");
    if (s == "dos_tercios_presentes") return T("dos tercios de los presentes");
    if (s == "dos_tercios_miembros") return T("dos tercios de todos los miembros");
    if (s == "tres_cuartos_presentes") return T("tres cuartos de los presentes");
    if (s == "tres_cuartos_miembros") return T("tres cuartos de todos los miembros");
    if (s == "unanimidad_presentes") return T("unanimidad de los presentes");
    if (s == "unanimidad_miembros") return T("unanimidad de todos los miembros");
    return T("más votos a favor que en contra");
}

/// La cuenta que se pide anotar, para leerla: «A favor 5, En contra 2, Abstención 1» y, por coeficiente, cuánto suma cada una.
std::string cuentaPedida(const json* x, const json& datos) {
    if (x == nullptr) return {};
    const json opciones = opcionesDe(*x);
    json conteo = datos.value("conteo", json::array());
    if (!datos.contains("conteo"))
        for (const char* k : {"si", "no", "abstenciones"}) conteo.push_back({{"votos", entero(datos, k)}});
    std::string r;
    for (std::size_t i = 0; i < opciones.size(); ++i) {
        const json o = i < conteo.size() && conteo[i].is_object() ? conteo[i] : json::object();
        r += (r.empty() ? "" : ", ") + opciones[i].get<std::string>() + " " + std::to_string(entero(o, "votos"));
        if (const double p = decimal(o, "peso"); p > 0) r += " (" + json(redondear(p)).dump() + ")";
    }
    return r;
}

/// Lo que pidió el asistente, dicho para la persona que lo tiene que confirmar.
json pedidoTexto(const json& d) {
    const json& p = d["pedido"];
    const std::string accion = texto(p, "accion");
    const json* x = porId(d["asuntos"], texto(p["datos"], "id"));
    const json* quien = porId(d["miembros"], texto(p["datos"], "id"));
    const std::string de = x != nullptr ? texto(*x, "titulo") : quien != nullptr ? texto(*quien, "nombre") : std::string();
    const std::string que = accion == "todos_afuera"     ? traducir("oficio", "borrar todas las llegadas y los resultados")
                            : accion == "anular"         ? llenar(traducir("oficio", "anular la votación de «%1». Motivo: %2"), {de, texto(p["datos"], "motivo")})
                            : accion == "constituir"     ? traducir("oficio", "empezar la asamblea")
                            : accion == "convocatoria"   ? traducir("oficio", "cambiar de convocatoria")
                            : accion == "aviso_graba"    ? traducir("oficio", "anotar que ya se avisó en la sala que se graba")
                            : accion == "nombres_al_aire" ? traducir("oficio", "mostrar al aire, en el tablero, los candidatos y quién salió elegido")
                            : accion == "cargar" && logico(p["datos"], "sumar")
                                ? llenar(traducir("oficio", "sumar %1 a la lista de miembros y cambiar el coeficiente de %2"), {std::to_string(entero(p, "suma")), std::to_string(entero(p, "coeficientes"))})
                            : accion == "cargar"         ? traducir("oficio", "reemplazar la lista de miembros")
                            : accion == "reglas"         ? traducir("oficio", "cambiar las reglas")
                            : accion == "quitar"         ? llenar(traducir("oficio", "quitar «%1»"), {de})
                            : accion == "misma_persona"  ? llenar(traducir("oficio", "cambiar si «%1» es la misma persona que otra"), {de})
                            : accion == "agregar"        ? llenar(logico(p["datos"], "invitado") ? traducir("oficio", "anotar a «%1», que solo trae poderes") : traducir("oficio", "sumar a «%1» a la lista, para que cuente y vote"), {texto(p["datos"], "nombre")})
                            : accion == "corregir" && p["datos"].contains("coeficiente")
                                ? llenar(traducir("oficio", "cambiar el coeficiente de «%1» a %2"), {de, json(redondear(decimal(p["datos"], "coeficiente"))).dump()})
                            : accion == "corregir"       ? llenar(traducir("oficio", "cambiar si «%1» vota o solo trae poderes"), {de})
                            : accion == "ensayo"         ? logico(p["datos"], "si") ? traducir("oficio", "marcar que es un ensayo") : traducir("oficio", "marcar que no es un ensayo")
                            : accion == "cerrar"         ? traducir("oficio", "terminar la asamblea")
                            : accion == "reabrir"        ? traducir("oficio", "seguir con la asamblea, que figura terminada")
                            : accion == "desempatar"     ? llenar(traducir("oficio", "resolver el empate de «%1»: %2"),
                                                                  {de, !texto(p["datos"], "elegido").empty() ? texto(p["datos"], "elegido")
                                                                       : logico(p["datos"], "aFavor")        ? traducir("oficio", "Aprobado")
                                                                                                             : traducir("oficio", "Rechazado")})
                            : accion == "segunda_vuelta" ? llenar(traducir("oficio", "volver a votar «%1» entre los que empataron"), {de})
                            : accion == "a_mano" || p["datos"].contains("si") || p["datos"].contains("no") ? llenar(traducir("oficio", "anotar una votación contada a mano en «%1»: %2"), {de, cuentaPedida(x, p["datos"])})
                            : accion == "asunto"         ? llenar(traducir("oficio", "anotar en «%1» que el resultado fue «%2»"), {de.empty() ? texto(p["datos"], "titulo") : de, texto(p["datos"], "resultado")})
                                                         : llenar(traducir("oficio", "«%1» %2"), {accion, p["datos"].dump()});
    return {{"accion", accion}, {"texto", llenar(logico(p, "telefono") ? traducir("oficio", "Un teléfono de la puerta pide %1.") : traducir("oficio", "El asistente pide %1."), {que})}};
}

json vista(const json& d, const Momento& m) {
    const Cuenta c(d);
    const bool segunda = logico(d, "enSegunda");
    const EstadoQuorum q = quorumDe(c, segunda);
    json miembros = json::array();
    for (json x : d["miembros"]) {
        const std::string id = texto(x, "id");
        const json& p = c.persona(x);
        const json* a = c.apoderado(x);
        const auto r = c.representa.find(id);
        x["presente"] = presente(p);
        x["cuenta"] = c.enLaBase(x) && c.quienVota(x) != nullptr;
        x["puedeVotar"] = c.puedeVotar(x);
        x["representa"] = r == c.representa.end() ? 0 : r->second;
        x["apoderadoNombre"] = a != nullptr ? texto(*a, "nombre") : std::string();
        x["apoderadoEsta"] = a != nullptr && presente(*a);
        x["buscar"] = aplanar(texto(x, "unidad") + " " + texto(x, "nombre") + " " + texto(x, "codigo"));
        if (!texto(x, "titular").empty()) x["codigo"] = texto(p, "codigo"), x["llegoMs"] = p["llegoMs"], x["como"] = p["como"];
        x["llego"] = horaDe(largo(x, "llegoMs"), m);
        x["dice"] = !presente(p) && largo(p, "diceMs") > 0;
        x["corteMin"] = presente(p) && largo(p, "corteMs") > 0 ? (m.ahoraMs - largo(p, "corteMs")) / 60000 : -1;
        miembros.push_back(std::move(x));
    }
    json publicos = json::array(), privados = json::array();
    for (json x : d["asuntos"]) {
        const std::string may = mayoriaDe(d, x);
        // De la votación salen los comprobantes, sin a quién son: con eso cada uno busca el suyo.
        const json& vot = x["votacion"];
        // Los porcentajes, sobre la base de su mayoría (también los guardados antes, sobre todos los que podían).
        if (x["votos"].is_object() && vot.is_object())
            if (const json pc = porcentajesDe(vot); pc.is_object()) x["votos"]["porcentajes"] = pc;
        if (vot.is_object() && logico(vot, "ponderada")) {
            const BasePeso b = basePeso(vot);
            x["basePeso"] = {{"peso", b.peso}, {"sobre", b.de}};
        }
        publicos.push_back({{"id", x["id"]}, {"titulo", x["titulo"]}, {"estado", x["estado"]}, {"veredicto", x["veredicto"]},
                            {"tipo", x["tipo"]}, {"secreta", logico(x, "secreta")}, {"aprueba", texto(x, "tipo") == "propuesta" ? mayoriaTexto(may) : std::string()},
                            {"resultado", resultadoTexto(x, false)}, {"votos", x["votos"]},
                            {"pesoReservado", vot.is_object() && logico(vot, "pesoReservado")}, {"repartoReservado", vot.is_object() && logico(vot, "repartoReservado")},
                            {"comprobantes", vot.is_object() ? vot.value("comprobantes", json::array()) : json::array()}});
        x["resultado"] = resultadoTexto(x, true);
        x["mayoria"] = may;
        x["regla"] = reglaDe(d, c, x);
        x["candidatos"] = texto(x, "tipo") == "eleccion" ? x["opciones"] : json::array(); // los que se escriben
        x["opciones"] = opcionesDe(x);                                                   // los que se votan
        privados.push_back(std::move(x));
    }
    const std::string hora2 = texto(d["segunda"], "hora");
    const bool tocaSegunda = !segunda && d["constituida"].is_null() && !q.hay && !hora2.empty() && horaDeLaSegunda(d, m);
    json constituida = nullptr; // sin nada de más: es público
    if (!d["constituida"].is_null()) constituida = {{"hora", d["constituida"]["hora"]}, {"segunda", d["constituida"]["segunda"]}};
    return {{"ensayo", logico(d, "ensayo")},
            {"total", q.total},
            {"presentes", q.presentes},
            {"representados", q.representados},
            {"porcentaje", q.porcentaje},
            {"necesario", q.necesario},
            {"masUno", d[segunda ? "segunda" : "primera"]["masUno"]},
            {"hayQuorum", q.hay},
            {"porUnidad", c.quorum != "persona"},
            {"primeraHora", texto(d["primera"], "hora")},
            {"segundaHora", hora2},
            {"enSegunda", segunda},
            {"constituida", constituida},
            {"cerrada", !d["cerrada"].is_null()},
            {"votando", d["votando"]},
            {"asuntos", publicos},
            {"fecha", texto(d["mesa"], "fecha")},
            {"lugar", texto(d["mesa"], "lugar")},
            {"privado",
             {{"miembros", miembros},
              {"tema", m.tema},
              {"asuntos", privados},
              {"estatuto", d["estatuto"]},
              {"voto", c.voto},
              {"quorum", c.quorum},
              {"coeficientes", c.voto == "coeficiente" || c.voto == "doble" || c.quorum == "coeficiente" || c.quorum == "doble"},
              {"suma", redondear(aNumero(c.suma(Medida::Coeficiente, [](const json& x) { return !logico(x, "invitado"); })))},
              {"maxPoderes", d["maxPoderes"]},
              {"primera", d["primera"]},
              {"segunda", d["segunda"]},
              {"enSegunda", segunda},
              {"masUno", d[segunda ? "segunda" : "primera"]["masUno"]},
              {"tocaSegunda", tocaSegunda},
              {"mesa", d["mesa"]},
              {"respaldo", d["respaldo"]},
              {"avisoGraba", d["avisoGraba"]},
              {"nombresAlAire", logico(d, "nombresAlAire")},
              {"constituida", d["constituida"]},
              {"cerrada", d["cerrada"]},
              {"avisos", avisos(c, q)},
              {"ensayo", logico(d, "ensayo")},
              {"atendido", d.contains("atendido") && m.ahoraMs - largo(d["atendido"], "ms") < 120000 ? texto(d["atendido"], "id") : std::string()},
              {"pedido", d["pedido"].is_object() ? pedidoTexto(d) : json()},
              {"siguiente", siguiente(d, q, tocaSegunda)},
              {"bloqueo", poderesDeMas(c)}, // lo que impide empezar o votar
              {"fueraDeHora", d["constituida"].is_null() ? fueraDeHora(d, m) : std::string()}, // empezar ahora pide confirmación
              {"ensayoConVotos", logico(d, "ensayo") && hayVotos(d)},
              {"previa", d.value("previa", json())}, // lo que se entendió de la planilla pegada, antes de aceptarla
              {"urna", urna(c)}}}};
}

/// Para el asistente y los teléfonos: el código es con lo que se vota. Se ve solo el de quien se está
/// recibiendo en la puerta.
json paraAfuera(json v) {
    if (!v.contains("privado")) return v;
    json& p = v["privado"];
    const std::string atendido = texto(p, "atendido");
    for (json& x : p["miembros"]) {
        x["buscar"] = aplanar(texto(x, "unidad") + " " + texto(x, "nombre"));
        if (atendido.empty() || (texto(x, "id") != atendido && texto(x, "titular") != atendido)) x["codigo"] = "";
    }
    if (p["urna"].is_object())
        for (json& h : p["urna"]["habilitados"]) h.erase("codigo");
    return v;
}

/// Hasta dónde llega «deshacer»: nunca por encima de algo votado ni con la urna abierta. "" = se puede.
std::string noVuelve(const json& ahora, const json& antes, const Momento& m) {
    if (m.deAfuera && (hayGente(ahora) || !ahora["constituida"].is_null())) return traducir("oficio", "Con gente ya marcada, «Deshacer» se toca en la ventana.");
    if (logico(ahora, "ensayo") || logico(antes, "ensayo")) return {};
    if (!ahora["cerrada"].is_null()) return yaTermino(); // seguirla deja su renglón en el acta
    if (ahora["votando"].is_object()) return traducir("oficio", "Se está votando: cerrá la votación primero.");
    bool hay = false;
    for (const json& x : ahora["asuntos"]) {
        if (!votado(x) && x["anteriores"].empty()) continue;
        hay = true;
        const json* y = porId(antes["asuntos"], texto(x, "id"));
        for (const char* k : {"votacion", "anteriores", "titulo", "tipo", "mayoria", "secreta", "opciones"})
            if (y == nullptr || y->value(k, json()) != x.value(k, json())) return traducir("oficio", "Lo votado no se deshace: se anula con un motivo.");
    }
    if (hay && ahora["constituida"] != antes["constituida"]) return traducir("oficio", "Lo votado no se deshace: se anula con un motivo.");
    return {};
}

/// Los colores del tablero, de los temas de la ventana (qml/interfaces/Asambleas.qml): tests/test_tablero_asambleas.py
/// comprueba que sigan siendo los mismos.
json coloresDelTablero(const std::string& tema) {
    const auto son = [](const char* fondo, const char* tinta, const char* tenue, const char* linea, const char* acento, const char* si, const char* no) {
        return json{{"fondo", fondo}, {"tinta", tinta}, {"tenue", tenue}, {"linea", linea}, {"acento", acento}, {"si", si}, {"no", no}, {"abstencion", tenue}};
    };
    if (tema == "barrio") return son("#ffffff", "#12292c", "#4d6467", "#d0e3e4", "#1b6d75", "#1d7a3e", "#b3261e");
    if (tema == "cooperativa") return son("#fdfdf9", "#1b2a17", "#566650", "#d6e3cf", "#2f6b35", "#2f6b35", "#b3261e");
    if (tema == "noche") return son("#171212", "#f8efed", "#bcaaa7", "#453130", "#ff8a6b", "#6fd08c", "#ff7a6b");
    return son("#ffffff", "#241414", "#6a5252", "#e6d8d6", "#1b2a49", "#1d7a3e", "#c22f1d");
}

/// El tablero de la votación (assets/graficos/tablero-votacion): la que está abierta, o la última que cerró.
/// Los nombres de quién votó qué no van: un vecino no es un funcionario.
json tablero(const json& v) {
    const json& priv = v["privado"];
    const json& votando = v["votando"];
    const std::string abierto = votando.is_object() ? texto(votando, "asunto") : std::string();
    const json* x = nullptr;
    for (const json& a : priv["asuntos"]) {
        if (!abierto.empty() ? texto(a, "id") == abierto
                             : texto(a, "estado") == "votado" && !texto(a, "resultado").empty() && (x == nullptr || largo(a, "votadoMs") >= largo(*x, "votadoMs")))
            x = &a;
    }
    if (!abierto.empty() && x == nullptr) return {{"ocultar", "tablero-votacion"}}; // la que se vota no está en la lista
    // La última que cerró sin resultado (nadie votó, o la urna no pudo leerla) queda en las anteriores y
    // el asunto sigue abierto: el tablero la sigue mostrando, y no queda la escena vacía al aire.
    const json* sinResultado = nullptr;
    if (abierto.empty())
        for (const json& a : priv["asuntos"]) {
            const json& ant = a["anteriores"];
            if (votado(a) || !ant.is_array() || ant.empty()) continue;
            const json& u = ant.back();
            if ((logico(u, "sinVotos") || logico(u, "ilegible")) && largo(u, "anotadaMs") >= (x == nullptr ? 0 : largo(*x, "votadoMs")) &&
                (sinResultado == nullptr || largo(u, "anotadaMs") >= largo((*sinResultado)["anteriores"].back(), "anotadaMs")))
                sinResultado = &a;
        }
    if (sinResultado != nullptr) x = sinResultado;
    // Todavía no se votó nada: el asunto que se trata (o el primero), y que lo diga.
    const bool nada = x == nullptr;
    if (nada)
        for (const json& a : priv["asuntos"])
            if (x == nullptr || texto(a, "estado") == "actual") x = &a;
    static const json sinAsuntos = {{"titulo", ""}, {"tipo", "propuesta"}, {"mayoria", ""}, {"anteriores", json::array()}};
    if (x == nullptr) x = &sinAsuntos;
    const bool propuesta = texto(*x, "tipo") != "eleccion";
    json t{{"asunto", (*x)["titulo"]}, {"mayoria", propuesta ? llenar(traducirEvento("oficio", "Para aprobar: %1"), {mayoriaTexto(texto(*x, "mayoria"))}) : std::string()},
           {"resultado", ""}, {"aprobado", ""}, {"afirmativos", ""}, {"negativos", ""}, {"abstenciones", ""}, {"opciones", ""}, {"votos", ""}, {"sobre", ""}, {"reservado", ""},
           {"votaron", abierto.empty() ? 0 : entero(votando, "votaron")}, {"habilitados", abierto.empty() ? 0 : entero(votando, "presentes")},
           {"temaVersion", texto(priv, "tema")}, {"colores", coloresDelTablero(texto(priv, "tema"))},
           {"textos", {{"votacion", traducirEvento("oficio", "Votación")}, {"si", traducirEvento("oficio", "A favor")}, {"no", traducirEvento("oficio", "En contra")},
                       {"abstencion", traducirEvento("oficio", "Abstenciones")}, {"votaron", traducirEvento("oficio", "Votaron %1 de %2")},
                       {"votos", traducirEvento("oficio", "%1 votos")}, {"voto", traducirEvento("oficio", "%1 voto")}, {"decimal", T("1,5").substr(1, 1)}}}};
    if (nada) {
        if (texto(*x, "titulo").empty()) t["asunto"] = traducirEvento("oficio", "Votación");
        t["mayoria"] = "", t["resultado"] = traducirEvento("oficio", "Todavía no se votó.");
    } else if (sinResultado != nullptr) {
        const json& u = (*x)["anteriores"].back();
        t["resultado"] = logico(u, "ilegible") ? traducirEvento("oficio", "No se pudo contar: se vuelve a votar.") : traducirEvento("oficio", "Nadie votó.");
        t["habilitados"] = entero(u, "presentes"), t["votaron"] = entero(u, "votaron");
    } else if (abierto.empty()) {
        const json cerrada = (*x)["votacion"].is_object() ? (*x)["votacion"] : json::object(); // a mano alzada no hay urna
        const std::string veredicto = texto(*x, "veredicto");
        t["resultado"] = texto(*x, "resultado");
        t["aprobado"] = veredicto == "aprobado" ? "si" : veredicto == "rechazado" ? "no" : "";
        t["habilitados"] = entero(cerrada, "presentes"), t["votaron"] = entero(cerrada, "votaron");
        // Las barras, sobre los que podían votar: así se ve cuánto faltó, igual que en la ventana.
        // y el coeficiente, sobre la misma base con que decidió su mayoría (la que dicen la ventana y el acta).
        const bool pesa = logico(cerrada, "ponderada") && !logico(cerrada, "pesoReservado") && !logico(cerrada, "repartoReservado");
        const double sobre = pesa ? basePeso(cerrada).peso : entero(cerrada, "presentes");
        if (sobre > 0) t["sobre"] = sobre;
        if (pesa && sobre > 0) {
            const std::string de = llenar(traducirEvento("oficio", "Porcentajes %1"), {baseDelPesoTexto(basePeso(cerrada).de)});
            t["mayoria"] = texto(t, "mayoria").empty() ? de : texto(t, "mayoria") + "  ·  " + de;
        }
        if (propuesta && !logico(cerrada, "ponderada") && (*x)["votos"].is_object())
            t["afirmativos"] = (*x)["votos"]["si"], t["negativos"] = (*x)["votos"]["no"], t["abstenciones"] = (*x)["votos"]["abstenciones"];
        else // con el peso, que es lo que decide; sin él en una secreta
            t["opciones"] = logico(cerrada, "repartoReservado") ? json("") : cerrada.value("resultado", json::array());
        // Una elección, sin nombres de personas salvo que se elija mostrarlos: como la página, que también se ve
        // de afuera. En la sala y en el resumen para los miembros, los nombres siguen.
        if (!propuesta && !logico(priv, "nombresAlAire")) {
            if (veredicto == "elegido") t["resultado"] = traducirEvento("oficio", "Elección hecha: el nombre está en el resumen para los miembros");
            t["opciones"] = "";
            t["reservado"] = traducirEvento("oficio", "Los nombres no salen al aire: están en el resumen para los miembros.");
        }
        // Sin el reparto no van barras: vacías se leían como «A favor 0, En contra 0» al aire.
        else if (logico(cerrada, "repartoReservado"))
            t["reservado"] = traducirEvento("oficio", "Fue secreta y votaron muy pocos: no se dice cuántos votos tuvo cada opción.");
    }
    return {{"grafico", "tablero-votacion"}, {"valores", t}};
}

// Los gráficos se vuelven a mostrar cuando cambia un valor. Por eso el de quórum no lleva la cuenta al
// segundo: con cuarenta que llegan tarde entraría y saldría cuarenta veces. Cambia si se logra o se pierde.
json rotulos(const json& v) {
    if (entero(v, "total") == 0) return json::array();
    const bool hay = logico(v, "hayQuorum"), empezo = v["constituida"].is_object();
    const std::string detalle = !hay      ? traducirEvento("oficio", "Todavía no alcanza para decidir")
                                : !empezo ? traducirEvento("oficio", "Ya se puede empezar")
                                          : llenar(logico(v["constituida"], "segunda") ? traducirEvento("oficio", "En segunda convocatoria, desde las %1")
                                                                                       : traducirEvento("oficio", "En sesión desde las %1"),
                                                   {texto(v["constituida"], "hora")});
    json salen = json::array({{{"grafico", "quorum"},
                               {"valores",
                                {{"estado", hay ? traducirEvento("oficio", "CON QUÓRUM") : traducirEvento("oficio", "SIN QUÓRUM")}, {"texto", detalle}}}}});
    int n = 0;
    for (const json& x : v["asuntos"]) {
        ++n;
        if (texto(x, "estado") == "actual")
            salen.push_back({{"grafico", "punto-orden-del-dia"}, {"valores", {{"n", std::to_string(n)}, {"titulo", x["titulo"]}}}});
    }
    salen.push_back(tablero(v));
    return salen;
}

// --- El acta --------------------------------------------------------------------------------------
// En HTML: se abre con doble clic, se imprime para firmar y Word la abre para corregirla.

std::string h(const std::string& s) {
    std::string o;
    for (const char c : s) {
        if (c == '&') o += "&amp;";
        else if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '"') o += "&quot;";
        else if (c == '\n') o += "<br>";
        else o += c;
    }
    return o;
}
std::string num(double x) {
    std::string s = json(redondear(x)).dump();
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    //: un número con decimales, como se escribe en este idioma (se usa el separador)
    const std::string modelo = T("1,5");
    if (const auto punto = s.find('.'); punto != std::string::npos && modelo.size() == 3) s[punto] = modelo[1];
    return s;
}
std::string fecha(const std::string& dia) {
    //: una fecha: %1 es el año, %2 el mes y %3 el día, en números
    return dia.size() == 10 ? T("%3/%2/%1", {dia.substr(0, 4), dia.substr(5, 2), dia.substr(8, 2)}) : dia;
}
std::string p(const std::string& t) { return t.empty() ? std::string() : "<p>" + h(t) + "</p>\n"; }
std::string fila(std::initializer_list<std::string> cs, const char* celda = "td") {
    std::string o = "<tr>";
    for (const std::string& c : cs) o += std::string("<") + celda + ">" + h(c) + "</" + celda + ">";
    return o + "</tr>\n";
}

std::string votoTexto(const std::string& s) {
    if (s == "unidad") return T("un voto por unidad");
    if (s == "coeficiente") return T("por coeficiente");
    if (s == "doble") return T("por unidad y por coeficiente, las dos");
    return T("un voto por persona");
}

std::string pagina(const std::string& titulo, const std::string& cuerpo) {
    return "<!doctype html>\n<html><head><meta charset=\"utf-8\"><title>" + h(titulo) +
           "</title>\n<style>body{font:12pt/1.5 Georgia,serif;max-width:19cm;margin:1.5cm auto;padding:0 .5cm;color:#111}"
           "h1{font-size:18pt}h2{font-size:13pt;margin:1.4em 0 .3em}h3{font-size:12pt;margin:1.1em 0 .2em}"
           "table{border-collapse:collapse;width:100%;font-size:10pt;margin:.5em 0}td,th{border:1px solid #999;padding:3px 6px;text-align:left;vertical-align:top}"
           "thead{display:table-header-group}tr{page-break-inside:avoid}.chico{font-size:8.5pt;color:#444;word-break:break-all}"
           ".firma{display:inline-block;width:6cm;margin:2cm .5cm 0 0;border-top:1px solid #111;padding-top:4px;font-size:10pt}"
           ".alto td{height:.9cm}li{margin:.4em 0}.talon{border-top:2px dashed #777;margin-top:1cm;break-inside:avoid}"
           ".papelito{display:inline-block;vertical-align:top;box-sizing:border-box;width:8.2cm;height:3.6cm;padding:.35cm;border:1px dashed #777;"
           "font-size:9pt;overflow:hidden;break-inside:avoid}.papelito b{display:block;font-size:11pt;white-space:nowrap;overflow:hidden}"
           ".papelito span{display:block;font:bold 22pt monospace;letter-spacing:.12em;margin:.1cm 0}</style></head><body>\n" +
           cuerpo + "</body></html>\n";
}

/// Sobre cuántos se contó y cuántos hacían falta: es lo primero que mira quien discute una mayoría.
std::string baseTexto(const json& v) {
    const std::string may = texto(v, "mayoria");
    const bool todos = may.find("_miembros") != std::string::npos;
    if (may == "simple" || may.empty()) // no hace falta un mínimo, pero los porcentajes tienen una base
        return logico(v, "ponderada") && !logico(v, "pesoReservado")
                   ? T("El coeficiente se midió sobre %1, el de los presentes o representados.", {num(decimal(v, "presentesPeso"))})
                   : std::string();
    const json r = v.value("regla", json::object());
    const auto faltan = [&may](double de) {
        const auto x = static_cast<std::int64_t>(std::llround(de));
        return std::to_string(may.rfind("absoluta", 0) == 0 ? x / 2 + 1 : may.rfind("dos_", 0) == 0 ? (x * 2 + 2) / 3 : may.rfind("tres_", 0) == 0 ? (x * 3 + 3) / 4 : x);
    };
    const bool deudores = todos && texto(r, "base") == "todos";
    const double n = !todos ? entero(v, "presentes") : r.contains("miembros") ? decimal(r, "miembros") : entero(v, "podian");
    const double peso = !todos ? decimal(v, "presentesPeso") : r.contains("miembrosPeso") ? decimal(r, "miembrosPeso") : decimal(v, "podianPeso");
    std::string o;
    if (texto(v, "voto") != "coeficiente")
        o = !todos     ? T("Hacían falta %1 votos, sobre %2 presentes o representados.", {faltan(n), num(n)})
            : deudores ? T("Hacían falta %1 votos, sobre %2: todos los miembros, deban o no.", {faltan(n), num(n)})
                       : T("Hacían falta %1 votos, sobre %2: los miembros que pueden votar.", {faltan(n), num(n)});
    if (logico(v, "ponderada"))
        o += (o.empty() ? "" : " ") + (deudores ? T("El coeficiente se midió sobre %1, el de todos los miembros, deban o no.", {num(peso)})
                                      : todos   ? T("El coeficiente se midió sobre %1, el de los miembros que pueden votar.", {num(peso)})
                                                : T("El coeficiente se midió sobre %1, el de los presentes o representados.", {num(peso)}));
    return o;
}

std::string unaVotacion(const json& v, bool eleccion) {
    std::string o;
    const bool reservado = logico(v, "pesoReservado"), reparto = !logico(v, "repartoReservado"), pesa = logico(v, "ponderada") && !reservado;
    const bool mano = texto(v, "modo") == "mano";
    if (!texto(v, "pregunta").empty()) o += p(T("Lo que se votó: «%1».", {texto(v, "pregunta")}));
    if (mano) o += p(texto(v, "conto").empty() ? T("Se contó en la sala, a mano alzada o en papel, a las %1.", {texto(v, "cerro")})
                                             : T("Se contó en la sala, a mano alzada o en papel, a las %1. Contó: %2.", {texto(v, "cerro"), texto(v, "conto")}));
    if (!texto(v, "abrio").empty())
        o += p(T("Se abrió la votación a las %1 y se cerró a las %2.", {texto(v, "abrio"), texto(v, "cerro")}));
    o += p((logico(v, "secreta") ? T("Voto secreto") : T("Voto nominal")) + ", " + votoTexto(texto(v, "voto")) + "." +
           (eleccion ? std::string() : " " + T("Para aprobar: %1.", {mayoriaTexto(texto(v, "mayoria"))})));
    o += p(T("Votaron %1 de %2 que estaban presentes o representados, sobre %3 con derecho a voto.",
             {std::to_string(entero(v, "votaron")), std::to_string(entero(v, "presentes")), std::to_string(entero(v, "podian"))}));
    if (!eleccion) o += p(baseTexto(v));
    if (reparto) {
        o += "<table><thead>" + (pesa ? fila({T("Opción"), T("Votos"), T("Coeficiente")}, "th") : fila({T("Opción"), T("Votos")}, "th")) + "</thead>\n";
        const double base = basePeso(v).peso; // el mismo porcentaje que la ventana y el tablero
        for (const json& r : v.value("resultado", json::array()))
            o += pesa ? fila({texto(r, "opcion"), std::to_string(entero(r, "votos")),
                              base > 0 ? num(decimal(r, "peso")) + " (" + num(redondear(decimal(r, "peso") * 100 / base)) + " %)" : num(decimal(r, "peso"))})
                      : fila({texto(r, "opcion"), std::to_string(entero(r, "votos"))});
        o += "</table>\n";
    } else {
        o += p(!texto(v, "anulada").empty() ? T("Como es secreta y se anuló, no se escribe cuántos votos tuvo cada opción: comparado con la que se repitió, se sabría quién votó qué.")
                                            : T("Con tan pocos votos secretos no se escribe cuántos tuvo cada opción: se sabría quién votó qué."));
    }
    if (reservado && reparto)
        o += p(T("Se decidió por coeficiente. Como el voto es secreto, no se escribe cuánto sumó cada opción: con los coeficientes a la vista se sabría quién votó qué. Los que votaron suman %1.",
                 {num(decimal(v, "votaronPeso"))}));
    if (!logico(v, "hayQuorum", true)) o += p(T("Al cerrar esta votación no había quórum."));
    if (logico(v, "antesDeEmpezar")) o += p(T("Esta votación se hizo antes de que la asamblea empezara."));
    json quienes = v.value("quienes", json::array());
    std::sort(quienes.begin(), quienes.end(), [](const json& a, const json& b) { return aplanar(texto(a, "nombre")) < aplanar(texto(b, "nombre")); });
    if (logico(v, "secreta")) {
        std::string l;
        for (const json& x : quienes) l += (l.empty() ? "" : "; ") + texto(x, "nombre");
        if (!l.empty()) o += p(T("Votaron (el voto es secreto): %1.", {l}));
    } else if (!quienes.empty()) {
        o += "<table><thead>" + fila({T("Quién"), T("Voto"), T("Lo emitió")}, "th") + "</thead>\n";
        for (const json& x : quienes)
            o += fila({texto(x, "nombre"), texto(x, "opcion"), texto(x, "por").empty() ? T("en persona") : T("por poder: %1", {texto(x, "por")})});
        o += "</table>\n";
    }
    if (const json cs = v.value("comprobantes", json::array()); cs.is_array() && !cs.empty()) {
        std::string l;
        for (const json& c : cs)
            if (c.is_string()) l += (l.empty() ? "" : " ") + c.get<std::string>();
        o += "<p class=\"chico\">" + h(T("Comprobantes. Cada votante puede buscar el suyo: prueba que su voto entró en la cuenta, no para qué opción se contó: %1", {l})) + "</p>\n";
    }
    if (!texto(v, "huella").empty()) o += "<p class=\"chico\">" + h(T("Huella de esta votación: %1", {texto(v, "huella")})) + "</p>\n";
    return o;
}

std::string convocatoriaTexto(bool segunda) { return segunda ? T("segunda convocatoria") : T("primera convocatoria"); }

/// El día de la asamblea: el acta hecha al día siguiente, o pasada la medianoche, es de ese día.
std::string diaDe(const json& d, const Momento& m) {
    const json& con = d["constituida"];
    return con.is_null() || texto(con, "dia").empty() ? m.dia : texto(con, "dia");
}

json acta(const json& d, const Momento& m) {
    const Cuenta c(d);
    const json& mesa = d["mesa"];
    const json& con = d["constituida"];
    const std::string dia = diaDe(d, m);
    std::string titulo = T("Acta de asamblea");
    if (!texto(mesa, "tipo").empty()) titulo += " " + texto(mesa, "tipo");
    std::string o = "<h1>" + h(titulo) + "</h1>\n";
    if (logico(d, "ensayo")) o += "<p><b>" + h(T("ENSAYO: esto no es el acta de una asamblea.")) + "</b></p>\n";
    o += p(texto(mesa, "entidad"));
    o += p(T("Fecha: %1.", {fecha(dia)}) + (texto(mesa, "lugar").empty() ? "" : " " + T("Lugar: %1.", {texto(mesa, "lugar")})));
    if (!texto(mesa, "convocatoria").empty()) o += "<h2>" + h(T("Convocatoria")) + "</h2>\n" + p(texto(mesa, "convocatoria"));
    o += "<h2>" + h(T("Constitución")) + "</h2>\n";
    if (con.is_null())
        o += p(T("La asamblea no llegó a constituirse."));
    else
        o += p(T("A las %1, en %2, quedó constituida: %3 presentes y %4 por poder, sobre %5 (%6 %). Hacía falta %7 %.",
                 {texto(con, "hora"), convocatoriaTexto(logico(con, "segunda")), std::to_string(entero(con, "presentes")),
                  std::to_string(entero(con, "representados")), std::to_string(entero(con, "total")), num(decimal(con, "porcentaje")),
                  (logico(d[logico(con, "segunda") ? "segunda" : "primera"], "masUno") ? T("más de %1", {num(decimal(con, "necesario"))})
                                                                                       : num(decimal(con, "necesario")))}));
    if (!texto(mesa, "preside").empty()) o += p(T("Preside: %1.", {texto(mesa, "preside")}));
    if (!texto(mesa, "secretaria").empty()) o += p(T("Secretaría: %1.", {texto(mesa, "secretaria")}));

    if (d["avisoGraba"].is_object()) o += p(T("A las %1 se avisó a los presentes que la asamblea se graba.", {texto(d["avisoGraba"], "hora")}));

    o += "<h2>" + h(T("Asistencia")) + "</h2>\n<table><thead>" +
         fila({T("Unidad"), T("Nombre"), T("Coeficiente"), T("Cómo asistió"), T("Llegó"), T("Se fue")}, "th") + "</thead>\n";
    for (const json& x : d["miembros"]) {
        const json& q = c.persona(x);
        const json* a = c.apoderado(x);
        const bool vino = largo(q, "llegoMs") > 0;
        if (!vino && a == nullptr) continue;
        const std::string como = !vino ? T("representado por %1", {texto(*a, "nombre")}) + (largo(*a, "llegoMs") > 0 ? "" : " " + T("(que no vino)"))
                                 : logico(x, "invitado")      ? T("apoderado, sin voto propio")
                                 : texto(q, "como") == "remoto" ? T("a distancia")
                                                                : T("en la sala");
        const double k = decimal(x, "coeficiente");
        o += fila({texto(x, "unidad"), texto(x, "nombre"), k > 0 ? num(k) : "", como, vino ? horaDe(largo(q, "llegoMs"), m) : "",
                   horaDe(largo(q, "seFueMs"), m)});
    }
    o += "</table>\n<h2>" + h(T("Asuntos tratados")) + "</h2>\n";
    if (logico(d, "cadenaRota")) o += "<p><b>" + h(T("Atención: las votaciones guardadas en este evento se cambiaron después de cerrarlas.")) + "</b></p>\n";
    if (d.contains("cadenaCorta"))
        o += "<p><b>" + h(T("Atención: faltan votaciones guardadas en este evento. La número %1 se vio a las %2 y después ya no estaba.",
                            {std::to_string(entero(d["cadenaCorta"], "n")), texto(d["cadenaCorta"], "hora")})) + "</b></p>\n";
    // Lo que imprime el acta tiene que ser lo que cerró la urna: se vuelve a calcular la huella.
    const auto tocada = [&d](const json& v) {
        if (texto(v, "modo") == "mano") return false;
        for (const json& reg : d["registros"])
            if (reg["huella"] == v.value("huella", json())) {
                if (!intacto(reg)) return true;
                json limpio = reg;
                reservar(limpio);
                if (!texto(v, "anulada").empty() && logico(v, "secreta")) // la anulada secreta no lleva su reparto (ver «anular»)
                    for (json& o : limpio["resultado"]) o.erase("votos"), o.erase("peso");
                for (const char* k : {"resultado", "quienes", "pregunta", "votaron", "presentes", "podian"})
                    if (limpio.value(k, json()) != v.value(k, json())) return true;
                return false;
            }
        return true;
    };
    int n = 0;
    for (const json& x : d["asuntos"]) {
        o += "<h3>" + std::to_string(++n) + ". " + h(texto(x, "titulo")) + "</h3>\n" + p(texto(x, "texto")) + p(texto(x, "notas"));
        const bool eleccion = texto(x, "tipo") == "eleccion";
        for (const json& v : x.value("anteriores", json::array())) {
            o += p(logico(v, "ilegible")             ? T("La votación de las %1 no se pudo contar: la urna no pudo leer los votos. No se decidió nada y se repite.", {texto(v, "abrio")})
                   : logico(v, "sinVotos")             ? T("Se abrió la votación a las %1 y nadie votó: no se decidió nada.", {texto(v, "abrio")})
                   : !texto(v, "anulada").empty() ? T("Votación anulada a las %1. Motivo: %2", {texto(v, "anulo"), texto(v, "anulada")})
                   : logico(v, "empato")      ? T("Hubo empate y se volvió a votar entre los que empataron:")
                                              : T("Votación anterior, reemplazada por la siguiente:"));
            o += unaVotacion(v, eleccion);
            if (tocada(v)) o += "<p><b>" + h(T("Atención: el registro de esta votación se cambió después de cerrarla.")) + "</b></p>\n";
        }
        if (votado(x)) {
            o += unaVotacion(x["votacion"], eleccion);
            if (tocada(x["votacion"])) o += "<p><b>" + h(T("Atención: el registro de esta votación se cambió después de cerrarla.")) + "</b></p>\n";
        } else if (texto(x, "tipo") != "informe" && !texto(x, "resultado").empty()) {
            o += p(T("Se resolvió sin votar."));
        }
        if (x.contains("desempate")) o += p(T("Hubo empate y se resolvió así: %1.", {texto(x, "desempate").empty() ? T("lo decidió quien preside") : texto(x, "desempate")}));
        const std::string r = resultadoTexto(x, true);
        if (resultadoNoCuadra(d, x)) o += "<p><b>" + h(T("Atención: el resultado guardado no es el que sale de la votación. Se cambió después de cerrarla.")) + "</b></p>\n";
        o += "<p><b>" + h(T("Resultado: %1", {r.empty() ? T("no se trató") : r})) + "</b></p>\n";
    }
    // Los que entraron o salieron con la asamblea en marcha: con eso se sabe si hubo quórum siempre.
    std::string filas;
    if (!con.is_null())
        for (const json& x : d["movimientos"]) {
            if (largo(x, "ms") <= largo(con, "ms")) continue;
            const std::string que = texto(x, "que");
            filas += fila({texto(x, "hora"), texto(x, "nombre"),
                           que == "llego" ? T("llegó") : que == "se_fue" ? T("se fue") : que == "poder" ? T("dio poder a %1", {texto(x, "por")}) : T("quedó sin representante"),
                           num(decimal(x, "porcentaje")) + " %", logico(x, "hayQuorum") ? T("sí") : T("no")});
        }
    if (!filas.empty())
        o += "<h2>" + h(T("Entradas y salidas después de empezar")) + "</h2>\n<table><thead>" +
             fila({T("Hora"), T("Quién"), T("Qué pasó"), T("Presente"), T("Quórum")}, "th") + "</thead>\n" + filas + "</table>\n";
    if (!d["correcciones"].empty()) {
        o += "<h2>" + h(T("Lo que se corrigió después de empezar")) + "</h2>\n<table><thead>" + fila({T("Hora"), T("Qué pasó")}, "th") + "</thead>\n";
        for (const json& x : d["correcciones"]) o += fila({texto(x, "hora"), texto(x, "que")});
        o += "</table>\n";
    }
    if (!texto(mesa, "observaciones").empty()) o += "<h2>" + h(T("Observaciones")) + "</h2>\n" + p(texto(mesa, "observaciones"));
    if (!d["cerrada"].is_null()) o += p(T("Sin más asuntos que tratar, la asamblea terminó a las %1.", {texto(d["cerrada"], "hora")}));
    std::vector<std::string> firman;
    firman.push_back(texto(mesa, "preside") + "\n" + T("Presidencia"));
    firman.push_back(texto(mesa, "secretaria") + "\n" + T("Secretaría"));
    for (const std::string& f : lineas(texto(mesa, "firmantes"))) firman.push_back(f);
    for (const std::string& f : firman) o += "<span class=\"firma\">" + h(f) + "</span>\n";
    return {{"nombre", "acta-" + dia + ".html"}, {"texto", pagina(titulo, o)}};
}

json planilla(const json& d, const Momento& m) { // para firmar en la puerta: va con el acta, y sirve si se corta la luz
    const std::string titulo = T("Planilla de firmas");
    std::string o = "<h1>" + h(titulo) + "</h1>\n" + p(texto(d["mesa"], "entidad")) + "<table class=\"alto\"><thead>" +
                    fila({T("Unidad"), T("Nombre"), T("Coeficiente"), T("Representado por"), T("Firma")}, "th") + "</thead>\n";
    const Cuenta c(d);
    for (const json& x : d["miembros"]) {
        const json* a = c.apoderado(x);
        const double k = decimal(x, "coeficiente");
        o += fila({texto(x, "unidad"), texto(x, "nombre"), k > 0 ? num(k) : "", a != nullptr ? texto(*a, "nombre") : "", ""});
    }
    return {{"nombre", "planilla-" + diaDe(d, m) + ".html"}, {"texto", pagina(titulo, o + "</table>\n")}};
}

json asistencia(const json& d, const Momento& m) { // quién estuvo, cómo y a qué hora entró y salió cada vez
    const std::string titulo = T("Registro de asistencia");
    const Cuenta c(d);
    std::string o = "<h1>" + h(titulo) + "</h1>\n" + p(texto(d["mesa"], "entidad")) + p(T("Fecha: %1.", {fecha(diaDe(d, m))}));
    const EstadoQuorum q = quorumDe(d);
    o += p(T("Presentes: %1. Por poder: %2. Sobre %3.", {std::to_string(q.presentes), std::to_string(q.representados), std::to_string(q.total)}));
    o += "<table><thead>" + fila({T("Unidad"), T("Nombre"), T("Cómo asistió"), T("Entradas y salidas")}, "th") + "</thead>\n";
    for (const json& x : d["miembros"]) {
        const json& quien = c.persona(x);
        const json* a = c.apoderado(x);
        std::string horas;
        for (const json& y : d["movimientos"]) {
            const std::string que = texto(y, "que");
            if (texto(y, "id") != texto(quien, "id") || (que != "llego" && que != "se_fue")) continue;
            horas += (horas.empty() ? "" : "; ") + (que == "llego" ? T("llegó a las %1", {texto(y, "hora")}) : T("se fue a las %1", {texto(y, "hora")}));
        }
        const std::string como = !horas.empty() && logico(x, "invitado") ? T("apoderado, sin voto propio")
                                 : !horas.empty() ? (texto(quien, "como") == "remoto" ? T("a distancia") : T("en la sala"))
                                 : a == nullptr ? T("no vino")
                                 : largo(*a, "llegoMs") > 0 ? T("representado por %1", {texto(*a, "nombre")})
                                                            : T("representado por %1", {texto(*a, "nombre")}) + " " + T("(que no vino)");
        o += fila({texto(x, "unidad"), texto(x, "nombre"), como, horas});
    }
    return {{"nombre", "asistencia-" + diaDe(d, m) + ".html"}, {"texto", pagina(titulo, o + "</table>\n")}};
}

/// Cada votación como la cerró la urna. `texto` es exactamente lo que se firmó: cualquiera le saca el
/// SHA-256 y lo compara con la huella impresa en el acta (assets/plugins/respaldo-acta lo hace solo).
json votaciones(const json& d, const Momento& m) {
    json rs = json::array();
    std::set<std::string> anuladas; // secretas anuladas: su registro dice el reparto, que no se publica
    for (const json& x : d["asuntos"])
        for (const json& v : x["anteriores"])
            if (logico(v, "secreta") && !texto(v, "anulada").empty() && !texto(v, "huella").empty()) anuladas.insert(texto(v, "huella"));
    for (const json& x : d["registros"])
        rs.push_back(anuladas.count(texto(x, "huella")) > 0 ? json{{"anulada", true}, {"huella", x["huella"]}}
                                                            : json{{"texto", ba::votos::textoFirmado(x)}, {"huella", x["huella"]}});
    const json todo{{"entidad", texto(d["mesa"], "entidad")}, {"tipo", texto(d["mesa"], "tipo")}, {"dia", diaDe(d, m)}, {"votaciones", rs}};
    return {{"nombre", "votaciones-" + diaDe(d, m) + ".json"}, {"texto", todo.dump(1, ' ', false, json::error_handler_t::replace)}};
}

/// La citación para imprimir o mandar, con una carta poder para recortar.
json convocatoria(const json& d, const Momento&) {
    const json& mesa = d["mesa"];
    const Cuenta c(d);
    const std::string entidad = texto(mesa, "entidad"), dia = texto(mesa, "fecha"), linea = "______________________________";
    const std::string uno = texto(d["primera"], "hora"), dos = texto(d["segunda"], "hora");
    std::string titulo = T("Convocatoria a asamblea");
    if (!texto(mesa, "tipo").empty()) titulo += " " + texto(mesa, "tipo");
    std::string o = "<h1>" + h(titulo) + "</h1>\n" + p(entidad);
    o += "<table>" + fila({T("Día"), dia.empty() ? linea : fecha(dia)}) + fila({T("Primera convocatoria"), uno.empty() ? linea : uno}) +
         (dos.empty() ? std::string() : fila({T("Segunda convocatoria"), dos})) + fila({T("Lugar"), texto(mesa, "lugar").empty() ? linea : texto(mesa, "lugar")}) + "</table>\n";
    if (!dos.empty()) {
        const double pide = decimal(d["segunda"], "porcentaje");
        o += p(pide == 0 ? T("Si a la primera hora no alcanza el quórum, la asamblea empieza a la segunda con los que estén.")
                         : T("Si a la primera hora no alcanza el quórum, a la segunda hace falta el %1 %.", {num(pide)}));
    }
    o += "<h2>" + h(T("Se va a tratar")) + "</h2>\n<ol>";
    for (const json& x : d["asuntos"]) {
        const std::string tipo = texto(x, "tipo");
        const std::string como = tipo == "informe" ? T("Se informa, no se vota.") : tipo == "eleccion" ? T("Se elige a alguien.") : T("Para aprobar: %1.", {mayoriaTexto(mayoriaDe(d, x))});
        o += "<li><b>" + h(texto(x, "titulo")) + "</b><br>" + (texto(x, "texto").empty() ? "" : h(texto(x, "texto")) + "<br>") + h(como + (logico(x, "secreta") ? " " + T("Voto secreto.") : "")) + "</li>\n";
    }
    o += "</ol>\n<h2>" + h(T("Cómo se vota")) + "</h2>\n";
    o += p(T("Se cuenta %1. En la puerta, cada uno recibe un código y vota con su teléfono; quien no tiene, usa el de la mesa. Conviene llegar unos minutos antes.", {votoTexto(c.voto)}));
    if (c.deudor == "cuenta") o += p(T("Quien debe cuenta para el quórum, pero no vota."));
    if (c.deudor == "fuera") o += p(T("Quien debe no cuenta para el quórum ni vota."));
    const int tope = entero(d, "maxPoderes");
    o += p(T("Quien no pueda venir puede dar su poder a otra persona, con la carta de abajo.") + (tope > 0 ? " " + T("Cada persona puede traer hasta %1.", {std::to_string(tope)}) : ""));
    o += "<div class=\"talon\"><h2>" + h(T("Carta poder")) + "</h2>\n" +
         p(T("Yo, %1, de la unidad %2, le doy mi poder a %3 para que me represente y vote por mí en la asamblea de %4 del día %5.",
             {linea, "________", linea, entidad.empty() ? linea : entidad, dia.empty() ? "____/____/______" : fecha(dia)})) +
         p(T("Vale solo para esa asamblea, en primera y en segunda convocatoria.")) + "<span class=\"firma\">" + h(T("Firma y aclaración")) + "</span><span class=\"firma\">" + h(T("Documento")) + "</span></div>\n";
    return {{"nombre", "convocatoria" + (dia.empty() ? std::string() : "-" + dia) + ".html"}, {"texto", pagina(titulo, o)}};
}

// Uno por persona, para recortar y dar en la puerta: la planilla que firman todos no lleva códigos,
// porque el que firma leería los de los demás.
json codigos(const json& d, const Momento& m) {
    const std::string titulo = T("Códigos para votar");
    std::string o;
    for (const json& x : d["miembros"]) {
        if (!texto(x, "titular").empty() || texto(x, "codigo").empty()) continue;
        o += "<div class=\"papelito\"><b>" + h(texto(x, "unidad") + (texto(x, "unidad").empty() ? "" : " · ") + texto(x, "nombre")) + "</b><span>" +
             h(texto(x, "codigo")) + "</span>" + h(T("Escaneá el QR de la sala y poné este código. Es solo tuyo: no se lo muestres a nadie.")) + "</div>\n";
    }
    if (o.empty()) return nullptr;
    return {{"nombre", "codigos-" + m.dia + ".html"}, {"texto", pagina(titulo, o)}};
}

json resumen(const json& d, const Momento& m) { // para mandar a los miembros: qué se decidió, sin nombres
    const json& mesa = d["mesa"];
    std::string o = T("Qué se decidió en la asamblea") + (texto(mesa, "entidad").empty() ? "" : ": " + texto(mesa, "entidad")) + "\n\n";
    if (!d["constituida"].is_null()) {
        const json& con = d["constituida"];
        o += T("Hubo quórum en %1: %2 de %3.", {convocatoriaTexto(logico(con, "segunda")), std::to_string(entero(con, "presentes") + entero(con, "representados")),
                                                std::to_string(entero(con, "total"))}) + "\n\n";
    }
    int n = 0;
    for (const json& x : d["asuntos"]) {
        const std::string r = resultadoTexto(x, true);
        o += std::to_string(++n) + ". " + texto(x, "titulo") + ": " + (r.empty() ? T("no se trató") : r);
        if (x["votos"].is_object()) // sin nombres: solo cuántos
            o += " (" + T("%1 a favor, %2 en contra, %3 abstenciones", {std::to_string(entero(x["votos"], "si")), std::to_string(entero(x["votos"], "no")),
                                                                      std::to_string(entero(x["votos"], "abstenciones"))}) + ")";
        o += "\n";
    }
    return {{"nombre", "resumen-" + diaDe(d, m) + ".txt"}, {"texto", o}};
}

json archivo(const json& d, const std::string& cual, const Momento& m) {
    if (d["miembros"].empty() && cual != "convocatoria") return nullptr;
    if (cual == "planilla") return planilla(d, m);
    if (cual == "asistencia") return asistencia(d, m);
    if (cual == "votaciones") return votaciones(d, m);
    if (cual == "convocatoria") return convocatoria(d, m);
    if (cual == "codigos") return codigos(d, m);
    if (cual == "resumen") return resumen(d, m);
    return acta(d, m);
}

json acciones() {
    return {{"cargar", "texto: la planilla, una fila por línea, con títulos (unidad, nombre, coeficiente, correo, debe) o en ese "
                       "orden; sumar: true para no reemplazar"},
            {"agregar", "nombre, unidad, coeficiente, contacto; invitado: true si solo viene a representar a otros"},
            {"corregir", "id, y lo que cambie: nombre, unidad, coeficiente, contacto, debe, invitado"},
            {"llego", "id, como: sala | remoto"},
            {"se_fue", "id; error: true si se marcó a otro por equivocación (no queda en el acta)"},
            {"poder", "id (quien no viene), a (id de quien lo representa; vacío lo saca)"},
            {"misma_persona", "id (otra unidad), de (id de su dueño; vacío: son personas distintas)"},
            {"reglas", "voto y quorum: persona | unidad | coeficiente | doble; deudor: vota | cuenta (para el quórum, sin votar) | "
                       "fuera; base (de «todos los miembros»): pueden (los que pueden votar) | todos (deban o no); sumas: si | no (decir cuánto sumó "
                       "cada opción en una secreta por coeficiente: con eso se sabe quién votó qué); mayoria; maxPoderes (0 = sin tope); primera y segunda: {hora, porcentaje, masUno, cantidad}"},
            {"mesa", "entidad, tipo, lugar, convocatoria, preside, secretaria, firmantes (uno por línea), observaciones: van al acta; fecha: AAAA-MM-DD, para la convocatoria; logo: ruta de una imagen, para la constancia del respaldo"},
            {"convocatoria", "segunda: true | false"},
            {"nombres_al_aire", "si: el tablero muestra los candidatos y quién salió elegido (se ve en la transmisión; lo confirma una persona en la ventana). Sin esto, no salen nombres"},
            {"aviso_graba", "ya se avisó en la sala que se graba: sin esto no se puede grabar; lo confirma una persona en la ventana"},
            {"constituir", "deja asentado que hay quórum y a qué hora empezó"},
            {"asunto", "id (para cambiarlo), titulo, texto, notas, tipo: propuesta | eleccion | informe, mayoria, secreta, opciones "
                       "(los candidatos de una elección; el voto en blanco se suma solo), resultado (de un informe). Ya votado, solo notas"},
            {"a_mano", "id, conteo: [{votos, peso}] en el orden de `opciones` (peso solo si se vota por coeficiente), conto: quién contó"},
            {"mover", "id de un asunto, lugares (negativo: antes)"},
            {"tratar", "id del asunto que empieza; dejar: true si el que se estaba tratando queda para después"},
            {"respaldo", "carpeta, constancia: dónde quedó la carpeta de respaldo que armó el plugin respaldo-acta"},
            {"cadena", "lo manda el programa: si las votaciones guardadas siguen como cerraron"},
            {"votacion", "la manda el programa cuando cierra la urna"},
            {"desempatar", "id, aFavor (o elegido, en una elección), como: quién y por qué regla puede"},
            {"segunda_vuelta", "id de una elección empatada: se vuelve a votar entre los que empataron"},
            {"error_votacion", "id: la votación se abrió sin querer; si nadie votó, al cerrarla no va al acta"},
            {"anular", "id del asunto, motivo: va al acta"},
            {"votando", "asunto, votaron, presentes: la votación abierta (lo manda el programa)"},
            {"no_entro", "votacion, error: la urna cerró y la asamblea no la aceptó (lo manda el programa)"},
            {"reintentar", "vuelve a anotar la votación que no entró; descartar: true la deja afuera, y queda en el acta"},
            {"cerrar", "termina la asamblea"},
            {"reabrir", "se terminó por error: sigue, y queda en el acta"},
            {"ensayo", "si: true antes de empezar, para probar; false: es la asamblea de verdad"},
            {"en_la_sala", "id, nombre: con qué nombre entró a la sala de video, para ver si se le corta"},
            {"conectados", "nombres: los que hay en la sala de video (lo manda el programa)"},
            {"pedido", "si: lo que contesta la persona en la ventana a lo que pidió el asistente"},
            {"quitar", "id"},
            {"todos_afuera", "termina el ensayo: borra llegadas y resultados; quedan la lista, los poderes, las reglas y los asuntos. En la asamblea de verdad no se puede"},
            {"reiniciar", "la usa el programa al repetir una asamblea en otro evento (evento_nuevo con «repetir:» o «repetir-lista:»)"},
            {"padron", "gente: la lista del padrón del evento (la manda el programa)"}};
}
} // namespace
Oficio acreditacion() { return {"acreditacion", vacio, aplicar, vista, rotulos, acciones, "", archivo, paraAfuera, noVuelve}; }
} // namespace ba::app::oficio
