// test_nombre_visto.cpp — el nombre que se muestra de un invitado, en el idioma del programa y
// con su nombre si se sabe; el guardado (la clave de la fuente) no cambia.
#include "ui/NombreVisto.hpp"

#include "i18n/I18nIdioma.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using nlohmann::json;

static int fallas = 0;
#define CHECK(cond, que)                                       \
    do {                                                       \
        if (cond) std::printf("ok: %s\n", que);                \
        else {                                                 \
            std::printf("FALLO: %s (linea %d)\n", que, __LINE__); \
            ++fallas;                                          \
        }                                                      \
    } while (0)

static void escribir(const fs::path& p, const json& j) {
    fs::create_directories(p.parent_path());
    std::ofstream(p) << j.dump();
}

int main() {
    using ba::app::nombreVisto;
    CHECK(nombreVisto("Invitado 1 (audio)") == "Invitado 1 (audio)", "en español, como estaba");
    CHECK(nombreVisto("Micrófono de la mesa") == "Micrófono de la mesa", "lo que no armó el programa, igual");
    CHECK(nombreVisto("Invitado 2 (audio)", {"Ana", "Beto"}) == "Beto (audio)", "con nombre, el nombre");
    CHECK(nombreVisto("Invitado 2", {"Ana", "Beto"}) == "Beto" && nombreVisto("Invitado 1 — pantalla", {"Ana"}) == "Ana — pantalla",
          "la cámara y la pantalla también");
    CHECK(nombreVisto("Invitado 3 (audio)", {"Ana", ""}) == "Invitado 3 (audio)", "un lugar vacío, por su número");

    const fs::path base = fs::temp_directory_path() / ("ba-nombre-visto-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    escribir(base / "idiomas" / "es.json", {{"codigo", "es"}, {"nombre", "Español"}, {"locale", "es_AR"}, {"fuente", true}});
    escribir(base / "idiomas" / "en.json", {{"codigo", "en"}, {"nombre", "English"}, {"locale", "en_US"}});
    escribir(base / "i18n" / "en.json",
             {{"total", 7}, {"traducidos", 7},
              {"mensajes", {{"fuentes", {{"Invitado %1 (audio)", "Guest %1 (audio)"}, {"Invitado %1", "Guest %1"},
                                         {"Invitado %1 — pantalla", "Guest %1 — screen"}, {"%1 (audio)", "%1 (audio)"},
                                         {"%1 — pantalla", "%1 — screen"}, {"Remoto con la palabra %1", "Remote speaker %1"},
                                         {"Remoto con la palabra", "Remote speaker"}}}}}});
    ba::i18n::carpetas(base / "idiomas", base / "i18n");
    ba::i18n::usar("en");
    CHECK(nombreVisto("Invitado 1 (audio)") == "Guest 1 (audio)", "en inglés: «Guest 1 (audio)»");
    CHECK(nombreVisto("Invitado 4 — pantalla") == "Guest 4 — screen" && nombreVisto("Invitado 4") == "Guest 4", "y la cámara y la pantalla");
    CHECK(nombreVisto("Remoto con la palabra 2 (audio)") == "Remote speaker 2 (audio)", "el remoto con la palabra");
    CHECK(nombreVisto("Invitado 1 — pantalla", {"Ana"}) == "Ana — screen", "con nombre, en inglés");
    ba::i18n::carpetas({}, {});
    ba::i18n::usar("es");
    fs::remove_all(base);
    if (fallas == 0) std::printf("test_nombre_visto: OK\n");
    return fallas == 0 ? 0 : 1;
}
