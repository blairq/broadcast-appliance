// ============================================================================
// src/app/tests/test_oficio_agenda.cpp — la agenda de charlas (oficio/Agenda.hpp)
//
//   1. Un día que se atrasa: lo que sigue se corre, la pausa absorbe y vuelve solo.
//   2. Nada empieza antes de lo anunciado; lo fijo no se mueve y dice cuánto falta.
//   3. Cada sala y cada día, por su lado.
//   4. Empezar, terminar, volver, sumar, recuperar, mover y cancelar.
//   5. Lo público no trae nada privado.
//   6. Los auspiciantes: veces y tiempo en pantalla.
//   7. El programa pegado de una planilla, dos salas en una computadora, volver atrás y los paneles.
//   8. Lo que ve el programa: la vista, el nombre en pantalla y dónde quedó cada charla en la grabación.
//   9. Lo que encontró la revisión adversarial: una sola sala, dos sin elegir, nombres, planillas, toques
//      por error, la pausa y «Repetir».
//
// Puro: el reloj es un número.
// ============================================================================
#include <cstdio>
#include <string>

#include "oficio/Agenda.hpp"
#include "oficio/Oficio.hpp"

using namespace ba::oficio;
using json = nlohmann::json;

namespace {

int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)

constexpr int64_t M = 60 * 1000;
constexpr int64_t DIA = 24 * 60 * M;

/// La medianoche del 14 es 100 días; la del 15, 101.
agenda::Momento a(int dia, int hora, int minuto) {
    agenda::Momento m;
    m.ahoraMs = (100 + dia - 14) * DIA + (hora * 60 + minuto) * M;
    m.medianoche = [](const std::string& d) { return (100 + std::stoll(d.substr(8)) - 14) * DIA; };
    return m;
}

struct Agenda {
    json datos;
    json ultimo;
    bool hacer(const std::string& accion, const json& args, const agenda::Momento& m) {
        ultimo = agenda::aplicar(datos, accion, args, m);
        if (ultimo["ok"].get<bool>()) datos = ultimo["datos"];
        return ultimo["ok"].get<bool>();
    }
};
json charla(const json& vista, const std::string& id) {
    for (const json& c : vista["charlas"])
        if (c["id"] == id) return c;
    return json::object();
}

Agenda unDia() {
    Agenda g;
    const bool ok = g.hacer("cargar", {{"charlas", json::array({
        {{"titulo", "Apertura"}, {"tipo", "apertura"}, {"dia", "2026-05-14"}, {"hora", "09:00"}, {"minutos", 15}},                    // c1
        {{"titulo", "Una"}, {"quien", "Ana"}, {"minutos", 45}, {"preguntasMin", 10}, {"contacto", "ana@ejemplo.org"}, {"nota", "nerviosa"}}, // c2 09:15
        {{"titulo", "Café"}, {"tipo", "pausa"}, {"minutos", 30}, {"minimo", 15}},                                                     // c3 10:00
        {{"titulo", "Dos"}, {"quien", "Bruno"}, {"minutos", 30}, {"preguntasMin", 10}},                                               // c4 10:30
        {{"titulo", "Satélite"}, {"minutos", 30}, {"fija", true}},                                                                    // c5 11:00
        {{"titulo", "Tres"}, {"minutos", 30}, {"preguntasMin", 8}},                                                                   // c6 11:30
    })}}, a(14, 8, 0));
    CHECK(ok, "carga el programa entero");
    return g;
}

void elAtrasoSeCorre() {
    Agenda g = unDia();
    json v = agenda::calcular(g.datos, a(14, 8, 0));
    CHECK(charla(v, "c2")["hora"] == "09:15", "sin hora, va después de la anterior");
    CHECK(charla(v, "c6")["horaEstimada"] == "11:30", "a la hora anunciada");

    // La apertura arranca 20 minutos tarde: la pausa de 30 absorbe 15 y quedan 5.
    v = agenda::calcular(g.datos, a(14, 9, 20));
    CHECK(charla(v, "c1")["atrasoMin"] == 20, "nadie la empezó: es desde ahora");
    CHECK(g.hacer("empezar", json::object(), a(14, 9, 20)) && g.ultimo["id"] == "c1", "sin id, la que sigue");
    v = agenda::calcular(g.datos, a(14, 9, 21));
    CHECK(charla(v, "c2")["horaEstimada"] == "09:35", "se corre la que sigue");
    CHECK(charla(v, "c3")["horaEstimada"] == "10:20", "y la pausa");
    CHECK(charla(v, "c4")["horaEstimada"] == "10:35", "la pausa absorbió 15 minutos");
    CHECK(charla(v, "c5")["horaEstimada"] == "11:00", "la fija no se mueve");
    CHECK(charla(v, "c5")["faltanMin"] == 5, "pero dice que faltan 5");
    CHECK(v["filas"][0]["atrasoMin"] == 20, "el atraso de la que sigue");

    // La apertura se hace corta: se recupera solo, sin pasarse de lo anunciado.
    CHECK(g.hacer("empezar", {{"id", "c2"}}, a(14, 9, 25)), "empieza la segunda");
    v = agenda::calcular(g.datos, a(14, 9, 25));
    CHECK(charla(v, "c1")["estado"] == "hecho" && charla(v, "c1")["terminoMs"] == a(14, 9, 25).ahoraMs, "terminó la que estaba");
    CHECK(charla(v, "c4")["horaEstimada"] == "10:30", "la pausa alcanzó");
    CHECK(charla(v, "c2")["preguntasMs"] == a(14, 10, 0).ahoraMs, "las preguntas, los últimos 10");
    CHECK(charla(v, "c2")["terminaMs"] == a(14, 10, 10).ahoraMs, "el reloj del orador");

    // Se pasa del tiempo: el reloj no se mueve, lo que sigue sí.
    v = agenda::calcular(g.datos, a(14, 10, 40));
    CHECK(charla(v, "c2")["terminaMs"] == a(14, 10, 10).ahoraMs, "se pasó: el reloj queda donde estaba");
    CHECK(charla(v, "c3")["horaEstimada"] == "10:40" && charla(v, "c4")["horaEstimada"] == "10:55", "todo se corre");

    // Termina temprano: nada se adelanta.
    CHECK(g.hacer("terminar", json::object(), a(14, 9, 40)), "termina");
    CHECK(charla(agenda::calcular(g.datos, a(14, 9, 40)), "c3")["horaEstimada"] == "10:00", "no se adelanta");
    CHECK(!g.hacer("terminar", json::object(), a(14, 9, 41)), "ya no hay ninguna");
}

void salasYDias() {
    Agenda g;
    for (const char* sala : {"Auditorio", "Taller"})
        for (const char* dia : {"2026-05-14", "2026-05-15"})
            for (const char* hora : {"10:00", "10:30"})
                CHECK(g.hacer("agregar", {{"titulo", std::string(sala) + dia + hora}, {"sala", sala}, {"dia", dia}, {"hora", hora}}, a(14, 9, 0)), "agrega");
    json v = agenda::calcular(g.datos, a(14, 9, 0));
    CHECK(v["charlas"][0]["sala"] == "Auditorio" && v["charlas"][1]["sala"] == "Taller", "por hora y después por sala");
    CHECK(v["filas"].size() == 4, "una fila por día y sala");
    CHECK(g.hacer("empezar", {{"sala", "Taller"}}, a(14, 10, 20)), "empieza el taller");
    v = agenda::calcular(g.datos, a(14, 10, 5));
    int corridas = 0;
    for (const json& c : v["charlas"])
        if (c["sala"] == "Taller" ? c["dia"] == "2026-05-15" : c["dia"] == "2026-05-15") corridas += c["atrasoMin"] != 0;
    CHECK(corridas == 0, "el otro día no se entera");
    CHECK(g.hacer("empezar", {{"sala", "Auditorio"}}, a(14, 10, 21)), "la otra sala empieza sin cortar a esta");
    v = agenda::calcular(g.datos, a(14, 10, 22));
    CHECK(v["actuales"].size() == 2, "dos a la vez");
    // Un día viejo que quedó sin marcar no se corre hasta hoy.
    CHECK(charla(agenda::calcular(unDia().datos, a(15, 10, 0)), "c1")["atrasoMin"] == 0, "ayer quedó como estaba");
}

