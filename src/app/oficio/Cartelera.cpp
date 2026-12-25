// ============================================================================
// src/app/oficio/Cartelera.cpp — los carteles de un lugar (OurSigns): los precios, los avisos, los
// turnos, qué muestra cada tele y qué escena toca a cada hora
//
// Un precio se cambia acá y cambia en todas las teles y en la carta del celular. Lo que depende de la
// hora (la lista del desayuno, un precio programado, un aviso con fin) se guarda como dato y lo cumple
// cada tele con su reloj (versiones/senaletica/web/cartelera.js): así cambia a la hora aunque se corte
// la red. La vista aplica las mismas reglas para la ventana y los gráficos.
//
// Los precios son texto, como los escribe cada uno («$ 3.200», «€2.50», «3200»). Un aumento por
// porcentaje respeta esa forma; el que no se entiende («2x1», «consultar») no se toca y se avisa. Uno que
// salta a más del doble o a menos de la mitad (un cero de más) espera un sí en `dudas`.
//
// Se deshace por partes (`volver`): lo que cambió cada cosa queda en `atras`, con su nombre. Un turno, lo que
// llega de la planilla y lo que cuentan las teles no entran ahí.
//
// La planilla compartida (plugin «precios-planilla») manda todos sus renglones; acá se compara con lo último
// que mandó, se cambia solo lo que se tocó allá, y la ventana dice qué quedó distinto.
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

namespace ba::app::oficio {


namespace {

using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

constexpr std::int64_t kMinuto = 60 * 1000;
constexpr std::int64_t kDia = 24 * 60 * kMinuto;
constexpr std::size_t kUltimos = 6;
constexpr std::int64_t kDobleToque = 700;

json falla(const std::string& e) { return {{"ok", false}, {"error", e}}; }
std::int64_t numero(const json& j, const char* clave, std::int64_t sino = 0) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_number() ? it->get<std::int64_t>() : sino;
}
/// «HH:MM» en minutos, o -1.
int minutosDe(const std::string& hora) {
    int h = 0, m = 0;
    char sobra = 0;
    if (std::sscanf(hora.c_str(), "%2d:%2d%c", &h, &m, &sobra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}
bool diaValido(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    char sobra = 0;
    if (dia.size() != 10 || std::sscanf(dia.c_str(), "%4d-%2d-%2d%c", &a, &m, &d, &sobra) != 3 || a < 1970 || m < 1 || m > 12 || d < 1) return false;
    static constexpr int kDias[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool bisiesto = (a % 4 == 0 && a % 100 != 0) || a % 400 == 0;
    return d <= kDias[m - 1] + (m == 2 && bisiesto ? 1 : 0); // el 31 de febrero no existe, escrito como sea
}
/// Los días desde 1970 de una fecha (la cuenta de Howard Hinnant).
std::int64_t diaCivil(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    if (std::sscanf(dia.c_str(), "%4d-%2d-%2d", &a, &m, &d) != 3) return 0;
    a -= m <= 2 ? 1 : 0;
    const std::int64_t era = a / 400, y = a - era * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + y * 365 + y / 4 - y / 100 + n - 719468;
}
/// «AAAA-MM-DD» de los días desde 1970 (la cuenta de vuelta).
std::string fechaCivil(std::int64_t dias) {
    dias += 719468;
    const std::int64_t era = (dias >= 0 ? dias : dias - 146096) / 146097, doe = dias - era * 146097,
                       yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153,
                       mes = mp < 10 ? mp + 3 : mp - 9;
    char b[48];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", static_cast<int>(yoe + era * 400 + (mes <= 2 ? 1 : 0)), static_cast<int>(mes),
                  static_cast<int>(doy - (153 * mp + 2) / 5 + 1));
    return b;
}
/// En minúscula, sin tildes y con un solo espacio: así se comparan los nombres («CAFÉ» es «cafe»).
std::string clave(const std::string& s) {
    static constexpr std::string_view kLetras = "aaaaaaaceeeeiiiidnooooo ouuuuy  aaaaaaaceeeeiiiidnooooo ouuuuy y";
    std::string e;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            const auto x = static_cast<unsigned char>(s[i + 1]);
            if (x >= 0x80 && x <= 0xBF && kLetras[x - 0x80u] != ' ') {
                e += kLetras[x - 0x80u];
                ++i;
                continue;
            }
        }
        if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0) { // el espacio duro de una planilla
            if (!e.empty() && e.back() != ' ') e += ' ';
            ++i;
        } else if (std::isspace(c) != 0) {
            if (!e.empty() && e.back() != ' ') e += ' ';
        } else e += static_cast<char>(std::tolower(c));
    }
    if (!e.empty() && e.back() == ' ') e.pop_back();
    return e;
}
/// Un día como lo escribe la gente: «24/12», «mañana», «viernes», «2026-12-24». "" si viene vacío; nullopt si no se entiende.
std::optional<std::string> leerDia(const std::string& s, const Momento& m) {
    const std::string c = clave(s);
    if (c.empty()) return "";
    if (diaValido(c)) return c;
    const std::int64_t hoy = diaCivil(m.dia);
    if (c == "hoy" || c == "today") return m.dia;
    if (c == "manana" || c == "tomorrow") return fechaCivil(hoy + 1);
    if (c == "pasado manana" || c == "pasado") return fechaCivil(hoy + 2);
    static const std::vector<std::pair<std::string_view, std::string_view>> kDias{
        {"lunes", "monday"}, {"martes", "tuesday"}, {"miercoles", "wednesday"}, {"jueves", "thursday"}, {"viernes", "friday"}, {"sabado", "saturday"}, {"domingo", "sunday"}};
    for (std::size_t i = 0; i < kDias.size(); ++i)
        if (c == kDias[i].first || c == kDias[i].second) { // el que viene: dicho un viernes, «viernes» es el otro
            const int faltan = (static_cast<int>(i) + 1 - m.diaSemana + 7) % 7;
            return fechaCivil(hoy + (faltan == 0 ? 7 : faltan));
        }
    int d = 0, mes = 0, a = 0;
    char s1 = 0, s2 = 0, sobra = 0;
    const int n = std::sscanf(c.c_str(), "%2d%c%2d%c%4d%c", &d, &s1, &mes, &s2, &a, &sobra);
    const auto separa = [](char x) { return x == '/' || x == '-' || x == '.'; };
    if ((n != 3 && n != 5) || !separa(s1) || (n == 5 && !separa(s2))) return std::nullopt;
    // En inglés va primero el mes, salvo que no pueda ser.
    if ((ba::i18n::idiomaDelOperador().rfind("en", 0) == 0 && d <= 12) || mes > 12) std::swap(d, mes);
    if (n == 5 && a < 100) a += 2000;
    const auto armar = [&](int anio) {
        char b[48];
        std::snprintf(b, sizeof b, "%04d-%02d-%02d", anio, mes, d);
        return std::string(b);
    };
    const int este = std::atoi(m.dia.c_str());
    std::string f = armar(n == 5 ? a : este);
    // Sin año, uno que ya pasó es del año que viene.
    if (n == 3 && diaValido(f) && diaCivil(f) < hoy) f = armar(este + 1);
    if (!diaValido(f) || fechaCivil(diaCivil(f)) != f) return std::nullopt; // el 31 de febrero no existe
    return f;
}
/// Una hora como la escribe la gente: «8», «8.30», «20 hs», «8 pm». "" si viene vacía; nullopt si no se entiende.
std::optional<std::string> leerHora(const std::string& s) {
    std::string c;
    for (const char x : clave(s))
        if (x != ' ' && !(x == '.' && !c.empty() && std::isalpha(static_cast<unsigned char>(c.back())) != 0)) c += x;
    if (c.empty()) return "";
    std::size_t i = 0;
    const auto leer = [&]() {
        int n = -1;
        for (int k = 0; k < 2 && i < c.size() && std::isdigit(static_cast<unsigned char>(c[i])) != 0; ++k, ++i) n = std::max(n, 0) * 10 + (c[i] - '0');
        return n;
    };
    int h = leer(), min = 0;
    if (h < 0) return std::nullopt;
    if (i < c.size() && (c[i] == ':' || c[i] == '.' || (c[i] == 'h' && i + 1 < c.size() && std::isdigit(static_cast<unsigned char>(c[i + 1])) != 0))) {
        const std::size_t desde = ++i;
        min = leer();
        if (i - desde != 2) return std::nullopt;
    }
    const std::string resto = c.substr(i);
    if (resto == "am" || resto == "pm") {
        if (h < 1 || h > 12) return std::nullopt;
        h = h % 12 + (resto == "pm" ? 12 : 0);
    } else if (!resto.empty() && resto != "h" && resto != "hs" && resto != "hrs") return std::nullopt;
    if (h > 23 || min > 59) return std::nullopt;
    char b[32];
    std::snprintf(b, sizeof b, "%02d:%02d", h, min);
    return b;
}

/// La medianoche de un día. Sin la del evento, se cuenta desde la hora de la máquina.
std::int64_t medianoche(const std::string& dia, const Momento& m) {
    if (m.medianoche) return m.medianoche(dia);
    const std::int64_t hoy = m.ahoraMs - m.ahoraMs % kMinuto - std::max(0, minutosDe(m.hora)) * kMinuto;
    return hoy + (diaCivil(dia) - diaCivil(m.dia)) * kDia;
}
std::string otroDia(const std::string& dia, int cuantos) { return fechaCivil(diaCivil(dia) + cuantos); }
/// El instante de una hora del reloj del local. El día que cambia la hora (España, Chile, Estados Unidos) dura 23 o 25
/// horas: el cambio es de madrugada, así que desde las 3 la hora del reloj ya está corrida esa diferencia.
std::int64_t aLaHora(const std::string& dia, int minutos, const Momento& m) {
    const std::int64_t cero = medianoche(dia, m), largo = medianoche(otroDia(dia, 1), m) - cero;
    return cero + minutos * kMinuto + (minutos >= 3 * 60 ? largo - kDia : 0);
}
/// Cuándo empezó el día del local. No es a las 0: un bar sigue abierto, y ni lo agotado ni los turnos cambian con gente adentro.
std::int64_t jornadaMs(const json& d, const Momento& m) {
    const int e = std::max(0, minutosDe(texto(d["ajustes"], "diaEmpieza")));
    const std::int64_t hoy = aLaHora(m.dia, e, m);
    return m.ahoraMs < hoy ? aLaHora(otroDia(m.dia, -1), e, m) : hoy;
}
/// Cuándo empieza el día siguiente del local.
std::int64_t finDeJornadaMs(const json& d, const Momento& m) {
    const int e = std::max(0, minutosDe(texto(d["ajustes"], "diaEmpieza")));
    const std::int64_t hoy = aLaHora(m.dia, e, m);
    return m.ahoraMs < hoy ? hoy : aLaHora(otroDia(m.dia, 1), e, m);
}

/// El instante de un día (vacío = hoy) y una hora, o el error que dice cuál de los dos está mal.
struct Instante {
    std::int64_t ms = 0;
    std::string error;
};
Instante instante(const std::string& dia, const std::string& hora, const Momento& m) {
    const auto f = leerDia(dia, m);
    if (!f) return {0, llenar(traducir("oficio", "No entiendo el día «%1». Escribilo como 24/12 o mañana."), {dia})};
    const auto h = leerHora(hora);
    if (!h) return {0, llenar(traducir("oficio", "No entiendo la hora «%1». Escribila como 8 o 20:30."), {hora})};
    return {aLaHora(f->empty() ? m.dia : *f, std::max(0, minutosDe(*h)), m), ""};
}
/// Uno que todavía no llegó.
Instante futuro(const json& args, const Momento& m) {
    Instante x = instante(texto(args, "dia"), texto(args, "hora"), m);
    if (x.error.empty() && x.ms <= m.ahoraMs) x.error = traducir("oficio", "Ese día y esa hora ya pasaron.");
    return x;
}

// --- Los precios como texto -----------------------------------------------------

struct Precio {
    std::string antes, despues; ///< lo que rodea al número: «$ » y « /kg»
    char miles = 0, decimal = 0;
    int decimales = 0;
    std::int64_t centavos = 0;
};

