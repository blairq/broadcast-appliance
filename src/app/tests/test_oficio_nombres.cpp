// ============================================================================
// src/app/tests/test_oficio_nombres.cpp — los nombres de un acto
//
//   1. Leer una planilla: columnas, «Apellido, Nombre», «PÉREZ Juan», títulos de grupo.
//   2. Los avisos proponen y no tocan nada.
//   3. Volver a pegar conserva lo de quien ya estaba.
//   4. Llamar, faltar, llegar tarde, apretar de más.
//   5. El locutor lee lo mismo que se ve.
//   6. El minuto de cada uno, corregido contra el video publicado.
//   7. Lo público: nada sin permiso, y nunca que alguien faltó.
//   8. El ensayo no deja rastro.
// ============================================================================
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "oficio/Nombres.hpp"
#include "oficio/Oficio.hpp"

using namespace ba::app::oficio;
using llamado::leer;

namespace {

int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (false)

struct Resultado {
    std::string error;
    json rotulos;
};
/// Una acción como la hace el programa: aplica, y lo que cambia en la imagen y en el atril.
Resultado hacer(json& d, const std::string& accion, const json& a = json::object(),
                std::array<std::int64_t, 3> t = {}, bool puede = true) {
    static const Oficio o = nombres();
    Momento m;
    m.ahoraMs = t[0], m.grabaDesdeMs = t[1], m.transmiteDesdeMs = t[2];
    Resultado r;
    r.error = ba::app::oficio::hacer(o, d, accion, a, m);
    if (puede && !r.error.empty())
        std::printf("FALLO: %s: %s\n", accion.c_str(), r.error.c_str()), ++g_fallos;
    r.rotulos = o.rotulos(o.vista(d, m));
    return r;
}
bool niega(json& d, const std::string& accion, const json& a = json::object()) {
    return !hacer(d, accion, a, {}, false).error.empty();
}
json vacio() { return nombres().vacio(); }
json vista(const json& d) { return nombres().vista(d, {})["privado"]; }
json afuera(const json& d) { return publico(nombres().vista(d, {})); }
std::string lectura(const json& d) { return vista(d)["lectura"]; }
std::string archivo(const json& d, const char* cual) {
    const json a = nombres().archivo(d, cual, {});
    return a.is_null() ? "" : a["texto"].get<std::string>();
}
std::string id(const json& d, const std::string& nombre) {
    for (const json& g : d["grupos"])
        for (const json& p : g["personas"])
            if (p["nombre"] == nombre) return p["id"];
    return {};
}
json quien(const json& d, const std::string& nombre) {
    const json v = vista(d);
    for (const json& g : v["grupos"])
        for (const json& p : g["personas"])
            if (p["nombre"] == nombre) return p;
    return nullptr;
}
bool avisa(const json& p, const std::string& tipo) {
    for (const json& a : p["avisos"])
        if (a["tipo"] == tipo) return true;
    return false;
}
json rotulo(const Resultado& r, const char* que) {
    for (const json& e : r.rotulos)
        if (e.contains(que)) return e[que];
    return "";
}
json tresSinDato() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "6.º A:\nAna Paz\nBruno Sosa\n6.º B:\nCarla Ruiz"}});
    return d;
}
/// Los tres, y la escuela ya dijo que autorizaron.
json tres() {
    json d = tresSinDato();
    hacer(d, "opciones", {{"sinDato", "si"}});
    return d;
}

void leer_planillas() {
    auto l = leer("Nº\tApellido\tNombre\tCurso\tDistinción\n1\tNúñez Paz\tJuan Martín\t6.º "
                  "A\tAbanderado\n2\tO'Connor\tLucía\t6.º B\t");
    CHECK(l.size() == 2, "el encabezado no es una persona");
    CHECK(l[0].nombre == "Juan Martín Núñez Paz" && l[0].apellido == "Núñez Paz" && l[0].grupo == "6.º A" &&
              l[0].mencion == "Abanderado",
          "cada columna en su lugar");
    CHECK(l[1].grupo == "6.º B" && l[1].mencion.empty(), "una celda vacía queda vacía");

    l = leer("1. Pérez, Ana\r\n2) DE LA FUENTE Juan\r\n\r\n- Luz MÁRQUEZ\r\n3 Eva Gil");
    CHECK(l.size() == 4, "un renglón vacío no es nadie");
    CHECK(l[0].nombre == "Ana Pérez" && l[0].apellido == "Pérez", "«Apellido, Nombre» se da vuelta");
    CHECK(l[1].nombre == "Juan DE LA FUENTE" && l[1].apellido == "DE LA FUENTE", "«APELLIDO Nombre» también");
    CHECK(l[2].nombre == "Luz MÁRQUEZ" && l[2].apellido == "MÁRQUEZ", "«Nombre APELLIDO» queda igual");
    CHECK(l[3].nombre == "Eva Gil" && l[3].apellido.empty(), "sin pistas no se inventa el apellido");

    l = leer("JUAN PEREZ LOPEZ");
    CHECK(l[0].nombre == "JUAN PEREZ LOPEZ" && l[0].apellido.empty(),
          "todo en mayúsculas no dice cuál es el apellido");
    l = leer("Jose\xCC\x81 \xC2\xA0 Pen\xCC\x83"
             "a");
    CHECK(l[0].nombre == "José Peña", "las tildes sueltas de una Mac se juntan");
    l = leer("nombre;mención\n\"Paz; Ana\";Escolta");
    CHECK(l.size() == 1 && l[0].mencion == "Escolta", "punto y coma, con comillas");
    CHECK(leer("  \n\t\n").empty(), "sin nada no hay nadie");
}

