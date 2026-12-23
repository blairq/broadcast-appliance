// test_oficio_clase.cpp — un caso de verdad de oficio/Clase.cpp
#include "OficioPrueba.hpp"

#include <set>

int main() {
    Sesion s("clase");
    CHECK(s("momentos", {{"texto", "Repaso; 5\nLa célula; 20\nPráctica; 15"}}) && s("siguiente"),
          "el plan arranca");
    s.m.ahoraMs += 3 * 60000;
    CHECK(s.v()["privado"]["faltanMinutos"] == 37, "faltan 37 de los 40");
    CHECK(s("consigna", {{"titulo", "Dibujar una célula"}, {"minutos", 5}}) &&
              s.rotulo("consigna")["hastaMs"] == s.m.ahoraMs + 300000,
          "la consigna con su reloj");
    CHECK(s("alumnos", {{"nombres", {"Ana", "Beto", "Caro"}}}), "alumnos");
    std::set<std::string> salieron;
    for (unsigned i = 0; i < 3; ++i)
        s.m.azar = i * 7 + 1, s("sortear"), salieron.insert(s.d["sorteado"]);
    CHECK(salieron.size() == 3, "salen los tres antes de repetir");
    const std::string ultimo = s.d["sorteado"];
    CHECK(s("sortear") && s.d["sorteado"] != ultimo, "y no el mismo dos veces seguidas");
    return fin();
}