/// El único número de un texto. nullopt si no hay, si hay más de uno («2x1») o si no se entiende.
std::optional<Precio> leerPrecio(const std::string& s) {
    const auto digito = [](char c) { return c >= '0' && c <= '9'; };
    const auto a = std::find_if(s.begin(), s.end(), digito);
    if (a == s.end()) return std::nullopt;
    auto b = a;
    while (b != s.end() && (digito(*b) || ((*b == '.' || *b == ',') && b + 1 != s.end() && digito(*(b + 1))))) ++b;
    if (std::find_if(b, s.end(), digito) != s.end()) return std::nullopt;
    Precio p;
    p.antes = std::string(s.begin(), a);
    p.despues = std::string(b, s.end());
    // Una hora no es un precio: «martes 19 h» no sube con un aumento.
    if (const auto h = p.despues.find_first_not_of(' '); h != std::string::npos && p.despues[h] == 'h') return std::nullopt;
    if (!p.antes.empty() && p.antes.back() == '-') return std::nullopt;
    std::string num(a, b);
    // El último separador es decimal si no deja tres cifras atrás: «3.200» son miles, «3.20» son centavos.
    const auto u = num.find_last_of(".,");
    if (u != std::string::npos) {
        const auto atras = num.size() - u - 1;
        const char c = num[u], otro = c == '.' ? ',' : '.';
        if (atras == 3 && num.find(otro) == std::string::npos) p.miles = c;
        else if (atras <= 2 && num.find(c) == u) {
            p.decimal = c;
            p.decimales = static_cast<int>(atras);
            if (num.find(otro) != std::string::npos) p.miles = otro;
        } else return std::nullopt;
    }
    std::int64_t entero = 0, resto = 0;
    int cifras = 0;
    for (std::size_t i = 0; i < num.size(); ++i) {
        if (!digito(num[i])) continue;
        if (++cifras > 12) return std::nullopt;
        if (p.decimales > 0 && i > u) resto = resto * 10 + (num[i] - '0');
        else entero = entero * 10 + (num[i] - '0');
    }
    if (p.decimales == 1) resto *= 10;
    p.centavos = entero * 100 + resto;
    return p;
}
std::string escribirPrecio(const Precio& p, std::int64_t centavos) {
    std::string e = std::to_string(centavos / 100);
    // Sin separador a la vista («900») no se sabe cuál usa: se queda sin él.
    if (p.miles != 0)
        for (int i = static_cast<int>(e.size()) - 3; i > 0; i -= 3) e.insert(static_cast<std::size_t>(i), 1, p.miles);
    if (p.decimales > 0) {
        char b[8];
        std::snprintf(b, sizeof b, "%02d", static_cast<int>(centavos % 100));
        e += p.decimal + std::string(b);
    }
    return p.antes + e + p.despues;
}
/// Quien atiende escribe «3500» en el teléfono: sale «$ 3.500», como los demás precios. Un texto que ya
/// trae su signo, o que no es un precio («2x1»), queda como se escribió. `como`: el que tenía, o uno de la lista.
std::string conLaForma(const std::string& nuevo, const std::string& como, char miles) {
    auto n = leerPrecio(nuevo);
    const auto c = leerPrecio(como);
    if (!n || !c || !n->antes.empty() || !n->despues.empty()) return nuevo;
    // «3.5» en una lista con centavos es 3,50: el punto del teclado del teléfono vale por el separador de la lista. Y
    // «3,200.00» de una planilla en inglés, en una lista de «$ 3.200», es «$ 3.200»: los separadores son los de acá.
    n->antes = c->antes;
    n->despues = c->despues;
    if (c->decimales == 0 && n->decimales > 0 && n->centavos % 100 == 0 && n->miles != 0 && c->miles != 0) n->decimales = 0, n->decimal = 0;
    if (c->miles != 0 && (n->decimales == 0 || n->decimal != c->miles)) n->miles = c->miles;
    else if (n->miles == 0) n->miles = c->miles != 0 ? c->miles : miles;
    if (c->decimales > 0 || n->decimales > 0) {
        n->decimales = 2;
        if (c->decimal != 0) n->decimal = c->decimal;
        else if (n->decimal == 0) n->decimal = ',';
        if (n->miles == n->decimal) n->miles = n->decimal == ',' ? '.' : ',';
    }
    return escribirPrecio(*n, n->centavos);
}

/// Los centavos a los que ya van redondeados estos precios: «$ 3.200» y «$ 900» van de a 50; «$3.20», de a 0,05.
/// Nunca más que la décima parte del más barato, así un aumento chico no se pierde.
std::int64_t pasoDeSiempre(const std::vector<std::int64_t>& precios) {
    if (precios.empty()) return 1;
    const auto barato = *std::min_element(precios.begin(), precios.end());
    for (std::int64_t paso : {100000, 50000, 10000, 5000, 1000, 500, 100, 50, 10, 5})
        if (paso * 10 <= barato && std::all_of(precios.begin(), precios.end(), [&](std::int64_t c) { return c % paso == 0; })) return paso;
    return 1;
}
/// ¿Salta a más del doble o a menos de la mitad? Así se ve un cero de más o de menos.
bool saltoGrande(const std::string& antes, const std::string& ahora) {
    const auto a = leerPrecio(antes), b = leerPrecio(ahora);
    return a && b && a->centavos > 0 && b->centavos > 0 && (b->centavos > a->centavos * 2 || b->centavos * 2 < a->centavos);
}
/// El precio con el porcentaje, redondeado al múltiplo de `paso` centavos más cercano (nunca a cero).
std::int64_t ajustado(std::int64_t centavos, double porcentaje, std::int64_t paso) {
    const double x = static_cast<double>(centavos) * (100.0 + porcentaje) / 100.0;
    return std::max<std::int64_t>(paso, std::llround(x / static_cast<double>(paso)) * paso);
}

// --- Lo guardado ------------------------------------------------------------------

json itemNuevo() {
    return {{"id", ""}, {"nombre", ""}, {"detalle", ""}, {"precio", ""}, {"precioAntes", ""}, {"destacado", false},
            {"agotado", false}, {"agotadoHastaMs", 0}, {"proximo", nullptr}};
}
json listaNueva() { return {{"id", ""}, {"titulo", ""}, {"horario", nullptr}, {"desdeMs", 0}, {"hastaMs", 0}, {"items", json::array()}}; }
json pantallaNueva() {
    return {{"id", ""},     {"nombre", ""},       {"muestra", "listas"}, {"listas", json::array()}, {"vivo", ""},   {"vivoDesdeMs", 0}, {"vivoHastaMs", 0},
            {"segundos", 12}, {"fotos", json::array()}, {"letra", "grande"},   {"voz", false},            {"cifras", false}, {"turno", false},    {"pruebaMs", 0}, {"monitor", ""}};
}
json ajustesDeFabrica() { return {{"diaEmpieza", "05:00"}, {"turnosHasta", 999}}; }
json turnoVacio() {
    return {{"numero", ""}, {"puesto", ""}, {"llamadoMs", 0}, {"ultimos", json::array()}, {"cuentas", json::object()}};
}

json conTodo(json nuevo, const json& de) {
    if (de.is_object()) nuevo.update(de);
    return nuevo;
}

/// Lo guardado con todas sus claves, y con lo que ya se cumplió puesto en su lugar.
json base(const json& datos, const Momento& m) {
    json d = datos.is_object() ? datos : json::object();
    for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios", "dudas", "atras", "locales"})
        if (!d.contains(k) || !d[k].is_array()) d[k] = json::array();
    for (const auto& [k, v] : {std::pair{"prueba", json(nullptr)}, std::pair{"programacion", json(false)}, std::pair{"planilla", json(nullptr)}})
        if (!d.contains(k)) d[k] = v;
    if (!d.contains("teles") || !d["teles"].is_object()) d["teles"] = json::object();
    d["lugar"] = conTodo({{"id", ""}, {"nombre", ""}}, d.value("lugar", json()));
    d["ajustes"] = conTodo(ajustesDeFabrica(), d.value("ajustes", json()));
    d["turno"] = conTodo(turnoVacio(), d.value("turno", json()));
    for (json& p : d["puestos"]) p = conTodo({{"id", ""}, {"nombre", ""}, {"serie", ""}}, p);
    for (json& a : d["avisos"]) a = conTodo({{"id", ""}, {"texto", ""}, {"desdeMs", 0}, {"hastaMs", 0}, {"urgente", false}}, a);
    for (json& p : d["pantallas"])
        p = conTodo(pantallaNueva(), p);
    for (json& l : d["listas"]) {
        l = conTodo(listaNueva(), l);
        for (json& i : l["items"]) {
            i = conTodo(itemNuevo(), i);
            if (i["proximo"].is_object() && numero(i["proximo"], "desdeMs") <= m.ahoraMs) {
                i["precio"] = texto(i["proximo"], "precio");
                i["precioAntes"] = "";
                i["proximo"] = nullptr;
            }
            if (numero(i, "agotadoHastaMs") > 0 && numero(i, "agotadoHastaMs") <= m.ahoraMs) {
                i["agotado"] = false;
                i["agotadoHastaMs"] = 0;
            }
        }
    }
    return d;
}

json deshacible(const json& d);

/// Un id que no se usó nunca en este lugar: el de una tele quitada no pasa a la próxima que se agrega, porque el televisor
/// que quedó prendido con «?p=p3» empezaría a mostrar lo de la nueva. `ids` guarda el mayor dado de cada letra.
std::string idLibre(json& d, char letra) {
    if (!d.contains("ids") || !d["ids"].is_object()) d["ids"] = json::object();
    const std::string suya(1, letra);
    int mayor = static_cast<int>(numero(d["ids"], suya.c_str()));
    const auto mirar = [&](const json& x) {
        const std::string id = texto(x, "id");
        int n = 0;
        if (!id.empty() && id[0] == letra && std::sscanf(id.c_str() + 1, "%d", &n) == 1) mayor = std::max(mayor, n);
    };
    for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios"})
        for (const json& x : d[k]) {
            mirar(x);
            if (x.contains("items"))
                for (const json& i : x["items"]) mirar(i);
        }
    d["ids"][suya] = mayor + 1;
    return letra + std::to_string(mayor + 1);
}

/// Por id o, si es uno solo, por nombre: el asistente y la persona dicen «la medialuna».
json* buscar(json& lista, const std::string& cual, const char* nombre) {
    json* hallado = nullptr;
    int cuantos = 0;
    const std::string c = clave(cual);
    for (json& x : lista) {
        if (texto(x, "id") == cual) return &x;
        if (!c.empty() && clave(texto(x, nombre)) == c) hallado = &x, ++cuantos;
    }
    return cuantos == 1 ? hallado : nullptr;
}
json* buscarItem(json& d, const std::string& cual) {
    json* hallado = nullptr;
    int cuantos = 0;
    const std::string c = clave(cual);
    for (json& l : d["listas"])
        for (json& i : l["items"]) {
            if (texto(i, "id") == cual) return &i;
            if (!c.empty() && clave(texto(i, "nombre")) == c) hallado = &i, ++cuantos;
        }
    return cuantos == 1 ? hallado : nullptr;
}

/// El precio escrito con la forma del que tenía o, si es nuevo, la de sus vecinos.
std::string precioParecido(const json& d, const json& item, const std::string& nuevo) {
    std::string como = leerPrecio(texto(item, "precio")) ? texto(item, "precio") : "";
    char miles = 0;
    for (const json& l : d["listas"])
        for (const json& i : l["items"]) {
            const auto p = leerPrecio(texto(i, "precio"));
            if (!p) continue;
            if (como.empty()) como = texto(i, "precio");
            if (miles == 0) miles = p->miles;
        }
    return conLaForma(nuevo, como, miles);
}

std::string noEsta(const std::string& cual) { return llenar(traducir("oficio", "No encontré «%1», o hay más de uno con ese nombre."), {cual}); }

bool vigente(const json& horario, int dia, int min) {
    if (!horario.is_object()) return true;
    const json dias = horario.value("dias", json::array());
    const auto va = [&](int d) { return dias.empty() || std::find(dias.begin(), dias.end(), json(d)) != dias.end(); };
    const int desde = minutosDe(texto(horario, "desde")), hasta = minutosDe(texto(horario, "hasta"));
    if (desde < 0 || hasta < 0 || desde == hasta) return va(dia);
    if (desde < hasta) return va(dia) && min >= desde && min < hasta;
    return (va(dia) && min >= desde) || (va(dia == 1 ? 7 : dia - 1) && min < hasta);
}

/// ¿Está en su fecha? Sin fechas, siempre.
bool enFecha(const json& x, std::int64_t ahora, const char* desde = "desdeMs", const char* hasta = "hastaMs") {
    return ahora >= numero(x, desde) && (numero(x, hasta) == 0 || ahora < numero(x, hasta));
}

/// Pone `en` con el día y la hora que vengan en `args`; vacíos, sin fecha. Un «hasta» con día y sin hora vale ese día entero.
std::string ponerInstante(json& x, const char* en, const json& args, const char* dia, const char* hora, bool diaEntero, const Momento& m) {
    if (!args.contains(dia) && !args.contains(hora)) return "";
    if (texto(args, dia).empty() && texto(args, hora).empty()) return x[en] = 0, "";
    // «Hasta el 25» sin hora: hasta que empieza el 26.
    const bool entero = diaEntero && texto(args, hora).empty();
    const Instante i = entero ? instante(texto(args, dia), "", m) : instante(texto(args, dia), texto(args, hora), m);
    if (i.error.empty()) x[en] = entero ? medianoche(otroDia(*leerDia(texto(args, dia), m), 1), m) : i.ms;
    return i.error;
}

/// Deja un horario limpio. "" o el error.
std::string ponerHorario(json& l, const json& h) {
    if (h.is_null()) return l["horario"] = nullptr, "";
    if (!h.is_object()) return traducir("oficio", "El horario va con días, desde y hasta.");
    const auto d1 = leerHora(texto(h, "desde")), h1 = leerHora(texto(h, "hasta"));
    if (!d1 || !h1) return llenar(traducir("oficio", "No entiendo la hora «%1». Escribila como 8 o 20:30."), {texto(h, d1 ? "hasta" : "desde")});
    const std::string &desde = *d1, &hasta = *h1;
    if (desde.empty() != hasta.empty()) return traducir("oficio", "Van las dos horas: desde y hasta.");
    if (!desde.empty() && desde == hasta) return traducir("oficio", "El horario empieza y termina a la misma hora.");
    std::set<int> dias;
    for (const json& x : h.value("dias", json::array())) {
        if (!x.is_number_integer() || x.get<int>() < 1 || x.get<int>() > 7) return traducir("oficio", "Los días van de 1 (lunes) a 7 (domingo).");
        dias.insert(x.get<int>());
    }
    if (dias.size() == 7) dias.clear();
    l["horario"] = desde.empty() && dias.empty() ? json(nullptr) : json{{"dias", dias}, {"desde", desde}, {"hasta", hasta}};
    return "";
}

