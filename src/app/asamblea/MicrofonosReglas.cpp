// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/MicrofonosReglas.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdlib>

namespace ba::app::asamblea::microfonos {

using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
std::string texto(const json& j, const char* k) {
    if (!j.is_object()) return {};
    const auto it = j.find(k);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
bool logico(const json& j, const char* k, bool otro = false) {
    if (!j.is_object()) return otro;
    const auto it = j.find(k);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : otro;
}
int entero(const json& j, const char* k) {
    if (!j.is_object()) return 0;
    const auto it = j.find(k);
    if (it == j.end()) return 0;
    return it->is_number() ? it->get<int>() : it->is_string() ? std::atoi(it->get<std::string>().c_str()) : 0;
}
json lista(const json& j, const char* k) {
    if (!j.is_object()) return json::array();
    const auto it = j.find(k);
    return it != j.end() && it->is_array() ? *it : json::array();
}
json objeto(const json& j, const char* k) {
    if (!j.is_object()) return json::object();
    const auto it = j.find(k);
    return it != j.end() && it->is_object() ? *it : json::object();
}
} // namespace

std::string aQuien(const Momento& m) {
    std::int64_t piso = m.aManoDesde;
    if (m.porMicrofono)
        if (const auto it = m.mics.find(m.alAire); it != m.mics.end() && it->second.abierto) piso = std::max(piso, it->second.desde);
    std::string mejor;
    std::int64_t desde = 0;
    for (const auto& [banca, mic] : m.mics) {
        if (!mic.abierto || banca.empty() || banca == m.alAire || m.descartadas.count(banca)) continue;
        if (mic.desde < piso || m.ahora - mic.desde < m.sostenerMs) continue;
        if (mejor.empty() || mic.desde > desde) {
            mejor = banca;
            desde = mic.desde;
        }
    }
    return mejor;
}

bool termino(const Momento& m, int soltarMs) {
    if (!m.porMicrofono || m.alAire.empty()) return false;
    const auto it = m.mics.find(m.alAire);
    return it != m.mics.end() && !it->second.abierto && m.ahora - it->second.desde >= soltarMs;
}

std::string freno(const Salida& s) {
    if (s.probando) return traducir("asamblea", "Estás probando los micrófonos: nada cambia en lo que se ve.");
    if (s.sesion == "reservada") return traducir("asamblea", "La sesión está reservada: los micrófonos no cambian nada de lo que sale.");
    if (s.sesion == "intermedio") return traducir("asamblea", "La sesión está en cuarto intermedio: los micrófonos no cambian nada de lo que sale.");
    if (s.sesion == "levantada") return traducir("asamblea", "La sesión ya se levantó: los micrófonos no cambian nada de lo que sale.");
    if (s.tapada) return traducir("asamblea", "Hay una placa puesta: los micrófonos no cambian nada de lo que sale.");
    if (s.enPausa) return traducir("asamblea", "Es la pausa: los micrófonos no cambian nada de lo que sale.");
    if (s.ejemplo && s.saliendo) return traducir("asamblea", "El equipo es el de ejemplo: mientras se transmite o se graba no cambia nada.");
    return {};
}

json personas(const std::string& tipo, const json& vista, const json& padron) {
    json out = json::array();
    const auto sumar = [&out](const std::string& nombre, const std::string& cargo) {
        if (nombre.empty()) return;
        for (auto& x : out)
            if (x["nombre"] == nombre) {
                if (texto(x, "cargo").empty()) x["cargo"] = cargo;
                return;
            }
        out.push_back({{"nombre", nombre}, {"cargo", cargo}});
    };
    const json priv = objeto(vista, "privado");
    if (tipo == "agenda") {
        // Primero los de la charla en curso: son los que están en la mesa.
        for (const bool enCurso : {true, false})
            for (const json& c : lista(priv, "charlas")) {
                if (texto(c, "tipo") == "pausa" || texto(c, "estado") == "cancelada" || (texto(c, "estado") == "actual") != enCurso) continue;
                const json nombres = lista(c, "nombres");
                for (const json& n : nombres)
                    if (n.is_string()) sumar(n.get<std::string>(), nombres.size() == 1 ? texto(c, "cargo") : std::string());
            }
    } else if (tipo == "acreditacion") {
        for (const json& x : lista(priv, "miembros")) sumar(texto(x, "nombre"), {});
    } else if (tipo == "acuerdos") {
        for (const json& x : lista(priv, "presentes"))
            if (x.is_string()) sumar(x.get<std::string>(), {});
    }
    if (tipo != "acreditacion" && padron.is_array())
        for (const json& x : padron) sumar(texto(x, "nombre"), {});
    return out;
}

bool enPausa(const std::string& tipo, const json& vista) {
    if (tipo != "agenda") return false;
    const json priv = objeto(vista, "privado");
    const std::string actual = texto(objeto(priv, "enCurso"), "actual");
    if (actual.empty()) return false;
    for (const json& c : lista(priv, "charlas"))
        if (texto(c, "id") == actual) return texto(c, "tipo") == "pausa";
    return false;
}

std::string enPalabras(const std::string& m) {
    const auto tiene = [&m](const char* que) { return m.find(que) != std::string::npos; };
    if (m.empty() || m == "conectando" || m == "sin conectar") return {};
    if (tiene("licencia") || tiene("license")) return traducir("asamblea", "El equipo contesta, pero no tiene habilitada la licencia para manejarlo desde afuera (Open Interface). La activa quien lo instaló.");
    if (tiene("refused") || tiene("10061")) return traducir("asamblea", "En esa dirección hay algo, pero no es el equipo de micrófonos o no acepta conexiones.");
    if (tiene("timed out") || tiene("timeout") || tiene("no contesta") || tiene("no sincroniz") || tiene("unreachable") || tiene("getaddrinfo") || tiene("not known"))
        return traducir("asamblea", "El equipo no contesta. Fijate que esté encendido y conectado, y que los datos sean los suyos.");
    if (tiene("denied") || tiene("busy")) return traducir("asamblea", "Otro programa está usando ese cable. Cerralo y volvé a conectar.");
    if (tiene("could not open port") || tiene("No such file") || tiene("FileNotFound")) return traducir("asamblea", "El cable no está enchufado a esta computadora.");
    return llenar(traducir("asamblea", "El equipo no contesta (%1)."), {m});
}

json conexion(const std::string& plugin, const json& central, const json& config) {
    const std::string transporte = texto(config, "transporte"), enlace = texto(central, "enlace"), motivo = texto(central, "motivo");
    const bool ejemplo = transporte == "simulador", red = transporte == "tcp";
    std::string estado = "sin_equipo";
    if (plugin == "arrancando") estado = "conectando";
    else if (plugin == "corriendo" && motivo.find("falta elegir el puerto") == std::string::npos)
        estado = enlace == "ok" ? "conectado" : enlace == "sincronizando" || enlace.empty() ? "conectando" : motivo == "desconectada" ? "sin_equipo" : "sin_conexion";
    else if (plugin == "error" || plugin == "caido" || plugin == "bloqueado") estado = "sin_conexion";
    std::string porque;
    if (estado == "sin_conexion")
        porque = plugin == "corriendo" ? enPalabras(motivo) : traducir("asamblea", "El programa que maneja los micrófonos se cerró. Tocá «Conectar» para arrancarlo de nuevo.");
    return {{"estado", estado},
            {"ejemplo", ejemplo && estado != "sin_equipo"},
            {"escucha", logico(central, "solo_escuchar", logico(config, "solo_escuchar", true))},
            {"decide_la_sala", estado == "conectado" && !logico(central, "modo_operador", true)},
            {"como", red ? "red" : ejemplo ? "ejemplo" : "cable"},
            {"donde", red ? texto(config, "host") : ejemplo ? std::string() : texto(config, "puerto")},
            {"motivo", porque}};
}

std::string queHaria(const json& asiento, const json& hace) {
    const std::string modo = texto(hace, "modo"), nombre = texto(asiento, "nombre"), camara = texto(asiento, "camara");
    if (nombre.empty()) return traducir("asamblea", "Ese micrófono todavía no es de nadie.");
    if (modo.empty() || modo == "mano") return llenar(traducir("asamblea", "Es el de %1. Lo manejás a mano: no cambia nada solo."), {nombre});
    const bool conNombre = logico(hace, "rotulo", true), conCamara = logico(hace, "camara", true) && !camara.empty();
    const std::string que = conNombre && conCamara ? traducir("asamblea", "con su nombre en pantalla y la cámara «%1»")
                            : conNombre            ? traducir("asamblea", "con su nombre en pantalla")
                            : conCamara            ? traducir("asamblea", "con la cámara «%1»")
                                                   : std::string();
    std::string t = llenar(modo == "solo" ? traducir("asamblea", "Le daría la palabra a %1") : traducir("asamblea", "Avisaría para darle la palabra a %1"), {nombre});
    if (!que.empty()) t += ", " + (conCamara ? llenar(que, {camara}) : que);
    return t + ".";
}

json mesa(const json& integrantes, const json& central, const std::set<int>& probados, bool soloConMicrofono) {
    std::map<int, json> unidades;
    for (const json& u : lista(central, "unidades"))
        if (!logico(u, "sin_banca")) unidades[entero(u, "unidad")] = u;
    std::set<int> abiertas;
    for (const json& u : lista(central, "abiertos_unidades"))
        if (u.is_number()) abiertas.insert(u.get<int>());
    std::map<int, int> piden;
    for (const json& p : lista(central, "pedidos")) piden[entero(p, "unidad")] = entero(p, "turno");
    std::set<int> usadas;
    json asientos = json::array(), sueltos = json::array();
    for (const json& i : integrantes) {
        const std::string banca = texto(i, "banca");
        const int u = entero(i, "dcn_unidad");
        if (banca.empty() || (soloConMicrofono && u <= 0)) continue;
        if (u > 0) usadas.insert(u);
        const json toma = objeto(i, "preset_ptz");
        const auto it = unidades.find(u);
        asientos.push_back({{"banca", banca},
                            {"id", texto(i, "id")},
                            {"nombre", texto(i, "nombre")},
                            {"unidad", u},
                            {"conectada", u > 0 && it != unidades.end() && logico(it->second, "conectada", true)},
                            {"abierto", u > 0 && abiertas.count(u) > 0},
                            {"pide", u > 0 && piden.count(u) ? piden[u] : 0},
                            {"camara", texto(toma, "camara")},
                            {"posicion", texto(toma, "posicion")},
                            {"probado", u > 0 && probados.count(u) > 0}});
    }
    // Las bancas en su orden: las que son un número, por número.
    std::stable_sort(asientos.begin(), asientos.end(), [](const json& a, const json& b) {
        const int x = entero(a, "banca"), y = entero(b, "banca");
        if (x != y && x > 0 && y > 0) return x < y;
        return x > 0 && y <= 0;
    });
    for (const auto& [u, d] : unidades)
        if (u > 0 && !usadas.count(u) && logico(d, "conectada", true))
            sueltos.push_back({{"unidad", u}, {"abierto", abiertas.count(u) > 0}, {"pide", piden.count(u) ? piden[u] : 0}, {"probado", probados.count(u) > 0}});
    return {{"asientos", asientos}, {"sueltos", sueltos}};
}

} // namespace ba::app::asamblea::microfonos