void los_avisos_proponen() {
    json d = vacio();
    hacer(d, "pegar",
          {{"texto", "Martin Gonzalez\nMARÍA DE LA PEÑA\nCher\nPÃ©rez Ana\nÁngel Gómez\nana paz\nAna Paz"}});
    CHECK(quien(d, "Martin Gonzalez")["avisos"][0]["propone"] == "Martín González", "propone las tildes");
    CHECK(quien(d, "MARÍA DE LA PEÑA")["avisos"][0]["propone"] == "María de la Peña",
          "propone las mayúsculas de siempre");
    CHECK(avisa(quien(d, "Cher"), "incompleto"), "un solo nombre");
    CHECK(avisa(quien(d, "PÃ©rez Ana"), "raro"), "letras rotas");
    CHECK(quien(d, "Ángel Gómez")["avisos"].empty(), "uno bien escrito no avisa");
    CHECK(avisa(quien(d, "Ana Paz"), "repetido"), "la misma persona dos veces");

    const std::string m = id(d, "Martin Gonzalez");
    hacer(d, "revisar", {{"id", m}});
    CHECK(quien(d, "Martin Gonzalez")["avisos"].empty(),
          "si la familia lo escribe sin tilde y alguien lo leyó, está bien");
    hacer(d, "aceptar", {{"id", m}});
    CHECK(id(d, "Martín González") == m, "aceptar pone la propuesta");
    CHECK(quien(d, "Martín González")["revisado"] == false, "y hay que volver a leerlo");
    CHECK(niega(d, "aceptar", {{"id", id(d, "Ángel Gómez")}}), "sin propuesta no hace nada");
    hacer(d, "agregar", {{"nombre", "Maximiliano Fernando de la Santísima Trinidad"}});
    hacer(d, "revisar");
    CHECK(vista(d)["conAviso"] == 0, "con todo revisado no queda nada para mirar, ni un nombre largo ni dos iguales");
}

void volver_a_pegar() {
    json d = tres();
    const std::string ana = id(d, "Ana Paz"), carla = id(d, "Carla Ruiz");
    hacer(d, "editar", {{"id", ana}, {"pronunciacion", "PAS"}});
    hacer(d, "editar", {{"id", carla}, {"nota", "sube por la rampa"}});
    hacer(d, "revisar");
    const json args = {{"texto", "6.º A:\nPaz, Ana\nCarla Ruíz\n6.º B:\nDana Gil"}};
    const json antes = d;
    const json c = (hacer(d, "comparar", args), vista(d)["cambios"]);
    CHECK(d["grupos"] == antes["grupos"], "comparar no toca nada");
    CHECK(c["nuevos"] == json({"Dana Gil"}) && c["faltan"] == json({"Bruno Sosa"}),
          "dice quién entra y quién sale");
    CHECK(c["cambian"].size() == 1 && c["cambian"][0]["de"] == "Carla Ruiz",
          "y a quién le cambia la escritura");
    hacer(d, "pegar", args);
    CHECK(id(d, "Ana Paz") == ana && quien(d, "Ana Paz")["pronunciacion"] == "PAS" &&
              quien(d, "Ana Paz")["revisado"] == true,
          "quien sigue igual conserva todo");
    CHECK(id(d, "Carla Ruíz") == carla && quien(d, "Carla Ruíz")["grupo"] == "6.º A" &&
              quien(d, "Carla Ruíz")["nota"] == "sube por la rampa",
          "cambiar de curso no pierde la nota");
    CHECK(quien(d, "Carla Ruíz")["revisado"] == false, "otra tilde: hay que volver a leerla");

    hacer(d, "llamar", {{"id", id(d, "Dana Gil")}});
    hacer(d, "pegar", {{"texto", "6.º B:\nEva Luz"}});
    CHECK(!id(d, "Dana Gil").empty(), "a quien ya se nombró no lo borra una planilla");

    json u = vacio();
    hacer(u, "pegar", {{"texto", "Ana Paz\nBruno Sosa"}});
    hacer(u, "pegar", {{"texto", "Ana Paz\nBruno Sosa\nEva Luz"}});
    CHECK(u["grupos"].size() == 1 && vista(u)["total"] == 3,
          "sin grupos, la lista nueva reemplaza a la única que hay");
    hacer(u, "pegar", {{"texto", "Marta Ríos;Directora"}, {"clase", "autoridades"}});
    CHECK(u["grupos"][0]["clase"] == "autoridades" && vista(u)["total"] == 3,
          "las autoridades van aparte y primero");
}

