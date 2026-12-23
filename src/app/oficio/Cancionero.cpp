#include "oficio/Cancionero.hpp"
#include "oficio/Oficio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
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

std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : static_cast<char>(c);
    });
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
    for (const char* k : {"mayusculas", "titulo", "sigue", "transmision"})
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
            if (m.is_object() && !texto(m, "item").empty() && !texto(m, "archivo").empty() &&
                m.contains("seg") && m["seg"].is_number_integer())
                s["marcas"].push_back(m);
    if (d.contains("serie") && d["serie"].is_number_integer()) s["serie"] = d["serie"];
    s["silencio"] = si(d, "silencio");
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
                                  {"estribilloSiempre", true},
                                  {"letra", ""}});
            i = static_cast<int>(biblioteca.size()) - 1;
        }
        json& c = biblioteca[i];
        for (const char* k : {"titulo", "autor", "licencia", "letra"})
            if (a.contains(k) && a[k].is_string()) c[k] = recortar(texto(a, k));
        for (const char* k : {"publicarLetra", "estribilloSiempre"})
            if (a.contains(k) && a[k].is_boolean()) c[k] = a[k];
        if (texto(c, "titulo").empty()) return tr("Ponele un título al canto.");
        // Una corrección de la letra llega también al orden de hoy.
        for (json& it : orden)
            if (texto(it, "canto") == texto(c, "id")) rehacerPartes(it, c);
        acomodarLugar(d);
        if (si(a, "agregar")) return hacer(d, "agregar", {{"canto", c["id"]}});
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
        json it = {{"id", ""},        {"tipo", "canto"},        {"canto", ""}, {"titulo", ""},
                   {"cita", ""},      {"fuente", ""},           {"quien", ""}, {"publicarLetra", false},
                   {"quieto", false}, {"partes", json::array()}};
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
        return it["tipo"] == "canto" ? std::string() : hacer(d, "cambiar", campos);
    }
    if (accion == "cambiar") {
        const int i = lugarDe(orden, texto(a, "id"));
        if (i < 0) return tr("Esa parte ya no está en el orden.");
        json& it = orden[i];
        for (const char* k : {"titulo", "cita", "fuente", "quien"})
            if (a.contains(k) && a[k].is_string()) it[k] = recortar(texto(a, k));
        for (const char* k : {"quieto", "publicarLetra"})
            if (a.contains(k) && a[k].is_boolean()) it[k] = a[k];
        if (a.contains("texto") && a["texto"].is_string())
            it["partes"] = it["tipo"] == "canto" ? partesDeLetra(texto(a, "texto"), true)
                                                 : partesDeLectura(texto(a, "texto"));
        if (texto(it, "titulo").empty()) it["titulo"] = texto(it, "cita");
        if (texto(it, "titulo").empty()) return tr("Ponele un título.");
        acomodarLugar(d);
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

    // --- En vivo -------------------------------------------------------------------------------
    if (accion == "silencio") {
        d["silencio"] = si(a, "si", true);
        if (si(d, "silencio")) d["visible"] = false;
        return {};
    }
    if (accion == "quitarLetra") {
        d["visible"] = false;
        return {};
    }
    if (accion == "reiniciar") {
        d["actual"] = nullptr;
        d["vuelve"] = "";
        d["visible"] = d["silencio"] = d["empezado"] = false;
        d["marcas"] = json::array();
        return {};
    }
    if (accion == "siguiente") {
        const Paso p = siguientePaso(d);
        if (p.que == "fin")
            return orden.empty() ? tr("Todavía no hay cantos ni lecturas en el orden.")
                                 : tr("Ya pasó todo el orden.");
        if (p.que == "silencio") {
            d["silencio"] = false;
        } else if (p.que == "limpiar") {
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

void anotarMinuto(json& d, const json& antes, std::int64_t seg, const std::string& archivo) {
    if (archivo.empty() || seg < 0 || !d["orden"].is_array()) return;
    const auto enCurso = [](const json& x) {
        const Lugar l = lugar(x);
        return l.item >= 0 && (si(x, "visible") || si(x, "empezado")) ? x["orden"][l.item] : json();
    };
    json& marcas = d["marcas"];
    const auto marcar = [&marcas, &archivo](const json& it, std::int64_t cuando) {
        if (!it.is_object()) return;
        if (!marcas.empty() && texto(marcas.back(), "archivo") == archivo &&
            texto(marcas.back(), "item") == texto(it, "id"))
            return;
        marcas.push_back(
            {{"item", it["id"]}, {"titulo", texto(it, "titulo")}, {"seg", cuando}, {"archivo", archivo}});
    };
    // Se empezó a grabar con una parte ya en curso: el video arranca con ella.
    if (marcas.empty() || texto(marcas.back(), "archivo") != archivo) marcar(enCurso(sanos(antes)), 0);
    marcar(enCurso(d), seg);
}

json vista(const json& datos) {
    json v = sanos(datos);
    const Lugar l = lugar(v);
    const bool visible = si(v, "visible") && l.item >= 0;

    // Qué hace el botón grande ahora, para decirlo antes de tocarlo.
    const Paso p = siguientePaso(v);
    json viene = {{"que", p.que}, {"titulo", ""}, {"texto", ""}, {"otro", false}};
    if (p.que == "mostrar") {
        const json& it = v["orden"][p.item];
        viene["titulo"] = texto(it, "titulo");
        viene["texto"] = p.parte >= 0 ? primerRenglon(it["partes"][p.parte]) : std::string();
        viene["otro"] = p.item != l.item || l.parte < 0;
    }
    v["viene"] = std::move(viene);

    // Cada parte va hasta que empieza la que sigue en la misma grabación (0 = hasta el final).
    json cortes = json::array();
    for (std::size_t i = 0; i < v["marcas"].size(); ++i) {
        const json& m = v["marcas"][i];
        const bool sigue = i + 1 < v["marcas"].size() && v["marcas"][i + 1]["archivo"] == m["archivo"];
        const std::int64_t desde = m["seg"],
                           hasta = sigue ? v["marcas"][i + 1]["seg"].get<std::int64_t>() : 0;
        // Tocar dos veces seguidas no es un momento.
        if (sigue && hasta - desde < 5) continue;
        const int en = lugarDe(v["orden"], texto(m, "item"));
        cortes.push_back({{"id", texto(m, "item") + "@" + std::to_string(desde) + "@" + texto(m, "archivo")},
                          {"titulo", en >= 0 ? texto(v["orden"][en], "titulo") : texto(m, "titulo")},
                          {"desde", desde},
                          {"hasta", hasta},
                          {"archivo", m["archivo"]}});
    }
    v["cortes"] = std::move(cortes);

    json sinLetra = json::array(), sinLicencia = json::array();
    for (const json& it : v["orden"]) {
        if (texto(it, "tipo") != "canto") continue;
        if (it["partes"].empty()) sinLetra.push_back(texto(it, "titulo"));
        const int c = lugarDe(v["biblioteca"], texto(it, "canto"));
        if (c >= 0 && texto(v["biblioteca"][c], "licencia").empty())
            sinLicencia.push_back(texto(it, "titulo"));
    }
    v["avisos"] = {{"sinLetra", std::move(sinLetra)}, {"sinLicencia", std::move(sinLicencia)}};

    // Lo que tiene que estar en pantalla. Van siempre todos: así el que sobra se saca.
    const json& sala = v["sala"];
    // En la sala el fondo no se va nunca: lo que cambia es la letra, y sin letra queda quieto.
    json enSala = {{"texto", ""}, {"titulo", ""}, {"sigue", ""}};
    json letra = {{"que", "ocultar"}, {"grafico", "letra"}},
         zocalo = {{"que", "ocultar"}, {"grafico", "zocalo"}};
    if (visible) {
        const json& it = v["orden"][l.item];
        if (l.parte >= 0 && si(sala, "transmision"))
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
        } else if (texto(it, "tipo") == "lectura") {
            enSala["texto"] = titulo; // mientras quien lee se acerca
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
    json orden = {{"renglones", std::move(renglones)}};
    for (const char* k : {"fondo", "letra", "acento", "tipografia"})
        enSala[k] = orden[k] = sala[k];
    for (const char* k : {"tamano", "alineacion", "lugar"})
        enSala[k] = sala[k];
    enSala["mayusculas"] = si(sala, "mayusculas") ? "si" : "no";
    v["efectos"] =
        json::array({std::move(letra),
                     std::move(zocalo),
                     {{"que", "grafico"}, {"grafico", "letra-sala"}, {"valores", std::move(enSala)}},
                     {{"que", "grafico"}, {"grafico", "orden-celebracion"}, {"valores", std::move(orden)}}});
    return v;
}

json publico(const json& datos) {
    const json d = sanos(datos);
    json orden = json::array();
    for (const json& it : d["orden"]) {
        json partes = json::array();
        if (si(it, "publicarLetra"))
            for (const json& p : it["partes"])
                partes.push_back(texto(p, "texto"));
        orden.push_back({{"id", texto(it, "id")},
                         {"tipo", texto(it, "tipo")},
                         {"titulo", texto(it, "titulo")},
                         {"cita", texto(it, "cita")},
                         {"partes", std::move(partes)}});
    }
    json actual = nullptr;
    const Lugar l = lugar(d);
    if (l.item >= 0)
        actual = {
            {"item", texto(d["orden"][l.item], "id")},
            {"parte", l.parte >= 0 && !orden[l.item]["partes"].empty() ? json(l.parte) : json(nullptr)}};
    return {{"orden", std::move(orden)}, {"actual", std::move(actual)}};
}

} // namespace ba::app::oficio::letras

namespace ba::app::oficio {
namespace {

/// Arriba, lo que sale en la página; en `privado`, lo que ve la ventana.
json vistaDelOficio(const json& d, const Momento&) {
    json v = letras::publico(d);
    v["privado"] = letras::vista(d);
    return v;
}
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
    return {{"ponerCanto",
             "guarda un canto para todas las semanas: titulo, autor, licencia, letra (un renglón vacío entre "
             "estrofas; «Estribillo:» arriba del estribillo), estribilloSiempre, publicarLetra; id para "
             "cambiarlo; agregar: true lo suma también a hoy"},
            {"quitarCanto", "id del canto guardado"},
            {"agregar",
             "al orden de hoy: canto (id del guardado), o tipo: lectura | momento con titulo, cita, fuente, "
             "quien, texto, quieto (un momento de silencio); antes: id del que queda después"},
            {"cambiar",
             "id del orden y lo que cambia: titulo, cita, fuente, quien, texto, quieto, publicarLetra"},
            {"mover", "id del orden, antes: id del que queda después (vacío = al final)"},
            {"quitar", "id del orden"},
            {"mostrar", "item: id del orden, parte: id de la estrofa (vacío = la primera). Sale en pantalla"},
            {"siguiente", "la estrofa que sigue; al final del canto limpia la pantalla. Sale en pantalla"},
            {"anterior", ""},
            {"repetir", "vuelve al principio de la estrofa"},
            {"estribillo", "va al estribillo y después sigue donde estaba"},
            {"quitarLetra", "limpia la pantalla sin perder el lugar"},
            {"silencio", "si: true | false. Mientras dura no sale ninguna letra"},
            {"reiniciar", "vuelve al principio del orden"},
            {"sala",
             "cómo se ve la letra en el proyector de la sala (gráfico letra-sala) y el orden de hoy "
             "(orden-celebracion): tema: programa | oscuro | claro | propio; fondo, letra, acento (#rrggbb); "
             "tamano (48 a 140); alineacion: centro | izquierda; lugar: centro | abajo; tipografia: sans | "
             "serif; mayusculas, titulo, sigue (el renglón que viene): true | false; transmision: false deja "
             "la letra solo en la sala"}};
}
} // namespace

Oficio cancionero() {
    return {"cancionero",
            letras::vacio,
            [](json& d, const std::string& accion, const json& a, const Momento& m) {
                const json antes = d;
                std::string e = letras::aplicar(d, accion, a);
                if (e.empty() && m.grabaDesdeMs > 0 && accion != "reiniciar")
                    letras::anotarMinuto(d, antes, (m.ahoraMs - m.grabaDesdeMs) / 1000, m.grabaArchivo);
                return e;
            },
            vistaDelOficio,
            rotulosDelOficio,
            accionesDelOficio,
            "biblioteca"};
}
} // namespace ba::app::oficio
