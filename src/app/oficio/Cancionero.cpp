#include "oficio/Cancionero.hpp"
#include "oficio/Oficio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "i18n/I18nTexto.hpp"

namespace ba::app::oficio::letras {

namespace {

constexpr std::size_t kTextoMaximo = 40000;
constexpr std::size_t kItemsMaximo = 300;

std::string tr(const char* texto) { return ba::i18n::traducir("cancionero", texto); }

std::string recortar(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

/// Cuántas letras se ven (los caracteres de UTF-8, no los bytes).
int largo(const std::string& s) {
    return static_cast<int>(
        std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0U) != 0x80U; }));
}

/// Cuántos renglones ocupa en pantalla.
int ocupa(const std::string& renglon) { return std::max(1, (largo(renglon) + kAncho - 1) / kAncho); }

std::vector<std::string> renglonesDe(const std::string& s) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i <= s.size()) {
        const std::size_t f = std::min(s.find('\n', i), s.size());
        out.push_back(recortar(s.substr(i, f - i)));
        i = f + 1;
    }
    return out;
}

std::string unir(const std::vector<std::string>& v, const char* con) {
    std::string s;
    for (const std::string& x : v)
        s += (s.empty() ? "" : con) + x;
    return s;
}

/// Reparte renglones en láminas que entran, parejas: cuatro van dos y dos, no tres y uno.
std::vector<std::string> laminas(const std::vector<std::string>& renglones) {
    int total = 0;
    for (const std::string& r : renglones)
        total += ocupa(r);
    const int cuantas = std::max(1, (total + kRenglones - 1) / kRenglones);
    const int meta = (total + cuantas - 1) / cuantas;
    std::vector<std::string> out, esta;
    int van = 0;
    for (const std::string& r : renglones) {
        if (!esta.empty() && (van + ocupa(r) > kRenglones || van >= meta)) {
            out.push_back(unir(esta, "\n"));
            esta.clear();
            van = 0;
        }
        esta.push_back(r);
        van += ocupa(r);
    }
    if (!esta.empty()) out.push_back(unir(esta, "\n"));
    return out;
}

/// En minúsculas, también las letras con tilde del latín (dos bytes en UTF-8, del mismo largo).
std::string minusculas(std::string s) {
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        const bool tilde =
            i > 0 && static_cast<unsigned char>(s[i - 1]) == 0xC3 && c >= 0x80 && c <= 0x9E && c != 0x97;
        if ((c >= 'A' && c <= 'Z') || tilde) s[i] = static_cast<char>(c + 32);
    }
    return s;
}

/// Si el renglón es un título de parte («Estribillo:», «[Coro]», «Verse 2»), de qué clase es;
/// si no, "". `resto`: lo que venga después de los dos puntos en el mismo renglón.
std::string claseDe(const std::string& renglon, std::string& resto) {
    static const std::vector<std::pair<std::string, std::string>> nombres = {
        {"estribillo", "estribillo"}, {"coro", "estribillo"}, {"refrain", "estribillo"},
        {"chorus", "estribillo"},     {"puente", "puente"},   {"bridge", "puente"},
        {"estrofa", "estrofa"},       {"verso", "estrofa"},   {"verse", "estrofa"}};
    const bool corchetes = renglon.size() > 2 && renglon.front() == '[' && renglon.back() == ']';
    const std::string r = corchetes ? recortar(renglon.substr(1, renglon.size() - 2)) : renglon;
    const std::string m = minusculas(r);
    for (const auto& [nombre, clase] : nombres) {
        if (m.rfind(nombre, 0) != 0) continue;
        std::size_t i = nombre.size();
        while (i < r.size() && (r[i] == ' ' || (r[i] >= '0' && r[i] <= '9')))
            ++i;
        // Un verso que empieza con «Coro de ángeles…» es letra: el título termina ahí o en «:».
        if (i < r.size() && r[i] != ':') continue;
        resto = i < r.size() ? recortar(r.substr(i + 1)) : std::string();
        return clase;
    }
    return {};
}

std::string texto(const json& j, const char* clave) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
bool si(const json& j, const char* clave, bool porDefecto = false) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : porDefecto;
}

bool entera(const json& j, const char* clave) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_number_integer();
}

int lugarDe(const json& lista, const std::string& id) {
    for (std::size_t i = 0; i < lista.size(); ++i)
        if (texto(lista[i], "id") == id) return static_cast<int>(i);
    return -1;
}

/// La biblioteca es de la instalación y `serie` del proyecto: un proyecto nuevo empieza de cero y
/// encuentra cantos ya guardados, así que el número se busca hasta dar con uno libre.
std::string idNuevo(json& d, const char* letra) {
    std::int64_t n = d.value("serie", std::int64_t{0});
    std::string id;
    const auto usado = [&d, &id]() {
        for (const json& c : d["biblioteca"])
            if (c["id"] == id) return true;
        for (const json& it : d["orden"])
            if (it["id"] == id || it["canto"] == id) return true;
        return false;
    };
    do
        id = letra + std::to_string(++n);
    while (usado());
    d["serie"] = n;
    return id;
}

std::string idDeMarca(const json& d) {
    int n = 0;
    for (const json& m : d["marcas"])
        n = std::max(n, std::atoi(texto(m, "id").c_str() + 1));
    return "m" + std::to_string(n + 1);
}

/// Los datos con todas sus claves y tipos: un archivo viejo o editado a mano no rompe nada.
/// Lo que se puede elegir de la pantalla de la sala. El primero es el de fábrica.
const std::vector<std::pair<std::string, std::vector<std::string>>>& opcionesDeSala() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> o = {
        {"tema", {"programa", "oscuro", "claro", "propio"}},
        {"alineacion", {"centro", "izquierda"}},
        {"lugar", {"centro", "abajo"}},
        {"tipografia", {"sans", "serif"}}};
    return o;
}
constexpr int kTamanoMinimo = 48, kTamanoMaximo = 140;