void escribirTextos(json& en, const json& args, std::initializer_list<const char*> claves) {
    for (const char* k : claves)
        if (args.contains(k)) en[k] = texto(args, k);
}

// --- Los turnos ---------------------------------------------------------------------

/// «A 45» → {"A", 45}. Lo que no tenga un número al final, o parezca un nombre, no.
std::optional<std::pair<std::string, int>> leerTurno(const std::string& s) {
    std::size_t i = s.size();
    while (i > 0 && std::isdigit(static_cast<unsigned char>(s[i - 1])) != 0) --i;
    const std::string serie = recortar(s.substr(0, i));
    if (i == s.size() || s.size() - i > 4 || serie.size() > 3) return std::nullopt;
    return std::pair{serie, std::stoi(s.substr(i))};
}
/// Un rollo de papel va de 00 a 99, con dos cifras.
std::string escribirTurno(const std::string& serie, int n, int hasta) {
    const std::string x = (hasta == 99 && n < 10 ? "0" : "") + std::to_string(n);
    return serie.empty() ? x : serie + " " + x;
}

// Lo que pasó hoy con los turnos queda en `historial` (el más nuevo primero): cada llamado con su puesto, su instante y
// la cuenta de su serie antes y después. Así cada puesto repite y deshace lo suyo, deshacer deja la cuenta exacta de
// antes (sin restar uno), y la tele anuncia cada llamado por su instante. `numero`, `puesto`, `llamadoMs` y `ultimos`
// salen de ahí, para la tele y la ventana.
constexpr std::size_t kHistorial = 40;

void rehacer(json& t) {
    const json& h = t["historial"];
    json ultimos = json::array();
    std::set<std::string> vistos;
    for (std::size_t n = 0; n < h.size(); ++n) {
        const std::string clave = texto(h[n], "numero") + "\t" + texto(h[n], "puesto");
        if (!vistos.insert(clave).second || n == 0) continue; // una vez cada uno: «Llamar otra vez» no lo repite en la lista
        if (ultimos.size() < kUltimos) ultimos.push_back({{"numero", h[n]["numero"]}, {"puesto", h[n]["puesto"]}, {"llamadoMs", h[n]["ms"]}});
    }
    t["numero"] = h.empty() ? json("") : h[0]["numero"];
    t["puesto"] = h.empty() ? json("") : h[0]["puesto"];
    t["llamadoMs"] = h.empty() ? json(0) : h[0]["ms"];
    t["ultimos"] = ultimos;
}

/// Lo guardado antes de que hubiera historial: el último y los de antes, sin cuentas.
void historialViejo(json& t) {
    if (t.contains("historial") && t["historial"].is_array()) return;
    json h = json::array();
    if (!texto(t, "numero").empty()) {
        h.push_back({{"numero", t["numero"]}, {"puesto", t["puesto"]}, {"ms", numero(t, "llamadoMs")}});
        for (const json& u : t.value("ultimos", json::array()))
            if (u.is_object()) h.push_back({{"numero", u.value("numero", json(""))}, {"puesto", u.value("puesto", json(""))}, {"ms", numero(u, "llamadoMs")}});
    }
    t["historial"] = h;
}

void anotar(json& t, json llamado) {
    json& h = t["historial"];
    h.insert(h.begin(), std::move(llamado));
    if (h.size() > kHistorial) h.erase(h.begin() + kHistorial, h.end());
    rehacer(t);
}

json turnos(json d, const std::string& accion, const json& args, const Momento& m) {
    json& t = d["turno"];
    historialViejo(t);
    // Cada día empieza de cero: el de ayer no se llama hoy.
    const std::int64_t tocado = std::max(numero(t, "llamadoMs"), numero(t, "tocadoMs"));
    if (tocado > 0 && tocado < jornadaMs(d, m)) t = turnoVacio(), t["historial"] = json::array();
    t["tocadoMs"] = m.ahoraMs;
    const int hasta = static_cast<int>(numero(d["ajustes"], "turnosHasta", 999));
    std::string puesto = texto(args, "puesto"), serie;
    if (!puesto.empty()) {
        if (json* p = buscar(d["puestos"], puesto, "nombre")) {
            puesto = texto(*p, "nombre");
            serie = texto(*p, "serie");
        } else if (!d["puestos"].empty()) return falla(noEsta(puesto));
    }
    json& h = t["historial"];
    const std::int64_t ahora = std::max(m.ahoraMs, h.empty() ? 0 : numero(h[0], "ms") + 1); // dos llamados nunca en el mismo instante
    const auto cuenta = [&](const std::string& s) { return t["cuentas"].contains(s) ? t["cuentas"][s] : json(nullptr); };
    if (accion == "turno_siguiente") {
        if (puesto.empty() && d["puestos"].size() == 1) puesto = texto(d["puestos"][0], "nombre"), serie = texto(d["puestos"][0], "serie");
        if (puesto.empty() && !d["puestos"].empty()) return falla(traducir("oficio", "Decí a qué lugar tiene que ir."));
        // Un doble toque no saltea a una persona.
        if (!h.empty() && texto(h[0], "puesto") == puesto && !logico(h[0], "repite") && m.ahoraMs - numero(h[0], "ms") < kDobleToque) return {{"ok", true}, {"datos", d}};
        const json antes = cuenta(serie);
        const int n = static_cast<int>(numero(t["cuentas"], serie.c_str())) + 1;
        const int queda = n <= hasta ? n : hasta == 99 ? 0 : 1; // el rollo de dos cifras vuelve a 00
        t["cuentas"][serie] = queda;
        anotar(t, {{"numero", escribirTurno(serie, queda, hasta)}, {"puesto", puesto}, {"ms", ahora}, {"serie", serie}, {"antes", antes}, {"despues", queda}});
    } else if (accion == "turno_poner") {
        const auto x = leerTurno(texto(args, "numero"));
        if (!x) return falla(traducir("oficio", "El turno es un número, solo o con una letra: 45 o A 45. En pantalla no van nombres."));
        if (x->second > hasta) return falla(llenar(traducir("oficio", "Los números de los turnos llegan hasta %1."), {std::to_string(hasta)}));
        if (puesto.empty() && d["puestos"].size() == 1) puesto = texto(d["puestos"][0], "nombre");
        if (puesto.empty()) puesto = texto(t, "puesto");
        // Llamar un número suelto (uno que se salteó y volvió, o uno mal escrito) no mueve la cola: después sigue el que
        // iba. La mueve si se pide, o si es el primero del día de esa serie: «hoy arrancamos en el 45».
        json llamado{{"numero", escribirTurno(x->first, x->second, hasta)}, {"puesto", puesto}, {"ms", ahora}, {"serie", x->first}};
        if (logico(args, "seguir") || !t["cuentas"].contains(x->first)) {
            llamado["antes"] = cuenta(x->first);
            llamado["despues"] = x->second;
            t["cuentas"][x->first] = x->second;
        }
        anotar(t, std::move(llamado));
    } else if (accion == "turno_repetir" || accion == "turno_anterior") {
        // Cada puesto repite y deshace lo suyo. Sin decir cuál: el único, o el que llamó hoy si fue uno solo.
        if (puesto.empty()) {
            std::set<std::string> llamaron;
            for (const json& x : h) llamaron.insert(texto(x, "puesto"));
            if (d["puestos"].size() > 1 && llamaron.size() > 1) return falla(traducir("oficio", "Decí de qué lugar."));
        }
        const bool repetir = accion == "turno_repetir";
        std::size_t k = 0;
        while (k < h.size() && ((!puesto.empty() && texto(h[k], "puesto") != puesto) || (!repetir && logico(h[k], "repite")))) ++k;
        if (k == h.size())
            return falla(repetir ? traducir("oficio", "Todavía no se llamó ningún turno.") : traducir("oficio", "No hay un turno anterior."));
        const json x = h[k];
        if (repetir) {
            anotar(t, {{"numero", x["numero"]}, {"puesto", x["puesto"]}, {"ms", ahora}, {"serie", x.value("serie", json(""))}, {"repite", true}});
        } else {
            // Fue un llamado de más: la cuenta de su serie vuelve a la de antes, si nadie llamó otro de esa serie después.
            if (x.contains("despues")) {
                const std::string s = texto(x, "serie");
                if (t["cuentas"].contains(s) && t["cuentas"][s] == x["despues"]) {
                    if (x["antes"].is_null()) t["cuentas"].erase(s);
                    else t["cuentas"][s] = x["antes"];
                }
            } else if (const auto y = leerTurno(texto(x, "numero")); y && numero(t["cuentas"], y->first.c_str()) == y->second)
                t["cuentas"][y->first] = std::max(0, y->second - 1); // uno guardado antes del historial
            // Se va ese llamado y sus «otra vez». Nada suena: los que quedan ya se anunciaron.
            for (std::size_t n = k + 1; n-- > 0;)
                if (n == k || (texto(h[n], "numero") == texto(x, "numero") && texto(h[n], "puesto") == texto(x, "puesto"))) h.erase(n);
            rehacer(t);
        }
    } else { // turnos_reiniciar
        t = turnoVacio();
        t["historial"] = json::array();
        t["tocadoMs"] = m.ahoraMs;
    }
    return {{"ok", true}, {"datos", d}};
}

// --- Pegar una lista ------------------------------------------------------------------

struct Renglon {
    std::string nombre, detalle, precio;
};
/// Un renglón de una planilla o de un mensaje: «Café con leche ... $ 3.200». El precio es lo último que lo parece.
Renglon partirRenglon(const std::string& r) {
    // De una planilla: la primera columna es el nombre, la última el precio y lo del medio, el detalle.
    for (const char sep : {'\t', '|', ';'}) {
        if (r.find(sep) == std::string::npos) continue;
        std::vector<std::string> columnas;
        for (std::size_t a = 0; a <= r.size();) {
            const auto b = std::min(r.find(sep, a), r.size());
            if (const std::string c = recortar(r.substr(a, b - a)); !c.empty()) columnas.push_back(c);
            a = b + 1;
        }
        if (columnas.empty()) return {};
        Renglon x{columnas.front(), "", columnas.size() > 1 ? columnas.back() : ""};
        for (std::size_t k = 1; k + 1 < columnas.size(); ++k) x.detalle += (k > 1 ? ", " : "") + columnas[k];
        return x;
    }
    // Un horario al final, para una agenda: «Yoga 18:00».
    if (const auto e = r.find_last_of(' '); e != std::string::npos && minutosDe(r.substr(e + 1)) >= 0)
        return {recortar(r.substr(0, e)), "", r.substr(e + 1)};
    std::size_t i = r.size();
    while (i > 0 && (std::isdigit(static_cast<unsigned char>(r[i - 1])) != 0 || r[i - 1] == '.' || r[i - 1] == ',')) --i;
    if (i == r.size()) return {recortar(r), "", ""};
    std::size_t j = i;
    while (j > 0 && r[j - 1] == ' ') --j;
    bool signo = false;
    for (const std::string_view s : {std::string_view("US$"), std::string_view("€"), std::string_view("$")})
        if (j >= s.size() && std::string_view(r).substr(j - s.size(), s.size()) == s) {
            j -= s.size();
            signo = true;
            break;
        }
    if (!signo) j = i;
    // Sin signo, un número corto es parte del nombre: «Combo 2», «Pizza para 4».
    if (!signo && r.size() - i < 3) return {recortar(r), "", ""};
    std::string nombre = r.substr(0, j);
    const auto fin = nombre.find_last_not_of(" .:-_");
    return {fin == std::string::npos ? "" : recortar(nombre.substr(0, fin + 1)), "", recortar(r.substr(j))};
}

/// Un precio que llega para un producto que ya estaba. Si salta demasiado, no sale: espera un sí en `dudas`.
void ponerPrecio(json& d, json& i, const std::string& precio, bool seguro, const char* de, std::int64_t desdeMs = 0) {
    json& dudas = d["dudas"];
    for (std::size_t n = dudas.size(); n-- > 0;)
        if (dudas[n]["id"] == i["id"]) dudas.erase(n);
    if (!seguro && saltoGrande(texto(i, "precio"), precio)) {
        dudas.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"antes", i["precio"]}, {"ahora", precio}, {"de", de}, {"desdeMs", desdeMs}});
        return;
    }
    if (desdeMs > 0) {
        i["proximo"] = {{"precio", precio}, {"desdeMs", desdeMs}};
        return;
    }
    // Un cambio para ya no cancela el que está programado: el aumento de mañana a las 8 sigue en pie.
    i["precio"] = precio;
    i["precioAntes"] = "";
}

/// La lista donde va un renglón que no dice cuál: la única que hay, o «Carta».
json* listaSuelta(json& d) {
    if (d["listas"].size() == 1) return &d["listas"][0];
    const std::string t = traducir("oficio", "Carta");
    if (json* l = buscar(d["listas"], t, "titulo")) return l;
    json l = listaNueva();
    l["id"] = idLibre(d, 'l');
    l["titulo"] = t;
    d["listas"].push_back(std::move(l));
    return &d["listas"].back();
}