void llamar_y_faltar() {
    json d = tres();
    Resultado r = hacer(d, "siguiente", {}, {1000, 0, 0});
    CHECK(rotulo(r, "grafico") == "zocalo" &&
              rotulo(r, "valores") == json({{"nombre", "Ana Paz"}, {"cargo", "6.º A"}}),
          "sin mención va el curso");
    r = hacer(d, "ausente");
    CHECK(rotulo(r, "ocultar") == "zocalo", "si no sube, el nombre se va");
    CHECK(vista(d)["siguiente"]["nombre"] == "Bruno Sosa" && vista(d)["ausentes"] == 1,
          "y sigue el que seguía");
    hacer(d, "siguiente", {}, {2000, 0, 0});
    hacer(d, "llego", {{"id", id(d, "Ana Paz")}, {"cuando", "ahora"}});
    CHECK(vista(d)["siguiente"]["nombre"] == "Ana Paz", "llegó: va justo después");
    hacer(d, "siguiente", {}, {3000, 0, 0});
    hacer(d, "siguiente", {}, {4000, 0, 0});
    CHECK(vista(d)["actual"]["nombre"] == "Carla Ruiz" && vista(d)["van"] == 3, "la última");
    r = hacer(d, "anterior", {}, {5000, 0, 0});
    CHECK(rotulo(r, "valores")["nombre"] == "Ana Paz" && vista(d)["actual"]["nombre"] == "Ana Paz",
          "apretó de más: vuelve al de antes");
    CHECK(quien(d, "Ana Paz")["llamadoMs"] == 3000, "con su minuto de verdad");
    CHECK(vista(d)["siguiente"]["nombre"] == "Carla Ruiz", "y el otro vuelve a esperar");
    hacer(d, "siguiente");
    r = hacer(d, "siguiente");
    CHECK(r.error.empty() && vista(d)["actual"].is_null(), "después del último, el nombre se va");
    CHECK(niega(d, "siguiente", json::object()), "y ya no hay a quién llamar");

    json s = tres(); // se saltea a alguien tocando otro: no se pierde
    hacer(s, "llamar", {{"id", id(s, "Bruno Sosa")}});
    hacer(s, "siguiente");
    CHECK(vista(s)["actual"]["nombre"] == "Carla Ruiz" && vista(s)["siguiente"]["nombre"] == "Ana Paz",
          "el salteado queda para el final");
    hacer(s, "quitar", {{"id", id(s, "Carla Ruiz")}});
    CHECK(vista(s)["actual"].is_null() && vista(s)["siguiente"]["nombre"] == "Ana Paz",
          "quitar al que se ve no rompe el orden");
}

void orden() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "Zárate, Ana\nÁlvarez, Beto\nCarla de la Fuente"}});
    const std::string g = d["grupos"][0]["id"];
    const json r = (hacer(d, "ordenar", {{"grupo", g}}), vista(d)["cambios"]);
    CHECK(d["grupos"][0]["personas"][0]["nombre"] == "Beto Álvarez", "la Á va con la A");
    CHECK(r["supuestos"] == json({"Carla de la Fuente"}), "dice con quién tuvo que suponer el apellido");
    hacer(d, "mover", {{"id", id(d, "Ana Zárate")}, {"lugar", 0}});
    CHECK(d["grupos"][0]["personas"][0]["nombre"] == "Ana Zárate", "mover a un lugar");
    hacer(d, "mover", {{"id", id(d, "Ana Zárate")}, {"paso", 1}});
    CHECK(d["grupos"][0]["personas"][1]["nombre"] == "Ana Zárate", "o de a uno");
    hacer(d, "agregar", {{"nombre", "Eva Gil"}, {"despuesDe", id(d, "Ana Zárate")}});
    CHECK(d["grupos"][0]["personas"][2]["nombre"] == "Eva Gil", "agregar en su lugar");
}

void el_locutor() {
    json d = tres();
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"pronunciacion", "SO-sa"}, {"mencion", "Escolta"}});
    CHECK(rotulo(hacer(d, "revisar"), "prompter") == "", "preparar la lista no le pisa el discurso de apertura");
    CHECK(rotulo(hacer(d, "atril"), "prompter") == lectura(d), "se le pasan los nombres antes del primero");
    Resultado r = hacer(d, "siguiente");
    const std::string t = rotulo(r, "prompter");
    CHECK(t == lectura(d), "le llega lo que hay");
    CHECK(t.find("Ana Paz") < t.find("Bruno Sosa\n[SO-sa]\nEscolta"),
          "primero el que se ve, después el que sigue, con cómo se dice");
    CHECK(t.find("— 6.º B —") != std::string::npos, "y dónde cambia el curso");
    r = hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"nombre", "Ana Páez"}});
    CHECK(rotulo(r, "valores")["nombre"] == "Ana Páez" &&
              rotulo(r, "prompter").get<std::string>().find("Ana Páez") != std::string::npos,
          "corregir al que se ve lo corrige en los dos lados");
    const json antes = r.rotulos;
    CHECK(hacer(d, "editar", {{"id", id(d, "Ana Páez")}, {"nota", "x"}}).rotulos == antes,
          "si no le cambia nada, no se le mueve el texto");
    hacer(d, "opciones", {{"locutor", false}});
    CHECK(rotulo(hacer(d, "siguiente"), "prompter") == "", "se puede apagar");
}

void el_video_de_cada_uno() {
    json d = tres();
    Momento m;
    m.grabaDesdeMs = 1000, m.grabaArchivo = "/actos/colacion.mkv";
    for (const std::int64_t seg : {100, 130, 900}) {
        m.ahoraMs = 1000 + seg * 1000;
        CHECK(nombres().aplicar(d, "siguiente", json::object(), m).empty(), "se nombra");
    }
    const json c = nombres().vista(d, m)["privado"]["cortes"];
    CHECK(c.size() == 3 && c[0]["archivo"] == "/actos/colacion.mkv", "uno por persona");
    CHECK(c[0]["desde"] == 92 && c[0]["hasta"] == 130, "desde un poco antes hasta quien sigue");
    CHECK(c[1]["hasta"] == 250, "una pausa larga no entra");
    CHECK(c[2]["hasta"] == 960, "el último, un rato");
    CHECK(publico(nombres().vista(d, m)).dump().find("colacion.mkv") == std::string::npos, "el archivo no sale en la página");
    hacer(d, "reiniciar");
    CHECK(nombres().vista(d, m)["privado"]["cortes"].empty(), "sin nombrar no hay nada");
}