bool esColor(const std::string& s) {
    return s.size() == 7 && s[0] == '#' &&
           s.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
}
/// Cuánto se distinguen dos colores, de 1 a 21 (la cuenta de la WCAG).
double contraste(const std::string& a, const std::string& b) {
    const auto luz = [](const std::string& c) {
        double total = 0;
        const double peso[] = {0.2126, 0.7152, 0.0722};
        for (std::size_t i = 0; i < 3; ++i) {
            const double v = std::stoi(c.substr(1 + 2 * i, 2), nullptr, 16) / 255.0;
            total += peso[i] * (v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4));
        }
        return total;
    };
    const double x = luz(a), y = luz(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

/// Cambia en `sala` lo que venga bien en `a`. "" o qué no se entendió.
std::string ponerSala(json& sala, const json& a) {
    for (const auto& [clave, valores] : opcionesDeSala()) {
        if (!a.contains(clave)) continue;
        const std::string v = texto(a, clave.c_str());
        if (std::find(valores.begin(), valores.end(), v) == valores.end())
            return ba::i18n::llenar(tr("«%1» tiene que ser una de estas: %2."), {clave, unir(valores, ", ")});
        sala[clave] = v;
    }
    for (const char* k : {"fondo", "letra", "acento"}) {
        if (!a.contains(k)) continue;
        if (!esColor(texto(a, k))) return tr("El color va con el numeral y seis cifras, como #5a1537.");
        sala[k] = texto(a, k);
    }
    if (a.contains("tamano")) {
        if (!a["tamano"].is_number()) return tr("El tamaño de la letra es un número.");
        sala["tamano"] = static_cast<int>(
            std::clamp(a["tamano"].get<double>(), double{kTamanoMinimo}, double{kTamanoMaximo}));
    }
    for (const char* k : {"cartel", "licencia", "imagen"}) {
        if (!a.contains(k)) continue;
        if (!a[k].is_string()) return ba::i18n::llenar(tr("«%1» es un texto."), {k});
        if (largo(texto(a, k)) > 400) return tr("Ese texto es demasiado largo.");
        sala[k] = recortar(texto(a, k));
    }
    for (const char* k : {"mayusculas", "titulo", "sigue", "credito", "transmision"})
        sala[k] = si(a, k, si(sala, k));
    return {};
}
/// Los colores de los dos temas que no dependen de nada; los otros los trae quien elige.
void coloresDelTema(json& sala) {
    const std::string t = texto(sala, "tema");
    if (t != "oscuro" && t != "claro") return;
    const bool claro = t == "claro";
    sala["fondo"] = claro ? "#ffffff" : "#000000";
    sala["letra"] = claro ? "#111111" : "#ffffff";
    sala["acento"] = claro ? "#7a4b00" : "#e8c15a";
}

json sanos(const json& d) {
    json s = vacio();
    if (!d.is_object()) return s;
    if (d.contains("sala") && d["sala"].is_object()) {
        // De a uno: lo que esté roto queda como de fábrica y no arrastra al resto.
        for (const auto& [k, v] : d["sala"].items()) {
            json una = s["sala"];
            if (ponerSala(una, json{{k, v}}).empty()) s["sala"] = std::move(una);
        }
    }
    for (const char* k : {"biblioteca", "orden"})
        if (d.contains(k) && d[k].is_array())
            for (const json& x : d[k])
                if (x.is_object() && !texto(x, "id").empty()) s[k].push_back(x);
    for (json& it : s["orden"])
        if (!it.contains("partes") || !it["partes"].is_array()) it["partes"] = json::array();
    if (d.contains("marcas") && d["marcas"].is_array())
        for (const json& m : d["marcas"])
            if (m.is_object() && !texto(m, "id").empty() && entera(m, "seg") && entera(m, "fin") &&
                entera(m, "graba"))
                s["marcas"].push_back(m);
    if (d.contains("serie") && d["serie"].is_number_integer()) s["serie"] = d["serie"];
    for (const char* k : {"silencio", "tapado", "alTerminar"})
        s[k] = si(d, k);
    if (d.contains("tapados") && d["tapados"].is_array())
        for (const json& t : d["tapados"])
            if (t.is_object() && entera(t, "graba") && entera(t, "de") && entera(t, "a"))
                s["tapados"].push_back(t);
    if (d.contains("hora")) s["hora"] = texto(d, "hora"); // la pone la vista, no se guarda
    if (const std::string q = texto(d, "proyector"); q == "cartel" || q == "negro") s["proyector"] = q;
    for (const char* k : {"limpioMs", "grabaMs"})
        if (d.contains(k) && d[k].is_number_integer()) s[k] = d[k];
    if (d.contains("traer") && d["traer"].is_object()) s["traer"] = d["traer"];
    if (d.contains("tramos") && d["tramos"].is_array())
        for (const json& t : d["tramos"])
            if (t.is_object() && !texto(t, "archivo").empty() && entera(t, "graba")) s["tramos"].push_back(t);
    if (d.contains("actual") && d["actual"].is_object()) {
        const int i = lugarDe(s["orden"], texto(d["actual"], "item"));
        if (i >= 0) {
            const std::string parte = texto(d["actual"], "parte");
            const bool esta = lugarDe(s["orden"][i]["partes"], parte) >= 0;
            s["actual"] = {{"item", texto(d["actual"], "item")}, {"parte", esta ? parte : std::string()}};
            s["visible"] = si(d, "visible");
            s["empezado"] = si(d, "empezado");
            s["vuelve"] = texto(d, "vuelve");
        }
    }
    return s;
}

/// Dónde se está: el item y la parte (-1 si no hay).
struct Lugar {
    int item = -1;
    int parte = -1;
};
Lugar lugar(const json& d) {
    Lugar l;
    if (!d["actual"].is_object()) return l;
    l.item = lugarDe(d["orden"], texto(d["actual"], "item"));
    if (l.item >= 0) l.parte = lugarDe(d["orden"][l.item]["partes"], texto(d["actual"], "parte"));
    return l;
}

/// Se para en el item `i` sin mostrar nada todavía.
void pararseEn(json& d, int i) {
    d["vuelve"] = "";
    d["visible"] = false;
    if (i < 0 || i >= static_cast<int>(d["orden"].size())) return; // el final: queda en el último, limpio
    d["actual"] = {{"item", d["orden"][i]["id"]}, {"parte", ""}};
}
/// Un momento no tiene letra: deja la imagen limpia y, si es quieto, empieza el silencio.
void mostrar(json& d, int i, int parte) {
    const json& it = d["orden"][i];
    d["actual"] = {{"item", it["id"]},
                   {"parte", parte >= 0 ? texto(it["partes"][parte], "id") : std::string()}};
    d["visible"] = true;
    if (texto(it, "tipo") == "momento") {
        d["visible"] = false;
        if (si(it, "quieto")) d["silencio"] = true;
    }
    // Se tapa sola al llegar; destaparla la decide una persona (acción «tapar»).
    if (si(it, "noSale")) {
        d["tapado"] = true;
        d["alTerminar"] = false; // aunque ya estuviera tapado para terminar
    }
    // Con letra para mostrar, el proyector deja el cartel o el negro.
    if (parte >= 0) d["proyector"] = "letra";
}

/// Lo que haría «siguiente» ahora, sin hacerlo.
struct Paso {
    std::string que; ///< silencio | mostrar | limpiar | fin
    int item = -1;
    int parte = -1;
};
Paso siguientePaso(const json& d) {
    if (si(d, "silencio")) return {"silencio"};
    const int cuantos = static_cast<int>(d["orden"].size());
    if (cuantos == 0) return {"fin"};
    const Lugar l = lugar(d);
    if (l.item < 0) return {"mostrar", 0, d["orden"][0]["partes"].empty() ? -1 : 0};
    const json& it = d["orden"][l.item];
    const int partes = static_cast<int>(it["partes"].size());
    // Parado antes de empezar este item (nada de él se mostró).
    const bool momento = texto(it, "tipo") == "momento";
    const bool empezado = si(d, "visible") || l.parte >= 0 || si(d, "empezado");
    if (!empezado) return {"mostrar", l.item, partes > 0 ? 0 : -1};
    if (l.parte >= 0) {
        // Después de un estribillo pedido a mano se vuelve a donde se iba.
        const int vuelve = lugarDe(it["partes"], texto(d, "vuelve"));
        const bool terminaElEstribillo =
            l.parte + 1 >= partes ||
            it["partes"][l.parte + 1].value("estrofa", 0) != it["partes"][l.parte].value("estrofa", 0);
        if (!texto(d, "vuelve").empty() && terminaElEstribillo) {
            if (vuelve >= 0) return {"mostrar", l.item, vuelve};
        } else if (l.parte + 1 < partes) {
            return {"mostrar", l.item, l.parte + 1};
        }
    }
    if (si(d, "visible") && !momento) return {"limpiar", l.item + 1};
    if (l.item + 1 >= cuantos) return {"fin"};
    return {"mostrar", l.item + 1, d["orden"][l.item + 1]["partes"].empty() ? -1 : 0};
}

void rehacerPartes(json& item, const json& canto) {
    item["titulo"] = texto(canto, "titulo");
    item["publicarLetra"] = si(canto, "publicarLetra");
    item["soloSala"] = si(canto, "soloSala");
    if (texto(canto, "clase") == "texto") { // una oración o una lectura que se repite
        item["tipo"] = "lectura";
        item["cita"] = texto(canto, "cita");
        item["partes"] = partesDeLectura(texto(canto, "letra"));
        return;
    }
    item["partes"] = partesDeLetra(texto(canto, "letra"), si(canto, "estribilloSiempre", true));
}

/// Después de cambiar las partes de un item, el lugar en vivo no puede apuntar a la nada.
void acomodarLugar(json& d) {
    const Lugar l = lugar(d);
    if (d["actual"].is_object() && l.item < 0) {
        d["actual"] = nullptr;
        d["visible"] = false;
        d["empezado"] = false;
    } else if (l.item >= 0 && l.parte < 0) {
        if (!texto(d["actual"], "parte").empty()) d["visible"] = false;
        d["actual"]["parte"] = "";
    }
}

std::string hacer(json& d, const std::string& accion, const json& a) {
    json& orden = d["orden"];
    json& biblioteca = d["biblioteca"];

    // --- La biblioteca ---------------------------------------------------------------------
    if (accion == "ponerCanto") {
        const std::string titulo = recortar(texto(a, "titulo"));
        const std::string id = texto(a, "id");
        int i = lugarDe(biblioteca, id);
        if (!id.empty() && i < 0) return tr("Ese canto ya no está en el cancionero.");
        if (i < 0 && titulo.empty()) return tr("Ponele un título al canto.");
        if (i < 0) {
            biblioteca.push_back({{"id", idNuevo(d, "c")},
                                  {"titulo", ""},
                                  {"autor", ""},
                                  {"licencia", ""},
                                  {"publicarLetra", false},
                                  {"soloSala", false},
                                  {"estribilloSiempre", true},
                                  {"clase", texto(a, "clase") == "texto" ? "texto" : "canto"},
                                  {"cita", ""},
                                  {"letra", ""}});
            i = static_cast<int>(biblioteca.size()) - 1;
        }
        json& c = biblioteca[i];
        for (const char* k : {"titulo", "autor", "licencia", "cita", "letra"})
            if (a.contains(k) && a[k].is_string()) c[k] = recortar(texto(a, k));
        for (const char* k : {"publicarLetra", "soloSala", "estribilloSiempre"})
            if (a.contains(k) && a[k].is_boolean()) c[k] = a[k];
        if (texto(c, "titulo").empty()) return tr("Ponele un título al canto.");
        // Una corrección de la letra llega también al orden de hoy.
        for (json& it : orden)
            if (texto(it, "canto") == texto(c, "id")) rehacerPartes(it, c);
        acomodarLugar(d);
        if (si(a, "agregar")) return hacer(d, "agregar", {{"canto", c["id"]}, {"antes", texto(a, "antes")}});
        return {};
    }
    if (accion == "quitarCanto") {
        const int i = lugarDe(biblioteca, texto(a, "id"));
        if (i < 0) return tr("Ese canto ya no está en el cancionero.");
        biblioteca.erase(i);
        return {}; // el orden de hoy conserva su copia
    }

    // --- El orden de hoy ---------------------------------------------------------------------
    if (accion == "agregar") {
        if (orden.size() >= kItemsMaximo) return tr("El orden ya tiene demasiadas partes.");
        json it = {{"id", ""},        {"tipo", "canto"}, {"canto", ""},       {"titulo", ""},
                   {"cita", ""},      {"fuente", ""},    {"quien", ""},       {"publicarLetra", false},
                   {"quieto", false}, {"noSale", false}, {"soloSala", false}, {"partes", json::array()}};
        if (const std::string c = texto(a, "canto"); !c.empty()) {
            const int i = lugarDe(biblioteca, c);
            if (i < 0) return tr("Ese canto ya no está en el cancionero.");
            it["canto"] = c;
            rehacerPartes(it, biblioteca[i]);
        } else {
            const std::string tipo = texto(a, "tipo");
            if (tipo != "lectura" && tipo != "momento")
                return tr("Decí qué se agrega: un canto, una lectura o un momento.");
            it["tipo"] = tipo;
        }
        it["id"] = idNuevo(d, "o");
        const int antes = lugarDe(orden, texto(a, "antes"));
        orden.insert(antes >= 0 ? orden.begin() + antes : orden.end(), it);
        json campos = a;
        campos["id"] = it["id"];
        if (!texto(a, "canto").empty()) return {};
        return hacer(d, "cambiar", campos);
    }
    if (accion == "cambiar") {
        const int i = lugarDe(orden, texto(a, "id"));
        if (i < 0) return tr("Esa parte ya no está en el orden.");
        json& it = orden[i];
        for (const char* k : {"titulo", "cita", "fuente", "quien"})
            if (a.contains(k) && a[k].is_string()) it[k] = recortar(texto(a, k));
        for (const char* k : {"quieto", "publicarLetra", "noSale", "soloSala"})
            if (a.contains(k) && a[k].is_boolean()) it[k] = a[k];
        it.erase("deAntes");
        if (a.contains("texto") && a["texto"].is_string())
            it["partes"] = it["tipo"] == "canto" ? partesDeLetra(texto(a, "texto"), true)
                                                 : partesDeLectura(texto(a, "texto"));
        if (texto(it, "titulo").empty()) it["titulo"] = texto(it, "cita");
        if (texto(it, "titulo").empty()) return tr("Ponele un título.");
        acomodarLugar(d);
        return {};
    }
    if (accion == "confirmar") {
        for (json& it : orden)
            it.erase("deAntes");
        return {};
    }
    if (accion == "quitar") {
        const int i = lugarDe(orden, texto(a, "id"));
        if (i < 0) return tr("Esa parte ya no está en el orden.");
        if (si(d, "visible") && lugar(d).item == i)
            return tr("Se está viendo ahora: primero sacala de la pantalla.");
        orden.erase(i);
        acomodarLugar(d);
        return {};
    }
    if (accion == "mover") {
        const int i = lugarDe(orden, texto(a, "id"));
        if (i < 0) return tr("Esa parte ya no está en el orden.");
        const json it = orden[i];
        orden.erase(i);
        const int antes = lugarDe(orden, texto(a, "antes"));
        orden.insert(antes >= 0 ? orden.begin() + antes : orden.end(), it);
        return {};
    }

    // --- La pantalla de la sala ----------------------------------------------------------------
    if (accion == "sala") {
        json sala = d["sala"];
        // Con colores a mano, el tema es «propio» aunque no se diga.
        const bool aMano = a.contains("fondo") || a.contains("letra") || a.contains("acento");
        if (std::string e = ponerSala(sala, a); !e.empty()) return e;
        if (aMano && !a.contains("tema")) sala["tema"] = "propio";
        coloresDelTema(sala);
        if (contraste(texto(sala, "fondo"), texto(sala, "letra")) < 4.5)
            return tr("Esos dos colores se parecen mucho: la letra no se leería desde el fondo de la sala.");
        d["sala"] = std::move(sala);
        return {};
    }

    if (accion == "proyector") {
        const std::string que = texto(a, "que");
        if (que != "letra" && que != "cartel" && que != "negro")
            return tr("En el proyector va la letra, el cartel o el negro.");
        if (que == "cartel" && texto(d["sala"], "cartel").empty())
            return tr("Todavía no hay un cartel escrito: se escribe en «La sala».");
        d["proyector"] = que;
        return {};
    }

    // --- En vivo -------------------------------------------------------------------------------
    if (accion == "ajustar" || accion == "desmarcar") {
        const int i = lugarDe(d["marcas"], texto(a, "id"));
        if (i < 0) return tr("Ese momento ya no está.");
        if (accion == "desmarcar") {
            d["marcas"].erase(i);
            return {};
        }
        json& m = d["marcas"][i];
        for (const auto& [de, en] : {std::pair{"desde", "de"}, {"hasta", "a"}})
            if (a.contains(de) && a[de].is_number())
                m[en] = std::max<std::int64_t>(0, static_cast<std::int64_t>(a[de].get<double>()));
        const std::int64_t desde = m.value("de", m["seg"].get<std::int64_t>()),
                           hasta = m.value("a", std::int64_t{0});
        if (hasta > 0 && hasta <= desde) return tr("El final va después del principio.");
        return {};
    }
    if (accion == "tapar") {
        d["tapado"] = si(a, "si", true);
        // En una parte que no se transmite, lo tapado nunca vuelve solo.
        const int en = lugar(d).item;
        d["alTerminar"] = si(d, "tapado") && si(a, "alTerminar") && !(en >= 0 && si(orden[en], "noSale"));
        return {};
    }
    if (accion == "silencio") {
        d["silencio"] = si(a, "si", true);
        if (si(d, "silencio")) d["visible"] = false;
        return {};
    }
    if (accion == "quitarLetra") {
        d["visible"] = false;
        return {};
    }
    if (accion == "reiniciar" || accion == "estrenar") {
        d["actual"] = nullptr;
        d["vuelve"] = "";
        d["visible"] = d["silencio"] = d["empezado"] = false;
        d["proyector"] = "letra";
        d["limpioMs"] = 0;
        // Los minutos siguen siendo de una grabación que existe: solo otra celebración los suelta.
        if (accion == "reiniciar") return {};
        d["tapado"] = d["alTerminar"] = false;
        d["marcas"] = d["tramos"] = d["tapados"] = json::array();
        d["sala"]["transmision"] = true;
        for (json& it : orden)
            if (texto(it, "tipo") == "lectura") it["deAntes"] = true;
        return {};
    }
    if (accion == "siguiente") {
        const Paso p = siguientePaso(d);
        if (p.que == "fin")
            return orden.empty() ? tr("Todavía no hay cantos ni lecturas en el orden.")
                                 : tr("Ya pasó todo el orden.");
        if (p.que == "silencio") return tr("Está en silencio: se termina con «Silencio».");
        if (p.que == "limpiar") {
            d["empezado"] = p.item >= static_cast<int>(orden.size());
            pararseEn(d, p.item);
        } else {
            if (texto(d, "vuelve") ==
                (p.parte >= 0 ? texto(orden[p.item]["partes"][p.parte], "id") : std::string()))
                d["vuelve"] = "";
            mostrar(d, p.item, p.parte);
            d["empezado"] = true;
        }
        return {};
    }
    const bool conPantalla =
        accion == "mostrar" || accion == "anterior" || accion == "repetir" || accion == "estribillo";
    if (!conPantalla) return tr("Esa acción no existe.");
    if (si(d, "silencio")) return tr("Está en silencio: terminalo para mostrar algo.");
    if (accion == "mostrar") {
        const int i = lugarDe(orden, texto(a, "item"));
        if (i < 0) return tr("Esa parte ya no está en el orden.");
        const std::string pedida = texto(a, "parte");
        const int parte =
            pedida.empty() ? (orden[i]["partes"].empty() ? -1 : 0) : lugarDe(orden[i]["partes"], pedida);
        if (!pedida.empty() && parte < 0) return tr("Esa estrofa ya no está.");
        d["vuelve"] = "";
        mostrar(d, i, parte);
        d["empezado"] = true;
        return {};
    }
    const Lugar l = lugar(d);
    if (l.item < 0 || l.parte < 0) return tr("Todavía no se mostró ninguna letra.");
    const json& partes = orden[l.item]["partes"];
    const auto estrofa = [&partes](int p) { return partes[p].value("estrofa", 0); };
    if (accion == "anterior") {
        // Con la pantalla limpia vuelve a lo último que se vio, que es lo que se quiso recuperar.
        d["vuelve"] = "";
        mostrar(d, l.item, si(d, "visible") ? std::max(0, l.parte - 1) : l.parte);
        return {};
    }
    if (accion == "repetir") {
        int p = l.parte;
        while (p > 0 && estrofa(p - 1) == estrofa(l.parte))
            --p;
        mostrar(d, l.item, p);
        return {};
    }
    // El estribillo más cercano hacia atrás o, si no hubo, el primero que viene.
    int e = -1;
    for (int p = 0; p < static_cast<int>(partes.size()); ++p) {
        const bool empieza =
            texto(partes[p], "clase") == "estribillo" && (p == 0 || estrofa(p - 1) != estrofa(p));
        if (empieza && (e < 0 || p <= l.parte)) e = p;
    }
    if (e < 0) return tr("Este canto no tiene estribillo marcado.");
    if (texto(partes[l.parte], "clase") != "estribillo") {
        int sigue = l.parte;
        while (sigue < static_cast<int>(partes.size()) && estrofa(sigue) == estrofa(l.parte))
            ++sigue;
        // Si lo que venía era el estribillo, ya se está cantando: se sigue después de él.
        const int coro = sigue;
        while (sigue < static_cast<int>(partes.size()) && texto(partes[coro], "clase") == "estribillo" &&
               estrofa(sigue) == estrofa(coro))
            ++sigue;
        d["vuelve"] =
            sigue < static_cast<int>(partes.size()) ? texto(partes[sigue], "id") : std::string("fin");
    }
    mostrar(d, l.item, e);
    return {};
}

/// Un renglón corto de una parte, para un botón.
std::string primerRenglon(const json& parte) {
    const std::string t = texto(parte, "texto");
    return t.substr(0, t.find('\n'));
}

} // namespace

