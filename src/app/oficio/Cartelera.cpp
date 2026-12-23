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
// porcentaje respeta esa forma; el que no se entiende («2x1», «consultar») no se toca y se avisa.
// ============================================================================
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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
    return dia.size() == 10 && std::sscanf(dia.c_str(), "%4d-%2d-%2d%c", &a, &m, &d, &sobra) == 3 && a >= 1970 && m >= 1 && m <= 12 &&
           d >= 1 && d <= 31;
}
/// Los días desde 1970 de una fecha (la cuenta de Howard Hinnant).
std::int64_t diaCivil(const std::string& dia) {
    int a = 0, m = 0, d = 0;
    if (std::sscanf(dia.c_str(), "%4d-%2d-%2d", &a, &m, &d) != 3) return 0;
    a -= m <= 2 ? 1 : 0;
    const std::int64_t era = a / 400, y = a - era * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + y * 365 + y / 4 - y / 100 + n - 719468;
}
/// La medianoche de un día. Sin la del evento, se cuenta desde la hora de la máquina.
std::int64_t medianoche(const std::string& dia, const Momento& m) {
    if (m.medianoche) return m.medianoche(dia);
    const std::int64_t hoy = m.ahoraMs - m.ahoraMs % kMinuto - std::max(0, minutosDe(m.hora)) * kMinuto;
    return hoy + (diaCivil(dia) - diaCivil(m.dia)) * kDia;
}
std::int64_t hoyMs(const Momento& m) { return medianoche(m.dia, m); }
/// Mañana a las 0.
std::int64_t mananaMs(const Momento& m) { return hoyMs(m) + kDia; }