void acciones() {
    Agenda g = unDia();
    CHECK(g.hacer("empezar", {{"id", "c1"}}, a(14, 9, 10)), "empieza");
    CHECK(!g.hacer("empezar", {{"id", "c1"}}, a(14, 9, 11)), "no dos veces");
    CHECK(!g.hacer("quitar", {{"id", "c1"}}, a(14, 9, 11)), "en curso no se quita");
    CHECK(g.hacer("volver", {{"id", "c1"}}, a(14, 9, 11)), "deshace el empezar");
    CHECK(charla(agenda::calcular(g.datos, a(14, 9, 0)), "c1")["empezoMs"] == 0, "como si nada");
    CHECK(g.hacer("empezar", {{"id", "c1"}}, a(14, 9, 10)), "empieza de nuevo");
    CHECK(g.hacer("sumar", {{"minutos", 5}}, a(14, 9, 12)), "cinco más");
    CHECK(charla(agenda::calcular(g.datos, a(14, 9, 12)), "c1")["terminaMs"] == a(14, 9, 30).ahoraMs, "el reloj se estira");
    CHECK(!g.hacer("sumar", {{"minutos", -60}}, a(14, 9, 12)), "no se le puede sacar más de lo que tiene");

    // 09:30 en vez de 09:15: 15 de atraso. Las preguntas ceden hasta la mitad: 5 + 5 + 4.
    CHECK(g.hacer("recuperar", json::object(), a(14, 9, 12)), "recupera");
    json v = agenda::calcular(g.datos, a(14, 9, 12));
    CHECK(charla(v, "c2")["recorteMin"] == 5 && charla(v, "c4")["recorteMin"] == 5 && charla(v, "c6")["recorteMin"] == 4, "de las preguntas");
    CHECK(charla(v, "c2")["finMs"] == a(14, 10, 10).ahoraMs, "la charla termina antes");
    CHECK(g.hacer("soltar", json::object(), a(14, 9, 13)) && charla(g.datos, "c2")["recorteMin"] == 0, "y se devuelven");

    g = unDia();
    CHECK(g.hacer("mover", {{"id", "c2"}, {"pasos", 1}}, a(14, 8, 0)), "la charla y el café cambian");
    CHECK(charla(g.datos, "c3")["hora"] == "09:15" && charla(g.datos, "c2")["hora"] == "09:45", "cada una toma su turno");
    CHECK(!g.hacer("mover", {{"id", "c4"}, {"pasos", 1}}, a(14, 8, 0)), "la fija no se mueve");
    CHECK(!g.hacer("mover", {{"id", "c1"}, {"pasos", -1}}, a(14, 8, 0)), "es la primera");
    CHECK(g.hacer("cancelar", {{"id", "c4"}}, a(14, 8, 0)), "cancela");
    CHECK(!g.hacer("agregar", {{"titulo", "Mal"}, {"hora", "25:00"}}, a(14, 8, 0)), "una hora que no existe");
    CHECK(!g.hacer("agregar", {{"titulo", "Mal"}, {"minutos", 10}, {"preguntasMin", 10}}, a(14, 8, 0)), "todo preguntas");
    CHECK(!g.hacer("bailar", json::object(), a(14, 8, 0)), "una acción que no existe");
    CHECK(agenda::calcular(json(), a(14, 8, 0))["actual"].is_null(), "sin datos, vacía");
}

void loPublico() {
    Agenda g = unDia();
    g.hacer("cambiar", {{"id", "c2"}, {"documento", "doc-1"}}, a(14, 8, 0));
    g.hacer("prueba", {{"id", "c2"}, {"prueba", "problema"}, {"nota", "eco"}}, a(14, 8, 0));
    g.hacer("auspiciante", {{"nombre", "Molino Sur"}}, a(14, 8, 0));
    json p = agenda::publico(g.datos, a(14, 8, 0));
    CHECK(p["sinPublicar"] == json::array({"doc-1"}), "las láminas sin permiso, para que la base las saque");
    p.erase("sinPublicar"); // no la publica (PaginaPropia)
    for (const char* secreto : {"ana@ejemplo.org", "nerviosa", "doc-1", "eco", "prueba", "contacto", "veces", "segundos"})
        CHECK(p.dump().find(secreto) == std::string::npos, secreto);
    g.hacer("cambiar", {{"id", "c2"}, {"publicarDocumento", true}}, a(14, 8, 0));
    p = agenda::publico(g.datos, a(14, 8, 0));
    CHECK(charla(p, "c2")["documento"] == "doc-1", "con permiso, sí");
    CHECK(p["sinPublicar"].empty(), "y no se saca");

    g.hacer("cambiar", {{"id", "c2"}, {"video", "https://ejemplo.invalid/v"}}, a(14, 8, 0));
    CHECK(charla(agenda::publico(g.datos, a(14, 8, 0)), "c2")["video"] == "", "un video cargado sin permiso no sale en la página");
    g.hacer("cambiar", {{"id", "c2"}, {"publicarVideo", true}}, a(14, 8, 0));
    CHECK(charla(agenda::publico(g.datos, a(14, 8, 0)), "c2")["video"] == "https://ejemplo.invalid/v", "con permiso, sí");
    g.hacer("cambiar", {{"id", "c2"}, {"publicarVideo", false}}, a(14, 8, 0));
    CHECK(charla(agenda::publico(g.datos, a(14, 8, 0)), "c2")["video"] == "", "si lo retira, se va");
    CHECK(p["auspiciantes"][0]["nombre"] == "Molino Sur", "el auspiciante sale");
}

void auspiciantes() {
    Agenda g = unDia();
    CHECK(g.hacer("auspiciante", {{"nombre", "Molino Sur"}}, a(14, 8, 0)), "suma");
    const std::string id = g.ultimo["id"];
    g.hacer("auspicio", {{"id", id}, {"puesto", true}}, a(14, 9, 0));
    g.hacer("auspicio", {{"id", id}, {"puesto", true}}, a(14, 9, 1)); // ya estaba: no cuenta de nuevo
    CHECK(agenda::calcular(g.datos, a(14, 9, 2))["auspiciantes"][0]["total"] == 120, "mientras está puesto, corre");
    g.hacer("auspicio", {{"id", id}, {"puesto", false}}, a(14, 9, 3));
    g.hacer("auspicio", {{"id", id}}, a(14, 10, 0));
    g.hacer("auspicio", {{"id", id}}, a(14, 10, 1));
    const json s = g.datos["auspiciantes"][0];
    CHECK(s["veces"] == 2 && s["segundos"] == 240, "dos veces, cuatro minutos");
}