json partesDeLetra(const std::string& letra, bool estribilloSiempre) {
    struct Estrofa {
        std::string clase;
        std::vector<std::string> renglones;
    };
    std::vector<Estrofa> estrofas;
    std::string clase = "estrofa";
    bool abierta = false;
    for (const std::string& r : renglonesDe(letra)) {
        if (r.empty()) {
            // Un renglón vacío después de un título solo («Estribillo:») no le saca la clase.
            if (abierta) clase = "estrofa";
            abierta = false;
            continue;
        }
        std::string resto;
        const std::string c = claseDe(r, resto);
        if (!c.empty()) {
            clase = c;
            abierta = false;
            if (resto.empty()) continue;
        }
        if (!abierta) estrofas.push_back({clase, {}});
        abierta = true;
        estrofas.back().renglones.push_back(c.empty() ? r : resto);
    }
    const auto esCoro = [](const Estrofa& e) { return e.clase == "estribillo"; };
    const auto coros = std::count_if(estrofas.begin(), estrofas.end(), esCoro);
    if (estribilloSiempre && coros == 1 && estrofas.size() > 2) {
        const auto it = std::find_if(estrofas.begin(), estrofas.end(), esCoro);
        const Estrofa coro = *it;
        const bool primero = it == estrofas.begin(); // un salmo: la respuesta va antes y después
        estrofas.erase(it);
        std::vector<Estrofa> todas;
        if (primero) todas.push_back(coro);
        for (const Estrofa& e : estrofas) {
            todas.push_back(e);
            if (e.clase == "estrofa") todas.push_back(coro);
        }
        estrofas = std::move(todas);
    }
    json out = json::array();
    int n = 0, cantada = 0;
    for (const Estrofa& e : estrofas) {
        ++n;
        cantada += e.clase == "estrofa";
        for (const std::string& t : laminas(e.renglones))
            out.push_back({{"id", "p" + std::to_string(out.size() + 1)},
                           {"clase", e.clase},
                           {"estrofa", n},
                           {"numero", e.clase == "estrofa" ? cantada : 0},
                           {"texto", t}});
    }
    return out;
}

