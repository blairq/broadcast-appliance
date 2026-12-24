// src/app/oficio/Programa.cpp — los temas del programa, los momentos marcados para recortar y la meta
//
// Un momento tiene dos minutos distintos: `desdeSeg`, en la grabación de esta máquina (de ahí se
// corta), y `vivoSeg`, en el video de la plataforma (de ahí salen los capítulos y los enlaces de la
// página). Se graba y se transmite desde momentos distintos, así que casi nunca coinciden.
#include "oficio/Oficio.hpp"
#include "oficio/ProgramaChat.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;

constexpr int kDespues = 8; ///< el recorte sigue hasta un rato después de marcarlo
constexpr int kDosVecesMs = 3000; ///< dos marcas tan juntas son la misma, con los nervios
/// Lo que no hay que publicar empieza antes de taparlo: con retardo, desde lo último que se vio; sin
/// él, un rato, que es lo que se tarda en reaccionar. Jugando se tarda: alcanza para un recorte entero.
constexpr int kAntesDeTaparS = 35, kTapaS = 1;
/// «Estaba desde antes»: cuánto más atrás se corre lo tapado si no se dice.
constexpr int kAntesDeMasS = 60, kAntesDeMasMaxS = 1800;
/// El vivo que vuelve a empezar: corrido menos que esto es el mismo (cambió el retardo); si vuelve antes
/// de esto, es la misma noche que se cortó, y no otro vivo.
constexpr std::int64_t kMismoVivoMs = 60'000, kCorteMaxMs = 2 * 3'600'000LL;
constexpr int kCuentaMaxMin = 180;
constexpr std::int64_t kCuentaTerminoMs = 10 * 60'000; ///< después de esto no queda ni el «¡Ahora!»

json vacio() {
    return {{"temas", json::array()}, {"momentos", json::array()}, {"meta", nullptr}, {"vivoDesdeMs", 0}, {"juego", nullptr}, {"colores", nullptr},
            {"tapados", json::array()}, {"resultados", json::array()}, {"orden", nullptr}, {"cuentaMs", 0}, {"ratosCaras", json::array()}, {"grabaciones", json::array()},
            {"avisos", json::array()}, {"alertas", {{"pantalla", true}, {"meta", true}, {"web", false}}}};
}

/// En qué segundo del vivo cae una hora; -1 si no se estaba transmitiendo.
std::int64_t enElVivo(std::int64_t ms, std::int64_t vivoDesdeMs) {
    return ms > 0 && vivoDesdeMs > 0 && ms >= vivoDesdeMs ? (ms - vivoDesdeMs) / 1000 : -1;
}

/// Un tema nuevo. Con un asterisco adelante es una sorpresa: no sale en la página hasta que se hable
/// de él. Con un «$», una mención paga: al terminarla queda un momento con todo lo que duró.
json temaNuevo(const json& lista, std::string titulo) {
    bool sorpresa = false, mencion = false;
    while (!titulo.empty() && (titulo.front() == '*' || titulo.front() == '$')) {
        (titulo.front() == '*' ? sorpresa : mencion) = true;
        titulo.erase(0, 1);
        titulo.erase(0, std::min(titulo.find_first_not_of(' '), titulo.size()));
    }
    return {{"id", idNuevo(lista, "t")}, {"titulo", titulo}, {"sorpresa", sorpresa}, {"mencion", mencion}, {"estado", "pendiente"}, {"empezoMs", 0}, {"terminoMs", 0}};
}

/// Un momento que arranca en `desde` y dura `dura` segundos.
json momentoNuevo(const json& d, const std::string& titulo, std::int64_t desde, int dura, const std::string& escena, const Momento& m) {
    const std::int64_t seg = m.grabaDesdeMs > 0 ? std::max<std::int64_t>(0, (desde - m.grabaDesdeMs) / 1000) : -1;
    const std::int64_t vivo = m.transmiteDesdeMs > 0 ? enElVivo(std::max(desde, m.transmiteDesdeMs), m.transmiteDesdeMs) : -1;
    return {{"id", idNuevo(d["momentos"], "k")}, {"titulo", titulo}, {"ms", m.ahoraMs}, {"desdeSeg", seg}, {"dura", dura},
            {"vivoSeg", vivo}, {"archivo", m.grabaArchivo}, {"escena", escena}, {"publico", false}, {"iniMs", std::max(desde, m.grabaDesdeMs)}};
}