/// Un renglón de una planilla o de un texto pegado: cambia el producto si está, y si no lo agrega.
void ponerRenglon(json& d, json* lista, const Renglon& r, bool seguro, const char* de) {
    // Sin decir la lista, es el que ya está en alguna: no se repite en otra. Si está en varias («Agua» en Almuerzo y en
    // Bebidas), cambia en todas: nunca quedan dos precios distintos a la vista ni se agrega un tercero.
    std::vector<json*> estan;
    if (lista != nullptr) {
        if (json* i = buscar((*lista)["items"], r.nombre, "nombre")) estan.push_back(i);
    } else {
        const std::string c = clave(r.nombre);
        for (json& l : d["listas"])
            for (json& i : l["items"])
                if (!c.empty() && clave(texto(i, "nombre")) == c) estan.push_back(&i);
    }
    for (json* i : estan) {
        // «1300» solo, como sale de una planilla, toma la forma de los demás: «$ 1.300».
        if (const std::string p = r.precio.empty() ? "" : precioParecido(d, *i, r.precio); !p.empty() && texto(*i, "precio") != p) ponerPrecio(d, *i, p, seguro, de);
        if (!r.detalle.empty()) (*i)["detalle"] = r.detalle;
    }
    if (!estan.empty()) return;
    json i = itemNuevo();
    i["id"] = idLibre(d, 'i');
    i["nombre"] = r.nombre;
    i["detalle"] = r.detalle;
    i["precio"] = r.precio.empty() ? "" : precioParecido(d, i, r.precio);
    (*(lista != nullptr ? lista : listaSuelta(d)))["items"].push_back(std::move(i));
}

json importar(json d, const json& args) {
    json* lista = nullptr;
    if (const std::string cual = texto(args, "lista"); !cual.empty()) {
        lista = buscar(d["listas"], cual, "titulo");
        if (lista == nullptr) return falla(noEsta(cual));
    }
    const std::string todo = texto(args, "texto");
    bool algo = false;
    for (std::size_t a = 0; a < todo.size();) {
        const auto b = std::min(todo.find('\n', a), todo.size());
        std::string r = recortar(todo.substr(a, b - a));
        a = b + 1;
        // Las viñetas de un mensaje: «- Medialuna», «• Medialuna».
        for (const std::string_view s : {std::string_view("- "), std::string_view("• "), std::string_view("* ")})
            if (r.rfind(s, 0) == 0) r = recortar(r.substr(s.size()));
        if (r.empty()) continue;
        // Un título: «# Desayuno», o «Desayuno:», como se escribe en un mensaje.
        const bool titulo = r[0] == '#' || (r.size() > 1 && r.back() == ':');
        if (titulo) {
            const std::string t = recortar(r[0] == '#' ? r.substr(1) : r.substr(0, r.size() - 1));
            lista = buscar(d["listas"], t, "titulo");
            if (lista == nullptr) {
                json l = listaNueva();
                l["id"] = idLibre(d, 'l');
                l["titulo"] = t;
                d["listas"].push_back(std::move(l));
                lista = &d["listas"].back();
            }
            continue;
        }
        const Renglon x = partirRenglon(r);
        const auto& [nombre, detalle, precio] = x;
        if (nombre.empty()) continue;
        if (precio == "Precio" || precio == "precio" || precio == "PRECIO" || precio == "Price" || precio == "price") continue; // el encabezado de la planilla
        // Pegar de nuevo la planilla cambia los precios, no duplica la carta. (`lista` sigue valiendo: solo se agrega a sus productos.)
        ponerRenglon(d, lista, x, logico(args, "seguro"), "");
        algo = true;
    }
    if (!algo) return falla(traducir("oficio", "No encontré productos en ese texto."));
    return {{"ok", true}, {"datos", d}};
}

// --- La planilla compartida -------------------------------------------------------------

std::string claveDeFila(const json& f) { return clave(texto(f, "lista")) + "\t" + clave(texto(f, "producto")); }
json* itemDeFila(json& d, const json& f) {
    const std::string lista = texto(f, "lista");
    if (lista.empty()) return buscarItem(d, texto(f, "producto"));
    json* l = buscar(d["listas"], lista, "titulo");
    return l != nullptr ? buscar((*l)["items"], texto(f, "producto"), "nombre") : nullptr;
}
/// Todos los de esa fila: sin lista, el producto en cada lista donde esté.
std::vector<json*> itemsDeFila(json& d, const json& f) {
    std::vector<json*> out;
    if (!texto(f, "lista").empty()) {
        if (json* i = itemDeFila(d, f)) out.push_back(i);
        return out;
    }
    const std::string c = clave(texto(f, "producto"));
    for (json& l : d["listas"])
        for (json& i : l["items"])
            if (!c.empty() && clave(texto(i, "nombre")) == c) out.push_back(&i);
    return out;
}
/// Un renglón de la planilla, en la cartelera. Con «-» o «agotado» en el precio, figura agotado hasta que vuelva a tener uno.
void ponerFila(json& d, const json& f, bool seguro) {
    const bool agotado = logico(f, "agotado");
    const auto estan = itemsDeFila(d, f);
    for (json* i : estan)
        if (agotado || (logico(*i, "agotado") && numero(*i, "agotadoHastaMs") == 0)) (*i)["agotado"] = agotado, (*i)["agotadoHastaMs"] = 0;
    if (agotado) return;
    json* lista = nullptr;
    if (const std::string t = texto(f, "lista"); !t.empty()) {
        lista = buscar(d["listas"], t, "titulo");
        if (lista == nullptr) {
            json l = listaNueva();
            l["id"] = idLibre(d, 'l');
            l["titulo"] = t;
            d["listas"].push_back(std::move(l));
            lista = &d["listas"].back();
        }
    }
    ponerRenglon(d, lista, {texto(f, "producto"), texto(f, "detalle"), texto(f, "precio")}, seguro, "planilla");
}

/// Lo que contó el plugin: cómo le fue y, si la leyó, todos sus renglones.
json planilla(json d, const json& args, const Momento& m) {
    const std::string estado = texto(args, "estado"), de = texto(args, "de");
    if (estado.empty() || estado == "apagado") {
        d["planilla"] = nullptr;
        return {{"ok", true}, {"datos", d}};
    }
    json p = conTodo({{"de", ""}, {"estado", ""}, {"detalle", ""}, {"desdeMs", 0}, {"leidaMs", 0}, {"cambioMs", 0}, {"avisar", false},
                      {"filas", json::array()}, {"sinTomar", json::array()}, {"sacados", json::array()}, {"porTomar", false}},
                     d["planilla"]);
    const bool nueva = texto(p, "de") != de;
    if (texto(p, "estado") != estado || nueva) p["desdeMs"] = m.ahoraMs;
    p["estado"] = estado;
    p["detalle"] = texto(args, "detalle");
    p["avisar"] = estado != "bien" && logico(args, "avisar");
    if (estado != "bien" || !args.contains("filas") || !args["filas"].is_array()) {
        if (nueva) p["filas"] = p["sacados"] = p["sinTomar"] = json::array(), p["de"] = de, p["leidaMs"] = 0, p["porTomar"] = false;
        d["planilla"] = p;
        return {{"ok", true}, {"datos", d}};
    }
    json filas = json::array();
    std::set<std::string> estan;
    for (const json& f : args["filas"])
        if (f.is_object() && !texto(f, "producto").empty() && filas.size() < 2000 && estan.insert(claveDeFila(f)).second)
            filas.push_back({{"lista", texto(f, "lista")}, {"producto", texto(f, "producto")}, {"detalle", texto(f, "detalle")}, {"precio", texto(f, "precio")}, {"agotado", logico(f, "agotado")}});
    // Los que la planilla nombra sin un precio que se entienda (vacío, «Consultar», #REF!): quedan como están acá.
    // Siguen en la planilla, así que nunca son «sacados».
    std::set<std::string> nombrados;
    json sinTomar = json::array();
    for (const json& x : args.value("sinTomar", json::array())) {
        const std::string n = x.is_string() ? x.get<std::string>() : x.is_object() ? texto(x, "producto") : "";
        if (n.empty()) continue;
        nombrados.insert(clave(n));
        if (sinTomar.size() < 50) sinTomar.push_back(n);
    }
    // La primera vez en este lugar, no se toma nada sin un sí: puede ser la planilla de otro lugar abierto en la misma
    // computadora (la configuración del plugin es del programa, no del lugar), o la de otro local.
    const bool primera = nueva || (numero(p, "leidaMs") == 0 && p["filas"].empty());
    if (primera) p["porTomar"] = true, p["sacados"] = json::array();
    if (!logico(p, "porTomar")) {
        std::map<std::string, const json*> antes;
        for (const json& f : p["filas"]) antes[claveDeFila(f)] = &f;
        bool cambio = false;
        for (const json& f : filas) {
            const auto x = antes.find(claveDeFila(f));
            if (x != antes.end() && *x->second == f) continue;
            ponerFila(d, f, false);
            cambio = true;
        }
        std::set<std::string> yaEstaba;
        json sacados = json::array();
        const auto sumar = [&](const json& f) {
            if (estan.count(claveDeFila(f)) == 0 && nombrados.count(clave(texto(f, "producto"))) == 0 && yaEstaba.insert(claveDeFila(f)).second)
                sacados.push_back({{"lista", f["lista"]}, {"producto", f["producto"]}});
        };
        for (const json& f : p["sacados"]) sumar(f);
        for (const json& f : p["filas"]) sumar(f);
        if (cambio || sacados.size() > p["sacados"].size()) p["cambioMs"] = m.ahoraMs;
        p["sacados"] = sacados;
    }
    p["de"] = de;
    p["filas"] = filas;
    p["sinTomar"] = sinTomar;
    // Lo que se tomó pero conviene mirar (un producto repetido, un precio que parece una hora): {producto, motivo}.
    p["dudosos"] = json::array();
    for (const json& x : args.value("dudosos", json::array()))
        if (x.is_object() && !texto(x, "producto").empty() && p["dudosos"].size() < 50) p["dudosos"].push_back({{"producto", texto(x, "producto")}, {"motivo", texto(x, "motivo")}});
    // Los que se habían sacado y vuelven nombrados, aunque sea sin precio, ya no se sacan.
    if (logico(p, "porTomar")) {
        json quedan = json::array();
        for (const json& f : p["sacados"])
            if (estan.count(claveDeFila(f)) == 0 && nombrados.count(clave(texto(f, "producto"))) == 0) quedan.push_back(f);
        p["sacados"] = quedan;
    }
    // La hora de la lectura se guarda cada cinco minutos, no en cada una.
    if (primera || m.ahoraMs - numero(p, "leidaMs") >= 5 * kMinuto || numero(p, "cambioMs") == m.ahoraMs || numero(p, "desdeMs") == m.ahoraMs) p["leidaMs"] = m.ahoraMs;
    d["planilla"] = p;
    return {{"ok", true}, {"datos", d}};
}

/// Cuántos productos se sacan de la carta sin preguntar por nombre: más que esto es una fórmula rota o una hoja equivocada.
constexpr std::size_t kSacarSinPreguntar = 3;

/// Todo como en la planilla: precios, agotados y los que faltan. Los que se sacaron allá se van de acá si son pocos, o
/// con `sacar: true` (la ventana los nombra antes). Uno que la planilla sigue nombrando, aunque sin precio, nunca se va.
json tomarPlanilla(json d, const json& args, const Momento& m) {
    if (!d["planilla"].is_object() || d["planilla"]["filas"].empty()) return falla(traducir("oficio", "Todavía no se leyó ninguna planilla."));
    const json p = d["planilla"];
    std::set<std::string> nombrados;
    for (const json& f : p["filas"]) nombrados.insert(clave(texto(f, "producto")));
    for (const json& x : p.value("sinTomar", json::array()))
        if (x.is_string()) nombrados.insert(clave(x.get<std::string>()));
    json sacar = json::array();
    for (const json& f : p["sacados"])
        if (nombrados.count(clave(texto(f, "producto"))) == 0) sacar.push_back(f);
    const bool todos = sacar.size() <= kSacarSinPreguntar || logico(args, "sacar");
    for (const json& f : p["filas"]) ponerFila(d, f, true);
    for (const json& f : todos ? sacar : json::array()) {
        std::set<std::string> ids;
        for (const json* i : itemsDeFila(d, f)) ids.insert(texto(*i, "id"));
        for (json& l : d["listas"])
            for (std::size_t n = l["items"].size(); n-- > 0;)
                if (ids.count(texto(l["items"][n], "id"))) l["items"].erase(n);
    }
    json& q = d["planilla"];
    q["sacados"] = todos ? json::array() : sacar;
    q["porTomar"] = false;
    q["cambioMs"] = m.ahoraMs;
    return {{"ok", true}, {"datos", d}};
}

/// Lo que la ventana dice de la planilla: qué quedó distinto acá, qué falta y qué se sacó allá. Se rehace cada
/// segundo: los nombres y la forma de los precios se miran una sola vez.
json vistaPlanilla(const json& d) {
    const json& p = d["planilla"];
    if (!p.is_object()) return nullptr;
    std::string como;
    char miles = 0;
    std::map<std::string, const json*> porLista, porNombre; // nullptr = hay más de uno
    const auto anotar = [](auto& en, const std::string& k, const json* i) {
        if (const auto [it, nuevo] = en.emplace(k, i); !nuevo) it->second = nullptr;
    };
    for (const json& l : d["listas"]) {
        const std::string t = clave(texto(l, "titulo"));
        for (const json& i : l["items"]) {
            const std::string n = clave(texto(i, "nombre"));
            anotar(porLista, t + "\t" + n, &i);
            anotar(porNombre, n, &i);
            if (const auto x = leerPrecio(texto(i, "precio"))) {
                if (como.empty()) como = texto(i, "precio");
                if (miles == 0) miles = x->miles;
            }
        }
    }
    const auto hallar = [&](const json& f) -> const json* {
        const auto& en = texto(f, "lista").empty() ? porNombre : porLista;
        const auto it = en.find(texto(f, "lista").empty() ? clave(texto(f, "producto")) : claveDeFila(f));
        return it != en.end() ? it->second : nullptr;
    };
    json distintos = json::array(), sacados = json::array();
    int nuevos = 0;
    for (const json& f : p["filas"]) {
        const json* i = hallar(f);
        if (i == nullptr) {
            if (!logico(f, "agotado")) ++nuevos;
            continue;
        }
        const std::string agotado = traducir("oficio", "Agotado"), aca = logico(*i, "agotado") ? agotado : texto(*i, "precio"),
                          alla = logico(f, "agotado") ? agotado : conLaForma(texto(f, "precio"), leerPrecio(texto(*i, "precio")) ? texto(*i, "precio") : como, miles);
        // Lo que se terminó hoy en este local no es una diferencia: mañana vuelve solo.
        if (aca == alla || (logico(*i, "agotado") && numero(*i, "agotadoHastaMs") > 0)) continue;
        distintos.push_back({{"id", (*i)["id"]}, {"nombre", (*i)["nombre"]}, {"aca", aca}, {"planilla", alla}});
    }
    for (const json& f : p["sacados"])
        if (const json* i = hallar(f)) sacados.push_back((*i)["nombre"]);
    json v = p;
    v.erase("filas");
    v["productos"] = p["filas"].size();
    v["distintos"] = distintos;
    v["sacados"] = sacados;
    v["nuevos"] = nuevos;
    return v;
}