json partesDeLectura(const std::string& entrada) {
    json out = json::array();
    int parrafo = 0;
    std::string esta;
    int renglones = 0;     // los que ya cerró la lámina
    std::string renglon;   // el que se está llenando
    std::size_t corte = 0; // dónde terminó la última frase adentro de la lámina
    const auto guardar = [&](const std::string& t) {
        if (const std::string r = recortar(t); !r.empty())
            out.push_back({{"id", "p" + std::to_string(out.size() + 1)},
                           {"clase", "lectura"},
                           {"estrofa", parrafo},
                           {"texto", r}});
    };
    const auto medir = [&](const std::string& t) {
        renglones = 0;
        renglon.clear();
        std::size_t i = 0;
        while (i < t.size()) {
            const std::size_t f = std::min(t.find(' ', i), t.size());
            const std::string p = t.substr(i, f - i);
            if (!renglon.empty() && largo(renglon) + 1 + largo(p) > kAncho) {
                ++renglones;
                renglon = p;
            } else {
                renglon += (renglon.empty() ? "" : " ") + p;
            }
            i = f + 1;
        }
    };
    for (const std::string& r : renglonesDe(entrada)) {
        if (r.empty()) continue;
        ++parrafo;
        esta.clear();
        corte = 0;
        std::size_t i = 0;
        while (i < r.size()) {
            const std::size_t f = std::min(r.find(' ', i), r.size());
            const std::string p = r.substr(i, f - i);
            i = f + 1;
            if (p.empty()) continue;
            const std::string con = esta.empty() ? p : esta + " " + p;
            medir(con);
            if (renglones + 1 > kRenglones && !esta.empty()) {
                // Mejor cortar en el punto, si la lámina no queda casi vacía.
                const std::size_t c = corte > esta.size() / 2 ? corte : esta.size();
                guardar(esta.substr(0, c));
                esta = recortar(esta.substr(c)) + (c < esta.size() ? " " : "") + p;
                corte = 0;
            } else {
                esta = con;
            }
            if (p.back() == '.' || p.back() == ';' || p.back() == ':' || p.back() == '?' || p.back() == '!')
                corte = esta.size();
        }
        guardar(esta);
    }
    return out;
}

json vacio() {
    return {{"biblioteca", json::array()},
            {"orden", json::array()},
            {"marcas", json::array()},
            {"actual", nullptr},
            {"vuelve", ""},
            {"visible", false},
            {"silencio", false},
            {"tapado", false},
            {"alTerminar", false},
            {"tapados", json::array()},
            {"proyector", "letra"},
            {"limpioMs", 0},
            {"grabaMs", 0},
            {"tramos", json::array()},
            {"traer", nullptr},
            {"empezado", false},
            {"serie", 0},
            {"sala",
             {{"tema", "programa"},
              {"fondo", "#331226"},
              {"letra", "#fbeee0"},
              {"acento", "#f0b94a"},
              {"tamano", 84},
              {"alineacion", "centro"},
              {"lugar", "centro"},
              {"tipografia", "sans"},
              {"mayusculas", false},
              {"titulo", true},
              {"sigue", false},
              {"credito", false},
              {"licencia", ""},
              {"cartel", ""},
              {"imagen", ""},
              {"transmision", true}}}};
}

std::string aplicar(json& datos, const std::string& accion, const json& args) {
    json d = sanos(datos);
    const json a = args.is_object() ? args : json::object();
    for (const auto& [k, v] : a.items())
        if (v.is_string() && v.get_ref<const std::string&>().size() > kTextoMaximo)
            return tr("Ese texto es demasiado largo.");
    if (std::string e = hacer(d, accion, a); !e.empty()) return e;
    datos = std::move(d);
    return {};
}

void anotarTramo(json& d, std::int64_t graba, const std::string& archivo) {
    if (archivo.empty() || graba <= 0) return;
    for (const json& t : d["tramos"])
        if (t["graba"] == graba) return;
    d["tramos"].push_back({{"archivo", archivo}, {"graba", graba}});
}

