// test_oficio_programa.cpp — una noche de verdad de oficio/Programa.cpp
#include "OficioPrueba.hpp"
#include "oficio/ProgramaChat.hpp"

#include <array>

/// Las caras salen tapadas en el vivo y a la vista en la grabación: se revisa todo momento que tenga un rato
/// de esos adentro, y eso lo aprueba una persona.
static void probarCaras() {
    Sesion s("programa");
    const auto momento = [&s] { return json(s.v()["privado"]["momentos"].back()); };
    s.m.grabaDesdeMs = s.m.ahoraMs, s.m.grabaArchivo = "/videos/ba-1-00000.mkv";
    CHECK(s("temas", {{"texto", "$ Auriculares Norte\nCharla"}}) && s("caras", {{"tapadas", true}}), "tapadas desde el principio");
    s.m.ahoraMs += 600'000;
    CHECK(s("siguiente"), "la mención empieza con las caras tapadas");
    s.m.ahoraMs += 80'000;
    CHECK(s("caras", {{"tapadas", false}}) && s("caras", {{"tapadas", false}}), "se dejan de tapar; decirlo dos veces no cambia nada");
    s.m.ahoraMs += 10'000;
    CHECK(s("siguiente") && momento()["mencion"] == true && momento()["cuidado"] == true, "la mención que empezó tapada se revisa");
    CHECK(s("marcar") && momento()["cuidado"] == true && momento()["caras"] == true && !momento().contains("iniMs"), "marcado diez segundos después, también");
    s.m.ahoraMs += 60'000;
    CHECK(s("marcar") && momento()["cuidado"] == false, "y un minuto después, no");
    const json k = momento();
    const auto desde = k["desdeSeg"].get<std::int64_t>();
    CHECK(s("momento", {{"id", k["id"]}, {"desdeSeg", desde - 50}, {"dura", 83}}) && momento()["cuidado"] == true, "correrle el principio hasta ahí lo pide");

    s.m.deAfuera = true;
    CHECK(!s("momento", {{"id", k["id"]}, {"revisado", true}}) && !momento().value("revisado", false) && !s("caras", {{"tapadas", true}}),
          "ni el asistente ni un teléfono lo dan por mirado");
    s.m.deAfuera = false;
    CHECK(s("momento", {{"id", k["id"]}, {"revisado", true}}) && momento()["revisado"] == true, "una persona, sí");
    CHECK(s("momento", {{"id", k["id"]}, {"titulo", "Otro"}, {"dura", 70}}) && momento()["revisado"] == true, "acortarlo no agrega nada sin mirar");
    CHECK(s("momento", {{"id", k["id"]}, {"dura", 120}}) && momento()["revisado"] == false, "alargarlo lo vuelve a pedir");
    CHECK(s("momento", {{"id", k["id"]}, {"revisado", true}}) && s("momento", {{"id", k["id"]}, {"desdeSeg", desde - 60}}) && momento()["revisado"] == false,
          "y empezarlo antes, también");

    // Buscado después de terminar, por su segundo: también se sabe qué se tapó ahí.
    s.m.deAfuera = true, s.m.grabaDesdeMs = 0, s.m.grabaArchivo.clear(), s.m.ahoraMs += 600'000;
    CHECK(s("marcar", {{"titulo", "Los chicos saludan"}, {"desdeSeg", 300}, {"dura", 20}}) && momento()["cuidado"] == true && momento()["dura"] == 20 &&
              momento()["archivo"] == "/videos/ba-1-00000.mkv",
          "el que suma el asistente sobre un rato tapado se revisa");
    CHECK(s("marcar", {{"desdeSeg", 730}, {"archivo", "/videos/ba-1-00002.mkv"}}) && momento()["cuidado"] == false, "y donde no se tapó, no");
    CHECK(!s("marcar", {{"desdeSeg", 300}, {"archivo", "/videos/ba-7-00000.mkv"}}), "de una grabación que no es de este programa no se sabe");
    s.m.deAfuera = false;

    CHECK(s("caras", {{"tapadas", true}}) && s("nuevo") && s("marcar") && momento()["cuidado"] == true, "otra noche, con las caras todavía tapadas");
    s.m.grabaDesdeMs = s.m.ahoraMs, s.m.grabaArchivo = "/videos/ba-2-00000.mkv", s.m.ahoraMs += 100'000;
    CHECK(s("caras", {{"tapadas", false}}) && s("tapo") && s("nuevo") && s("marcar", {{"desdeSeg", 10}}) && momento()["cuidado"] == true && s.v()["privado"]["tapados"].size() == 1,
          "vaciar la lista sin dejar de grabar no se olvida de lo tapado");
    s.m.grabaDesdeMs = 0, s.m.grabaArchivo.clear(), s.m.ahoraMs += 60'000;
    CHECK(s("nuevo") && s.v()["privado"]["tapados"].empty(), "y otra, sin tapar");
    CHECK(s("marcar") && momento()["cuidado"] == false, "no arrastra lo de la anterior");
}

