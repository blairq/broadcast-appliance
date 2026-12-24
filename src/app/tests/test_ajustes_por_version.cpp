// ============================================================================
// src/app/tests/test_ajustes_por_version.cpp — lo que cada versión trae de fábrica, con la carpeta de datos vacía
//
// Se arma una vez por versión (CMakeLists: cambia BaPrograma.hpp). No carga ni pone ningún ajuste: es el
// programa recién instalado. Un documento sumado se publica solo donde la tabla dice que sí; en los otros
// sistemas queda en esta computadora hasta que alguien lo publique.
// ============================================================================
#include "ajustes/Ajustes.hpp"
#include "ajustes/Registro.hpp"
#include "evento/Documentos.hpp"
#include "programa/Programa.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>

namespace {
int fallos = 0;
void comprobar(bool bien, const char* que) {
    if (!bien) std::printf("FALLO (%s): %s\n", ba::programa::id(), que), ++fallos;
}
bool es(std::initializer_list<const char*> versiones) {
    return std::any_of(versiones.begin(), versiones.end(), [](const char* v) { return std::string(v) == ba::programa::id(); });
}
} // namespace

int main() {
    namespace fs = std::filesystem;
    namespace aj = ba::ajustes;
    const fs::path raiz = fs::temp_directory_path() / ("ba-ajustes-" + std::string(ba::programa::id()));
    std::error_code ec;
    fs::remove_all(raiz, ec);
    fs::create_directories(raiz / "evento");
    std::ofstream(raiz / "Plan.pdf") << "%PDF-1.4";

    const auto publicoAlSumar = [&](const char* titulo) {
        ba::evento::Documentos ds(raiz / "evento");
        const std::string id = ds.agregar(raiz / "Plan.pdf", {{"titulo", titulo}}, 1000, nullptr);
        for (const auto& d : ds.lista())
            if (!id.empty() && d.value("id", std::string()) == id) return d.value("publico", false);
        comprobar(false, "el documento se sumó");
        return false;
    };
    const bool quedaAca = es({"reuniones", "gobierno", "asambleas", "maestros", "conferencias"});
    comprobar(aj::todos().empty(), "nadie tocó nada");
    comprobar(publicoAlSumar("De fábrica") == !quedaAca, "un documento recién sumado");
    comprobar(aj::siNoDeLaVersion("evento.acreditarseSolo") == !es({"asambleas", "gobierno"}), "escanear anota la llegada");
    comprobar(aj::siNoDeLaVersion("evento.nombresEnPreguntas") == !es({"maestros"}), "los nombres en las preguntas");
    comprobar(aj::enteroDeLaVersion("chat.destacadoS") == (es({"completa"}) ? 0 : 15), "un mensaje destacado");

    // Lo que elige la persona gana, también lo contrario de lo de fábrica.
    aj::poner("evento.documentosPublicos", quedaAca);
    comprobar(publicoAlSumar("Elegido") == quedaAca, "lo elegido");
    aj::poner("evento.documentosPublicos", nullptr);
    comprobar(publicoAlSumar("De vuelta") == !quedaAca, "sacarlo vuelve a lo de fábrica");

    fs::remove_all(raiz, ec);
    if (fallos == 0) std::printf("test_ajustes_por_version (%s): OK\n", ba::programa::id());
    return fallos == 0 ? 0 : 1;
}
