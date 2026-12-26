// src/app/oficio/ProgramaChat.cpp — ver ProgramaChat.hpp
#include "oficio/ProgramaChat.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <map>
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
constexpr std::size_t kAnotadosEnVentana = 300;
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

/// Ya cerró, pero todavía llega lo que se escribió a tiempo: cuántos ms faltan para dejar de esperarlo (0 = nada).
std::int64_t llegan(const json& j, const Momento& m) {
    const std::int64_t hasta = j.value("hastaMs", 0LL);
    if (texto(j, "estado") != "abierto" || hasta == 0 || m.ahoraMs < hasta) return 0;
    return std::max<std::int64_t>(0, hasta + kEsperaMs - m.ahoraMs);
}

/// Sin los signos de los costados: espacios, puntuación, y lo que acompaña a un emoji de número («1️⃣»).
std::string sinSignos(std::string t) {
    for (const char* signo : {"\xC2\xA1", "\xC2\xBF"}) // «¡» y «¿»
        for (std::size_t i = t.find(signo); i != std::string::npos; i = t.find(signo, i)) t.replace(i, 2, " ");
    static const char* kColas[] = {"\xEF\xB8\x8F", "\xE2\x83\xA3"}; // variante de emoji y la tecla
    for (bool cambio = true; cambio;) {
        cambio = false;
        for (const char* c : kColas)
            if (const std::size_t n = std::char_traits<char>::length(c); t.size() >= n && t.compare(t.size() - n, n, c) == 0) t.erase(t.size() - n), cambio = true;
        while (!t.empty() && static_cast<unsigned char>(t.back()) < 0x80 && !std::isalnum(static_cast<unsigned char>(t.back()))) t.pop_back(), cambio = true;
        while (!t.empty() && static_cast<unsigned char>(t.front()) < 0x80 && !std::isalnum(static_cast<unsigned char>(t.front()))) t.erase(0, 1), cambio = true;
    }
    return t;
}

/// Qué opción vota un mensaje (desde 0), o -1. Vota el mensaje que es solo el número que muestra la pantalla
/// («2», «#2», «2!», «1️⃣», «voto 2»), o la opción entera. Con opciones que son números, el número es el
/// lugar en la lista, como se ve: «1» vota la primera, diga lo que diga. «2 kills lleva» no vota.
int votoDe(const json& opciones, const std::string& mensaje) {
    std::string t = sinSignos(plano(mensaje));
    for (const char* antes : {"voto", "vote", "opcion", "option"})
        if (const std::size_t n = std::char_traits<char>::length(antes); t.size() > n && t.compare(0, n, antes) == 0 && (t[n] == ' ' || t[n] == ':'))
            t = sinSignos(t.substr(n));
    if (t.empty()) return -1;
    if (std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        const int n = t.size() <= 2 ? std::stoi(t) : 0;
        return n >= 1 && n <= static_cast<int>(opciones.size()) ? n - 1 : -1;
    }
    for (std::size_t i = 0; i < opciones.size(); ++i)
        if (t == sinSignos(plano(opciones[i].get<std::string>()))) return static_cast<int>(i);
    return -1;
}

/// Los que escriben solos en el chat: repiten la palabra del sorteo cuando alguien la pide.
bool esBot(const std::string& nombre) {
    static const char* kBots[] = {"nightbot", "streamelements", "streamlabs", "moobot", "fossabot", "wizebot", "botrix",
                                  "sery_bot", "soundalerts", "kofistreambot", "commanderroot", "streamlabs chatbot", "coebot", "deepbot"};
    const std::string n = plano(nombre);
    return std::any_of(std::begin(kBots), std::end(kBots), [&n](const char* b) { return n == b; });
}

/// Quien hace el programa no se anota: la producción en la sala, y quien transmite en las plataformas.
bool esDeLaCasa(const std::string& quien, const std::string& rol) { return rol == "owner" || quien == "room:host"; }

