// test_oficio_clase.cpp — un caso de verdad de oficio/Clase.cpp
#include "OficioPrueba.hpp"

#include <set>

int main() {
    Sesion s("clase");
    CHECK(s("momentos", {{"texto", "Repaso; 5\nLa célula; 20\nPráctica; 15"}}) && s("siguiente"),
          "el plan arranca");
    s.m.ahoraMs += 3 * 60000;
    CHECK(s.v()["privado"]["faltanMinutos"] == 37, "faltan 37 de los 40");
    CHECK(s("consigna", {{"titulo", "Dibujar una célula"}, {"minutos", 5}}) &&
              s.v()["consigna"]["hastaMs"] == s.m.ahoraMs + 300000,
          "la consigna con su reloj");
    CHECK(s("alumnos", {{"nombres", {"Ana", "Beto", "Caro"}}}), "alumnos");
    std::set<std::string> salieron;
    for (unsigned i = 0; i < 3; ++i)
        s.m.azar = i * 7 + 1, s("sortear"), salieron.insert(s.d["sorteado"]);
    CHECK(salieron.size() == 3, "salen los tres antes de repetir");
    const std::string ultimo = s.d["sorteado"];
    CHECK(s("sortear") && s.d["sorteado"] != ultimo, "y no el mismo dos veces seguidas");

    // La ventana copia el guion y anota en qué minuto del video quedó cada tema.
    Sesion g("clase");
    const json plan = {{{"clave", "a"}, {"titulo", "Repaso"}, {"minutos", 5}},
                       {{"clave", "b"}, {"titulo", "La célula"}, {"minutos", 20}},
                       {{"clave", "c"}, {"titulo", "Práctica"}, {"minutos", 15}}};
    const json docs = {{{"id", "guia"}, {"secciones", {"b"}}},
                       {{"id", "suelta"}, {"secciones", json::array()}}};
    auto va = [&](int i) { return g("seguir", {{"momentos", plan}, {"actual", i}, {"documentos", docs}}); };
    CHECK(g("material", {{"titulo", "Video"}, {"enlace", "https://ejemplo.org"}}) && va(-1), "sin empezar");
    CHECK(g.v()["momentos"].size() == 3 && g.v()["momentos"][0]["videoSeg"].is_null(), "todavía sin video");
    CHECK(g.v()["materiales"].size() == 2 && g.v()["materiales"][1]["momento"] == g.v()["momentos"][1]["id"],
          "la guía va con su tema y lo cargado a mano sigue");
    CHECK(va(0) && g.v()["momentos"][0]["videoSeg"].is_null(), "arranca antes que la grabación");
    g.m.ahoraMs += 2000, g.m.grabaDesdeMs = g.m.ahoraMs, g.m.grabaArchivo = "C:\\Videos\\clase.mp4";
    CHECK(va(0) && g.v()["momentos"][0]["videoSeg"] == 0, "al empezar a grabar, el primero queda en 0:00");
    g.m.ahoraMs += 312000;
    CHECK(va(1) && g.v()["momentos"][1]["videoSeg"] == 312 && g.v()["momentos"][0]["estado"] == "hecho",
          "el segundo tema, a los 5:12");
    CHECK(g.v()["momentos"][1]["vivoSeg"].is_null(), "sin transmitir, no hay minuto del vivo");
    g.m.ahoraMs += 60000;
    g.m.transmiteDesdeMs = g.m.ahoraMs - 90000;
    CHECK(va(1) && va(2) && va(1) && g.v()["momentos"][1]["videoSeg"] == 312,
          "al volver, vale la primera vez");
    CHECK(g.v()["privado"]["temas"] == "0:00 Repaso\n5:12 La célula\n6:12 Práctica\n", "los capítulos");
    const json c = g.v()["privado"]["cortes"];
    CHECK(c.size() == 3 && c[0]["hastaSeg"] == 312 && c[1]["desdeSeg"] == 312 && c[1]["hastaSeg"] == 372 && c[2]["hastaSeg"] == 0,
          "cada tema va hasta que empieza el que sigue, y el último hasta el final");
    CHECK(c[1]["archivo"] == "C:\\Videos\\clase.mp4", "el archivo entero, para separarlo");
    CHECK(publico(g.v()).dump().find("Videos") == std::string::npos, "la carpeta no sale en la página");
    CHECK(g.v()["privado"]["tiempos"]["m1"]["video"] == "clase.mp4", "de qué video, sin la carpeta");
    CHECK(g.v()["momentos"][2]["vivoSeg"] == 90 && g.v()["momentos"][2]["videoSeg"] == 372,
          "el vivo empezó después que la grabación: cada uno con su minuto");
    Sesion dos = g; // se cortó y se volvió a grabar
    dos.m.grabaDesdeMs = dos.m.ahoraMs += 60000, dos.m.grabaArchivo = "otra.mp4";
    json largo = plan;
    largo.push_back({{"clave", "d"}, {"titulo", "Cierre"}, {"minutos", 5}});
    CHECK(dos("seguir", {{"momentos", largo}, {"actual", 3}}) &&
              dos.v()["momentos"][0]["videoSeg"].is_null() && dos.v()["momentos"][3]["videoSeg"] == 0,
          "con dos videos, solo los minutos del último");
    CHECK(dos.v()["privado"]["cortes"].size() == 4 && dos.v()["privado"]["cortes"][2]["hastaSeg"] == 0 &&
              dos.v()["privado"]["cortes"][3]["archivo"] == "otra.mp4",
          "y se separa cada tema de su video");
    CHECK(va(-1) && g.v()["momentos"][1]["estado"] == "hecho", "terminó");
    CHECK(g("tarea", {{"titulo", "Leer"}, {"entrega", "2026-11-02"}}) &&
              g("alumnos", {{"nombres", {"Ana"}}}) && g("sortear") && g("reiniciar"),
          "para otro curso");
    CHECK(publico(g.v())["tareas"].size() == 1 && g.d["alumnos"].empty() && g.d["sorteado"] == "" &&
              g.v()["momentos"][1]["videoSeg"].is_null() && g.v()["privado"]["temas"] == "" &&
              g.v()["privado"]["cortes"].empty(),
          "queda la tarea; no pasan los alumnos ni el video del otro curso");
    CHECK(publico(g.v()).dump().find("Ana") == std::string::npos, "ningún alumno en lo público");
    CHECK(g.v()["privado"]["permisoGrabar"] == false && g("permiso_grabar", {{"si", true}}) && g.v()["privado"]["permisoGrabar"] == true && g.v()["privado"]["permiso"] == false,
          "saber que se graba no es autorizar que salga en vivo");
    CHECK(g("video_tapado", {{"si", true}}) && g.v()["privado"]["videoTapado"] == false, "tapar a mitad de la grabación no la vuelve tapada");
    CHECK(g("video_tapado", {{"si", true}, {"empieza", true}}) && g.v()["privado"]["videoTapado"] == true, "tapado desde que empezó");
    CHECK(g("video_tapado", {{"si", false}}) && g("video_tapado", {{"si", true}}) && g.v()["privado"]["videoTapado"] == false,
          "si se destapó un momento, ya no");

    // Volver a dar la misma clase (la ventana manda lo mismo que acá): el curso sigue igual.
    Sesion k("clase");
    CHECK(k("alumnos", {{"nombres", {"Lucía Pérez", "Tomás Díaz"}}}) && k("sortear") && k("solo_voz", {{"alumno", "Lucía Pérez"}}) &&
              k("quien_es", {{"nombre", "lu_2013"}, {"alumno", "Lucía Pérez"}}) && k("permiso_grabar") && k("permiso"),
          "el curso con sus marcas y sus permisos");
    CHECK(!k("reiniciar", {{"conLista", true}}) && k.d["soloVoz"].size() == 1 && k.error.find("conLista") != std::string::npos,
          "una clave que no conoce no borra en silencio: lo dice y no cambia nada");
    CHECK(k("otra_vez", {{"sinDeshacer", true}}) && k.d["soloVoz"] == json{"Lucía Pérez"} &&
              k.d["alias"]["lu_2013"] == "Lucía Pérez" && k.d["permisoGrabar"] == true && k.d["permiso"] == true &&
              k.d["alumnos"].size() == 2 && !k.d["alumnos"][0]["paso"].get<bool>() && !k.d["alumnos"][1]["paso"].get<bool>(),
          "la misma clase otra vez: siguen las marcas, los nombres reconocidos y los permisos");
    CHECK(k("reiniciar", {{"lista", true}}) && k.d["soloVoz"].size() == 1 && k.d["permisoGrabar"] == true && k.d["permiso"] == false,
          "la próxima del mismo curso: el permiso de salir en vivo, que es de «esta clase», se vuelve a confirmar");

    // Lo que decide el docente no lo puede hacer el asistente ni un teléfono.
    Sesion f = k;
    f.m.deAfuera = true;
    CHECK(!f("permiso") && f.d["permiso"] == false && !f("permiso_grabar", {{"si", true}}), "dar permisos, no");
    CHECK(f("permiso_grabar", {{"si", false}}) && f.d["permisoGrabar"] == false, "quitarlos, sí");
    CHECK(!f("solo_voz", {{"alumno", "Lucía Pérez"}, {"si", false}}) && f.d["soloVoz"].size() == 1, "volver a mostrar a alguien, no");
    CHECK(f("solo_voz", {{"alumno", "Tomás Díaz"}}) && f.d["soloVoz"].size() == 2, "marcar, sí");
    CHECK(!f("quien_es", {{"nombre", "iPhone"}, {"alumno", ""}}) && f("quien_es", {{"nombre", "tomi"}, {"alumno", "Tomás Díaz"}}),
          "decir que alguien no es un alumno, no; decir quién es, sí");
    CHECK(!f("reiniciar") && f.d["soloVoz"].size() == 2, "reiniciar para otro curso, no");
    {
        Mesa mesa(*buscar("clase"), k.d);
        Momento yo = k.m, afuera = k.m;
        afuera.deAfuera = true;
        mesa.hacer("permiso_grabar", {{"si", false}}, yo);
        CHECK(!mesa.hacer("deshacer", json::object(), afuera).empty() && mesa.datos()["permisoGrabar"] == false,
              "y «deshacer» no se los devuelve");
    }

    // El ensayo y la clase el mismo día: valen los minutos de la grabación nueva.
    Sesion e("clase");
    const auto vaE = [&](int i) { return e("seguir", {{"momentos", plan}, {"actual", i}}); };
    e.m.grabaDesdeMs = e.m.ahoraMs, e.m.grabaArchivo = "ensayo.mp4";
    CHECK(vaE(0) && (e.m.ahoraMs += 20000, vaE(1)) && (e.m.ahoraMs += 20000, vaE(-1)), "el ensayo");
    e.m.ahoraMs += 3600000, e.m.grabaDesdeMs = e.m.ahoraMs, e.m.grabaArchivo = "clase.mp4";
    CHECK(vaE(0) && (e.m.ahoraMs += 600000, vaE(1)) && (e.m.ahoraMs += 30000, vaE(0)) && (e.m.ahoraMs += 30000, vaE(1)),
          "la clase, una hora después, volviendo una vez al primer tema");
    const json ce = e.v()["privado"]["cortes"];
    CHECK(ce.size() == 2 && ce[0]["archivo"] == "clase.mp4" && ce[1]["archivo"] == "clase.mp4" && ce[1]["desdeSeg"] == 600,
          "los cortes son de la clase, y volver a un tema en la misma grabación conserva la primera vez");

    // Dos grabaciones: cada video dice si tiene las caras tapadas.
    Sesion t("clase");
    const auto vaT = [&](int i) { return t("seguir", {{"momentos", plan}, {"actual", i}}); };
    t.m.grabaDesdeMs = t.m.ahoraMs, t.m.grabaArchivo = "parte1.mp4";
    CHECK(t("video_tapado", {{"si", false}, {"empieza", true}}) && vaT(0), "la primera, con caras");
    t.m.ahoraMs += 60000, t.m.grabaDesdeMs = t.m.ahoraMs, t.m.grabaArchivo = "parte2.mp4";
    CHECK(t("video_tapado", {{"si", true}, {"empieza", true}}) && vaT(1), "la segunda, tapada");
    const json ct = t.v()["privado"]["cortes"];
    CHECK(ct.size() == 2 && ct[0]["tapado"] == false && ct[1]["tapado"] == true, "cada corte, lo de su video");
    return fin();
}
