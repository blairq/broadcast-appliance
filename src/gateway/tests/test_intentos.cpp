// tests/test_intentos.cpp — el tope de códigos que prueba una misma dirección (Intentos.hpp)
#include "Intentos.hpp"

#include <cstdio>

int main() {
    int fallos = 0;
    const auto comprobar = [&](bool bien, const char* que) {
        if (!bien) std::printf("FALLO: %s\n", que), ++fallos;
    };
    // Con el código de cualquiera se vota por él: no se pueden probar todos.
    ba::gateway::Intentos i(3, 1000);
    for (const char* c : {"A", "B", "C"}) i.anotar(7, c, 100);
    comprobar(!i.deja(7, "D", 200), "el cuarto distinto, no");
    comprobar(i.deja(7, "B", 200), "el que ya había probado, sí: es un teléfono que pregunta de nuevo");
    comprobar(i.deja(8, "D", 200), "otra dirección, sí");
    comprobar(i.deja(7, "D", 1200), "y al rato, de nuevo");
    if (fallos == 0) std::printf("test_intentos: OK\n");
    return fallos == 0 ? 0 : 1;
}