/// Cuánto adelanta el reloj de esta computadora al de cada plataforma, más lo menos que tarda en llegar un
/// mensaje: se mide con los mismos mensajes. Se renueva cada tanto, por si el reloj se corrige.
constexpr std::int64_t kRenovarRelojMs = 5 * 60'000;
/// Lo que tarda en llegar un mensaje no es un reloj corrido: hasta esto, no se corrige nada. Más, o un mensaje
/// que llega antes de escribirse, sí: se lo lleva a un segundo antes de llegar.
constexpr std::int64_t kLatenciaMs = 8'000, kLlegaMs = 1'000;
std::int64_t correccion(std::int64_t menor) { return menor < -kRelojMs || menor > kLatenciaMs ? menor - kLlegaMs : 0; }
std::int64_t diferencia(json& d, const std::string& fuente, const json& mensajes, const Momento& m) {
    std::int64_t menor = INT64_MAX;
    for (const auto& x : mensajes)
        if (const std::int64_t ms = x.value("ms", 0LL); ms > 0 && texto(x, "source") == fuente) menor = std::min(menor, m.ahoraMs - ms);
    if (!d["relojes"].is_object()) d["relojes"] = json::object();
    json& r = d["relojes"][fuente];
    if (menor != INT64_MAX && (!r.is_object() || menor < r.value("ms", 0LL) || m.ahoraMs - r.value("desdeMs", 0LL) > kRenovarRelojMs))
        r = {{"ms", menor}, {"desdeMs", m.ahoraMs}};
    return r.is_object() ? correccion(r.value("ms", 0LL)) : 0;
}

