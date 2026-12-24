// ============================================================================
// src/app/ui/NombreVisto.hpp — cómo se muestra el nombre de una fuente armada por el programa
// ============================================================================
#pragma once
//
// «Invitado 3 (audio)», «Invitado 3», «Invitado 3 — pantalla» y «Remoto con la palabra 2 (audio)»
// son nombres guardados: con ellos se encuentra la fuente (el mezclador, los grupos de la tira, las
// escenas), así que no se traducen. Lo que se MUESTRA sí: en el idioma del programa y, si ya se sabe
// quién está en ese lugar de la sala, con su nombre. Cualquier otro nombre sale como está.

#include "i18n/I18nTexto.hpp"

#include <regex>
#include <string>
#include <vector>

namespace ba::app {

/// :param lugares: quién está en cada lugar de la sala (el 1 primero); "" si nadie.
inline std::string nombreVisto(const std::string& nombre, const std::vector<std::string>& lugares = {}) {
    static const std::regex invitado(R"(^Invitado (\d+)( \(audio\)| — pantalla)?$)");
    static const std::regex remoto(R"(^Remoto con la palabra(?: (\d+))?( \(audio\)| — contenido)?$)");
    std::smatch m;
    if (std::regex_match(nombre, m, invitado)) {
        const int n = std::stoi(m[1].str());
        const std::string quien = n >= 1 && n <= static_cast<int>(lugares.size()) ? lugares[static_cast<std::size_t>(n - 1)] : std::string();
        const std::string resto = m[2].str();
        if (!quien.empty())
            return resto == " — pantalla" ? ba::i18n::llenar(ba::i18n::traducir("fuentes", "%1 — pantalla"), {quien})
                   : resto.empty()        ? quien
                                          : ba::i18n::llenar(ba::i18n::traducir("fuentes", "%1 (audio)"), {quien});
        return ba::i18n::llenar(resto == " — pantalla" ? ba::i18n::traducir("fuentes", "Invitado %1 — pantalla")
                                : resto.empty()        ? ba::i18n::traducir("fuentes", "Invitado %1")
                                                       : ba::i18n::traducir("fuentes", "Invitado %1 (audio)"),
                                {m[1].str()});
    }
    if (std::regex_match(nombre, m, remoto)) {
        const std::string n = m[1].str(), resto = m[2].str();
        const std::string base = n.empty() ? ba::i18n::traducir("fuentes", "Remoto con la palabra")
                                           : ba::i18n::llenar(ba::i18n::traducir("fuentes", "Remoto con la palabra %1"), {n});
        return resto.empty() ? base
               : resto == " (audio)" ? ba::i18n::llenar(ba::i18n::traducir("fuentes", "%1 (audio)"), {base})
                                     : ba::i18n::llenar(ba::i18n::traducir("fuentes", "%1 — contenido"), {base});
    }
    return nombre;
}

} // namespace ba::app