void anotarTapado(json& d, bool antes, std::int64_t graba, std::int64_t seg) {
    if (graba <= 0 || seg < 0) return;
    json& tapados = d["tapados"];
    json* abierto = !tapados.empty() && tapados.back()["graba"] == graba && tapados.back()["a"] == -1
                        ? &tapados.back()
                        : nullptr;
    if (si(d, "tapado") && abierto == nullptr)
        tapados.push_back({{"graba", graba}, {"de", antes ? std::int64_t{0} : seg}, {"a", -1}});
    if (!si(d, "tapado") && abierto != nullptr) (*abierto)["a"] = seg;
}

void anotarMinuto(json& d, const json& antes, std::int64_t graba, std::int64_t seg) {
    if (graba <= 0 || seg < 0 || !d["orden"].is_array()) return;
    const auto enCurso = [](const json& x) {
        const Lugar l = lugar(x);
        return l.item >= 0 && (si(x, "visible") || si(x, "empezado")) ? x["orden"][l.item] : json();
    };
    json& marcas = d["marcas"];
    const auto ultima = [&marcas]() -> const json* {
        for (auto it = marcas.rbegin(); it != marcas.rend(); ++it)
            if (!si(*it, "mano")) return &*it;
        return nullptr;
    };
    const auto marcar = [&](const json& it, std::int64_t cuando) {
        if (!it.is_object()) return;
        const json* u = ultima();
        if (u != nullptr && (*u)["graba"] == graba && texto(*u, "item") == texto(it, "id")) return;
        marcas.push_back({{"id", idDeMarca(d)},
                          {"item", it["id"]},
                          {"titulo", texto(it, "titulo")},
                          {"tipo", texto(it, "tipo")},
                          {"seg", cuando},
                          {"fin", 0},
                          {"graba", graba},
                          {"mano", false}});
    };
    // Se empezó a grabar con una parte ya en curso: el video arranca con ella.
    if (const json* u = ultima(); u == nullptr || (*u)["graba"] != graba) marcar(enCurso(sanos(antes)), 0);
    marcar(enCurso(d), seg);
}

std::string marcar(json& datos, const json& a, std::int64_t graba, std::int64_t seg) {
    json d = sanos(datos);
    json& marcas = d["marcas"];
    const std::string titulo = recortar(texto(a, "titulo"));
    const auto numero = [&a](const char* k) {
        return a.contains(k) && a[k].is_number() ? static_cast<std::int64_t>(a[k].get<double>())
                                                 : std::int64_t{-1};
    };
    const std::int64_t desde = numero("desde"), hasta = std::max<std::int64_t>(0, numero("hasta"));
    if (desde >= 0) { // de tal minuto a tal otro, también con la grabación ya terminada
        if (hasta > 0 && hasta <= desde) return tr("El final va después del principio.");
        const std::int64_t cual = graba > 0             ? graba
                                  : d["tramos"].empty() ? 0
                                                        : d["tramos"].back()["graba"].get<std::int64_t>();
        if (cual <= 0) return tr("Todavía no se grabó nada en esta celebración.");
        marcas.push_back({{"id", idDeMarca(d)},
                          {"item", ""},
                          {"titulo", titulo.empty() ? tr("Momento") : titulo},
                          {"tipo", "momento"},
                          {"seg", desde},
                          {"fin", hasta},
                          {"graba", cual},
                          {"mano", true}});
        datos = std::move(d);
        return {};
    }
    if (graba <= 0) return tr("Para marcar un momento tiene que estar grabando.");
    for (json& m : marcas)
        if (si(m, "mano") && m["graba"] == graba && m["fin"] == 0) {
            m["fin"] = std::max(seg, m["seg"].get<std::int64_t>() + 1);
            datos = std::move(d);
            return {};
        }
    const Lugar l = lugar(d);
    marcas.push_back({{"id", idDeMarca(d)},
                      {"item", ""},
                      {"titulo", !titulo.empty() ? titulo
                                 : l.item >= 0   ? texto(d["orden"][l.item], "titulo")
                                                 : tr("Momento")},
                      {"tipo", "momento"},
                      {"seg", seg},
                      {"fin", 0},
                      {"graba", graba},
                      {"mano", true}});
    datos = std::move(d);
    return {};
}

void anotarCantado(json& d, const std::string& dia) {
    const Lugar l = lugar(d);
    if (dia.empty() || l.item < 0 || l.parte < 0 || !si(d, "visible")) return;
    const int c = lugarDe(d["biblioteca"], texto(d["orden"][l.item], "canto"));
    if (c < 0 || texto(d["orden"][l.item], "tipo") != "canto") return;
    json& fechas = d["biblioteca"][c]["cantado"];
    if (!fechas.is_array()) fechas = json::array();
    if (fechas.empty() || fechas.back() != dia) fechas.push_back(dia);
}

