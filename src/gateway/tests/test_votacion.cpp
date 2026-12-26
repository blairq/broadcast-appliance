// ============================================================================
// src/gateway/tests/test_votacion.cpp — la urna
//
//   1. Abrir: hace falta pregunta y al menos dos opciones.
//   2. Encuesta: uno por telefono, y volver a votar cambia el voto.
//   3. Formal: hace falta un codigo del padron; el telefono NO alcanza.
//   4. El quorum: «votaron 12 de 40», con el denominador del padron.
//   5. Secreta no es anonima: se sabe QUIEN voto, no QUE voto.
//   6. En vivo: el resultado no se ve hasta cerrar, salvo que se deje.
//   7. Abrir otra no arrastra los votos de la anterior.
//   8. La urna sobrevive a la sala (G-2): la foto que guarda la app la vuelve a armar
//      igual; en una secreta la foto no dice quién votó qué y lo que vuelve queda sellado.
//   9. Los códigos no van en claro (web 15): la foto lleva sus marcas (HMAC con la clave del
//      almacén); con la misma clave la urna restaurada los reconoce, con otra no; una foto
//      vieja con los códigos en claro se pasa a marcas.
//  10. Una boleta por socio: el que trae poderes vota por varios con su código, cada boleta
//      con su peso; el que llega tarde entra y el que se va sin votar sale.
//  11. La secreta no se deduce: abierta, el recuento no sale; ni la foto ni otro teléfono con
//      el mismo código dicen qué se votó.
//  12. Se puede probar: hora de cierre, regla fija, comprobantes y la cadena de huellas.
// ============================================================================
#include <cstdio>
#include <map>
#include <string>

#include "Votacion.hpp"

using ba::gateway::Votacion;
using json = nlohmann::json;

namespace {

int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);                                 \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (false)

const std::vector<std::string> kSiNo = {"A favor", "En contra"};

int votosDe(const json& resultado, const char* opcion) {
    for (const json& o : resultado)
        if (o["opcion"] == opcion) return o["votos"].get<int>();
    return -1;
}