/// Las palabras, sin signos y separadas por un espacio, con uno a cada lado.
std::string palabras(const std::string& s) {
    std::string t = " ";
    std::string p = plano(s);
    for (const char* signo : {"\xC2\xA1", "\xC2\xBF"}) // «¡» y «¿»
        for (std::size_t i = p.find(signo); i != std::string::npos; i = p.find(signo, i)) p.replace(i, 2, " ");
    for (const char c : p) {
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

/// El nombre o lo que escribió no sale en la pantalla ni en la página: tiene un enlace, una de las palabras que
/// se eligieron, o es de alguien que se silenció en el chat. Queda en la lista de la ventana.
bool filtrado(const json& d, const json& a, const Momento& m) {
    const std::string nombre = plano(texto(a, "nombre")), dijo = plano(texto(a, "texto"));
    for (const char* enlace : {"http", "www.", ".com", ".net", ".gg", ".tv", ".io", ".ly", "discord"})
        if (nombre.find(enlace) != std::string::npos || dijo.find(enlace) != std::string::npos) return true;
    const json ajustes = d.value("alertas", json::object());
    std::string lista = ajustes.is_object() ? texto(ajustes, "palabras") : std::string();
    for (char& c : lista) if (c == ',' || c == ';') c = '\n';
    for (const std::string& p : lineas(lista))
        if (palabras(p) != " " && (dice(nombre, p) || dice(dijo, p))) return true;
    for (const auto& c : d.value("callados", json::array()))
        if (texto(c, "fuente") == texto(a, "fuente") && texto(c, "nombre") == texto(a, "nombre") && c.value("hastaMs", 0LL) > m.ahoraMs) return true;
    return false;
}

/// Un aviso nuevo: a la lista, a la fila de la pantalla y a la meta.
void avisar(json& d, const json& x, const Momento& m) {
    json& l = d["avisos"];
    if (!l.is_array()) l = json::array();
    json a = {{"id", idNuevo(l, "a")}, {"tipo", texto(x, "tipo")}, {"nombre", texto(x, "author")}, {"fuente", texto(x, "source")},
              {"cantidad", std::clamp(entero(x, "cantidad", 1), 1, kCantidadMax)}, {"monto", texto(x, "monto")}, {"texto", texto(x, "text")},
              {"ms", x.value("ms", 0LL) > 0 ? x.value("ms", 0LL) : m.ahoraMs}, {"desdeMs", 0}, {"prueba", logico(x, "prueba")}};
    if (!logico(a, "prueba") && filtrado(d, a, m)) a["filtrado"] = true;
    if ((logico(d["alertas"], "pantalla", true) || logico(a, "prueba")) && !logico(a, "filtrado")) {
        std::int64_t desde = m.ahoraMs;
        for (const auto& o : l)
            if (const std::int64_t s = o.value("desdeMs", 0LL); s > 0) desde = std::max(desde, s + kAlertaMs + kHuecoMs);
        if (desde <= m.ahoraMs + kFilaMs) a["desdeMs"] = desde;
    }
    if (!logico(a, "prueba") && d["meta"].is_object() && logico(d["alertas"], "meta", true))
        d["meta"]["van"] = entero(d["meta"], "van") + suscripciones(a);
    l.push_back(a);
    // Los más viejos se van de la lista, pero se cuentan: «y 100 más».
    if (l.size() > kAvisos) l.erase(l.begin()), d["avisosFuera"] = entero(d, "avisosFuera") + 1;
}

/// Reemplazar o sacar un sorteo sin ganador pierde a los anotados: se pide confirmarlo.
std::optional<std::string> sinPerder(const json& d, const json& a) {
    if (!hayGente(d) || logico(a, "confirmar")) return std::nullopt;
    return llenar(traducir("oficio", "Hay un sorteo con %1 anotados y sin ganador: se pierde la lista. Para seguir igual, confirmalo (confirmar: true)."),
                  {std::to_string(d["juego"]["gente"].size())});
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
        if (auto e = sinPerder(d, a)) return e;
        archivar(d, m);
        j = abrir("votacion", titulo, a, m);
        j["opciones"] = opciones;
        return "";
    }
    if (accion == "sorteo") {
        const std::string titulo = texto(a, "titulo"), palabra = texto(a, "palabra");
        if (palabras(palabra) == " ") return traducir("oficio", "Elegí la palabra que hay que escribir para anotarse.");
        if (auto e = sinPerder(d, a)) return e;
        archivar(d, m);
        j = abrir("sorteo", titulo.empty() ? traducir("oficio", "Sorteo") : titulo, a, m);
        j.update({{"palabra", palabra}, {"soloMiembros", logico(a, "solo_miembros")}, {"salieron", json::array()},
                  {"sacados", json::array()}, {"mostrado", false}});
        return "";
    }
    if (accion == "contar") {
        const json& mensajes = a.value("mensajes", json::array());
        // El reloj de la plataforma no es el de acá: se corrige con lo que tardan en llegar.
        std::map<std::string, std::int64_t> corre;
        for (const auto& x : mensajes)
            if (const std::string f = texto(x, "source"); !corre.contains(f)) corre[f] = diferencia(d, f, mensajes, m);
        for (const auto& x : mensajes)
            if (esAviso(texto(x, "tipo")) && !texto(x, "author").empty() && esNuevo(d, x, m)) avisar(d, x, m);
        if (!escucha(d)) return "";
        const std::int64_t desde = j.value("desdeMs", 0LL), hasta = j.value("hastaMs", 0LL);
        if (hasta > 0 && m.ahoraMs > hasta + kEsperaMs) return "";
        const bool votan = texto(j, "tipo") == "votacion";
        for (const auto& x : mensajes) {
            const std::string autor = texto(x, "author"), t = texto(x, "text");
            if (autor.empty()) continue;
            // Vale cuándo se escribió, no cuándo llegó.
            // Sin la hora de la plataforma vale cuándo llegó, sin tolerancia.
            const bool conHora = x.value("ms", 0LL) > 0;
            const std::int64_t ms = conHora ? x.value("ms", 0LL) + corre[texto(x, "source")] : m.ahoraMs;
            if (ms < desde - kRelojMs || (hasta > 0 && ms > hasta + (conHora ? kRelojMs : 0))) continue;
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
            } else if (!esDeLaCasa(quien, rol) && !esBot(autor) && palabras(t) == palabras(texto(j, "palabra"))) {
                if (logico(j, "soloMiembros") && rol != "member" && rol != "moderator") continue;
                if (std::find(j["sacados"].begin(), j["sacados"].end(), quien) != j["sacados"].end()) continue;
                if (!j["gente"].contains(quien)) j["gente"][quien] = {{"nombre", autor}, {"fuente", texto(x, "source")}, {"rol", rol}, {"ms", m.ahoraMs}};
            }
        }
        return "";
    }
    if (accion == "cerrar_juego") {
        if (!j.is_object()) return traducir("oficio", "No hay nada abierto.");
        // Lo escrito hasta ahora vale aunque llegue después: se cierra la hora y se esperan los últimos. Con
        // retardo, la gente lo ve cerrar más tarde.
        if (abierto(j, m)) {
            const std::int64_t hasta = m.ahoraMs + (m.retardoMs > 0 ? m.retardoMs + kAtrasoMs : 0);
            j["enPantallaMs"] = m.ahoraMs, j["hastaMs"] = hasta;
        }
        return "";
    }
    if (accion == "sortear") {
        if (!j.is_object() || texto(j, "tipo") != "sorteo") return traducir("oficio", "Abrí primero un sorteo.");
        // No se elige mientras haya quien se anotó a tiempo y todavía no llegó.
        if (abierto(j, m)) return traducir("oficio", "Primero cerrá la lista: después llegan los últimos que se anotaron a tiempo, y ahí se sortea.");
        if (const std::int64_t falta = llegan(j, m); falta > 0)
            return llenar(traducir("oficio", "Esperá %1 segundos: todavía llegan los que se anotaron a tiempo."), {std::to_string((falta + 999) / 1000)});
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
    if (accion == "sacar_de") {
        // Se borró o se silenció a alguien en el chat: sus alertas salen de la pantalla, de la fila y de la página.
        // Con `texto`, solo esa; con `minutos`, también las que lleguen en ese rato.
        const std::string fuente = texto(a, "fuente"), nombre = texto(a, "nombre"), dijo = texto(a, "texto");
        if (nombre.empty()) return traducir("oficio", "Falta a quién.");
        for (auto it = d["avisos"].begin(); it != d["avisos"].end();) {
            const bool es = !logico(*it, "prueba") && texto(*it, "nombre") == nombre && (fuente.empty() || texto(*it, "fuente") == fuente) &&
                            (dijo.empty() || texto(*it, "texto") == dijo);
            it = es ? d["avisos"].erase(it) : it + 1;
        }
        if (const int minutos = std::clamp(entero(a, "minutos"), 0, 24 * 60); minutos > 0) {
            json& c = d["callados"];
            if (!c.is_array()) c = json::array();
            for (auto it = c.begin(); it != c.end();) it = it->value("hastaMs", 0LL) <= m.ahoraMs ? c.erase(it) : it + 1;
            c.push_back({{"fuente", fuente}, {"nombre", nombre}, {"hastaMs", m.ahoraMs + minutos * 60'000LL}});
        }
        return "";
    }
    if (accion == "alertas") {
        if (!d["alertas"].is_object()) d["alertas"] = json::object();
        for (const char* k : {"pantalla", "meta", "web"})
            if (a.contains(k)) d["alertas"][k] = logico(a, k);
        if (a.contains("palabras")) d["alertas"]["palabras"] = texto(a, "palabras");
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
        if (auto e = sinPerder(d, a)) return e;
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

/// El juego, sin copiarlo: con miles de anotados, copiarlo cada segundo traba la ventana.
const json& juegoDe(const json& d) {
    static const json nada;
    const auto j = d.find("juego");
    return j != d.end() && j->is_object() ? *j : nada;
}

json vista(const json& d, const Momento& m) {
    const json& j = juegoDe(d);
    if (!j.is_object()) return nullptr;
    const bool va = abierto(j, m);
    json v = {{"tipo", texto(j, "tipo")}, {"titulo", texto(j, "titulo")}, {"estado", va ? "abierto" : "cerrado"},
              {"hastaMs", va ? j.value("hastaMs", 0LL) : 0LL}, {"enPantallaMs", va ? j.value("enPantallaMs", 0LL) : 0LL},
              {"total", j["gente"].size()}, {"llegan", (llegan(j, m) + 999) / 1000}};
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
    json p = {{"resultados", d.value("resultados", json::array())}, {"anotados", json::array()}, {"quedan", 0}, {"salio", nullptr}, {"mostrado", false}, {"faltan", -1},
              {"avisosFuera", entero(d, "avisosFuera")}, {"relojS", 0}};
    // Un reloj corrido de verdad se dice: también la hora de todo lo demás está mal.
    const json relojes = d.value("relojes", json::object());
    for (const auto& [f, r] : relojes.items())
        if (const std::int64_t c = r.is_object() ? correccion(r.value("ms", 0LL)) : 0; std::abs(c) > 30'000) p["relojS"] = c / 1000;
    p["juego"] = vista(d, m);
    if (p["juego"].is_object()) p["juego"]["soloEscena"] = !esPublico(d);
    if (!p["resultados"].is_array()) p["resultados"] = json::array();
    const json& j = juegoDe(d);
    // De a cinco segundos: el gráfico es una imagen quieta y se dibuja de nuevo en cada cambio.
    if (const std::int64_t fin = j.is_object() ? j.value("enPantallaMs", 0LL) : 0; fin > m.ahoraMs && abierto(j, m)) p["faltan"] = (fin - m.ahoraMs + 4999) / 5000 * 5;
    if (!j.is_object() || texto(j, "tipo") != "sorteo") return p;
    // En la ventana, los últimos que se anotaron alcanzan para sacar a alguien: con miles, la lista entera
    // se arma de nuevo cada segundo y traba todo. Los demás se cuentan.
    std::vector<std::pair<std::int64_t, const std::string*>> orden;
    for (const auto& [id, x] : j["gente"].items()) orden.emplace_back(x.value("ms", 0LL), &id);
    const std::size_t van = std::min(orden.size(), kAnotadosEnVentana);
    std::partial_sort(orden.begin(), orden.begin() + static_cast<std::ptrdiff_t>(van), orden.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (std::size_t i = 0; i < van; ++i) {
        json uno = j["gente"][*orden[i].second];
        uno["id"] = *orden[i].second;
        uno.erase("ms");
        p["anotados"].push_back(std::move(uno));
    }
    p["anotadosFuera"] = orden.size() - van;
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
        if (!logico(a, "prueba") && !logico(a, "filtrado")) l.push_back({{"tipo", a["tipo"]}, {"nombre", a["nombre"]}, {"cantidad", a["cantidad"]}});
    return l;
}

bool escucha(const json& d) {
    const auto j = d.find("juego");
    return j != d.end() && j->is_object() && texto(*j, "estado") == "abierto";
}

bool importa(const json& d, const json& mensajes) {
    const auto j = d.find("juego");
    const bool hay = j != d.end() && j->is_object() && texto(*j, "estado") == "abierto";
    for (const auto& x : mensajes) {
        if (esAviso(texto(x, "tipo"))) return true;
        if (!hay) continue;
        const std::string t = texto(x, "text");
        if (texto(*j, "tipo") == "votacion") {
            if (votoDe((*j)["opciones"], t) >= 0) return true;
        } else if (palabras(t) == palabras(texto(*j, "palabra"))) {
            const std::string cuenta = texto(x, "cuenta");
            if (!(*j)["gente"].contains(texto(x, "source") + ":" + (cuenta.empty() ? texto(x, "author") : cuenta))) return true;
        }
    }
    return false;
}

bool hayGente(const json& d) {
    const auto j = d.find("juego");
    return j != d.end() && j->is_object() && texto(*j, "tipo") == "sorteo" && !(*j)["gente"].empty() && j->value("salieron", json::array()).empty();
}

json acciones() {
    return {{"votacion", "reemplaza a lo que esté abierto (un sorteo sin ganador pide confirmar: true). titulo, opciones (de 2 a 6, una por línea), segundos (0 = hasta cerrarla), solo_escena (no sale en la página web), cada_entrada (en la sala, cada vez que alguien entra cuenta aparte; de fábrica, un voto por teléfono aunque salga y vuelva): el chat vota escribiendo solo el número de la opción (o «voto 2»), o la opción entera"},
            {"sorteo", "palabra (se anota quien escribe eso solo, sin nada más), titulo, segundos (0 = hasta cerrarlo), solo_escena (no sale en la página web), solo_miembros (suscriptores, miembros del canal y moderadores). Quien transmite, la producción y los bots conocidos no entran"},
            {"sortear", "saca a alguien entre los anotados, con la lista cerrada (cerrar_juego) y después de esperar a los últimos (juego.llegan en 0). Otra vez, saca a otro. No se ve hasta mostrar_ganador"},
            {"mostrar_ganador", "pone en la pantalla y en la página a quien salió (mostrar false lo saca)"},
            {"sacar_anotado", "id: saca a alguien del sorteo y no lo deja volver a anotarse"},
            {"cerrar_juego", "cierra la votación o el sorteo: cuenta lo escrito hasta ahora que todavía no llegó (unos segundos); el resultado sigue a la vista"},
            {"quitar_juego", "lo saca de la pantalla y de la página; el resultado queda guardado. Un sorteo sin ganador se pierde: pide confirmar: true"},
            {"alertas", "pantalla, meta, web (cada una true o false): si las suscripciones, los regalos, los raids y los Super Chat se ven en la escena, si los suscriptores suman solos a la meta y si los nombres salen en la página web; palabras (separadas por coma): un nombre o un mensaje con alguna no sale en la escena ni en la página (con un enlace, tampoco)"},
            {"sacar_de", "fuente, nombre, texto (solo esa), minutos (también las que lleguen en ese rato): saca las alertas de alguien que se borró o silenció en el chat"},
            {"probar_alerta", "tipo (suscripcion, regalo, raid, superchat, miembro), cantidad, monto: una de mentira, para verla en la escena; la meta sube solo mientras se ve"},
            {"quitar_aviso", "id, de_la_meta (true: también lo descuenta): saca a alguien de la lista y de la página"},
            {"colores", "acento, fondo, tinta (#rrggbb), redondeo (0 a 40), tema: los colores de la meta, la votación, las alertas, la cuenta y «Auspicia» en pantalla; vacío, los de fábrica"}};
}

} // namespace ba::app::oficio::chat