namespace {

/// Un archivo viejo de Windows viene en su página de códigos: se pasa a UTF-8.
std::string enUtf8(const std::string& s) {
    std::size_t i = 0;
    bool bien = true;
    while (bien && i < s.size()) {
        const auto c = static_cast<unsigned char>(s[i]);
        const std::size_t n = c < 0x80          ? 0
                              : (c >> 5U) == 6  ? 1
                              : (c >> 4U) == 14 ? 2
                              : (c >> 3U) == 30 ? 3
                                                : 9;
        bien = n != 9 && i + n < s.size();
        for (std::size_t k = 1; bien && k <= n; ++k)
            bien = (static_cast<unsigned char>(s[i + k]) & 0xC0U) == 0x80U;
        i += n + 1;
    }
    if (bien) return s.rfind("\xEF\xBB\xBF", 0) == 0 ? s.substr(3) : s;
    std::string out;
    for (const char x : s) {
        const auto c = static_cast<unsigned char>(x);
        if (c < 0x80) {
            out += x;
        } else {
            out += static_cast<char>(0xC0U | (c >> 6U));
            out += static_cast<char>(0x80U | (c & 0x3FU));
        }
    }
    return out;
}

void cambiarTodo(std::string& s, const std::string& de, const std::string& a) {
    for (std::size_t i = 0; (i = s.find(de, i)) != std::string::npos; i += a.size())
        s.replace(i, de.size(), a);
}

/// Lo de adentro de una etiqueta de XML, sin las suyas: <br/> es un renglón.
std::string sinEtiquetas(std::string s) {
    s.erase(std::remove_if(s.begin(), s.end(), [](char c) { return c == '\n' || c == '\r' || c == '\t'; }),
            s.end());
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '<') {
            out += s[i];
            continue;
        }
        const std::size_t f = s.find('>', i);
        if (f == std::string::npos) break;
        const std::string et = s.substr(i, f - i);
        if (et.rfind("<br", 0) == 0 || et == "</lines") out += '\n';
        i = f;
    }
    for (const auto& [de, a] :
         {std::pair{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"}})
        cambiarTodo(out, de, a);
    return recortar(out);
}

/// El contenido del primer <nombre …>…</nombre> desde `i`, que queda después. `atributos`, los suyos.
bool etiqueta(const std::string& x, const std::string& nombre, std::size_t& i, std::string& adentro,
              std::string* atributos = nullptr) {
    std::size_t a = i;
    do {
        a = x.find("<" + nombre, a);
        if (a == std::string::npos) return false;
        a += nombre.size() + 1;
    } while (a < x.size() && x[a] != '>' && x[a] != ' ');
    const std::size_t abre = x.find('>', a), cierra = x.find("</" + nombre + ">", a);
    if (abre == std::string::npos || cierra == std::string::npos || cierra < abre) return false;
    if (atributos != nullptr) *atributos = x.substr(a, abre - a);
    adentro = x.substr(abre + 1, cierra - abre - 1);
    i = cierra + nombre.size() + 3;
    return true;
}

} // namespace

json cantoDeArchivo(const std::string& nombre, const std::string& contenido) {
    const std::string t = enUtf8(contenido);
    json c = {{"titulo", nombre}, {"autor", ""}, {"letra", ""}};
    if (t.find("<song") == std::string::npos || t.find("<lyrics") == std::string::npos) {
        c["letra"] = recortar(t);
        return c;
    }
    // OpenLyrics, el formato que guardan OpenLP y otros: <verse name="v1|c|b"><lines>…<br/>…</lines>.
    std::string x, at;
    std::size_t i = 0;
    if (etiqueta(t, "title", i, x) && !sinEtiquetas(x).empty()) c["titulo"] = sinEtiquetas(x);
    i = 0;
    if (etiqueta(t, "author", i, x)) c["autor"] = sinEtiquetas(x);
    std::string letra;
    for (i = 0; etiqueta(t, "verse", i, x, &at);) {
        const std::size_t n = at.find("name=\"");
        const char clase = n == std::string::npos ? 'v' : at[n + 6];
        const std::string verso = sinEtiquetas(x);
        if (verso.empty()) continue;
        letra += (letra.empty() ? "" : "\n\n") +
                 std::string(clase == 'c'   ? "Estribillo:\n"
                             : clase == 'b' ? "Puente:\n"
                                            : "") +
                 verso;
    }
    c["letra"] = letra;
    return c;
}

std::string traer(json& datos, const json& archivos, const std::string& carpeta, bool guardar,
                  bool soloSala) {
    json d = sanos(datos);
    json r = {{"carpeta", carpeta},       {"entran", json::array()},
              {"estaban", json::array()}, {"sinEstribillo", json::array()},
              {"vacios", json::array()},  {"listo", guardar}};
    std::vector<std::string> titulos;
    for (const json& c : d["biblioteca"])
        titulos.push_back(minusculas(texto(c, "titulo")));
    for (const json& a : archivos) {
        json c = cantoDeArchivo(texto(a, "nombre"), texto(a, "texto"));
        c["soloSala"] = soloSala;
        const std::string titulo = recortar(texto(c, "titulo")), clave = minusculas(titulo);
        if (texto(c, "letra").empty() || largo(texto(c, "letra")) > static_cast<int>(kTextoMaximo)) {
            r["vacios"].push_back(titulo);
            continue;
        }
        if (std::find(titulos.begin(), titulos.end(), clave) != titulos.end()) {
            r["estaban"].push_back(titulo);
            continue;
        }
        titulos.push_back(clave);
        r["entran"].push_back(titulo);
        const json partes = partesDeLetra(texto(c, "letra"), true);
        if (std::none_of(partes.begin(), partes.end(),
                         [](const json& p) { return p["clase"] == "estribillo"; }))
            r["sinEstribillo"].push_back(titulo);
        if (guardar)
            if (std::string e = hacer(d, "ponerCanto", c); !e.empty()) return e;
    }
    if (archivos.empty()) return tr("En esa carpeta no hay archivos de texto ni de OpenLyrics.");
    d["traer"] = std::move(r);
    datos = std::move(d);
    return {};
}

std::string hojaDelDia(const json& datos, const std::string& titulo, bool conLetras) {
    const json d = sanos(datos);
    const auto h = [](std::string s) {
        cambiarTodo(s, "&", "&amp;");
        cambiarTodo(s, "<", "&lt;");
        cambiarTodo(s, "\n", "<br>");
        return s;
    };
    std::string o =
        "<!doctype html><meta charset=\"utf-8\"><title>" + h(titulo) +
        "</title><style>body{font:16px/1.45 Georgia,serif;max-width:42rem;margin:2rem auto;padding:0 1rem}"
        "h1{font-size:1.6rem}li{margin:.7rem 0;break-inside:avoid}b{font-size:1.1rem}"
        ".que{color:#444}.ojo{border:1px solid;padding:0 .4rem}p{margin:.5rem 0 .5rem 1rem}</style><h1>" +
        h(titulo) + "</h1><ol>\n";
    for (const json& it : d["orden"]) {
        const std::string quien = texto(it, "quien");
        std::string que = texto(it, "cita");
        for (const std::string& x :
             {texto(it, "fuente"), quien.empty() ? std::string() : ba::i18n::llenar(tr("Lee %1"), {quien})})
            if (!x.empty()) que += (que.empty() ? "" : " · ") + x;
        o += "<li><b>" + h(texto(it, "titulo")) + "</b>";
        if (si(it, "quieto")) o += " <span class=\"ojo\">" + h(tr("Silencio")) + "</span>";
        if (si(it, "noSale")) o += " <span class=\"ojo\">" + h(tr("No se transmite")) + "</span>";
        if (!que.empty()) o += "<div class=\"que\">" + h(que) + "</div>";
        // El texto de una lectura va siempre: es la hoja de quien lee.
        if (conLetras || texto(it, "tipo") == "lectura")
            for (const json& p : it["partes"])
                o += "<p>" + h(texto(p, "texto")) + "</p>";
        o += "</li>\n";
    }
    return o + "</ol>\n";
}

std::string loQueSeCanto(const json& datos) {
    std::vector<std::vector<std::string>> filas;
    const json d = sanos(datos);
    for (const json& c : d["biblioteca"])
        if (c.contains("cantado") && c["cantado"].is_array())
            for (const json& dia : c["cantado"])
                if (dia.is_string())
                    filas.push_back({dia.get<std::string>(), texto(c, "titulo"), texto(c, "autor"),
                                     texto(c, "licencia")});
    std::sort(filas.begin(), filas.end());
    filas.insert(filas.begin(), {tr("Fecha"), tr("Canto"), tr("Autor"), tr("Permiso")});
    std::string o = "\xEF\xBB\xBF"; // sin esto Excel rompe las tildes
    for (const auto& f : filas) {
        for (std::size_t i = 0; i < f.size(); ++i) {
            std::string x = f[i];
            cambiarTodo(x, "\"", "\"\"");
            // Un título que empieza con «=» no es una fórmula.
            if (!x.empty() && std::string("=+-@").find(x[0]) != std::string::npos) x.insert(0, "'");
            o += (i == 0 ? "\"" : ";\"") + x + "\"";
        }
        o += "\r\n";
    }
    return o;
}

/// Un archivo de esa grabación: con cualquiera, el cortador encuentra los demás.
std::string archivoDe(const json& tramos, std::int64_t graba) {
    for (const json& t : tramos)
        if (t["graba"] == graba) return texto(t, "archivo");
    return {};
}

/// Algo de ese pedazo se grabó tapado: en el video se va a ver la placa.
bool estuvoTapado(const json& tapados, std::int64_t graba, std::int64_t desde, std::int64_t hasta) {
    return std::any_of(tapados.begin(), tapados.end(), [&](const json& t) {
        const std::int64_t de = t["de"], a = t["a"];
        return t["graba"] == graba && (a < 0 || a > desde) && (hasta == 0 || de < hasta);
    });
}

json vista(const json& datos) {
    json v = sanos(datos);
    const Lugar l = lugar(v);
    const bool visible = si(v, "visible") && l.item >= 0;

    // Qué hace el botón grande ahora, para decirlo antes de tocarlo.
    const Paso p = siguientePaso(v);
    json viene = {{"que", p.que}, {"titulo", ""}, {"texto", ""}, {"otro", false}, {"noSale", false}};
    if (p.que == "mostrar") {
        const json& it = v["orden"][p.item];
        viene["titulo"] = texto(it, "titulo");
        viene["texto"] = p.parte >= 0 ? primerRenglon(it["partes"][p.parte]) : std::string();
        viene["otro"] = p.item != l.item || l.parte < 0;
        viene["noSale"] = si(it, "noSale") && !si(v, "tapado");
    }
    v["viene"] = std::move(viene);

    // Cada parte va hasta que empieza la que sigue en la misma grabación (0 = hasta el final).
    json cortes = json::array();
    const json& marcas = v["marcas"];
    v["marcando"] = "";
    for (std::size_t i = 0; i < marcas.size(); ++i) {
        const json& m = marcas[i];
        const std::int64_t desde = m["seg"];
        std::int64_t hasta = m["fin"];
        const bool mano = si(m, "mano");
        for (std::size_t k = i + 1; !mano && k < marcas.size(); ++k)
            if (!si(marcas[k], "mano") && marcas[k]["graba"] == m["graba"]) {
                hasta = marcas[k]["seg"];
                break;
            }
        if (mano && hasta == 0 && m["graba"] == v["grabaMs"]) v["marcando"] = m["titulo"];
        // Lo que corrigió una persona manda sobre el toque, que suele llegar tarde.
        const std::int64_t empieza = entera(m, "de") ? m["de"].get<std::int64_t>() : desde,
                           termina = entera(m, "a") ? m["a"].get<std::int64_t>() : hasta;
        // Tocar dos veces seguidas no es un momento.
        if (hasta > 0 && hasta - desde < (mano ? 1 : 5)) continue;
        const int en = lugarDe(v["orden"], texto(m, "item"));
        cortes.push_back({{"id", m["id"]},
                          {"titulo", en >= 0 ? texto(v["orden"][en], "titulo") : texto(m, "titulo")},
                          {"tipo", texto(m, "tipo")},
                          {"mano", mano},
                          {"graba", m["graba"]},
                          {"desde", empieza},
                          {"hasta", termina},
                          {"archivo", archivoDe(v["tramos"], m["graba"])},
                          {"tapado", estuvoTapado(v["tapados"], m["graba"], empieza, termina)}});
    }
    // Lo que marcó una persona, los momentos y las lecturas; los cantos, al final.
    const auto peso = [](const json& c) { return si(c, "mano") ? 0 : texto(c, "tipo") == "canto" ? 2 : 1; };
    std::stable_sort(cortes.begin(), cortes.end(),
                     [&peso](const json& x, const json& y) { return peso(x) < peso(y); });
    v["cortes"] = std::move(cortes);

    json sinLetra = json::array(), sinLicencia = json::array(), deAntes = json::array();
    for (const json& it : v["orden"]) {
        if (si(it, "deAntes")) deAntes.push_back(texto(it, "titulo"));
        if (texto(it, "tipo") != "canto") continue;
        if (it["partes"].empty()) sinLetra.push_back(texto(it, "titulo"));
        const int c = lugarDe(v["biblioteca"], texto(it, "canto"));
        if (c >= 0 && texto(v["biblioteca"][c], "licencia").empty())
            sinLicencia.push_back(texto(it, "titulo"));
    }
    v["avisos"] = {{"sinLetra", std::move(sinLetra)},
                   {"sinLicencia", std::move(sinLicencia)},
                   {"deAntes", std::move(deAntes)}};

    v["enCasa"] = "";
    // Lo que tiene que estar en pantalla. Van siempre todos: así el que sobra se saca.
    const json& sala = v["sala"];
    // En la sala el fondo no se va nunca: lo que cambia es la letra, y sin letra queda quieto.
    json enSala = {{"texto", ""}, {"titulo", ""}, {"sigue", ""}, {"credito", ""}};
    json coro = {{"texto", ""}, {"sigue", ""}, {"titulo", ""}, {"hora", texto(v, "hora")}};
    json letra = {{"que", "ocultar"}, {"grafico", "letra"}},
         zocalo = {{"que", "ocultar"}, {"grafico", "zocalo"}};
    if (visible) {
        const json& it = v["orden"][l.item];
        // Por qué en las casas no se ve la letra que acá está marcada.
        if (l.parte >= 0 && !si(v, "tapado"))
            v["enCasa"] = !si(sala, "transmision") ? "apagada" : si(it, "soloSala") ? "soloSala" : "si";
        if (l.parte >= 0 && si(sala, "transmision") && !si(it, "soloSala"))
            letra = {{"que", "grafico"},
                     {"grafico", "letra"},
                     {"valores", {{"estrofa", texto(it["partes"][l.parte], "texto")}}}};
        // Quién lee, solo mientras no haya texto: los dos juntos se tapan.
        if (l.parte < 0 && texto(it, "tipo") == "lectura") {
            const std::string quien = texto(it, "quien"), cita = texto(it, "cita");
            zocalo = {
                {"que", "grafico"},
                {"grafico", "zocalo"},
                {"valores", {{"nombre", quien.empty() ? texto(it, "titulo") : quien}, {"cargo", cita}}}};
        }
        std::string titulo = texto(it, "titulo");
        if (texto(it, "tipo") == "lectura" && !texto(it, "cita").empty())
            titulo += (titulo.empty() ? "" : " · ") + texto(it, "cita");
        if (l.parte >= 0) {
            enSala["texto"] = texto(it["partes"][l.parte], "texto");
            if (si(sala, "titulo")) enSala["titulo"] = titulo;
            // Solo dentro del mismo canto: lo que sigue después puede ser un silencio.
            if (si(sala, "sigue") && p.que == "mostrar" && p.item == l.item)
                enSala["sigue"] = v["viene"]["texto"];
            // De quién es el canto, en su primera lámina: lo piden las licencias.
            if (si(sala, "credito") && l.parte == 0 && texto(it, "tipo") == "canto") {
                const int c = lugarDe(v["biblioteca"], texto(it, "canto"));
                const std::string autor = c >= 0 ? texto(v["biblioteca"][c], "autor") : std::string();
                std::vector<std::string> linea;
                for (const std::string& x : {texto(it, "titulo"), autor, texto(sala, "licencia")})
                    if (!x.empty()) linea.push_back(x);
                enSala["credito"] = unir(linea, " · ");
            }
        } else if (texto(it, "tipo") == "lectura") {
            enSala["texto"] = titulo; // mientras quien lee se acerca
        }
    }
    // Quien canta ve la parte de ahora y, entera, la que viene; si termina el canto, qué sigue.
    if (!si(v, "silencio")) {
        coro["texto"] = enSala["texto"];
        coro["titulo"] = l.item >= 0 ? texto(v["orden"][l.item], "titulo") : std::string();
        if (p.que == "mostrar") {
            const json& it = v["orden"][p.item];
            coro["sigue"] = p.item == l.item && p.parte >= 0 ? texto(it["partes"][p.parte], "texto")
                                                             : texto(it, "titulo");
        } else if (p.que == "limpiar" && p.item < static_cast<int>(v["orden"].size())) {
            coro["sigue"] = texto(v["orden"][p.item], "titulo");
        }
        if (texto(v, "proyector") == "cartel") {
            enSala["texto"] = texto(sala, "cartel");
            for (const char* k : {"titulo", "sigue", "credito"})
                enSala[k] = "";
        }
    }
    std::string renglones;
    const int van = l.item < 0 ? 0 : l.item;
    for (int i = 0; i < static_cast<int>(v["orden"].size()); ++i) {
        const json& it = v["orden"][i];
        const bool ahora = i == l.item && si(v, "empezado");
        std::string r = texto(it, "titulo");
        std::replace(r.begin(), r.end(), '|', '/');
        if (!texto(it, "cita").empty()) r += " | " + texto(it, "cita");
        renglones += (i == 0 ? "" : "\n") + std::string(ahora ? "> " : i < van ? "- " : "") + r;
    }
    json orden = {{"renglones", std::move(renglones)}, {"titulo", tr("El orden de hoy")}};
    for (const char* k : {"fondo", "letra", "acento", "tipografia", "tamano"})
        enSala[k] = orden[k] = coro[k] = sala[k];
    // El título va en el color de acento solo si se lee sobre ese fondo.
    if (contraste(texto(sala, "fondo"), texto(sala, "acento")) < 4.5)
        enSala["acento"] = orden["acento"] = coro["acento"] = sala["letra"];
    for (const char* k : {"alineacion", "lugar", "imagen"})
        enSala[k] = sala[k];
    enSala["mayusculas"] = si(sala, "mayusculas") ? "si" : "no";
    enSala["negro"] = orden["negro"] = texto(v, "proyector") == "negro" ? "si" : "no";
    v["efectos"] =
        json::array({std::move(letra),
                     std::move(zocalo),
                     {{"que", "grafico"}, {"grafico", "letra-sala"}, {"valores", std::move(enSala)}},
                     {{"que", "grafico"}, {"grafico", "orden-celebracion"}, {"valores", std::move(orden)}},
                     {{"que", "grafico"}, {"grafico", "letra-coro"}, {"valores", std::move(coro)}}});
    return v;
}

json publico(const json& datos) {
    const json d = sanos(datos);
    json orden = json::array();
    for (const json& it : d["orden"]) {
        json partes = json::array();
        if (si(it, "publicarLetra") && !si(it, "soloSala"))
            for (const json& p : it["partes"])
                partes.push_back(texto(p, "texto"));
        const int c = lugarDe(d["biblioteca"], texto(it, "canto"));
        orden.push_back({{"id", texto(it, "id")},
                         {"tipo", texto(it, "tipo")},
                         {"autor", c >= 0 ? texto(d["biblioteca"][c], "autor") : std::string()},
                         {"titulo", texto(it, "titulo")},
                         {"cita", texto(it, "cita")},
                         {"partes", std::move(partes)}});
    }
    json actual = nullptr;
    const Lugar l = lugar(d);
    // La estrofa, solo mientras se ve de verdad: ni sacada, ni en un silencio, ni tapada.
    const bool seVe = si(d, "visible") && !si(d, "silencio") && !si(d, "tapado");
    if (l.item >= 0)
        actual = {{"item", texto(d["orden"][l.item], "id")},
                  {"parte",
                   seVe && l.parte >= 0 && !orden[l.item]["partes"].empty() ? json(l.parte) : json(nullptr)}};
    return {{"orden", std::move(orden)}, {"actual", std::move(actual)}};
}

} // namespace ba::app::oficio::letras

