// Las letras y las lecturas de una celebración (oficio/Cancionero.hpp): cómo se corta una
// letra pegada, el orden, repetir y saltear en vivo, el silencio y lo que sale en la página.
#include "oficio/Cancionero.hpp"
#include "oficio/Oficio.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace ba::app::oficio::letras;

static int fallas = 0;
#define CHECK(c, m)                                                                                          \
    do {                                                                                                     \
        if (!(c)) {                                                                                          \
            std::printf("FALLA: %s\n", m);                                                                   \
            ++fallas;                                                                                        \
        } else {                                                                                             \
            std::printf("ok: %s\n", m);                                                                      \
        }                                                                                                    \
    } while (0)

namespace {

json d = vacio();
bool va(const char* accion, const json& a = json::object()) {
    const std::string e = aplicar(d, accion, a);
    if (!e.empty()) std::printf("   (%s: %s)\n", accion, e.c_str());
    return e.empty();
}
std::string enPantalla() {
    const json v = vista(d);
    for (const json& e : v["efectos"])
        if (e["grafico"] == "letra")
            return e["que"] == "grafico" ? e["valores"]["estrofa"].get<std::string>() : "";
    return "?";
}
int renglones(const std::string& t) {
    int n = 1;
    for (const char c : t)
        n += c == '\n';
    return n;
}

} // namespace