/// Con su escena dicha, se cuenta solo: la que ve el público entra y la que no, sale.
void auspiciantesPorEscena() {
    Agenda g = unDia();
    const auto vivo = [](int h, int mi) {
        agenda::Momento m = a(14, h, mi);
        m.transmiteDesdeMs = a(14, 8, 30).ahoraMs;
        return m;
    };
    g.hacer("auspiciante", {{"nombre", "Molino Sur"}, {"escena", "Marcas"}, {"logo", "img/molino.png"}}, a(14, 8, 0));
    g.hacer("auspiciante", {{"nombre", "Banco Ribera"}}, a(14, 8, 0));
    const auto cuenta = [&](int i, int h, int mi) { return agenda::calcular(g.datos, a(14, h, mi))["auspiciantes"][i]; };
    g.hacer("auspicio_escena", {{"escena", "Marcas"}}, a(14, 8, 10));
    CHECK(cuenta(0, 8, 20)["veces"] == 0, "grabar sin transmitir no cuenta");
    g.hacer("auspicio", {{"id", "a2"}, {"puesto", true}}, vivo(9, 0));
    CHECK(g.hacer("auspicio_escena", {{"escena", "Marcas"}}, vivo(9, 0)), "sale su escena");
    g.hacer("auspicio_escena", {{"escena", "Marcas"}}, vivo(9, 1)); // la misma: no cuenta otra vez
    CHECK(cuenta(0, 9, 2)["veces"] == 1 && cuenta(0, 9, 2)["total"] == 120, "una vez, dos minutos");
    g.hacer("auspicio_escena", {{"escena", "General"}}, vivo(9, 3));
    CHECK(cuenta(0, 9, 30)["total"] == 180, "al cambiar de escena, para");
    CHECK(cuenta(1, 9, 3)["total"] == 180, "el que se cuenta a mano sigue como estaba");
    g.hacer("auspicio_escena", {{"escena", ""}}, vivo(9, 4));
    CHECK(cuenta(0, 9, 30)["veces"] == 1, "sin nadie mirando, nada");
    CHECK(agenda::publico(g.datos, a(14, 9, 30)).dump().find("Marcas") == std::string::npos, "la escena no se publica");

    // El programa se cerró de golpe a las 9:04 y se abre a las 13.
    g.hacer("auspicio_corte", {{"alAbrir", true}}, a(14, 13, 0));
    CHECK(cuenta(1, 14, 0)["total"] == 240 && cuenta(1, 14, 0)["desdeMs"] == 0, "al abrir no suma el tiempo apagado");
    const std::string informe = agenda::archivo(g.datos, "auspiciantes", a(14, 14, 0))["texto"];
    CHECK(informe.find("2026-05-14  09:00  00:03:00") != std::string::npos, "una fila por aparición, con su hora");

    // En las pausas, la escena del programa con los logos cuenta para los que tienen uno.
    g.hacer("pantalla", {{"escena", "Programa"}, {"apoyo", true}}, a(14, 15, 0));
    g.hacer("auspicio_escena", {{"escena", "Programa"}}, vivo(15, 0));
    g.hacer("auspicio_escena", {{"escena", "General"}}, vivo(15, 5));
    CHECK(cuenta(0, 16, 0)["total"] == 480 && cuenta(1, 16, 0)["total"] == 240, "cinco minutos más, solo el que tiene logo");
    CHECK(g.hacer("auspicio_cero", json::object(), a(14, 16, 0)) && cuenta(0, 16, 0)["total"] == 0 && cuenta(0, 16, 0)["veces"] == 0, "en cero");
}

