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
    s.m.escena = "Charla", s.m.ahoraMs += 5'000;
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
    CHECK(s.v()["juego"]["total"] == 2 && s.v()["privado"]["resultados"][0]["titulo"] == "¿Qué jugamos?" &&
              s.v()["privado"]["resultados"][0]["opciones"].size() == 3,
          "se anota una vez, y cómo salió la votación de antes queda guardado");
    s.m.azar = 7;
    CHECK(s("sortear"), "sortear");
    const json uno = s.v()["privado"]["salio"];
    CHECK(!uno["fuente"].get<std::string>().empty() && s.v()["juego"]["ganador"] == "" &&
              publico(s.v()).dump().find(uno["nombre"].get<std::string>()) == std::string::npos,
          "quien salió se ve primero en la ventana, con su plataforma, y no en la pantalla ni en la página");
    CHECK(s("mostrar_ganador") && s.v()["juego"]["ganador"] == uno["nombre"] && s.v()["juego"]["fuente"] == uno["fuente"], "hasta que se lo muestra");
    CHECK(s("sortear") && s.v()["privado"]["salio"]["id"] != uno["id"] && s.v()["juego"]["ganador"] == "" && !s("sortear"),
          "si no contesta, le toca a otro; y no queda nadie");
    CHECK(s("quitar_juego") && s.rotulo("votacion").is_null() && !s("mostrar_ganador"), "sacarlo");
    CHECK(s.v()["privado"]["resultados"][0]["ganadores"].size() == 2 && s.v()["privado"]["resultados"][0]["total"] == 2,
          "quién ganó y entre cuántos no se pierde: hace falta para entregar el premio");

    // Solo quienes bancan el canal, y sacar a un bot.
    const auto entra = [&s](const char* quien, const char* rol, std::int64_t ms = 0) {
        return s("contar", {{"mensajes", {{{"source", "twitch"}, {"author", quien}, {"text", "yo"}, {"role", rol}, {"ms", ms}}}}, {"sinDeshacer", true}});
    };
    CHECK(s("sorteo", {{"palabra", "yo"}, {"solo_miembros", true}}) && entra("bot", "member") && entra("suelto", "") && entra("mora", "member") && entra("nico", "owner"),
          "un sorteo para suscriptores");
    CHECK(s.v()["privado"]["anotados"].size() == 2 && s("sacar_anotado", {{"id", "twitch:bot"}}) && entra("bot", "member") &&
              s.v()["privado"]["anotados"].size() == 1 && !s("sacar_anotado", {{"id", "twitch:bot"}}),
          "a quien se saca no vuelve a entrar");
    CHECK(s("sortear") && s.v()["privado"]["salio"]["nombre"] == "mora" && s("sacar_anotado", {{"id", "twitch:mora"}}) && s.v()["privado"]["salio"].is_null(),
          "sacar a quien ganó deshace el sorteo");

    // Con retardo el público ve abrirse la votación más tarde: el cierre lo espera, y vale la hora en que se escribió.
    s.m.retardoMs = 30'000;
    CHECK(s("votacion", {{"titulo", "¿Otra?"}, {"opciones", "Sí\nNo\nPuede ser"}, {"segundos", 60}}), "abrir con retardo");
    const std::int64_t abre = s.m.ahoraMs;
    CHECK(s.v()["juego"]["enPantallaMs"] == abre + 60'000 && s.v()["juego"]["hastaMs"] == abre + 95'000, "la cuenta del público y la de verdad");
    const auto vota = [&s](const char* quien, const char* que, std::int64_t ms) {
        return s("contar", {{"mensajes", {{{"source", "youtube"}, {"author", quien}, {"text", que}, {"ms", ms}}}}, {"sinDeshacer", true}});
    };
    s.m.ahoraMs = abre + 90'000;
    CHECK(vota("a", "1", abre + 80'000) && vota("b", "2", abre - 60'000) && s.v()["juego"]["total"] == 1, "lo escrito antes de abrir no cuenta");
    s.m.ahoraMs = abre + 100'000;
    CHECK(s.v()["juego"]["estado"] == "cerrado" && vota("b", "2", abre + 94'000) && vota("c", "3", abre + 99'000) && s.v()["juego"]["total"] == 2,
          "lo que se escribió a tiempo cuenta aunque llegue tarde");
    CHECK(vota("d", "3", abre + 90'000) && s.v()["juego"]["empate"] == true, "un empate se dice");
    int suma = 0;
    const json tercios = s.v()["juego"]["opciones"];
    for (const auto& o : tercios) suma += o["parte"].get<int>();
    CHECK(suma == 100, "tres tercios suman cien");
    s.m.retardoMs = 0;

    // Lo tapado sigue en la grabación: el recorte que lo pisa avisa.
    s.m.grabaDesdeMs = s.m.ahoraMs - 600'000, s.m.grabaArchivo = "/videos/ba-9-00000.mkv";
    const auto graba = s.m.ahoraMs;
    CHECK(s("nuevo") && s("marcar") && s("marcar") && s.v()["privado"]["momentos"].size() == 1, "dos toques seguidos son una sola marca");
    s.m.ahoraMs = graba + 15'000, s.m.retardoMs = 15'000;
    CHECK(s("tapo") && s.v()["privado"]["tapados"][0] == json({{"desdeSeg", 597}, {"hastaSeg", 616}, {"archivo", "/videos/ba-9-00000.mkv"}}), "tapar queda anotado");
    CHECK(s.v()["privado"]["momentos"][0]["cuidado"] == true && publico(s.v()).dump().find("tapado") == std::string::npos, "y el momento lo dice");
    s.m.ahoraMs = graba + 120'000;
    CHECK(s("marcar") && s.v()["privado"]["momentos"][1]["cuidado"] == false && s("momento", {{"id", s.v()["privado"]["momentos"][0]["id"]}, {"revisado", true}}) &&
              s.v()["privado"]["momentos"][0]["revisado"] == true,
          "uno lejos no");

    // La mención paga: entera.
    CHECK(s("temas", {{"texto", "Saludos\n$ Auriculares Norte\nCierre"}}) && s("siguiente") && s("siguiente"), "una mención");
    s.m.ahoraMs += 90'000;
    CHECK(s("siguiente") && s.v()["privado"]["momentos"].back()["dura"] == 90 && s.v()["privado"]["momentos"].back()["titulo"] == "Auriculares Norte" &&
              s.v()["privado"]["momentos"].back()["mencion"] == true,
          "queda un momento con todo lo que duró");
    CHECK(s("terminar_tema") && !s("terminar_tema"), "terminar el último tema");
    CHECK(s("pausa") && s.v()["privado"]["orden"]["que"] == "pausa", "lo que hace la ventana se pide desde una tecla");
    s.m.grabaDesdeMs = 0, s.m.retardoMs = 0;

    // Lo que falta para cerrar llega al gráfico de a cinco segundos: es una imagen quieta.
    CHECK(s("votacion", {{"titulo", "¿Otra?"}, {"opciones", "Sí\nNo"}, {"segundos", 60}}) && json::parse(s.rotulo("votacion")["datos"].get<std::string>())["faltan"] == 60, "la cuenta");
    s.m.ahoraMs += 3'000;
    CHECK(s.v()["privado"]["faltan"] == 60 && s("quitar_juego") && s.v()["privado"]["faltan"] == -1, "no cambia en cada segundo");
    const json ultimo = s.v()["privado"]["momentos"].back();
    CHECK(s("momento", {{"id", ultimo["id"]}, {"camara", {0.7, 0.1, 0.25, 0.25}}}) && s.v()["privado"]["momentos"].back()["camara"].size() == 4 &&
              s("momento", {{"id", ultimo["id"]}, {"camara", {1, 2}}}) && s.v()["privado"]["momentos"].back()["camara"].size() == 4,
          "cada momento sabe dónde estaba la cara");

    // En el vivo las caras salen tapadas y en la grabación no: el recorte se mira antes de publicarlo.
    s.m.ahoraMs += 60'000;
    CHECK(s("caras", {{"tapadas", true}}) && s("marcar") && s.v()["privado"]["momentos"].back()["cuidado"] == true && s("caras", {{"tapadas", false}}), "con las caras tapadas");
    s.m.ahoraMs += 60'000;
    CHECK(s("marcar") && s.v()["privado"]["momentos"].back()["cuidado"] == false, "y sin tapar, no hace falta");

    // La cuenta regresiva: por minutos o hasta una hora, y sigue sola con el reloj.
    CHECK(s.v()["privado"]["cuenta"] == -1 && s.rotulo("cuenta").is_null() && s("cuenta", {{"minutos", 5}}) && s.v()["privado"]["cuenta"] == 300 &&
              s.rotulo("cuenta")["falta"] == "5:00" && s.v()["cuentaMs"] == s.m.ahoraMs + 300'000,
          "cinco minutos");
    s.m.ahoraMs += 299'500;
    CHECK(s.rotulo("cuenta")["falta"] == "0:01", "corre");
    s.m.ahoraMs += 1'000;
    CHECK(s.rotulo("cuenta")["falta"] == "" && s.v()["cuentaMs"] == 0, "llegó: el gráfico dice que es ahora");
    s.m.medianoche = [&s](const std::string&) { return s.m.ahoraMs - 23 * 3'600'000LL; };
    CHECK(s("cuenta", {{"hora", "23:30"}}) && s.v()["privado"]["cuenta"] == 1800 && s("cuenta", {{"hora", "00:15"}}) && s.v()["privado"]["cuenta"] == 4500,
          "hasta una hora, también pasada la medianoche");
    CHECK(!s("cuenta", {{"hora", "12:00"}}) && !s("cuenta", {{"hora", "a las nueve"}}) && s("cuenta") && s.v()["privado"]["cuenta"] == -1, "una hora que no sirve, y sacarla");

    // Mientras se habla de la marca, se dice que auspicia.
    CHECK(s("reiniciar") && s.rotulo("auspicia").is_null() && s("siguiente") && s("siguiente") && s.rotulo("auspicia")["marca"] == "Auriculares Norte" && s("siguiente") &&
              s.rotulo("auspicia").is_null(),
          "«Auspicia» entra y sale con el tema");

    // Una votación solo para quien mira el video: la página no la muestra, la escena y la ventana sí.
    CHECK(s("votacion", {{"titulo", "¿Otra?"}, {"opciones", "Sí\nNo"}, {"solo_escena", true}}) && s.v()["juego"].is_null() && !s.rotulo("votacion").is_null() &&
              s.v()["privado"]["juego"]["titulo"] == "¿Otra?" && s("quitar_juego"),
          "solo en la escena");

    CHECK(s("nuevo") && s.v()["privado"]["momentos"].empty() && s.v()["temas"][0]["estado"] == "pendiente" &&
              s.v()["meta"]["van"] == 3 && s.v()["privado"]["capitulos"] == "",
          "otra noche: los temas de nuevo, sin momentos y con la misma meta");
    return fin();
}
