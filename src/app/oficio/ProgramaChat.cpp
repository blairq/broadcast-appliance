// src/app/oficio/ProgramaChat.cpp — ver ProgramaChat.hpp
#include "oficio/ProgramaChat.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace ba::app::oficio::chat {
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
constexpr std::size_t kOpcionesMax = 6;
constexpr int kSegundosMax = 3600;
constexpr std::size_t kResultados = 30;
/// Lo escrito a tiempo puede llegar tarde: YouTube manda los mensajes de a tandas. Y su reloj no es el de acá.
constexpr std::int64_t kEsperaMs = 15'000, kRelojMs = 2'000;
/// Con retardo se suma además lo que tarda la plataforma, para que nadie se quede sin votar.
constexpr std::int64_t kAtrasoMs = 5'000;

constexpr std::size_t kAvisos = 100;
/// Cuánto se ve cada alerta, y el hueco para que la siguiente entre de nuevo. Una fila más larga que esto llega
/// tan tarde que ya no se entiende: esas quedan solo en la lista.
constexpr std::int64_t kAlertaMs = 7'000, kHuecoMs = 1'500, kFilaMs = 90'000;
constexpr std::int64_t kViejoMs = 10 * 60'000; ///< un aviso más viejo que esto es de antes de reconectar
constexpr int kCantidadMax = 1'000'000;

bool esAviso(const std::string& tipo) {
    return tipo == "suscripcion" || tipo == "regalo" || tipo == "raid" || tipo == "superchat" || tipo == "miembro";
}