namespace ba::app::oficio {
namespace {

json rotulosDelOficio(const json& v) {
    json r = json::array();
    for (const json& e : v["privado"]["efectos"])
        if (e["que"] == "grafico")
            r.push_back({{"grafico", e["grafico"]}, {"valores", e["valores"]}});
        else
            r.push_back({{"ocultar", e["grafico"]}});
    return r;
}
json accionesDelOficio() {
    return {
        {"ponerCanto",
         "guarda un canto para todas las semanas: titulo, autor, licencia, letra (un renglón vacío entre "
         "estrofas; «Estribillo:» arriba del estribillo), estribilloSiempre, publicarLetra, soloSala (no "
         "sale en la transmisión); clase: texto si es una oración o una lectura que se repite, con cita; "
         "id para cambiarlo; agregar: true lo suma también a hoy"},
        {"quitarCanto", "id del canto guardado"},
        {"agregar",
         "al orden de hoy: canto (id del guardado), o tipo: lectura | momento con titulo, cita, fuente, "
         "quien, texto, quieto (un momento de silencio), noSale (al llegar se tapan la imagen y el sonido "
         "para las casas); antes: id del que queda después"},
        {"cambiar",
         "id del orden y lo que cambia: titulo, cita, fuente, quien, texto, quieto, noSale, publicarLetra"},
        {"confirmar", "las lecturas que quedaron de la vez anterior son las de hoy"},
        {"mover", "id del orden, antes: id del que queda después (vacío = al final)"},
        {"quitar", "id del orden"},
        {"mostrar", "item: id del orden, parte: id de la estrofa (vacío = la primera). Sale en pantalla"},
        {"siguiente",
         "la estrofa que sigue; al final del canto limpia la pantalla. Sale en pantalla. En silencio no "
         "hace nada"},
        {"anterior", ""},
        {"repetir", "vuelve al principio de la estrofa"},
        {"estribillo", "va al estribillo y después sigue donde estaba"},
        {"quitarLetra", "limpia la pantalla sin perder el lugar"},
        {"silencio", "si: true | false. Mientras dura no sale ninguna letra"},
        {"tapar",
         "si: true | false. Tapa la imagen y el sonido para las casas; tampoco quedan en la grabación. "
         "Destapar lo decide la persona"},
        {"marcar",
         "mientras se graba, empieza un momento para la familia (titulo) y la segunda vez lo termina; o "
         "desde y hasta, en segundos de la grabación. Se separa en «Terminar»"},
        {"ajustar", "id de un momento de privado.cortes, desde y hasta en segundos (hasta 0 = el final)"},
        {"desmarcar", "id del momento: no toca la grabación"},
        {"reiniciar", "vuelve al principio del orden"},
        {"estrenar",
         "para un proyecto recién copiado de otra celebración: al principio, sin los minutos de la otra "
         "grabación y con sus lecturas marcadas para revisar"},
        {"proyector", "que: letra | cartel | negro. Lo que muestra el proyector mientras no hay letra"},
        {"traer",
         "carpeta con un archivo de texto o de OpenLyrics por canto: deja en privado.traer cuántos "
         "entrarían; con guardar: true los guarda, y con soloSala: true su letra queda solo en la sala"},
        {"sala",
         "cómo se ve la letra en el proyector de la sala (gráfico letra-sala) y el orden de hoy "
         "(orden-celebracion): tema: programa | oscuro | claro | propio; fondo, letra, acento (#rrggbb); "
         "tamano (48 a 140); alineacion: centro | izquierda; lugar: centro | abajo; tipografia: sans | "
         "serif; mayusculas, titulo, sigue (el renglón que viene), credito (autor y licencia en la primera "
         "estrofa): true | false; licencia: el número de la comunidad; cartel: un aviso corto; transmision: "
         "false deja la letra solo en la sala"}};
}
} // namespace

namespace {

std::string enMinusculas(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}

/// Los cantos de una carpeta: {nombre, texto} de cada .txt y .xml.
json archivosDe(const std::string& carpeta) {
    namespace fs = std::filesystem;
    std::vector<fs::path> rutas;
    std::error_code ec;
    for (const fs::directory_entry& e :
         fs::directory_iterator(fs::path(std::u8string(carpeta.begin(), carpeta.end())), ec)) {
        const std::string ext = enMinusculas(e.path().extension().string());
        if (e.is_regular_file(ec) && (ext == ".txt" || ext == ".xml") && e.file_size(ec) < 400000)
            rutas.push_back(e.path());
    }
    std::sort(rutas.begin(), rutas.end());
    if (rutas.size() > 3000) rutas.resize(3000);
    json out = json::array();
    for (const fs::path& p : rutas) {
        std::ifstream f(p, std::ios::binary);
        const std::u8string n = p.stem().u8string();
        out.push_back({{"nombre", std::string(n.begin(), n.end())},
                       {"texto", std::string(std::istreambuf_iterator<char>(f), {})}});
    }
    return out;
}

/// Un toque de más al terminar un canto no empieza el que sigue.
constexpr std::int64_t kReboteMs = 1200;

std::string aplicarConReloj(json& d, const std::string& accion, const json& a, const Momento& m) {
    const std::int64_t seg = m.grabaDesdeMs > 0 ? (m.ahoraMs - m.grabaDesdeMs) / 1000 : 0;
    if (accion == "marcar") return letras::marcar(d, a, m.grabaDesdeMs, seg);
    // Lo pide la ventana sola al empezar a grabar, y si la grabación se corta y vuelve.
    if (accion == "tramo") {
        letras::anotarTramo(d, m.grabaDesdeMs, m.grabaArchivo);
        letras::anotarTapado(d, true, m.grabaDesdeMs, seg);
        return {};
    }
    if (accion == "traer") {
        const std::string carpeta = texto(a, "carpeta");
        if (carpeta.empty()) {
            d["traer"] = nullptr;
            return {};
        }
        return letras::traer(d, archivosDe(carpeta), carpeta, logico(a, "guardar"), logico(a, "soloSala"));
    }
    const json antes = d;
    const std::int64_t hace = m.ahoraMs - d.value("limpioMs", std::int64_t{0});
    if (accion == "siguiente" && d.value("limpioMs", std::int64_t{0}) > 0 && hace >= 0 && hace < kReboteMs)
        return ba::i18n::traducir("cancionero", "Fue un toque de más: el canto recién terminó.");
    if (std::string e = letras::aplicar(d, accion, a); !e.empty()) return e;
    d["limpioMs"] =
        accion == "siguiente" && logico(antes, "visible") && !logico(d, "visible") ? m.ahoraMs : 0;
    if (accion == "reiniciar" || accion == "estrenar") return {};
    if (m.grabaDesdeMs > 0) {
        letras::anotarTramo(d, m.grabaDesdeMs, m.grabaArchivo);
        letras::anotarMinuto(d, antes, m.grabaDesdeMs, seg);
        letras::anotarTapado(d, logico(antes, "tapado"), m.grabaDesdeMs, seg);
    }
    // Lo que se canta de verdad, no lo que se prueba antes.
    if (m.grabaDesdeMs > 0 || m.transmiteDesdeMs > 0) letras::anotarCantado(d, m.dia);
    return {};
}

json vistaConReloj(const json& d, const Momento& m) {
    json con = d;
    con["grabaMs"] = m.grabaDesdeMs;
    con["hora"] = m.hora;
    json v = letras::publico(con);
    v["privado"] = letras::vista(con);
    return v;
}

json archivoDelOficio(const json& d, const std::string& cual, const Momento& m) {
    if (cual == "cantado") return {{"nombre", "lo-que-se-canto.csv"}, {"texto", letras::loQueSeCanto(d)}};
    if (cual != "hoja" && cual != "hoja-letras") return nullptr;
    return {{"nombre", cual + ".html"},
            {"texto", letras::hojaDelDia(
                          d, ba::i18n::llenar(ba::i18n::traducir("cancionero", "Hoja del día · %1"), {m.dia}),
                          cual == "hoja-letras")}};
}
/// Para «Deshacer: …». Lo que se carga en «Música» ya se nombra solo, con su título.
std::string dice(const std::string& accion, const json&, const json&, const json&) {
    for (const char* k : {"siguiente", "anterior", "mostrar", "repetir", "estribillo", "quitarLetra"})
        if (accion == k) return ba::i18n::traducir("cancionero", "la letra");
    if (accion == "silencio") return ba::i18n::traducir("cancionero", "el silencio");
    if (accion == "sala") return ba::i18n::traducir("cancionero", "la pantalla de la sala");
    return {};
}
} // namespace

Oficio cancionero() {
    Oficio o{"cancionero",     letras::vacio,     aplicarConReloj, vistaConReloj,
             rotulosDelOficio, accionesDelOficio, "biblioteca",    archivoDelOficio};
    o.dice = dice;
    return o;
}
} // namespace ba::app::oficio