// --- Las teles que contestan ------------------------------------------------------------

/// Quiénes contestan ahora, como lo dice la ventana cada diez segundos: `que` trae «nombre · id · cómo está»
/// (versiones/senaletica/web/pantalla.js). Se guarda, así después de un corte se sabe cuáles no volvieron.
json teles(json d, const json& args, const Momento& m) {
    struct Vista {
        std::set<std::string> desde;
        int copias = 0;
        std::string sonido;
        bool suelta = false; // con una dirección que no dice de qué lugar es
        std::int64_t reloj = 0; // minutos que la computadora va adelantada a la tele (o atrasada, negativo)
    };
    std::map<std::string, Vista> ahora;
    for (const json& s : args.value("superficies", json::array())) {
        if (!s.is_object()) continue;
        // Solo la que dijo la clave del evento (la de su dirección): cualquiera en la red podía
        // decir «Vidriera · p1 · ok» y una tele apagada figuraba andando (Superficies.hpp).
        if (s.contains("conocida") && !logico(s, "conocida")) continue;
        const std::string que = texto(s, "que"), corte = " · ";
        const auto b = que.rfind(corte);
        const auto a = b == std::string::npos || b == 0 ? std::string::npos : que.rfind(corte, b - 1);
        if (a == std::string::npos) continue;
        const std::string id = que.substr(a + corte.size(), b - a - corte.size());
        std::string como = que.substr(b + corte.size());
        const auto suelta = como.find(", suelta");
        if (suelta != std::string::npos) como.erase(suelta);
        // «, reloj N»: la tele ve que la hora de la computadora y la suya difieren en N minutos (pantalla.js lo dice
        // desde 10). Una computadora que volvió de un corte de luz con la pila gastada arranca días atrás.
        std::int64_t reloj = 0;
        if (const auto r = como.find(", reloj "); r != std::string::npos) {
            try { reloj = std::stoll(como.substr(r + 8)); } catch (...) { reloj = 0; }
            como.erase(r);
        }
        // «prueba»: una copia para mirar en la computadora. No es la tele. «no dibuja»: la página abrió pero algo no anda en
        // ese navegador (un televisor viejo): para quien mira el local, es una tele caída.
        if (como == "prueba" || como == "quitada" || como == "no dibuja" || porId(d["pantallas"], id) == nullptr) continue;
        Vista& v = ahora[id];
        ++v.copias;
        v.suelta = v.suelta || suelta != std::string::npos;
        if (v.copias == 1 || std::abs(reloj) < std::abs(v.reloj)) v.reloj = reloj;
        if (const std::string ip = texto(s, "ip"); !ip.empty()) v.desde.insert(ip);
        // Con dos copias, alcanza con que una suene. «sin video»: el video de esa tele no se ve, y muestra los precios.
        if (v.sonido.empty() || v.sonido == "sin sonido" || (v.sonido == "sin voz" && como != "sin sonido")) v.sonido = como;
    }
    const std::int64_t abrio = numero(args, "abrioMs");
    json quedan = json::object();
    for (const json& p : d["pantallas"]) {
        const std::string id = texto(p, "id");
        json t = conTodo({{"vistaMs", 0}, {"faltaMs", 0}, {"anda", false}, {"copias", 0}, {"desde", json::array()}, {"sonido", ""}, {"suelta", false}, {"relojMin", 0}}, d["teles"].value(id, json()));
        if (const auto x = ahora.find(id); x != ahora.end()) {
            if (!logico(t, "anda") || m.ahoraMs - numero(t, "vistaMs") >= 5 * kMinuto) t["vistaMs"] = m.ahoraMs;
            t["anda"] = true;
            t["faltaMs"] = 0;
            t["copias"] = x->second.copias;
            t["desde"] = x->second.desde;
            t["sonido"] = x->second.sonido;
            t["suelta"] = x->second.suelta;
            t["relojMin"] = x->second.reloj;
        } else if (logico(t, "anda")) {
            if (numero(t, "faltaMs") == 0) t["faltaMs"] = m.ahoraMs;
            // Una que se está recargando no es una tele caída; y recién abierto el programa, tardan más en volver.
            const std::int64_t falta = numero(t, "faltaMs"), espera = abrio > 0 && falta - abrio < kMinuto ? 3 * kMinuto : 20 * 1000;
            if (m.ahoraMs - falta >= espera) {
                if (falta - abrio >= kMinuto || abrio == 0) t["vistaMs"] = falta; // anduvo hasta ahí
                t["anda"] = false;
                t["copias"] = 0;
                t["faltaMs"] = 0;
            }
        }
        if (numero(t, "vistaMs") > 0) quedan[id] = t;
    }
    d["teles"] = quedan;
    return {{"ok", true}, {"datos", d}};
}

json ajustar(json d, const json& args, const Momento& m) {
    const auto it = args.find("porcentaje");
    const double pc = it != args.end() && it->is_number() ? it->get<double>() : 0;
    const auto cuanto = args.find("monto");
    const double monto = cuanto != args.end() && cuanto->is_number() ? cuanto->get<double>() : 0;
    const bool fijo = monto != 0;
    if (fijo ? !std::isfinite(monto) || std::abs(monto) > 1e9 : !std::isfinite(pc) || pc == 0 || pc <= -90 || pc > 500)
        return falla(traducir("oficio", "Decí cuánto: un porcentaje entre -90 y 500."));
    const std::int64_t suma = std::llround(monto * 100);
    const auto r = args.find("redondeo");
    const bool dicho = r != args.end() && r->is_number();
    const double paso = dicho ? r->get<double>() : 0;
    if (!std::isfinite(paso) || paso < 0 || paso > 1e9) return falla(traducir("oficio", "Ese redondeo no sirve: es un número, como 50 o 0,50."));
    std::optional<std::int64_t> desde;
    if (args.contains("dia") || args.contains("hora")) {
        const Instante x = futuro(args, m);
        if (!x.error.empty()) return falla(x.error);
        desde = x.ms;
    }
    std::set<std::string> cuales;
    for (const json& x : args.value("listas", json::array())) {
        const json* l = x.is_string() ? buscar(d["listas"], x.get<std::string>(), "titulo") : nullptr;
        if (l == nullptr) return falla(noEsta(x.is_string() ? x.get<std::string>() : x.dump()));
        cuales.insert(texto(*l, "id"));
    }
    std::vector<std::int64_t> precios;
    for (const json& l : d["listas"]) {
        if (!cuales.empty() && cuales.count(texto(l, "id")) == 0) continue;
        for (const json& i : l["items"]) {
            const auto p = leerPrecio(texto(i, "precio"));
            if (!p || p->centavos == 0) continue;
            // Redondear $ 3,20 de a 50 lo llevaría a $ 50.
            if (std::llround(paso * 100) > p->centavos) return falla(llenar(traducir("oficio", "Ese redondeo es más grande que el precio de «%1»."), {texto(i, "nombre")}));
            if (fijo && p->centavos + suma <= 0) return falla(llenar(traducir("oficio", "«%1» quedaría sin precio con esa rebaja."), {texto(i, "nombre")}));
            precios.push_back(p->centavos);
        }
    }
    // «$ 900» no dice cómo separa los miles: lo dicen los demás.
    char miles = 0;
    for (const json& l : d["listas"])
        for (const json& i : l["items"])
            if (const auto p = leerPrecio(texto(i, "precio")); p && miles == 0) miles = p->miles;
    // Cien pesos más son cien pesos: sin redondear, salvo que lo pidan.
    const std::int64_t redondeo = dicho ? std::llround(paso * 100) : fijo ? 0 : pasoDeSiempre(precios);
    // `programados`: los que ya tenían un precio para más adelante. Con un cambio para ya, lo conservan; con uno
    // programado, se reemplaza. Se nombran antes de decir que sí.
    json cambios = json::array(), sin = json::array(), programados = json::array(), original = d;
    for (json& l : d["listas"]) {
        if (!cuales.empty() && cuales.count(texto(l, "id")) == 0) continue;
        for (json& i : l["items"]) {
            const std::string antes = texto(i, "precio");
            auto p = leerPrecio(antes);
            if (p && p->miles == 0) p->miles = miles;
            if (!p || p->centavos == 0) {
                sin.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"precio", antes}});
                continue;
            }
            // Lo más fino, al centavo si la lista usa centavos; si no, al entero.
            const std::int64_t minimo = p->decimales > 0 ? 1 : 100;
            const std::int64_t centavos = std::max(minimo, redondeo);
            const std::string ahora = escribirPrecio(*p, fijo ? ajustado(p->centavos + suma, 0, centavos) : ajustado(p->centavos, pc, centavos));
            if (ahora == antes) continue;
            cambios.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"antes", antes}, {"ahora", ahora}});
            if (i["proximo"].is_object())
                programados.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"precio", i["proximo"]["precio"]}, {"desdeMs", i["proximo"]["desdeMs"]}, {"queda", !desde}});
            if (desde) i["proximo"] = {{"precio", ahora}, {"desdeMs", *desde}};
            else i["precio"] = ahora, i["precioAntes"] = ""; // el programado de cada uno sigue en pie
        }
    }
    if (cambios.empty()) return falla(traducir("oficio", "Ningún precio cambia con eso."));
    d["prueba"] = nullptr;
    // Probar no toca ningún precio: deja la lista de antes y después para leerla y decir que sí.
    if (logico(args, "probar")) {
        json pedido = args;
        pedido.erase("probar");
        original["prueba"] = {{"pedido", pedido}, {"cambios", cambios}, {"sinCambiar", sin}, {"programados", programados}};
        d = std::move(original);
    }
    return {{"ok", true}, {"datos", d}};
}

// --- Deshacer, por id ---------------------------------------------------------------------
// Cada cambio guarda las piezas que tocó (un producto, una lista sin sus productos, un aviso, una tele, el orden de cada
// cosa) por su id, con cómo estaban antes y cómo quedaron. Deshacer busca cada una por su id y solo vuelve si sigue
// como la dejó ese cambio: si después la cambió la planilla u otra persona, lo dice en vez de escribir encima.

constexpr const char* kConId[] = {"listas", "avisos", "puestos", "pantallas", "horarios"};

std::map<std::string, json> piezas(const json& e) {
    std::map<std::string, json> out;
    for (const char* k : kConId) {
        json orden = json::array();
        for (const json& x : e[k]) {
            const std::string id = texto(x, "id");
            orden.push_back(id);
            json y = x;
            if (y.contains("items")) {
                json deLaLista = json::array();
                for (const json& i : x["items"]) {
                    json z = i;
                    z["_lista"] = id;
                    deLaLista.push_back(texto(i, "id"));
                    out["i:" + texto(i, "id")] = std::move(z);
                }
                out["o:i:" + id] = std::move(deLaLista);
                y.erase("items");
            }
            out[std::string(k) + ":" + id] = std::move(y);
        }
        out[std::string("o:") + k] = std::move(orden);
    }
    out["programacion"] = e["programacion"];
    out["ajustes"] = e["ajustes"];
    return out;
}

/// [{k, a (antes; sin «a», no estaba), d (después; sin «d», ya no está)}]
json cambiosDePiezas(const json& antes, const json& despues) {
    const auto a = piezas(antes), d = piezas(despues);
    json out = json::array();
    for (const auto& [k, v] : a)
        if (const auto x = d.find(k); x == d.end()) out.push_back({{"k", k}, {"a", v}});
        else if (x->second != v) out.push_back({{"k", k}, {"a", v}, {"d", x->second}});
    for (const auto& [k, v] : d)
        if (a.count(k) == 0) out.push_back({{"k", k}, {"d", v}});
    return out;
}

/// El arreglo `lista` con el orden de `ids` para los que están; los que llegaron después quedan al final, como estaban.
void ordenar(json& lista, const json& ids) {
    json out = json::array();
    std::set<std::string> puestos;
    for (const json& id : ids)
        for (const json& x : lista)
            if (x["id"] == id && puestos.insert(texto(x, "id")).second) out.push_back(x);
    for (const json& x : lista)
        if (puestos.count(texto(x, "id")) == 0) out.push_back(x);
    lista = std::move(out);
}

