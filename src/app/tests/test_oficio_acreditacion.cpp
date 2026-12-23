// test_oficio_acreditacion.cpp — un caso de verdad de oficio/Acreditacion.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("acreditacion");
    CHECK(s("cargar", {{"texto", "1A; Ana; 30\n1B; Beto; 20,5\n2A; Caro; 49,5"}}), "tres unidades");
    CHECK(s("llego", {{"id", "m1"}}) && s.v()["porcentaje"] == 30 && s.v()["hayQuorum"] == false, "30 %");
    CHECK(s("poder", {{"id", "m2"}, {"a", "m1"}}) && s.v()["porcentaje"] == 50.5 &&
              s.v()["hayQuorum"] == true,
          "con el poder, 50,5 %");
    CHECK(!s("poder", {{"id", "m3"}, {"a", "m2"}}) && !s("poder", {{"id", "m1"}, {"a", "m3"}}),
          "un poder no se pasa");
    CHECK(s("se_fue", {{"id", "m1"}}) && s.v()["porcentaje"] == 0 && s.v()["representados"] == 0,
          "se va el apoderado: no cuenta ninguno");
    CHECK(s("reglas", {{"segunda", {{"hora", "14:30"}, {"porcentaje", 0}}}}) &&
              s.v()["privado"]["tocaSegunda"] == true,
          "ya es la hora de la segunda");
    CHECK(s("convocatoria", {{"segunda", true}}) && s.v()["hayQuorum"] == false &&
              s("llego", {{"id", "m2"}}) && s.v()["hayQuorum"] == true,
          "en segunda, con los que estén");
    return fin();
}