/// El instante de `dia` (vacío = hoy) y `hora`. nullopt si alguno está mal escrito.
std::optional<std::int64_t> instante(const std::string& dia, const std::string& hora, const Momento& m) {
    const int min = minutosDe(hora.empty() ? "00:00" : hora);
    if (min < 0 || (!dia.empty() && !diaValido(dia))) return std::nullopt;
    return medianoche(dia.empty() ? m.dia : dia, m) + min * kMinuto;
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
    // «3.5» en una lista con centavos es 3,50: el punto del teclado del teléfono vale por el separador de la lista.
    n->antes = c->antes;
    n->despues = c->despues;
    if (n->miles == 0) n->miles = c->miles != 0 ? c->miles : miles;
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
    for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios"})
        if (!d.contains(k) || !d[k].is_array()) d[k] = json::array();
    for (const auto& [k, v] : {std::pair{"prueba", json(nullptr)}, std::pair{"programacion", json(false)}})
        if (!d.contains(k)) d[k] = v;
    d["turno"] = conTodo(turnoVacio(), d.value("turno", json()));
    for (json& p : d["puestos"]) p = conTodo({{"id", ""}, {"nombre", ""}, {"serie", ""}}, p);
    for (json& a : d["avisos"]) a = conTodo({{"id", ""}, {"texto", ""}, {"desdeMs", 0}, {"hastaMs", 0}, {"urgente", false}}, a);
    for (json& p : d["pantallas"])
        p = conTodo({{"id", ""}, {"nombre", ""}, {"muestra", "listas"}, {"listas", json::array()}, {"vivo", ""}, {"segundos", 12}, {"fotos", json::array()}, {"voz", false}}, p);
    for (json& l : d["listas"]) {
        l = conTodo({{"id", ""}, {"titulo", ""}, {"horario", nullptr}, {"items", json::array()}}, l);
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

std::string idLibre(const json& d, char letra) {
    int mayor = 0;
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
    return letra + std::to_string(mayor + 1);
}

std::string enMinuscula(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
/// Por id o, si es uno solo, por nombre: el asistente y la persona dicen «la medialuna».
json* buscar(json& lista, const std::string& cual, const char* nombre) {
    json* hallado = nullptr;
    int cuantos = 0;
    for (json& x : lista) {
        if (texto(x, "id") == cual) return &x;
        if (!cual.empty() && enMinuscula(texto(x, nombre)) == enMinuscula(cual)) hallado = &x, ++cuantos;
    }
    return cuantos == 1 ? hallado : nullptr;
}
json* buscarItem(json& d, const std::string& cual) {
    json* hallado = nullptr;
    int cuantos = 0;
    for (json& l : d["listas"])
        for (json& i : l["items"]) {
            if (texto(i, "id") == cual) return &i;
            if (!cual.empty() && enMinuscula(texto(i, "nombre")) == enMinuscula(cual)) hallado = &i, ++cuantos;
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

/// Deja un horario limpio. "" o el error.
std::string ponerHorario(json& l, const json& h) {
    if (h.is_null()) return l["horario"] = nullptr, "";
    if (!h.is_object()) return traducir("oficio", "El horario va con días, desde y hasta.");
    const std::string desde = texto(h, "desde"), hasta = texto(h, "hasta");
    if (desde.empty() != hasta.empty() || (!desde.empty() && (minutosDe(desde) < 0 || minutosDe(hasta) < 0)))
        return traducir("oficio", "Las horas van como 08:00 y 12:00.");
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
std::string escribirTurno(const std::string& serie, int n) { return serie.empty() ? std::to_string(n) : serie + " " + std::to_string(n); }

void llamar(json& t, const std::string& numero, const std::string& puesto, std::int64_t ahora) {
    if (!texto(t, "numero").empty()) {
        t["ultimos"].insert(t["ultimos"].begin(), json{{"numero", t["numero"]}, {"puesto", t["puesto"]}});
        if (t["ultimos"].size() > kUltimos) t["ultimos"].erase(t["ultimos"].begin() + kUltimos, t["ultimos"].end());
    }
    t["numero"] = numero;
    t["puesto"] = puesto;
    t["llamadoMs"] = ahora;
}

json turnos(json d, const std::string& accion, const json& args, const Momento& m) {
    json& t = d["turno"];
    // Cada día empieza de cero: el de ayer no se llama hoy.
    if (numero(t, "llamadoMs") > 0 && numero(t, "llamadoMs") < hoyMs(m)) t = turnoVacio();
    std::string puesto = texto(args, "puesto"), serie;
    if (!puesto.empty()) {
        if (json* p = buscar(d["puestos"], puesto, "nombre")) {
            puesto = texto(*p, "nombre");
            serie = texto(*p, "serie");
        } else if (!d["puestos"].empty()) return falla(noEsta(puesto));
    }
    if (accion == "turno_siguiente") {
        if (puesto.empty() && d["puestos"].size() == 1) puesto = texto(d["puestos"][0], "nombre"), serie = texto(d["puestos"][0], "serie");
        if (puesto.empty() && !d["puestos"].empty()) return falla(traducir("oficio", "Decí a qué lugar tiene que ir."));
        // Un doble toque no saltea a una persona.
        if (texto(t, "puesto") == puesto && m.ahoraMs - numero(t, "llamadoMs") < kDobleToque) return {{"ok", true}, {"datos", d}};
        const int n = static_cast<int>(numero(t["cuentas"], serie.c_str())) + 1;
        t["cuentas"][serie] = n > 999 ? 1 : n;
        llamar(t, escribirTurno(serie, static_cast<int>(numero(t["cuentas"], serie.c_str()))), puesto, m.ahoraMs);
    } else if (accion == "turno_poner") {
        const auto x = leerTurno(texto(args, "numero"));
        if (!x) return falla(traducir("oficio", "El turno es un número, solo o con una letra: 45 o A 45. En pantalla no van nombres."));
        t["cuentas"][x->first] = x->second;
        llamar(t, escribirTurno(x->first, x->second), puesto.empty() ? texto(t, "puesto") : puesto, m.ahoraMs);
    } else if (accion == "turno_repetir") {
        if (texto(t, "numero").empty()) return falla(traducir("oficio", "Todavía no se llamó ningún turno."));
        t["llamadoMs"] = std::max(m.ahoraMs, numero(t, "llamadoMs") + 1);
    } else if (accion == "turno_anterior") {
        if (texto(t, "numero").empty()) return falla(traducir("oficio", "No hay un turno anterior."));
        // Fue un llamado de más: el que se deshace vuelve a ser el próximo de su serie.
        if (const auto x = leerTurno(texto(t, "numero"))) t["cuentas"][x->first] = std::max(0, x->second - 1);
        const bool habia = !t["ultimos"].empty(); // si era el primero del día, no queda ninguno a la vista
        t["numero"] = habia ? t["ultimos"][0]["numero"] : json("");
        t["puesto"] = habia ? t["ultimos"][0]["puesto"] : json("");
        t["llamadoMs"] = m.ahoraMs;
        if (habia) t["ultimos"].erase(t["ultimos"].begin());
    } else { // turnos_reiniciar
        t = turnoVacio();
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
        if (titulo || lista == nullptr) {
            const std::string t = !titulo ? traducir("oficio", "Carta") : recortar(r[0] == '#' ? r.substr(1) : r.substr(0, r.size() - 1));
            lista = buscar(d["listas"], t, "titulo");
            if (lista == nullptr) {
                d["listas"].push_back({{"id", idLibre(d, 'l')}, {"titulo", t}, {"horario", nullptr}, {"items", json::array()}});
                lista = &d["listas"].back();
            }
            if (titulo) continue;
        }
        const auto [nombre, detalle, precio] = partirRenglon(r);
        if (nombre.empty()) continue;
        if (precio == "Precio" || precio == "precio" || precio == "PRECIO" || precio == "Price" || precio == "price") continue; // el encabezado de la planilla
        // Pegar de nuevo la planilla cambia los precios, no duplica la carta.
        if (json* i = buscar((*lista)["items"], nombre, "nombre")) {
            // «1300» solo, como sale de una planilla, toma la forma de los demás: «$ 1.300».
            if (const std::string p = precio.empty() ? "" : precioParecido(d, *i, precio); !p.empty() && texto(*i, "precio") != p)
                (*i)["precio"] = p, (*i)["proximo"] = nullptr;
            if (!detalle.empty()) (*i)["detalle"] = detalle;
            algo = true;
            continue;
        }
        json i = itemNuevo();
        i["id"] = idLibre(d, 'i');
        i["nombre"] = nombre;
        i["detalle"] = detalle;
        i["precio"] = precio.empty() ? "" : precioParecido(d, i, precio);
        (*lista)["items"].push_back(std::move(i));
        algo = true;
    }
    if (!algo) return falla(traducir("oficio", "No encontré productos en ese texto."));
    return {{"ok", true}, {"datos", d}};
}

json ajustar(json d, const json& args, const Momento& m) {
    const auto it = args.find("porcentaje");
    const double pc = it != args.end() && it->is_number() ? it->get<double>() : 0;
    if (!std::isfinite(pc) || pc == 0 || pc <= -90 || pc > 500) return falla(traducir("oficio", "Decí cuánto: un porcentaje entre -90 y 500."));
    const auto r = args.find("redondeo");
    const bool dicho = r != args.end() && r->is_number();
    const double paso = dicho ? r->get<double>() : 0;
    if (!std::isfinite(paso) || paso < 0 || paso > 1e9) return falla(traducir("oficio", "Ese redondeo no sirve: es un número, como 50 o 0,50."));
    std::optional<std::int64_t> desde;
    if (args.contains("dia") || args.contains("hora")) {
        desde = instante(texto(args, "dia"), texto(args, "hora"), m);
        if (!desde || *desde <= m.ahoraMs) return falla(traducir("oficio", "Ese día y esa hora ya pasaron, o están mal escritos."));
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
            precios.push_back(p->centavos);
        }
    }
    const std::int64_t redondeo = dicho ? std::llround(paso * 100) : pasoDeSiempre(precios);
    json cambios = json::array(), sin = json::array(), original = d;
    for (json& l : d["listas"]) {
        if (!cuales.empty() && cuales.count(texto(l, "id")) == 0) continue;
        for (json& i : l["items"]) {
            const std::string antes = texto(i, "precio");
            const auto p = leerPrecio(antes);
            if (!p || p->centavos == 0) {
                sin.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"precio", antes}});
                continue;
            }
            // Lo más fino, al centavo si la lista usa centavos; si no, al entero.
            const std::int64_t minimo = p->decimales > 0 ? 1 : 100;
            const std::int64_t centavos = std::max(minimo, redondeo);
            const std::string ahora = escribirPrecio(*p, ajustado(p->centavos, pc, centavos));
            if (ahora == antes) continue;
            cambios.push_back({{"id", i["id"]}, {"nombre", i["nombre"]}, {"antes", antes}, {"ahora", ahora}});
            if (desde) i["proximo"] = {{"precio", ahora}, {"desdeMs", *desde}};
            else i["precio"] = ahora, i["precioAntes"] = "", i["proximo"] = nullptr;
        }
    }
    if (cambios.empty()) return falla(traducir("oficio", "Ningún precio cambia con ese porcentaje."));
    d["prueba"] = nullptr;
    // Probar no toca ningún precio: deja la lista de antes y después para leerla y decir que sí.
    if (logico(args, "probar")) {
        json pedido = args;
        pedido.erase("probar");
        original["prueba"] = {{"pedido", pedido}, {"cambios", cambios}, {"sinCambiar", sin}};
        d = std::move(original);
    }
    return {{"ok", true}, {"datos", d}};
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
        json* l = elegir(d["listas"], {{"id", ""}, {"titulo", ""}, {"horario", nullptr}, {"items", json::array()}}, 'l', "titulo");
        if (l == nullptr) return falla(noEsta(id));
        escribirTextos(*l, args, {"titulo"});
        if (texto(*l, "titulo").empty()) return falla(traducir("oficio", "Poné un título para la lista."));
        if (args.contains("horario"))
            if (const std::string e = ponerHorario(*l, args["horario"]); !e.empty()) return falla(e);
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
        if (args.contains("precio")) (*i)["proximo"] = nullptr;
        const std::string precio = precioParecido(d, *i, texto(args, "precio")), antes = precioParecido(d, *i, texto(args, "precioAntes"));
        escribirTextos(*i, args, {"nombre", "detalle"});
        if (args.contains("precio")) (*i)["precio"] = precio;
        if (args.contains("precioAntes")) (*i)["precioAntes"] = antes;
        if (args.contains("destacado")) (*i)["destacado"] = logico(args, "destacado");
        return listo((*i)["id"]);
    }
    if (accion == "precio") {
        json* i = buscarItem(d, id);
        if (i == nullptr) return falla(noEsta(id));
        const std::string precio = precioParecido(d, *i, texto(args, "precio"));
        if (precio.empty()) return falla(traducir("oficio", "Poné el precio nuevo."));
        if (args.contains("dia") || args.contains("hora")) {
            const auto desde = instante(texto(args, "dia"), texto(args, "hora"), m);
            if (!desde || *desde <= m.ahoraMs) return falla(traducir("oficio", "Ese día y esa hora ya pasaron, o están mal escritos."));
            (*i)["proximo"] = {{"precio", precio}, {"desdeMs", *desde}};
        } else {
            (*i)["precio"] = precio;
            (*i)["precioAntes"] = "";
            (*i)["proximo"] = nullptr;
        }
        return listo((*i)["id"]);
    }
    if (accion == "agotado") {
        json* i = buscarItem(d, id);
        if (i == nullptr) return falla(noEsta(id));
        const bool si = !args.contains("agotado") || logico(args, "agotado");
        (*i)["agotado"] = si;
        // De fábrica, hasta mañana: lo que se terminó hoy no aparece agotado al abrir.
        (*i)["agotadoHastaMs"] = si && !logico(args, "siempre") ? mananaMs(m) : 0;
        return listo((*i)["id"]);
    }
    if (accion == "aviso") {
        json* a = elegir(d["avisos"], {{"id", ""}, {"texto", ""}, {"desdeMs", 0}, {"hastaMs", 0}, {"urgente", false}}, 'a', "texto");
        if (a == nullptr) return falla(noEsta(id));
        escribirTextos(*a, args, {"texto"});
        if (texto(*a, "texto").empty()) return falla(traducir("oficio", "Escribí el aviso."));
        if (args.contains("urgente")) (*a)["urgente"] = logico(args, "urgente");
        const auto poner = [&](const char* dia, const char* hora, const char* en) {
            if (!args.contains(dia) && !args.contains(hora)) return true;
            if (texto(args, dia).empty() && texto(args, hora).empty()) return (*a)[en] = 0, true;
            const auto x = instante(texto(args, dia), texto(args, hora), m);
            // Un «hasta» con día y sin hora vale ese día entero.
            if (x) (*a)[en] = *x + (std::string_view(en) == "hastaMs" && texto(args, hora).empty() ? kDia : 0);
            return x.has_value();
        };
        if (!poner("desdeDia", "desdeHora", "desdeMs") || !poner("hastaDia", "hastaHora", "hastaMs"))
            return falla(traducir("oficio", "El día va como 2026-03-14 y la hora como 18:00."));
        const std::int64_t hasta = numero(*a, "hastaMs");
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
        json* p = elegir(d["pantallas"], {{"id", ""}, {"nombre", ""}, {"muestra", "listas"}, {"listas", json::array()}, {"vivo", ""}, {"segundos", 12}, {"fotos", json::array()}, {"voz", false}},
                         'p', "nombre");
        if (p == nullptr) return falla(noEsta(id));
        escribirTextos(*p, args, {"nombre", "vivo"});
        if (texto(*p, "nombre").empty()) return falla(traducir("oficio", "Ponele a la pantalla el nombre del lugar donde está."));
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
        if (args.contains("voz")) (*p)["voz"] = args["voz"].is_boolean() && args["voz"].get<bool>();
        if (args.contains("segundos")) (*p)["segundos"] = std::clamp<std::int64_t>(numero(args, "segundos", 12), 5, 600);
        if (texto(*p, "muestra") == "vivo" && texto(*p, "vivo").rfind("https://", 0) != 0)
            return falla(traducir("oficio", "Para un vivo hace falta su enlace, que empieza con https://."));
        return listo((*p)["id"]);
    }
    if (accion == "quitar") {
        for (const char* k : {"listas", "avisos", "puestos", "pantallas", "horarios"})
            for (std::size_t n = 0; n < d[k].size(); ++n) {
                if (texto(d[k][n], "id") == id && !id.empty()) {
                    d[k].erase(n);
                    if (std::string_view(k) == "listas") // una tele no sigue apuntando a una lista que no está
                        for (json& p : d["pantallas"]) {
                            json quedan = json::array();
                            for (const json& x : p["listas"])
                                if (x != json(id)) quedan.push_back(x);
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
        const json pedido = d["prueba"]["pedido"];
        d["prueba"] = nullptr;
        return accion == "ajustar_cancelar" ? listo() : ajustar(std::move(d), pedido, m);
    }
    if (accion == "horario") {
        const std::string escena = texto(args, "escena"), desde = texto(args, "desde"), hasta = texto(args, "hasta");
        if (escena.empty()) return falla(traducir("oficio", "Falta qué escena se muestra."));
        json* h = elegir(d["horarios"], {{"id", ""}, {"escena", ""}, {"dias", json::array()}, {"desde", ""}, {"hasta", ""}}, 'h', "escena");
        if (h == nullptr) return falla(noEsta(id));
        json franja;
        if (const std::string e = ponerHorario(franja, args); !e.empty()) return falla(e);
        if (franja["horario"].is_null() || desde.empty()) return falla(traducir("oficio", "Las horas van como 08:00 y 12:00."));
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

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    json r = resolver(d, accion, a, m);
    if (!r["ok"].get<bool>()) return texto(r, "error");
    d = std::move(r["datos"]);
    return {};
}

/// Lo público es lo que leen las teles y la carta. En `privado`, lo de la ventana: qué va ahora, qué falta,
/// el aumento por confirmar y todos los avisos.
json vista(const json& datos, const Momento& m) {
    json d = base(datos, m), faltan = json::array(), ahora = json::array(), avisos = json::array(), todos = json::array();
    const auto falta = [&](const json& id, const std::string& que) { faltan.push_back(json{{"id", id}, {"texto", que}}); };
    std::set<std::string> aLaVista;
    bool todas = d["pantallas"].empty();
    for (const json& p : d["pantallas"]) {
        if (texto(p, "muestra") != "listas") continue;
        if (p["listas"].empty()) todas = true;
        for (const json& x : p["listas"]) aLaVista.insert(x.get<std::string>());
    }
    // Una lista guardada se arma sin que la vea nadie: no sale en las teles ni en la carta.
    json listas = json::array(), guardadas = json::array();
    for (const json& l : d["listas"]) (logico(l, "guardada") ? guardadas : listas).push_back(l);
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
        if (!vencido) avisos.push_back(a);
        a["estado"] = vencido ? "vencido" : desde > m.ahoraMs ? "despues" : "ahora";
        todos.push_back(std::move(a));
    }
    const json& t = d["turno"];
    json turno = nullptr;
    // El turno de ayer no se ve al abrir.
    if (!texto(t, "numero").empty() && numero(t, "llamadoMs") >= hoyMs(m))
        turno = {{"numero", t["numero"]}, {"puesto", t["puesto"]}, {"llamadoMs", t["llamadoMs"]}, {"ultimos", t["ultimos"]}};
    return {{"listas", listas},
            {"avisos", avisos},
            {"puestos", d["puestos"]},
            {"pantallas", d["pantallas"]},
            {"turno", turno},
            {"privado",
             {{"ahora", ahora},
              {"faltan", faltan},
              {"guardadas", guardadas},
              {"avisos", todos},
              {"prueba", d["prueba"]},
              {"horarios", d["horarios"]},
              {"programacion", d["programacion"]},
              {"toca", escenaProgramada(d, m)}}}};
}

/// Los gráficos «menu» y «turno» de las escenas, para quien muestra una escena y no la página de la tele.
json rotulos(const json& v) {
    json out = json::array();
    const json& ahora = v["privado"]["ahora"];
    for (const json& l : v["listas"]) {
        if (std::find(ahora.begin(), ahora.end(), l["id"]) == ahora.end() || l["items"].empty()) continue;
        std::string r;
        int n = 0;
        for (const json& i : l["items"]) {
            if (n++ == 8) break; // los que entran en el gráfico
            r += (r.empty() ? "" : "\n") + texto(i, "nombre") + " | " + (logico(i, "agotado") ? traducirEvento("oficio", "Agotado") : texto(i, "precio"));
        }
        out.push_back(json{{"grafico", "menu"}, {"valores", json{{"titulo", l["titulo"]}, {"renglones", r}}}});
        break;
    }
    if (v["turno"].is_object())
        out.push_back(json{{"grafico", "turno"}, {"valores", json{{"titulo", v["turno"]["numero"]}, {"bajada", v["turno"]["puesto"]}}}});
    return out;
}

json vacio() {
    return {{"listas", json::array()},    {"avisos", json::array()},   {"puestos", json::array()}, {"pantallas", json::array()},
            {"turno", turnoVacio()},      {"horarios", json::array()}, {"programacion", false},    {"prueba", nullptr}};
}

json acciones() {
    return {
        {"precio", "id (o el nombre exacto), precio (como se lee: «$ 3.200»); para después, dia (AAAA-MM-DD) y hora (HH:MM)"},
        {"ajustar", "porcentaje (negativo baja), redondeo (a múltiplos de; sin él, como ya van los precios; 0, sin redondear), listas: [ids] (sin ellas, todas), dia y hora para después. Primero con probar: true: deja en privado.prueba cada precio, antes y después, sin cambiar nada"},
        {"ajustar_confirmar", "hace el aumento que se probó"},
        {"ajustar_cancelar", "lo descarta"},
        {"agotado", "id, agotado: false si volvió a haber; vuelve solo mañana, salvo siempre: true"},
        {"item", "id (para cambiarlo) o lista y nombre; detalle, precio, precioAntes (el tachado de una promoción), destacado"},
        {"lista", "id (para cambiarla), titulo, horario: {dias: [1=lunes … 7=domingo], desde, hasta} o null (siempre), guardada: true para armarla sin que se vea en ningún lado (queda en privado.guardadas) y false para mostrarla"},
        {"importar", "texto: un producto por renglón con su precio al final, «# Título» empieza otra lista; lista (dónde). Pegarlo de nuevo cambia los precios"},
        {"aviso", "id (para cambiarlo), texto, urgente (ocupa la pantalla), desdeDia, desdeHora, hastaDia, hastaHora"},
        {"pantalla", "id (para cambiarla), nombre (el lugar), muestra: listas | turnos | avisos | vivo, listas: [ids] (sin ellas, todas), vivo (enlace https de YouTube o de un video), segundos (cada hoja), fotos: [archivos de la página] que pasan entre las listas o los avisos, voz: true para que diga el turno"},
        {"puesto", "id (para cambiarlo), nombre (Caja, Consultorio 2), serie (la letra de sus turnos)"},
        {"turno_siguiente", "puesto; llama al que sigue y suena"},
        {"turno_repetir", "vuelve a sonar"},
        {"turno_anterior", "deshace el último llamado"},
        {"turno_poner", "numero (45 o A 45, nunca un nombre), puesto"},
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
