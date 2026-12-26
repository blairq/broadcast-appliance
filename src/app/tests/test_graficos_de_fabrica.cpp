// src/app/tests/test_graficos_de_fabrica.cpp — las copias de fábrica viejas de un proyecto (graficos/DeFabrica).
//
// Se cambia por la de ahora la copia que es igual a una versión de fábrica anterior; la que alguien editó, la que
// no tiene lista de anteriores y la que ya está al día quedan como están. En una carpeta temporal.

#include "graficos/DeFabrica.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using ba::app::graficos::actualizarDeFabrica;
using ba::app::graficos::huella;

namespace {

int fallos = 0;

#define CHECK(cond, msg)                              \
    do {                                              \
        if (!(cond)) {                                \
            std::fprintf(stderr, "FALLA: %s\n", msg); \
            ++fallos;                                 \
        }                                             \
    } while (0)

void escribir(const fs::path& p, const std::string& s) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << s;
}
std::string leer(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

} // namespace

int main() {
    const fs::path raiz = fs::temp_directory_path() / ("ba-de-fabrica-" + std::to_string(std::rand()));
    fs::remove_all(raiz);
    const fs::path fab = raiz / "bundle" / "Graficos", suya = raiz / "proyecto" / "Graficos";
    const std::string vieja = "Item {\n    // vieja\n}\n", nueva = "Item {\n    // nueva\n}\n";

    CHECK(huella("") == "cbf29ce484222325", "la huella de nada es la base de FNV-1a");
    CHECK(huella("a\r\nb\r\n") == huella("a\nb\n"), "el fin de línea de Windows no cambia la huella");
    CHECK(huella(vieja) != huella(nueva), "dos textos distintos, dos huellas");

    // De fábrica: la lámina sabe cuál fue su versión anterior; el zócalo no tiene lista.
    escribir(fab / "lamina" / "grafico.qml", nueva);
    escribir(fab / "lamina" / "anteriores.txt", "# comentario\n" + huella(vieja) + " # 2.1.0\n");
    escribir(fab / "zocalo" / "grafico.qml", nueva);
    escribir(fab / "mural" / "grafico.qml", nueva);
    escribir(fab / "mural" / "anteriores.txt", huella(vieja) + "\n");
    escribir(fab / "tablero" / "grafico.qml", nueva);
    escribir(fab / "tablero" / "anteriores.txt", huella(vieja) + "\n");

    escribir(suya / "lamina" / "grafico.qml", "Item {\r\n    // vieja\r\n}\r\n"); // sin tocar, con fin de línea de Windows
    escribir(suya / "zocalo" / "grafico.qml", vieja);                              // vieja, pero sin lista
    escribir(suya / "mural" / "grafico.qml", vieja + "// lo cambió alguien\n");    // editada a mano
    // «tablero» no está en el proyecto: no se crea (eso lo hace quien siembra).

    const auto hechos = actualizarDeFabrica(fab, suya);
    CHECK(hechos.size() == 1 && hechos[0] == "lamina", "solo la copia vieja sin tocar");
    CHECK(leer(suya / "lamina" / "grafico.qml") == nueva, "la lámina queda como la de fábrica");
    CHECK(leer(suya / "zocalo" / "grafico.qml") == vieja, "sin lista de anteriores no se toca");
    CHECK(leer(suya / "mural" / "grafico.qml") == vieja + "// lo cambió alguien\n", "la editada a mano queda como está");
    CHECK(!fs::exists(suya / "tablero"), "no aparece un gráfico que el proyecto no tenía");
    CHECK(!fs::exists(suya / "lamina" / "grafico.qml.tmp"), "no queda el archivo de paso");

    CHECK(actualizarDeFabrica(fab, suya).empty(), "la segunda vez no hay nada que hacer");
    CHECK(actualizarDeFabrica(fab, fab).empty(), "el bundle no se actualiza contra sí mismo");
    CHECK(actualizarDeFabrica(raiz / "no-esta", suya).empty(), "sin bundle no hace nada");
    CHECK(actualizarDeFabrica({}, {}).empty(), "sin rutas no hace nada");

    fs::remove_all(raiz);
    if (fallos == 0) std::puts("test_graficos_de_fabrica: bien");
    return fallos == 0 ? 0 : 1;
}
