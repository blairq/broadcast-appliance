// ============================================================================
// src/core/tests/test_programa.cpp — el nombre de la versión (programa/Programa.hpp)
//
//   1. El nombre de fábrica se cambia en todo el texto; lo demás queda igual.
//   2. Un nombre que contiene al de fábrica no se vuelve a cambiar.
//   3. Lo que cada versión deja en la máquina lleva su id; lo de la completa, sin cambios.
//   4. Los datos de esta compilación están completos.
// ============================================================================
#include "programa/Programa.hpp"

#include <cstdio>
#include <string>

namespace {
int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", std::string(msg).c_str(), #cond, __LINE__);            \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)
} // namespace

int main() {
    using namespace ba::programa;
    using std::string;

    CHECK(conNombre("¿Cerrar Broadcast Appliance?", "Aula") == "¿Cerrar Aula?", "1: en el medio");
    CHECK(conNombre("Broadcast Appliance y Broadcast Appliance", "Aula") == "Aula y Aula",
          "1: todas las veces");
    CHECK(conNombre("Broadcast y Appliance", "Aula") == "Broadcast y Appliance", "1: sin el nombre, igual");
    CHECK(conNombre("", "Aula").empty(), "1: vacío");
    CHECK(conNombre("Broadcast Appliance", "Broadcast Appliance") == "Broadcast Appliance",
          "1: el mismo nombre");

    CHECK(conNombre("Broadcast Appliance: Broadcast Appliance", "Broadcast Appliance Aula") ==
              "Broadcast Appliance Aula: Broadcast Appliance Aula",
          "2: el nombre nuevo contiene al de fábrica");

    CHECK(propio("ba") == (esLaCompleta() ? string("ba") : string("ba-") + id()),
          "3: lo propio de la versión");

    CHECK(!string(id()).empty() && !string(nombre()).empty(), "4: id y nombre");
    CHECK(string(identificador()).find('.') != string::npos, "4: identificador");
    CHECK(string(repositorio()).find('/') != string::npos, "4: repositorio");
    CHECK(string(interfaz()).rfind("qrc:/", 0) == 0, "4: la ventana");
    CHECK(conNombre("Broadcast Appliance") == nombre(), "4: el nombre de esta versión");

    if (g_fallos == 0) std::puts("OK test_programa");
    return g_fallos == 0 ? 0 : 1;
}
