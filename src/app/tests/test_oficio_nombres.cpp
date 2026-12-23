// test_oficio_nombres.cpp — un caso de verdad de oficio/Nombres.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("nombres");
    CHECK(s("cargar", {{"texto", "# 5.º A\nAna; Abanderada\nBeto\n# 5.º B\nCaro"}}) && s("siguiente"),
          "llama a Ana");
    CHECK(s.rotulo("zocalo")["cargo"] == "Abanderada" && s("ausente") && s("siguiente") &&
              s.v()["actual"] == "n3",
          "Beto no vino: sigue Caro");
    CHECK(s.v()["grupos"][0]["personas"][1]["estado"] == "pendiente", "en la página no dice ausente");
    CHECK(!s("siguiente") && s("llamar", {{"id", "n2"}}) && s.rotulo("zocalo")["cargo"] == "5.º A",
          "llegó tarde: se lo llama");
    CHECK(s("volver") && s.v()["privado"]["detalle"]["n2"]["estado"] == "pendiente", "deshacer");
    return fin();
}