int main() {
    // --- Cortar una letra ---
    json p = partesDeLetra("Uno\nDos\n\nEstribillo:\nCoro uno\nCoro dos\n\nTres\r\nCuatro\n\n\nCinco", true);
    CHECK(p.size() == 6, "el estribillo escrito una vez va después de cada estrofa");
    CHECK(p[1]["clase"] == "estribillo" && p[3]["texto"] == p[1]["texto"] && p[5]["texto"] == p[1]["texto"],
          "y es el mismo");
    CHECK(p[2]["texto"] == "Tres\nCuatro", "los renglones de Windows no dejan basura");
    CHECK(partesDeLetra("A\n\nCoro: B\n\nC", false).size() == 3, "sin repetirlo queda como se escribió");
    CHECK(partesDeLetra("Coro de voces\nsegundo", true)[0]["texto"] == "Coro de voces\nsegundo",
          "un verso que empieza con «Coro» es letra");
    p = partesDeLetra("[Chorus]\n\nR\n\nVerse 1\nA\n\nVerse 2\nB", true);
    CHECK(p.size() == 5 && p[0]["texto"] == "R" && p[2]["texto"] == "R",
          "una respuesta escrita primero va antes y después");
    p = partesDeLetra("1\n2\n3\n4", true);
    CHECK(p.size() == 2 && p[0]["texto"] == "1\n2" && p[0]["estrofa"] == p[1]["estrofa"],
          "cuatro renglones se reparten dos y dos");
    bool entra = true;
    p = partesDeLetra("a\nb\nc\nd\ne\nf\ng", true);
    for (const json& x : p)
        entra = entra && renglones(x["texto"]) <= kRenglones;
    CHECK(entra, "ninguna lámina pasa de lo que muestra el gráfico");
    CHECK(partesDeLetra("", true).empty() && partesDeLetra("\n \n", true).empty(),
          "una letra vacía no tiene partes");

    std::string largo;
    for (int i = 0; i < 40; ++i)
        largo += "La palabra número " + std::to_string(i) + " de la lectura. ";
    p = partesDeLectura(largo);
    std::string junto;
    bool corto = true;
    for (const json& x : p) {
        const std::string t = x["texto"];
        junto += t + " ";
        corto = corto && t.size() <= static_cast<std::size_t>(kRenglones * (kAncho + 4));
    }
    CHECK(p.size() > 3 && corto, "una lectura larga se reparte en láminas que entran");
    CHECK(junto == largo, "y no pierde ni una palabra");

    // --- La biblioteca y el orden ---
    CHECK(!va("ponerCanto", {{"letra", "x"}}), "un canto sin título no se guarda");
    CHECK(
        va("ponerCanto", {{"titulo", "Entrada"}, {"letra", "E1\n\nCoro:\nR\n\nE2\n\nE3"}, {"agregar", true}}),
        "canto nuevo, y al orden");
    CHECK(va("agregar", {{"tipo", "lectura"}, {"titulo", "Lectura"}, {"cita", "Cita 1"}, {"quien", "Ana"}}),
          "una lectura sin texto");
    CHECK(va("agregar", {{"tipo", "momento"}, {"titulo", "Silencio"}, {"quieto", true}}),
          "un momento quieto");
    CHECK(va("ponerCanto", {{"titulo", "Salida"}, {"letra", "S1"}, {"licencia", "123"}, {"agregar", true}}),
          "otro canto");
    CHECK(d["orden"].size() == 4 && d["biblioteca"].size() == 2, "cada cosa en su lista");
    CHECK(!va("agregar", {{"tipo", "otra"}}), "un tipo que no existe se rechaza");
    const json antes = d;
    CHECK(!va("cambiar", {{"id", "o99"}, {"titulo", "x"}}) && d == antes,
          "un pedido con error no cambia nada");
    CHECK(vista(d)["avisos"]["sinLicencia"] == json::array({"Entrada"}),
          "avisa qué canto no tiene licencia anotada");

    // --- Un domingo ---
    CHECK(enPantalla().empty(), "antes de empezar no se ve nada");
    CHECK(vista(d)["viene"]["titulo"] == "Entrada" && vista(d)["viene"]["texto"] == "E1", "dice qué viene");
    va("siguiente");
    CHECK(enPantalla() == "E1", "la primera estrofa");
    va("siguiente");
    CHECK(enPantalla() == "R", "el estribillo");
    va("siguiente");
    va("repetir");
    CHECK(enPantalla() == "E2", "repetir deja la misma estrofa");
    va("estribillo");
    CHECK(enPantalla() == "R", "el estribillo, pedido a mano");
    va("siguiente");
    CHECK(enPantalla() == "E3", "después sigue donde iba, sin cantarlo dos veces");
    va("quitarLetra");
    CHECK(enPantalla().empty(), "se saca la letra");
    va("anterior");
    CHECK(enPantalla() == "E3", "y vuelve la misma");
    va("siguiente");
    CHECK(enPantalla() == "R", "último estribillo");
    va("siguiente");
    CHECK(enPantalla().empty() && vista(d)["viene"]["titulo"] == "Lectura",
          "al terminar el canto la imagen queda limpia");
    va("siguiente");
    CHECK(vista(d)["efectos"][1]["valores"]["nombre"] == "Ana", "quién lee, en el zócalo");
    va("siguiente");
    CHECK(vista(d)["efectos"][1]["que"] == "ocultar", "el zócalo se va solo");
    va("siguiente");
    CHECK(d["silencio"] == true && vista(d)["viene"]["que"] == "silencio",
          "un momento quieto empieza el silencio");
    CHECK(!va("mostrar", {{"item", d["orden"][3]["id"]}}) && enPantalla().empty(),
          "en silencio no se muestra nada");
    CHECK(!va("siguiente") && d["silencio"] == true, "en silencio, «siguiente» no hace nada ni lo termina");
    va("silencio", {{"si", false}});
    va("siguiente");
    CHECK(enPantalla() == "S1", "el que sigue muestra la letra");
    CHECK(!va("quitar", {{"id", d["orden"][3]["id"]}}), "lo que se está viendo no se quita del orden");

    // --- Cambios a último momento ---
    CHECK(va("mostrar", {{"item", d["orden"][0]["id"]}, {"parte", "p3"}}) && enPantalla() == "E2",
          "se salta a cualquier estrofa");
    CHECK(va("ponerCanto",
             {{"id", d["biblioteca"][0]["id"]}, {"letra", "E1 corregida\n\nE2 corregida\n\nE3"}}) &&
              enPantalla() == "E2 corregida",
          "una corrección llega a la pantalla, en la misma estrofa aunque las partes se corran");
    va("ponerCanto", {{"id", d["biblioteca"][0]["id"]}, {"letra", "Sola"}});
    CHECK(enPantalla() == "Sola", "si esa estrofa ya no existe, queda en la más cercana del mismo canto");
    CHECK(va("mover", {{"id", d["orden"][3]["id"]}, {"antes", d["orden"][0]["id"]}}) &&
              d["orden"][0]["titulo"] == "Salida",
          "se cambia el orden");
    CHECK(va("quitarCanto", {{"id", d["biblioteca"][0]["id"]}}) && d["orden"].size() == 4,
          "borrar del cancionero no toca el orden de hoy");
    va("reiniciar");
    CHECK(d["actual"].is_null() && vista(d)["viene"]["titulo"] == "Salida",
          "para la semana que viene, desde el principio");

    // --- El final ---
    json fin = vacio();
    aplicar(fin, "ponerCanto", {{"titulo", "Uno"}, {"letra", "A"}, {"agregar", true}});
    aplicar(fin, "siguiente", {});
    CHECK(aplicar(fin, "siguiente", {}).empty() && vista(fin)["viene"]["que"] == "fin",
          "el último toque deja la imagen limpia");
    CHECK(!aplicar(fin, "siguiente", {}).empty(), "y después avisa que ya pasó todo");

    // --- La página ---
    json w = vacio();
    aplicar(w, "ponerCanto",
            {{"titulo", "Con dueño"}, {"letra", "secreta"}, {"licencia", "ABC"}, {"agregar", true}});
    aplicar(w, "ponerCanto",
            {{"titulo", "Libre"}, {"letra", "abierta"}, {"publicarLetra", true}, {"agregar", true}});
    aplicar(w, "agregar", {{"tipo", "lectura"}, {"titulo", "L"}, {"quien", "Beto"}});
    aplicar(w, "siguiente", {});
    const std::string pub = publico(w).dump();
    CHECK(pub.find("secreta") == std::string::npos && pub.find("abierta") != std::string::npos,
          "solo sale la letra marcada");
    CHECK(pub.find("ABC") == std::string::npos && pub.find("Beto") == std::string::npos,
          "ni la licencia ni quién lee");
    CHECK(publico(w)["actual"]["parte"].is_null(), "de una letra que no sale tampoco se dice la estrofa");

    // --- Un archivo roto ---
    json roto = {{"orden", "x"}, {"actual", {{"item", "o1"}}}, {"visible", 3}};
    CHECK(vista(roto)["orden"].empty() && aplicar(roto, "silencio", {{"si", true}}).empty(),
          "un archivo roto no rompe nada");
    CHECK(vista(json())["viene"]["que"] == "fin", "sin datos tampoco");

    // --- Como oficio: la biblioteca de otro proyecto, y lo que se publica ---
    const ba::app::oficio::Oficio o = ba::app::oficio::cancionero();
    json otro = o.vacio();
    otro["biblioteca"] = w["biblioteca"];
    const std::string viejo = otro["biblioteca"][0]["id"];
    CHECK(
        o.aplicar(otro, "ponerCanto", {{"titulo", "Nuevo"}, {"letra", "n"}, {"agregar", true}}, {}).empty() &&
            otro["biblioteca"].size() == 3 && otro["biblioteca"][2]["id"] != viejo,
        "un proyecto nuevo no pisa los cantos guardados");
    o.aplicar(otro, "siguiente", {}, {});
    json v = o.vista(otro, {});
    const json r = o.rotulos(v);
    CHECK(r[0]["grafico"] == "letra" && r[0]["valores"]["estrofa"] == "n" && r[1]["ocultar"] == "zocalo",
          "los gráficos, en la forma del motor");

    // --- La pantalla de la sala ---
    const auto pone = [&o, &otro](const char* accion, const json& a) {
        return o.aplicar(otro, accion, a, {});
    };
    const auto enSala = [&o, &otro](const char* grafico) {
        for (const json& x : o.rotulos(o.vista(otro, {})))
            if (x.value("grafico", "") == grafico) return x["valores"];
        return json();
    };
    CHECK(enSala("letra-sala")["texto"] == "n" && enSala("letra-sala")["titulo"] == "Nuevo",
          "la misma letra va a la sala, con el nombre del canto");
    CHECK(enSala("orden-celebracion")["renglones"] == "> Nuevo", "el orden marca por dónde van");
    CHECK(pone("sala", {{"tema", "oscuro"}, {"tamano", 900}, {"mayusculas", true}}).empty() &&
              enSala("letra-sala")["fondo"] == "#000000" && enSala("letra-sala")["tamano"] == 140 &&
              enSala("letra-sala")["mayusculas"] == "si" && enSala("orden-celebracion")["fondo"] == "#000000",
          "el tema y el tamaño, en los dos gráficos");
    CHECK(pone("sala", {{"fondo", "#5a1537"}}).empty() && otro["sala"]["tema"] == "propio",
          "un color a mano es un tema propio");
    CHECK(!pone("sala", {{"letra", "#601a3c"}}).empty() && !pone("sala", {{"fondo", "rojo"}}).empty() &&
              !pone("sala", {{"tema", "x"}}).empty() && otro["sala"]["fondo"] == "#5a1537",
          "los colores que no se leen, o no existen, se rechazan y queda lo de antes");
    CHECK(pone("sala", {{"transmision", false}}).empty() &&
              o.rotulos(o.vista(otro, {}))[0]["ocultar"] == "letra" && enSala("letra-sala")["texto"] == "n",
          "la letra puede quedar solo en la sala");
    CHECK(pone("silencio", {{"si", true}}).empty() && enSala("letra-sala")["texto"] == "" &&
              enSala("letra-sala")["fondo"] == "#5a1537",
          "en silencio la sala queda con el fondo quieto");
    otro["sala"]["lugar"] = 3;
    CHECK(enSala("letra-sala")["lugar"] == "centro" && enSala("letra-sala")["fondo"] == "#5a1537",
          "una opción rota no arrastra a las otras");

    // --- Los colores que se leen, el tamaño y el crédito ---
    pone("sala", {{"fondo", "#55674f"}, {"letra", "#fbfbf4"}, {"acento", "#b98a35"}, {"tamano", 100}});
    CHECK(enSala("letra-sala")["acento"] == "#fbfbf4" && enSala("orden-celebracion")["acento"] == "#fbfbf4",
          "un título que no se leería sobre ese fondo va en el color de la letra");
    CHECK(enSala("orden-celebracion")["tamano"] == 100, "el orden de hoy crece con el tamaño elegido");
    pone("silencio", {{"si", false}});
    pone("sala", {{"credito", true},
                  {"licencia", "CCLI 123"},
                  {"cartel", "Apaguen los celulares"},
                  {"transmision", true}});
    pone("ponerCanto", {{"id", otro["orden"][0]["canto"]}, {"autor", "Ana"}});
    pone("mostrar", {{"item", otro["orden"][0]["id"]}});
    CHECK(enSala("letra-sala")["credito"] == "Nuevo · Ana · CCLI 123",
          "el autor y la licencia, en la primera estrofa");
    pone("quitarLetra", {});
    CHECK(pone("proyector", {{"que", "cartel"}}).empty() &&
              enSala("letra-sala")["texto"] == "Apaguen los celulares" &&
              pone("proyector", {{"que", "negro"}}).empty() && enSala("letra-sala")["negro"] == "si",
          "un cartel, o el proyector en negro");
    pone("mostrar", {{"item", otro["orden"][0]["id"]}});
    CHECK(enSala("letra-sala")["negro"] == "no" && enSala("letra-sala")["texto"] == "n",
          "al cantar vuelve la letra");

    // --- Un canto que no se puede transmitir, entre dos que sí ---
    json tres = o.vacio();
    const auto en3 = [&](const char* accion, const json& a = json::object()) {
        return o.aplicar(tres, accion, a, {});
    };
    for (const char* t : {"A", "B", "C"})
        en3("ponerCanto",
            {{"titulo", t}, {"letra", t}, {"soloSala", std::string(t) == "B"}, {"agregar", true}});
    std::string casas, sala3;
    for (int i = 0; i < 3; ++i) {
        en3("mostrar", {{"item", tres["orden"][i]["id"]}});
        const json r3 = o.rotulos(o.vista(tres, {}));
        casas +=
            r3[0].contains("ocultar") ? std::string("-") : r3[0]["valores"]["estrofa"].get<std::string>();
        sala3 += r3[2]["valores"]["texto"].get<std::string>();
        if (i == 1)
            CHECK(o.vista(tres, {})["privado"]["enCasa"] == "soloSala",
                  "y dice por qué no se ve en las casas");
    }
    CHECK(casas == "A-C" && sala3 == "ABC", "un canto solo para la sala no sale en la transmisión");
    en3("sala", {{"transmision", false}});
    CHECK(o.vista(tres, {})["privado"]["enCasa"] == "apagada",
          "avisa que la letra está apagada para las casas");
    en3("agregar", {{"tipo", "lectura"}, {"titulo", "L"}});
    en3("estrenar");
    CHECK(tres["sala"]["transmision"] == true &&
              o.vista(tres, {})["privado"]["avisos"]["deAntes"] == json::array({"L"}),
          "al repetir, la letra vuelve a salir y las lecturas quedan para revisar");
    CHECK(en3("confirmar").empty() && o.vista(tres, {})["privado"]["avisos"]["deAntes"].empty(),
          "hasta que alguien las confirma");

    // --- Lo que se publica es lo que se ve ---
    json casa = o.vacio();
    const auto enCasa = [&](const char* accion, const json& a = json::object()) {
        return o.aplicar(casa, accion, a, {});
    };
    const auto parte = [&]() { return o.vista(casa, {})["actual"]["parte"]; };
    enCasa("ponerCanto",
           {{"titulo", "X"}, {"letra", "uno\n\ndos"}, {"publicarLetra", true}, {"agregar", true}});
    enCasa("siguiente");
    CHECK(parte() == 0, "la página sigue la estrofa");
    enCasa("quitarLetra");
    CHECK(parte().is_null(), "sin letra en pantalla no la muestra");
    enCasa("anterior"), enCasa("silencio");
    CHECK(parte().is_null(), "en silencio tampoco");
    enCasa("silencio", {{"si", false}});
    enCasa("agregar", {{"tipo", "momento"}, {"titulo", "Bautismo"}, {"noSale", true}});
    enCasa("mostrar", {{"item", casa["orden"][1]["id"]}});
    CHECK(casa["tapado"] == true, "una parte que no se transmite se tapa al llegar");
    enCasa("mostrar", {{"item", casa["orden"][0]["id"]}});
    CHECK(casa["tapado"] == true && parte().is_null(), "y sigue tapada hasta que alguien la destape");
    CHECK(enCasa("tapar", {{"si", false}}).empty() && parte() == 0, "que es a propósito");

    // --- Un toque de más ---
    json dos = o.vacio();
    ba::app::oficio::Momento t;
    t.ahoraMs = 1000000;
    const auto toca = [&](std::int64_t ms) {
        t.ahoraMs += ms;
        return o.aplicar(dos, "siguiente", {}, t);
    };
    for (const char* x : {"Uno", "Dos"})
        o.aplicar(dos, "ponerCanto", {{"titulo", x}, {"letra", x}, {"agregar", true}}, t);
    toca(0), toca(5000);
    CHECK(!toca(300).empty() && dos["visible"] == false,
          "dos toques al final de un canto dejan la pantalla limpia");
    CHECK(toca(3000).empty() && dos["visible"] == true, "y el siguiente, con calma, empieza el otro");

    // --- El minuto de cada parte en la grabación ---
    json boda = o.vacio();
    ba::app::oficio::Momento m;
    m.ahoraMs = 1000000;
    const auto hace = [&](const char* accion, const json& a = json::object()) {
        return o.aplicar(boda, accion, a, m);
    };
    const auto cortes = [&]() { return o.vista(boda, m)["privado"]["cortes"]; };
    for (const char* x : {"Entrada", "Votos", "Firma"})
        hace("agregar", {{"tipo", "momento"}, {"titulo", x}});
    hace("siguiente");
    CHECK(cortes().empty() && !hace("marcar").empty(), "sin grabar no se anota nada");
    m.grabaDesdeMs = 1000000, m.grabaArchivo = "/g/1.mkv", m.ahoraMs += 1000, hace("tramo");
    m.ahoraMs += 59000, hace("siguiente");
    m.ahoraMs += 2000, hace("silencio");
    m.ahoraMs += 88000, hace("silencio", {{"si", false}}), hace("siguiente");
    json c = cortes();
    CHECK(c.size() == 3 && c[0]["titulo"] == "Entrada" && c[0]["desde"] == 0 && c[0]["hasta"] == 60,
          "lo que ya pasaba al empezar a grabar va desde el principio");
    CHECK(c[1]["titulo"] == "Votos" && c[1]["desde"] == 60 && c[1]["hasta"] == 150 && c[2]["hasta"] == 0,
          "cada parte va hasta la que sigue, y la última hasta el final");
    m.ahoraMs = 1000000 + 1920000;
    CHECK(hace("marcar", {{"titulo", "Anillos"}}).empty() &&
              o.vista(boda, m)["privado"]["marcando"] == "Anillos",
          "se marca un momento que no estaba en el orden");
    m.ahoraMs += 300000, hace("marcar");
    c = cortes();
    CHECK(c[0]["titulo"] == "Anillos" && c[0]["desde"] == 1920 && c[0]["hasta"] == 2220 &&
              c[0]["archivo"] == "/g/1.mkv",
          "va primero, con el minuto de la grabación y su archivo");
    CHECK(hace("ajustar", {{"id", c[0]["id"]}, {"desde", 1700}, {"hasta", 1900}}).empty() &&
              cortes()[0]["desde"] == 1700 && cortes()[0]["hasta"] == 1900,
          "se corrige a mano");
    CHECK(!hace("ajustar", {{"id", c[0]["id"]}, {"hasta", 10}}).empty(), "el final no puede ir antes");
    m.ahoraMs = 1000000 + 2400000, hace("tapar");
    m.ahoraMs = 1000000 + 2460000, hace("tapar", {{"si", false}});
    m.ahoraMs = 1000000 + 2500000;
    hace("marcar", {{"titulo", "Antes"}, {"desde", 2300}, {"hasta", 2399}});
    hace("marcar", {{"titulo", "Tapado"}, {"desde", 2390}, {"hasta", 2420}});
    hace("marcar", {{"titulo", "Después"}, {"desde", 2460}, {"hasta", 2490}});
    for (const json& x : cortes())
        if (x["titulo"] == "Tapado" || x["mano"] == true)
            CHECK(x["tapado"] == (x["titulo"] == "Tapado"), "avisa si en ese pedazo se tapó la imagen");
    hace("tapar", {{"alTerminar", true}});
    CHECK(o.vista(boda, m)["privado"]["alTerminar"] == true, "lo tapado para terminar se distingue");
    hace("tapar");
    CHECK(o.vista(boda, m)["privado"]["alTerminar"] == false, "una parte privada no vuelve sola");
    hace("tapar", {{"si", false}});
    for (const char* id : {"Antes", "Tapado", "Después"})
        for (const json& x : cortes())
            if (x["titulo"] == id) hace("desmarcar", {{"id", x["id"]}});
    CHECK(publico(boda).dump().find("/g/") == std::string::npos, "la grabación no sale en la página");
    m.grabaDesdeMs = 0;
    hace("reiniciar");
    CHECK(cortes().size() == 4, "volver al principio no pierde lo marcado de una grabación hecha");
    CHECK(hace("marcar", {{"titulo", "Beso"}, {"desde", 100}, {"hasta", 130}}).empty() &&
              cortes().size() == 5,
          "y se puede sumar otro pedazo después");
    hace("estrenar");
    CHECK(cortes().empty(), "una celebración repetida no trae los minutos de la anterior");

    // --- Traer cantos, la hoja del día y el informe ---
    json b = vacio();
    aplicar(b, "ponerCanto", {{"titulo", "Ya está"}, {"letra", "x"}});
    const json archivos = json::array(
        {{{"nombre", "Canción del alba"}, {"texto", "Uno\n\nEstribillo:\nSí\n\nDos"}},
         {{"nombre", "YA ESTÁ"}, {"texto", "otra"}},
         {{"nombre", "ya está"}, {"texto", "otra"}},
         {{"nombre", "Vacío"}, {"texto", " \n"}},
         {{"nombre", "viejo"},
          {"texto", "Ma\xF1"
                    "ana"}},
         {{"nombre", "s1"},
          {"texto",
           "<song><properties><titles><title>Santo &amp; bueno</title></titles><authors><author>Luz</author>"
           "</authors></properties><lyrics><verse name=\"v1\"><lines>Uno<br/>Dos</lines></verse>"
           "<verse name=\"c\"><lines>Coro uno</lines></verse></lyrics></song>"}}});
    CHECK(traer(b, archivos, "/x", false).empty() && b["biblioteca"].size() == 1 &&
              b["traer"]["entran"].size() == 3,
          "primero dice cuántos entrarían");
    CHECK(b["traer"]["vacios"] == json::array({"Vacío"}) && !b["traer"]["estaban"].empty(),
          "cuáles no, y cuáles ya estaban");
    traer(b, archivos, "/x", true);
    const auto canto = [&b](const std::string& titulo) {
        for (const json& x : b["biblioteca"])
            if (x["titulo"] == titulo) return x;
        return json::object();
    };
    CHECK(canto("Santo & bueno")["autor"] == "Luz" &&
              canto("Santo & bueno")["letra"] == "Uno\nDos\n\nEstribillo:\nCoro uno",
          "uno de OpenLyrics, con su estribillo");
    CHECK(canto("viejo")["letra"] == "Mañana", "uno viejo de Windows, con sus tildes");
    aplicar(b, "agregar", {{"canto", canto("Santo & bueno")["id"]}});
    aplicar(
        b, "agregar",
        {{"tipo", "lectura"}, {"titulo", "Lectura <1>"}, {"quien", "Íñigo"}, {"texto", "En aquel tiempo."}});
    aplicar(b, "ponerCanto",
            {{"clase", "texto"},
             {"titulo", "Oración de siempre"},
             {"cita", "C 1"},
             {"letra", "Te pedimos."},
             {"agregar", true}});
    CHECK(b["orden"][2]["tipo"] == "lectura" && b["orden"][2]["cita"] == "C 1",
          "un texto guardado entra como lectura");
    const std::string hoja = hojaDelDia(b, "Hoy", false);
    CHECK(hoja.find("Lectura &lt;1>") != std::string::npos && hoja.find("Íñigo") != std::string::npos &&
              hoja.find("En aquel tiempo.") != std::string::npos &&
              hoja.find("Coro uno") == std::string::npos,
          "la hoja lleva quién lee y su texto, sin las letras");
    CHECK(hojaDelDia(b, "Hoy", true).find("Coro uno") != std::string::npos, "que salen si se piden");
    aplicar(b, "siguiente", {});
    anotarCantado(b, "2026-12-20"), anotarCantado(b, "2026-12-20"), anotarCantado(b, "2026-12-27");
    const std::string uso = loQueSeCanto(b);
    CHECK(uso.find("\"2026-12-20\";\"Santo & bueno\";\"Luz\"") != std::string::npos &&
              std::count(uso.begin(), uso.end(), '\n') == 3,
          "qué se cantó cada día, una vez por día");

    // Se tapó para terminar y se llega a una parte que no se transmite, o al revés: no vuelve sola.
    json privada = vacio();
    aplicar(privada, "agregar", {{"tipo", "momento"}, {"titulo", "Bendición"}, {"noSale", true}});
    aplicar(privada, "tapar", {{"alTerminar", true}});
    CHECK(privada["alTerminar"] == true, "tapado para terminar");
    aplicar(privada, "siguiente", {});
    CHECK(privada["tapado"] == true && privada["alTerminar"] == false, "la parte privada no vuelve sola");
    aplicar(privada, "tapar", {{"alTerminar", true}});
    CHECK(privada["tapado"] == true && privada["alTerminar"] == false, "tampoco si se tapa de nuevo ahí");

    // «Solo en la sala» gana siempre, aunque también esté tildada la página.
    json reservado = vacio();
    aplicar(reservado, "ponerCanto",
            {{"titulo", "Uno"},
             {"letra", "Verso con dueño"},
             {"publicarLetra", true},
             {"soloSala", true},
             {"agregar", true}});
    aplicar(reservado, "siguiente", {});
    CHECK(publico(reservado).dump().find("Verso con dueño") == std::string::npos,
          "solo en la sala no sale en la página");
    traer(reservado, json::array({{{"nombre", "Dos"}, {"texto", "Otro verso"}}}), "/c", true, true);
    CHECK(reservado["biblioteca"].back()["soloSala"] == true,
          "los que se traen pueden entrar solo para la sala");

    // ================= Lo que encontró la revisión adversarial =================
    const auto hay = [](json& x, const char* accion, const json& a = json::object(), const char* sello = "") {
        const std::string e = aplicar(x, accion, a, sello);
        if (!e.empty()) std::printf("   (%s: %s)\n", accion, e.c_str());
        return e.empty();
    };
    const auto enCasas = [](const json& x) {
        const json v = vista(x);
        for (const json& e : v["efectos"])
            if (e["grafico"] == "letra")
                return e["que"] == "grafico" ? e["valores"]["estrofa"].get<std::string>() : "";
        return std::string("?");
    };
    const auto idDe = [](const json& x, const char* titulo) {
        for (const json& i : x["orden"])
            if (i["titulo"] == titulo) return i["id"].get<std::string>();
        return std::string();
    };
    const auto guardado = [](const json& x, const char* titulo) {
        for (const json& c : x["biblioteca"])
            if (c["titulo"] == titulo) return c["id"].get<std::string>();
        return std::string();
    };

    // 3. Quitar la parte en la que se está parado no manda el botón grande al principio.
    json q = vacio();
    hay(q, "ponerCanto", {{"titulo", "Canto 1"}, {"letra", "uno a\n\nuno b"}, {"agregar", true}});
    hay(q, "agregar", {{"tipo", "lectura"}, {"titulo", "Lectura 1"}});
    hay(q, "ponerCanto", {{"titulo", "Canto 2"}, {"letra", "dos a"}, {"agregar", true}});
    hay(q, "ponerCanto", {{"titulo", "Canto 3"}, {"letra", "tres"}, {"agregar", true}});
    hay(q, "siguiente"), hay(q, "siguiente"), hay(q, "siguiente");
    hay(q, "quitar", {{"id", idDe(q, "Lectura 1")}});
    CHECK(vista(q)["viene"]["titulo"] == "Canto 2" && enCasas(q).empty(),
          "quitar lo que sigue pasa el lugar a la que seguía, sin mostrarla");
    hay(q, "siguiente");
    CHECK(enCasas(q) == "dos a", "y el botón grande muestra esa, no el primer canto");
    hay(q, "agregar", {{"tipo", "momento"}, {"titulo", "Saludo"}, {"antes", idDe(q, "Canto 3")}});
    hay(q, "siguiente"), hay(q, "siguiente");
    CHECK(vista(q)["actual"]["item"] == idDe(q, "Saludo"), "(un momento en curso)");
    hay(q, "quitar", {{"id", idDe(q, "Saludo")}});
    CHECK(vista(q)["viene"]["titulo"] == "Canto 3" && enCasas(q).empty(),
          "quitar el momento en curso pasa a lo que sigue");
    hay(q, "siguiente"), hay(q, "siguiente");
    hay(q, "agregar", {{"tipo", "momento"}, {"titulo", "Despedida"}});
    hay(q, "siguiente");
    hay(q, "quitar", {{"id", idDe(q, "Despedida")}});
    CHECK(vista(q)["viene"]["que"] == "fin", "quitar el último en curso deja el orden terminado");

    // 5. «Que siga este»: entre dos cantos entra antes del que seguía; con uno en curso, después.
    json s5 = vacio();
    for (const char* t : {"Canto 1", "Canto 2", "Canto 3"})
        hay(s5, "ponerCanto",
            {{"titulo", t}, {"letra", std::string(t) + " a\n\n" + t + " b"}, {"agregar", true}});
    hay(s5, "ponerCanto", {{"titulo", "Imprevisto"}, {"letra", "impro"}});
    hay(s5, "siguiente"), hay(s5, "siguiente"), hay(s5, "siguiente");
    hay(s5, "agregar", {{"canto", guardado(s5, "Imprevisto")}, {"aContinuacion", true}});
    CHECK(vista(s5)["viene"]["titulo"] == "Imprevisto",
          "con la pantalla limpia, el botón dice «Sigue: Imprevisto»");
    hay(s5, "siguiente");
    CHECK(enCasas(s5) == "impro", "y lo muestra");
    hay(s5, "siguiente"), hay(s5, "siguiente");
    CHECK(enCasas(s5) == "Canto 2 a", "después sigue el que venía");
    hay(s5, "agregar", {{"canto", guardado(s5, "Imprevisto")}, {"aContinuacion", true}});
    hay(s5, "siguiente");
    CHECK(enCasas(s5) == "Canto 2 b", "con un canto en curso, se termina ese");
    hay(s5, "siguiente"), hay(s5, "siguiente");
    CHECK(enCasas(s5) == "impro", "y el imprevisto va después");

    // 4. Lo que no se transmite no dice su nombre en la página, y al repetir queda para revisar.
    json s4 = vacio();
    hay(s4, "agregar", {{"tipo", "momento"}, {"titulo", "Bautismo de Juana Pérez"}, {"noSale", true}});
    hay(s4, "agregar", {{"tipo", "lectura"}, {"titulo", "Lectura"}, {"cita", "Jn 1"}, {"noSale", true}});
    CHECK(publico(s4).dump().find("Juana") == std::string::npos &&
              publico(s4).dump().find("Jn 1") == std::string::npos,
          "antes de empezar, ni el título ni la cita");
    hay(s4, "siguiente");
    CHECK(publico(s4)["actual"]["item"] == idDe(s4, "Bautismo de Juana Pérez") &&
              publico(s4).dump().find("Juana") == std::string::npos,
          "tampoco en «Ahora»");
    hay(s4, "estrenar");
    CHECK(vista(s4)["avisos"]["deAntes"].size() == 2,
          "al repetir, los momentos quedan para revisar como las lecturas");

    // 9. Lo que una persona destapó no se vuelve a tapar en la parte siguiente; volver a entrar, sí.
    json s9 = vacio();
    hay(s9, "agregar",
        {{"tipo", "lectura"}, {"titulo", "Privada"}, {"texto", "uno.\ndos.\ntres."}, {"noSale", true}});
    hay(s9, "ponerCanto", {{"titulo", "Después"}, {"letra", "d"}, {"agregar", true}});
    hay(s9, "siguiente");
    CHECK(s9["tapado"] == true, "al llegar se tapa");
    hay(s9, "tapar", {{"si", false}});
    hay(s9, "siguiente");
    CHECK(s9["tapado"] == false, "destapado, la parte siguiente sigue destapada");
    hay(s9, "anterior"), hay(s9, "repetir");
    CHECK(s9["tapado"] == false, "también con «anterior» y «repetir»");
    hay(s9, "mostrar", {{"item", idDe(s9, "Después")}});
    hay(s9, "mostrar", {{"item", idDe(s9, "Privada")}});
    CHECK(s9["tapado"] == true, "volver a entrar desde otra parte tapa de nuevo");

    // 10. Con la pantalla limpia entre dos cantos, «anterior» vuelve a la última estrofa del que terminó.
    json s10 = vacio();
    hay(s10, "ponerCanto", {{"titulo", "Uno"}, {"letra", "uno a\n\nuno b"}, {"agregar", true}});
    hay(s10, "ponerCanto", {{"titulo", "Dos"}, {"letra", "dos a"}, {"agregar", true}});
    hay(s10, "siguiente"), hay(s10, "siguiente"), hay(s10, "siguiente");
    CHECK(enCasas(s10).empty() && vista(s10)["atras"] == true, "limpia, y el botón «Anterior» está");
    CHECK(hay(s10, "anterior") && enCasas(s10) == "uno b",
          "«anterior» muestra la última estrofa del que terminó");
    hay(s10, "siguiente"), hay(s10, "siguiente");
    CHECK(enCasas(s10) == "dos a", "y el botón grande sigue como antes");

    // «Anterior» en la primera estrofa hace como «siguiente» al final: limpia y después vuelve al de antes.
    CHECK(enCasas(s10) == "dos a" && vista(s10)["atras"] == true,
          "en la primera estrofa con un canto antes, «Anterior» está");
    CHECK(hay(s10, "anterior") && enCasas(s10).empty() && vista(s10)["viene"]["titulo"] == "Dos",
          "el primer toque deja la pantalla limpia, parado antes de ese canto");
    CHECK(hay(s10, "anterior") && enCasas(s10) == "uno b",
          "el segundo vuelve a la última estrofa del anterior");
    hay(s10, "mostrar", {{"item", s10["orden"][0]["id"]}});
    CHECK(enCasas(s10) == "uno a" && vista(s10)["atras"] == false && !hay(s10, "anterior") &&
              enCasas(s10) == "uno a",
          "en la primera estrofa del primer canto, «Anterior» queda apagado y no hace nada");

    // 8. Corregir la letra en vivo conserva la estrofa por su texto.
    json s8 = vacio();
    hay(s8, "ponerCanto", {{"titulo", "C"}, {"letra", "a1\n\nb1\n\nc1\n\nd1"}, {"agregar", true}});
    hay(s8, "ponerCanto", {{"titulo", "Z"}, {"letra", "zeta"}, {"agregar", true}});
    hay(s8, "siguiente"), hay(s8, "siguiente"), hay(s8, "siguiente");
    hay(s8, "ponerCanto", {{"id", guardado(s8, "C")}, {"letra", "intro\n\na1\n\nb1\n\nc1\n\nd1"}});
    CHECK(enCasas(s8) == "c1", "sumar una estrofa al principio no cambia la que se ve");
    hay(s8, "ponerCanto", {{"id", guardado(s8, "C")}, {"letra", "a1 b1\n\nc1 d1"}});
    CHECK(enCasas(s8) == "c1 d1", "juntar dos deja la que la contiene");
    hay(s8, "siguiente");
    CHECK(enCasas(s8).empty() && vista(s8)["viene"]["titulo"] == "Z",
          "y el canto termina, sin saltear al siguiente");

    // 2. Un proyecto armado en otra computadora: autor, registro y letra de su canto, no de otro.
    json a = vacio();
    hay(a, "ponerCanto",
        {{"titulo", "Santo"},
         {"letra", "santo santo\n\nsanto dos"},
         {"autor", "Autora A"},
         {"agregar", true}},
        "maquinaA");
    json bb = vacio();
    hay(bb, "ponerCanto",
        {{"titulo", "Otro de acá"}, {"letra", "letra de otro\n\nsegunda"}, {"autor", "Autor B"}}, "maquinaB");
    CHECK(a["biblioteca"][0]["id"] != bb["biblioteca"][0]["id"], "los ids no se repiten entre computadoras");
    json deAntes = a;
    deAntes["orden"][0]["canto"] =
        bb["biblioteca"][0]["id"]; // un proyecto de antes, con el número que chocaba
    for (const char* k : {"autor", "licencia", "letra"})
        deAntes["orden"][0].erase(k);
    deAntes["biblioteca"] = bb["biblioteca"];
    hay(deAntes, "sala", {{"credito", true}});
    hay(deAntes, "siguiente");
    std::string credito;
    const json vdeAntes = vista(deAntes);
    for (const json& e : vdeAntes["efectos"])
        if (e["grafico"] == "letra-sala") credito = e["valores"]["credito"];
    CHECK(credito == "Santo", "un proyecto viejo no toma el autor del otro canto");
    json otra = a;
    otra["biblioteca"] = bb["biblioteca"];
    hay(otra, "sala", {{"credito", true}});
    hay(otra, "siguiente");
    const json votra = vista(otra);
    for (const json& e : votra["efectos"])
        if (e["grafico"] == "letra-sala") credito = e["valores"]["credito"];
    CHECK(credito == "Santo · Autora A", "uno nuevo lleva su autor");
    anotarCantado(otra, "2026-12-27", "maquinaB2");
    const std::string informe = loQueSeCanto(otra);
    CHECK(informe.find("\"Santo\";\"Autora A\"") != std::string::npos &&
              informe.find("Otro de") == std::string::npos,
          "«Lo que se cantó» anota el que se cantó, y queda guardado en esta computadora");
    hay(otra, "ponerCanto", {{"id", guardado(otra, "Otro de acá")}, {"autor", "Autor B corregido"}});
    CHECK(otra["orden"][0]["titulo"] == "Santo" && enCasas(otra) == "santo santo",
          "corregir el otro canto no cambia la letra que se ve");
    json mismo = vacio();
    hay(mismo, "ponerCanto", {{"titulo", "Borrado"}, {"letra", "x"}}, "t1");
    const std::string borrado = mismo["biblioteca"][0]["id"];
    hay(mismo, "quitarCanto", {{"id", borrado}});
    hay(mismo, "ponerCanto", {{"titulo", "Nuevo"}, {"letra", "y"}}, "t2");
    CHECK(mismo["biblioteca"][0]["id"] != borrado, "el id de un canto borrado no se vuelve a usar");

    // 6. Las letras como vienen pegadas.
    const auto textos = [](const json& partes) {
        std::string t;
        for (const json& x : partes)
            t += (t.empty() ? "" : "|") + x["texto"].get<std::string>();
        return t;
    };
    CHECK(textos(partesDeLetra("Estribillo:\nR\n\nE1\n\nEstribillo:\n\nE2", true)) == "R|E1|R|E2",
          "un «Estribillo:» suelto repite el estribillo ahí, y no le cambia la clase a lo que sigue");
    CHECK(textos(partesDeLetra("Verso 1\nA\n\nPre-Coro\nB\n\nCoro\nC\n\nVerso 2\nD\n\nCoro\n\nVerso 3\nE",
                               true)) == "A|B|C|D|C|E",
          "el pre-estribillo va antes del coro y su rótulo no se proyecta");
    CHECK(textos(partesDeLetra("Verso 1\nA\n\nCoro\nC\n\nVerso 2\nD\n\nCoro\n\nPuente\nP\n\nCoro", true)) ==
              "A|C|D|C|P|C",
          "el coro de después del puente está");
    CHECK(textos(partesDeLetra("(Coro)\nC\n\nCORO x2\nC2\n\nIntro\nx\n\nVerse 1 (2x)\ny\n\nVerso I\nz",
                               false)) == "C|C2|x|y|z",
          "los rótulos comunes, en los dos idiomas, no se proyectan");
    CHECK(
        textos(partesDeLetra("Verso 1\nA\n\nPre-coro\nB\n\nCoro\nC\n\nVerso 2\nD", true)) == "A|B|C|D|B|C" ||
            textos(partesDeLetra("Verso 1\nA\n\nPre-coro\nB\n\nCoro\nC\n\nVerso 2\nD", true)) == "A|B|C|D|C",
        "un coro escrito una vez va después del pre-estribillo, no antes");
    CHECK(textos(partesDeLetra("Coro de ángeles\ncanta\n\nFinalmente\nllega", true)) ==
              "Coro de ángeles\ncanta|Finalmente\nllega",
          "un verso que empieza como un rótulo es letra");
    json s6 = vacio();
    hay(s6, "muestra", {{"letra", "Estribillo:\nR\n\nE1\n\nE2"}});
    CHECK(s6["muestra"].size() == 5, "la ficha muestra cómo queda antes de guardar");
    hay(s6, "ponerCanto", {{"titulo", "T"}, {"letra", "x"}});
    CHECK(!s6.contains("muestra"), "y se cierra al guardar");

    // 7. En mayúsculas, la estrofa se reparte antes de que falte un renglón en las casas.
    p = partesDeLetra(
        "SANTO SANTO SANTO SEÑOR DEL UNIVERSO LLENO ESTA\nEL CIELO Y LA TIERRA DE TU GLORIA Y DE TU PODER\n"
        "HOSANNA EN EL CIELO BENDITO EL QUE VIENE EN NOMBRE",
        true);
    CHECK(p.size() >= 2, "tres renglones largos en mayúsculas van en más de una pantalla");
    CHECK(partesDeLetra(
              "Santo santo santo Señor del universo lleno está\nel cielo y la tierra de tu gloria y de tu "
              "poder\nhosanna en el cielo bendito el que viene en nombre",
              true)
                  .size() == 1,
          "en minúsculas siguen entrando en una");

    // 11. OpenLyrics como lo guarda OpenLP: comentarios, dos lenguas, entidades y el orden.
    const json ol = cantoDeArchivo(
        "x",
        "<?xml version='1.0' encoding='UTF-8'?>\n<song xmlns=\"http://openlyrics.info/namespace/2009/song\" "
        "version=\"0.8\" createdIn=\"OpenLP 2.4.6\"><properties><titles><title>Tu fidelidad</title></titles>"
        "<authors><author>M W</author><author type=\"words\">T O</author></authors><verseOrder>v1 c1 v2 c1 "
        "b1 c1"
        "</verseOrder><ccliNo>123</ccliNo></properties><lyrics>\n<verse name=\"v1\" lang=\"es\">\n  "
        "<lines>Tu "
        "fidelidad&#8217;s<br/>es grande</lines>\n</verse>\n<verse name=\"v1\" lang=\"en\"><lines>Great "
        "is</lines>"
        "</verse><verse name=\"c1\" lang=\"es\"><lines><comment>con fuerza</comment>Coro uno<br/>\n   "
        "sigue</lines>"
        "</verse><verse name=\"v2\" lang=\"es\"><lines>Dos</lines></verse><verse name=\"b1\" "
        "lang=\"es\"><lines>Ven, "
        "Señor</lines></verse></lyrics></song>");
    const std::string ollet = ol["letra"];
    CHECK(ollet.find("con fuerza") == std::string::npos && ollet.find("Great") == std::string::npos &&
              ollet.find("&#") == std::string::npos &&
              ollet.find("fidelidad\xE2\x80\x99s") != std::string::npos,
          "sin comentarios, en una lengua y sin entidades");
    CHECK(textos(partesDeLetra(ollet, ol.value("estribilloSiempre", true))) ==
              "Tu fidelidad\xE2\x80\x99s\nes grande|Coro uno\nsigue|Dos|Coro uno\nsigue|Ven, Señor|Coro "
              "uno\nsigue",
          "y en el orden del archivo");
    CHECK(ol["autor"] == "M W, T O" && ol["licencia"] == "CCLI 123", "con sus autores y su número de CCLI");

    // 12. «Lo que se cantó» cuenta lo que se muestra; un ensayo, no.
    const ba::app::oficio::Oficio of = ba::app::oficio::cancionero();
    ba::app::oficio::Momento ahora;
    ahora.ahoraMs = 1'766'000'000'000LL, ahora.dia = "2026-12-27";
    ba::app::oficio::Mesa mesa(of);
    const auto hacerEn = [&mesa, &ahora](const char* accion, const json& a = json::object()) {
        ahora.ahoraMs += 3000;
        return mesa.hacer(accion, a, ahora);
    };
    hacerEn("ponerCanto", {{"titulo", "Solo en la pared"}, {"letra", "a1"}, {"agregar", true}});
    hacerEn("ponerCanto", {{"titulo", "Ensayado"}, {"letra", "e1"}, {"agregar", true}});
    hacerEn("siguiente");
    CHECK(loQueSeCanto(mesa.datos()).find("Solo en la pared") != std::string::npos,
          "un canto mostrado sin transmitir ni grabar cuenta");
    hacerEn("ensayo", {{"si", true}});
    hacerEn("siguiente"), hacerEn("siguiente");
    CHECK(loQueSeCanto(mesa.datos()).find("Ensayado") == std::string::npos, "en un ensayo no cuenta");

    // 16. El asistente puede tapar pero no destapar.
    ba::app::oficio::Momento afuera = ahora;
    afuera.deAfuera = true;
    afuera.ahoraMs += 10000;
    CHECK(mesa.hacer("tapar", {{"si", true}}, afuera).empty(), "desde afuera se puede tapar");
    afuera.ahoraMs += 3000;
    CHECK(!mesa.hacer("tapar", {{"si", false}}, afuera).empty() && mesa.datos()["tapado"] == true,
          "pero no destapar");

    // 17 y 18. Lo elegido para hoy manda sobre lo guardado.
    json s18 = vacio();
    hay(s18, "ponerCanto", {{"titulo", "C"}, {"letra", "a1\n\nb1"}, {"agregar", true}});
    hay(s18, "cambiar", {{"id", s18["orden"][0]["id"]}, {"soloSala", true}, {"noSale", true}});
    hay(s18, "ponerCanto", {{"id", guardado(s18, "C")}, {"autor", "x"}});
    CHECK(s18["orden"][0]["soloSala"] == true && s18["orden"][0]["noSale"] == true &&
              s18["biblioteca"][0]["soloSala"] == false,
          "«solo en la sala» y «no se transmite» de hoy no se pierden al corregir el canto, ni lo cambian");

    v.erase("privado");
    CHECK(v.size() == 2 && v.dump().find("\"n\"") == std::string::npos, "sin lo privado, la letra no sale");

    std::printf(fallas ? "\n%d fallas\n" : "\ntodo bien\n", fallas);
    return fallas ? 1 : 0;
}
