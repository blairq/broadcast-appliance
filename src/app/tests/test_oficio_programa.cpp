// test_oficio_programa.cpp — un caso de verdad de oficio/Programa.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("programa");
    CHECK(s("temas", {{"texto", "Saludos\nJuego"}}) && s("siguiente") && s("marcar") &&
              s.v()["momentos"][0]["desdeSeg"] == -1,
          "sin grabar no hay de dónde recortar");
    s.m.grabaDesdeMs = s.m.ahoraMs - 3700 * 1000;
    CHECK(s("marcar", {{"titulo", "La caída"}, {"publico", false}}) &&
              s.v()["privado"]["capitulos"] == "1:01:10 La caída" && s.v()["momentos"].size() == 1,
          "30 segundos antes");
    CHECK(s("meta", {{"titulo", "Seguidores"}, {"objetivo", 50}}) && s("sumar_meta", {{"cuanto", 3}}) &&
              s.v()["meta"]["van"] == 3,
          "la meta");
    return fin();
}
