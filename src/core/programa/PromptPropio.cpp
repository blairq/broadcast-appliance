// ============================================================================
// src/core/programa/PromptPropio.cpp — ver PromptPropio.hpp
// ============================================================================
#include "programa/PromptPropio.hpp"

#include "i18n/I18nTexto.hpp"

#include <nlohmann/json.hpp>

#include <map>
#include <utility>

namespace ba::programa {

using nlohmann::json;

namespace {

std::string texto(const json& o, const char* clave) {
    const auto i = o.find(clave);
    return i != o.end() && i->is_string() ? i->get<std::string>() : std::string();
}

/// La lista de objetos de `clave`, o una vacía.
json lista(const json& o, const char* clave) {
    json l = json::array();
    if (const auto i = o.find(clave); i != o.end() && i->is_array())
        for (const json& x : *i)
            if (x.is_object()) l.push_back(x);
    return l;
}

/// Los campos de un paso que van después de lo que se hace, en ese orden, y su signo.
constexpr std::pair<const char*, const char*> kSignos[] = {
    {"cuando", "⚡"}, {"toca", "☞"}, {"resultado", "→"}, {"comprueba", "✓"}, {"falta", "⚠"}};

} // namespace

std::string flujoEnTexto(const std::string& workflowJson) {
    const json w = json::parse(workflowJson, nullptr, false);
    if (!w.is_object() || lista(w, "etapas").empty()) return {};
    std::string t = texto(w, "objetivo") + "\n\n";
    std::map<std::string, std::string> roles;
    for (const json& r : lista(w, "roles")) {
        roles[texto(r, "id")] = texto(r, "nombre");
        t += "- **" + texto(r, "nombre") + "**: " + texto(r, "que") + "\n";
    }
    int n = 0;
    for (const json& e : lista(w, "etapas")) {
        t += "\n### " + texto(e, "nombre") + "\n";
        for (const json& p : lista(e, "pasos")) {
            std::string quien;
            if (const auto q = p.find("quien"); q != p.end() && q->is_array())
                for (const json& id : *q)
                    if (id.is_string()) quien += roles[id.get<std::string>()] + ", ";
            t += std::to_string(++n) + ". **" + texto(p, "nombre") + "** (" + quien + "«" + texto(p, "pantalla") + "»): " + texto(p, "que");
            // Sin palabras, que el flujo está en el idioma de la persona: los signos los explica el marco.
            for (const auto& [clave, signo] : kSignos)
                if (const std::string x = texto(p, clave); !x.empty()) t += std::string(" ") + signo + " " + x;
            t += "\n";
        }
    }
    return t + "\n→ " + texto(w, "resultado");
}

std::string promptPropio(const std::string& marco, const std::string& nombre, const std::string& prompt,
                         const std::string& workflowJson, const std::vector<std::string>& noTrae) {
    const std::string flujo = flujoEnTexto(workflowJson);
    if (marco.empty() || prompt.empty() || flujo.empty()) return {};
    std::string afuera;
    for (const std::string& m : noTrae) afuera += "- " + m + "\n";
    return i18n::llenar(marco, {nombre, prompt, flujo, afuera.empty() ? "—" : afuera});
}

} // namespace ba::programa
