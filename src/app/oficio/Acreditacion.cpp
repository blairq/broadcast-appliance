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
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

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

constexpr std::array<const char*, 9> kMayorias{
    "simple",           "absoluta",            "absoluta_miembros",     "dos_tercios_presentes", "dos_tercios_miembros",
    "tres_cuartos_presentes", "tres_cuartos_miembros", "unanimidad_presentes", "unanimidad_miembros"};

bool esMayoria(const std::string& s) { return std::find(kMayorias.begin(), kMayorias.end(), s) != kMayorias.end(); }

json vacio() {
    return {{"miembros", json::array()},
            // voto "" = por coeficiente si la planilla lo trae, si no por persona. quorum "" = como el voto.
            {"estatuto", {{"voto", ""}, {"quorum", ""}, {"deudor", ""}, {"mayoria", "simple"}}},
            {"maxPoderes", 0},
            {"primera", {{"hora", ""}, {"porcentaje", 50}, {"masUno", true}, {"cantidad", 0}}},
            {"segunda", {{"hora", ""}, {"porcentaje", 0}, {"masUno", false}, {"cantidad", 0}}},
            {"enSegunda", false},
            {"mesa", json::object()},
            {"constituida", nullptr},
            {"cerrada", nullptr},
            {"movimientos", json::array()},
            {"votando", nullptr}, // la que está abierta en la urna: {asunto, votaron, presentes}
            {"ensayoHastaMs", 0},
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
    q.necesario = entero(r, "porcentaje");
    const bool pasar = logico(r, "masUno"); // «la mitad más uno»: tiene que pasar el porcentaje, no solo llegar
    q.hay = q.presentes + q.representados > 0 && q.presentes + q.representados >= entero(r, "cantidad");
    bool primero = true;
    for (const Medida m : medidas(c.quorum)) {
        const Peso todos = c.suma(m, [&](const json& x) { return c.enLaBase(x); });
        const Peso hay = c.suma(m, [&](const json& x) { return c.enLaBase(x) && c.quienVota(x) != nullptr; });
        const Peso pide = todos * static_cast<Peso>(q.necesario);
        q.hay = q.hay && (pasar ? hay * 100 > pide : hay * 100 >= pide);
        const double p = todos > 0 ? aNumero(hay) * 100 / aNumero(todos) : 0;
        q.porcentaje = primero ? p : std::min(q.porcentaje, p); // con dos medidas, la que menos llega
        primero = false;
    }
    q.porcentaje = redondear(q.porcentaje);
    return q;
}
EstadoQuorum quorumDe(const json& d) { return quorumDe(Cuenta(d), logico(d, "enSegunda")); }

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

struct Votos {
    Peso si = 0, no = 0, presentes = 0, miembros = 0;
};

bool alcanza(const std::string& mayoria, const Votos& v) {
    if (v.si <= 0) return false;
    if (mayoria == "absoluta") return v.si * 2 > v.presentes;
    if (mayoria == "absoluta_miembros") return v.si * 2 > v.miembros;
    if (mayoria == "dos_tercios_presentes") return v.si * 3 >= v.presentes * 2;
    if (mayoria == "dos_tercios_miembros") return v.si * 3 >= v.miembros * 2;
    if (mayoria == "tres_cuartos_presentes") return v.si * 4 >= v.presentes * 3;
    if (mayoria == "tres_cuartos_miembros") return v.si * 4 >= v.miembros * 3;
    if (mayoria == "unanimidad_presentes") return v.si >= v.presentes;
    if (mayoria == "unanimidad_miembros") return v.si >= v.miembros;
    return v.si > v.no;
}

/// Una votación secreta por coeficiente con uno a cuatro votos en alguna opción: decir cuánto sumó
/// diría quién fue, porque los coeficientes los conocen todos por la liquidación. Deciden, no se muestran.
bool elPesoDelata(const json& v) {
    if (!logico(v, "secreta") || !logico(v, "ponderada")) return false;
    for (const json& o : v.value("resultado", json::array()))
        if (const int n = entero(o, "votos"); n > 0 && n < 5) return true;
    return false;
}

/// De una votación cerrada de la urna: qué se decidió y con qué cuentas.
/// Una propuesta lleva las opciones en este orden: a favor, en contra, abstención.
json evaluar(const std::string& mayoria, const std::string& voto, bool eleccion, const json& v) {
    const json opciones = v.value("resultado", json::array());
    const auto votos = [&](std::size_t i, bool peso) -> Peso {
        if (i >= opciones.size()) return 0;
        const double n = peso ? decimal(opciones[i], "peso") : decimal(opciones[i], "votos");
        return std::llround(n * static_cast<double>(kUno));
    };
    const bool pondera = logico(v, "ponderada");
    std::vector<bool> medir; // false = por cabeza (o unidad), true = por peso
    if (!pondera || voto == "doble") medir.push_back(false);
    if (pondera) medir.push_back(true);
    json r = json::object();
    if (eleccion) {
        const bool peso = medir.back();
        std::size_t mejor = 0;
        bool empate = false;
        for (std::size_t i = 1; i < opciones.size(); ++i) {
            if (votos(i, peso) > votos(mejor, peso))
                mejor = i, empate = false;
            else if (votos(i, peso) == votos(mejor, peso))
                empate = true;
        }
        const bool nadie = opciones.empty() || votos(mejor, peso) == 0;
        r["veredicto"] = nadie ? "sin_votos" : empate ? "empate" : "elegido";
        if (!nadie && !empate) r["elegido"] = texto(opciones[mejor], "opcion");
        return r;
    }
    bool si = !medir.empty(), empate = false;
    for (const bool peso : medir) {
        Votos t;
        t.si = votos(0, peso), t.no = votos(1, peso);
        t.presentes = std::llround(decimal(v, peso ? "presentesPeso" : "presentes") * static_cast<double>(kUno));
        t.miembros = std::llround(decimal(v, peso ? "podianPeso" : "podian") * static_cast<double>(kUno));
        si = si && alcanza(mayoria, t);
        empate = empate || (mayoria == "simple" && t.si == t.no && t.si > 0);
    }
    r["veredicto"] = si ? "aprobado" : empate ? "empate" : "rechazado";
    return r;
}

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
    k.titulos = k.nombre >= 0 && c.size() > 1;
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

/// Las filas con el mismo nombre son la misma persona con varias unidades (si no lo son, se
/// separan con «misma_persona»). El titular es la primera.
void agrupar(json& miembros) {
    std::map<std::string, std::string> primero;
    for (json& x : miembros) {
        if (logico(x, "separado")) continue;
        const auto [it, nuevo] = primero.emplace(aplanar(texto(x, "nombre")), texto(x, "id"));
        x["titular"] = nuevo ? "" : it->second;
    }
}

std::string cargar(json& d, const json& a) {
    const std::vector<std::string> ls = lineas(texto(a, "texto"));
    json n = logico(a, "sumar") ? d["miembros"] : json::array();
    const std::size_t antes = n.size();
    Columnas k;
    int numero = 0;
    for (const std::string& l : ls) {
        const std::vector<std::string> c = columnas(l);
        if (++numero == 1 && (k = columnasDe(c)).titulos) continue;
        if (!k.titulos) k = columnasDe(c), k.titulos = false;
        const auto dato = [&c](int i) { return i >= 0 && static_cast<std::size_t>(i) < c.size() ? c[static_cast<std::size_t>(i)] : std::string(); };
        const std::string nombre = dato(k.nombre), unidad = dato(k.unidad), coef = dato(k.coeficiente);
        if (nombre.empty()) continue;
        const double peso = coef.empty() ? 0 : decimal(coef);
        if (peso < 0)
            return llenar(traducir("oficio", "En la línea %1 el coeficiente «%2» no es un número. No cargué nada."),
                          {std::to_string(numero), coef});
        // El que ya estaba conserva su código, su poder y si llegó: se puede volver a pegar la
        // planilla corregida con la puerta abierta.
        json x = nullptr;
        for (const json& viejo : d["miembros"])
            if (aplanar(texto(viejo, "nombre")) == aplanar(nombre) && aplanar(texto(viejo, "unidad")) == aplanar(unidad)) x = viejo;
        if (x.is_null()) {
            json todos = d["miembros"];
            for (const json& y : n) todos.push_back(y);
            x = miembroNuevo(todos, nombre);
        } else if (porId(n, texto(x, "id")) != nullptr) {
            json* ya = porId(n, texto(x, "id"));
            if (k.coeficiente >= 0) (*ya)["coeficiente"] = peso;
            continue; // la misma fila dos veces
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
    if (n.empty() || (logico(a, "sumar") && n.size() == antes))
        return traducir("oficio", "Pegá la lista, una persona por línea: «1.º A; Marta García; 4,25».");
    agrupar(n);
    for (json& x : n) // un poder a alguien que ya no está en la lista no vale
        if (!texto(x, "apoderado").empty() && porId(n, texto(x, "apoderado")) == nullptr) x["apoderado"] = "";
    d["miembros"] = n;
    return {};
}

/// La lista de la puerta manda en el nombre, el código y quién está.
void tomarPadron(json& d, const json& gente) {
    std::set<std::string> estan;
    for (const json& g : gente) {
        const std::string id = texto(g, "id");
        json* x = porId(d["miembros"], id);
        if (id.empty() || (x == nullptr && !logico(g, "vota"))) continue;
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
        const bool llego = texto(g, "estado") == "llego";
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
        if (estan.count(texto(x, "id")) > 0) quedan.push_back(x);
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

std::string reglas(json& d, const json& a) {
    const auto elegir = [&](const char* clave, std::initializer_list<std::string_view> valen) {
        if (!a.contains(clave)) return true;
        const std::string v = texto(a, clave);
        if (std::find(valen.begin(), valen.end(), v) == valen.end()) return false;
        d["estatuto"][clave] = v;
        return true;
    };
    if (!elegir("voto", {"", "persona", "unidad", "coeficiente", "doble"}) || !elegir("quorum", {"", "persona", "unidad", "coeficiente", "doble"}) ||
        !elegir("deudor", {"", "vota", "cuenta", "fuera"}))
        return traducir("oficio", "Esa regla no existe.");
    if (a.contains("mayoria")) {
        if (!esMayoria(texto(a, "mayoria"))) return traducir("oficio", "Esa mayoría no existe.");
        d["estatuto"]["mayoria"] = texto(a, "mayoria");
    }
    if (a.contains("maxPoderes")) d["maxPoderes"] = std::clamp(entero(a, "maxPoderes"), 0, 1000);
    for (const char* k : {"primera", "segunda"})
        if (a.contains(k) && a[k].is_object()) {
            if (a[k].contains("hora")) d[k]["hora"] = texto(a[k], "hora");
            if (a[k].contains("porcentaje")) d[k]["porcentaje"] = std::clamp(entero(a[k], "porcentaje"), 0, 100);
            if (a[k].contains("cantidad")) d[k]["cantidad"] = std::clamp(entero(a[k], "cantidad"), 0, 100000);
            if (a[k].contains("masUno")) d[k]["masUno"] = logico(a[k], "masUno");
        }
    return {};
}

std::string constituir(json& d, const Momento& m) {
    if (!d["constituida"].is_null()) return traducir("oficio", "La asamblea ya está constituida.");
    const bool segunda = logico(d, "enSegunda");
    const EstadoQuorum q = quorumDe(d);
    if (!q.hay)
        return llenar(traducir("oficio", "Todavía no hay quórum: están %1 de %2 (%3 %)."),
                      {std::to_string(q.presentes + q.representados), std::to_string(q.total), json(q.porcentaje).dump()});
    d["constituida"] = {{"ms", m.ahoraMs},          {"hora", m.hora},      {"dia", m.dia},
                        {"segunda", segunda},       {"total", q.total},    {"presentes", q.presentes},
                        {"representados", q.representados}, {"porcentaje", q.porcentaje}, {"necesario", q.necesario}};
    return {};
}

std::string asunto(json& d, const json& a, const Momento& m) { // lo que se trata: antes se carga, después trae el resultado
    std::string e;
    if (a.contains("mayoria") && !texto(a, "mayoria").empty() && !esMayoria(texto(a, "mayoria")))
        return traducir("oficio", "Esa mayoría no existe.");
    json* x = nullptr;
    if (texto(a, "id").empty()) {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
        d["asuntos"].push_back({{"id", idNuevo(d["asuntos"], "a")}, {"titulo", ""}, {"texto", ""}, {"notas", ""}, {"tipo", "propuesta"},
                                {"mayoria", ""}, {"secreta", false}, {"opciones", json::array()}, {"estado", "pendiente"},
                                {"resultado", ""}, {"veredicto", ""}, {"votos", nullptr}, {"votacion", nullptr}, {"anteriores", json::array()}});
        x = &d["asuntos"].back();
    } else if (x = pedirPorId(d["asuntos"], a, e); x == nullptr) {
        return e;
    }
    copiarTextos(*x, a, {"titulo", "resultado", "texto", "notas", "mayoria"});
    if (const std::string t = texto(a, "tipo"); t == "propuesta" || t == "eleccion" || t == "informe") (*x)["tipo"] = t;
    if (a.contains("secreta")) (*x)["secreta"] = logico(a, "secreta");
    if (a.contains("opciones") && a["opciones"].is_array()) {
        json os = json::array();
        for (const json& o : a["opciones"])
            if (o.is_string() && !recortar(o.get<std::string>()).empty()) os.push_back(recortar(o.get<std::string>()));
        (*x)["opciones"] = os;
    }
    if (a.contains("si") || a.contains("no")) { // contado a mano (a mano alzada)
        (*x)["votadoMs"] = m.ahoraMs;
        (*x)["votos"] = {{"si", std::max(0, entero(a, "si"))},
                         {"no", std::max(0, entero(a, "no"))},
                         {"abstenciones", std::max(0, entero(a, "abstenciones"))}};
        const EstadoQuorum q = quorumDe(d);
        const json& v = (*x)["votos"];
        const Votos t{entero(v, "si") * kUno, entero(v, "no") * kUno, (q.presentes + q.representados) * kUno, q.total * kUno};
        const std::string may = texto(*x, "mayoria").empty() ? texto(d["estatuto"], "mayoria") : texto(*x, "mayoria");
        // Por peso no se puede saber contando manos: el resultado lo escribe quien preside.
        const std::string voto = Cuenta(d).voto;
        const bool sePuede = voto == "persona" || voto == "unidad";
        (*x)["veredicto"] = !sePuede ? "" : alcanza(may, t) ? "aprobado" : may == "simple" && t.si == t.no && t.si > 0 ? "empate" : "rechazado";
        (*x)["estado"] = "votado";
    } else if (!texto(a, "resultado").empty() && (*x)["estado"] == "pendiente") {
        (*x)["estado"] = "tratado";
    }
    return {};
}

/// La urna cerró: el resultado va a su asunto (el de `regla.asunto`; si no lo dice, uno nuevo).
std::string votacion(json& d, const json& a, const Momento& m) {
    const json v = a.value("votacion", json::object());
    d["votando"] = nullptr;
    if (!v.is_object() || texto(v, "modo") != "formal" || logico(v, "abierta") || !logico(v, "vinculante", true))
        return traducir("oficio", "Solo va al acta una votación formal ya cerrada.");
    if (largo(v, "desdeMs") > 0 && largo(v, "desdeMs") <= largo(d, "ensayoHastaMs")) return {}; // la del ensayo
    for (const json& x : d["asuntos"]) {
        if (x["votacion"].is_object() && largo(x["votacion"], "desdeMs") == largo(v, "desdeMs")) return {}; // ya estaba
        for (const json& y : x["anteriores"])
            if (largo(y, "desdeMs") == largo(v, "desdeMs")) return {};
    }
    const json r = v.value("regla", json::object());
    json* x = r.is_object() ? porId(d["asuntos"], texto(r, "asunto")) : nullptr;
    if (x == nullptr) {
        if (const std::string e = asunto(d, {{"titulo", texto(v, "pregunta").empty() ? "—" : texto(v, "pregunta")}}, m); !e.empty()) return e;
        x = &d["asuntos"].back();
    }
    if (r.is_object() && !texto(r, "tipo").empty()) (*x)["tipo"] = texto(r, "tipo");
    const bool eleccion = texto(*x, "tipo") == "eleccion";
    std::string may = r.is_object() ? texto(r, "mayoria") : std::string();
    if (!esMayoria(may)) may = texto(*x, "mayoria");
    if (!esMayoria(may)) may = texto(d["estatuto"], "mayoria");
    const std::string voto = r.is_object() && !texto(r, "voto").empty() ? texto(r, "voto") : Cuenta(d).voto;
    json guardada = v;
    guardada.erase("faltanVotar");
    guardada["mayoria"] = may, guardada["voto"] = voto;
    guardada["abrio"] = horaDe(largo(v, "desdeMs"), m), guardada["cerro"] = horaDe(largo(v, "hastaMs"), m);
    guardada["hayQuorum"] = quorumDe(d).hay;
    if ((*x)["votacion"].is_object()) (*x)["anteriores"].push_back((*x)["votacion"]);
    (*x)["votacion"] = guardada;
    (*x)["votadoMs"] = m.ahoraMs;
    (*x)["estado"] = "votado", (*x)["resultado"] = "", (*x)["mayoria"] = may;
    (*x)["secreta"] = logico(v, "secreta");
    const json res = evaluar(may, voto, eleccion, v);
    (*x)["veredicto"] = res["veredicto"], (*x)["elegido"] = texto(res, "elegido");
    (*x)["votos"] = nullptr;
    if (!eleccion) {
        const json os = v.value("resultado", json::array());
        const auto cuantos = [&](std::size_t i, const char* k) { return i < os.size() ? decimal(os[i], k) : 0.0; };
        (*x)["votos"] = {{"si", static_cast<int>(cuantos(0, "votos"))}, {"no", static_cast<int>(cuantos(1, "votos"))},
                         {"abstenciones", static_cast<int>(cuantos(2, "votos"))}};
        if (const double p = decimal(v, "podianPeso"); logico(v, "ponderada") && p > 0)
            (*x)["votos"]["porcentajes"] = {{"si", redondear(cuantos(0, "peso") * 100 / p)}, {"no", redondear(cuantos(1, "peso") * 100 / p)},
                                            {"abstenciones", redondear(cuantos(2, "peso") * 100 / p)}};
    }
    return {};
}

std::string aplicarUna(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "cargar") return cargar(d, a);
    if (accion == "padron") {
        tomarPadron(d, a.value("gente", json::array()));
        return {};
    }
    if (accion == "agregar") { // uno que no estaba en la lista; invitado: representa a otros y no vota por sí
        if (texto(a, "nombre").empty()) return traducir("oficio", "Falta el nombre.");
        json x = miembroNuevo(d["miembros"], texto(a, "nombre"));
        copiarTextos(x, a, {"unidad", "contacto"});
        x["coeficiente"] = decimal(a, "coeficiente");
        x["invitado"] = logico(a, "invitado");
        d["miembros"].push_back(x);
        return {};
    }
    if (accion == "corregir") {
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"nombre", "unidad", "contacto"});
        if (a.contains("coeficiente")) (*x)["coeficiente"] = decimal(a, "coeficiente");
        for (const char* k : {"debe", "invitado"})
            if (a.contains(k)) (*x)[k] = logico(a, k);
        return {};
    }
    if (accion == "llego" || accion == "se_fue") {
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        x = porId(d["miembros"], texto(Cuenta(d).persona(*x), "id"));
        if (accion == "llego") {
            if (presente(*x)) return {}; // en la puerta se marca de nuevo por las dudas: la hora es la primera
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
        json* x = pedirPorId(d["miembros"], a, e);
        if (x == nullptr) return e;
        const json* t = porId(d["miembros"], texto(a, "de"));
        if (!texto(a, "de").empty() && (t == nullptr || t == x || !texto(*t, "titular").empty()))
            return traducir("oficio", "Elegí a la persona que figura primero en la lista.");
        const std::string de = t == nullptr ? std::string() : texto(*t, "id"), id = texto(*x, "id");
        (*x)["titular"] = de, (*x)["separado"] = de.empty(), (*x)["apoderado"] = "";
        if (!de.empty()) {
            (*x)["presente"] = false;
            for (json& o : d["miembros"]) // lo que colgaba de esta fila pasa a la primera
                for (const char* k : {"titular", "apoderado"})
                    if (texto(o, k) == id) o[k] = texto(o, "id") == de ? "" : de;
        }
        return {};
    }
    if (accion == "reglas") return reglas(d, a);
    if (accion == "mesa") {
        copiarTextos(d["mesa"], a, {"entidad", "tipo", "lugar", "convocatoria", "preside", "secretaria", "firmantes", "observaciones"});
        return {};
    }
    if (accion == "convocatoria") {
        const std::string hora = texto(d["segunda"], "hora");
        if (logico(a, "segunda") && !hora.empty() && m.hora < hora)
            return llenar(traducir("oficio", "La segunda convocatoria es a las %1."), {hora});
        d["enSegunda"] = logico(a, "segunda");
        return {};
    }
    if (accion == "constituir") return constituir(d, m);
    if (accion == "cerrar") {
        if (d["constituida"].is_null()) return traducir("oficio", "La asamblea todavía no está constituida.");
        d["cerrada"] = {{"ms", m.ahoraMs}, {"hora", m.hora}};
        return {};
    }
    if (accion == "asunto") return asunto(d, a, m);
    if (accion == "mover") {
        if (pedirPorId(d["asuntos"], a, e) == nullptr) return e;
        mover(d["asuntos"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "tratar") { // este es el que se está tratando
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        for (json& o : d["asuntos"])
            if (texto(o, "estado") == "actual") o["estado"] = "tratado";
        (*x)["estado"] = "actual";
        return {};
    }
    if (accion == "votacion") return votacion(d, a, m);
    if (accion == "votando") { // cuántos van, nunca qué: eso no lo dice nadie hasta que cierra
        if (texto(a, "asunto").empty())
            d["votando"] = nullptr;
        else
            d["votando"] = {{"asunto", texto(a, "asunto")}, {"votaron", std::max(0, entero(a, "votaron"))}, {"presentes", std::max(0, entero(a, "presentes"))}};
        return {};
    }
    if (accion == "desempatar") {
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        if (texto(*x, "veredicto") != "empate") return traducir("oficio", "Ese asunto no está empatado.");
        if (texto(*x, "tipo") == "eleccion") {
            if (texto(a, "elegido").empty()) return traducir("oficio", "Falta decir quién queda.");
            (*x)["veredicto"] = "elegido", (*x)["elegido"] = texto(a, "elegido");
        } else {
            (*x)["veredicto"] = logico(a, "aFavor") ? "aprobado" : "rechazado";
        }
        (*x)["desempate"] = texto(a, "como");
        return {};
    }
    if (accion == "anular") { // la votación no vale: queda en el acta con el motivo, y se puede votar de nuevo
        json* x = pedirPorId(d["asuntos"], a, e);
        if (x == nullptr) return e;
        if (texto(a, "motivo").empty()) return traducir("oficio", "Escribí por qué se anula: va al acta.");
        if (!(*x)["votacion"].is_object()) return traducir("oficio", "Ese asunto no tiene ninguna votación.");
        json v = (*x)["votacion"];
        v["anulada"] = texto(a, "motivo");
        (*x)["anteriores"].push_back(v);
        (*x)["votacion"] = nullptr, (*x)["votos"] = nullptr, (*x)["veredicto"] = "", (*x)["resultado"] = "", (*x)["elegido"] = "";
        (*x)["estado"] = "pendiente";
        return {};
    }
    if (accion == "quitar") {
        const std::string id = texto(a, "id");
        if (const json* x = porId(d["asuntos"], id); x != nullptr) {
            if ((*x)["votacion"].is_object() || !(*x)["anteriores"].empty())
                return traducir("oficio", "Ese asunto ya se votó: se puede anular, pero no borrar.");
            quitarPorId(d["asuntos"], id);
            return {};
        }
        if (!quitarPorId(d["miembros"], id)) pedirPorId(d["miembros"], a, e);
        for (json& x : d["miembros"])
            for (const char* k : {"apoderado", "titular"})
                if (texto(x, k) == id) x[k] = "";
        return e;
    }
    if (accion == "todos_afuera") { // después del ensayo: la lista, las reglas y los asuntos quedan
        for (json& x : d["miembros"]) x["presente"] = false, x["como"] = "", x["llegoMs"] = 0, x["seFueMs"] = 0;
        for (json& x : d["asuntos"])
            x["estado"] = "pendiente", x["resultado"] = "", x["veredicto"] = "", x["elegido"] = "", x["votos"] = nullptr,
            x["votacion"] = nullptr, x["anteriores"] = json::array();
        d["enSegunda"] = false, d["constituida"] = nullptr, d["cerrada"] = nullptr, d["movimientos"] = json::array(), d["votando"] = nullptr;
        d["ensayoHastaMs"] = m.ahoraMs;
        return {};
    }
    return noConozco(accion);
}

/// Se marcó a otro: nunca llegó, y no queda como que entró y salió. Si ya se contó con su llegada
/// (se empezó o se votó), no se borra: se marca que se fue.
std::string noLlego(json& d, const json& a) {
    std::string e;
    json* x = pedirPorId(d["miembros"], a, e);
    if (x == nullptr) return e;
    x = porId(d["miembros"], texto(Cuenta(d).persona(*x), "id"));
    if (!presente(*x)) return {};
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
    if (accion == "se_fue" && logico(a, "error")) return noLlego(d, a);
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
        if (presente(x) && !estaba) {
            x["seFueMs"] = 0;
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
    if (v == "elegido")
        return conNombres ? llenar(traducirEvento("oficio", "Resultó elegido: %1"), {texto(x, "elegido")}) : traducirEvento("oficio", "Elección hecha");
    return texto(x, "estado") == "tratado" ? traducirEvento("oficio", "Tratado, sin votación") : std::string();
}

json avisos(const Cuenta& c, const EstadoQuorum& q) {
    json out = json::array();
    const auto decir = [&out](const char* que, const std::string& t) { out.push_back({{"que", que}, {"texto", t}}); };
    int sinCoeficiente = 0, deben = 0, repetidos = 0;
    double suma = 0;
    for (const json& x : c.d["miembros"]) {
        if (logico(x, "invitado")) continue;
        const double k = decimal(x, "coeficiente");
        sinCoeficiente += k > 0 ? 0 : 1, suma += k;
        deben += logico(x, "debe") ? 1 : 0;
        repetidos += texto(x, "titular").empty() ? 0 : 1;
    }
    const bool pesa = c.voto == "coeficiente" || c.voto == "doble" || c.quorum == "coeficiente" || c.quorum == "doble";
    if (pesa && sinCoeficiente > 0)
        decir("sin_coeficiente", llenar(traducir("oficio", "%1 no tienen coeficiente: no suman ni pueden votar."), {std::to_string(sinCoeficiente)}));
    const auto cerca = [&](double x) { return std::fabs(suma - x) <= x * 0.001; };
    if (pesa && suma > 0 && !cerca(100) && !cerca(1) && !cerca(1000))
        decir("suma", llenar(traducir("oficio", "Los coeficientes suman %1, no 100. Revisá la planilla."), {json(redondear(suma)).dump()}));
    if (deben > 0 && c.deudor.empty())
        decir("deben", llenar(traducir("oficio", "%1 deben y falta decir si votan: mientras tanto, votan."), {std::to_string(deben)}));
    if (repetidos > 0)
        decir("repetidos", llenar(traducir("oficio", "Hay unidades con el mismo dueño (%1): se toman como de una sola persona."),
                                  {std::to_string(repetidos)}));
    if (c.voto == "coeficiente" || c.voto == "doble")
        for (const json& x : c.d["asuntos"])
            if (logico(x, "secreta") && texto(x, "estado") != "votado") {
                decir("secreta", traducir("oficio", "Con voto secreto por coeficiente, si una opción saca menos de cinco votos no se dice cuánto sumó: se sabría quién votó."));
                break;
            }
    if (!c.d["constituida"].is_null() && c.d["cerrada"].is_null() && !q.hay)
        decir("sin_quorum", traducir("oficio", "Se perdió el quórum: fijate si pueden seguir votando."));
    return out;
}

/// Lo que toca ahora, para el botón principal de la ventana.
json siguiente(const json& d, const EstadoQuorum& q, bool tocaSegunda) {
    if (d["miembros"].empty()) return {{"que", "cargar"}};
    if (d["constituida"].is_null()) return {{"que", q.hay ? "constituir" : tocaSegunda ? "segunda" : "esperar"}};
    if (!d["cerrada"].is_null()) return {{"que", "acta"}};
    for (const json& x : d["asuntos"])
        if (texto(x, "estado") == "actual") return {{"que", texto(x, "tipo") == "informe" ? "tratado" : "votar"}, {"id", x["id"]}};
    for (const json& x : d["asuntos"])
        if (texto(x, "estado") == "pendiente") return {{"que", "tratar"}, {"id", x["id"]}};
    return {{"que", "cerrar"}};
}

std::string T(const char* s) { return traducirEvento("oficio", s); }
std::string T(const char* s, std::initializer_list<std::string> v) { return llenar(traducirEvento("oficio", s), v); }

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
        miembros.push_back(std::move(x));
    }
    json publicos = json::array(), privados = json::array();
    for (json x : d["asuntos"]) {
        const std::string may = texto(x, "mayoria").empty() ? texto(d["estatuto"], "mayoria") : texto(x, "mayoria");
        // De la votación salen los comprobantes, sin a quién son: con eso cada uno busca el suyo.
        const json& vot = x["votacion"];
        const bool reservado = vot.is_object() && elPesoDelata(vot);
        if (reservado && x["votos"].is_object()) x["votos"].erase("porcentajes");
        publicos.push_back({{"id", x["id"]}, {"titulo", x["titulo"]}, {"estado", x["estado"]}, {"veredicto", x["veredicto"]},
                            {"tipo", x["tipo"]}, {"secreta", logico(x, "secreta")}, {"aprueba", texto(x, "tipo") == "propuesta" ? mayoriaTexto(may) : std::string()},
                            {"resultado", resultadoTexto(x, false)}, {"votos", x["votos"]}, {"pesoReservado", reservado},
                            {"comprobantes", vot.is_object() ? vot.value("comprobantes", json::array()) : json::array()}});
        if (reservado) {
            for (json& o : x["votacion"]["resultado"]) o.erase("peso");
            x["votacion"]["pesoReservado"] = true;
        }
        const bool eleccion = texto(x, "tipo") == "eleccion";
        x["resultado"] = resultadoTexto(x, true);
        x["mayoria"] = may;
        if (!eleccion)
            x["opciones"] = {traducirEvento("oficio", "A favor"), traducirEvento("oficio", "En contra"), traducirEvento("oficio", "Abstención")};
        x["regla"] = {{"asunto", x["id"]}, {"mayoria", may}, {"tipo", x["tipo"]}, {"voto", c.voto}};
        privados.push_back(std::move(x));
    }
    const std::string hora2 = texto(d["segunda"], "hora");
    const bool tocaSegunda = !segunda && d["constituida"].is_null() && !q.hay && !hora2.empty() && m.hora >= hora2;
    json constituida = nullptr; // sin nada de más: es público
    if (!d["constituida"].is_null()) constituida = {{"hora", d["constituida"]["hora"]}, {"segunda", d["constituida"]["segunda"]}};
    return {{"total", q.total},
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
              {"constituida", d["constituida"]},
              {"cerrada", d["cerrada"]},
              {"avisos", avisos(c, q)},
              {"siguiente", siguiente(d, q, tocaSegunda)},
              {"urna", urna(c)}}}};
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
    if (x == nullptr) return {{"ocultar", "tablero-votacion"}};
    const bool propuesta = texto(*x, "tipo") != "eleccion";
    json t{{"asunto", (*x)["titulo"]}, {"mayoria", propuesta ? llenar(traducirEvento("oficio", "Para aprobar: %1"), {mayoriaTexto(texto(*x, "mayoria"))}) : std::string()},
           {"resultado", ""}, {"aprobado", ""}, {"afirmativos", ""}, {"negativos", ""}, {"abstenciones", ""}, {"opciones", ""}, {"votos", ""},
           {"votaron", abierto.empty() ? 0 : entero(votando, "votaron")}, {"habilitados", abierto.empty() ? 0 : entero(votando, "presentes")},
           {"temaVersion", texto(priv, "tema")}, {"colores", coloresDelTablero(texto(priv, "tema"))},
           {"textos", {{"votacion", traducirEvento("oficio", "Votación")}, {"si", traducirEvento("oficio", "A favor")}, {"no", traducirEvento("oficio", "En contra")},
                       {"abstencion", traducirEvento("oficio", "Abstenciones")}, {"votaron", traducirEvento("oficio", "Votaron %1 de %2")},
                       {"votos", traducirEvento("oficio", "%1 votos")}, {"decimal", T("1,5").substr(1, 1)}}}};
    if (abierto.empty()) {
        const json cerrada = (*x)["votacion"].is_object() ? (*x)["votacion"] : json::object(); // a mano alzada no hay urna
        const std::string veredicto = texto(*x, "veredicto");
        t["resultado"] = texto(*x, "resultado");
        t["aprobado"] = veredicto == "aprobado" ? "si" : veredicto == "rechazado" ? "no" : "";
        t["habilitados"] = entero(cerrada, "presentes"), t["votaron"] = entero(cerrada, "votaron");
        if (propuesta && !logico(cerrada, "ponderada") && (*x)["votos"].is_object())
            t["afirmativos"] = (*x)["votos"]["si"], t["negativos"] = (*x)["votos"]["no"], t["abstenciones"] = (*x)["votos"]["abstenciones"];
        else // con el peso, que es lo que decide; sin él si diría quién votó (elPesoDelata)
            t["opciones"] = cerrada.value("resultado", json::array());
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
           ".alto td{height:.9cm}"
           ".papelito{display:inline-block;vertical-align:top;box-sizing:border-box;width:8.2cm;height:3.6cm;padding:.35cm;border:1px dashed #777;"
           "font-size:9pt;overflow:hidden;break-inside:avoid}.papelito b{display:block;font-size:11pt;white-space:nowrap;overflow:hidden}"
           ".papelito span{display:block;font:bold 22pt monospace;letter-spacing:.12em;margin:.1cm 0}</style></head><body>\n" +
           cuerpo + "</body></html>\n";
}

std::string unaVotacion(const json& v, bool eleccion) {
    std::string o;
    const bool reservado = elPesoDelata(v), pesa = logico(v, "ponderada") && !reservado;
    if (!texto(v, "abrio").empty())
        o += p(T("Se abrió la votación a las %1 y se cerró a las %2.", {texto(v, "abrio"), texto(v, "cerro")}));
    o += p((logico(v, "secreta") ? T("Voto secreto") : T("Voto nominal")) + ", " + votoTexto(texto(v, "voto")) + "." +
           (eleccion ? std::string() : " " + T("Para aprobar: %1.", {mayoriaTexto(texto(v, "mayoria"))})));
    o += p(T("Votaron %1 de %2 que estaban presentes o representados, sobre %3 con derecho a voto.",
             {std::to_string(entero(v, "votaron")), std::to_string(entero(v, "presentes")), std::to_string(entero(v, "podian"))}));
    o += "<table><thead>" + (pesa ? fila({T("Opción"), T("Votos"), T("Coeficiente")}, "th") : fila({T("Opción"), T("Votos")}, "th")) + "</thead>\n";
    for (const json& r : v.value("resultado", json::array()))
        o += pesa ? fila({texto(r, "opcion"), std::to_string(entero(r, "votos")), num(decimal(r, "peso"))})
                  : fila({texto(r, "opcion"), std::to_string(entero(r, "votos"))});
    o += "</table>\n";
    if (reservado) o += p(T("Se decidió por coeficiente. No se escribe cuánto sumó cada opción porque, con tan pocos votos en una, se sabría quién votó."));
    if (!logico(v, "hayQuorum", true)) o += p(T("Al cerrar esta votación no había quórum."));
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
        o += "<p class=\"chico\">" + h(T("Comprobantes (cada votante puede buscar el suyo): %1", {l})) + "</p>\n";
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
    int n = 0;
    for (const json& x : d["asuntos"]) {
        o += "<h3>" + std::to_string(++n) + ". " + h(texto(x, "titulo")) + "</h3>\n" + p(texto(x, "texto")) + p(texto(x, "notas"));
        const bool eleccion = texto(x, "tipo") == "eleccion";
        for (const json& v : x.value("anteriores", json::array())) {
            o += p(texto(v, "anulada").empty() ? T("Votación anterior, reemplazada por la siguiente:") : T("Votación anulada. Motivo: %1", {texto(v, "anulada")}));
            o += unaVotacion(v, eleccion);
        }
        if (x["votacion"].is_object())
            o += unaVotacion(x["votacion"], eleccion);
        else if (x["votos"].is_object())
            o += p(T("A mano alzada: %1 a favor, %2 en contra, %3 abstenciones.",
                     {std::to_string(entero(x["votos"], "si")), std::to_string(entero(x["votos"], "no")), std::to_string(entero(x["votos"], "abstenciones"))}));
        if (x.contains("desempate")) o += p(T("Hubo empate y se resolvió así: %1.", {texto(x, "desempate").empty() ? T("lo decidió quien preside") : texto(x, "desempate")}));
        const std::string r = resultadoTexto(x, true);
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
    if (!texto(mesa, "observaciones").empty()) o += "<h2>" + h(T("Observaciones")) + "</h2>\n" + p(texto(mesa, "observaciones"));
    if (!d["cerrada"].is_null()) o += p(T("Sin más asuntos que tratar, la asamblea terminó a las %1.", {texto(d["cerrada"], "hora")}));
    std::vector<std::string> firman;
    firman.push_back(texto(mesa, "preside") + "\n" + T("Presidencia"));
    firman.push_back(texto(mesa, "secretaria") + "\n" + T("Secretaría"));
    for (const std::string& f : lineas(texto(mesa, "firmantes"))) firman.push_back(f);
    for (const std::string& f : firman) o += "<span class=\"firma\">" + h(f) + "</span>\n";
    return {{"nombre", "acta-" + dia + ".html"}, {"texto", pagina(titulo, o)}};
}

json asistencia(const json& d, const Momento& m) { // la planilla para firmar en la puerta, si se corta la luz
    const std::string titulo = T("Registro de asistencia");
    std::string o = "<h1>" + h(titulo) + "</h1>\n" + p(texto(d["mesa"], "entidad")) + "<table class=\"alto\"><thead>" +
                    fila({T("Unidad"), T("Nombre"), T("Coeficiente"), T("Representado por"), T("Firma")}, "th") + "</thead>\n";
    const Cuenta c(d);
    for (const json& x : d["miembros"]) {
        const json* a = c.apoderado(x);
        const double k = decimal(x, "coeficiente");
        o += fila({texto(x, "unidad"), texto(x, "nombre"), k > 0 ? num(k) : "", a != nullptr ? texto(*a, "nombre") : "", ""});
    }
    return {{"nombre", "asistencia-" + diaDe(d, m) + ".html"}, {"texto", pagina(titulo, o + "</table>\n")}};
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
        if (x["votos"].is_object())
            o += " (" + T("%1 a favor, %2 en contra, %3 abstenciones", {std::to_string(entero(x["votos"], "si")), std::to_string(entero(x["votos"], "no")),
                                                                      std::to_string(entero(x["votos"], "abstenciones"))}) + ")";
        o += "\n";
    }
    return {{"nombre", "resumen-" + diaDe(d, m) + ".txt"}, {"texto", o}};
}

json archivo(const json& d, const std::string& cual, const Momento& m) {
    if (d["miembros"].empty()) return nullptr;
    if (cual == "asistencia") return asistencia(d, m);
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
                       "fuera; mayoria; maxPoderes (0 = sin tope); primera y segunda: {hora, porcentaje, masUno, cantidad}"},
            {"mesa", "entidad, tipo, lugar, convocatoria, preside, secretaria, firmantes (uno por línea), observaciones: van al acta"},
            {"convocatoria", "segunda: true | false"},
            {"constituir", "deja asentado que hay quórum y a qué hora empezó"},
            {"asunto", "id (para cambiarlo), titulo, texto, notas, tipo: propuesta | eleccion | informe, mayoria, secreta, opciones "
                       "(de una elección), resultado; si, no, abstenciones si se contó a mano"},
            {"mover", "id de un asunto, lugares (negativo: antes)"},
            {"tratar", "id del asunto que empieza"},
            {"votacion", "votacion: la votación formal cerrada, como la devuelve votacion_recuento"},
            {"desempatar", "id, aFavor (o elegido, en una elección), como: quién y por qué regla"},
            {"anular", "id del asunto, motivo: va al acta"},
            {"votando", "asunto, votaron, presentes: la votación abierta (lo manda el programa)"},
            {"cerrar", "termina la asamblea"},
            {"quitar", "id"},
            {"todos_afuera", "después del ensayo: borra llegadas y resultados; quedan la lista, los poderes, las reglas y los asuntos"},
            {"padron", "gente: la lista del padrón del evento (la manda el programa)"}};
}
} // namespace
Oficio acreditacion() { return {"acreditacion", vacio, aplicar, vista, rotulos, acciones, "", archivo}; }
} // namespace ba::app::oficio
