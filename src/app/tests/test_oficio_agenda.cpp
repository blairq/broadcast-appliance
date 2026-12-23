// test_oficio_agenda.cpp — un caso de verdad de oficio/Agenda.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("agenda");
    CHECK(
        s("cargar", {{"texto", "10:00; 20; Marta Ruiz; Energía; Cooperativa\n10:30; 15; Luis Paz; Agua"}}) &&
            s("siguiente"),
        "empieza la primera");
    CHECK(s("sumar_tiempo", {{"minutos", 5}}) && s.v()["privado"]["hastaMs"] == s.m.ahoraMs + 25 * 60000,
          "cinco minutos más");
    CHECK(s.rotulo("zocalo")["nombre"] == "Marta Ruiz" && s("siguiente") && s.v()["actual"] == "c2",
          "la segunda");
    CHECK(!s("cargar", {{"texto", "sin hora"}}), "una línea mal escrita se dice");
    return fin();
}
