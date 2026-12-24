// ============================================================================
// src/app/twitch/TwitchIrc.hpp — qué dice un renglón del chat de Twitch (sin Qt ni red)
//
// Además de los mensajes (PRIVMSG) llegan los avisos del canal (USERNOTICE: una suscripción, un regalo,
// un raid) y lo que borró un moderador (CLEARMSG, CLEARCHAT).
//   https://dev.twitch.tv/docs/irc/tags/
// ============================================================================
#pragma once

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>

namespace ba::app::twitchirc {

/// El valor de una etiqueta, sin el escape de IRCv3 (\s es un espacio, \: un punto y coma).
inline std::string sinEscape(const std::string& v) {
    std::string r;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i] != '\\') { r += v[i]; continue; }
        if (++i >= v.size()) break;
        r += v[i] == 's' ? ' ' : v[i] == ':' ? ';' : v[i] == 'r' || v[i] == 'n' ? ' ' : v[i];
    }
    return r;
}

struct Renglon {
    std::map<std::string, std::string> tags;
    std::string nick, orden, texto; ///< `texto`: lo que va detrás de « :»
    std::string tag(const char* k) const {
        const auto it = tags.find(k);
        return it != tags.end() ? it->second : std::string();
    }
    int numero(const char* k) const { return std::atoi(tag(k).c_str()); }
};

/// «@etiquetas :nick!nick@nick.tmi.twitch.tv ORDEN #canal :texto»
inline Renglon leer(const std::string& linea) {
    Renglon r;
    std::size_t p = 0;
    if (!linea.empty() && linea[0] == '@') {
        const std::size_t sp = linea.find(' ');
        if (sp == std::string::npos) return r;
        const std::string t = linea.substr(1, sp - 1);
        for (std::size_t i = 0; i < t.size();) {
            const std::size_t fin = std::min(t.find(';', i), t.size());
            const std::size_t eq = t.find('=', i);
            if (eq != std::string::npos && eq < fin) r.tags[t.substr(i, eq - i)] = sinEscape(t.substr(eq + 1, fin - eq - 1));
            i = fin + 1;
        }
        p = sp + 1;
    }
    if (p < linea.size() && linea[p] == ':') {
        const std::size_t sp = linea.find(' ', p);
        if (sp == std::string::npos) return r;
        const std::size_t ex = linea.find('!', p);
        if (ex != std::string::npos && ex < sp) r.nick = linea.substr(p + 1, ex - p - 1);
        p = sp + 1;
    }
    const std::size_t finOrden = std::min(linea.find(' ', p), linea.size());
    r.orden = linea.substr(p, finOrden - p);
    const std::size_t dos = linea.find(" :", finOrden);
    if (dos != std::string::npos) r.texto = linea.substr(dos + 2);
    return r;
}

/// Un aviso del canal, en los tipos que usan todas las plataformas.
struct Aviso {
    std::string tipo; ///< suscripcion | regalo | raid | ""
    int cantidad = 0; ///< los meses, cuántas regaló o cuántos vienen
};
inline Aviso avisoDe(const Renglon& r) {
    const std::string id = r.tag("msg-id");
    if (id == "sub" || id == "resub") return {"suscripcion", std::max(1, r.numero("msg-param-cumulative-months"))};
    if (id == "submysterygift") return {"regalo", std::max(1, r.numero("msg-param-mass-gift-count"))};
    // Detrás de un regalo de varias llega uno por cada una: ya se contaron.
    if (id == "subgift" && r.tag("msg-param-community-gift-id").empty()) return {"regalo", 1};
    if (id == "raid") return {"raid", r.numero("msg-param-viewerCount")};
    return {};
}

} // namespace ba::app::twitchirc