/// Lo que trae la plantilla: solo las escenas elegidas; lo demás sale de fábrica.
void una_plantilla() {
    json d = completar(nombres(), {{"grupos", json::array()},
                                   {"opciones", {{"escenaEntrega", "Egresados"}, {"escenaSinImagen", "Plano general"}}}});
    hacer(d, "pegar", {{"texto", "Ana Paz\nBruno Sosa"}});
    hacer(d, "opciones", {{"sinDato", "si"}});
    CHECK(rotulo(hacer(d, "siguiente"), "escena") == "Egresados", "va a la escena de la entrega");
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"imagen", "no"}});
    CHECK(rotulo(hacer(d, "siguiente"), "escena") == "Plano general", "sin permiso, de lejos");
}

void el_minuto() {
    json d = tres();
    hacer(d, "siguiente", {}, {100000, 40000, 70000});
    hacer(d, "siguiente", {}, {160000, 40000, 70000});
    json p = quien(d, "Bruno Sosa");
    CHECK(p["grabaSeg"] == 120 && p["vivoSeg"] == 90 && p["seg"] == 82, "ocho segundos antes, en el vivo");
    hacer(d, "video", {{"url", "https://youtu.be/abc"}, {"id", id(d, "Ana Paz")}, {"seg", 20}});
    p = quien(d, "Bruno Sosa");
    CHECK(p["enlace"] == "https://youtu.be/abc?t=72s", "con el minuto de uno se corrigen todos");
    CHECK(archivo(d, "minutos").find("Bruno Sosa;0:02:00;0:01:12;https://youtu.be/abc?t=72s") !=
              std::string::npos,
          "la lista para mandar");
    hacer(d, "llamar", {{"id", id(d, "Ana Paz")}}, {900000, 40000, 70000});
    CHECK(quien(d, "Ana Paz")["grabaSeg"] == 60, "volver a mostrar a alguien no le cambia el minuto");
    CHECK(niega(d, "video", {{"id", id(d, "Carla Ruiz")}, {"seg", 5}}), "sin minuto no hay con qué corregir");
}

void lo_publico() {
    json d = tres();
    hacer(d, "editar",
          {{"id", id(d, "Bruno Sosa")}, {"imagen", "no"}, {"nota", "secreto"}, {"pronunciacion", "tampoco"}});
    hacer(d, "pegar", {{"texto", "Marta Ríos;Directora"}, {"clase", "autoridades"}});
    CHECK(afuera(d).dump().find("Ana") == std::string::npos, "de fábrica no sale ningún nombre");
    CHECK(afuera(d)["grupos"].size() == 2, "las autoridades no van en la lista");
    hacer(d, "opciones", {{"publicar", "inicial"}});
    CHECK(afuera(d)["grupos"][0]["personas"][0]["nombre"] == "Ana P.", "nombre e inicial");
    hacer(d, "opciones", {{"publicar", "completo"}});
    const std::string t = afuera(d).dump();
    CHECK(t.find("Bruno") == std::string::npos, "sin permiso de imagen no sale nunca");
    CHECK(t.find("secreto") == std::string::npos && t.find("tampoco") == std::string::npos,
          "ni notas ni pronunciación");
    hacer(d, "ausente", {{"id", id(d, "Ana Paz")}});
    const json a = afuera(d)["grupos"][0]["personas"][0];
    CHECK(a["estado"] == "pendiente" && a["faltan"] == 3, "que faltó no se publica: va como el último");
    CHECK(afuera(d)["grupos"][0]["personas"][1]["faltan"] == 1, "cuántos faltan para cada uno");
}

void el_ensayo() {
    json d = tres();
    hacer(d, "ausente", {{"id", id(d, "Carla Ruiz")}});
    json antes = d;
    hacer(d, "ensayo", {{"si", true}});
    hacer(d, "siguiente");
    CHECK(afuera(d)["actual"].is_null() && afuera(d)["van"] == 0, "un ensayo no se ve afuera");
    hacer(d, "ensayo", {{"si", false}});
    CHECK(vista(d)["grupos"] == vista(antes)["grupos"], "y no deja rastro");
}

void sin_efectos_raros() {
    json d = tres();
    const json antes = d;
    CHECK(niega(d, "volar", json::object()) && d == antes, "una acción que no existe no toca nada");
    CHECK(niega(d, "editar", {{"id", id(d, "Ana Paz")}, {"nombre", "  "}}) && d == antes,
          "ni un nombre vacío");
    json x = tres();
    const std::string desconocida = hacer(x, "volar", {}, {}, false).error, molde = "volar";
    const json todas = nombres().acciones();
    for (const auto& [accion, que] : todas.items()) {
        std::string e = desconocida;
        if (const auto i = e.find(molde); i != std::string::npos) e.replace(i, molde.size(), accion);
        CHECK(hacer(x, accion, {{"id", "p1"}, {"grupo", "g1"}}, {}, false).error != e, accion.c_str());
    }
    CHECK(archivo(d, "enlaces").empty(), "sin la dirección de la página no hay enlaces");
    hacer(d, "opciones", {{"pagina", "https://acto.ejemplo/#k=ab1"}});
    CHECK(archivo(d, "enlaces").find("Ana Paz;https://acto.ejemplo/#k=ab1&p=p1;") != std::string::npos,
          "el enlace de cada familia");
    json nada = completar(nombres(), nullptr);
    CHECK(vista(nada)["total"] == 0 && afuera(nada)["grupos"].empty(), "sin datos es una lista vacía");
    hacer(d, "opciones", {{"escenaEntrega", "Egresados"}, {"escenaSinImagen", "General"}});
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", "no"}});
    CHECK(rotulo(hacer(d, "siguiente"), "escena") == "General", "sin permiso, plano general");
    CHECK(rotulo(hacer(d, "siguiente", {}, {60000, 0, 0}), "escena") == "General", "todavía está bajando: espera");
    CHECK(rotulo(hacer(d, "revisar", {}, {71000, 0, 0}), "escena") == "Egresados", "y vuelve");
    json f = vacio();
    hacer(f, "agregar", {{"nombre", "=HYPERLINK(1) X"}});
    CHECK(archivo(f, "planilla").find(";'=HYPERLINK") != std::string::npos,
          "la planilla no ejecuta un nombre");
}

