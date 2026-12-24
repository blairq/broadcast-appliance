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
    CHECK(s("tratar", {{"id", "m2"}}) && s.v()["temas"][0]["estado"] == "a_medias" &&
              s.v()["temas"][0]["usadoSeg"] == 240,
          "el que se dejó por otro queda a medias, con lo que llevó");
    s.m.ahoraMs += 60000;
    CHECK(s("tratar", {{"id", "m1"}}) && s.v()["temas"][0]["empezoMs"] == s.m.ahoraMs - 240000,
          "al retomarlo sigue con lo usado");
    CHECK(s("sumar_minutos") && s.v()["temas"][0]["minutos"] == 15, "cinco más al que se trata");
    CHECK(s("siguiente") && s.v()["temas"][2]["estado"] == "actual", "sigue el que faltaba");
    CHECK(s("siguiente") && !s("siguiente") && !s("sumar_minutos"), "se cierra el último y no hay más");
    CHECK(s("anterior") && s.v()["temas"][2]["estado"] == "actual", "un toque de más: se vuelve al último");
    CHECK(s("siguiente"), "y se cierra de nuevo");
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
    CHECK(s.o->archivo(s.d, "minuta", s.m)["nombre"] == "minuta-2026-10-24-1.txt" &&
              s.o->archivo(s.o->vacio(), "minuta", s.m).is_null(),
          "el archivo, si hay algo que contar");

    s.m.dia = "2026-10-31";
    CHECK(s("nueva"), "el lunes siguiente");
    const json v = s.v();
    CHECK(v["tareas"].size() == 2 && v["privado"]["deAntes"].size() == 2, "lo pendiente pasa a la próxima");
    CHECK(v["temas"].size() == 3 && v["temas"][0]["titulo"] == "Presupuesto" && v["temas"][1]["titulo"] == "Obra" &&
              v["temas"][2]["titulo"] == "Si se toma a alguien",
          "lo no tratado, el que quedó en curso y lo no resuelto vuelven como temas");
    CHECK(v["decisiones"].empty() && v["abiertos"].empty() &&
              v["privado"]["titulo"] == "Lunes de operaciones" && v["privado"]["anteriores"] == 1,
          "la hoja empieza limpia y la anterior queda");
}

void deshacerElDeMas() {
    Sesion s("acuerdos");
    s("temas", {{"texto", "A\nB\nC"}});
    s("siguiente");
    s.m.ahoraMs += 300000;
    s("siguiente"), s.m.ahoraMs += 1000;
    CHECK(s("anterior") && s.v()["temas"][0]["estado"] == "actual" && s.v()["temas"][1]["estado"] == "pendiente",
          "dos toques seguidos: vuelve al de antes, y el otro sigue sin tratar");
    s("tarea", {{"texto", "Avisar"}}), s("tarea", {{"texto", "Llamar"}});
    CHECK(s("quitar", {{"id", "t1"}}) && s.v()["privado"]["quitado"]["texto"] == "Avisar", "se sabe qué se quitó");
    CHECK(s("siguiente") && s("devolver"), "en el medio cambió otra cosa");
    const json v = s.v();
    CHECK(v["tareas"].size() == 2 && v["tareas"][0]["texto"] == "Avisar" && v["temas"][1]["estado"] == "actual" &&
              v["privado"]["quitado"].is_null(),
          "vuelve la línea a su lugar, y nada más");
    CHECK(!s("devolver"), "una sola vez");
}

void laHojaCompleta() {
    Sesion s("acuerdos");
    s("reunion", {{"titulo", "Lunes de operaciones"}});
    s("temas", {{"texto", "Presupuesto\nObra"}});
    s("siguiente");
    CHECK(s("presentes", {{"nombres", "Ana\nLuis"}}) && s("presentes", {{"nombres", "ana\nMarina"}, {"sumar", true}}) &&
              s.v()["privado"]["presentes"].size() == 3,
          "nadie dos veces");
    CHECK(!s("nota", {{"texto", ""}}) && s("nota", {{"texto", "Marina pidió los planos"}}), "una nota");
    CHECK(s("abierto", {{"texto", "El depósito"}, {"quien", "Luis"}}), "sin resolver, con quién lo trae");
    const std::string m = s.v()["privado"]["minuta"];
    CHECK(m.find("Estuvieron: Ana, Luis, Marina") != std::string::npos && m.find("Se trató: Presupuesto\n") != std::string::npos &&
              m.find("Marina pidió los planos") != std::string::npos && m.find("lo trae Luis") != std::string::npos,
          "la minuta dice quiénes, qué se trató y las notas");
    CHECK(s("nueva"), "la próxima");
    json v = s.v();
    CHECK(v["privado"]["reuniones"].size() == 1 && v["privado"]["reuniones"][0]["minuta"] == m &&
              v["temas"][2]["quien"] == "Luis" && v["notas"].empty() && v["privado"]["presentes"].empty(),
          "la anterior se puede volver a leer, y el tema vuelve con quien lo trae");
    CHECK(v["anteriores"].empty(), "en la página no, salvo que se elija");
    CHECK(s("reunion", {{"anterioresEnPagina", true}}) && s.v()["anteriores"][0]["abiertos"][0] == "El depósito" &&
              s.v()["anteriores"].dump().find("minuta") == std::string::npos,
          "elegida, sin la minuta");
    CHECK(s.o->archivo(s.d, "cita", s.m).is_null() && s("entrada", {{"entrada", "#pin=1"}, {"cita", "BEGIN:VCALENDAR"}}) &&
              s.v()["entrada"] == "#pin=1" && s.o->archivo(s.d, "cita", s.m)["texto"] == "BEGIN:VCALENDAR\r\n",
          "la cita para adjuntar");
}