/// La marca necesita la mención entera, no los segundos de alrededor de una marca hecha a mano. Si en el
/// medio se cortó la grabación y empezó otra, quedan los dos pedazos, cada uno en la suya; si una parte no se
/// grabó, el momento lo dice (`incompleta`).
void anotarMencion(json& d, const std::string& id, const Momento& m) {
    const auto dura = [](std::int64_t desde, std::int64_t hasta) { return static_cast<int>(std::clamp<std::int64_t>((hasta - desde) / 1000, 3, 600)); };
    for (const auto& t : d["temas"])
        if (texto(t, "id") == id && logico(t, "mencion") && t.value("empezoMs", 0LL) > 0) {
            const std::int64_t desde = t.value("empezoMs", 0LL), grababa = t.value("grabaDesdeMs", -1LL);
            const std::string titulo = texto(t, "titulo");
            // De un programa anterior no se sabe con qué grabación empezó: se toma la de ahora, como antes.
            const bool otra = grababa >= 0 && (grababa != m.grabaDesdeMs || texto(t, "grabaArchivo") != m.grabaArchivo);
            if (!otra) {
                json k = momentoNuevo(d, titulo, desde, dura(desde, m.ahoraMs), m.escena, m);
                k["mencion"] = true;
                if (m.grabaDesdeMs > desde) k["incompleta"] = true; // empezó antes de grabar
                d["momentos"].push_back(k);
                return;
            }
            // El primer pedazo, en la grabación que había: hasta que empezó la otra (o hasta ahora).
            const std::int64_t corte = m.grabaDesdeMs > desde ? m.grabaDesdeMs : m.ahoraMs;
            const int partes = (grababa > 0 ? 1 : 0) + (m.grabaDesdeMs > 0 ? 1 : 0);
            int n = 0;
            if (grababa > 0) {
                Momento antes = m;
                antes.grabaDesdeMs = grababa, antes.grabaArchivo = texto(t, "grabaArchivo");
                json k = momentoNuevo(d, partes > 1 ? llenar(traducir("oficio", "%1 (%2 de %3)"), {titulo, "1", "2"}) : titulo, desde, dura(desde, corte), m.escena, antes);
                k["mencion"] = true, k["parte"] = ++n;
                if (partes < 2) k["incompleta"] = true;
                d["momentos"].push_back(k);
            }
            if (m.grabaDesdeMs > 0) {
                const std::int64_t ini = std::max(desde, m.grabaDesdeMs);
                json k = momentoNuevo(d, partes > 1 ? llenar(traducir("oficio", "%1 (%2 de %3)"), {titulo, "2", "2"}) : titulo, ini, dura(ini, m.ahoraMs), m.escena, m);
                k["mencion"] = true, k["parte"] = ++n;
                if (partes < 2) k["incompleta"] = true;
                d["momentos"].push_back(k);
            }
            return;
        }
}