/// "" o por qué no se puede.
std::string volverPiezas(json& d, const json& cambios, const std::string& que, const Momento& m) {
    const auto ahora = piezas(deshacible(base(d, m)));
    for (const json& c : cambios) {
        const std::string k = texto(c, "k");
        if (k.rfind("o:", 0) == 0) continue; // el orden se acomoda, no se compara
        const auto x = ahora.find(k);
        if ((x != ahora.end()) != c.contains("d") || (x != ahora.end() && x->second != c["d"]))
            return llenar(traducir("oficio", "«%1» ya no se puede deshacer: después cambió otra cosa."), {que});
    }
    const auto partes = [](const std::string& k) {
        const auto p = k.find(':');
        return std::pair{k.substr(0, p), k.substr(p + 1)};
    };
    const auto sacarItem = [&](const std::string& id) {
        for (json& l : d["listas"])
            for (std::size_t n = l["items"].size(); n-- > 0;)
                if (texto(l["items"][n], "id") == id) l["items"].erase(n);
    };
    // Primero se va lo que ese cambio agregó; después vuelve lo que había, cada cosa en su lugar.
    for (const json& c : cambios)
        if (!c.contains("a")) {
            const auto [tipo, id] = partes(texto(c, "k"));
            if (tipo == "i") sacarItem(id);
            else if (tipo != "o" && d.contains(tipo) && d[tipo].is_array())
                for (std::size_t n = d[tipo].size(); n-- > 0;)
                    if (texto(d[tipo][n], "id") == id) d[tipo].erase(n);
        }
    for (const json& c : cambios) {
        if (!c.contains("a")) continue;
        const auto [tipo, id] = partes(texto(c, "k"));
        if (tipo == "programacion" || tipo == "ajustes") {
            d[tipo] = c["a"];
            continue;
        }
        if (tipo == "o" || tipo == "i" || !d.contains(tipo) || !d[tipo].is_array()) continue;
        json* x = porId(d[tipo], id);
        json y = c["a"];
        if (x == nullptr) {
            if (tipo == "listas") y["items"] = json::array();
            d[tipo].push_back(std::move(y));
        } else {
            if (tipo == "listas") y["items"] = (*x)["items"];
            if (tipo == "pantallas") y["pruebaMs"] = (*x).value("pruebaMs", json(0));
            *x = std::move(y);
        }
    }
    for (const json& c : cambios) {
        if (!c.contains("a")) continue;
        const auto [tipo, id] = partes(texto(c, "k"));
        if (tipo != "i") continue;
        json y = c["a"];
        const std::string lista = texto(y, "_lista");
        y.erase("_lista");
        sacarItem(id); // si estaba en otra lista, vuelve a la suya
        if (json* l = porId(d["listas"], lista)) (*l)["items"].push_back(std::move(y));
    }
    for (const json& c : cambios) {
        if (!c.contains("a")) continue;
        const std::string k = texto(c, "k");
        if (k.rfind("o:i:", 0) == 0) {
            if (json* l = porId(d["listas"], k.substr(4))) ordenar((*l)["items"], c["a"]);
        } else if (k.rfind("o:", 0) == 0 && d.contains(k.substr(2))) ordenar(d[k.substr(2)], c["a"]);
    }
    return "";
}

json resolver(const json& datos, const std::string& accion, const json& argumentos, const Momento& m) {
    json d = base(datos, m);
    const json args = argumentos.is_object() ? argumentos : json::object();
    const auto listo = [&](const json& id = nullptr) {
        json r{{"ok", true}, {"datos", d}};
        if (!id.is_null()) r["id"] = id;
        return r;
    };
    /// El que dice `id`, o uno nuevo al final. nullptr = se dijo uno que no está.
    const auto elegir = [&](json& lista, json nuevo, char letra, const char* nombre) -> json* {
        if (const std::string id = texto(args, "id"); !id.empty()) return buscar(lista, id, nombre);
        nuevo["id"] = idLibre(d, letra);
        lista.push_back(std::move(nuevo));
        return &lista.back();
    };
    const std::string id = texto(args, "id");

    if (accion == "lista") {
        json* l = elegir(d["listas"], listaNueva(), 'l', "titulo");
        if (l == nullptr) return falla(noEsta(id));
        escribirTextos(*l, args, {"titulo"});
        if (texto(*l, "titulo").empty()) return falla(traducir("oficio", "Poné un título para la lista."));
        if (args.contains("horario"))
            if (const std::string e = ponerHorario(*l, args["horario"]); !e.empty()) return falla(e);
        for (const std::string& e : {ponerInstante(*l, "desdeMs", args, "desdeDia", "desdeHora", false, m), ponerInstante(*l, "hastaMs", args, "hastaDia", "hastaHora", true, m)})
            if (!e.empty()) return falla(e);
        if (numero(*l, "hastaMs") > 0 && numero(*l, "hastaMs") <= numero(*l, "desdeMs")) return falla(traducir("oficio", "La lista termina antes de empezar."));
        if (args.contains("guardada")) (*l)["guardada"] = logico(args, "guardada");
        return listo((*l)["id"]);
    }
    if (accion == "item") {
        json* i = id.empty() ? nullptr : buscarItem(d, id);
        if (!id.empty() && i == nullptr) return falla(noEsta(id));
        if (i == nullptr) {
            const std::string cual = texto(args, "lista");
            json* l = cual.empty() && d["listas"].size() == 1 ? &d["listas"][0] : buscar(d["listas"], cual, "titulo");
            if (l == nullptr) return falla(cual.empty() ? traducir("oficio", "Decí en qué lista va.") : noEsta(cual));
            if (texto(args, "nombre").empty()) return falla(traducir("oficio", "Poné el nombre del producto."));
            json n = itemNuevo();
            n["id"] = idLibre(d, 'i');
            (*l)["items"].push_back(std::move(n));
            i = &(*l)["items"].back();
        }
        if (args.contains("nombre") && texto(args, "nombre").empty()) return falla(traducir("oficio", "Poné el nombre del producto."));
        const std::string precio = precioParecido(d, *i, texto(args, "precio")), antes = precioParecido(d, *i, texto(args, "precioAntes"));
        escribirTextos(*i, args, {"nombre", "detalle"});
        if (args.contains("precio")) ponerPrecio(d, *i, precio, logico(args, "seguro"), "");
        if (args.contains("precioAntes")) (*i)["precioAntes"] = antes;
        if (args.contains("destacado")) (*i)["destacado"] = logico(args, "destacado");
        return listo((*i)["id"]);
    }
    if (accion == "precio") {
        json* i = buscarItem(d, id);
        if (i == nullptr) return falla(noEsta(id));
        const std::string precio = precioParecido(d, *i, texto(args, "precio"));
        if (precio.empty()) return falla(traducir("oficio", "Poné el precio nuevo."));
        std::int64_t desde = 0;
        if (args.contains("dia") || args.contains("hora")) {
            const Instante x = futuro(args, m);
            if (!x.error.empty()) return falla(x.error);
            desde = x.ms;
        }
        ponerPrecio(d, *i, precio, logico(args, "seguro"), "", desde);
        return listo((*i)["id"]);
    }
    if (accion == "precio_cancelar") {
        json* i = buscarItem(d, id);
        if (i == nullptr) return falla(noEsta(id));
        if ((*i)["proximo"].is_null()) return falla(llenar(traducir("oficio", "«%1» no tiene un precio programado."), {texto(*i, "nombre")}));
        (*i)["proximo"] = nullptr;
        return listo((*i)["id"]);
    }
    if (accion == "duda_si" || accion == "duda_no") {
        for (std::size_t n = 0; n < d["dudas"].size(); ++n) {
            const json x = d["dudas"][n];
            if (id != texto(x, "id") && clave(id) != clave(texto(x, "nombre"))) continue;
            d["dudas"].erase(n);
            json* i = buscarItem(d, texto(x, "id"));
            if (accion == "duda_si" && i != nullptr) ponerPrecio(d, *i, texto(x, "ahora"), true, "", numero(x, "desdeMs") > m.ahoraMs ? numero(x, "desdeMs") : 0);
            return listo(x["id"]);
        }
        return falla(noEsta(id));
    }
    if (accion == "volver") {
        if (d["atras"].empty()) return falla(traducir("oficio", "No hay nada para deshacer."));
        const json ultimo = d["atras"].back();
        // `ms`: solo ese cambio (el cartel del teléfono), si nadie hizo otro después.
        if (const std::int64_t ms = numero(args, "ms"); ms > 0 && ms != numero(ultimo, "ms"))
            return falla(llenar(traducir("oficio", "«%1» ya no se puede deshacer: después cambió otra cosa."), {texto(args, "que")}));
        d["atras"].erase(d["atras"].size() - 1);
        if (ultimo.contains("piezas")) {
            if (const std::string e = volverPiezas(d, ultimo["piezas"], texto(ultimo, "que"), m); !e.empty()) return falla(e);
            d = base(d, m);
            return listo();
        }
        try { // uno guardado antes de que se deshiciera por id
            d = base(d.patch(ultimo["parche"]), m);
        } catch (const json::exception&) {
            return falla(llenar(traducir("oficio", "«%1» ya no se puede deshacer: después cambió otra cosa."), {texto(ultimo, "que")}));
        }
        return listo();
    }
    if (accion == "planilla") return planilla(std::move(d), args, m);
    if (accion == "planilla_tomar") return tomarPlanilla(std::move(d), args, m);
    if (accion == "teles") return teles(std::move(d), args, m);
    if (accion == "lugar") {
        // De qué lugar son estos datos, para que una tele no tome los de otro abierto en la misma computadora. Con otro
        // nombre: si el de antes sigue existiendo, esto es una copia y es otro lugar; si no, es el mismo con nombre nuevo.
        const std::string nombre = texto(args, "nombre"), era = texto(d["lugar"], "nombre");
        const json otros = args.value("otros", json::array());
        if (nombre.empty() || nombre == era) return listo();
        const bool copia = std::find(otros.begin(), otros.end(), json(era)) != otros.end();
        const std::string suyo = texto(d["lugar"], "id").empty() || copia ? "l" + std::to_string(m.ahoraMs) : texto(d["lugar"], "id");
        d["lugar"] = {{"id", suyo}, {"nombre", nombre}};
        return listo();
    }
    if (accion == "locales") { // lo que contó de cada uno el plugin «mis-locales»
        json lista = json::array();
        for (const json& x : args.value("lista", json::array()))
            if (x.is_object() && lista.size() < 60)
                lista.push_back({{"nombre", texto(x, "nombre")}, {"contesta", logico(x, "contesta")}, {"vistoMs", numero(x, "vistoMs")}, {"local", x.value("local", json())}});
        d["locales"] = lista;
        return listo();
    }
    if (accion == "ajustes") {
        if (args.contains("diaEmpieza")) {
            const auto h = leerHora(texto(args, "diaEmpieza"));
            if (!h || h->empty() || *h > "12:00") return falla(traducir("oficio", "El día del local empieza a una hora entre las 0 y las 12."));
            d["ajustes"]["diaEmpieza"] = *h;
        }
        if (args.contains("turnosHasta")) {
            const std::int64_t n = numero(args, "turnosHasta");
            if (n < 9 || n > 999) return falla(traducir("oficio", "Los números de los turnos llegan hasta 999."));
            d["ajustes"]["turnosHasta"] = n;
        }
        return listo();
    }
    if (accion == "sonido_probar") {
        json* p = buscar(d["pantallas"], id, "nombre");
        if (p == nullptr) return falla(noEsta(id));
        (*p)["pruebaMs"] = std::max(m.ahoraMs, numero(*p, "pruebaMs") + 1);
        return listo((*p)["id"]);
    }
    if (accion == "agotado") {
        json* i = buscarItem(d, id);
        if (i == nullptr) return falla(noEsta(id));
        const bool si = !args.contains("agotado") || logico(args, "agotado");
        (*i)["agotado"] = si;
        // De fábrica, hasta que empiece el día siguiente: lo que se terminó hoy no aparece agotado al abrir.
        (*i)["agotadoHastaMs"] = si && !logico(args, "siempre") ? finDeJornadaMs(d, m) : 0;
        return listo((*i)["id"]);
    }
    if (accion == "aviso") {
        json* a = elegir(d["avisos"], {{"id", ""}, {"texto", ""}, {"desdeMs", 0}, {"hastaMs", 0}, {"urgente", false}}, 'a', "texto");
        if (a == nullptr) return falla(noEsta(id));
        escribirTextos(*a, args, {"texto"});
        if (texto(*a, "texto").empty()) return falla(traducir("oficio", "Escribí el aviso."));
        if (args.contains("urgente")) (*a)["urgente"] = logico(args, "urgente");
        for (const std::string& e : {ponerInstante(*a, "desdeMs", args, "desdeDia", "desdeHora", false, m), ponerInstante(*a, "hastaMs", args, "hastaDia", "hastaHora", true, m)})
            if (!e.empty()) return falla(e);
        // «Al terminar el día» es el día del local, el de lo agotado y los turnos: un bar abierto hasta las 3 no lo
        // corta a medianoche con gente adentro, y uno puesto a las 0:30 no dura todo el día siguiente.
        if (logico(args, "finDelDia")) (*a)["hastaMs"] = finDeJornadaMs(d, m);
        const std::int64_t hasta = numero(*a, "hastaMs");
        const bool dijoHasta = args.contains("hastaDia") || args.contains("hastaHora") || logico(args, "finDelDia");
        if (hasta > 0 && hasta <= m.ahoraMs && !dijoHasta)
            return falla(traducir("oficio", "Ese aviso ya terminó. Para que vuelva a verse, decí hasta cuándo va."));
        if (hasta > 0 && (hasta <= m.ahoraMs || hasta <= numero(*a, "desdeMs")))
            return falla(traducir("oficio", "El aviso termina antes de empezar."));
        return listo((*a)["id"]);
    }
    if (accion == "puesto") {
        json* p = elegir(d["puestos"], {{"id", ""}, {"nombre", ""}, {"serie", ""}}, 'm', "nombre");
        if (p == nullptr) return falla(noEsta(id));
        escribirTextos(*p, args, {"nombre", "serie"});
        if (texto(*p, "nombre").empty()) return falla(traducir("oficio", "Poné el nombre del lugar: Caja, Consultorio 2."));
        if (texto(*p, "serie").size() > 3) return falla(traducir("oficio", "La letra de los turnos es corta: A, B, LAB."));
        return listo((*p)["id"]);
    }
    if (accion == "pantalla") {
        json* p = elegir(d["pantallas"], pantallaNueva(), 'p', "nombre");
        if (p == nullptr) return falla(noEsta(id));
        escribirTextos(*p, args, {"nombre", "vivo"});
        if (texto(*p, "nombre").empty()) return falla(traducir("oficio", "Ponele a la pantalla el nombre del lugar donde está."));
        for (const json& otra : d["pantallas"])
            if (&otra != p && clave(texto(otra, "nombre")) == clave(texto(*p, "nombre"))) return falla(llenar(traducir("oficio", "Ya hay una tele que se llama «%1». Con otro nombre se sabe cuál es cuál."), {texto(*p, "nombre")}));
        if (args.contains("muestra")) {
            static const std::set<std::string> kMuestra = {"listas", "turnos", "avisos", "vivo"};
            if (kMuestra.count(texto(args, "muestra")) == 0) return falla(traducir("oficio", "Una pantalla muestra listas, turnos, avisos o vivo."));
            (*p)["muestra"] = texto(args, "muestra");
        }
        if (args.contains("listas")) {
            json ids = json::array();
            for (const json& x : args["listas"]) {
                const json* l = x.is_string() ? buscar(d["listas"], x.get<std::string>(), "titulo") : nullptr;
                if (l == nullptr) return falla(noEsta(x.is_string() ? x.get<std::string>() : x.dump()));
                ids.push_back((*l)["id"]);
            }
            (*p)["listas"] = ids;
            (*p)["ninguna"] = false; // elegidas otra vez; vacías, todas
        }
        if (args.contains("fotos")) {
            // El nombre que dio subirImagen: un archivo suelto de la página, nunca una ruta ni otra dirección.
            static const std::regex kFoto(R"([A-Za-z0-9][A-Za-z0-9_-]{0,100}\.(png|webp|jpg|jpeg|svg))");
            json fotos = json::array();
            for (const json& x : args["fotos"]) {
                if (!x.is_string() || !std::regex_match(x.get<std::string>(), kFoto)) return falla(traducir("oficio", "Esa foto no está en la página."));
                fotos.push_back(x);
            }
            if (fotos.size() > 30) return falla(traducir("oficio", "Hasta 30 fotos por pantalla."));
            (*p)["fotos"] = fotos;
        }
        for (const char* k : {"voz", "cifras", "turno"})
            if (args.contains(k)) (*p)[k] = logico(args, k);
        if (args.contains("monitor")) (*p)["monitor"] = texto(args, "monitor"); // enchufada a esta computadora
        if (args.contains("letra")) {
            static const std::set<std::string> kLetra = {"grande", "mediana", "columnas"};
            if (kLetra.count(texto(args, "letra")) == 0) return falla(traducir("oficio", "La letra de una tele es grande, mediana o columnas."));
            (*p)["letra"] = texto(args, "letra");
        }
        for (const std::string& e : {ponerInstante(*p, "vivoDesdeMs", args, "vivoDesdeDia", "vivoDesdeHora", false, m), ponerInstante(*p, "vivoHastaMs", args, "vivoHastaDia", "vivoHastaHora", true, m)})
            if (!e.empty()) return falla(e);
        if (numero(*p, "vivoHastaMs") > 0 && numero(*p, "vivoHastaMs") <= numero(*p, "vivoDesdeMs")) return falla(traducir("oficio", "El video termina antes de empezar."));
        if (args.contains("segundos")) (*p)["segundos"] = std::clamp<std::int64_t>(numero(args, "segundos", 12), 5, 600);
        if (texto(*p, "muestra") == "vivo" && texto(*p, "vivo").rfind("https://", 0) != 0)
            return falla(traducir("oficio", "Para un vivo hace falta su enlace, que empieza con https://."));
        return listo((*p)["id"]);
    }
    if (accion == "quitar") {
        for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios"})
            for (std::size_t n = 0; n < d[k].size(); ++n) {
                if (texto(d[k][n], "id") == id && !id.empty()) {
                    // El teléfono del mostrador saca productos y avisos, lo que dice su permiso. Una lista entera, una
                    // tele o un lugar de turnos se sacan en la computadora.
                    if (m.porTelefono && std::string_view(k) != "avisos")
                        return falla(traducir("oficio", "Eso se quita en la computadora del local."));
                    d[k].erase(n);
                    // Una tele no sigue apuntando a una lista que no está. Si era la única que mostraba, queda sin ninguna
                    // (y la ventana lo dice): sin listas elegidas quiere decir «todas», y la barra pasaría el desayuno.
                    if (std::string_view(k) == "listas")
                        for (json& p : d["pantallas"]) {
                            json quedan = json::array();
                            for (const json& x : p["listas"])
                                if (x != json(id)) quedan.push_back(x);
                            if (quedan.empty() && !p["listas"].empty()) p["ninguna"] = true;
                            p["listas"] = quedan;
                        }
                    return listo(id);
                }
                if (!d[k][n].contains("items")) continue;
                json& items = d[k][n]["items"];
                for (std::size_t i = 0; i < items.size(); ++i)
                    if (texto(items[i], "id") == id && !id.empty()) return items.erase(i), listo(id);
            }
        return falla(noEsta(id));
    }
    if (accion == "mover") {
        const auto mover = [&](json& lista) {
            for (std::size_t n = 0; n < lista.size(); ++n) {
                if (id.empty() || texto(lista[n], "id") != id) continue;
                const json x = lista[n];
                lista.erase(n);
                const auto a = std::clamp<std::int64_t>(numero(args, "lugar"), 0, static_cast<std::int64_t>(lista.size()));
                lista.insert(lista.begin() + a, x);
                return true;
            }
            return false;
        };
        if (mover(d["listas"]) || mover(d["avisos"]) || mover(d["pantallas"]) || mover(d["puestos"]) || mover(d["horarios"])) return listo(id);
        for (json& l : d["listas"])
            if (mover(l["items"])) return listo(id);
        return falla(noEsta(id));
    }
    if (accion == "ajustar_confirmar" || accion == "ajustar_cancelar") {
        if (!d["prueba"].is_object()) return falla(traducir("oficio", "No hay ningún aumento por confirmar."));
        const json prueba = d["prueba"];
        d["prueba"] = nullptr;
        if (accion == "ajustar_cancelar") return listo();
        // Se cambia lo que se leyó: si en el medio entró la planilla u otro cambio, se prueba de nuevo.
        json probar = prueba["pedido"];
        probar["probar"] = true;
        const json otra = ajustar(d, probar, m);
        if (!otra["ok"].get<bool>() || otra["datos"]["prueba"]["cambios"] != prueba["cambios"])
            return falla(traducir("oficio", "Algún precio cambió después de probar el aumento. Probalo de nuevo."));
        return ajustar(std::move(d), prueba["pedido"], m);
    }
    if (accion == "horario") {
        const std::string escena = texto(args, "escena"), desde = texto(args, "desde");
        if (escena.empty()) return falla(traducir("oficio", "Falta qué escena se muestra."));
        json* h = elegir(d["horarios"], {{"id", ""}, {"escena", ""}, {"dias", json::array()}, {"desde", ""}, {"hasta", ""}}, 'h', "escena");
        if (h == nullptr) return falla(noEsta(id));
        json franja;
        if (const std::string e = ponerHorario(franja, args); !e.empty()) return falla(e);
        if (franja["horario"].is_null() || desde.empty()) return falla(traducir("oficio", "Van las dos horas: desde y hasta."));
        (*h)["escena"] = escena;
        h->update(franja["horario"]);
        return listo((*h)["id"]);
    }
    if (accion == "programacion") {
        d["programacion"] = logico(args, "activa");
        return listo();
    }
    if (accion == "ajustar") return ajustar(std::move(d), args, m);
    if (accion == "importar") return importar(std::move(d), args);
    if (accion == "turno_siguiente" || accion == "turno_repetir" || accion == "turno_anterior" || accion == "turno_poner" ||
        accion == "turnos_reiniciar")
        return turnos(std::move(d), accion, args, m);
    return falla(llenar(traducir("oficio", "No conozco la acción «%1»."), {accion}));
}