void el_mural() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "6.º A:\nAna Paz\nLuis Sosa\n6.º B:\nEva Ruiz"}});
    hacer(d, "opciones", {{"sinDato", "si"}});
    Momento m;
    m.tema = "gala";
    const auto valores = [&] {
        for (const json& r : nombres().rotulos(nombres().vista(d, m)))
            if (r.value("grafico", "") == "mural-egresados") return r["valores"];
        return json();
    };
    json v = valores();
    CHECK(v["tema"] == "gala" && v["quienes"] == "nombrados" && v["actual"] == "", "sigue el tema elegido");
    CHECK(json::parse(v["personas"].get<std::string>()).size() == 3, "van todos los que se nombran");
    hacer(d, "mural", {{"tema", "patio"}, {"titulo", " Promoción 2026 "}, {"quienes", "todos"}, {"columnas", 99}});
    hacer(d, "siguiente");
    v = valores();
    CHECK(v["tema"] == "patio" && v["titulo"] == "Promoción 2026" && v["columnas"] == "8", "con su propio tema");
    CHECK(json::parse(v["personas"].get<std::string>())[0]["ya"] == true && v["actual"] == id(d, "Ana Paz"),
          "a quien se nombró, se lo suma");
    CHECK(afuera(d)["mural"]["titulo"] == "Promoción 2026", "la página usa lo mismo");
    CHECK(niega(d, "mural", {{"tema", "otro"}}), "un tema que no existe, no");
    CHECK(niega(d, "mural", {{"grupo", "nada"}}), "un grupo que no existe, no");
}

void el_video_no_muestra_a_quien_no_quiere() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "Ana Paz\nLuis Sosa\nEva Ruiz"}});
    hacer(d, "opciones", {{"sinDato", "si"}});
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", "no"}});
    Momento m;
    m.ahoraMs = 100000, m.grabaDesdeMs = 1, m.grabaArchivo = "acto.mkv";
    for (int i = 0; i < 3; ++i, m.ahoraMs += 40000)
        nombres().aplicar(d, "siguiente", json::object(), m);
    const json c = nombres().vista(d, m)["privado"]["cortes"];
    CHECK(c.size() == 3, "los tres quedaron");
    CHECK(c[1]["desde"] == c[0]["hasta"].get<int>() + 6, "el video de Luis empieza cuando Ana ya bajó");
    CHECK(c[0]["imagen"] == "no" && c[1]["vecino"] == true && c[2]["vecino"] == false, "y se avisa que hay que mirarlo");
    CHECK(c[2]["desde"] < c[1]["hasta"], "el de Eva puede empezar un poco antes");
}

void quien_no_tiene_permiso() {
    json d = tres();
    hacer(d, "opciones", {{"escenaEntrega", "Cerca"}, {"escenaSinImagen", "Lejos"}});
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", "no"}});
    CHECK(rotulo(hacer(d, "siguiente", {}, {100000, 0, 0}), "escena") == "Lejos", "de lejos mientras pasa");
    CHECK(rotulo(hacer(d, "siguiente", {}, {140000, 0, 0}), "escena") == "Lejos",
          "el que sigue no trae el primer plano: el de antes todavía está en la tarima");
    CHECK(rotulo(hacer(d, "bajo", {}, {141000, 0, 0}), "escena") == "Cerca", "hasta que bajó");

    json s = tresSinDato(); // de quien no contestó
    CHECK(vista(s)["sinDato"] == 3 && vista(s)["sinDatoPorElegir"] == 3, "se dice de cuántos no se sabe");
    hacer(s, "opciones", {{"sinDato", "no"}, {"publicar", "completo"}});
    CHECK(quien(s, "Ana Paz")["cuidar"] == true && afuera(s).dump().find("Ana") == std::string::npos,
          "la escuela puede elegir que sin dato sea que no");
    CHECK(vista(s)["sinDatoPorElegir"] == 0, "y ya no se pregunta");
    hacer(s, "agregar", {{"nombre", "Dana Gil"}});
    CHECK(quien(s, "Dana Gil")["cuidar"] == true && vista(s)["sinDatoPorElegir"] == 0, "vale también para los que se suman");
    CHECK(archivo(s, "sin_permiso").find("6.º A;1;Ana Paz;Sin dato") != std::string::npos, "la lista para el fotógrafo");
}

