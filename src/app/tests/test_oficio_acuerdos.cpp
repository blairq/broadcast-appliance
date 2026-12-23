// test_oficio_acuerdos.cpp — el lunes de Paula: doce personas, cuatro a distancia (oficio/Acuerdos.cpp)
#include "OficioPrueba.hpp"

namespace {
void lasLineas() {
    Sesion s("acuerdos");
    CHECK(s("temas", {{"texto", "Presupuesto - 10 min - Laura\n"
                                "2. Entregas (15 min)\n"
                                "• Obra - etapa 2\n"
                                "Vacaciones\t5\tDiego\n"
                                "Compras: 20 min\n"
                                "Obra - etapa 3 - 8 min\n"
                                "Plan 2027"}}),
          "se pegan");
    const json t = s.v()["temas"];
    CHECK(t.size() == 7, "siete temas");
    const auto es = [&](std::size_t i, const char* titulo, int minutos, const char* quien) {
        return t[i]["titulo"] == titulo && t[i]["minutos"] == minutos && t[i]["quien"] == quien;
    };
    CHECK(es(0, "Presupuesto", 10, "Laura"), "con minutos y quién");
    CHECK(es(1, "Entregas", 15, ""), "numerado y entre paréntesis");
    CHECK(es(2, "Obra - etapa 2", 0, ""), "sin minutos el guión es del título");
    CHECK(es(3, "Vacaciones", 5, "Diego"), "de una planilla");
    CHECK(es(4, "Compras", 20, ""), "con dos puntos");
    CHECK(es(5, "Obra - etapa 3", 8, ""), "guión en el título y minutos");
    CHECK(es(6, "Plan 2027", 0, ""), "un año no son minutos");
    CHECK(!s("temas", {{"texto", " \n"}, {"sumar", true}}) && s.v()["temas"].size() == 7,
          "nada escrito se dice");
}

void elTiempo() {
    Sesion s("acuerdos");
    s("temas", {{"texto", "A - 10 min\nB - 5 min\nC"}});
    const std::int64_t t0 = s.m.ahoraMs;
    CHECK(s("siguiente") && s.v()["temas"][0]["empezoMs"] == t0, "empieza el primero");
    s.m.ahoraMs += 4 * 60000;
    CHECK(s("tratar", {{"id", "m2"}}) && s.v()["temas"][0]["estado"] == "hecho" &&
              s.v()["temas"][0]["usadoSeg"] == 240,
          "queda lo que llevó");
    s.m.ahoraMs += 60000;
    CHECK(s("tratar", {{"id", "m1"}}) && s.v()["temas"][0]["empezoMs"] == s.m.ahoraMs - 240000,
          "al retomarlo sigue con lo usado");
    CHECK(s("sumar_minutos") && s.v()["temas"][0]["minutos"] == 15, "cinco más al que se trata");
    CHECK(s("siguiente") && s.v()["temas"][2]["estado"] == "actual", "sigue el que faltaba");
    CHECK(s("siguiente") && !s("siguiente") && !s("sumar_minutos"), "se cierra el último y no hay más");
    CHECK(s("mover", {{"id", "m3"}, {"lugares", -2}}) && s.v()["temas"][0]["id"] == "m3", "se reordena");
}

void losAcuerdos() {
    Sesion s("acuerdos");
    s("reunion", {{"titulo", "Lunes de operaciones"}});
    s("temas", {{"texto", "Presupuesto\nObra"}});
    s("siguiente");
    s.m.grabaDesdeMs = s.m.ahoraMs - 125000;
    CHECK(s("decision", {{"texto", "Se aprueba"}}) && s.v()["decisiones"][0]["tema"] == "m1",
          "la decisión queda en el tema que se trata");
    CHECK(s("tarea", {{"texto", "Pedir precios"}, {"quien", "Marta"}, {"vence", "2026-10-20"}}) &&
              s("tarea", {{"texto", "Avisar"}}) &&
              s("tarea", {{"texto", "Llamar a Luis"}, {"quien", "marta"}, {"vence", "2026-11-02"}}),
          "tareas");
    CHECK(!s("tarea", {{"texto", "x"}, {"vence", "mañana"}}), "la fecha mal escrita se dice");
    CHECK(s("abierto", {{"texto", "Si se toma a alguien"}}), "lo que no se resolvió");
    json p = s.v()["privado"];
    CHECK(p["vencidas"] == json::array({"t1"}) && p["incompletas"] == json::array({"t2"}),
          "una vencida y una a medio completar");
    CHECK(p["porPersona"].size() == 1 && p["porPersona"][0]["tareas"] == 2,
          "Marta es una sola, aunque se escriba distinto");
    const std::string suyo = p["porPersona"][0]["texto"];
    CHECK(suyo.find("Avisar") == std::string::npos && suyo.find("Se aprueba") != std::string::npos,
          "a cada uno lo suyo, y lo decidido");
    const std::string minuta = p["minuta"];
    CHECK(minuta.find("FALTA QUIÉN: Avisar") != std::string::npos && minuta.find("2:05") != std::string::npos,
          "la minuta marca lo que falta y dónde está en la grabación");
    CHECK(publico(s.v()).dump().find("minuta") == std::string::npos, "la minuta no se publica");
    CHECK(s("tarea", {{"id", "t2"}, {"quien", "Leo"}, {"vence", "2026-10-30"}}) &&
              s.v()["privado"]["incompletas"].empty() && s.v()["tareas"][1]["texto"] == "Avisar",
          "se completa sin volver a escribirla");
    CHECK(s("tarea", {{"id", "t2"}, {"hecha", true}}) && s.v()["privado"]["pendientes"] == 2, "una hecha");
    CHECK(s.o->archivo(s.d, "minuta", s.m)["nombre"] == "minuta-2026-10-24.txt" &&
              s.o->archivo(s.o->vacio(), "minuta", s.m).is_null(),
          "el archivo, si hay algo que contar");

    s.m.dia = "2026-10-31";
    CHECK(s("nueva"), "el lunes siguiente");
    const json v = s.v();
    CHECK(v["tareas"].size() == 2 && v["privado"]["deAntes"].size() == 2, "lo pendiente pasa a la próxima");
    CHECK(v["temas"].size() == 2 && v["temas"][0]["titulo"] == "Obra" &&
              v["temas"][1]["titulo"] == "Si se toma a alguien",
          "lo no tratado y lo no resuelto vuelven como temas");
    CHECK(v["decisiones"].empty() && v["abiertos"].empty() &&
              v["privado"]["titulo"] == "Lunes de operaciones" && v["privado"]["anteriores"] == 1,
          "la hoja empieza limpia y la anterior queda");
}

void elTablero() {
    seccion("el tablero de la escena");
    Sesion s("acuerdos");
    s.m.dia = "2026-10-24", s.m.ahoraMs = 36'000'000; // las 10:00
    s.m.medianoche = [](const std::string&) { return std::int64_t{0}; };
    const auto valores = [&s] {
        const json r = s.o->rotulos(s.v());
        return r[0]["valores"];
    };
    CHECK(s.o->rotulos(s.v())[0]["grafico"] == "tablero-reunion" && valores()["ahora"].empty(),
          "sin tema, no hay nada que mostrar");
    CHECK(s("temas", {{"texto", "Obra - 10 min - Laura\nVentas"}}) && s("siguiente"), "arranca");
    json v = valores();
    CHECK(v["ahora"]["titulo"] == "Obra" && v["ahora"]["quien"] == "Laura" && v["ahora"]["hasta"] == "Hasta las 10:10" &&
              v["ahora"]["sigue"] == "Sigue: Ventas",
          "el tema, hasta qué hora y lo que sigue");
    CHECK(v["temas"]["filas"].size() == 2 && v["temas"]["filas"][0]["estado"] == "actual" &&
              v["temas"]["filas"][0]["detalle"] == "Laura, 10 min",
          "los temas");
    s.m.ahoraMs += 11 * 60000;
    CHECK(valores()["ahora"]["hasta"] == "Se pasó del tiempo", "se pasó");
    CHECK(s("tarea", {{"texto", "Avisar"}}) && s("decision", {{"texto", "Se hace"}}), "lo acordado");
    v = valores();
    CHECK(v["tareas"]["filas"][0]["detalle"] == "Falta quién, sin fecha" && v["decisiones"]["filas"][0]["titulo"] == "Se hace",
          "tareas y decisiones");
    CHECK(publico(s.v()).dump().find("tablero") == std::string::npos, "no va dos veces en la página");
}
} // namespace

int main() {
    lasLineas();
    elTiempo();
    losAcuerdos();
    elTablero();
    return fin();
}
