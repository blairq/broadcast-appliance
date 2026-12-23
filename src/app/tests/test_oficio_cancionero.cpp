// test_oficio_cancionero.cpp — un caso de verdad de oficio/Cancionero.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("cancionero");
    CHECK(s("canto", {{"titulo", "Canto"}, {"letra", "uno\ndos\n\ntres\n \ncuatro"}}) &&
              s("sumar", {{"canto", "c1"}}),
          "un canto");
    CHECK(s("sumar", {{"tipo", "lectura"},
                      {"titulo", "Lectura"},
                      {"cita", "Lc 2, 1"},
                      {"texto", "En aquellos días. Todos iban."}}),
          "una lectura");
    CHECK(s.v()["orden"][0]["partes"].size() == 3 && s("siguiente") &&
              s.rotulo("letra")["estrofa"] == "uno\ndos",
          "la primera estrofa");
    CHECK(s("siguiente") && s("siguiente") && s("siguiente") && s.v()["actual"]["item"] == "o2",
          "después de la última, la lectura");
    CHECK(s("siguiente") && s.rotulo("letra")["estrofa"] == "" && !s("siguiente"),
          "al final, la pantalla limpia");
    CHECK(s("anterior") && s.v()["actual"]["item"] == "o1" && s.v()["actual"]["parte"] == 2,
          "volver va a la última estrofa del anterior");
    return fin();
}