// --- Deshacer, por partes -------------------------------------------------------------

/// Lo que no es un cambio de una persona a la cartelera: los turnos tienen su «Uno atrás», y lo demás llega solo.
bool seHaceSolo(const std::string& accion) {
    static const std::set<std::string> k{"turno_siguiente", "turno_repetir", "turno_anterior", "turno_poner", "turnos_reiniciar",
                                         "teles",           "planilla",      "locales",        "volver",         "sonido_probar", "ajustar_cancelar", "lugar"};
    return k.count(accion) > 0;
}
json deshacible(const json& d) {
    json e = json::object();
    for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios", "programacion", "ajustes"}) e[k] = d[k];
    for (json& p : e["pantallas"]) p.erase("pruebaMs");
    return e;
}
/// Cómo se llama lo que se hizo, para el botón: «Deshacer: Medialuna, $ 1.100».
std::string nombreDe(const std::string& accion, const std::string& id, const json& ahora, const json& antes) {
    if (accion == "ajustar" || accion == "ajustar_confirmar") return traducir("oficio", "cambiar todos los precios");
    if (accion == "importar") return traducir("oficio", "pegar una lista");
    if (accion == "planilla_tomar") return traducir("oficio", "tomar la planilla");
    for (const json* d : {&ahora, &antes})
        for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios"})
            for (const json& x : (*d)[k]) {
                std::string n;
                if (!id.empty() && texto(x, "id") == id)
                    for (const char* c : {"titulo", "nombre", "texto", "escena"})
                        if (n.empty()) n = texto(x, c);
                if (x.contains("items"))
                    for (const json& i : x["items"])
                        if (!id.empty() && texto(i, "id") == id) {
                            n = texto(i, "nombre");
                            if (accion == "precio" || accion == "item" || accion == "duda_si")
                                if (const std::string p = i["proximo"].is_object() ? texto(i["proximo"], "precio") : texto(i, "precio"); !p.empty()) n += ", " + p;
                            if (accion == "agotado" && logico(i, "agotado")) n += ", " + traducir("oficio", "agotado");
                        }
                if (!n.empty()) return accion == "quitar" ? llenar(traducir("oficio", "quitar «%1»"), {n}) : n;
            }
    return traducir("oficio", "el último cambio");
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    json r = resolver(d, accion, a, m);
    if (!r["ok"].get<bool>()) return texto(r, "error");
    json nuevo = std::move(r["datos"]);
    // Una duda de un producto que ya no está no le importa a nadie.
    for (std::size_t n = nuevo["dudas"].size(); n-- > 0;)
        if (buscarItem(nuevo, texto(nuevo["dudas"][n], "id")) == nullptr) nuevo["dudas"].erase(n);
    if (!seHaceSolo(accion)) {
        const json viejo = deshacible(base(d, m));
        if (json cambios = cambiosDePiezas(viejo, deshacible(nuevo)); !cambios.empty()) {
            const std::int64_t marca = std::max(m.ahoraMs, nuevo["atras"].empty() ? 0 : numero(nuevo["atras"].back(), "ms") + 1); // no se repite
            nuevo["atras"].push_back({{"que", nombreDe(accion, texto(r, "id"), nuevo, viejo)}, {"ms", marca}, {"piezas", std::move(cambios)}});
            if (nuevo["atras"].size() > 30) nuevo["atras"].erase(0);
        }
    }
    d = std::move(nuevo);
    return {};
}

