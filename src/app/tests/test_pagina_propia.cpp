// SPDX-License-Identifier: GPL-2.0-or-later
// La página propia de una versión (evento/PaginaPropia.hpp): lo que no sale al público, lo que
// pide la clave, la ficha, y una sola página para todo el evento. Con las reglas de verdad de
// cada versión (versiones/<id>/web/reglas.json).
#include "evento/EventoWeb.hpp"
#include "evento/PaginaPropia.hpp"
#include "persist/ColaEscritura.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using namespace ba::evento;
using nlohmann::json;
namespace fs = std::filesystem;

static int g_fallos = 0;
#define CHECK(c, m)                                             \
    do {                                                        \
        if (!(c)) {                                             \
            std::printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, m); \
            ++g_fallos;                                         \
        }                                                       \
    } while (0)

static bool dice(const json& j, const char* t) { return j.dump().find(t) != std::string::npos; }

int main() {
    const fs::path versiones = BA_VERSIONES;
    const fs::path ev = fs::temp_directory_path() / "ba-test-pagina-propia";
    fs::remove_all(ev);
    fs::create_directories(ev / "Web");

    Evento e;
    e.nombre = "Reunión con Marta";
    e.asamblea = true;
    Bloque b;
    b.id = "b1";
    b.nombre = "Despidos";
    e.bloques.push_back(b);

    ExtrasVivo x;
    x.habla = "Sofía Alumna";
    x.preguntas = json::array({{{"texto", "¿Y mañana?"}, {"nombre", "Tomás Alumno"}, {"estado", "al_aire"}, {"votos", 2}}});
    x.sala = {{"oficio", {{"tipo", "acuerdos"}, {"v", 1}, {"datos", {{"decisiones", json::array({{{"texto", "Cerrar la sucursal"}}})}}}}},
              {"tema", "noche"},
              {"oradores", {{"habla", {{"nombre", "Sofía Alumna"}}}, {"fila", json::array()}}},
              {"asamblea", {{"cuerpo", "Consorcio"}, {"presentes", 1}, {"total", 2},
                            {"integrantes", json::array({{{"nombre", "Juan Vecino"}, {"presente", false}}})},
                            {"recinto", {{"bancas", json::array({{{"nombre", "Juan Vecino"}}})}}}}}};
    const auto estadoDe = [&]() {
        json est = estadoPublico(e, SitioWeb::leer(ev / "Web", e), "en_vivo", 0, 0, 0, 0, x);
        est["documentos"] = json::array({{{"id", "ab"}, {"titulo", "Balance secreto"}}});
        return est;
    };
    // Las reglas de la versión con una portada cualquiera: así vale también para una que todavía
    // no tiene su página.
    const auto usar = [&](const char* id) {
        const fs::path dir = ev / "propia" / id;
        fs::create_directories(dir);
        fs::copy_file(versiones / id / "web/reglas.json", dir / "reglas.json", fs::copy_options::overwrite_existing);
        std::ofstream(dir / "portada.html") << "x";
        setCarpetaPropia(dir);
        CHECK(hayPaginaPropia(), id);
        std::string error;
        const json r = reglasPropias(&error);
        CHECK(error.empty(), "reglas.json se lee");
        return recortar(estadoDe(), r);
    };

    // 1. Sin página propia todo sigue como estaba.
    setCarpetaPropia({});
    CHECK(!hayPaginaPropia() && estadoDe()["pagina"] == "seccion-b1.html", "sin página propia, la de la sección");
    CHECK(recortar(estadoDe(), reglasPropias()).reservado.empty(), "y nada reservado");
    CHECK(!ocultaEnLaPagina("preguntas.*.nombre"), "y nada escondido");

    // 2. La clase: ni quién habla ni quién preguntó; la pregunta sí.
    {
        const Recorte r = usar("maestros");
        CHECK(!dice(r.publico, "Alumn") && !dice(r.reservado, "Alumn"), "ningún nombre de alumno, ni con la clave");
        const auto llega = [&](const char* t) { return dice(r.publico, t) || dice(r.reservado, t); };
        CHECK(llega("¿Y mañana?") && llega("Balance secreto"), "la pregunta y los documentos, sí");
        CHECK(r.publico["pagina"] == "portada.html" && r.publico["barra"] == false, "una sola página, sin la franja");
        CHECK(r.publico["tema"] == "noche", "el tema del oficio");
        CHECK(ocultaEnLaPagina("preguntas.*.nombre") && !ocultaEnLaPagina("preguntas"), "y la imagen tampoco nombra a quien preguntó");
        std::ofstream(carpetaPropia() / "reglas.json") << "{roto";
        CHECK(ocultaEnLaPagina("preguntas"), "con las reglas rotas, nada a la vista");
    }
    CHECK(usar("deportes").reservado.empty() && !reservaConClave(), "el enlace del torneo va sin clave");
    // 3. La reunión: sin la clave no se sabe de qué se trata.
    {
        const Recorte r = usar("reuniones");
        for (const char* t : {"Cerrar la sucursal", "Balance secreto", "Despidos", "Marta", "Sofía", "Tomás"})
            CHECK(!dice(r.publico, t), t);
        CHECK(dice(r.reservado, "Cerrar la sucursal") && dice(r.reservado, "Balance secreto") && dice(r.reservado, "Marta"),
              "con la clave, todo");
        CHECK(r.publico["estado"] == "en_vivo", "el estado se ve");
        CHECK(reservaConClave(), "su enlace va con la clave");
    }
    // 4. La asamblea: el quórum con la clave, los nombres de los consorcistas nunca.
    {
        const Recorte r = usar("asambleas");
        CHECK(!dice(r.publico, "Vecino") && !dice(r.reservado, "Vecino"), "sin nombres de consorcistas");
        CHECK(r.publico["asamblea"].is_null() && r.reservado["asamblea"]["total"] == 2, "los totales, con la clave");
        CHECK(!dice(r.publico, "Balance secreto") && dice(r.reservado, "Balance secreto"), "los documentos, con la clave");
    }
    // 5. El acto: los nombres de los egresados, solo para las familias (el enlace con la clave).
    {
        const Recorte r = usar("actos");
        CHECK(r.publico["oficio"].is_null() && r.reservado["oficio"].is_object(), "los nombres, con la clave");
    }
    // 6. El concejo: es público de verdad.
    CHECK(dice(usar("gobierno").publico, "Juan Vecino") && usar("gobierno").reservado.empty(), "las bancas se ven");

    // 6b. Una parte del oficio con la clave: la página sigue siendo de todos y la clave la completa.
    {
        const json r1 = {{"ocultar", {"oficio.datos.notas"}}, {"con_clave", {"oficio.datos.items.*.proximo"}}};
        const json est = {{"nombre", "Carta"}, {"estado", "en_vivo"},
                          {"oficio", {{"tipo", "cartelera"}, {"datos", {{"notas", "interna"},
                              {"items", json::array({{{"nombre", "Café"}, {"proximo", {{"precio", "$ 9"}}}}, {{"nombre", "Té"}, {"proximo", nullptr}}})}}}}}};
        const Recorte r = recortar(est, r1);
        CHECK(r.parte && dice(r.publico, "Café") && dice(r.publico, "Té") && !dice(r.publico, "$ 9"), "lo demás del oficio se ve, la parte no");
        CHECK(r.reservado.size() == 1 && r.reservado["oficio"]["datos"]["items"][0]["proximo"]["precio"] == "$ 9" && dice(r.reservado, "Té"),
              "con la clave, el oficio entero");
        CHECK(!dice(r.publico, "interna") && !dice(r.reservado, "interna"), "lo oculto, ni con la clave");
        json sinNada = est;
        sinNada["oficio"]["datos"]["items"][0]["proximo"] = nullptr;
        CHECK(recortar(sinNada, r1).reservado.empty(), "si no hay nada en esa parte, no se dice que lo hay");
        const Recorte p = recortar(est, r1, true);
        CHECK(!p.parte && p.publico["oficio"].is_null() && !dice(p.publico, "Café") && dice(p.reservado, "$ 9"), "en un evento privado, todo con la clave");
        const Recorte d = recortar({{"documentos", json::array({{{"titulo", "Balance"}}})}}, {{"con_clave", {"documentos.*.titulo"}}});
        CHECK(!d.parte && d.publico["documentos"].empty() && dice(d.reservado, "Balance"), "fuera del oficio va la clave entera");
        const fs::path dir = ev / "propia" / "parte";
        fs::create_directories(dir);
        std::ofstream(dir / "portada.html") << "x";
        std::ofstream(dir / "reglas.json") << r1.dump();
        setCarpetaPropia(dir);
        CHECK(!reservaConClave() && sumaConClave(), "su enlace va pelado y el de la clave aparte");
    }

    // 7. Unas reglas rotas se dicen (y quien publica no publica).
    {
        const fs::path rota = ev / "rota";
        fs::create_directories(rota);
        std::ofstream(rota / "portada.html") << "x";
        std::ofstream(rota / "reglas.json") << "{\"ocultar\": [";
        setCarpetaPropia(rota);
        std::string error;
        reglasPropias(&error);
        CHECK(!error.empty(), "reglas.json roto: error");
    }

    // 8. Generar: una sola página; las del sitio general que nadie tocó se van, las editadas quedan.
    {
        setCarpetaPropia({});
        setCarpetaPlantillas(BA_PLANTILLAS_EVENTO);
        CHECK(generar(e, ev / "Web", false).error.empty() && fs::exists(ev / "Web/seccion-b1.html"), "el sitio general");
        std::ofstream(ev / "Web/cierre.html", std::ios::app) << "<!-- mío -->";
        setCarpetaPropia(versiones / "deportes" / "web");
        CHECK(generar(e, ev / "Web", false).error.empty(), "generar la propia");
        std::ifstream f(ev / "Web/portada.html");
        const std::string html((std::istreambuf_iterator<char>(f)), {});
        CHECK(html.find("/evento/_/propio/pagina.js") != std::string::npos, "la portada es la propia");
        CHECK(!fs::exists(ev / "Web/seccion-b1.html"), "la sección que nadie tocó se sacó");
        CHECK(fs::exists(ev / "Web/cierre.html"), "la que se editó queda");
        const SitioWeb s = SitioWeb::leer(ev / "Web", e);
        CHECK(s.color.empty() && s.fondo.empty(), "los colores de fábrica del sitio general no pisan los del oficio");
    }

    // 9. La ficha: lo conocido entra, lo demás no; vive afuera de Web/.
    {
        CHECK(cambiarFicha(ev, {{"lugar", "Club Unión"}, {"enlaces", json::array({{{"titulo", "Mapa"}, {"enlace", "https://x.org"}}})}}).empty(), "guardar");
        ba::persist::cola().vaciar();
        CHECK(fs::exists(ev / "pagina.json") && !fs::exists(ev / "Web/pagina.json"), "afuera de Web/");
        CHECK(!cambiarFicha(ev, {{"telefonoDeJuan", "1"}}).empty(), "un campo desconocido: error");
        CHECK(!cambiarFicha(ev, {{"mapa", "javascript:alert(1)"}}).empty(), "un enlace que no es http: error");
        CHECK(!cambiarFicha(ev, {{"personas", json::array({{{"nombre", "Ana"}}, {{"cargo", "sin nombre"}}})}}).empty(), "una persona sin nombre: error");
        CHECK(cambiarFicha(ev, {{"lugar", ""}}).empty() && !leerFicha(ev).contains("lugar") && leerFicha(ev).contains("enlaces"), "vacío lo saca, lo demás queda");
        const json l = limpiarFicha({{"fotos", json::array({{{"foto", "../../clave.png"}}, {{"foto", "acto.jpg"}}})}, {"dni", "1"}});
        CHECK(l["fotos"].size() == 1 && !l.contains("dni"), "un archivo de otra carpeta no entra");
    }

    // 10. Las láminas sin permiso del orador no salen, ni en la lista ni como archivo.
    {
        json est = {{"documentos", json::array({{{"id", "a1"}}, {{"id", "b2"}}})},
                    {"oficio", {{"tipo", "agenda"}, {"datos", {{"charlas", json::array()}, {"sinPublicar", {"b2"}}}}}}};
        json arch = {{"a1", "uno.pdf"}, {"b2", "dos.pdf"}};
        sacarSinPermiso(est, arch);
        CHECK(est["documentos"].size() == 1 && est["documentos"][0]["id"] == "a1", "afuera de la lista");
        CHECK(!arch.contains("b2") && arch.contains("a1"), "y del disco");
        CHECK(!est["oficio"]["datos"].contains("sinPublicar"), "ni se cuenta cuál es");
        json sin = {{"oficio", nullptr}, {"documentos", json::array({{{"id", "a1"}}})}};
        sacarSinPermiso(sin, arch);
        CHECK(sin["documentos"].size() == 1, "sin oficio, igual");
    }
    // 12. Un evento privado: sin la clave no se sabe de quién es, y el archivo tampoco lo dice.
    {
        const fs::path dir = ev / "propia/iglesias", web = ev / "Priv/Web";
        usar("iglesias");
        std::ofstream(dir / "portada.html") << "<title>{{titulo}}</title><h1>{{titulo}}</h1><p>{{descripcion}}</p>";
        json est = estadoDe();
        est["info"] = {{"lugar", "Quinta de los Vecino"}};
        est["dato_nuevo"] = "Marta";
        const Recorte r = recortar(est, reglasPropias(), true);
        for (const char* t : {"Marta", "Vecino", "Despidos", "Balance secreto", "Cerrar", "Y mañana"}) CHECK(!dice(r.publico, t), t);
        CHECK(dice(r.reservado, "Marta") && dice(r.reservado, "Quinta") && !dice(r.reservado, "Tomás"), "con la clave, todo menos lo oculto");
        CHECK(r.publico["privada"] == true && r.publico["estado"] == "en_vivo", "y se sabe que es privada");
        CHECK(!recortar(est, reglasPropias()).publico.contains("privada"), "sin elegirlo, como siempre");
        const auto portada = [&]() { std::ifstream f(web / "portada.html"); return std::string(std::istreambuf_iterator<char>(f), {}); };
        generar(e, web, false);
        CHECK(portada().find("Marta") != std::string::npos, "la pública lleva el nombre");
        SitioWeb s = SitioWeb::leer(web, e);
        s.privada = true;
        s.guardar(web);
        const ResultadoWeb g = generar(e, web, false);
        CHECK(g.salteadas.empty() && portada().find("Marta") == std::string::npos, "la privada, no");
        CHECK(SitioWeb::leer(web, e).privada, "y queda guardado");
    }
    // 11. La inscripción: abierta o completa, cuánto queda, y nada si no se prendió o ya terminó.
    {
        SitioWeb s;
        ExtrasVivo y;
        y.publico = 8;
        const auto ins = [&](const char* est) { return estadoPublico(e, s, est, 0, 0, 0, 0, y)["inscripcion"]; };
        CHECK(ins("proximo").is_null(), "de fábrica, no");
        s.inscripcion = true;
        CHECK(ins("proximo")["abierta"] == true && ins("proximo")["quedan"].is_null(), "sin cupo");
        s.cupo = 10;
        CHECK(ins("proximo")["quedan"] == 2, "quedan dos");
        y.publico = 12;
        CHECK(ins("proximo")["abierta"] == false && ins("proximo")["quedan"] == 0, "completa");
        CHECK(ins("terminado").is_null(), "terminado, no");
    }

    ba::persist::cola().vaciar(); // en Windows no se borra lo que la cola todavía está escribiendo
    fs::remove_all(ev);
    std::printf(g_fallos ? "test_pagina_propia: %d fallos\n" : "test_pagina_propia: OK\n", g_fallos);
    return g_fallos ? 1 : 0;
}