void no_se_nombra_de_mas() {
    json d = tres();
    hacer(d, "siguiente", {}, {5000, 0, 0});
    hacer(d, "siguiente", {}, {5200, 0, 0});
    CHECK(vista(d)["van"] == 1, "la barra apretada nombra a uno solo");
    hacer(d, "siguiente", {}, {6300, 0, 0});
    CHECK(vista(d)["van"] == 2, "un segundo después, sí");
    CHECK(vista(d)["ultimaAccion"] == "siguiente", "se sabe qué desharía «Deshacer»");

    CHECK(rotulo(hacer(d, "pausa"), "ocultar") == "zocalo" && vista(d)["pausa"] == true, "entre curso y curso se corta");
    hacer(d, "siguiente", {}, {9000, 0, 0});
    CHECK(vista(d)["pausa"] == false && vista(d)["van"] == 3, "y se retoma con quien seguía");

    json p = tres();
    const Resultado r = hacer(p, "probar", {{"id", id(p, "Carla Ruiz")}});
    CHECK(rotulo(r, "valores")["nombre"] == "Carla Ruiz" && rotulo(r, "escena") == "", "una prueba se ve");
    CHECK(vista(p)["van"] == 0 && vista(p)["siguiente"]["nombre"] == "Ana Paz" && afuera(p)["actual"].is_null(),
          "y no cuenta");
    CHECK(rotulo(hacer(p, "siguiente"), "valores")["nombre"] == "Ana Paz", "el primero de verdad la saca");
}

void llegar_tarde() {
    json d = tres();
    hacer(d, "agregar", {{"nombre", "Dana Gil"}, {"grupo", d["grupos"][1]["id"]}});
    const json antes = d["grupos"];
    hacer(d, "ensayo");
    hacer(d, "ausente", {{"id", id(d, "Ana Paz")}});
    hacer(d, "siguiente", {}, {1000, 0, 0});
    hacer(d, "siguiente", {}, {3000, 0, 0});
    hacer(d, "llego", {{"id", id(d, "Ana Paz")}, {"cuando", "ahora"}});
    CHECK(vista(d)["siguiente"]["nombre"] == "Ana Paz" && vista(d)["siguiente"]["grupo"] == "6.º A",
          "pasa primero, sin cambiar de curso");
    CHECK(rotulo(hacer(d, "siguiente", {}, {5000, 0, 0}), "valores")["cargo"] == "6.º A", "y se lee su curso");
    CHECK(vista(d)["siguiente"]["nombre"] == "Dana Gil", "después sigue quien seguía");
    hacer(d, "anterior", {}, {6000, 0, 0});
    CHECK(vista(d)["actual"]["nombre"] == "Carla Ruiz" && vista(d)["siguiente"]["nombre"] == "Ana Paz",
          "volver atrás lo deja otra vez primero");
    hacer(d, "llego", {{"id", id(d, "Bruno Sosa")}, {"cuando", "final"}});
    hacer(d, "mover", {{"id", id(d, "Dana Gil")}, {"grupo", d["grupos"][0]["id"]}});
    hacer(d, "editar", {{"id", id(d, "Dana Gil")}, {"pronunciacion", "YIL"}});
    hacer(d, "ensayo", {{"si", false}});
    CHECK(quien(d, "Dana Gil")["pronunciacion"] == "YIL", "lo que se corrigió ensayando queda");
    hacer(d, "editar", {{"id", id(d, "Dana Gil")}, {"pronunciacion", ""}});
    CHECK(d["grupos"] == antes, "y la lista vuelve igual, con su orden y sus cursos");
}

void planillas_sin_titulos() {
    std::string como;
    auto l = leer("Acosta\tAbril\t6.º A", &como);
    CHECK(l.size() == 1 && l[0].nombre == "Abril Acosta" && l[0].apellido == "Acosta" && l[0].grupo == "6.º A",
          "apellido, nombre y curso");
    CHECK(como == "apellido", "y dice qué supuso");
    como = "nombre";
    CHECK(leer("Acosta\tAbril\t6.º A", &como)[0].nombre == "Acosta Abril", "quien lo mira puede darlo vuelta");
    l = leer("Acosta,Abril,6.º A\nArce,Bautista,6.º B");
    CHECK(l.size() == 2 && l[1].nombre == "Bautista Arce" && l[1].grupo == "6.º B", "separadas con comas");
    CHECK(leer("Apellido,Nombre\nPaz,Ana")[0].nombre == "Ana Paz", "con títulos y comas");
    CHECK(leer("Paz, Ana\nSosa, Luis")[1].nombre == "Luis Sosa", "una coma sola no son columnas");
    como.clear();
    l = leer("Marta Ríos;Directora\nLuis Sosa;Escolta", &como);
    CHECK(l[0].nombre == "Marta Ríos" && l[0].mencion == "Directora" && como == "completo", "nombre y cargo");
    l = leer("Nombre completo\tAutoriza imagen\nAna Paz\tSí\nLuis Sosa\tNO autoriza\nEva Gil\t");
    CHECK(l.size() == 3 && l[0].imagen == "si" && l[1].imagen == "no" && l[2].imagen.empty(), "el permiso viene de la planilla");
    CHECK(leer("Acosta\tAbril\t6.º A\tNo")[0].imagen == "no", "también sin títulos");
    json d = vacio();
    hacer(d, "comparar", {{"texto", "Acosta\tAbril\t6.º A"}});
    CHECK(vista(d)["cambios"]["muestra"][0]["nombre"] == "Abril Acosta" && vista(d)["cambios"]["columnas"] == "apellido",
          "se puede ver antes de usarla");
}

