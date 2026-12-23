// test_oficio_cartelera.cpp — un caso de verdad de oficio/Cartelera.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("cartelera");
    CHECK(s("lista",
            {{"titulo", "Cafetería"}, {"texto", "Café; 1.200\nTostado; $ 3.450,50\nTorta; a consultar"}}),
          "la lista");
    CHECK(s("cambiar_precios", {{"porcentaje", 5}, {"redondeo", 10}}), "suben 5 %");
    const json i = s.v()["listas"][0]["items"];
    CHECK(i[0]["precio"] == "1.260" && i[1]["precio"] == "3.620,00" && i[2]["precio"] == "a consultar",
          "como estaban escritos");
    CHECK(s("item", {{"id", "i1"}, {"agotado", true}}) &&
              s.rotulo("menu")["renglones"].get<std::string>().rfind("Café | Agotado", 0) == 0,
          "agotado");
    CHECK(s("llamar", {{"puesto", "Caja 2"}}) && s("llamar") && s.v()["turno"]["numero"] == 2 &&
              s.v()["turno"]["ultimos"][0]["numero"] == 1,
          "turnos");
    CHECK(s("horario", {{"escena", "Noche"}, {"desde", "22:00"}, {"hasta", "02:00"}, {"dias", {5}}}) &&
              s("horario", {{"escena", "Almuerzo"}, {"desde", "12:00"}, {"hasta", "16:00"}}),
          "horarios");
    CHECK(escenaProgramada(s.d, s.m) == "Almuerzo", "a las tres, el almuerzo");
    s.m.hora = "01:00";
    CHECK(escenaProgramada(s.d, s.m) == "Noche", "sábado a la una: todavía es la noche del viernes");
    s.m.diaSemana = 5;
    CHECK(escenaProgramada(s.d, s.m).empty(), "viernes a la una: es la del jueves");
    return fin();
}