void enElPrograma() {
    const ba::app::oficio::Oficio& o = *ba::app::oficio::buscar("agenda");
    json d = o.vacio();
    ba::app::oficio::Momento m;
    m.medianoche = a(14, 0, 0).medianoche;
    const auto alas = [&](int hora, int minuto) { m.ahoraMs = a(14, hora, minuto).ahoraMs; };
    const auto hacer = [&](const char* accion, const json& args) { return ba::app::oficio::hacer(o, d, accion, args, m); };
    const auto efectos = [&] { // el nombre de quien habla; la cartelera tiene su prueba
        json r = json::array();
        for (const json& x : o.rotulos(o.vista(d, m)))
            if (x.value("grafico", "").rfind("plugin-", 0) != 0) r.push_back(x);
        return r;
    };
    alas(8, 0);
    CHECK(hacer("cargar", {{"charlas", json::array({
        {{"titulo", "Una"}, {"quien", "Ana"}, {"cargo", "Arquitecta"}, {"sala", "A"}, {"dia", "2026-05-14"}, {"hora", "09:00"}, {"contacto", "x"}},
        {{"titulo", "Dos"}, {"quien", "Bruno"}, {"sala", "A"}, {"dia", "2026-05-14"}, {"hora", "09:30"}},
        {{"titulo", "Café"}, {"tipo", "pausa"}, {"sala", "A"}, {"dia", "2026-05-14"}, {"hora", "10:00"}},
        {{"titulo", "Taller"}, {"quien", "Carla"}, {"sala", "B"}, {"dia", "2026-05-14"}, {"hora", "09:00"}},
    })}}).empty(), "carga");
    CHECK(efectos().empty(), "antes de empezar no toca el gráfico");
    CHECK(o.vista(d, m)["charlas"][0].contains("contacto") == false && o.vista(d, m)["privado"]["charlas"][0]["contacto"] == "x", "lo privado, aparte");

    const auto enCurso = [&] { return o.vista(d, m)["privado"]["enCurso"]; };
    CHECK(enCurso()["sala"] == "A" && enCurso()["sigue"] == "c1" && enCurso()["actual"] == "", "la primera de hoy");
    alas(33, 0); // al otro día
    CHECK(enCurso().is_null(), "un día que ya pasó no se lleva más");

    m.grabaDesdeMs = a(14, 8, 50).ahoraMs;
    m.grabaArchivo = "dia1.mkv";
    alas(9, 0);
    CHECK(hacer("empezar", {{"sala", "A"}}).empty() && efectos()[0]["valores"]["nombre"] == "Ana", "el nombre de quien habla");
    CHECK(hacer("empezar", {{"sala", "B"}}).empty() && efectos()[0].contains("ocultar"), "dos salas y no se sabe cuál: ninguno");
    CHECK(hacer("al_aire", {{"sala", "B"}}).empty() && efectos()[0]["valores"]["nombre"] == "Carla", "el de la sala que se transmite");
    CHECK(enCurso()["sala"] == "B" && enCurso()["actual"] == "c4", "y la ventana la sigue");
    CHECK(efectos()[0]["valores"]["cargo"] == "Taller", "sin cargo, la charla");

    CHECK(hacer("al_aire", {{"sala", "A"}}).empty(), "vuelve a transmitirse la primera");
    alas(9, 30);
    CHECK(hacer("empezar", {{"sala", "A"}}).empty(), "la que sigue");
    m.grabaArchivo = "dia1-2.mkv"; // se volvió a grabar en otro archivo
    m.grabaDesdeMs = a(14, 9, 40).ahoraMs;
    alas(10, 0);
    CHECK(hacer("empezar", {{"sala", "A"}}).empty(), "la pausa");
    const std::string cortes = o.archivo(d, "cortes", m)["texto"];
    CHECK(cortes.find("00:10:00\t00:40:00\tUna\tAna\tdia1.mkv") != std::string::npos, "dónde quedó la primera");
    CHECK(cortes.find("00:40:00\tfinal\tDos\tBruno\tdia1.mkv") != std::string::npos, "se cortó la grabación: hasta el final de ese archivo");
    CHECK(cortes.find("Café") == std::string::npos, "la pausa no se corta");
    CHECK(o.archivo(d, "auspiciantes", m).is_null(), "sin auspiciantes no hay nada que guardar");

    json otro = o.vacio();
    std::swap(d, otro);
    CHECK(hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; Una; Arquitecta; A\n09:30; 20; ; Café\n\n2026-05-15\n9:00\t45\tBruno\tDos"}}).empty(), "pegado de una planilla");
    const json pegadas = o.vista(d, m)["privado"]["charlas"];
    CHECK(pegadas.size() == 3 && pegadas[0]["sala"] == "A" && pegadas[1]["tipo"] == "pausa" && pegadas[2]["dia"] == "2026-05-15" && pegadas[2]["hora"] == "09:00", "cada una en su lugar");
    CHECK(hacer("cargar", {{"texto", "2026-05-14\n09:00; media hora; Ana; Una"}}).find("Línea 2") != std::string::npos, "dice qué línea está mal");
    std::swap(d, otro);

    // El mensaje en el reloj: en la sala que se lleva, y no le queda al que sigue.
    alas(10, 40);
    CHECK(hacer("avisar", {{"texto", " Más cerca del micrófono "}, {"sala", "A"}}).empty(), "el mensaje");
    CHECK(ba::app::oficio::publico(o.vista(d, m))["avisos"]["A"] == "Más cerca del micrófono", "lo lee el reloj");
    CHECK(!hacer("avisar", {{"texto", std::string(200, 'x')}, {"sala", "A"}}).empty(), "uno largo no se lee de lejos");
    hacer("al_aire", {{"sala", "B"}});
    CHECK(hacer("avisar", {{"texto", "Hola"}}).empty() && o.vista(d, m)["avisos"]["B"] == "Hola", "sin sala, la que se transmite");
    CHECK(hacer("avisar", {{"texto", ""}, {"sala", "B"}}).empty() && !o.vista(d, m)["avisos"].contains("B"), "vacío, lo saca");
    CHECK(hacer("terminar", {{"sala", "A"}}).empty() && o.vista(d, m)["avisos"].empty(), "al terminar se va");

    // Con un atraso, la página no cambia a cada segundo: solo cuando pasa un minuto.
    const auto publica = [&] { return ba::app::oficio::publico(o.vista(d, m)); };
    m.ahoraMs = a(14, 11, 0).ahoraMs + 1000;
    const json antes = publica();
    m.ahoraMs += 50 * 1000;
    CHECK(publica() == antes, "el mismo minuto, la misma página");
    m.ahoraMs += 10 * 1000;
    CHECK(publica() != antes, "al minuto siguiente, la hora nueva");
}

void enLaImagen() {
    Agenda g;
    CHECK(agenda::enPantalla(agenda::calcular(g.datos, a(14, 9, 0))).is_null(), "sin programa, nada");
    CHECK(g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; Uno | dos; ; Sala\n09:30; 20; ; Café; ; Sala\n10:00; 30; Bruno; Tres; ; Sala\n09:00; 30; Eva; Taller; ; Otra"}}, a(14, 8, 0)), "carga");
    CHECK(g.hacer("pantalla", {{"temaVentana", "papel"}, {"sala", "Sala"}}, a(14, 8, 0)), "como la ventana");
    json p = agenda::enPantalla(agenda::calcular(g.datos, a(14, 8, 0)));
    CHECK(p["programa"]["programa"] == "09:00 | Uno / dos | Ana | \n09:30 | Café |  | pausa\n10:00 | Tres | Bruno | \n", "solo esa sala, y la barra no rompe el renglón");
    CHECK(p["programa"]["titulo"] == "Sala" && p["programa"]["tema"] == "papel" && p["ahora"]["ahora"] == "", "todavía no habla nadie");
    CHECK(g.hacer("empezar", {{"id", "c1"}}, a(14, 9, 0)), "empieza");
    std::string cafe;
    for (const json& c : g.datos["charlas"])
        if (c["titulo"] == "Café") cafe = c["id"];
    CHECK(g.hacer("empezar", {{"id", cafe}}, a(14, 9, 50)), "la pausa, tarde");
    p = agenda::enPantalla(agenda::calcular(g.datos, a(14, 9, 50)));
    CHECK(p["programa"]["titulo"] == "Volvemos a las 10:10", "en la pausa dice cuándo se vuelve, con el atraso");
    CHECK(p["ahora"]["despues"] == "10:10 | Tres | Bruno | ", "y qué viene");
    CHECK(g.hacer("pantalla", {{"tema", "neon"}, {"destacado", "#ff8261"}}, a(14, 9, 50)), "un tema propio");
    CHECK(!g.hacer("pantalla", {{"fondo", "rojo"}}, a(14, 9, 50)), "un color mal escrito no entra");
    CHECK(!g.hacer("pantalla", {{"fondo", "#FF8261"}}, a(14, 9, 50)), "ni el mismo que el destacado");
    CHECK(g.hacer("pantalla", {{"cuantas", 40}}, a(14, 9, 50)) && g.datos["pantalla"]["cuantas"] == 10, "cuántas se ven, hasta diez");
    p = agenda::enPantalla(agenda::calcular(g.datos, a(14, 9, 50)));
    CHECK(p["ahora"]["tema"] == "neon" && p["ahora"]["destacado"] == "#ff8261", "le gana al de la ventana");
    CHECK(!agenda::publico(g.datos, a(14, 9, 50)).contains("papeles"), "quién firma no se publica");
}

void capitulosDelDia() {
    Agenda g;
    CHECK(g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; Uno\n09:30; 30; ; Café\n10:00; 30; Bruno; Tres\n\n2026-05-15\n09:00; 30; Eva; Cuatro\n09:30; 30; Luz; Cinco\n10:00; 30; Sol; Seis"}}, a(14, 8, 0)), "carga");
    const auto en = [](int hora, int minuto) {
        agenda::Momento m = a(14, hora, minuto);
        m.grabaDesdeMs = a(14, 8, 45).ahoraMs;
        m.grabaArchivo = "dia.mkv";
        return m;
    };
    const auto caps = [&](const char* dia = "2026-05-14", const char* de = "grabacion") {
        const json d = agenda::calcular(g.datos, en(11, 0));
        for (const json& v : d["capitulos"])
            if (v["dia"] == dia && v["de"] == de) return v;
        return json{{"marcas", 0}, {"texto", ""}};
    };
    CHECK(caps()["marcas"] == 0, "sin grabar no hay");
    g.hacer("cambiar", {{"id", "c1"}, {"publicarVideo", true}}, a(14, 8, 0));
    CHECK(g.hacer("empezar", json::object(), en(9, 0)) && caps()["texto"] == "" && caps()["marcas"] == 2, "con dos no alcanza, y se sabe cuántos hay");
    CHECK(g.hacer("empezar", json::object(), en(9, 30)) && g.hacer("empezar", json::object(), en(10, 0)), "todas");
    CHECK(caps()["texto"] == "0:00:00 Inicio\n0:15:00 Uno - Ana\n0:45:00 Café\n1:15:00 Tres\n", "como los lee YouTube, y sin el nombre de quien no dio permiso");
    CHECK(g.hacer("volver", {{"id", "c3"}}, en(10, 1)) && g.hacer("cancelar", {{"id", "c3"}}, en(10, 2)), "la tercera no se hace");
    CHECK(agenda::calcular(g.datos, en(11, 0))["capitulos"].dump().find("Tres") == std::string::npos, "y no deja su marca");

    // El segundo día no se lleva los del primero, y los del vivo se cuentan desde que se salió.
    const auto otroDia = [](int hora, int minuto) {
        agenda::Momento m = a(15, hora, minuto);
        m.grabaDesdeMs = a(15, 8, 30).ahoraMs;
        m.grabaArchivo = hora < 10 ? "dos.mkv" : "dos-002.mkv"; // la misma grabación, en otro archivo
        m.transmiteDesdeMs = a(15, 8, 50).ahoraMs;
        return m;
    };
    for (const int minuto : {0, 30, 60}) CHECK(g.hacer("empezar", {{"dia", "2026-05-15"}}, otroDia(9 + minuto / 60, minuto % 60)), "el segundo día");
    CHECK(caps()["marcas"] == 3, "los del primer día siguen");
    CHECK(caps("2026-05-15")["texto"] == "0:00:00 Inicio\n0:30:00 Cuatro\n1:00:00 Cinco\n1:30:00 Seis\n", "la grabación en dos archivos es una sola cuenta");
    CHECK(caps("2026-05-15", "vivo")["texto"] == "0:00:00 Inicio\n0:10:00 Cuatro\n0:40:00 Cinco\n1:10:00 Seis\n", "contados desde que empezó el vivo");
}

/// Lo que se pega de una planilla de verdad.
void programaPegado() {
    Agenda g;
    CHECK(g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 15; ; Apertura\n09:15; 30; Ana; Uno\n09:45; 15; ; Coffee break\n10:00; 30; ; Entrega de premios\n10:30; 60; ; Almuerzo\n18:00; 10; ; Palabras de cierre"}}, a(14, 8, 0)), "carga");
    const auto tipo = [&](const char* id) { return charla(g.datos, id)["tipo"]; };
    CHECK(tipo("c1") == "apertura" && tipo("c3") == "pausa" && tipo("c4") == "charla" && tipo("c5") == "pausa" && tipo("c6") == "cierre", "que falte quién habla no la hace una pausa");
    CHECK(g.ultimo["nota"].get<std::string>().find("Coffee break, Almuerzo") != std::string::npos, "y dice cuáles quedaron como pausa");
    g.hacer("empezar", json::object(), a(14, 9, 0));
    CHECK(agenda::enPantalla(agenda::calcular(g.datos, a(14, 9, 1)))["programa"]["titulo"] == "Programa", "en la apertura no dice «Volvemos a las»");

    Agenda h;
    CHECK(h.hacer("cargar", {{"texto", "Día\tHora\tDuración\tTítulo\tOrador\tPreguntas\tIdioma\tA distancia\tQué es\tNotas\n"
                                       "2026-05-14\t09:00:00\t40\tUno\tAna\t10\tInglés\tSí\t\tnada\n2026-05-14\t9:40\t20\tVisita a los pósteres\t\t\t\t\tPausa\t"}}, a(14, 8, 0)), "con encabezados, en otro orden");
    const json una = charla(h.datos, "c1");
    CHECK(una["hora"] == "09:00" && una["preguntasMin"] == 10 && una["idioma"] == "Inglés" && una["distancia"] == true && una["quien"] == "Ana", "cada columna en su campo");
    CHECK(charla(h.datos, "c2")["tipo"] == "pausa", "lo que es, si se dice");
    CHECK(!h.hacer("cargar", {{"texto", "2026-05-14\nhola; 30; Ana; Uno"}}, a(14, 8, 0)), "lo que no se entiende se rechaza");
}

/// Dos salas en una computadora: lo que se graba y se transmite es de una sola.
void dosSalas() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 60; Ana; Uno; ; Auditorio\n09:00; 60; Eva; Taller; ; Taller\n10:00; 60; Luz; Dos; ; Auditorio"}}, a(14, 8, 0));
    const auto graba = [](int h, int mi) {
        agenda::Momento m = a(14, h, mi);
        m.grabaDesdeMs = a(14, 8, 30).ahoraMs;
        m.grabaArchivo = "dia.mkv";
        return m;
    };
    g.hacer("al_aire", {{"sala", "Auditorio"}}, graba(8, 40));
    g.hacer("empezar", {{"sala", "Auditorio"}}, graba(9, 0));
    g.hacer("empezar", {{"sala", "Taller"}}, graba(9, 5));
    CHECK(charla(g.datos, "c1")["grabaArchivo"] == "dia.mkv" && charla(g.datos, "c2")["grabaArchivo"] == "", "la otra sala no está en esta grabación");
    const json v = agenda::calcular(g.datos, graba(9, 10));
    CHECK(v["enCurso"]["sala"] == "Auditorio" && v["porSala"]["Taller"]["actual"] == "c2", "se puede mirar la otra sin decir que sale");
    g.hacer("al_aire", {{"sala", "Taller"}}, graba(9, 20));
    CHECK(charla(g.datos, "c1")["grabaHastaSeg"] == 50 * 60 && charla(g.datos, "c2")["grabaDesdeSeg"] == 50 * 60, "al cambiar de sala, una termina y la otra empieza en el video");
    g.hacer("terminar", {{"sala", "Taller"}}, graba(9, 30));
    CHECK(charla(g.datos, "c2")["grabaHastaSeg"] == 60 * 60 && charla(g.datos, "c2")["partida"] == false, "entera");

    // Una sala fija en la cartelera, con algo que quedó de ayer sin marcar.
    Agenda h;
    h.hacer("cargar", {{"texto", "2026-05-14\n09:00; 60; Ana; De ayer; ; A\n\n2026-05-15\n09:00; 60; Eva; De hoy; ; A"}}, a(14, 8, 0));
    h.hacer("pantalla", {{"sala", "A"}}, a(14, 8, 0));
    CHECK(agenda::enPantalla(agenda::calcular(h.datos, a(15, 8, 0)))["programa"]["programa"].get<std::string>().find("De hoy") != std::string::npos, "se ve lo de hoy");
    h.hacer("cancelar", {{"id", "c1"}}, a(14, 20, 0));
    CHECK(agenda::enPantalla(agenda::calcular(h.datos, a(14, 21, 0)))["programa"]["titulo"] == "A, viernes 15", "si es lo de mañana, lo dice");
}

/// Se tocó mal, o no vino: volver atrás y empezar otra.
void volverAtras() {
    Agenda g = unDia();
    g.hacer("empezar", {{"id", "c2"}}, a(14, 9, 15)); // c1 no se hizo todavía
    json v = agenda::calcular(g.datos, a(14, 9, 20));
    CHECK(charla(v, "c1")["horaEstimada"] == "10:00" && v["enCurso"]["sigue"] == "c1", "la que se salteó queda como la que sigue");
    g.hacer("empezar", {{"id", "c4"}}, a(14, 9, 30));
    CHECK(charla(g.datos, "c2")["estado"] == "hecho", "empezar otra termina la que estaba");
    CHECK(g.hacer("volver", {{"id", "c4"}}, a(14, 9, 31)) && charla(g.datos, "c2")["estado"] == "actual" && charla(g.datos, "c4")["estado"] == "pendiente", "y deshacerlo la devuelve");
    g.hacer("cancelar", {{"id", "c6"}}, a(14, 9, 32));
    CHECK(g.hacer("volver", {{"id", "c6"}}, a(14, 9, 33)) && charla(g.datos, "c6")["estado"] == "pendiente", "al final sí se hace");
    CHECK(agenda::publico(g.datos, a(15, 9, 0))["actuales"].empty(), "la que quedó sin terminar no sigue en vivo al otro día");
}

/// En un panel, un nombre por vez.
void nombresDelPanel() {
    const ba::app::oficio::Oficio& o = *ba::app::oficio::buscar("agenda");
    json d = o.vacio();
    ba::app::oficio::Momento m;
    m.medianoche = a(14, 0, 0).medianoche;
    m.ahoraMs = a(14, 9, 0).ahoraMs;
    const auto hacer = [&](const char* accion, const json& args) { return ba::app::oficio::hacer(o, d, accion, args, m); };
    hacer("agregar", {{"titulo", "La ciudad"}, {"tipo", "panel"}, {"quien", "Ana Prado, Luis Sosa y Eva Lin"}, {"dia", "2026-05-14"}, {"hora", "09:00"}});
    hacer("empezar", json::object());
    CHECK(o.rotulos(o.vista(d, m))[0].contains("ocultar"), "al empezar no salen los tres juntos");
    CHECK(o.vista(d, m)["privado"]["charlas"][0]["nombres"] == json::array({"Ana Prado", "Luis Sosa", "Eva Lin"}), "uno por uno");
    CHECK(hacer("habla", {{"nombre", "Luis Sosa"}}).empty() && o.rotulos(o.vista(d, m))[0]["valores"]["nombre"] == "Luis Sosa", "el que tiene la palabra");
    CHECK(!hacer("habla", {{"nombre", "Otro"}}).empty(), "alguien que no está");
}
} // namespace

namespace {
void loQueHaceLaVentana() {
    const ba::app::oficio::Oficio& o = *ba::app::oficio::buscar("agenda");
    json d = o.vacio();
    ba::app::oficio::Momento m;
    m.ahoraMs = 1'000;
    const auto hacer = [&](const char* accion, const json& args) { return ba::app::oficio::hacer(o, d, accion, args, m); };
    CHECK(!hacer("pedir", {{"que", "separar_videos"}}).empty(), "sin nada grabado, lo dice");
    CHECK(!hacer("pedir", {{"que", "guardar_cuenta"}}).empty(), "sin auspiciantes, lo dice");
    hacer("auspiciante", {{"nombre", "Banco"}});
    CHECK(!hacer("pedir", {{"que", "borrar_todo"}}).empty(), "solo esas dos cosas");
    CHECK(hacer("pedir", {{"que", "guardar_cuenta"}}).empty() && o.vista(d, m)["privado"]["pedido"]["que"] == "guardar_cuenta", "la ventana lo ve");
    CHECK(hacer("papeles", {{"apoyo", true}}).empty() && o.vista(d, m)["privado"]["papeles"]["apoyo"] == true, "con los logos");
}

void capturasDeAuspiciantes() {
    const ba::app::oficio::Oficio& o = *ba::app::oficio::buscar("agenda");
    json d = o.vacio();
    ba::app::oficio::Momento m;
    m.medianoche = a(14, 0, 0).medianoche;
    const int64_t base = a(14, 9, 0).ahoraMs;
    const auto hacer = [&](const char* accion, const json& args) { return ba::app::oficio::hacer(o, d, accion, args, m); };
    const auto rato = [&](int64_t desde, int64_t seg) {
        m.ahoraMs = base + desde * 1000;
        hacer("auspicio_escena", {{"escena", "Logos"}});
        m.ahoraMs += seg * 1000;
        hacer("auspicio_escena", {{"escena", ""}});
    };
    m.ahoraMs = base;
    hacer("agregar", {{"titulo", "Uno"}, {"dia", "2026-05-14"}, {"hora", "09:00"}});
    hacer("auspiciante", {{"nombre", "Banco"}, {"escena", "Logos"}});
    m.transmiteDesdeMs = base;
    rato(10, 20);
    CHECK(o.vista(d, m)["privado"]["capturas"].empty(), "sin grabar no hay de dónde");
    m.grabaDesdeMs = base + 60'000;
    m.grabaArchivo = "dia1.mkv";
    rato(100, 30);
    const json una = o.vista(d, m)["privado"]["capturas"];
    CHECK(una.size() == 1 && una[0]["archivo"] == "dia1.mkv" && una[0]["seg"] == 45 && una[0]["titulo"] == "2026-05-14 09.01.40 Banco", "a los cinco segundos de entrar");
    rato(200, 4);
    CHECK(o.vista(d, m)["privado"]["capturas"][1]["seg"] == 142, "si se vio poco, en el medio");
    for (int i = 0; i < 20; ++i) rato(300 + i * 20, 10);
    const json seis = o.vista(d, m)["privado"]["capturas"];
    CHECK(seis.size() == 6 && seis[0] == una[0] && seis[5]["titulo"] == "2026-05-14 09.11.20 Banco", "hasta seis, de la primera a la última");
    CHECK(!o.vista(d, m)["publico"].contains("capturas"), "no sale en la página");
    hacer("auspicio_cero", json::object());
    CHECK(o.vista(d, m)["privado"]["capturas"].empty(), "en cero, ninguna");
}
} // namespace

// --- Lo que encontró la revisión adversarial ----------------------------------------------------------------

json vistaDe(const Agenda& g, const agenda::Momento& m) { return agenda::calcular(g.datos, m); }

/// El café sin sala del ejemplo es de la única sala; «auditorio» y «AUDITORIO» son la misma.
void unaSolaSala() {
    Agenda g;
    CHECK(g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Marta Ruiz; Energía; Coop; Auditorio\n09:30; 20; ; Café\n09:50; 30; Luis Sosa; Agua; ; auditorio "}}, a(14, 8, 0)), "carga");
    json v = vistaDe(g, a(14, 9, 0));
    CHECK(v["porSala"].size() == 1 && charla(v, "c2")["sala"] == "Auditorio" && charla(v, "c3")["sala"] == "Auditorio", "una sola sala");
    CHECK(v["faltaSala"] == false, "con una sala no hay que elegir");
    g.hacer("empezar", json::object(), a(14, 9, 0));
    CHECK(charla(vistaDe(g, a(14, 9, 45)), "c2")["horaEstimada"] == "09:45", "el atraso corre el café");
    g.hacer("empezar", json::object(), a(14, 9, 45));
    g.hacer("empezar", json::object(), a(14, 10, 5));
    v = vistaDe(g, a(14, 10, 6));
    CHECK(v["enCurso"]["actual"] == "c3" && charla(v, "c2")["estado"] == "hecho", "la charla que sigue cierra el café y la ventana la sigue");
}

/// Con dos salas y sin decir cuál se transmite: no se anota la grabación y la ventana lo sabe.
void dosSalasSinElegir() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 60; Ana Prado; Plenaria; ; Principal\n09:00; 20; Tomás Paz; Taller; ; Aula\n09:20; 20; ; Café; ; Aula"}}, a(14, 8, 0));
    agenda::Momento m = a(14, 9, 0);
    m.grabaDesdeMs = a(14, 8, 30).ahoraMs;
    m.grabaArchivo = "dia.mkv";
    CHECK(vistaDe(g, m)["faltaSala"] == true, "falta decir la sala");
    g.hacer("empezar", {{"id", "c1"}}, m);
    g.hacer("empezar", {{"id", "c2"}}, m);
    CHECK(charla(g.datos, "c1")["grabaArchivo"] == "" && charla(g.datos, "c2")["grabaArchivo"] == "", "no se sabe de cuál es la grabación");
    m.ahoraMs = a(14, 9, 10).ahoraMs;
    g.hacer("al_aire", {{"sala", "principal"}}, m);
    const json v = vistaDe(g, m);
    CHECK(v["faltaSala"] == false && v["salaAlAire"] == "Principal", "sin mirar mayúsculas");
    CHECK(charla(g.datos, "c1")["grabaArchivo"] == "dia.mkv" && charla(g.datos, "c1")["grabaDesdeSeg"] == 40 * 60, "desde que se eligió");
    CHECK(charla(g.datos, "c2")["grabaArchivo"] == "", "la otra no estaba en el aire: no se le anota nada");
    // Cambiarle el nombre a la sala que se transmite no la deja sin elegir.
    g.hacer("cambiar", {{"id", "c1"}, {"sala", "Sala grande"}}, m);
    CHECK(vistaDe(g, m)["salaAlAire"] == "Sala grande", "la sala renombrada se sigue transmitiendo");
}

/// Ida y vuelta entre salas: el video de la primera avisa que tiene el rato de la otra.
void idaYVuelta() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 60; Ana Prado; Uno; ; A\n09:00; 60; Leo Díaz; Dos; ; B"}}, a(14, 8, 0));
    const auto graba = [](int h, int mi) {
        agenda::Momento m = a(14, h, mi);
        m.grabaDesdeMs = a(14, 9, 0).ahoraMs;
        m.grabaArchivo = "d.mkv";
        return m;
    };
    g.hacer("al_aire", {{"sala", "A"}}, graba(9, 0));
    g.hacer("empezar", {{"id", "c1"}}, graba(9, 0));
    g.hacer("empezar", {{"id", "c2"}}, graba(9, 0));
    g.hacer("al_aire", {{"sala", "B"}}, graba(9, 10));
    g.hacer("al_aire", {{"sala", "A"}}, graba(9, 30));
    g.hacer("terminar", {{"id", "c1"}}, graba(9, 50));
    const json c = charla(g.datos, "c1");
    CHECK(c["otraSala"] == json::array({600, 1800}) && c["grabaHastaSeg"] == 50 * 60, "dice de qué segundo a qué segundo es de la otra sala");
}

/// Los nombres: «Apellido, Nombre», los títulos y los apellidos con «y» son uno; «;» separa siempre.
void nombresQueNoSeParten() {
    const auto nombres = [](const char* tipo, const char* quien) {
        Agenda g;
        g.hacer("agregar", {{"titulo", "X"}, {"quien", quien}, {"tipo", tipo}, {"dia", "2026-05-14"}, {"hora", "09:00"}}, a(14, 8, 0));
        return vistaDe(g, a(14, 8, 0))["charlas"][0]["nombres"];
    };
    CHECK(nombres("charla", "Gómez, Juan") == json::array({"Gómez, Juan"}), "apellido y nombre");
    CHECK(nombres("charla", "Ana Prado, PhD") == json::array({"Ana Prado, PhD"}), "con su título");
    CHECK(nombres("panel", "José Ortega y Gasset") == json::array({"José Ortega y Gasset"}), "un apellido con «y»");
    CHECK(nombres("panel", "Ana Prado, Santiago Ramón y Cajal y Luis Sosa") == json::array({"Ana Prado", "Santiago Ramón y Cajal", "Luis Sosa"}), "un panel");
    CHECK(nombres("charla", "Ana Prado y Luis Sosa") == json::array({"Ana Prado", "Luis Sosa"}), "dos que dan una charla");
    CHECK(nombres("charla", "Ana Prado y Luis Sosa;") == json::array({"Ana Prado y Luis Sosa"}), "con «;» al final, uno solo");
    CHECK(nombres("panel", "Prado, Ana; Sosa, Luis") == json::array({"Prado, Ana", "Sosa, Luis"}), "con «;», solo por ahí");
    Agenda g;
    CHECK(g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana Prado y Luis Sosa; Uno"}}, a(14, 8, 0)) &&
          g.ultimo["nota"].get<std::string>().find("«Ana Prado» / «Luis Sosa»") != std::string::npos, "al pegar se avisa cómo se leyó");
}

/// Lo que se pega de una planilla de verdad.
void formatosDePlanilla() {
    const auto lee = [](const std::string& texto) {
        Agenda g;
        return g.hacer("cargar", {{"texto", texto}}, a(14, 8, 0)) ? vistaDe(g, a(14, 8, 0))["charlas"] : json();
    };
    CHECK(lee("2026-05-14\n9:00 AM; 30; Ana; X")[0]["hora"] == "09:00", "AM");
    CHECK(lee("2026-05-14\n2:30 PM; 30; Ana; X")[0]["hora"] == "14:30", "PM");
    CHECK(lee("2026-05-14\n12:15 a. m.; 30; Ana; X")[0]["hora"] == "00:15", "medianoche");
    CHECK(lee("2026-05-14\n9.30; 30; Ana; X")[0]["hora"] == "09:30", "con punto");
    CHECK(lee("2026-05-14\n09:00; 30 min; Ana; X")[0]["minutos"] == 30, "30 min");
    CHECK(lee("2026-05-14\n09:00; 1 h; Ana; X")[0]["minutos"] == 60, "una hora");
    CHECK(lee("14/05/2026\n09:00; 30; Ana; X")[0]["dia"] == "2026-05-14", "día, mes y año");
    CHECK(lee("05/14/2026\n09:00; 30; Ana; X")[0]["dia"] == "2026-05-14", "mes primero, si no puede ser de otra forma");
    CHECK(lee("2026-05-14\n09:00\t30\tAna\t\"Título con\nsalto\"").at(0)["titulo"] == "Título con salto", "una celda con salto de línea");
    CHECK(lee("2027-02-31\n09:00; 30; Ana; X").is_null(), "el 31 de febrero no existe");
    CHECK(lee("2026-05-14\n13:00 PM; 30; Ana; X").is_null(), "13 PM no existe");
    CHECK(lee("2026-05-14\n09:00; 30; ; Charla: café y ciencia")[0]["tipo"] == "charla", "un título que nombra el café no es una pausa");
    CHECK(lee("2026-05-14\n09:00; 30; ; Pausa para el café")[0]["tipo"] == "pausa", "una pausa lo dice al principio");
    for (const char* pausa : {"Segundo café", "2.º receso", "2º receso", "El segundo café", "Pausa de la tarde", "Otro café",
                              "Second coffee break", "2nd break", "Afternoon coffee break", "Last break", "Lunch break"})
        CHECK(lee(std::string("2026-05-14\n09:00; 30; ; ") + pausa)[0]["tipo"] == "pausa", (std::string("con un orden antes: ") + pausa).c_str());
    for (const char* charla : {"Charla: café y ciencia", "Taller de café", "Segundo taller: café", "Talk: coffee and science",
                               "Second workshop: coffee", "2 charlas sobre el café"})
        CHECK(lee(std::string("2026-05-14\n09:00; 30; ; ") + charla)[0]["tipo"] == "charla", (std::string("no es una pausa: ") + charla).c_str());
    CHECK(lee("2026-05-14\n09:00; 30; Ana Prado; Segundo café")[0]["tipo"] == "charla", "con orador es una charla");
}

/// Empezar sin id, volver tarde, empezar una hecha, ids nuevos y reemplazar sin perder lo hecho.
void loQueSeTocaPorError() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana Prado; Uno\n09:30; 30; Beto Ruiz; NoVino\n2026-05-15\n09:00; 30; Caro Paz; Tres"}}, a(14, 8, 0));
    g.hacer("empezar", json::object(), a(14, 9, 0));
    g.hacer("terminar", json::object(), a(14, 9, 30));
    CHECK(g.hacer("empezar", json::object(), a(15, 8, 58)) && charla(g.datos, "c3")["estado"] == "actual" && charla(g.datos, "c2")["estado"] == "pendiente",
          "el otro día, sin id, la que ofrece el botón y no la de ayer");
    CHECK(!g.hacer("empezar", {{"id", "c1"}}, a(15, 9, 0)) && charla(g.datos, "c1")["estado"] == "hecho", "una hecha no se vuelve a empezar");
    CHECK(!g.hacer("volver", {{"id", "c3"}}, a(15, 9, 20)) && charla(g.datos, "c3")["estado"] == "actual", "a los 20 minutos se pregunta");
    CHECK(g.hacer("volver", {{"id", "c3"}, {"seguro", true}}, a(15, 9, 20)) && charla(g.datos, "c3")["estado"] == "pendiente", "confirmado, vuelve");
    CHECK(g.hacer("volver", {{"id", "c1"}}, a(15, 9, 21)) && charla(g.datos, "c1")["estado"] == "actual", "una hecha vuelve a en curso sin preguntar");
    g.hacer("terminar", {{"id", "c1"}}, a(15, 9, 22));

    // Ids que no se repiten.
    Agenda h;
    h.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; Uno\n09:30; 30; Beto; Dos"}}, a(14, 8, 0));
    h.hacer("quitar", {{"id", "c2"}}, a(14, 8, 0));
    h.hacer("agregar", {{"titulo", "Nueva"}}, a(14, 8, 0));
    CHECK(h.ultimo["id"] == "c3", "la nueva no hereda el id de la quitada");

    // Reemplazar con charlas hechas: pregunta, y las que siguen conservan lo hecho.
    agenda::Momento m = a(14, 9, 0);
    m.grabaDesdeMs = a(14, 8, 30).ahoraMs;
    m.grabaArchivo = "dia.mkv";
    h.hacer("empezar", {{"id", "c1"}}, m);
    m.ahoraMs = a(14, 9, 30).ahoraMs;
    h.hacer("terminar", {{"id", "c1"}}, m);
    h.hacer("cambiar", {{"id", "c1"}, {"publicarVideo", true}, {"contacto", "ana@ejemplo.org"}}, m);
    CHECK(!h.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Otra; Distinta"}, {"reemplazar", true}}, m), "se perdería una hecha: pregunta");
    CHECK(h.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; Uno\n10:00; 30; Eva; Cuatro"}, {"reemplazar", true}}, m), "sigue la hecha: no hace falta preguntar");
    const json uno = charla(h.datos, "c1");
    CHECK(uno["estado"] == "hecho" && uno["grabaDesdeSeg"] == 30 * 60 && uno["publicarVideo"] == true && uno["contacto"] == "ana@ejemplo.org", "conserva lo hecho");
    CHECK(charla(h.datos, "c4")["titulo"] == "Cuatro", "la nueva, con un id que no se usó");
}

/// La pausa con una charla salteada antes dice cuándo se vuelve; y lo que tapó queda anotado.
void laPausa() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 30; Ana; NoLlegó\n09:30; 30; Beto; Dos\n10:00; 15; ; Café\n10:15; 30; Caro; Tres"}}, a(14, 8, 0));
    g.hacer("empezar", {{"id", "c2"}}, a(14, 9, 30));
    g.hacer("empezar", {{"id", "c3"}}, a(14, 10, 0));
    CHECK(agenda::enPantalla(vistaDe(g, a(14, 10, 1)))["programa"]["titulo"] == "Volvemos a las 10:15", "dice cuándo se vuelve, también con una salteada antes");
    CHECK(g.hacer("tapa", {{"escena", "General"}, {"canales", {"Micrófono"}}, {"placa", false}}, a(14, 10, 1)), "la ventana anota lo que tapó");
    g.hacer("terminar", {{"id", "c3"}}, a(14, 10, 15));
    CHECK(vistaDe(g, a(14, 10, 16))["tapa"]["canales"] == json::array({"Micrófono"}), "sigue anotado con la agenda");
    CHECK(g.hacer("tapa", {{"quitar", true}}, a(14, 10, 16)) && !vistaDe(g, a(14, 10, 16)).contains("tapa"), "y se saca al volver");
}

/// «Repetir» el evento: queda el programa, los auspiciantes y cómo se ve.
void repetirElEvento() {
    Agenda g = unDia();
    agenda::Momento m = a(14, 9, 15);
    m.grabaDesdeMs = a(14, 9, 0).ahoraMs;
    m.grabaArchivo = "dia.mkv";
    m.transmiteDesdeMs = a(14, 9, 0).ahoraMs;
    g.hacer("empezar", {{"id", "c2"}}, m);
    g.hacer("cambiar", {{"id", "c2"}, {"publicarVideo", true}, {"video", "https://youtu.be/x"}}, m);
    g.hacer("auspiciante", {{"nombre", "Banco"}, {"escena", "Auspiciantes"}}, m);
    g.hacer("auspicio", {{"id", "a1"}, {"puesto", true}}, m);
    g.hacer("pantalla", {{"tema", "papel"}}, m);
    m.ahoraMs = a(14, 10, 0).ahoraMs;
    g.hacer("terminar", json::object(), m);
    const ba::app::oficio::Oficio* o = ba::app::oficio::buscar("agenda");
    CHECK(o != nullptr && o->acciones().contains("reiniciar"), "la agenda sabe empezar de nuevo");
    CHECK(g.hacer("reiniciar", {{"lista", false}}, a(20, 8, 0)), "reinicia");
    const json c = charla(g.datos, "c2");
    CHECK(g.datos["charlas"].size() == 6 && c["titulo"] == "Una" && c["quien"] == "Ana", "queda el programa");
    CHECK(c["estado"] == "pendiente" && c["grabaArchivo"] == "" && c["vivoInicioMs"] == 0 && c["video"] == "" && c["publicarVideo"] == false &&
          c["contacto"] == "" && c["nota"] == "", "sin estados, marcas, enlaces, permisos ni contactos");
    CHECK(g.datos["auspiciantes"].size() == 1 && g.datos["auspiciantes"][0]["veces"] == 0 && g.datos["auspiciantes"][0]["apariciones"].empty(), "los auspiciantes, en cero");
    CHECK(g.datos["pantalla"]["tema"] == "papel", "cómo se ve");
}

/// El teléfono del moderador de una sala: lo de la otra no lo toca, aunque cambie el botón de la página.
void telefonoDeUnaSala() {
    Agenda g;
    g.hacer("cargar", {{"texto", "2026-05-14\n09:00; 60; Ana; Uno; ; Auditorio\n09:00; 60; Eva; Taller; ; Taller"}}, a(14, 8, 0));
    const json soloTaller{{"sala", "Taller"}};
    CHECK(!g.hacer("empezar", {{"sala", "Auditorio"}, {"acotado", soloTaller}}, a(14, 9, 0)), "la sala de la página no manda");
    CHECK(!g.hacer("empezar", {{"id", "c1"}, {"acotado", soloTaller}}, a(14, 9, 0)), "ni el id de una charla de la otra sala");
    CHECK(charla(g.datos, "c1")["estado"] == "pendiente", "la plenaria sigue sin tocar");
    CHECK(g.hacer("empezar", {{"acotado", soloTaller}}, a(14, 9, 0)) && charla(g.datos, "c2")["estado"] == "actual",
          "sin decir sala, empieza la que sigue en la suya");
    CHECK(!g.hacer("quitar", {{"id", "c2"}, {"acotado", soloTaller}}, a(14, 9, 1)), "lo que no es de sala, en la computadora");
    CHECK(g.hacer("terminar", {{"id", "c2"}, {"acotado", soloTaller}}, a(14, 9, 30)), "lo suyo, sí");
}

int main() {
    capturasDeAuspiciantes();
    loQueHaceLaVentana();
    elAtrasoSeCorre();
    salasYDias();
    acciones();
    loPublico();
    auspiciantes();
    auspiciantesPorEscena();
    enElPrograma();
    enLaImagen();
    capitulosDelDia();
    programaPegado();
    dosSalas();
    volverAtras();
    nombresDelPanel();
    unaSolaSala();
    dosSalasSinElegir();
    idaYVuelta();
    nombresQueNoSeParten();
    formatosDePlanilla();
    loQueSeTocaPorError();
    laPausa();
    repetirElEvento();
    telefonoDeUnaSala();
    std::printf(g_fallos == 0 ? "OK\n" : "%d fallos\n", g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