void lo_de_cada_familia() {
    json d = vacio();
    hacer(d, "pegar", {{"texto", "6.º A:\nCamila Benítez\nLuis Sosa\nCamila Benitez"}});
    hacer(d, "opciones", {{"sinDato", "si"}});
    Momento m;
    const auto a = [&](std::int64_t seg, const char* que, const json& x = json::object()) {
        m.ahoraMs = 1000 + seg * 1000;
        CHECK(nombres().aplicar(d, que, x, m).empty(), que);
    };
    a(10, "siguiente"); // todavía no se grababa
    m.grabaDesdeMs = 1000, m.grabaArchivo = "acto.mkv";
    a(100, "siguiente"), a(140, "siguiente"), a(170, "ocultar");
    json c = vista(d)["cortes"];
    CHECK(vista(d)["sinGrabar"].size() == 1 && c.size() == 2, "a quien no se grabó, se lo dice");
    CHECK(c[1]["salida"] == "6.º A - Camila Benitez (n.º 3)" && c[0]["salida"] == "6.º A - Luis Sosa",
          "dos con el mismo nombre no van al mismo archivo");
    CHECK(c[1]["hasta"] == 170, "el último termina cuando se saca su nombre");
    a(200, "separado", {{"carpeta", "Egresados"}, {"lista", {{{"id", c[1]["id"]}, {"desde", c[1]["desde"]}, {"hasta", c[1]["hasta"]}, {"video", "x.mp4"}, {"fotos", 3}}}}});
    CHECK(vista(d)["cortes"][1]["hecho"]["fotos"] == 3, "lo hecho se recuerda");
    a(210, "video", {{"ajuste", -4}});
    c = vista(d)["cortes"];
    CHECK(c[1]["desde"] == 128 && c[1]["hasta"] == 166 && c[1]["hecho"].is_null(), "una corrección corre a todos y hay que volver a separar");
    CHECK(afuera(d)["grupos"][0]["personas"][1]["seg"] == 88, "también en la página, aunque no se publiquen nombres");
}

/// Con el recuadro a la vista y sin que nadie haya elegido: con menores, se cae del lado que no expone.
void empezar_sin_elegir() {
    json d = tresSinDato();
    hacer(d, "pegar", {{"texto", "Elena Marsó"}, {"clase", "autoridades"}});
    CHECK(quien(d, "Elena Marsó")["cuidar"] == false && vista(d)["sinDatoPorElegir"] == 3, "de una autoridad no se pregunta");
    hacer(d, "opciones", {{"escenaEntrega", "Cerca"}, {"escenaSinImagen", "Lejos"}, {"publicar", "completo"}});
    Momento m;
    m.ahoraMs = 100000, m.grabaDesdeMs = 90000, m.grabaArchivo = "acto.mkv";
    for (int i = 0; i < 3; ++i, m.ahoraMs += 40000) {
        CHECK(nombres().aplicar(d, "siguiente", json::object(), m).empty(), "se nombra igual");
        CHECK(rotulo({"", nombres().rotulos(nombres().vista(d, m))}, "escena") == "Lejos", "de lejos");
    }
    CHECK(vista(d)["enMural"].empty(), "el mural va sin ninguno");
    for (const char* n : {"Ana", "Bruno", "Carla"})
        CHECK(afuera(d).dump().find(n) == std::string::npos, "ni en la página");
    const json c = vista(d)["cortes"];
    CHECK(c.size() == 3 && std::all_of(c.begin(), c.end(), [](const json& x) { return x["imagen"] == "no"; }), "ni con carpeta");

    // «Autorizaron» vale para los que estaban, y queda anotado.
    hacer(d, "opciones", {{"sinDato", "si"}}, {220000, 0, 0});
    CHECK(vista(d)["sinDatoPorElegir"] == 0 && quien(d, "Ana Paz")["cuidar"] == false && vista(d)["enMural"].size() == 3, "ya eligieron");
    CHECK(vista(d)["opciones"]["autorizaron"] == json::array({{{"ms", 220000}, {"cuantos", 3}}}), "cuándo y de cuántos");
    hacer(d, "pegar", {{"texto", "6.º C:\nDana Gil\nEva Luna"}, {"modo", "sumar"}});
    CHECK(vista(d)["sinDatoPorElegir"] == 2 && quien(d, "Dana Gil")["cuidar"] == true && quien(d, "Ana Paz")["cuidar"] == false,
          "los que se suman vuelven a preguntar");
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", "no"}});
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"imagen", ""}});
    CHECK(quien(d, "Ana Paz")["cuidar"] == true, "de quien dijo que no y se borró, también");
    json viejo = tresSinDato(); // guardado cuando sin dato era que sí
    viejo["opciones"]["sinDato"] = "si";
    CHECK(vista(viejo)["sinDatoPorElegir"] == 3 && quien(viejo, "Ana Paz")["cuidar"] == true, "un evento viejo pregunta");
}

void el_mural_cuida_los_nombres() {
    json d = tres();
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"imagen", "no"}});
    hacer(d, "opciones", {{"publicar", "inicial"}});
    const auto enEscena = [&] { return vista(d)["enMural"].dump(); };
    const auto enPagina = [&](int i) { return afuera(d)["grupos"][0]["personas"][i]["mural"]; };
    CHECK(enEscena().find("Bruno") == std::string::npos && enPagina(1) == "", "quien no dio permiso no está, ni en la escena ni en la página");
    CHECK(enEscena().find("Ana Paz") != std::string::npos && enPagina(0) == "Ana P.", "los demás, como se eligió");
    hacer(d, "mural", {{"nombres", "pagina"}, {"sinImagen", "si"}});
    CHECK(enEscena().find("Ana Paz") == std::string::npos && enEscena().find("Bruno S.") != std::string::npos && enPagina(1) == "Bruno S.",
          "una sola regla para los dos");
    hacer(d, "siguiente"), hacer(d, "ausente", {{"id", id(d, "Bruno Sosa")}});
    CHECK(vista(d)["mural"]["termino"] == false, "falta Carla");
    const Resultado r = hacer(d, "siguiente");
    for (const json& x : r.rotulos)
        if (x.value("grafico", "") == "mural-egresados") CHECK(x["valores"]["termino"] == "si", "al terminar nadie queda apagado");
}