/// Para comparar lo que escribe la gente: minúsculas, sin acentos y sin espacios de más.
std::string plano(const std::string& s) {
    static const std::pair<const char*, char> kAcentos[] = {
        {"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ñ", 'n'},
        {"Á", 'a'}, {"É", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ú", 'u'}, {"Ü", 'u'}, {"Ñ", 'n'}};
    std::string t;
    for (std::size_t i = 0; i < s.size();) {
        bool hecho = false;
        for (const auto& [de, a] : kAcentos)
            if (s.compare(i, 2, de) == 0) {
                t += a, i += 2, hecho = true;
                break;
            }
        if (hecho) continue;
        const char c = s[i++];
        t += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    }
    return recortar(t);
}

bool abierto(const json& j, const Momento& m) {
    const std::int64_t hasta = j.value("hastaMs", 0LL);
    return texto(j, "estado") == "abierto" && (hasta == 0 || m.ahoraMs < hasta);
}

/// Qué opción vota un mensaje (desde 0), o -1. «2», «!2», «#2» y «2 dale» valen; «20» y «2-1», no.
int votoDe(const json& opciones, const std::string& mensaje) {
    std::string t = plano(mensaje);
    for (std::size_t i = 0; i < opciones.size(); ++i)
        if (t == plano(opciones[i].get<std::string>())) return static_cast<int>(i);
    if (!t.empty() && (t[0] == '!' || t[0] == '#')) t.erase(0, 1);
    if (t.empty() || t[0] < '1' || t[0] > '9' || (t.size() > 1 && t[1] != ' ')) return -1;
    const int n = t[0] - '1';
    return n < static_cast<int>(opciones.size()) ? n : -1;
}

/// Las palabras, sin signos y separadas por un espacio, con uno a cada lado.
std::string palabras(const std::string& s) {
    std::string t = " ";
    for (const char c : plano(s)) {
        const bool letra = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c & 0x80) != 0;
        if (letra) t += c;
        else if (t.back() != ' ') t += ' ';
    }
    if (t.back() != ' ') t += ' ';
    return t;
}

/// Está la palabra (o la frase) entera en el mensaje, aunque lleve signos al lado.
bool dice(const std::string& mensaje, const std::string& palabra) {
    return palabras(mensaje).find(palabras(palabra)) != std::string::npos;
}

/// Lo que tienen en común: cuándo se abrió, hasta cuándo ve la cuenta el público y hasta cuándo se acepta.
json abrir(const char* tipo, const std::string& titulo, const json& a, const Momento& m) {
    const int s = std::clamp(entero(a, "segundos"), 0, kSegundosMax);
    const std::int64_t mas = m.retardoMs > 0 ? m.retardoMs + kAtrasoMs : 0;
    return {{"tipo", tipo}, {"titulo", titulo}, {"estado", "abierto"}, {"desdeMs", m.ahoraMs},
            {"enPantallaMs", s > 0 ? m.ahoraMs + s * 1000LL : 0}, {"hastaMs", s > 0 ? m.ahoraMs + s * 1000LL + mas : 0},
            {"soloEscena", logico(a, "solo_escena")}, {"cadaEntrada", logico(a, "cada_entrada")}, {"gente", json::object()}};
}

/// Las partes de cien, que siempre suman cien: lo que sobra al redondear va a las que más perdieron.
std::vector<int> partes(const std::vector<int>& votos, int total) {
    std::vector<int> p(votos.size(), 0);
    if (total <= 0) return p;
    std::vector<std::pair<int, std::size_t>> resto;
    int suma = 0;
    for (std::size_t i = 0; i < votos.size(); ++i) {
        p[i] = votos[i] * 100 / total;
        suma += p[i];
        resto.emplace_back(-(votos[i] * 100 % total), i);
    }
    std::stable_sort(resto.begin(), resto.end());
    for (std::size_t k = 0; k < resto.size() && suma < 100; ++k, ++suma) ++p[resto[k].second];
    return p;
}

json opcionesDe(const json& j) {
    std::vector<int> votos(j["opciones"].size(), 0);
    for (const auto& x : j["gente"])
        if (const int n = x.is_number_integer() ? x.get<int>() : -1; n >= 0 && n < static_cast<int>(votos.size())) ++votos[static_cast<std::size_t>(n)];
    const int mas = votos.empty() ? 0 : *std::max_element(votos.begin(), votos.end());
    const std::vector<int> parte = partes(votos, static_cast<int>(j["gente"].size()));
    json ops = json::array();
    for (std::size_t i = 0; i < votos.size(); ++i)
        ops.push_back({{"titulo", j["opciones"][i]}, {"votos", votos[i]}, {"parte", parte[i]}, {"gana", mas > 0 && votos[i] == mas}});
    return ops;
}

/// Lo que se saca de la pantalla no se pierde: hace falta para entregar el premio o contar qué salió.
void archivar(json& d, const Momento& m) {
    const json& j = d["juego"];
    if (!j.is_object() || j["gente"].empty()) return;
    json r = {{"tipo", j["tipo"]}, {"titulo", j["titulo"]}, {"ms", m.ahoraMs}, {"total", j["gente"].size()}};
    if (texto(j, "tipo") == "sorteo") {
        if (j["salieron"].empty()) return;
        r["ganadores"] = j["salieron"];
    } else {
        r["opciones"] = opcionesDe(j);
    }
    json& l = d["resultados"];
    if (!l.is_array()) l = json::array();
    l.insert(l.begin(), r);
    if (l.size() > kResultados) l.erase(l.begin() + static_cast<std::ptrdiff_t>(kResultados), l.end());
}
/// Al reconectar, la plataforma puede mandar de nuevo lo de hace un rato: no se agradece ni se suma dos veces.
bool esNuevo(const json& d, const json& x, const Momento& m) {
    const std::int64_t ms = x.value("ms", 0LL);
    if (ms <= 0) return true;
    if (ms < m.ahoraMs - kViejoMs) return false;
    return std::none_of(d["avisos"].begin(), d["avisos"].end(), [&](const json& a) {
        return a.value("ms", 0LL) == ms && texto(a, "tipo") == texto(x, "tipo") && texto(a, "nombre") == texto(x, "author") && texto(a, "fuente") == texto(x, "source");
    });
}

/// Un aviso nuevo: a la lista, a la fila de la pantalla y a la meta.
void avisar(json& d, const json& x, const Momento& m) {
    json& l = d["avisos"];
    if (!l.is_array()) l = json::array();
    json a = {{"id", idNuevo(l, "a")}, {"tipo", texto(x, "tipo")}, {"nombre", texto(x, "author")}, {"fuente", texto(x, "source")},
              {"cantidad", std::clamp(entero(x, "cantidad", 1), 1, kCantidadMax)}, {"monto", texto(x, "monto")}, {"texto", texto(x, "text")},
              {"ms", x.value("ms", 0LL) > 0 ? x.value("ms", 0LL) : m.ahoraMs}, {"desdeMs", 0}, {"prueba", logico(x, "prueba")}};
    if (logico(d["alertas"], "pantalla", true) || logico(a, "prueba")) {
        std::int64_t desde = m.ahoraMs;
        for (const auto& o : l)
            if (const std::int64_t s = o.value("desdeMs", 0LL); s > 0) desde = std::max(desde, s + kAlertaMs + kHuecoMs);
        if (desde <= m.ahoraMs + kFilaMs) a["desdeMs"] = desde;
    }
    if (!logico(a, "prueba") && d["meta"].is_object() && logico(d["alertas"], "meta", true))
        d["meta"]["van"] = entero(d["meta"], "van") + suscripciones(a);
    l.push_back(a);
    if (l.size() > kAvisos) l.erase(l.begin());
}
} // namespace

