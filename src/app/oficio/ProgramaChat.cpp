// src/app/oficio/ProgramaChat.cpp — ver ProgramaChat.hpp
#include "oficio/ProgramaChat.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cmath>

namespace ba::app::oficio::chat {
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
constexpr std::size_t kOpcionesMax = 6;
constexpr int kSegundosMax = 3600;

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

std::int64_t hastaDe(const json& a, const Momento& m) {
    const int s = std::clamp(entero(a, "segundos"), 0, kSegundosMax);
    return s > 0 ? m.ahoraMs + s * 1000LL : 0;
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
        j = {{"tipo", "votacion"}, {"titulo", titulo}, {"opciones", opciones}, {"estado", "abierto"},
             {"hastaMs", hastaDe(a, m)}, {"gente", json::object()}};
        return "";
    }
    if (accion == "sorteo") {
        const std::string titulo = texto(a, "titulo"), palabra = texto(a, "palabra");
        if (palabras(palabra) == " ") return traducir("oficio", "Elegí la palabra que hay que escribir para anotarse.");
        j = {{"tipo", "sorteo"}, {"titulo", titulo.empty() ? traducir("oficio", "Sorteo") : titulo}, {"palabra", palabra},
             {"estado", "abierto"}, {"hastaMs", hastaDe(a, m)}, {"gente", json::object()}, {"salieron", json::array()}, {"ganador", ""}};
        return "";
    }
    if (accion == "contar") {
        if (!j.is_object() || !abierto(j, m)) return "";
        const bool votan = texto(j, "tipo") == "votacion";
        for (const auto& x : a.value("mensajes", json::array())) {
            const std::string autor = texto(x, "author"), t = texto(x, "text");
            if (autor.empty()) continue;
            const std::string quien = texto(x, "source") + ":" + autor;
            if (votan) {
                if (const int v = votoDe(j["opciones"], t); v >= 0) j["gente"][quien] = v;
            } else if (texto(x, "role") != "owner" && dice(t, texto(j, "palabra"))) {
                j["gente"][quien] = autor;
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
        for (const auto& [quien, nombre] : j["gente"].items())
            if (std::find(j["salieron"].begin(), j["salieron"].end(), quien) == j["salieron"].end()) quedan.push_back(quien);
        if (quedan.empty()) return traducir("oficio", "No queda nadie anotado.");
        const std::string& toco = quedan[m.azar % quedan.size()];
        j["estado"] = "cerrado";
        j["ganador"] = j["gente"][toco];
        j["salieron"].push_back(toco);
        return "";
    }
    if (accion == "quitar_juego") {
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
    const json gente = j.value("gente", json::object());
    const int total = static_cast<int>(gente.size());
    json v = {{"tipo", texto(j, "tipo")}, {"titulo", texto(j, "titulo")}, {"estado", abierto(j, m) ? "abierto" : "cerrado"},
              {"hastaMs", abierto(j, m) ? j.value("hastaMs", 0LL) : 0LL}, {"total", total}};
    if (texto(j, "tipo") == "sorteo") {
        v["palabra"] = texto(j, "palabra");
        v["ganador"] = texto(j, "ganador");
        v["quedan"] = total - static_cast<int>(j.value("salieron", json::array()).size());
        return v;
    }
    std::vector<int> votos(j["opciones"].size(), 0);
    for (const auto& x : gente)
        if (const int n = x.is_number_integer() ? x.get<int>() : -1; n >= 0 && n < static_cast<int>(votos.size())) ++votos[static_cast<std::size_t>(n)];
    const int mas = votos.empty() ? 0 : *std::max_element(votos.begin(), votos.end());
    json ops = json::array();
    for (std::size_t i = 0; i < votos.size(); ++i)
        ops.push_back({{"titulo", j["opciones"][i]}, {"votos", votos[i]},
                       {"parte", total > 0 ? static_cast<int>(std::lround(100.0 * votos[i] / total)) : 0},
                       {"gana", mas > 0 && votos[i] == mas}});
    v["opciones"] = ops;
    return v;
}

json rotulo(const json& v, const json& colores) {
    if (!v.is_object()) return {{"ocultar", "votacion"}};
    // Un solo valor con todo: el gráfico lo dibuja entero en cada cambio.
    json valores = {{"datos", v.dump()}};
    if (colores.is_object())
        for (const char* k : {"acento", "fondo", "tinta", "redondeo"})
            if (colores.contains(k)) valores[k] = colores[k];
    return {{"grafico", "votacion"}, {"valores", valores}, {"avisar", texto(v, "estado") == "abierto"}};
}

bool escucha(const json& d) {
    const auto j = d.find("juego");
    return j != d.end() && j->is_object() && texto(*j, "estado") == "abierto";
}

json acciones() {
    return {{"votacion", "titulo, opciones (de 2 a 6, una por línea), segundos (0 = hasta cerrarla): el chat vota escribiendo el número o la opción"},
            {"sorteo", "palabra (la que se escribe para anotarse), titulo, segundos (0 = hasta cerrarlo)"},
            {"sortear", "saca un ganador entre los anotados y cierra; otra vez, saca a otro"},
            {"cerrar_juego", "cierra la votación o el sorteo; el resultado sigue a la vista"},
            {"quitar_juego", "lo saca de la pantalla y de la página"},
            {"colores", "acento, fondo, tinta (#rrggbb), redondeo (0 a 40), tema: los colores de la meta y la votación en pantalla; vacío, los de fábrica"}};
}

} // namespace ba::app::oficio::chat
