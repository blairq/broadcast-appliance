// test_oficio_acuerdos.cpp — un caso de verdad de oficio/Acuerdos.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("acuerdos");
    CHECK(s("temas", {{"texto", "Presupuesto\nObra"}}) && s("siguiente") &&
              s("decision", {{"texto", "Se aprueba"}}),
          "tema y decisión");
    CHECK(s.v()["decisiones"][0]["tema"] == "Presupuesto", "la decisión queda en el tema que se trata");
    CHECK(s("tarea", {{"texto", "Pedir precios"}, {"quien", "Marta"}, {"vence", "2026-10-20"}}) &&
              s("tarea", {{"texto", "Avisar"}}),
          "tareas");
    CHECK(!s("tarea", {{"texto", "x"}, {"vence", "mañana"}}), "la fecha mal escrita se dice");
    CHECK(s("tarea", {{"id", "t2"}, {"hecha", true}}) && s.v()["privado"]["vencidas"].size() == 1,
          "una vencida");
    s.m.dia = "2026-10-31";
    CHECK(s("nueva") && s.v()["tareas"].size() == 1 && s.v()["temas"].size() == 1 &&
              s.v()["privado"]["deAntes"].size() == 1,
          "lo pendiente pasa a la próxima");
    return fin();
}