std::optional<std::string> aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    json& j = d["juego"];
    if (accion == "votacion") {
        const std::string titulo = texto(a, "titulo");
        json opciones = json::array();
        for (const std::string& l : lineas(texto(a, "opciones"))) opciones.push_back(l);
        if (titulo.empty()) return traducir("oficio", "Escribí qué se vota.");
        if (opciones.size() < 2 || opciones.size() > kOpcionesMax)
            return llenar(traducir("oficio", "Van de 2 a %1 opciones, una por línea."), {std::to_string(kOpcionesMax)});
        archivar(d, m);
        j = abrir("votacion", titulo, a, m);
        j["opciones"] = opciones;
        return "";
    }
    if (accion == "sorteo") {
        const std::string titulo = texto(a, "titulo"), palabra = texto(a, "palabra");
        if (palabras(palabra) == " ") return traducir("oficio", "Elegí la palabra que hay que escribir para anotarse.");
        archivar(d, m);
        j = abrir("sorteo", titulo.empty() ? traducir("oficio", "Sorteo") : titulo, a, m);
        j.update({{"palabra", palabra}, {"soloMiembros", logico(a, "solo_miembros")}, {"salieron", json::array()},
                  {"sacados", json::array()}, {"mostrado", false}});
        return "";
    }
    if (accion == "contar") {
        for (const auto& x : a.value("mensajes", json::array()))
            if (esAviso(texto(x, "tipo")) && !texto(x, "author").empty() && esNuevo(d, x, m)) avisar(d, x, m);
        if (!escucha(d)) return "";
        const std::int64_t desde = j.value("desdeMs", 0LL), hasta = j.value("hastaMs", 0LL);
        if (hasta > 0 && m.ahoraMs > hasta + kEsperaMs) return "";
        const bool votan = texto(j, "tipo") == "votacion";
        for (const auto& x : a.value("mensajes", json::array())) {
            const std::string autor = texto(x, "author"), t = texto(x, "text");
            if (autor.empty()) continue;
            // Vale cuándo se escribió, no cuándo llegó.
            const std::int64_t ms = x.value("ms", 0LL) > 0 ? x.value("ms", 0LL) : m.ahoraMs;
            if (ms < desde - kRelojMs || (hasta > 0 && ms > hasta + (ms == m.ahoraMs ? 0 : kRelojMs))) continue;
            const std::string rol = texto(x, "role"), entrada = texto(x, "entrada");
            // En la sala, `cuenta` es la marca del teléfono (salir y entrar no suma otro voto). Quien arma
            // la votación puede contar cada entrada aparte: una tablet que pasa de mano en mano.
            const std::string cuenta = logico(j, "cadaEntrada") && !entrada.empty() ? entrada : texto(x, "cuenta");
            const std::string quien = texto(x, "source") + ":" + (cuenta.empty() ? autor : cuenta);
            if (votan) {
                if (const int v = votoDe(j["opciones"], t); v >= 0) {
                    j["gente"][quien] = v;
                    // Sin el número de la cuenta (Facebook da solo el nombre) se cuenta por nombre: dos
                    // con el mismo nombre son un voto. El conteo es aproximado, y se dice.
                    if (cuenta.empty()) j["porNombre"] = true;
                }
            } else if (rol != "owner" && dice(t, texto(j, "palabra"))) {
                if (logico(j, "soloMiembros") && rol != "member" && rol != "moderator") continue;
                if (std::find(j["sacados"].begin(), j["sacados"].end(), quien) != j["sacados"].end()) continue;
                j["gente"][quien] = {{"nombre", autor}, {"fuente", texto(x, "source")}, {"rol", rol}};
            }
        }
        return "";
    }
    if (accion == "cerrar_juego") {
        if (!j.is_object()) return traducir("oficio", "No hay nada abierto.");
        j["estado"] = "cerrado";
        return "";
    }
    if (accion == "sortear") {
        if (!j.is_object() || texto(j, "tipo") != "sorteo") return traducir("oficio", "Abrí primero un sorteo.");
        // Al que ya salió no le vuelve a tocar: se sortea de nuevo si el primero no contesta.
        std::vector<std::string> quedan;
        for (const auto& [quien, x] : j["gente"].items())
            if (std::none_of(j["salieron"].begin(), j["salieron"].end(), [&q = quien](const json& s) { return texto(s, "id") == q; }))
                quedan.push_back(quien);
        if (quedan.empty()) return traducir("oficio", "No queda nadie anotado.");
        const std::string& toco = quedan[m.azar % quedan.size()];
        j["estado"] = "cerrado";
        json g = j["gente"][toco];
        g["id"] = toco, g["ms"] = m.ahoraMs;
        j["salieron"].push_back(g);
        j["mostrado"] = false; // primero lo lee quien conduce: un apodo puede ser cualquier cosa
        return "";
    }
    if (accion == "mostrar_ganador") {
        if (!j.is_object() || j.value("salieron", json::array()).empty()) return traducir("oficio", "Todavía no salió nadie.");
        j["mostrado"] = logico(a, "mostrar", true);
        return "";
    }
    if (accion == "sacar_anotado") {
        const std::string id = texto(a, "id");
        if (!j.is_object() || texto(j, "tipo") != "sorteo" || !j["gente"].contains(id)) return traducir("oficio", "Esa persona no está anotada.");
        j["gente"].erase(id);
        j["sacados"].push_back(id);
        // Si era quien ganó, el sorteo queda como antes de sacarla.
        if (!j["salieron"].empty() && texto(j["salieron"].back(), "id") == id) j["salieron"].erase(j["salieron"].size() - 1), j["mostrado"] = false;
        return "";
    }
    if (accion == "alertas") {
        if (!d["alertas"].is_object()) d["alertas"] = json::object();
        for (const char* k : {"pantalla", "meta", "web"})
            if (a.contains(k)) d["alertas"][k] = logico(a, k);
        // Apagarlas saca también la que se está viendo y las que esperan.
        if (!logico(d["alertas"], "pantalla", true))
            for (auto& x : d["avisos"]) x["desdeMs"] = 0;
        return "";
    }
    if (accion == "probar_alerta") {
        for (auto it = d["avisos"].begin(); it != d["avisos"].end();) it = logico(*it, "prueba") ? d["avisos"].erase(it) : it + 1;
        const std::string tipo = texto(a, "tipo");
        avisar(d, {{"tipo", esAviso(tipo) ? tipo : "suscripcion"}, {"author", traducir("oficio", "Prueba")}, {"cantidad", entero(a, "cantidad", 1)},
                   {"monto", texto(a, "monto")}, {"prueba", true}}, m);
        return "";
    }
    if (accion == "quitar_aviso") {
        std::string e;
        const json* x = pedirPorId(d["avisos"], a, e);
        if (x == nullptr) return e;
        if (!logico(*x, "prueba") && d["meta"].is_object() && logico(a, "de_la_meta")) d["meta"]["van"] = std::max(0, entero(d["meta"], "van") - suscripciones(*x));
        quitarPorId(d["avisos"], texto(a, "id"));
        return "";
    }
    if (accion == "quitar_juego") {
        archivar(d, m);
        j = nullptr;
        return "";
    }
    if (accion == "colores") {
        json c = json::object();
        for (const char* k : {"acento", "fondo", "tinta", "tema"})
            if (const std::string v = texto(a, k); !v.empty()) c[k] = v;
        if (a.contains("redondeo")) c["redondeo"] = std::clamp(entero(a, "redondeo", 14), 0, 40);
        d["colores"] = c.empty() ? json(nullptr) : c;
        return "";
    }
    return std::nullopt;
}