// --- 1) Abrir ---------------------------------------------------------------
void abrir() {
    Votacion v;
    CHECK(v.estado()["hubo"] == false, "antes de abrir ninguna, no hay nada que mirar");
    CHECK(!v.abrir("", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 1), "sin pregunta no abre");
    CHECK(!v.abrir("¿Aprobamos?", {"Solo una"}, Votacion::Modo::Encuesta, false, {}, 0, 1),
          "con una sola opcion no hay nada que decidir");
    CHECK(!v.abrir("¿Aprobamos?", {}, Votacion::Modo::Encuesta, false, {}, 0, 1), "sin opciones tampoco");
    CHECK(v.abrir("¿Aprobamos el balance?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 1000),
          "con pregunta y dos opciones, si");
    CHECK(v.hayAbierta(), "queda abierta");
    // Las opciones que terminan en acento llegan enteras: «Si» proyectado como
    // «S» fue un bug de verdad.
    Votacion a;
    a.abrir("¿Aprobamos el café?", {"Sí", "No", "Abstención"}, Votacion::Modo::Encuesta, false, {}, 0, 1);
    const json e = a.estado();
    CHECK(e["pregunta"] == "¿Aprobamos el café?", "la pregunta con acento al final llega entera");
    CHECK(e["resultado"][0]["opcion"] == "Sí", "«Sí» sigue siendo «Sí»");
    CHECK(e["resultado"][2]["opcion"] == "Abstención", "y «Abstención» tampoco se corta");
    CHECK(v.cerrar(), "y se cierra");
    CHECK(!v.hayAbierta(), "queda cerrada");
    CHECK(!v.cerrar(), "cerrar la que ya esta cerrada avisa");
}

// --- 2) Encuesta ------------------------------------------------------------
void encuesta() {
    Votacion v;
    v.abrir("¿De que tema hablamos?", {"Uno", "Dos"}, Votacion::Modo::Encuesta, false, {}, 0, 1000);
    CHECK(v.votar("tel-1", "", 0).empty(), "vota uno");
    CHECK(v.votar("tel-2", "", 1).empty(), "vota otro");
    json e = v.estado();
    CHECK(e["votaron"] == 2, "votaron dos");
    CHECK(votosDe(e["resultado"], "Uno") == 1 && votosDe(e["resultado"], "Dos") == 1, "uno por lado");

    // Volver a votar CAMBIA, no suma: el que se equivoco de boton tiene que
    // poder arreglarlo.
    CHECK(v.votar("tel-1", "", 1).empty(), "puede cambiar");
    e = v.estado();
    CHECK(e["votaron"] == 2, "siguen siendo dos votantes");
    CHECK(votosDe(e["resultado"], "Dos") == 2, "y ahora los dos votaron lo mismo");

    CHECK(!v.votar("tel-3", "", 9).empty(), "una opcion que no existe se rechaza");
    CHECK(!v.votar("", "", 0).empty(), "sin telefono no se puede contar");
    v.cerrar();
    CHECK(!v.votar("tel-9", "", 0).empty(), "cerrada no se vota mas");
}

// --- 3, 4 y 5) Formal -------------------------------------------------------
void formal() {
    Votacion v;
    const std::map<std::string, std::string> padron{
        {"A1B2", "José Pérez"}, {"C3D4", "Luis Gómez"}, {"E5F6", "Marta Ruiz"}};
    // Cuarenta con derecho a voto, tres presentes: el denominador es el del
    // padron, no el de los que estan.
    v.abrir("¿Aprobamos el balance?", kSiNo, Votacion::Modo::Formal, false, padron, 40, 1000);

    // EL TELEFONO NO ALCANZA: se borra el sitio y se vota de nuevo.
    CHECK(!v.votar("tel-1", "", 0).empty(), "sin codigo no vota");
    CHECK(!v.votar("tel-1", "ZZZZ", 0).empty(), "con un codigo que no esta en el padron, tampoco");
    CHECK(v.votar("tel-1", "A1B2", 0).empty(), "con el suyo, si");

    // El mismo codigo desde OTRO telefono no cambia el voto: el codigo lo conoce tambien
    // la mesa que lo entrego. Desde el mismo, si, y sigue siendo uno.
    CHECK(v.votar("tel-1", "A1B2", 1).empty(), "puede cambiarlo desde su telefono");
    const std::string otro = v.votar("tel-99", "A1B2", 0);
    CHECK(std::string(Votacion::codigoDeMotivo(otro)) == "otro_telefono", "desde otro telefono, no");
    json e = v.estado();
    CHECK(e["votaron"] == 1 && votosDe(e["resultado"], "En contra") == 1, "y sigue siendo UN voto, el suyo");

    v.votar("tel-2", "C3D4", 0);
    e = v.estado();
    CHECK(e["votaron"] == 2, "votaron dos");
    CHECK(e["podian"] == 40, "de cuarenta que podian: sin el denominador, dos a favor parece unanime");
    CHECK(e["faltanVotar"].size() == 1, "y falta uno de los presentes");
    CHECK(e["faltanVotar"][0] == "Marta Ruiz", "con nombre y todo");
    CHECK(e["quienes"].size() == 2, "se sabe quienes votaron");
    CHECK(e["quienes"][0].contains("opcion"), "y en una abierta, que voto cada uno");

    // SECRETA: se sabe QUIEN voto (hace falta para el quorum), no QUE voto.
    Votacion s;
    s.abrir("¿Aprobamos?", kSiNo, Votacion::Modo::Formal, true, padron, 40, 1000);
    s.votar("tel-1", "A1B2", 0);
    const json se = s.estado();
    CHECK(se["secreta"] == true, "es secreta");
    CHECK(se["quienes"].size() == 1, "se sabe que Jose voto");
    CHECK(!se["quienes"][0].contains("opcion"), "pero no que voto");
    CHECK(se["resultado"].empty() && se["opciones"].size() == 2, "ni como va: con quien voto recien, se deduce");
    s.cerrar(2000);
    CHECK(votosDe(s.estado()["resultado"], "A favor") == 1, "cerrada, el recuento sale");
}

// --- 6) En vivo -------------------------------------------------------------
void en_vivo() {
    Votacion v;
    v.abrir("¿Aprobamos?", kSiNo, Votacion::Modo::Formal, false, {{"A1", "Ana"}}, 1, 1000);
    v.votar("tel-1", "A1", 0);
    json p = v.estadoPublico("tel-1", "A1");
    CHECK(p["hay"] == true && p["abierta"] == true, "hay una abierta");
    CHECK(p["miVoto"] == 0, "y el telefono ve lo que voto");
    CHECK(!p.contains("resultado"),
          "pero NO el resultado: ver que va perdiendo cambia lo que vota el que falta");

    v.setMostrarEnVivo(true);
    p = v.estadoPublico("tel-1", "A1");
    CHECK(p.contains("resultado"), "salvo que se deje a proposito");

    v.setMostrarEnVivo(false);
    v.cerrar();
    p = v.estadoPublico("tel-1", "A1");
    CHECK(p.contains("resultado"), "cerrada, el resultado se ve siempre");

    // Un telefono sin codigo ve la pregunta pero sabe que no puede votar.
    const json ajeno = v.estadoPublico("tel-2", "");
    CHECK(ajeno["puedeVotar"] == false, "el que no esta en el padron lo sabe antes de intentar");
}

// --- 7) Una por vez ---------------------------------------------------------
void una_por_vez() {
    Votacion v;
    v.abrir("¿Primera?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 1000);
    v.votar("tel-1", "", 0);
    v.votar("tel-2", "", 0);
    CHECK(v.estado()["votaron"] == 2, "dos votos en la primera");

    v.abrir("¿Segunda?", {"Sí", "No", "Abstención"}, Votacion::Modo::Encuesta, false, {}, 0, 2000);
    const json e = v.estado();
    CHECK(e["pregunta"] == "¿Segunda?", "abrir otra reemplaza a la anterior");
    CHECK(e["votaron"] == 0, "y NO arrastra los votos: son de otra pregunta");
    CHECK(e["resultado"].size() == 3, "con sus propias opciones");
}

// --- 8) El historial, que es lo que hace posible el acta ---------------------
void historial() {
    Votacion v;
    CHECK(v.historial().empty(), "sin ninguna cerrada, no hay historial");

    v.abrir("¿Punto uno?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 1000);
    v.votar("tel-1", "", 0);
    CHECK(v.historial().empty(), "una abierta todavia no esta en el historial");
    v.cerrar();
    CHECK(v.historial().size() == 1, "al cerrar, entra");
    CHECK(v.historial()[0]["pregunta"] == "¿Punto uno?", "con su pregunta");
    CHECK(votosDe(v.historial()[0]["resultado"], "A favor") == 1, "y su resultado");

    // Una asamblea vota varios puntos seguidos: el acta los lleva a TODOS.
    v.abrir("¿Punto dos?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 2000);
    v.votar("tel-1", "", 1);
    v.cerrar();
    CHECK(v.historial().size() == 2, "dos puntos votados, dos en el historial");
    CHECK(v.historial()[1]["pregunta"] == "¿Punto dos?", "en orden");
    CHECK(votosDe(v.historial()[1]["resultado"], "En contra") == 1, "cada una con lo suyo");

    // Reemplazar una SIN cerrarla igual la archiva: para el acta importa que se
    // voto, no que alguien se haya acordado de apretar cerrar.
    v.abrir("¿Punto tres?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 3000);
    v.votar("tel-1", "", 0);
    v.abrir("¿Punto cuatro?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 4000);
    CHECK(v.historial().size() == 3, "la que se reemplazo sin cerrar igual quedo");
    CHECK(v.historial()[2]["pregunta"] == "¿Punto tres?", "y es la que era");

    v.olvidarHistorial();
    CHECK(v.historial().empty(), "se puede vaciar para el evento siguiente");
}

void sobrevive() {
    const std::map<std::string, std::string> padron = {{"AAA", "Ana"}, {"BBB", "Beto"}, {"CCC", "Ceci"}};
    // Pública: vuelve entera, y se puede seguir votando y cambiando.
    {
        Votacion v;
        v.abrir("¿Punto?", kSiNo, Votacion::Modo::Formal, false, padron, 3, 1000);
        v.votar("", "AAA", 0);
        v.votar("", "BBB", 1);
        const json f = v.foto();
        Votacion otra;
        otra.restaurar(f);
        CHECK(otra.estado() == v.estado(), "la foto la vuelve a armar igual");
        CHECK(otra.votar("", "AAA", 1).empty(), "y se sigue pudiendo cambiar el voto");
        CHECK(otra.votar("", "CCC", 0).empty(), "y votar el que faltaba");
        CHECK(votosDe(otra.estado()["resultado"], "En contra") == 2, "con la cuenta bien");
    }
    // Secreta: la foto no lleva quién votó qué; lo que vuelve cuenta pero queda sellado.
    {
        Votacion v;
        v.abrir("¿Secreta?", kSiNo, Votacion::Modo::Formal, true, padron, 3, 1000);
        v.votar("", "AAA", 0);
        v.votar("", "BBB", 0);
        const json f = v.foto();
        CHECK(!f.contains("votos") && f["votaron"].size() == 2, "la foto de una secreta no dice quién votó qué");
        Votacion otra;
        otra.restaurar(f);
        CHECK(otra.estado()["votaron"] == 2, "los votos de antes cuentan");
        CHECK(!otra.votar("", "AAA", 1).empty(), "uno sellado no se puede cambiar");
        CHECK(otra.votar("", "CCC", 1).empty(), "el que faltaba vota");
        CHECK(otra.estado()["faltanVotar"].empty(), "ya no falta nadie");
        otra.cerrar(2000);
        CHECK(votosDe(otra.estado()["resultado"], "A favor") == 2 && votosDe(otra.estado()["resultado"], "En contra") == 1,
              "y al cerrar, la cuenta es la de todos");
    }
    // Vacía: sin nada.
    Votacion v;
    v.abrir("¿x?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 1);
    v.restaurar(json::object());
    CHECK(!v.hayAbierta() && v.estado()["hubo"] == false, "una foto vacía la deja sin nada (otro evento)");
}

void codigos_no_en_claro() {
    const std::map<std::string, std::string> padron = {{"AAA111", "Ana"}, {"BBB222", "Beto"}};
    Votacion v;
    v.setClaveCodigos("clave-de-prueba");
    v.abrir("¿Punto?", kSiNo, Votacion::Modo::Formal, false, padron, 2, 1000);
    v.votar("", "AAA111", 0);
    const std::string texto = v.foto().dump();
    CHECK(texto.find("AAA111") == std::string::npos && texto.find("BBB222") == std::string::npos,
          "la foto no lleva los códigos en claro");
    Votacion misma;
    misma.setClaveCodigos("clave-de-prueba");
    misma.restaurar(v.foto());
    CHECK(misma.votar("", "AAA111", 1).empty() && misma.estado()["votaron"] == 1, "con la misma clave, reconoce el código (cambia el voto)");
    CHECK(misma.estadoPublico("", "BBB222")["puedeVotar"] == true, "y sabe quién puede votar");
    Votacion otra;
    otra.setClaveCodigos("otra-clave");
    otra.restaurar(v.foto());
    CHECK(!otra.votar("", "AAA111", 1).empty(), "con otra clave, la foto sola no deja votar");
    // Una foto de antes, con los códigos en claro.
    const json vieja{{"hubo", true},       {"abierta", true}, {"modo", "formal"}, {"pregunta", "¿Viejo?"},
                     {"opciones", kSiNo},  {"podian", 2},     {"habilitados", {{"AAA111", "Ana"}, {"BBB222", "Beto"}}},
                     {"votos", {{"AAA111", 0}}}};
    Votacion migrada;
    migrada.setClaveCodigos("clave-de-prueba");
    migrada.restaurar(vieja);
    CHECK(migrada.estado()["votaron"] == 1 && migrada.votar("", "BBB222", 1).empty(), "una foto vieja se lee");
    CHECK(migrada.votar("", "AAA111", 1).empty() && migrada.estado()["votaron"] == 2, "y su voto es el mismo (se cambia, no se suma)");
    CHECK(migrada.foto().dump().find("AAA111") == std::string::npos, "y al guardarla de nuevo, ya sin el código en claro");
}

// --- 10) Poderes, pesos y los que llegan tarde ---------------------------------
Votacion::Apertura consorcio(bool secreta) {
    Votacion::Apertura a;
    a.pregunta = "¿Se aprueba la cuota extraordinaria?";
    a.opciones = {"A favor", "En contra", "Abstención"};
    a.modo = Votacion::Modo::Formal;
    a.secreta = secreta;
    a.vinculante = a.ponderada = true;
    // Ana trae los poderes de Beto y Ceci; Dino vota por él.
    a.habilitados["ANA222"] = {"Ana", {{"ana", "Ana", Votacion::pesoDe(10.1)}, {"beto", "Beto", Votacion::pesoDe(20.2), true}, {"ceci", "Ceci", Votacion::pesoDe(5), true}}};
    a.habilitados["DINO22"] = {"Dino", {{"dino", "Dino", Votacion::pesoDe(30)}}};
    a.podian = 10;
    a.podianPeso = Votacion::pesoDe(100);
    a.presentes = 4;
    a.presentesPeso = Votacion::pesoDe(65.3);
    a.regla = {{"mayoria", "absoluta"}};
    a.ahoraMs = 1000;
    return a;
}

void poderes_y_pesos() {
    Votacion v;
    Votacion::Apertura a = consorcio(false);
    CHECK(v.abrir(a), "abre con boletas");
    json p = v.estadoPublico("tel-ana", "ANA222");
    CHECK(p["boletas"].size() == 3 && p["boletas"][0]["nombre"] == "Ana" && p["boletas"][0]["poder"] == false,
          "Ana ve sus tres boletas, la suya primero");
    CHECK(p["vinculante"] == true, "y que decide");
    CHECK(p["base"] == "presentes" && p["basePeso"].get<double>() == 65.3, "los porcentajes, sobre los presentes como el acta");
    CHECK(!v.estadoPublico("tel-dino", "DINO22").contains("boletas"), "el que vota solo por él no ve boletas");

    CHECK(v.votar("tel-ana", "ANA222", 0).empty(), "vota por los tres de una vez");
    json e = v.estado();
    CHECK(e["votaron"] == 3 && votosDe(e["resultado"], "A favor") == 3, "son tres votos");
    CHECK(e["resultado"][0]["peso"].get<double>() == 35.3, "que pesan 10,1 + 20,2 + 5 = 35,3, exacto");
    // Uno de los que representa le pidió otra cosa.
    int deBeto = -1;
    for (const json& b : p["boletas"]) if (b["nombre"] == "Beto") deBeto = b["n"].get<int>();
    CHECK(v.votar("tel-ana", "ANA222", 1, deBeto).empty(), "y cambia solo la de Beto");
    e = v.estado();
    CHECK(votosDe(e["resultado"], "A favor") == 2 && e["resultado"][1]["peso"].get<double>() == 20.2, "esa sola");
    bool dicePor = false;
    for (const json& q : e["quienes"]) dicePor |= q["nombre"] == "Beto" && q["por"] == "Ana" && q["opcion"] == "En contra";
    CHECK(dicePor, "y consta quién votó por él");
    CHECK(!v.votar("tel-ana", "ANA222", 0, 7).empty(), "una boleta que no existe se rechaza");

    // Con la votación abierta llega Beto en persona (ya votaron por él) y Elsa (nadie); Dino se va.
    a.habilitados["BETO22"] = {"Beto", {{"beto", "Beto", Votacion::pesoDe(20.2)}}};
    a.habilitados["ELSA22"] = {"Elsa", {{"elsa", "Elsa", Votacion::pesoDe(8)}}};
    a.habilitados["ANA222"].boletas.erase(a.habilitados["ANA222"].boletas.begin() + 1);
    a.habilitados.erase("DINO22");
    CHECK(v.actualizarHabilitados(a.habilitados, 10, a.podianPeso, 4, Votacion::pesoDe(43.3)), "se actualiza abierta");
    CHECK(std::string(Votacion::codigoDeMotivo(v.votar("tel-beto", "BETO22", 0))) == "representado",
          "por Beto ya se votó: no vota dos veces");
    CHECK(v.conoce("BETO22") && !v.conoce("NADIE2") && !v.conoce(""), "su código es de alguien: no cuenta como un intento de adivinar");
    CHECK(v.votar("tel-elsa", "ELSA22", 0).empty(), "la que llegó tarde vota");
    CHECK(!v.votar("tel-dino", "DINO22", 0).empty(), "el que se fue sin votar, no");
    CHECK(v.estado()["votaron"] == 4 && v.estado()["faltanVotar"].empty(), "cuatro votos, no falta nadie");
    CHECK(v.cerrar(5000) && !v.actualizarHabilitados(a.habilitados, 1, 1, 1, 1), "cerrada no se toca más");

    // El representado llega ANTES de que voten por él: su boleta es suya.
    Votacion w;
    a = consorcio(false);
    w.abrir(a);
    a.habilitados["BETO22"] = {"Beto", {{"beto", "Beto", Votacion::pesoDe(20.2)}}};
    a.habilitados["ANA222"].boletas.erase(a.habilitados["ANA222"].boletas.begin() + 1);
    w.actualizarHabilitados(a.habilitados, 10, a.podianPeso, 4, a.presentesPeso);
    CHECK(w.votar("t1", "ANA222", 0).empty() && w.votar("t2", "BETO22", 1).empty() && w.estado()["votaron"] == 3,
          "Ana vota por ella y por Ceci; Beto, por él");

    // Dos códigos que traen al mismo socio: una sola boleta.
    Votacion x;
    a = consorcio(false);
    a.habilitados["DINO22"].boletas.push_back({"beto", "Beto", Votacion::pesoDe(20.2), true});
    x.abrir(a);
    x.votar("t1", "ANA222", 0);
    x.votar("t2", "DINO22", 1);
    CHECK(x.estado()["votaron"] == 4, "cuatro socios, cuatro votos, aunque a uno lo traigan dos");

    // Y todo vuelve de una caída.
    Votacion otra;
    otra.restaurar(json::parse(v.foto().dump()));
    CHECK(otra.estado() == v.estado() && otra.historial() == v.historial(), "la foto lleva boletas, pesos y regla");
}

// --- 11) La secreta no se deduce -------------------------------------------------
void secreta_de_verdad() {
    Votacion v;
    v.setClaveCodigos("clave-de-prueba");
    v.abrir(consorcio(true));
    v.setMostrarEnVivo(true);
    v.votar("tel-dino", "DINO22", 1);
    CHECK(!v.estadoPublico("", "").contains("resultado"), "abierta no muestra el resultado ni pidiéndolo");
    CHECK(v.estadoPublico("tel-dino", "DINO22")["miVoto"] == -1 && v.estadoPublico("tel-dino", "DINO22")["yaVoto"] == true,
          "ni el teléfono desde el que votó dice qué: puede ser el de la mesa");
    const json mesa = v.estadoPublico("tel-mesa", "DINO22");
    CHECK(mesa["miVoto"] == -1 && mesa["yaVoto"] == true, "otro con su código ve que votó, no qué");
    CHECK(!mesa.contains("comprobantes"), "ni su comprobante");
    const json f = v.foto();
    CHECK(!f.contains("votos") && !f.contains("conteo"), "la foto no dice cómo va");
    CHECK(f["recuento"]["cifrado"] != v.foto()["recuento"]["cifrado"], "ni se ve si cambió: se cifra distinto cada vez");
    Votacion sinClave;
    sinClave.setClaveCodigos("otra");
    sinClave.restaurar(f);
    sinClave.cerrar(1);
    CHECK(votosDe(sinClave.estado()["resultado"], "En contra") <= 0, "sin la clave, el archivo no lo dice");
    // Y no da un resultado: con todos a favor salía «rechazado». Dice que no se puede contar.
    CHECK(sinClave.estado().value("ilegible", false) && sinClave.estado()["decision"]["veredicto"] == "ilegible",
          "sin poder leer los votos: «ilegible», nunca «rechazado»");
    CHECK(sinClave.estadoPublico("", "").value("ilegible", false) && !sinClave.estadoPublico("", "").contains("resultado"),
          "los teléfonos y la pantalla tampoco muestran un resultado en cero");
    CHECK(sinClave.historial().back().value("ilegible", false), "y el acta lo recibe así");
    Votacion deNuevo;
    deNuevo.setClaveCodigos("otra");
    deNuevo.restaurar(json::parse(sinClave.foto().dump()));
    CHECK(deNuevo.estado().value("ilegible", false), "volver a guardarla con la clave nueva no la vuelve legible");
    Votacion misma;
    misma.setClaveCodigos("clave-de-prueba");
    misma.restaurar(json::parse(f.dump()));
    CHECK(misma.estadoPublico("tel-dino", "DINO22").value("sellado", false),
          "seguida después de un corte, su voto ya entró en la cuenta: el teléfono no dice «podés cambiarlo»");
    CHECK(!misma.estado().value("ilegible", false), "con la clave, se lee");
    misma.cerrar(3000);
    CHECK(votosDe(misma.estado()["resultado"], "En contra") == 1 && misma.estado()["decision"]["veredicto"] == "rechazado",
          "con la clave vuelve entero, y con su peso decide");
    CHECK(!misma.estado()["resultado"][1].contains("peso") && misma.historial() == json::array({misma.estado()}), "el peso no se guarda ni se entrega");
    // Los coeficientes los conocen todos: «en contra, 30» sería decir «fue Dino».
    const json afuera = misma.estadoPublico("", "");
    CHECK(votosDe(afuera["resultado"], "En contra") == 1 && !afuera["resultado"][1].contains("peso") && !afuera["resultado"][0].contains("peso"),
          "el peso no sale a los teléfonos ni a la pantalla");
    CHECK(afuera["pesoReservado"] == true && misma.estado()["pesoReservado"] == true, "y se dice que está reservado");
    const json guardada = misma.historial()[0];
    for (const json& q : guardada["quienes"]) CHECK(!q.contains("opcion"), "el historial dice quién, no qué");

    // Si el estatuto exige las sumas, se dicen; con muy pocos votos, si se pide, ni el reparto.
    Votacion::Apertura a = consorcio(true);
    a.regla["sumas"] = true, a.regla["reservarPocos"] = true;
    Votacion con;
    con.abrir(a);
    con.votar("tel-dino", "DINO22", 1);
    con.cerrar(5000);
    const json r = con.estado()["resultado"][1];
    CHECK(r["peso"] == 30 && !r.contains("votos") && con.estado()["repartoReservado"] == true, "cada una se elige aparte");
    CHECK(!con.estadoPublico("", "")["resultado"][1].contains("votos"), "tampoco en la pantalla");

    // Con el mismo veredicto, el registro y su huella son los mismos se haya votado como se haya votado; y la
    // foto mide lo mismo antes y después de cada voto.
    std::set<std::string> huellas, largos;
    for (int ana = 0; ana < 3; ++ana)
        for (int dino = 0; dino < 3; ++dino) {
            Votacion::Apertura b = consorcio(true);
            b.regla["reservarPocos"] = true, b.regla["mayoria"] = "unanimidad_miembros";
            Votacion u;
            u.setClaveCodigos("clave-de-prueba");
            u.abrir(b);
            const auto medir = [&]() { largos.insert(std::to_string(u.foto()["recuento"]["cifrado"].get<std::string>().size())); };
            medir(), u.votar("tel-ana", "ANA222", ana), medir(), u.votar("tel-dino", "DINO22", dino), medir();
            u.cerrar(7000);
            huellas.insert(u.estado()["huella"].get<std::string>());
        }
    CHECK(huellas.size() == 1 && largos.size() == 1, "ni la huella ni el largo del archivo dicen qué se votó");

    // Una elección: el blanco no gana, y «todos los miembros» puede ser más que los que podían votar.
    a = consorcio(true);
    a.opciones = {"Inés", "Tomás", "En blanco"};
    a.regla = {{"blanco", 2}, {"miembros", 9}, {"miembrosPeso", 200}};
    con.abrir(a);
    con.votar("tel-ana", "ANA222", 2);
    con.votar("tel-dino", "DINO22", 1);
    con.cerrar(6000);
    const json gano{{"primeros", json::array({"Tomás"})}};
    CHECK(con.estado()["decision"] == gano, "gana el más votado, no el blanco");
}

// --- 12) La prueba ------------------------------------------------------------------
void prueba_del_resultado() {
    Votacion v;
    v.setClaveCodigos("clave-de-prueba");
    v.abrir(consorcio(true));
    v.votar("tel-ana", "ANA222", 0);
    v.votar("tel-dino", "DINO22", 1);
    const json mio = v.estadoPublico("tel-dino", "DINO22")["comprobantes"];
    CHECK(mio.size() == 1, "el que votó tiene su comprobante");
    v.cerrar(9000);
    CHECK(v.estado()["hastaMs"] == 9000, "queda la hora de cierre");
    json h = v.historial();
    CHECK(h[0]["regla"]["mayoria"] == "absoluta" && h[0]["hastaMs"] == 9000, "y la regla con la que se abrió");
    bool esta = false;
    for (const json& c : h[0]["comprobantes"]) esta |= c == mio[0];
    CHECK(esta && h[0]["comprobantes"].size() == 4, "su comprobante está entre los cuatro contados");

    // Reemplazar una secreta sin cerrarla: al historial va con su resultado.
    v.abrir(consorcio(true));
    v.votar("tel-dino", "DINO22", 0);
    Votacion::Apertura otra = consorcio(false);
    otra.ahoraMs = 12000;
    v.abrir(otra);
    v.cerrar(13000);
    h = v.historial();
    CHECK(h.size() == 3 && votosDe(h[1]["resultado"], "A favor") == 1 && h[1]["hastaMs"] == 12000,
          "la reemplazada queda entera y con su hora");
    CHECK(Votacion::cadenaIntacta(h), "la cadena cierra");
    CHECK(Votacion::cadenaIntacta(json::parse(h.dump())), "también leída de un archivo");
    json tocado = h;
    tocado[0]["resultado"][0]["votos"] = 9;
    CHECK(!Votacion::cadenaIntacta(tocado), "cambiar un número la rompe");
    tocado = h;
    tocado.erase(1);
    CHECK(!Votacion::cadenaIntacta(tocado), "sacar una votación también");
    CHECK(Votacion::cadenaIntacta(json::array()), "vacía, no hay nada roto");
}


// --- 11) La boleta por su id, la lista que cambia con el mismo total ----------------
// Ana trae los poderes de Beto y Ceci. Llega Beto: la lista de Ana se corre, y el teléfono que
// todavía tenía la vieja manda «Por Beto» por su lugar. Por el id, la urna lo rechaza y lo dice.
void boleta_por_id() {
    Votacion v;
    Votacion::Apertura a = consorcio(false);
    CHECK(v.abrir(a), "abre");
    json p = v.estadoPublico("tel-ana", "ANA222");
    std::string idBeto, idCeci;
    for (const json& b : p["boletas"]) {
        if (b["nombre"] == "Beto") idBeto = b.value("id", std::string());
        if (b["nombre"] == "Ceci") idCeci = b.value("id", std::string());
    }
    CHECK(!idBeto.empty() && !idCeci.empty() && idBeto != idCeci, "cada boleta trae su id");
    const int lista = p.value("lista", -1);
    // Llega Beto en persona: el total de presentes es el mismo (ya estaba representado).
    Votacion::Votantes hs = a.habilitados;
    hs["ANA222"].boletas = {{"ana", "Ana", Votacion::pesoDe(10.1)}, {"ceci", "Ceci", Votacion::pesoDe(5), true}};
    hs["BETO22"] = {"Beto", {{"beto", "Beto", Votacion::pesoDe(20.2)}}};
    CHECK(v.actualizarHabilitados(hs, a.podian, a.podianPeso, a.presentes, a.presentesPeso), "llega Beto");
    p = v.estadoPublico("tel-ana", "ANA222");
    CHECK(p.value("presentes", -1) == a.presentes && p.value("lista", -1) != lista,
          "con el mismo total, la versión de la lista cambia: el teléfono vuelve a preguntar");
    const std::string m = v.votar("tel-ana", "ANA222", 1, -1, idBeto);
    CHECK(std::string(Votacion::codigoDeMotivo(m)) == "llego", "«Por Beto» con la lista vieja: Beto llegó y vota por su cuenta");
    CHECK(v.estado()["votaron"] == 0, "y no se anotó nada a nadie");
    CHECK(v.votar("tel-ana", "ANA222", 1, -1, idCeci).empty(), "«Por Ceci» sigue siendo Ceci");
    bool deCeci = false, deOtro = false;
    const json quienes = v.estado()["quienes"];
    for (const json& q : quienes) (q["nombre"] == "Ceci" ? deCeci : deOtro) = true;
    CHECK(deCeci && !deOtro, "el voto es de Ceci, no del que quedó en su lugar");
    CHECK(Votacion::codigoDeMotivo(v.votar("tel-ana", "ANA222", 1, -1, "s:inventado")) == std::string("boleta"),
          "un id que no es de nadie: esa boleta no existe");
    // Se va alguien que no votó y llega otro: mismo total, otra lista.
    const int l2 = v.estadoPublico("tel-ana", "ANA222").value("lista", -1);
    CHECK(v.actualizarHabilitados(hs, a.podian, a.podianPeso, a.presentes, a.presentesPeso), "lo mismo otra vez");
    CHECK(v.estadoPublico("tel-ana", "ANA222").value("lista", -1) == l2, "sin cambios, la misma versión");
}

// --- 12) Pocas personas con muchas boletas; el final de la cadena ------------------
void pocas_personas_y_cadena() {
    Votacion v;
    v.setClaveCodigos("k");
    Votacion::Apertura a = consorcio(true);
    a.habilitados["ELSA22"] = {"Elsa", {{"elsa", "Elsa", Votacion::pesoDe(10)}}};
    a.regla = {{"mayoria", "absoluta"}, {"reservarPocos", true}};
    CHECK(v.abrir(a), "abre");
    CHECK(v.votar("tel-ana", "ANA222", 0).empty() && v.votar("tel-dino", "DINO22", 1).empty() && v.votar("tel-elsa", "ELSA22", 0).empty(),
          "votan tres personas, cinco boletas");
    v.cerrar(2000);
    CHECK(v.estado()["votaron"] == 5 && v.estadoPublico("", "").value("repartoReservado", false),
          "cinco boletas de tres personas: el reparto diría qué votó cada una, no sale");
    // La cadena: dos cerradas. Sin la última, la cadena sigue «intacta», pero no completa.
    v.abrir(consorcio(false));
    v.cerrar(3000);
    const json h = v.historial();
    CHECK(h.size() == 2 && Votacion::cadenaCompleta(h, 2, h[1]["huella"].get<std::string>()), "completa hasta la segunda");
    json corta = h;
    corta.erase(1);
    CHECK(Votacion::cadenaIntacta(corta), "sin la última, las huellas cierran igual");
    CHECK(!Votacion::cadenaCompleta(corta, 2, h[1]["huella"].get<std::string>()), "pero falta la que se anotó afuera");
    CHECK(!Votacion::cadenaCompleta(h, 2, "otra"), "y una última con otra huella tampoco");
}

// --- 13) Nada encima de una formal abierta ------------------------------------------
void nada_encima() {
    Votacion v;
    CHECK(v.abrir(consorcio(false)) && v.formalAbierta(), "una formal abierta");
    v.cerrar(5);
    CHECK(!v.formalAbierta(), "cerrada, ya no");
    v.abrir("¿Café?", kSiNo, Votacion::Modo::Encuesta, false, {}, 0, 9);
    CHECK(!v.formalAbierta(), "una encuesta no cuenta");
}

} // namespace

// --- 11) Quien votó y se fue sigue en la base de esa votación ---------------------
// Si no, su voto cuenta y él no: «Votaron 4 de 3», y un voto en contra que se va da vuelta el resultado.
void voto_y_se_fue() {
    for (const bool pondera : {false, true})
        for (const char* may : {"unanimidad_presentes", "absoluta", "dos_tercios_presentes"}) {
            Votacion v;
            Votacion::Apertura a;
            a.pregunta = "¿Obra?";
            a.opciones = {"A favor", "En contra", "Abstención"};
            a.modo = Votacion::Modo::Formal;
            a.vinculante = true, a.ponderada = pondera, a.secreta = true; // secreta: la urna dice qué se decidió
            for (const char* n : {"ana", "beto", "caro", "dora"}) a.habilitados[std::string(n) + "COD1"] = {n, {{n, n, Votacion::pesoDe(25)}}};
            a.podian = a.presentes = 4;
            a.podianPeso = a.presentesPeso = Votacion::pesoDe(100);
            a.regla = {{"mayoria", may}};
            v.abrir(a);
            const bool unanimidad = std::string(may) == "unanimidad_presentes";
            v.votar("t1", "anaCOD1", 0), v.votar("t2", "betoCOD1", 0), v.votar("t3", "caroCOD1", unanimidad ? 0 : 1), v.votar("t4", "doraCOD1", 1);
            a.habilitados.erase("doraCOD1"); // Dora votó en contra y se fue
            v.actualizarHabilitados(a.habilitados, 4, a.podianPeso, 3, Votacion::pesoDe(75));
            json e = v.estado();
            CHECK(e["presentes"] == 4, "la base sigue contándola");
            v.cerrar(9000);
            e = v.estado();
            CHECK(e["votaron"].get<int>() <= e["presentes"].get<int>(), "nunca votan más que los presentes");
            CHECK(e["decision"]["veredicto"] == "rechazado", "el resultado no se da vuelta");
        }
    // Quien se fue sin votar sí deja de contar; y por poder: las boletas que votó quedan en la base.
    Votacion v;
    Votacion::Apertura a = consorcio(false);
    v.abrir(a);
    v.votar("tel-ana", "ANA222", 0); // Ana vota por ella, Beto y Ceci
    a.habilitados.erase("ANA222");
    a.habilitados.erase("DINO22"); // Dino se va sin votar
    CHECK(v.actualizarHabilitados(a.habilitados, 10, a.podianPeso, 0, 0), "se fueron los dos");
    const json e = v.estado();
    CHECK(e["presentes"] == 3 && e["presentesPeso"].get<double>() == 35.3, "quedan las tres boletas de Ana, con su peso; Dino no");
}

int main() {
    abrir();
    encuesta();
    formal();
    en_vivo();
    una_por_vez();
    historial();
    sobrevive();
    codigos_no_en_claro();
    poderes_y_pesos();
    secreta_de_verdad();
    prueba_del_resultado();
    voto_y_se_fue();
    boleta_por_id();
    pocas_personas_y_cadena();
    nada_encima();
    if (g_fallos == 0) std::printf("test_votacion: OK\n");
    return g_fallos == 0 ? 0 : 1;
}