void la_lamina() {
    namespace fs = std::filesystem;
    const fs::path c = fs::temp_directory_path() / "ba_fotos_egresados";
    fs::remove_all(c), fs::create_directories(c);
    json d = tres();
    hacer(d, "agregar", {{"nombre", "Ana Luz Vega"}});
    hacer(d, "agregar", {{"nombre", "Ana Mía Vega"}});
    CHECK(!hacer(d, "fotos", {{"carpeta", c.string()}}, {}, false).error.empty(), "una carpeta sin fotos se dice");
    // Bruno, con el apellido adelante y el curso; Carla no tiene; «Ana Vega» puede ser de cualquiera de las dos.
    for (const char* f : {"ana paz.JPG", "SOSA Bruno 6A.png", "Ana Vega.jpg", "paisaje.jpg", "x.heic", ".oculto.jpg"})
        std::ofstream(c / f) << "x";
    CHECK(hacer(d, "fotos", {{"carpeta", c.string()}}).error.empty(), "las encuentra");
    const json f = vista(d)["fotos"];
    CHECK(f["con"] == 2 && f["sin"].size() == 3 && f["otras"] == 1, "dice cuántas y quién falta");
    CHECK(f["dudosas"] == json::array({"Ana Vega.jpg"}), "si puede ser de dos, no se la pone a ninguna");
    const auto valores = [](const Resultado& r) {
        for (const json& x : r.rotulos)
            if (x.value("grafico", "") == "lamina-egresado") return x["valores"];
        return json();
    };
    hacer(d, "editar", {{"id", id(d, "Ana Paz")}, {"frase", "Gracias, seño."}});
    json v = valores(hacer(d, "siguiente"));
    CHECK(v["nombre"] == "Ana Paz" && v["frase"] == "Gracias, seño." && v["foto"].get<std::string>().ends_with("ana paz.JPG"),
          "su foto y su frase cuando se la nombra");
    CHECK(afuera(d).dump().find("ana paz.JPG") == std::string::npos && afuera(d).dump().find("seño") == std::string::npos,
          "ni la foto ni la frase van a la página");
    hacer(d, "editar", {{"id", id(d, "Bruno Sosa")}, {"imagen", "no"}});
    v = valores(hacer(d, "llamar", {{"id", id(d, "Bruno Sosa")}}));
    CHECK(v["nombre"] == "Bruno Sosa" && v["foto"] == "", "sin permiso de imagen, sin foto");
    v = valores(hacer(d, "ocultar"));
    CHECK(v["nombre"] == "" && v["foto"] == "" && v["frase"] == "", "entre uno y otro no queda nadie");
    hacer(d, "fotos", {{"carpeta", ""}});
    CHECK(vista(d)["fotos"].is_null() && valores(hacer(d, "llamar", {{"id", id(d, "Ana Paz")}}))["foto"] == "", "se pueden sacar todas");
    fs::remove_all(c);
}

void desde_el_pie_de_la_tarima() {
    json d = tres();
    const std::string ana = id(d, "Ana Paz"), bruno = id(d, "Bruno Sosa"), carla = id(d, "Carla Ruiz");
    hacer(d, "siguiente");
    CHECK(niega(d, "pie", {{"id", ana}, {"que", "no_vino"}}), "a quien ya se nombró no lo saca nadie desde un teléfono");
    hacer(d, "pie", {{"id", carla}, {"que", "esta"}});
    CHECK(vista(d)["despues"][0]["pie"] == "esta", "la cabina ve quién está en su lugar");
    hacer(d, "pie", {{"id", bruno}, {"que", "no_vino"}});
    CHECK(vista(d)["siguiente"]["id"] == carla && vista(d)["ausentes"] == 1 && vista(d)["actual"]["id"] == ana, "sigue la fila, y lo que se ve no cambia");
    CHECK(niega(d, "pie", {{"id", bruno}, {"que", "esta"}}) && niega(d, "pie", {{"id", carla}, {"que", "llego_ahora"}}) && niega(d, "pie", {{"id", carla}, {"que", "x"}}),
          "lo que no corresponde se niega");
    hacer(d, "pie", {{"id", bruno}, {"que", "llego_ahora"}});
    CHECK(vista(d)["siguiente"]["id"] == bruno && vista(d)["siguiente"]["pie"] == "esta", "llegó y pasa ahora");
    CHECK(afuera(d).dump().find("\"pie\"") == std::string::npos, "nada de esto va a la página");
}

} // namespace

int main() {
    desde_el_pie_de_la_tarima();
    la_lamina();
    quien_no_tiene_permiso();
    no_se_nombra_de_mas();
    llegar_tarde();
    planillas_sin_titulos();
    lo_de_cada_familia();
    empezar_sin_elegir();
    el_mural_cuida_los_nombres();
    el_mural();
    el_video_no_muestra_a_quien_no_quiere();
    leer_planillas();
    los_avisos_proponen();
    volver_a_pegar();
    llamar_y_faltar();
    orden();
    el_locutor();
    una_plantilla();
    el_video_de_cada_uno();
    el_minuto();
    lo_publico();
    el_ensayo();
    sin_efectos_raros();
    std::printf(g_fallos ? "%d fallos\n" : "test_oficio_nombres: bien\n", g_fallos);
    return g_fallos ? 1 : 0;
}