json vista(const json& d, const Momento& m) {
    const json j = d.value("juego", json());
    if (!j.is_object()) return nullptr;
    const bool va = abierto(j, m);
    json v = {{"tipo", texto(j, "tipo")}, {"titulo", texto(j, "titulo")}, {"estado", va ? "abierto" : "cerrado"},
              {"hastaMs", va ? j.value("hastaMs", 0LL) : 0LL}, {"enPantallaMs", va ? j.value("enPantallaMs", 0LL) : 0LL},
              {"total", j["gente"].size()}};
    if (texto(j, "tipo") == "sorteo") {
        v["palabra"] = texto(j, "palabra");
        v["ganador"] = logico(j, "mostrado") && !j["salieron"].empty() ? texto(j["salieron"].back(), "nombre") : "";
        v["fuente"] = texto(v, "ganador").empty() ? "" : texto(j["salieron"].back(), "fuente");
        return v;
    }
    v["opciones"] = opcionesDe(j);
    v["aproximado"] = logico(j, "porNombre");
    v["empate"] = std::count_if(v["opciones"].begin(), v["opciones"].end(), [](const json& o) { return logico(o, "gana"); }) > 1;
    return v;
}

json privado(const json& d, const Momento& m) {
    json p = {{"resultados", d.value("resultados", json::array())}, {"anotados", json::array()}, {"quedan", 0}, {"salio", nullptr}, {"mostrado", false}, {"faltan", -1}};
    p["juego"] = vista(d, m);
    if (p["juego"].is_object()) p["juego"]["soloEscena"] = !esPublico(d);
    if (!p["resultados"].is_array()) p["resultados"] = json::array();
    const json j = d.value("juego", json());
    // De a cinco segundos: el gráfico es una imagen quieta y se dibuja de nuevo en cada cambio.
    if (const std::int64_t fin = j.is_object() ? j.value("enPantallaMs", 0LL) : 0; fin > m.ahoraMs && abierto(j, m)) p["faltan"] = (fin - m.ahoraMs + 4999) / 5000 * 5;
    if (!j.is_object() || texto(j, "tipo") != "sorteo") return p;
    for (const auto& [id, x] : j["gente"].items()) {
        json uno = x;
        uno["id"] = id;
        p["anotados"].push_back(uno);
    }
    p["quedan"] = j["gente"].size() - j["salieron"].size();
    p["mostrado"] = logico(j, "mostrado");
    if (!j["salieron"].empty()) p["salio"] = j["salieron"].back();
    return p;
}

