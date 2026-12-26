// tests/test_intentos.cpp — el tope de códigos que prueba una misma dirección (Intentos.hpp)
#include "Intentos.hpp"

#include <cstdio>
#include <string>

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

    // Pasado el tope, la dirección no queda cerrada: uno cada paso, sea bueno o no. Una sala detrás
    // del mismo wifi vota aunque alguien haya inventado códigos; probar al azar sigue sin servir.
    ba::gateway::Intentos j(3, 600000, 3000);
    for (const char* c : {"A", "B", "C"}) j.anotar(9, c, 10000);
    comprobar(j.lleno(9, 10000), "gastó el tope");
    comprobar(j.deja(9, "BUENO1", 14000), "pasado el tope, uno pasa");
    comprobar(!j.deja(9, "BUENO2", 15000), "el siguiente, enseguida, no");
    comprobar(j.deja(9, "BUENO2", 17100), "a los tres segundos, sí");
    int pasan = 0;
    for (int t = 0; t < 60000; t += 100) pasan += j.deja(9, "X" + std::to_string(t), 20000 + t) ? 1 : 0;
    comprobar(pasan <= 20, "en un minuto de probar sin parar pasan veinte, no seiscientos");
    comprobar(!j.lleno(10, 10000), "otra dirección no está llena");
    if (fallos == 0) std::printf("test_intentos: OK\n");
    return fallos == 0 ? 0 : 1;
}