void elTablero() {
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
    CHECK(v["tareas"]["filas"][0]["detalle"] == "sin fecha, Falta quién" && v["decisiones"]["filas"][0]["titulo"] == "Se hace",
          "tareas y decisiones");
    CHECK(publico(s.v()).dump().find("tablero") == std::string::npos, "no va dos veces en la página");
    // Lo que se elige mostrar es de la reunión: queda guardado y los datos no se pierden al cambiarlo.
    CHECK(v["muestra"] == "nada" && s("tablero", {{"muestra", "Tareas"}, {"letra", "grande"}}), "con mayúscula también");
    v = valores();
    CHECK(v["muestra"] == "tareas" && v["letra"] == "grande" && v["tareas"]["filas"].size() == 1, "los datos siguen");
    CHECK(!s("tablero", {{"muestra", "todo"}}) && valores()["muestra"] == "tareas", "lo que no existe se dice");
    CHECK(s("tarea", {{"texto", "Pagar"}, {"quien", "Ana"}, {"vence", "2026-10-20"}}) && s("tarea", {{"id", "t1"}, {"hecha", true}}),
          "una vencida y una hecha");
    v = valores();
    CHECK(v["tareas"]["filas"].size() == 1 && v["tareas"]["filas"][0]["estado"] == "vencida" &&
              v["tareas"]["filas"][0]["detalle"] == "venció el 20/10, Ana",
          "las hechas no ocupan lugar, y la fecha va adelante");
    CHECK(s("nueva") && valores()["muestra"] == "ahora" && valores()["letra"] == "grande",
          "al empezar otra no queda a la vista lo de la anterior");
    // En Buenos Aires: el que mira desde otro país tiene que saber de dónde es la hora.
    s.m.medianoche = [](const std::string&) { return std::int64_t{1792810800000}; };
    s.m.ahoraMs = 1792810800000 + 36'000'000;
    s("temas", {{"texto", "Obra - 10 min"}}), s("siguiente");
    CHECK(valores()["ahora"]["hasta"] == "Hasta las 10:10 (UTC-3)", "con su huso");
}
/// Despedir al cliente saca de la llamada, no de la página: lo marcado no sale de la ventana.
void loReservado() {
    Sesion s("acuerdos");
    s("temas", {{"texto", "Precios"}});
    s("siguiente");
    CHECK(s("decision", {{"texto", "Bajar el precio a 90"}, {"reservado", true}}) &&
              s("nota", {{"texto", "No decirle al cliente el margen"}, {"reservado", true}}) &&
              s("tarea", {{"texto", "Revisar costos"}, {"quien", "Marina"}, {"reservado", true}}) &&
              s("abierto", {{"texto", "El margen del año que viene"}, {"reservado", true}}),
          "se marca al anotarlo");
    CHECK(s("tarea", {{"texto", "Mandar propuesta"}, {"quien", "Marina"}}) && s("decision", {{"texto", "Se presenta el lunes"}}),
          "y lo demás, como siempre");
    s.m.ahoraMs += 1000;
    CHECK(s("nota", {{"texto", "Hablamos de sueldos"}}) && s("nota", {{"id", "n2"}, {"reservado", true}}), "o después");
    const json v = s.v();
    const std::string pagina = publico(v).dump();
    for (const char* x : {"Bajar el precio", "margen", "Revisar costos", "sueldos", "reservado"})
        CHECK(pagina.find(x) == std::string::npos, "nada de eso en los datos de la página");
    CHECK(v["decisiones"].size() == 1 && v["tareas"].size() == 1, "lo otro sí");
    const json p = v["privado"];
    CHECK(p["decisiones"].size() == 2 && p["notas"].size() == 2 && p["notas"][1]["reservado"] == true,
          "la ventana lo tiene todo, marcado");
    const std::string minuta = p["minuta"], suyo = p["porPersona"][0]["texto"], aparte = p["reservado"];
    CHECK(minuta.find("90") == std::string::npos && minuta.find("margen") == std::string::npos &&
              minuta.find("Revisar costos") == std::string::npos && minuta.find("sueldos") == std::string::npos &&
              minuta.find("Se presenta el lunes") != std::string::npos,
          "ni en la minuta");
    CHECK(suyo.find("Revisar costos") == std::string::npos && suyo.find("margen") == std::string::npos &&
              suyo.find("Mandar propuesta") != std::string::npos,
          "ni en lo de cada uno");
    CHECK(aparte.find("Bajar el precio a 90") != std::string::npos && aparte.find("Revisar costos") != std::string::npos &&
              aparte.find("sueldos") != std::string::npos,
          "aparte, para leerlo en la ventana");
    CHECK(s("tablero", {{"muestra", "decisiones"}}) && s.rotulo("tablero-reunion").dump().find("90") == std::string::npos &&
              s.rotulo("tablero-reunion").dump().find("Revisar costos") == std::string::npos,
          "ni en el tablero de la imagen");
    CHECK(s.o->archivo(s.d, "minuta", s.m)["texto"].get<std::string>().find("margen") == std::string::npos,
          "ni en el archivo");
    CHECK(s("reunion", {{"anterioresEnPagina", true}}) && s("nueva"), "la próxima");
    const json w = s.v();
    CHECK(publico(w).dump().find("90") == std::string::npos && publico(w).dump().find("margen") == std::string::npos &&
              w["anteriores"][0]["decisiones"].size() == 1,
          "ni en las anteriores publicadas");
    CHECK(w["privado"]["reuniones"][0]["reservado"].get<std::string>().find("90") != std::string::npos,
          "la anterior lo guarda, aparte");
    CHECK(w["temas"].size() == 1 && w["privado"]["abiertos"].size() == 1 && w["privado"]["abiertos"][0]["reservado"] == true &&
              w["privado"]["tareas"].size() == 2 && publico(w).dump().find("Revisar costos") == std::string::npos,
          "lo reservado que sigue no se vuelve un tema ni pierde la marca");
}