bool esPublico(const json& d) {
    const auto j = d.find("juego");
    return j == d.end() || !j->is_object() || !logico(*j, "soloEscena");
}

json conColores(json valores, const json& colores) {
    if (colores.is_object())
        for (const char* k : {"acento", "fondo", "tinta", "redondeo"})
            if (colores.contains(k)) valores[k] = colores[k];
    return valores;
}

json rotulo(const json& v, const json& colores, int faltan) {
    if (!v.is_object()) return {{"ocultar", "votacion"}};
    // Un solo valor con todo: el gráfico lo dibuja entero en cada cambio.
    json datos = v;
    datos["faltan"] = faltan;
    return {{"grafico", "votacion"}, {"valores", conColores({{"datos", datos.dump()}}, colores)}, {"avisar", texto(v, "estado") == "abierto"}};
}

json alerta(const json& d, const Momento& m) {
    for (const auto& a : d.value("avisos", json::array()))
        if (const std::int64_t s = a.value("desdeMs", 0LL); s > 0 && m.ahoraMs >= s && m.ahoraMs < s + kAlertaMs) {
            json v = json::object();
            for (const char* k : {"tipo", "nombre", "fuente", "cantidad", "monto", "texto", "prueba"}) v[k] = a[k];
            return v;
        }
    return nullptr;
}

