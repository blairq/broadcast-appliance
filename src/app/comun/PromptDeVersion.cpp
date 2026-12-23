// ============================================================================
// src/app/comun/PromptDeVersion.cpp — ver PromptDeVersion.hpp
// ============================================================================
#include "comun/PromptDeVersion.hpp"

#include "i18n/I18nIdioma.hpp"
#include "i18n/I18nPerfiles.hpp"
#include "i18n/I18nTexto.hpp"
#include "modulos/Modulos.hpp"
#include "programa/Programa.hpp"
#include "programa/PromptPropio.hpp"

#include <QFile>
#include <QString>

#include <vector>

namespace ba::app {

namespace {

std::string leer(const std::string& idioma, const char* archivo) {
    QFile f(QString::fromStdString(":/version/asistente/" + idioma + "/" + archivo));
    return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string();
}

} // namespace

std::string promptDeVersion() {
    const std::string idioma = i18n::idiomaDelOperador();
    std::vector<std::string> idiomas{idioma};
    for (const std::string& r : i18n::perfil(idioma).respaldo) idiomas.push_back(r);
    idiomas.insert(idiomas.end(), {"en", "es"});
    for (const std::string& i : idiomas) {
        const std::string prompt = leer(i, "prompt.md");
        if (prompt.empty()) continue;
        std::vector<std::string> noTrae;
        for (const modulos::Modulo& m : modulos::catalogo())
            if (!modulos::prendido(m.id)) noTrae.push_back(i18n::traducir("modulos", m.nombre));
        // El marco, en el idioma del oficio: mezclar dos confunde a un modelo chico.
        return programa::promptPropio(i18n::En(i).leer("prompts/sistema.md"), programa::nombre(), prompt,
                                      leer(i, "workflow.json"), noTrae);
    }
    return {};
}

} // namespace ba::app