/// Con los pasos de la Mesa y las llamadas de la ventana, que anota sola dónde está la cámara.
static void probarDeshacer() {
    Sesion s("programa");
    s.m.grabaDesdeMs = s.m.ahoraMs, s.m.grabaArchivo = "/videos/ba-1-00000.mkv";
    Mesa mesa(*s.o, s.d);
    const auto hace = [&](const char* a, const json& x) { return mesa.hacer(a, x, s.m).empty(); };
    const auto privado = [&] { return json(mesa.vista(s.m)["privado"]); };
    const auto vota = [&](const char* quien) {
        return hace("contar", {{"mensajes", {{{"source", "twitch"}, {"author", quien}, {"text", "1"}, {"ms", s.m.ahoraMs}}}}, {"sinDeshacer", true}});
    };
    CHECK(hace("caras", {{"tapadas", true}, {"sinDeshacer", true}}) && hace("votacion", {{"titulo", "¿Otra?"}, {"opciones", "Sí\nNo"}}) && vota("ana"), "votando");
    s.m.ahoraMs += 100'000;
    CHECK(hace("caras", {{"tapadas", false}, {"sinDeshacer", true}}) && hace("marcar", {{"titulo", "El salto"}}), "se marca");
    const std::string id = privado()["momentos"][0]["id"];
    CHECK(hace("momento", {{"id", id}, {"camara", {0.02, 0.71, 0.26, 0.26}}, {"sinDeshacer", true}}) && vota("beto") && vota("caro") && vota("dani") &&
              hace("tapo", {{"sinDeshacer", true}}) && hace("deshacer", json::object()),
          "y se deshace, con votos y una tapada en el medio");
    const json v = privado();
    CHECK(v["momentos"].empty() && v["tapados"].size() == 1 && v["juego"]["total"] == 4, "se va la marca y queda lo demás");

    CHECK(hace("marcar", {{"titulo", "Otro"}, {"atras", 30}}) && hace("momento", {{"id", id}, {"desdeSeg", 95}, {"dura", 10}}), "se le saca el principio");
    int paso = 0;
    for (const json l = privado()["pasos"]; const auto& p : l)
        if (paso == 0 && p["accion"] == "momento") paso = p["id"];
    CHECK(hace("momento", {{"id", id}, {"revisado", true}}) && privado()["momentos"][0]["revisado"] == true, "se mira");
    s.m.deAfuera = true;
    CHECK(paso > 0 && hace("deshacer", {{"paso", paso}}), "y desde afuera se deshace el corte");
    const json k = privado()["momentos"][0];
    CHECK(k["desdeSeg"] == 70 && k["cuidado"] == true && k["revisado"] == false, "vuelve a ser largo: hay que mirarlo de nuevo");
}