int suscripciones(const json& aviso) {
    const std::string tipo = texto(aviso, "tipo");
    return tipo == "regalo" ? entero(aviso, "cantidad", 1) : tipo == "suscripcion" || tipo == "miembro" ? 1 : 0;
}

json gracias(const json& d) {
    json l = json::array();
    if (!logico(d.value("alertas", json::object()), "web")) return l;
    for (const auto& a : d.value("avisos", json::array()))
        if (!logico(a, "prueba")) l.push_back({{"tipo", a["tipo"]}, {"nombre", a["nombre"]}, {"cantidad", a["cantidad"]}});
    return l;
}

bool escucha(const json& d) {
    const auto j = d.find("juego");
    return j != d.end() && j->is_object() && texto(*j, "estado") == "abierto";
}

json acciones() {
    return {{"votacion", "reemplaza a lo que esté abierto. titulo, opciones (de 2 a 6, una por línea), segundos (0 = hasta cerrarla), solo_escena (no sale en la página web), cada_entrada (en la sala, cada vez que alguien entra cuenta aparte; de fábrica, un voto por teléfono aunque salga y vuelva): el chat vota escribiendo el número o la opción"},
            {"sorteo", "palabra (la que se escribe para anotarse), titulo, segundos (0 = hasta cerrarlo), solo_escena (no sale en la página web), solo_miembros (suscriptores y miembros del canal)"},
            {"sortear", "saca a alguien entre los anotados y cierra; otra vez, saca a otro. No se ve hasta mostrar_ganador"},
            {"mostrar_ganador", "pone en la pantalla y en la página a quien salió (mostrar false lo saca)"},
            {"sacar_anotado", "id: saca a alguien del sorteo y no lo deja volver a anotarse"},
            {"cerrar_juego", "cierra la votación o el sorteo; el resultado sigue a la vista"},
            {"quitar_juego", "lo saca de la pantalla y de la página; el resultado queda guardado"},
            {"alertas", "pantalla, meta, web (cada una true o false): si las suscripciones, los regalos, los raids y los Super Chat se ven en la escena, si los suscriptores suman solos a la meta y si los nombres salen en la página web"},
            {"probar_alerta", "tipo (suscripcion, regalo, raid, superchat, miembro), cantidad, monto: una de mentira, para verla en la escena; la meta sube solo mientras se ve"},
            {"quitar_aviso", "id, de_la_meta (true: también lo descuenta): saca a alguien de la lista y de la página"},
            {"colores", "acento, fondo, tinta (#rrggbb), redondeo (0 a 40), tema: los colores de la meta, la votación, las alertas, la cuenta y «Auspicia» en pantalla; vacío, los de fábrica"}};
}

} // namespace ba::app::oficio::chat