/// El tema que empieza ahora anota con qué grabación empezó: la mención puede terminar en otra.
void anotarComienzo(json& d, const Momento& m) {
    for (auto& t : d["temas"])
        if (texto(t, "estado") == "actual" && t.value("empezoMs", 0LL) == m.ahoraMs) t["grabaDesdeMs"] = m.grabaDesdeMs, t["grabaArchivo"] = m.grabaArchivo;
}
/// Hasta cuándo va la cuenta regresiva: dentro de `minutos` o a una `hora` de hoy (o de esta madrugada). 0 = ninguna.
std::string ponerCuenta(json& d, const json& a, const Momento& m) {
    const std::string hora = texto(a, "hora");
    if (hora.empty()) {
        const int minutos = std::clamp(entero(a, "minutos"), 0, kCuentaMaxMin);
        d["cuentaMs"] = minutos > 0 ? m.ahoraMs + minutos * 60'000LL : 0;
        return {};
    }
    int h = -1, min = -1;
    if (std::sscanf(hora.c_str(), "%2d:%2d", &h, &min) != 2 || h < 0 || h > 23 || min < 0 || min > 59 || !m.medianoche)
        return traducir("oficio", "Escribí la hora así: 21:30.");
    std::int64_t hasta = m.medianoche(m.dia) + (h * 60 + min) * 60'000LL;
    if (hasta <= m.ahoraMs) hasta += 24 * 3'600'000LL;
    if (hasta - m.ahoraMs > kCuentaMaxMin * 60'000LL) return traducir("oficio", "Esa hora ya pasó, o falta demasiado.");
    d["cuentaMs"] = hasta;
    return {};
}

std::string elActual(const json& d) {
    for (const auto& t : d["temas"])
        if (texto(t, "estado") == "actual") return texto(t, "id");
    return {};
}

/// La grabación se parte en tramos («…-00000.mkv», «…-00001.mkv»), pero los segundos se cuentan desde que
/// empezó: dos tramos son la misma si el nombre es igual sin el número del final.
std::string grabacion(const json& x) {
    std::string a = texto(x, "archivo");
    if (const auto punto = a.rfind('.'); punto != std::string::npos && a.find_first_of("/\\", punto) == std::string::npos) a.erase(punto);
    const auto fin = a.find_last_not_of("0123456789");
    return fin != std::string::npos && fin + 1 < a.size() && a[fin] == '-' ? a.substr(0, fin) : a;
}

/// Lo que se tapó y cae adentro de un momento: hay que mirarlo antes de publicarlo.
bool pisaLoTapado(const json& d, const json& k) {
    const std::int64_t desde = k.value("desdeSeg", -1LL), hasta = desde + k.value("dura", 33LL);
    for (const auto& t : d.value("tapados", json::array()))
        if (desde >= 0 && grabacion(t) == grabacion(k) && t.value("desdeSeg", 0LL) < hasta && t.value("hastaSeg", 0LL) > desde) return true;
    return false;
}

/// ¿Alguien miró todo lo que hoy tiene el momento? Vale para el pedazo que se miró y para uno más corto: si
/// después se alarga, también al deshacer, hay que mirarlo de nuevo.
bool loMiraron(const json& k) {
    const json v = k.value("mirado", json());
    if (!v.is_array() || v.size() != 2) return logico(k, "revisado"); // de un programa anterior
    const std::int64_t desde = k.value("desdeSeg", -1LL);
    return desde >= v[0].get<std::int64_t>() && desde + k.value("dura", 33LL) <= v[1].get<std::int64_t>();
}

/// Un momento que se busca después, por su segundo en una grabación de este programa: entra a la lista como los
/// otros, así se le pide «Revisar» igual si pisa algo que se tapó.
std::string marcarGrabado(json& d, const json& a) {
    const json& g = d["grabaciones"];
    auto cual = g.rbegin();
    if (!texto(a, "archivo").empty()) cual = std::find_if(g.rbegin(), g.rend(), [&a](const json& x) { return grabacion(x) == grabacion(a); });
    if (cual == g.rend()) return traducir("oficio", "Esa grabación no es de este programa: no se sabe qué se tapó ahí.");
    const int seg = std::max(0, entero(a, "desdeSeg"));
    const std::int64_t ini = cual->value("desdeMs", 0LL) + seg * 1000LL;
    std::string t = texto(a, "titulo");
    if (t.empty()) t = llenar(traducir("oficio", "Momento %1"), {std::to_string(d["momentos"].size() + 1)});
    d["momentos"].push_back({{"id", idNuevo(d["momentos"], "k")}, {"titulo", t}, {"ms", ini}, {"desdeSeg", seg}, {"dura", std::clamp(entero(a, "dura", 33), 3, 600)},
                             {"vivoSeg", enElVivo(ini, d.value("vivoDesdeMs", 0LL))}, {"archivo", texto(*cual, "archivo")}, {"escena", texto(a, "escena")},
                             {"publico", logico(a, "publico", false)}, {"iniMs", ini}});
    return {};
}

/// En el vivo las caras salieron tapadas en algún instante del momento, y en la grabación se ven.
bool pisaLasCaras(const json& d, const json& k) {
    if (logico(k, "caras")) return true; // de un programa anterior, que lo anotaba al marcar
    const std::int64_t ini = k.value("iniMs", 0LL), fin = ini + k.value("dura", 33LL) * 1000;
    if (ini <= 0) return false;
    for (const auto& r : d.value("ratosCaras", json::array()))
        if (const std::int64_t hasta = r.value("hastaMs", 0LL); r.value("desdeMs", 0LL) < fin && (hasta == 0 || hasta > ini)) return true;
    return false;
}

/// Cuándo empezó el vivo. Queda anotado: los capítulos se arman después de cortar, cuando ya no se transmite.
/// Si se cortó y el programa lo retomó solo, el comienzo no se pisa: se anota el corte, porque no se sabe si
/// la plataforma siguió en el mismo video ni cómo cuenta el hueco, y los minutos hay que revisarlos.
void anotarVivo(json& d, const Momento& m) {
    if (m.transmiteDesdeMs <= 0) return;
    const std::int64_t ahora = d.value("vivoAhoraMs", d.value("vivoDesdeMs", 0LL)), visto = d.value("vivoVistoMs", 0LL);
    if (!d["vivoCortes"].is_array()) d["vivoCortes"] = json::array();
    if (ahora <= 0 || (visto > 0 && m.transmiteDesdeMs - visto > kCorteMaxMs) || m.transmiteDesdeMs < ahora - kMismoVivoMs) {
        d["vivoDesdeMs"] = m.transmiteDesdeMs, d["vivoCortes"] = json::array(); // otro vivo
    } else if (m.transmiteDesdeMs - ahora > kMismoVivoMs) {
        d["vivoCortes"].push_back({{"desdeMs", m.transmiteDesdeMs}, {"antesMs", visto}});
    } else if (d["vivoCortes"].empty()) {
        d["vivoDesdeMs"] = m.transmiteDesdeMs; // el mismo, corrido por el retardo
    }
    d["vivoAhoraMs"] = m.transmiteDesdeMs, d["vivoVistoMs"] = m.ahoraMs;
}

/// Lo que hay que mirar antes de mostrarlo: pisa algo tapado o caras que en la grabación se ven.
bool pideRevisar(const json& d, const json& k) {
    return !loMiraron(k) && (pisaLoTapado(d, k) || pisaLasCaras(d, k));
}

/// Lo que se pierde de verdad. Pedido desde afuera, primero se pregunta: vuelve con el pedido de confirmarlo.
std::string preguntar(const json& a, const Momento& m, bool hayAlgo, const std::string& que) {
    if (!m.deAfuera || !hayAlgo || logico(a, "confirmar")) return {};
    return llenar(traducir("oficio", "Esto borra %1. Preguntale a la persona y, si dice que sí, pedilo de nuevo con confirmar: true."), {que});
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    anotarVivo(d, m);
    // Cuándo empezó cada grabación: lo tapado se sabe por la hora, y un momento se puede buscar cuando ya terminó.
    if (json& g = d["grabaciones"]; m.grabaDesdeMs > 0 && !m.grabaArchivo.empty()) {
        const json esta = {{"archivo", m.grabaArchivo}, {"desdeMs", m.grabaDesdeMs}};
        if (std::none_of(g.begin(), g.end(), [&esta](const json& x) { return grabacion(x) == grabacion(esta); })) g.push_back(esta);
    }
    if (const auto deChat = chat::aplicar(d, accion, a, m)) return *deChat;
    if (accion == "temas") {
        json n = json::array();
        json antes = d["temas"];
        for (const std::string& l : lineas(texto(a, "texto"))) {
            json t = temaNuevo(n, l);
            if (texto(t, "titulo").empty()) continue;
            // El que ya estaba conserva su hora: corregir la lista en vivo no borra los capítulos.
            for (auto it = antes.begin(); it != antes.end(); ++it)
                if (texto(*it, "titulo") == texto(t, "titulo")) {
                    for (const char* k : {"estado", "empezoMs", "terminoMs", "grabaDesdeMs", "grabaArchivo"})
                        if (it->contains(k)) t[k] = (*it)[k];
                    antes.erase(it);
                    break;
                }
            n.push_back(t);
        }
        if (n.empty()) return traducir("oficio", "Escribí al menos un tema, uno por línea.");
        d["temas"] = n;
        return {};
    }
    if (accion == "tema") {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
        if (texto(a, "id").empty()) {
            const json t = temaNuevo(d["temas"], texto(a, "titulo"));
            if (texto(t, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["temas"].push_back(t);
            return {};
        }
        json* x = pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e;
        const json t = temaNuevo(d["temas"], texto(a, "titulo"));
        if (texto(t, "titulo").empty()) return traducir("oficio", "Falta el título.");
        (*x)["titulo"] = t["titulo"], (*x)["sorpresa"] = t["sorpresa"], (*x)["mencion"] = t["mencion"];
        return e;
    }
    if (accion == "hablar") { // salta a ese tema, en el orden que salga la charla
        json* x = pedirPorId(d["temas"], a, e);
        if (x == nullptr) return e;
        if (const std::string era = elActual(d); era != texto(*x, "id")) anotarMencion(d, era, m);
        for (auto& o : d["temas"])
            if (texto(o, "estado") == "actual" && &o != x) o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
        (*x)["estado"] = "actual", (*x)["empezoMs"] = m.ahoraMs;
        anotarComienzo(d, m);
        return {};
    }
    if (accion == "siguiente") {
        const std::string era = elActual(d);
        if (!avanzar(d["temas"], m.ahoraMs)) return traducir("oficio", "No quedan temas.");
        anotarMencion(d, era, m);
        anotarComienzo(d, m);
        return {};
    }
    if (accion == "terminar_tema") { // el último no tiene otro que lo termine
        const std::string era = elActual(d);
        if (era.empty()) return traducir("oficio", "No hay ningún tema en curso.");
        anotarMencion(d, era, m);
        for (auto& o : d["temas"])
            if (texto(o, "id") == era) o["estado"] = "hecho", o["terminoMs"] = m.ahoraMs;
        return {};
    }
    if (accion == "tapo") { // se puso el negro: lo de antes sigue en la grabación
        if (m.grabaDesdeMs <= 0) return {};
        const std::int64_t ahora = (m.ahoraMs - m.grabaDesdeMs) / 1000;
        const std::int64_t antes = m.retardoMs > 0 ? m.retardoMs / 1000 + 3 : kAntesDeTaparS;
        d["tapados"].push_back({{"desdeSeg", std::max<std::int64_t>(0, ahora - antes)}, {"hastaSeg", ahora + kTapaS}, {"archivo", m.grabaArchivo}});
        return {};
    }
    if (accion == "tapado_antes") { // «estaba desde antes»: lo último que se tapó empieza más atrás
        json& l = d["tapados"];
        if (!l.is_array() || l.empty()) return traducir("oficio", "No se tapó nada mientras se grababa.");
        const int mas = std::clamp(entero(a, "segundos", kAntesDeMasS), 1, kAntesDeMasMaxS);
        l.back()["desdeSeg"] = std::max<std::int64_t>(0, l.back().value("desdeSeg", 0LL) - mas);
        return {};
    }
    if (accion == "pausa" || accion == "repetir" || accion == "microfono") {
        // Las hace la ventana, que sabe qué escena es la de pausa: así se piden con una tecla o el teléfono.
        d["orden"] = {{"que", accion}, {"ms", m.ahoraMs}};
        return {};
    }
    if (accion == "caras") { // el vivo sale con las caras tapadas y la grabación no: los recortes las mostrarían
        if (m.deAfuera) return traducir("oficio", "Eso lo anota la ventana sola.");
        json& l = d["ratosCaras"];
        const bool abierto = !l.empty() && l.back().value("hastaMs", 0LL) == 0;
        if (logico(a, "tapadas") == abierto) return {};
        if (abierto) l.back()["hastaMs"] = std::max(m.ahoraMs, l.back().value("desdeMs", std::int64_t{0}) + 1);
        else l.push_back({{"desdeMs", m.ahoraMs}, {"hastaMs", 0}});
        return {};
    }
    if (accion == "cuenta") return ponerCuenta(d, a, m);
    if (accion == "reiniciar") {
        // Otra noche con lo preparado: los temas, la meta, los colores y las alertas. Lo que pasó no va: ni los
        // momentos, ni lo tapado, ni quién aportó, ni el juego que quedó abierto, ni cuándo empezó el vivo.
        for (auto& o : d["temas"])
            o["estado"] = "pendiente", o["empezoMs"] = 0, o["terminoMs"] = 0, o.erase("grabaDesdeMs"), o.erase("grabaArchivo");
        const json v = vacio();
        for (const char* k : {"momentos", "tapados", "avisos", "juego", "resultados", "orden", "cuentaMs", "ratosCaras", "vivoDesdeMs"}) d[k] = v[k];
        for (const char* k : {"vivoAhoraMs", "vivoVistoMs", "vivoCortes", "relojes", "avisosFuera"}) d.erase(k);
        return {};
    }
    if (accion == "marcar") {
        if (a.contains("desdeSeg")) return marcarGrabado(d, a);
        // Lo gracioso ya pasó cuando uno lo marca: el recorte arranca `atras` segundos antes.
        const int atras = std::clamp(entero(a, "atras", 25), 0, 600);
        const std::int64_t desde = m.ahoraMs - atras * 1000LL;
        if (!d["momentos"].empty() && texto(a, "titulo").empty() && !logico(d["momentos"].back(), "mencion") &&
            m.ahoraMs - d["momentos"].back().value("ms", 0LL) < kDosVecesMs)
            return {};
        std::string t = texto(a, "titulo");
        if (t.empty()) {
            for (const auto& o : d["temas"])
                if (texto(o, "estado") == "actual") t = texto(o, "titulo");
            if (t.empty())
                t = llenar(traducir("oficio", "Momento %1"), {std::to_string(d["momentos"].size() + 1)});
        }
        // Desde un atajo o el celular no viene la escena: es la que está al aire.
        const std::string escena = texto(a, "escena");
        // No sale en la página hasta que alguien lo diga: un apunte rápido puede ser para uno solo.
        json k = momentoNuevo(d, t, desde, atras + kDespues, escena.empty() ? m.escena : escena, m);
        // Si ya pisa algo tapado, primero hay que mirarlo.
        k["publico"] = logico(a, "publico", false) && !pideRevisar(d, k);
        d["momentos"].push_back(k);
        return {};
    }
    if (accion == "momento") {
        // Es la palabra de alguien que lo miró: ni el asistente ni un teléfono lo ven.
        if (m.deAfuera && logico(a, "revisado")) return traducir("oficio", "Eso lo aprueba una persona, mirándolo con «Revisar».");
        json* x = pedirPorId(d["momentos"], a, e);
        if (x == nullptr) return e;
        // Uno aprobado con un programa anterior: vale para el pedazo que se miró.
        if (logico(*x, "revisado") && !x->contains("mirado"))
            (*x)["mirado"] = {x->value("desdeSeg", -1LL), x->value("desdeSeg", -1LL) + x->value("dura", 33LL)}, x->erase("revisado");
        copiarTextos(*x, a, {"titulo", "subido"});
        if (a.contains("publico")) (*x)["publico"] = logico(a, "publico");
        if (const auto c = a.find("camara"); c != a.end() && c->is_array() && (c->empty() || c->size() == 4)) (*x)["camara"] = *c;
        if (a.contains("dura")) (*x)["dura"] = std::clamp(entero(a, "dura", 33), 3, 600);
        if (a.contains("desdeSeg")) {
            // Correr el principio corre también el minuto del vivo.
            const int nuevo = std::max(0, entero(a, "desdeSeg"));
            const std::int64_t corre = nuevo - x->value("desdeSeg", std::int64_t{nuevo});
            (*x)["desdeSeg"] = nuevo;
            if (x->value("vivoSeg", -1LL) >= 0) (*x)["vivoSeg"] = std::max<std::int64_t>(0, x->value("vivoSeg", 0LL) + corre);
            if (x->value("iniMs", 0LL) > 0) (*x)["iniMs"] = x->value("iniMs", 0LL) + corre * 1000;
        }
        if (a.contains("revisado")) {
            const std::int64_t desde = x->value("desdeSeg", -1LL);
            x->erase("revisado"), x->erase("mirado");
            if (logico(a, "revisado")) (*x)["mirado"] = {desde, desde + x->value("dura", 33LL)};
        }
        // En la página sale con el enlace a ese segundo del video: lo tapado no se publica sin mirarlo.
        if (logico(*x, "publico") && pideRevisar(d, *x)) {
            if (logico(a, "publico")) return traducir("oficio", "Ahí se tapó algo: primero miralo con «Revisar», y después se puede mostrar en la página.");
            (*x)["publico"] = false;
        }
        return {};
    }
    if (accion == "borrar_momentos") {
        if (auto p = preguntar(a, m, !d["momentos"].empty(), llenar(traducir("oficio", "los %1 momentos marcados"), {std::to_string(d["momentos"].size())})); !p.empty()) return p;
        d["momentos"] = json::array();
        return {};
    }
    if (accion == "nuevo") {
        if (auto p = preguntar(a, m, !d["momentos"].empty() || chat::hayGente(d), traducir("oficio", "los momentos, lo tapado y el juego de esta noche")); !p.empty()) return p;
        d["avisos"] = json::array();
        // Si se sigue grabando, lo que se tapó en esa grabación sigue ahí adentro.
        const std::int64_t graba = m.grabaDesdeMs > 0 ? m.grabaDesdeMs : m.ahoraMs;
        json caras = json::array(), tapados = json::array(), grabaciones = json::array();
        for (const auto& r : d["ratosCaras"])
            if (const std::int64_t hasta = r.value("hastaMs", 0LL); hasta == 0 || hasta > graba) caras.push_back(r);
        const json esta = {{"archivo", m.grabaDesdeMs > 0 ? m.grabaArchivo : std::string()}};
        if (!m.grabaArchivo.empty() && m.grabaDesdeMs > 0) {
            for (const auto& t : d["tapados"])
                if (grabacion(t) == grabacion(esta)) tapados.push_back(t);
            for (const auto& g : d["grabaciones"])
                if (grabacion(g) == grabacion(esta)) grabaciones.push_back(g);
        }
        d["ratosCaras"] = std::move(caras), d["grabaciones"] = std::move(grabaciones);
        for (auto& o : d["temas"])
            o["estado"] = "pendiente", o["empezoMs"] = 0, o["terminoMs"] = 0, o.erase("grabaDesdeMs"), o.erase("grabaArchivo");
        d["momentos"] = json::array(), d["tapados"] = std::move(tapados), d["cuentaMs"] = 0;
        if (d["juego"].is_object()) chat::aplicar(d, "quitar_juego", {{"confirmar", true}}, m); // guarda cómo salió
        d["vivoDesdeMs"] = m.transmiteDesdeMs, d["vivoAhoraMs"] = m.transmiteDesdeMs, d["vivoCortes"] = json::array();
        return {};
    }
    if (accion == "meta") {
        if (texto(a, "titulo").empty())
            d["meta"] = nullptr;
        else
            d["meta"] = {{"titulo", texto(a, "titulo")},
                         {"van", std::max(0, entero(a, "van", d["meta"].is_object() ? entero(d["meta"], "van") : 0))},
                         {"objetivo", std::max(1, entero(a, "objetivo", 100))}};
        return {};
    }
    if (accion == "sumar_meta") {
        if (!d["meta"].is_object()) return traducir("oficio", "Poné primero la meta.");
        d["meta"]["van"] = std::max(0, entero(d["meta"], "van") + entero(a, "cuanto", 1));
        return {};
    }
    if (accion == "mover") {
        mover(d["temas"], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "quitar") {
        if (!quitarPorId(d["temas"], texto(a, "id")) && !quitarPorId(d["momentos"], texto(a, "id")))
            pedirPorId(d["temas"], a, e);
        return e;
    }
    return noConozco(accion);
}

/// Las marcas de tiempo para la descripción del video. YouTube arma los capítulos si la primera es
/// 0:00, hay tres o más y ninguna dura menos de diez segundos: las que no llegan no se ponen.
std::string capitulos(const json& d) {
    const std::int64_t vivo = d.value("vivoDesdeMs", 0LL);
    std::vector<std::pair<std::int64_t, std::string>> marcas;
    for (const auto& t : d["temas"])
        if (const std::int64_t s = enElVivo(t.value("empezoMs", 0LL), vivo); s >= 0) marcas.emplace_back(s, texto(t, "titulo"));
    std::sort(marcas.begin(), marcas.end());
    if (marcas.empty()) return {};
    std::string out;
    std::int64_t antes = -10;
    if (marcas.front().first >= 10) out = "0:00 " + traducir("oficio", "Empezamos"), antes = 0;
    else marcas.front().first = 0;
    for (const auto& [s, titulo] : marcas) {
        if (s - antes < 10) continue;
        out += (out.empty() ? "" : "\n") + mmss(s) + " " + titulo;
        antes = s;
    }
    return out;
}

json vista(const json& d, const Momento& m) {
    json temas = json::array(), todos = json::array(), momentos = json::array(), empezo = json::object();
    const std::int64_t vivo = d.value("vivoDesdeMs", 0LL);
    // Después de un corte no se sabe en qué segundo del video cae cada cosa: la página no lleva enlaces que
    // pueden mandar a otro lado.
    const json cortes = d.value("vivoCortes", json::array());
    const bool seguro = !cortes.is_array() || cortes.empty();
    for (const auto& t : d["temas"]) {
        const bool sorpresa = logico(t, "sorpresa", false);
        json x = {{"id", t["id"]}, {"titulo", t["titulo"]}, {"estado", t["estado"]}, {"vivoSeg", enElVivo(t.value("empezoMs", 0LL), vivo)}};
        if (!sorpresa || texto(t, "estado") != "pendiente") {
            temas.push_back(x);
            if (!seguro) temas.back()["vivoSeg"] = -1;
        }
        x["sorpresa"] = sorpresa, x["mencion"] = logico(t, "mencion");
        todos.push_back(x);
        empezo[texto(t, "id")] = t["empezoMs"];
    }
    // El nombre del archivo y la escena son de esta máquina: no salen.
    // Uno que pide «Revisar» no sale, aunque se haya publicado antes de taparlo.
    for (const auto& k : d["momentos"])
        if (logico(k, "publico", false) && !pideRevisar(d, k))
            momentos.push_back({{"id", k["id"]},
                                {"titulo", k["titulo"]},
                                {"ms", k["ms"]},
                                {"desdeSeg", k["desdeSeg"]},
                                {"vivoSeg", seguro ? k.value("vivoSeg", -1LL) : -1LL}});
    json marcados = d["momentos"];
    for (auto& k : marcados) k["caras"] = pisaLasCaras(d, k), k["cuidado"] = pisaLoTapado(d, k) || logico(k, "caras"), k["revisado"] = loMiraron(k), k.erase("iniMs"), k.erase("mirado");
    json tapados = d.value("tapados", json::array());
    for (auto& t : tapados) // en un momento ya lo dice «Revisar»; los demás solo están en la grabación
        t["suelto"] = std::none_of(d["momentos"].begin(), d["momentos"].end(), [&t](const json& k) { return pisaLoTapado(json{{"tapados", json::array({t})}}, k); });
    // La alerta de prueba suma solo mientras se ve: después la meta vuelve a lo que es.
    const json alerta = chat::alerta(d, m);
    json meta = d["meta"];
    if (meta.is_object() && logico(alerta, "prueba") && logico(d["alertas"], "meta", true)) meta["van"] = entero(meta, "van") + chat::suscripciones(alerta);
    json privado = chat::privado(d, m);
    // Lo que falta, en segundos: 0 es «ahora» y -1, que no hay cuenta. Al público le va la hora: la página cuenta sola.
    const std::int64_t cuenta = d.value("cuentaMs", 0LL), falta = cuenta - m.ahoraMs;
    const bool corre = cuenta > 0 && falta > -kCuentaTerminoMs;
    std::string auspicia;
    for (const auto& t : d["temas"])
        if (texto(t, "estado") == "actual" && logico(t, "mencion")) auspicia = texto(t, "titulo");
    privado.update({{"temas", todos},
                    {"colores", d["colores"]},
                    {"momentos", marcados},
                    {"tapados", tapados},
                    {"alerta", alerta},
                    {"alertas", d["alertas"]},
                    {"avisos", d["avisos"]},
                    {"orden", d.value("orden", json())},
                    {"empezo", empezo},
                    {"capitulos", capitulos(d)},
                    // Las horas en que el vivo se cortó y volvió: los capítulos hay que compararlos con el video.
                    {"vivoCortes", seguro ? json::array() : cortes},
                    {"cuenta", corre ? std::max<std::int64_t>(0, (falta + 999) / 1000) : -1},
                    {"auspicia", auspicia},
                    {"graba", m.grabaDesdeMs > 0}});
    return {{"temas", temas},
            {"momentos", momentos},
            {"meta", meta},
            {"gracias", chat::gracias(d)},
            {"juego", chat::esPublico(d) ? privado["juego"] : json(nullptr)},
            {"cuentaMs", falta > 0 ? cuenta : 0},
            {"privado", privado}};
}

json rotulos(const json& v) {
    json out = json::array();
    const json& p = v["privado"];
    const json& colores = p["colores"];
    if (v["meta"].is_object())
        out.push_back({{"grafico", "meta"},
                       {"valores", chat::conColores({{"titulo", v["meta"]["titulo"]}, {"van", v["meta"]["van"]}, {"objetivo", v["meta"]["objetivo"]}}, colores)}});
    out.push_back(chat::rotulo(p["juego"], colores, p.value("faltan", -1)));
    if (const std::string marca = texto(p, "auspicia"); marca.empty()) out.push_back({{"ocultar", "auspicia"}});
    else out.push_back({{"grafico", "auspicia"}, {"valores", chat::conColores({{"marca", marca}}, colores)}});
    if (!p["alerta"].is_object()) out.push_back({{"ocultar", "alerta"}});
    else out.push_back({{"grafico", "alerta"}, {"valores", chat::conColores({{"datos", p["alerta"].dump()}}, colores)}});
    // Cambia cada segundo: se dibuja solo en la escena que se ve.
    if (const std::int64_t cuenta = p.value("cuenta", -1LL); cuenta < 0) out.push_back({{"ocultar", "cuenta"}});
    else out.push_back({{"grafico", "cuenta"}, {"soloAlAire", true},
                        {"valores", chat::conColores({{"falta", cuenta > 0 ? mmss(cuenta) : ""}}, colores)}});
    return out;
}

json acciones() {
    json todas = {{"temas", "texto: uno por línea (reemplaza; los que ya estaban conservan su hora). Con * adelante es una sorpresa: la página no lo muestra hasta que se hable de él. Con $ adelante es una mención paga: mientras se habla de eso sale el gráfico «Auspicia», y al terminarla queda un momento con todo lo que duró"},
            {"tema", "id (para cambiarlo), titulo (con * adelante, sorpresa)"},
            {"hablar", "id: el tema del que se habla ahora"},
            {"siguiente", ""},
            {"terminar_tema", "termina el de ahora sin pasar a otro"},
            {"pausa", "pone la pausa o vuelve"},
            {"repetir", "muestra los últimos segundos otra vez"},
            {"microfono", "cierra los micrófonos o los abre"},
            {"cuenta", "la cuenta regresiva de la escena de espera: minutos (1 a 180) o hora («21:30»); sin nada, la saca"},
            {"marcar", "titulo, atras (segundos antes de ahora, 25), escena, publico (false): marca el momento "
                       "en la grabación para recortarlo. De algo ya grabado, también al terminar: titulo, desdeSeg (segundo de la grabación), dura, archivo (si falta, la última)"},
            {"momento", "id, titulo, desdeSeg, dura (segundos), publico (sale en la página), camara ([x, y, ancho, alto] de 0 a 1: dónde está la cara, para el recorte), revisado (lo tapado que tiene adentro se puede publicar: solo desde la ventana, por alguien que lo miró), subido (el enlace del recorte ya subido)"},
            {"borrar_momentos", ""},
            {"nuevo", "otro programa: los temas vuelven a empezar y se van los momentos; la meta queda"},
            {"meta", "titulo, van (si falta, sigue el que está), objetivo (titulo vacío la saca)"},
            {"sumar_meta", "cuanto"},
            {"reiniciar", ""},
            {"mover", "id, lugares"},
            {"quitar", "id"}};
    todas.update(chat::acciones());
    return todas;
}
} // namespace
Oficio programa() { return {"programa", vacio, aplicar, vista, rotulos, acciones, ""}; }
} // namespace ba::app::oficio