/// Lo que encontró la revisión adversarial: cada caso, como se encontró.
static void probarRevision() {
    const std::int64_t S = 1000;
    // Tapado a los 20 s de empezar a grabar: el tramo arranca en 0:00 por el margen hacia atrás, no por un error.
    {
        Sesion s("programa");
        s.m.grabaDesdeMs = s.m.ahoraMs - 20 * S, s.m.grabaArchivo = "/v/ba-1-00000.mkv";
        CHECK(s("tapo") && s.v()["privado"]["tapados"][0]["desdeSeg"] == 0 && s.v()["privado"]["tapados"][0]["hastaSeg"] == 21, "tapado a los 20 s: de 0:00 a 0:21");
        s.m.grabaDesdeMs = s.m.ahoraMs - 600 * S;
        CHECK(s("tapo") && s.v()["privado"]["tapados"][1]["desdeSeg"] == 565 && s.v()["privado"]["tapados"][1]["hastaSeg"] == 601, "a los 10 min: 35 s antes");
    }
    const auto msj = [](const char* de, const char* quien, const char* que, std::int64_t ms, const char* rol = "", const char* cuenta = "") {
        return json{{"source", de}, {"author", quien}, {"text", que}, {"ms", ms}, {"role", rol}, {"cuenta", cuenta}};
    };
    // Un momento que pide «Revisar» no sale en la página: ni pedido, ni porque se publicó antes de taparlo.
    {
        Sesion s("programa");
        s.m.grabaDesdeMs = s.m.ahoraMs - 600 * S, s.m.transmiteDesdeMs = s.m.grabaDesdeMs, s.m.grabaArchivo = "/v/ba-1-00000.mkv";
        CHECK(s("marcar", {{"titulo", "Antes"}, {"publico", true}}) && s.v()["momentos"].size() == 1, "publicado");
        s.m.ahoraMs += 5 * S;
        CHECK(s("tapo") && s.v()["momentos"].empty() && s.v()["privado"]["momentos"][0]["cuidado"] == true, "taparlo lo saca de la página solo");
        const json id = s.v()["privado"]["momentos"][0]["id"];
        CHECK(!s("momento", {{"id", id}, {"publico", true}}) && s.v()["momentos"].empty(), "y no se puede volver a publicar sin mirarlo");
        s.m.deAfuera = true;
        CHECK(!s("momento", {{"id", id}, {"publico", true}}) && s.v()["momentos"].empty(), "tampoco desde el asistente o el teléfono");
        CHECK(s("marcar", {{"publico", true}}) && s.v()["momentos"].empty(), "uno marcado encima de lo tapado nace sin publicar");
        s.m.deAfuera = false;
        CHECK(s("momento", {{"id", id}, {"revisado", true}}) && s("momento", {{"id", id}, {"publico", true}}) && s.v()["momentos"].size() == 1,
              "mirado por una persona, sí");
    }
    // Tapar tarde: sin retardo, lo tapado cubre un recorte entero; y se puede decir que estaba desde antes.
    {
        Sesion s("programa");
        s.m.grabaDesdeMs = s.m.ahoraMs - 600 * S, s.m.grabaArchivo = "/v/ba-1-00000.mkv";
        CHECK(s("marcar"), "marcado");
        s.m.ahoraMs += 30 * S;
        CHECK(s("tapo") && s.v()["privado"]["momentos"][0]["cuidado"] == true, "tapado 30 s después de marcar, el momento pide «Revisar»");
        CHECK(s("marcar", {{"atras", 0}}) && !s("tapado_antes", {{"segundos", 0}}) == false, "otro");
        s.m.ahoraMs += 200 * S;
        CHECK(s("marcar") && s("tapo") && s.v()["privado"]["tapados"].back()["desdeSeg"] == 795 && s("tapado_antes", {{"segundos", 120}}) &&
                  s.v()["privado"]["tapados"].back()["desdeSeg"] == 675,
              "«estaba desde antes» lo corre para atrás");
        Sesion t("programa");
        CHECK(!t("tapado_antes"), "sin nada tapado, no hay qué correr");
    }
    // Repetir un programa: queda lo preparado, no lo que pasó.
    {
        Sesion s("programa");
        const std::int64_t t0 = s.m.ahoraMs;
        s.m.grabaDesdeMs = t0 - 600 * S, s.m.transmiteDesdeMs = t0 - 600 * S, s.m.grabaArchivo = "/v/ba-1-00000.mkv";
        CHECK(s("temas", {{"texto", "A\nB"}}) && s("siguiente") && s("marcar", {{"titulo", "Anoche"}, {"publico", true}}) && s("tapo") &&
                  s("meta", {{"titulo", "Subs"}, {"objetivo", 50}}) && s("colores", {{"acento", "#3df0d0"}}) && s("alertas", {{"web", true}}) &&
                  s("cuenta", {{"minutos", 5}}) && s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}}) &&
                  s("contar", {{"mensajes", {msj("twitch", "Ana", "1", t0)}}}) && s("quitar_juego") && s("sorteo", {{"palabra", "yo"}}) &&
                  s("contar", {{"mensajes", {msj("twitch", "Ana", "yo", t0), json{{"source", "twitch"}, {"author", "Leo"}, {"tipo", "suscripcion"}, {"ms", t0}}}}}),
              "una noche con todo");
        s.m = Momento{};
        CHECK(s("reiniciar", {{"lista", false}}), "repetirlo");
        const json& d = s.d;
        CHECK(d["momentos"].empty() && d["tapados"].empty() && d["avisos"].empty() && d["juego"].is_null() && d["resultados"].empty() && d["cuentaMs"] == 0 &&
                  d["vivoDesdeMs"] == 0,
              "sin momentos, tapados, avisos, juego, resultados, cuenta ni hora del vivo");
        CHECK(d["temas"].size() == 2 && d["temas"][0]["estado"] == "pendiente" && d["meta"]["titulo"] == "Subs" && d["colores"]["acento"] == "#3df0d0" &&
                  d["alertas"]["web"] == true,
              "con los temas, la meta, los colores y las alertas");
        s.m.ahoraMs = t0 + 86'400 * S;
        CHECK(s("contar", {{"mensajes", {msj("twitch", "Beto", "yo", t0 + 86'400 * S)}}}) && s.v()["juego"].is_null() && s.v()["momentos"].empty() && s.v()["gracias"].empty(),
              "al otro día no hay sorteo abierto, ni momentos ni nombres en la página");
    }
    // El vivo que se corta y vuelve: el comienzo no se pisa, y se avisa que hay que revisar los minutos.
    {
        Sesion s("programa");
        const std::int64_t t0 = s.m.ahoraMs;
        s.m.transmiteDesdeMs = t0;
        CHECK(s("temas", {{"texto", "Saludos\nPrimera\nSegunda\nFinal"}}) && s("siguiente"), "empieza");
        s.m.ahoraMs = t0 + 900 * S;
        CHECK(s("siguiente"), "primera");
        s.m.ahoraMs = t0 + 2400 * S;
        CHECK(s("siguiente"), "segunda");
        const json antes = s.v()["privado"]["capitulos"];
        CHECK(antes == "0:00 Saludos\n15:00 Primera\n40:00 Segunda" && s.v()["temas"][1]["vivoSeg"] == 900, "los capítulos");
        s.m.ahoraMs = t0 + 3300 * S, s.m.transmiteDesdeMs = t0 + 2700 * S;
        CHECK(s("siguiente") && s.v()["privado"]["capitulos"].get<std::string>().starts_with(antes.get<std::string>()) && s.v()["privado"]["vivoCortes"].size() == 1,
              "después del corte siguen desde el comienzo, y el corte queda anotado");
        CHECK(s.v()["temas"][1]["vivoSeg"] == -1, "la página no lleva enlaces que pueden mandar a otro lado");
        s.m.transmiteDesdeMs = t0 + 2730 * S;
        CHECK(s("meta", {{"titulo", "x"}}) && s.v()["privado"]["vivoCortes"].size() == 1, "corrido unos segundos (el retardo) no es otro corte");
        s.m.ahoraMs = t0 + 86'400 * S, s.m.transmiteDesdeMs = s.m.ahoraMs;
        CHECK(s("nuevo") && s.v()["privado"]["vivoCortes"].empty(), "otra noche, otro vivo");
    }
    // Cerrar a mano sin límite: lo escrito antes de cerrar que llega después cuenta.
    {
        Sesion s("programa");
        const std::int64_t t0 = s.m.ahoraMs;
        s.m.transmiteDesdeMs = t0 - 60 * S;
        CHECK(s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}}), "sin límite");
        s.m.ahoraMs = t0 + 30 * S;
        CHECK(s("contar", {{"mensajes", {msj("twitch", "u1", "1", t0 + 29 * S)}}}) && s("cerrar_juego") && s.v()["juego"]["estado"] == "cerrado", "cerrar");
        s.m.ahoraMs = t0 + 33 * S;
        CHECK(s("contar", {{"mensajes", {msj("twitch", "u2", "2", t0 + 29 * S), msj("youtube", "u3", "2", t0 + 28 * S)}}}) && s.v()["juego"]["total"] == 3 &&
                  s.v()["juego"]["llegan"] > 0,
              "los votos escritos antes de cerrar que llegan después cuentan, y la pantalla dice que se esperan");
        s.m.ahoraMs = t0 + 80 * S;
        CHECK(s("contar", {{"mensajes", {msj("twitch", "u4", "1", t0 + 79 * S)}}}) && s.v()["juego"]["total"] == 3 && s.v()["juego"]["llegan"] == 0, "lo de después, no");
    }
    // El reloj de la computadora corrido: se corrige con los mensajes.
    for (const int corrido : {-180, -10, 10, 180}) {
        Sesion s("programa");
        const std::int64_t t0 = s.m.ahoraMs;
        CHECK(s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}, {"segundos", 60}}), "abrir");
        for (int i = 1; i < 60; ++i) {
            s.m.ahoraMs = t0 + i * S;
            s("contar", {{"mensajes", {msj("twitch", ("u" + std::to_string(i)).c_str(), "1", t0 + (i - corrido) * S)}}});
        }
        CHECK(s.v()["juego"]["total"] == 59, "con el reloj corrido se cuentan todos");
        CHECK((std::abs(corrido) > 30) == (s.v()["privado"]["relojS"] != 0), "un reloj muy corrido se dice");
    }
    // Qué es un voto: solo el número (con signos), «voto 2» o la opción entera.
    {
        Sesion s("programa");
        CHECK(s("votacion", {{"titulo", "x"}, {"opciones", "Terror\nCarreras\nFútbol"}}), "abrir");
        int n = 0;
        for (const char* t : {"3 horas jugando ya jaja", "1 pregunta: qué micrófono usás?", "2 kills lleva"})
            CHECK(s("contar", {{"mensajes", {msj("twitch", ("no" + std::to_string(++n)).c_str(), t, 0)}}}) && s.v()["juego"]["total"] == 0, t);
        for (const char* t : {"1.", "1!", "1️⃣", "voto 2", "¡Fútbol!"})
            CHECK(s("contar", {{"mensajes", {msj("twitch", ("si" + std::to_string(++n)).c_str(), t, 0)}}}) && s.v()["juego"]["total"] == n - 3, t);
        CHECK(s.v()["juego"]["opciones"][0]["votos"] == 3 && s.v()["juego"]["opciones"][1]["votos"] == 1 && s.v()["juego"]["opciones"][2]["votos"] == 1, "cada uno a la suya");
        CHECK(s("votacion", {{"titulo", "¿Cuántas?"}, {"opciones", "3\n5\n1"}, {"confirmar", true}}) && s("contar", {{"mensajes", {msj("twitch", "a", "1", 0), msj("twitch", "b", "3", 0)}}}) &&
                  s.v()["juego"]["opciones"][0]["votos"] == 1 && s.v()["juego"]["opciones"][2]["votos"] == 1,
              "con opciones que son números, el número es el lugar, como lo muestra la pantalla");
    }
    // El sorteo: quién entra.
    {
        Sesion s("programa");
        CHECK(s("sorteo", {{"palabra", "yo quiero"}, {"solo_miembros", true}}) &&
                  s("contar", {{"mensajes", {msj("twitch", "Mod", "yo quiero", 0, "moderator"), msj("twitch", "Nadie", "yo quiero", 0), msj("twitch", "Sub", "Yo quiero!", 0, "member")}}}) &&
                  s.v()["privado"]["anotados"].size() == 2,
              "«solo suscriptores, miembros y moderadores»");
        CHECK(s("sorteo", {{"palabra", "yo quiero"}, {"confirmar", true}}) &&
                  s("contar", {{"mensajes", {msj("room", "Produccion", "para participar escriban yo quiero", 0, "", "host"), msj("room", "Produccion", "yo quiero", 0, "", "host"),
                                             msj("twitch", "Nightbot", "yo quiero", 0, "moderator"), msj("twitch", "Hater", "yo no lo quiero, yo quiero que cierres", 0),
                                             msj("twitch", "Yo", "yo quiero", 0, "owner"), msj("youtube", "Ana", "yo quiero", 0)}}}) &&
                  s.v()["privado"]["anotados"].size() == 1 && s.v()["privado"]["anotados"][0]["nombre"] == "Ana",
              "ni la producción, ni quien transmite, ni un bot, ni quien solo la nombra");
    }
    // Lo que se pierde se confirma.
    {
        Sesion s("programa");
        s.m.grabaDesdeMs = s.m.ahoraMs - 600 * S;
        CHECK(s("sorteo", {{"palabra", "yo"}}) && s("contar", {{"mensajes", {msj("twitch", "Ana", "yo", 0)}}}), "un sorteo con gente");
        CHECK(!s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}}) && !s("sorteo", {{"palabra", "otra"}}) && !s("quitar_juego") && s.v()["juego"]["total"] == 1,
              "reemplazarlo o sacarlo sin ganador pide confirmarlo");
        CHECK(s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}, {"confirmar", true}}), "confirmado, sí");
        CHECK(s("marcar") && s("marcar", {{"titulo", "otro"}}), "dos momentos");
        s.m.deAfuera = true;
        CHECK(!s("borrar_momentos") && !s("nuevo") && s.v()["privado"]["momentos"].size() == 2, "desde afuera, borrar vuelve con una pregunta");
        CHECK(s("borrar_momentos", {{"confirmar", true}}) && s.v()["privado"]["momentos"].empty(), "y con la respuesta, se hace");
        s.m.deAfuera = false;
    }
    // Los nombres de las alertas: con un enlace o una palabra elegida no salen; borrar o silenciar las saca.
    {
        Sesion s("programa");
        const auto llega = [&s](const char* quien, const char* dijo = "") {
            return s("contar", {{"mensajes", {json{{"source", "youtube"}, {"author", quien}, {"text", dijo}, {"tipo", "superchat"}, {"ms", s.m.ahoraMs}}}}});
        };
        const auto enPantalla = [&s] { return s.v()["privado"]["alerta"]; };
        CHECK(s("alertas", {{"web", true}, {"palabras", "tonto, feo"}}) && llega("Juan Tonto") && enPantalla().is_null() && s.v()["gracias"].empty() &&
                  s.v()["privado"]["avisos"][0]["filtrado"] == true,
              "una palabra elegida en el nombre: queda solo en la lista");
        CHECK(llega("Pepe", "entren a www.estafa.com") && enPantalla().is_null() && llega("ganá-plata.gg") && enPantalla().is_null(), "con un enlace, tampoco");
        CHECK(llega("Ana", "gracias!") && enPantalla()["nombre"] == "Ana" && s.v()["gracias"].size() == 1, "las demás salen");
        CHECK(s("sacar_de", {{"fuente", "youtube"}, {"nombre", "Ana"}, {"texto", "gracias!"}}) && enPantalla().is_null() && s.v()["gracias"].empty(),
              "borrar el mensaje en el chat saca su alerta");
        s.m.ahoraMs += 10 * S;
        CHECK(s("sacar_de", {{"fuente", "youtube"}, {"nombre", "Lu"}, {"minutos", 10}}) && llega("Lu") && enPantalla().is_null(), "silenciada, lo que manda en ese rato no sale");
        s.m.ahoraMs += 11 * 60 * S;
        CHECK(llega("Lu") && enPantalla()["nombre"] == "Lu", "pasado el rato, sí");
    }
    // Una mención que cruza dos grabaciones: quedan los dos pedazos.
    {
        Sesion s("programa");
        const std::int64_t t0 = s.m.ahoraMs;
        s.m.grabaDesdeMs = t0, s.m.grabaArchivo = "/v/ba-1798000000-00000.mkv";
        CHECK(s("temas", {{"texto", "$ Marca\nB"}}) && s("siguiente"), "empieza la mención");
        s.m.ahoraMs = t0 + 90 * S, s.m.grabaDesdeMs = t0 + 80 * S, s.m.grabaArchivo = "/v/ba-1798000080-00000.mkv";
        CHECK(s("siguiente"), "y termina en otra grabación");
        const json l = s.v()["privado"]["momentos"];
        CHECK(l.size() == 2 && l[0]["archivo"] == "/v/ba-1798000000-00000.mkv" && l[0]["desdeSeg"] == 0 && l[0]["dura"] == 80 && l[1]["archivo"] == "/v/ba-1798000080-00000.mkv" &&
                  l[1]["desdeSeg"] == 0 && l[1]["dura"] == 10 && l[0]["titulo"] == "Marca (1 de 2)",
              "cada pedazo en su grabación");
        Sesion t("programa");
        t.m.grabaDesdeMs = 0;
        CHECK(t("temas", {{"texto", "$ Marca\nB"}}) && t("siguiente"), "empieza sin grabar");
        t.m.ahoraMs += 60 * S, t.m.grabaDesdeMs = t.m.ahoraMs - 20 * S, t.m.grabaArchivo = "/v/ba-2-00000.mkv";
        CHECK(t("siguiente") && t.v()["privado"]["momentos"][0]["incompleta"] == true && t.v()["privado"]["momentos"][0]["dura"] == 20, "la que empezó sin grabar dice que está incompleta");
    }
    // La charla que no vota ni se anota no se le pasa al programa: con miles de anotados, cada tanda cuesta.
    {
        Sesion s("programa");
        const auto uno = [](const char* quien, const char* que, const char* tipo = "") { return json::array({json{{"source", "twitch"}, {"author", quien}, {"text", que}, {"tipo", tipo}}}); };
        CHECK(!chat::importa(s.d, uno("a", "hola")) && chat::importa(s.d, uno("a", "", "suscripcion")), "sin juego, solo los avisos");
        CHECK(s("sorteo", {{"palabra", "yo"}}) && !chat::importa(s.d, uno("a", "jaja")) && chat::importa(s.d, uno("a", "yo")) &&
                  s("contar", {{"mensajes", uno("a", "yo")}}) && !chat::importa(s.d, uno("a", "yo")),
              "en un sorteo, quien escribe la palabra y todavía no está");
        CHECK(s("votacion", {{"titulo", "x"}, {"opciones", "a\nb"}, {"confirmar", true}}) && chat::importa(s.d, uno("b", "2")) && !chat::importa(s.d, uno("b", "2 kills")), "en una votación, los votos");
    }
    // Muchas suscripciones juntas: la lista dice cuántas más hubo.
    {
        Sesion s("programa");
        json l = json::array();
        for (int i = 0; i < 200; ++i) l.push_back(json{{"source", "twitch"}, {"author", "S" + std::to_string(i)}, {"tipo", "suscripcion"}, {"ms", s.m.ahoraMs + i}});
        CHECK(s("contar", {{"mensajes", l}}) && s.v()["privado"]["avisos"].size() == 100 && s.v()["privado"]["avisosFuera"] == 100, "«y 100 más»");
    }
}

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
                 {"youtube", "tato", "2."}, {"youtube", "Santi", "7"}, {"twitch", "kiwi", "hola 3"}, {"youtube", "Lu", "2 dale"}}), "contar");
    json j = s.v()["juego"];
    CHECK(j["total"] == 4 && j["opciones"][0]["votos"] == 2 && j["opciones"][1]["votos"] == 2 && j["opciones"][1]["parte"] == 50,
          "el número con signos, o el nombre sin acento; «20», «7», «hola 3» y «2 dale» no votan");
    {
        // La sala: la marca del teléfono dura entre entradas; con cada_entrada, cuenta cada vez.
        const auto sala = [&s](const char* marca, const char* entrada) {
            return s("contar", {{"mensajes", {{{"source", "sala"}, {"author", "Ana"}, {"cuenta", marca}, {"entrada", entrada}, {"text", "2"}}}}, {"sinDeshacer", true}});
        };
        const json antes = s.v()["juego"];
        CHECK(sala("m:t1", "p1") && sala("m:t1", "p2") && s.v()["juego"]["total"] == antes["total"].get<int>() + 1,
              "salir y volver a entrar a la sala no suma otro voto");
    }
    CHECK(j["aproximado"] == true, "sin el número de la cuenta se cuenta por nombre, y se dice que es aproximado");
    CHECK(dicen({{"twitch", "tato", "3"}}) && s.v()["juego"]["total"] == 5 && s.v()["juego"]["opciones"][2]["votos"] == 1, "votar de nuevo cambia el voto");
    CHECK(publico(s.v()).dump().find("tato") == std::string::npos, "quién votó qué no sale");
    s.m.ahoraMs += 61'000;
    CHECK(s.v()["juego"]["estado"] == "cerrado" && dicen({{"twitch", "tarde", "1"}}) && s.v()["juego"]["total"] == 5, "al terminar el tiempo se cierra solo");
    CHECK(s.v()["juego"]["opciones"][1]["gana"] == true && s.v()["juego"]["opciones"][0]["gana"] == false, "la que más votos tiene");
    CHECK(s("colores", {{"acento", "#3df0d0"}, {"redondeo", 4}}) && s.rotulo("votacion")["acento"] == "#3df0d0" && s.rotulo("meta")["redondeo"] == 4,
          "los gráficos siguen los colores elegidos");

    CHECK(!s("sorteo") && s("sorteo", {{"palabra", "Yo quiero"}, {"titulo", "Una remera"}}) &&
              dicen({{"twitch", "tato", "yo quiero!"}, {"twitch", "tato", "YO QUIERO"}, {"youtube", "Vale", "¡Yo quiero!"}, {"twitch", "kiwi", "yo no"},
                    {"twitch", "Hater", "yo no lo quiero, yo quiero que cierres"}, {"twitch", "Nightbot", "Yo quiero"}}) &&
              s("contar", {{"mensajes", {{{"source", "room"}, {"author", "Produccion"}, {"cuenta", "host"}, {"text", "yo quiero"}}}}, {"sinDeshacer", true}}),
          "el sorteo");
    CHECK(s.v()["juego"]["total"] == 2 && s.v()["privado"]["resultados"][0]["titulo"] == "¿Qué jugamos?" &&
              s.v()["privado"]["resultados"][0]["opciones"].size() == 3,
          "se anota una vez, y cómo salió la votación de antes queda guardado");
    s.m.azar = 7;
    CHECK(!s("sortear") && s("cerrar_juego") && s.v()["juego"]["estado"] == "cerrado" && s.v()["juego"]["llegan"] == 15 && !s("sortear"),
          "no se sortea con la lista abierta, ni hasta que lleguen los últimos");
    s.m.ahoraMs += 16'000;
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
    CHECK(s("cerrar_juego"), "cerrar la lista");
    s.m.ahoraMs += 16'000;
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
    CHECK(s("tapo") && s.v()["privado"]["tapados"][0] == json({{"desdeSeg", 597}, {"hastaSeg", 616}, {"archivo", "/videos/ba-9-00000.mkv"}, {"suelto", false}}), "tapar queda anotado");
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
    probarCaras();
    probarDeshacer();
    probarRevision();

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

    // La grabación se parte cada tanto: lo tapado al final de un tramo cae en un momento del siguiente.
    CHECK(s("nuevo"), "otra noche");
    s.m.grabaDesdeMs = s.m.ahoraMs, s.m.grabaArchivo = "/videos/ba-9-00000.mkv";
    s.m.ahoraMs += 895'000;
    CHECK(s("tapo") && s.v()["privado"]["tapados"][0]["suelto"] == true, "tapado a los 14:55");
    s.m.ahoraMs += 15'000, s.m.grabaArchivo = "/videos/ba-9-00001.mkv";
    CHECK(s("marcar") && s.v()["privado"]["momentos"][0]["cuidado"] == true && s.v()["privado"]["tapados"][0]["suelto"] == false, "y marcado a los 15:10");
    s.m.ahoraMs += 10'000, s.m.grabaArchivo = "/videos/ba-10-00001.mkv";
    CHECK(s("marcar") && s.v()["privado"]["momentos"][1]["cuidado"] == false, "en otra grabación, no");
    s.m.ahoraMs += 60'000;
    CHECK(s("tapo") && s.v()["privado"]["tapados"][1]["suelto"] == true, "el que no pisa ningún momento se avisa aparte");

    // Deshacer lo que se quitó, como lo pide la ventana: vuelve eso y nada más.
    Mesa mesa(*s.o, s.d);
    const auto haz = [&](const char* accion, const json& a = json::object()) { return mesa.hacer(accion, a, s.m).empty(); };
    const auto deshacer = [&](const char* accion) {
        const json v = mesa.vista(s.m);
        for (const auto& p : v["privado"]["pasos"])
            if (p["accion"] == accion) return haz("deshacer", {{"paso", p["id"]}});
        return false;
    };
    const auto votan = [&](const char* quien) {
        return haz("contar", {{"mensajes", {{{"source", "twitch"}, {"author", quien}, {"text", "1"}}}}, {"sinDeshacer", true}});
    };
    CHECK(haz("votacion", {{"titulo", "¿Otra?"}, {"opciones", "Sí\nNo"}}) && votan("a") && haz("quitar", {{"id", "k1"}}) && votan("b") && votan("c") &&
              haz("tapo", {{"sinDeshacer", true}}) && deshacer("quitar"),
          "quitar un momento y arrepentirse");
    CHECK(mesa.vista(s.m)["juego"]["total"] == 3 && mesa.vista(s.m)["privado"]["tapados"].size() == 3 && mesa.vista(s.m)["privado"]["momentos"].size() == 2 &&
              mesa.vista(s.m)["privado"]["momentos"][0]["id"] == "k1",
          "los votos y lo tapado mientras tanto quedan");
    CHECK(votan("d") && mesa.vista(s.m)["juego"]["total"] == 4 && mesa.vista(s.m)["juego"]["estado"] == "abierto", "y la votación sigue abierta y contando");
    CHECK(haz("nuevo") && mesa.vista(s.m)["juego"].is_null() && deshacer("nuevo") && mesa.vista(s.m)["privado"]["momentos"].size() == 2 &&
              mesa.vista(s.m)["juego"]["total"] == 4,
          "«Otra noche» sin querer");

    // Las alertas: se ven de a una, suman a la meta y no necesitan nada abierto.
    const auto llega = [&s](const char* tipo, const char* quien, int cantidad, const char* monto = "") {
        return s("contar", {{"mensajes", {{{"source", "twitch"}, {"author", quien}, {"text", "hola"}, {"tipo", tipo}, {"cantidad", cantidad}, {"monto", monto}}}}, {"sinDeshacer", true}});
    };
    const auto enPantalla = [&s]() { const json r = s.rotulo("alerta"); return r.is_null() ? json() : json::parse(r["datos"].get<std::string>()); };
    const int van = s.v()["meta"]["van"].get<int>();
    CHECK(enPantalla().is_null() && llega("mensaje", "tato", 1) && s.v()["privado"]["avisos"].empty() && llega("regalo", "Mora", 5) && llega("raid", "Lu", 80) &&
              llega("suscripcion", "Kiwi", 14) && llega("superchat", "Vale", 1, "$ 5,00"),
          "llegan juntas");
    CHECK(enPantalla()["nombre"] == "Mora" && enPantalla()["cantidad"] == 5 && s.v()["meta"]["van"] == van + 6, "la primera; el regalo suma cinco, la suscripción una y el raid nada");
    s.m.ahoraMs += 8'000;
    CHECK(enPantalla().is_null(), "un hueco");
    s.m.ahoraMs += 1'000;
    CHECK(enPantalla()["nombre"] == "Lu", "y la que sigue");
    CHECK(s.v()["gracias"].empty() && s("alertas", {{"web", true}}) && s.v()["gracias"].size() == 4 && publico(s.v()).dump().find("5,00") == std::string::npos,
          "en la página, solo si se elige y sin la plata");
    CHECK(s("quitar_aviso", {{"id", s.v()["privado"]["avisos"][1]["id"]}}) && enPantalla().is_null() && s.v()["gracias"].size() == 3, "sacar a alguien lo saca también de la pantalla");
    s.m.ahoraMs += 120'000;
    CHECK(s("probar_alerta", {{"tipo", "regalo"}, {"cantidad", 3}}) && enPantalla()["prueba"] == true && s.v()["meta"]["van"] == van + 9 && s.v()["gracias"].size() == 3, "una de prueba");
    s.m.ahoraMs += 8'000;
    CHECK(enPantalla().is_null() && s.v()["meta"]["van"] == van + 6, "la meta vuelve a lo que era");
    const auto deAntes = [&s](std::int64_t ms) {
        return s("contar", {{"mensajes", {{{"source", "twitch"}, {"author", "Leo"}, {"text", ""}, {"tipo", "suscripcion"}, {"cantidad", 0}, {"ms", ms}}}}, {"sinDeshacer", true}});
    };
    const std::int64_t hoy = s.m.ahoraMs;
    CHECK(deAntes(hoy) && deAntes(hoy) && deAntes(hoy - 3'600'000) && s.v()["meta"]["van"] == van + 7, "al reconectar llega de nuevo: cuenta una vez");
    CHECK(s("alertas", {{"pantalla", false}, {"meta", false}}) && llega("suscripcion", "Ana", 1) && enPantalla().is_null() && s.v()["meta"]["van"] == van + 7 && s("meta", {{"titulo", "Subs"}, {"van", 3}}),
          "apagadas");
    s.m.grabaDesdeMs = 0;

    CHECK(s("nuevo") && s.v()["privado"]["momentos"].empty() && s.v()["temas"][0]["estado"] == "pendiente" &&
              s.v()["meta"]["van"] == 3 && s.v()["privado"]["capitulos"] == "",
          "otra noche: los temas de nuevo, sin momentos y con la misma meta");
    return fin();
}