/// El nombre y el día de la minuta son los de la reunión, y cada reunión tiene su archivo.
void laMinutaDeCadaReunion() {
    Sesion s("acuerdos");
    s.m.dia = "2026-12-24";
    s("temas", {{"texto", "Presupuesto\nObra"}});
    s("reunion", {{"titulo", "Lunes de operaciones"}, {"dia", "2026-12-28"}});
    s.m.dia = "2026-12-28";
    s("siguiente"), s("decision", {{"texto", "PRIMERA"}});
    CHECK(s.v()["privado"]["minuta"].get<std::string>().rfind("Lunes de operaciones (28/12)", 0) == 0,
          "preparada antes: el nombre y el día de la reunión");
    const std::string uno = s.o->archivo(s.d, "minuta", s.m)["nombre"];
    s("nueva");
    CHECK(s.v()["privado"]["dia"] == "" && s.v()["privado"]["reuniones"][0]["dia"] == "2026-12-28",
          "la próxima no se queda con el día de la anterior");
    s.m.dia = "2027-01-04";
    s("siguiente"), s("decision", {{"texto", "SEGUNDA"}});
    CHECK(s.v()["privado"]["minuta"].get<std::string>().rfind("Lunes de operaciones (4/1)", 0) == 0,
          "sin día cargado, el día en que se empezó");
    const std::string dos = s.o->archivo(s.d, "minuta", s.m)["nombre"];
    s("nueva");
    s("siguiente"), s("decision", {{"texto", "TERCERA"}});
    const std::string tres = s.o->archivo(s.d, "minuta", s.m)["nombre"];
    CHECK(uno != dos && dos != tres && uno != tres && tres.find("2027-01-04") != std::string::npos,
          "dos semanas seguidas y dos el mismo día: tres archivos");
}

/// «Preparar la próxima» no pierde nada.
void laProxima() {
    Sesion s("acuerdos");
    s("temas", {{"texto", "Uno\nDos"}});
    s("siguiente"), s("siguiente"), s("siguiente");
    s("presentes", {{"nombres", "Ana\nLuis"}});
    CHECK(s("nueva") && s.v()["privado"]["reuniones"].size() == 1 &&
              s.v()["privado"]["reuniones"][0]["minuta"].get<std::string>().find("Estuvieron: Ana, Luis") != std::string::npos,
          "sin notas, igual se guarda");
    CHECK(s("nueva") && s.v()["privado"]["reuniones"].size() == 1, "una vacía no");
    s.m.deAfuera = true, s.m.grabaDesdeMs = s.m.ahoraMs - 1000;
    CHECK(!s("nueva"), "grabando, el asistente no cierra la reunión");
    s.m.deAfuera = false, s.m.grabaDesdeMs = 0;
    for (int i = 0; i < 70; ++i)
        s("presentes", {{"nombres", "Ana"}}), s("nueva");
    CHECK(s.v()["privado"]["reuniones"].size() == 60 && s.v()["privado"]["guardadas"] == 60, "se ven todas las guardadas");
    CHECK(!s("tarea", {{"texto", "X"}, {"vence", "2026-02-31"}}) && s("tarea", {{"texto", "X"}, {"vence", "2028-02-29"}}),
          "el 31 de febrero no existe; el 29 de un bisiesto sí");
}
} // namespace

int main() {
    lasLineas();
    elTiempo();
    losAcuerdos();
    deshacerElDeMas();
    laHojaCompleta();
    elTablero();
    loReservado();
    laMinutaDeCadaReunion();
    laProxima();
    return fin();
}
