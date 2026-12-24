// test_oficio_programa.cpp — una noche de verdad de oficio/Programa.cpp
#include "OficioPrueba.hpp"

#include <array>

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
    // El chat vota: uno por persona, vale lo último, desde cualquier plataforma.
    const auto dicen = [&s](std::initializer_list<std::array<const char*, 3>> l) {
        json x = json::array();
        for (const auto& [de, quien, que] : l) x.push_back({{"source", de}, {"author", quien}, {"text", que}});
        return s("contar", {{"mensajes", x}, {"sinDeshacer", true}});
    };
    CHECK(s.v()["juego"].is_null() && dicen({{"twitch", "tato", "1"}}) && s.v()["juego"].is_null(), "sin votación, el chat es solo chat");
    CHECK(!s("votacion", {{"titulo", "¿Qué jugamos?"}, {"opciones", "Una sola"}}) && !s("votacion", {{"opciones", "a\nb"}}), "hacen falta la pregunta y dos opciones");
    CHECK(s("votacion", {{"titulo", "¿Qué jugamos?"}, {"opciones", "Fútbol\nCarreras\nTerror"}, {"segundos", 60}}), "abrir");
    CHECK(dicen({{"twitch", "tato", "1"}, {"youtube", "Vale", "!2"}, {"twitch", "kiwi", "futbol"}, {"twitch", "mora", "20 pesos"},
                 {"youtube", "tato", "2 dale"}, {"youtube", "Santi", "7"}, {"twitch", "kiwi", "hola 3"}}), "contar");
    json j = s.v()["juego"];
    CHECK(j["total"] == 4 && j["opciones"][0]["votos"] == 2 && j["opciones"][1]["votos"] == 2 && j["opciones"][1]["parte"] == 50,
          "el número, con signo o con algo atrás, o el nombre sin acento; «20», «7» y «hola 3» no votan");
    CHECK(dicen({{"twitch", "tato", "3"}}) && s.v()["juego"]["total"] == 4 && s.v()["juego"]["opciones"][2]["votos"] == 1, "votar de nuevo cambia el voto");
    CHECK(publico(s.v()).dump().find("tato") == std::string::npos, "quién votó qué no sale");
    s.m.ahoraMs += 61'000;
    CHECK(s.v()["juego"]["estado"] == "cerrado" && dicen({{"twitch", "tarde", "1"}}) && s.v()["juego"]["total"] == 4, "al terminar el tiempo se cierra solo");
    CHECK(s.v()["juego"]["opciones"][1]["gana"] == true && s.v()["juego"]["opciones"][0]["gana"] == false, "la que más votos tiene");
    CHECK(s("colores", {{"acento", "#3df0d0"}, {"redondeo", 4}}) && s.rotulo("votacion")["acento"] == "#3df0d0" && s.rotulo("meta")["redondeo"] == 4,
          "los gráficos siguen los colores elegidos");

    CHECK(!s("sorteo") && s("sorteo", {{"palabra", "Yo quiero"}, {"titulo", "Una remera"}}) &&
              dicen({{"twitch", "tato", "yo quiero!"}, {"twitch", "tato", "YO QUIERO"}, {"youtube", "Vale", "dale, yo quiero"}, {"twitch", "kiwi", "yo no"}}),
          "el sorteo");
    CHECK(s.v()["juego"]["total"] == 2, "se anota una vez, con la palabra en cualquier parte");
    s.m.azar = 7;
    CHECK(s("sortear"), "sortear");
    const std::string uno = s.v()["juego"]["ganador"];
    CHECK(s("sortear") && s.v()["juego"]["ganador"] != uno && !s("sortear"), "si no contesta, le toca a otro; y no queda nadie");
    CHECK(s("quitar_juego") && s.rotulo("votacion").is_null(), "sacarlo");

    CHECK(s("nuevo") && s.v()["privado"]["momentos"].empty() && s.v()["temas"][0]["estado"] == "pendiente" &&
              s.v()["meta"]["van"] == 3 && s.v()["privado"]["capitulos"] == "",
          "otra noche: los temas de nuevo, sin momentos y con la misma meta");
    return fin();
}
