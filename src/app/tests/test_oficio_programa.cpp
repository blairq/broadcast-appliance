// test_oficio_programa.cpp — una noche de verdad de oficio/Programa.cpp
#include "OficioPrueba.hpp"

int main() {
    Sesion s("programa");
    CHECK(s("temas", {{"texto", "Saludos\nJuego\nPreguntas"}}) && s("marcar"), "antes de salir");
    CHECK(s.v()["privado"]["momentos"][0]["desdeSeg"] == -1 && s.v()["privado"]["momentos"][0]["vivoSeg"] == -1,
          "sin grabar ni transmitir no hay de dónde recortar");
    CHECK(s.v()["privado"]["capitulos"] == "", "sin haber salido no hay capítulos");

    // Se graba desde diez minutos antes de salir en vivo.
    const auto cero = s.m.ahoraMs;
    s.m.grabaDesdeMs = cero;
    s.m.grabaArchivo = "/videos/ba-1-00000.mkv";
    s.m.transmiteDesdeMs = cero + 600'000;
    s.m.ahoraMs = cero + 600'000 + 120'000;
    CHECK(s("siguiente"), "el primer tema, a los dos minutos de vivo");
    s.m.ahoraMs += 1'000'000;
    CHECK(s("siguiente"), "el juego");
    s.m.ahoraMs += 3'000;
    CHECK(s("siguiente"), "y las preguntas a los tres segundos, por error");
    CHECK(s("temas", {{"texto", "Saludos\nJuego\n* Entra Lu\nPreguntas"}}), "corregir la lista en vivo");
    CHECK(s.v()["privado"]["temas"][1]["vivoSeg"] == 1120 && s.v()["privado"]["temas"][3]["estado"] == "actual",
          "los que ya estaban conservan su hora");
    CHECK(s.v()["temas"].size() == 3 && s.v()["privado"]["temas"][2]["titulo"] == "Entra Lu" &&
              publico(s.v()).dump().find("Lu") == std::string::npos,
          "la sorpresa no sale en la página");
    s.m.ahoraMs = cero + 3700'000;
    CHECK(s("marcar", {{"titulo", "La caída"}, {"escena", "Juego"}}), "marcar");
    const json k = s.v()["privado"]["momentos"][1];
    CHECK(k["desdeSeg"] == 3675 && k["vivoSeg"] == 3075 && k["dura"] == 33 && k["archivo"] == "/videos/ba-1-00000.mkv" &&
              k["escena"] == "Juego",
          "25 segundos antes, en la grabación y en el vivo");
    s.m.escena = "Charla";
    CHECK(s("marcar") && s.v()["privado"]["momentos"][2]["escena"] == "Charla" &&
              s("quitar", {{"id", s.v()["privado"]["momentos"][2]["id"]}}),
          "con un atajo, sin decir la escena, queda la que está al aire");
    CHECK(s.v()["momentos"].empty(), "un apunte no sale en la página solo");
    CHECK(s("momento", {{"id", k["id"]}, {"publico", true}, {"desdeSeg", 3665}}) && s.v()["momentos"][0]["vivoSeg"] == 3065,
          "correr el principio corre los dos minutos");
    CHECK(publico(s.v()).dump().find("videos") == std::string::npos, "la ruta del archivo no sale");

    // Después de cortar.
    s.m.transmiteDesdeMs = 0;
    s.m.grabaDesdeMs = 0;
    CHECK(s.v()["privado"]["capitulos"] == "0:00 Empezamos\n2:00 Saludos\n18:40 Juego", "los capítulos, sin el de tres segundos");
    CHECK(s.v()["temas"][0]["vivoSeg"] == 120, "la página puede saltar a un tema");

    CHECK(s("hablar", {{"id", s.v()["privado"]["temas"][2]["id"]}}) && s.v()["temas"][2]["titulo"] == "Entra Lu",
          "y sale cuando se habla de ella");

    CHECK(s("meta", {{"titulo", "Seguidores"}, {"objetivo", 50}}) && s("sumar_meta", {{"cuanto", 3}}) &&
              s.rotulo("meta")["van"] == 3,
          "la meta");
    CHECK(s("nuevo") && s.v()["privado"]["momentos"].empty() && s.v()["temas"][0]["estado"] == "pendiente" &&
              s.v()["meta"]["van"] == 3 && s.v()["privado"]["capitulos"] == "",
          "otra noche: los temas de nuevo, sin momentos y con la misma meta");
    return fin();
}