/// Lo público es lo que leen las teles y la carta, y lo puede leer cualquiera: lo que todavía no empezó no sale.
/// (El precio programado sí va, para que la tele cambie sola con el programa cortado; reglas.json lo reserva
/// para quien tiene la clave.) En `privado`, lo de la ventana: qué va ahora, qué falta, el aumento por confirmar,
/// todos los avisos, y las listas guardadas o fuera de fecha.
json vista(const json& datos, const Momento& m) {
    json d = base(datos, m), faltan = json::array(), ahora = json::array(), avisos = json::array(), todos = json::array();
    const auto falta = [&](const json& id, const std::string& que) { faltan.push_back(json{{"id", id}, {"texto", que}}); };
    std::set<std::string> aLaVista;
    bool todas = d["pantallas"].empty();
    for (const json& p : d["pantallas"]) {
        if (texto(p, "muestra") != "listas") continue;
        if (p["listas"].empty() && !logico(p, "ninguna")) todas = true;
        if (logico(p, "ninguna")) falta(p["id"], llenar(traducir("oficio", "«%1» se quedó sin lista: elegí qué muestra."), {texto(p, "nombre")}));
        for (const json& x : p["listas"]) aLaVista.insert(x.get<std::string>());
    }
    // Una lista guardada se arma sin que la vea nadie: no sale en las teles ni en la carta.
    json listas = json::array(), guardadas = json::array();
    for (const json& l : d["listas"]) (logico(l, "guardada") || !enFecha(l, m.ahoraMs) ? guardadas : listas).push_back(l);
    for (const json& l : listas) {
        if (vigente(l["horario"], m.diaSemana, std::max(0, minutosDe(m.hora)))) ahora.push_back(l["id"]);
        if (l["items"].empty()) falta(l["id"], llenar(traducir("oficio", "«%1» no tiene productos."), {texto(l, "titulo")}));
        else if (!todas && aLaVista.count(texto(l, "id")) == 0)
            falta(l["id"], llenar(traducir("oficio", "«%1» no está en ninguna pantalla."), {texto(l, "titulo")}));
        // Una agenda («Yoga, 18:00») o una lista de servicios no lleva precios: solo falta el que falta entre los que tienen.
        const bool conPrecios = std::any_of(l["items"].begin(), l["items"].end(), [](const json& i) { return leerPrecio(texto(i, "precio")).has_value(); });
        for (const json& i : l["items"])
            if (conPrecios && texto(i, "precio").empty() && !logico(i, "agotado"))
                falta(i["id"], llenar(traducir("oficio", "«%1» no tiene precio."), {texto(i, "nombre")}));
    }
    for (json a : d["avisos"]) {
        const std::int64_t desde = numero(a, "desdeMs"), hasta = numero(a, "hastaMs");
        const bool vencido = hasta > 0 && hasta <= m.ahoraMs;
        if (enFecha(a, m.ahoraMs)) avisos.push_back(a);
        a["estado"] = vencido ? "vencido" : desde > m.ahoraMs ? "despues" : "ahora";
        todos.push_back(std::move(a));
    }
    const json& t = d["turno"];
    json turno = nullptr;
    // El turno de ayer no se ve al abrir.
    if (!texto(t, "numero").empty() && numero(t, "llamadoMs") >= jornadaMs(d, m))
    {
        // El último de cada puesto: lo que repite y deshace cada uno.
        json porPuesto = json::object();
        for (const json& x : t.value("historial", json::array()))
            if (const std::string p = texto(x, "puesto"); !porPuesto.contains(p)) porPuesto[p] = x["numero"];
        if (porPuesto.empty() && !texto(t, "puesto").empty()) porPuesto[texto(t, "puesto")] = t["numero"];
        turno = {{"numero", t["numero"]}, {"puesto", t["puesto"]}, {"llamadoMs", t["llamadoMs"]}, {"ultimos", t["ultimos"]}, {"porPuesto", porPuesto}};
    }
    // Cómo está este local, en pocas palabras, para quien lo mira desde otro (reglas.json: solo con la clave).
    json teles = json::array();
    json aparatos = json::object();
    for (const json& p : d["pantallas"]) {
        const std::string id = texto(p, "id");
        const json x = d["teles"].value(id, json::object());
        // falta: nunca abrió su página; espera: recién abrió el programa y todavía no volvió; caida: andaba y ya no.
        const char* como = x.empty() ? "falta" : !logico(x, "anda") ? "caida" : numero(x, "faltaMs") > 0 ? "espera" : "anda";
        aparatos[id] = {{"estado", como}, {"vistaMs", numero(x, "vistaMs")}, {"copias", numero(x, "copias")}, {"desde", x.value("desde", json::array())}, {"sonido", texto(x, "sonido")}, {"suelta", logico(x, "suelta")}};
        teles.push_back({{"nombre", p["nombre"]}, {"estado", como}, {"vistaMs", numero(x, "vistaMs")}});
    }
    // La hora de la computadora: si todas las teles que andan la ven corrida lo mismo, la corrida es la computadora.
    std::int64_t reloj = 0, menor = 0, mayor = 0;
    int andan = 0;
    for (const auto& [id, x] : d["teles"].items()) {
        if (!logico(x, "anda")) continue;
        const std::int64_t r = numero(x, "relojMin");
        if (andan++ == 0) menor = mayor = r;
        menor = std::min(menor, r), mayor = std::max(mayor, r);
    }
    if (andan > 0 && mayor - menor <= 10 && (menor >= 10 || mayor <= -10)) reloj = menor + (mayor - menor) / 2;
    const json hoja = vistaPlanilla(d);
    const json local = {{"teles", teles},
                        {"planilla", hoja.is_object() ? json{{"estado", hoja["estado"]}, {"desdeMs", hoja["desdeMs"]}, {"distintos", hoja["distintos"].size()}} : json(nullptr)},
                        {"dudas", d["dudas"].size()}};
    return {{"listas", listas},
            {"avisos", avisos},
            {"puestos", d["puestos"]},
            {"pantallas", d["pantallas"]},
            {"turno", turno},
            {"local", local},
            {"lugar", texto(d["lugar"], "id")},
            {"privado",
             {{"ahora", ahora},
              {"relojMin", reloj},
              {"faltan", faltan},
              {"guardadas", guardadas},
              {"avisos", todos},
              {"prueba", d["prueba"]},
              {"horarios", d["horarios"]},
              {"programacion", d["programacion"]},
              {"teles", aparatos},
              {"planilla", hoja},
              {"dudas", d["dudas"]},
              {"ajustes", d["ajustes"]},
              {"locales", d["locales"]},
              {"volver", d["atras"].empty() ? json("") : d["atras"].back()["que"]},
              {"volverMs", d["atras"].empty() ? 0 : numero(d["atras"].back(), "ms")},
              {"lugar", texto(d["lugar"], "nombre")},
              {"toca", escenaProgramada(d, m)}}}};
}

/// Los gráficos «menu», «avisos» y «turno» de las escenas, para quien muestra una escena y no la página de la tele.
json rotulos(const json& v) {
    json out = json::array();
    const json& ahora = v["privado"]["ahora"];
    bool hayMenu = false;
    for (const json& l : v["listas"]) {
        if (std::find(ahora.begin(), ahora.end(), l["id"]) == ahora.end() || l["items"].empty()) continue;
        std::string r;
        int n = 0;
        for (const json& i : l["items"]) {
            if (n++ == 8) break; // los que entran en el gráfico
            r += (r.empty() ? "" : "\n") + texto(i, "nombre") + " | " + (logico(i, "agotado") ? traducirEvento("oficio", "Agotado") : texto(i, "precio"));
        }
        // El horario, solo en lugar del «‹Horario›» de la plantilla: lo que haya escrito la persona queda.
        const json h = l.value("horario", json());
        const std::string desde = h.is_object() ? texto(h, "desde") : "", hasta = h.is_object() ? texto(h, "hasta") : "";
        out.push_back(json{{"grafico", "menu"},
                           {"valores", json{{"titulo", l["titulo"]}, {"renglones", r}}},
                           {"deEjemplo", json{{"bajada", desde.empty() || hasta.empty() ? "" : desde + " – " + hasta}}}});
        hayMenu = true;
        break;
    }
    // Fuera del horario de todas: ni los renglones de la plantilla ni los precios de una lista que ya terminó.
    if (!hayMenu && !v["listas"].empty())
        out.push_back(json{{"grafico", "menu"},
                           {"valores", json::object()},
                           {"deEjemplo", json{{"renglones", ahora.empty() ? traducirEvento("oficio", "Cerrado") : ""}, {"bajada", ""}}}});
    // Los de la sala de espera. Con algo ya cargado, los renglones y el horario de ejemplo no quedan a la vista.
    if (!v["listas"].empty() || !v["avisos"].empty() || v["turno"].is_object()) {
        std::string r;
        int n = 0;
        for (const json& a : v["avisos"]) {
            if (n++ == 8) break;
            r += (r.empty() ? "" : "\n") + texto(a, "texto");
        }
        out.push_back(json{{"grafico", "avisos"},
                           {"valores", r.empty() ? json::object() : json{{"renglones", r}}},
                           {"deEjemplo", json{{"renglones", ""}, {"bajada", ""}}}});
    }
    if (v["turno"].is_object())
        out.push_back(json{{"grafico", "turno"}, {"valores", json{{"titulo", v["turno"]["numero"]}, {"bajada", v["turno"]["puesto"]}}}});
    return out;
}

json vacio() {
    return {{"listas", json::array()},    {"avisos", json::array()},   {"puestos", json::array()}, {"pantallas", json::array()},
            {"turno", turnoVacio()},      {"horarios", json::array()}, {"programacion", false},    {"prueba", nullptr},
            {"teles", json::object()},    {"planilla", nullptr},       {"dudas", json::array()},   {"atras", json::array()},   {"locales", json::array()},
            {"ajustes", ajustesDeFabrica()}, {"lugar", {{"id", ""}, {"nombre", ""}}}};
}

json acciones() {
    return {
        {"precio", "id (o el nombre exacto), precio (como se lee: «$ 3.200»); para después, dia (24/12, mañana, 2026-12-24) y hora (8, 20:30). Si salta a más del doble o a menos de la mitad no sale: queda en privado.dudas, con antes y ahora, hasta duda_si o duda_no"},
        {"precio_cancelar", "id; saca el precio programado"},
        {"duda_si", "id; el precio que esperaba en privado.dudas estaba bien. Solo si la persona lo confirmó"},
        {"duda_no", "id; queda el de antes"},
        {"ajustar", "porcentaje (negativo baja) o monto (una suma fija para todos: 100), redondeo (a múltiplos de; sin él, como ya van los precios; 0, sin redondear), listas: [ids] (sin ellas, todas), dia y hora para después. Primero con probar: true: deja en privado.prueba cada precio, antes y después, sin cambiar nada"},
        {"ajustar_confirmar", "hace el aumento que se probó, si los precios siguen como cuando se probó. privado.prueba.programados: los que ya tienen un precio programado (queda: true, lo conservan)"},
        {"ajustar_cancelar", "lo descarta"},
        {"agotado", "id, agotado: false si volvió a haber; vuelve solo al día siguiente, salvo siempre: true"},
        {"item", "id (para cambiarlo) o lista y nombre; detalle, precio, precioAntes (el tachado de una promoción), destacado"},
        {"lista", "id (para cambiarla), titulo, horario: {dias: [1=lunes … 7=domingo], desde, hasta} o null (siempre), desdeDia, desdeHora, hastaDia, hastaHora (la carta de temporada; vacíos, sin fecha), guardada: true para armarla sin que se vea en ningún lado (queda en privado.guardadas) y false para mostrarla"},
        {"importar", "texto: un producto por renglón con su precio al final, «# Título» empieza otra lista; lista (dónde). Pegarlo de nuevo cambia los precios. Sin título, cambia el producto donde esté"},
        {"planilla", "la usa el plugin de la planilla compartida. Cómo está: privado.planilla (estado, distintos: los que acá no son como allá, sacados, sinTomar)"},
        {"planilla_tomar", "deja todos los precios de este local como en la planilla. Los que se sacaron allá se van de acá si son hasta 3; más, solo con sacar: true, después de nombrarlos (privado.planilla.sacados). Los que la planilla nombra sin precio (sinTomar) no se tocan"},
        {"teles", "la usa la ventana. Cómo está cada una: privado.teles (anda, caida, espera, falta; vistaMs, sonido; suelta: su dirección no dice de qué lugar es). privado.relojMin: minutos que la hora de la computadora va corrida respecto de las teles (0: bien)"},
        {"lugar", "la usa la ventana: de qué lugar son estos datos"},
        {"locales", "la usa el plugin «mis-locales»: cómo están los otros locales, en privado.locales"},
        {"volver", "deshace el último cambio de precios, avisos, listas o teles (privado.volver dice cuál). Los turnos van con turno_anterior"},
        {"aviso", "id (para cambiarlo), texto, urgente (ocupa toda la pantalla en todas las teles hasta que se saque o venza), desdeDia, desdeHora, hastaDia, hastaHora, finDelDia: true (hasta que empiece el día siguiente del local, ajustes.diaEmpieza)"},
        {"pantalla", "id (para cambiarla), nombre (el lugar), muestra: listas | turnos | avisos | vivo, listas: [ids] (sin ellas, todas), vivo (enlace https de YouTube o de un video; con vivoDesdeDia, vivoDesdeHora, vivoHastaDia, vivoHastaHora vuelve sola a los precios), segundos (cada hoja), letra: grande | mediana | columnas (cuántos productos entran), turno: true para ver también el número llamado, fotos: [archivos de la página] que pasan entre las listas o los avisos, monitor: el de esta computadora donde está enchufada, voz: true para que diga el turno, cifras: true para decirlo cifra por cifra"},
        {"sonido_probar", "id de la tele: suena sin llamar a nadie"},
        {"ajustes", "diaEmpieza (HH:MM: a esa hora vuelve lo agotado y los turnos arrancan de cero), turnosHasta (99 para un rollo de dos cifras, 999)"},
        {"puesto", "id (para cambiarlo), nombre (Caja, Consultorio 2), serie (la letra de sus turnos)"},
        {"turno_siguiente", "puesto; llama al que sigue y suena"},
        {"turno_repetir", "puesto; vuelve a llamar al último número de ese puesto"},
        {"turno_anterior", "puesto; deshace el último llamado de ese puesto (no suena)"},
        {"turno_poner", "numero (45 o A 45, nunca un nombre), puesto; un número suelto no mueve la cola, salvo seguir: true o que sea el primero del día de su serie"},
        {"turnos_reiniciar", "de cero; cada día lo hace solo"},
        {"horario", "id (para cambiarlo), escena, desde, hasta (HH:MM), dias (vacío, todos)"},
        {"programacion", "activa: true hace que las escenas cambien solas a su hora"},
        {"mover", "id, lugar (0 = primero)"},
        {"quitar", "id"}};
}
} // namespace

std::string escenaProgramada(const json& d, const Momento& m) {
    const int ahora = minutosDe(m.hora);
    if (ahora < 0 || !d.contains("horarios")) return {};
    for (const json& h : d["horarios"]) // el primero de la lista que toca, manda
        if (vigente(h, m.diaSemana, ahora)) return texto(h, "escena");
    return {};
}

Oficio cartelera() { return {"cartelera", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
