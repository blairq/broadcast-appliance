// SPDX-License-Identifier: GPL-2.0-or-later
// La página guardada en una carpeta (evento/ExportarWeb.hpp): sale lo público y nada más, las
// direcciones quedan relativas, y no se pisa una carpeta ajena.
#include "evento/EventoWeb.hpp"
#include "evento/ExportarWeb.hpp"
#include "evento/PaginaPropia.hpp"

#include <algorithm>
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

static std::string leer(const fs::path& a) {
    std::ifstream f(a, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static void poner(const fs::path& a, const std::string& t) {
    fs::create_directories(a.parent_path());
    std::ofstream(a, std::ios::binary) << t;
}
/// ¿Algún archivo de la carpeta dice `t`, en el nombre o adentro?
static bool dice(const fs::path& c, const std::string& t) {
    for (const auto& x : fs::recursive_directory_iterator(c))
        if (x.path().filename().string().find(t) != std::string::npos || (x.is_regular_file() && leer(x.path()).find(t) != std::string::npos)) return true;
    return false;
}

int main(int argc, char** argv) {
    const fs::path base = fs::temp_directory_path() / "ba-test-exportar-web";
    fs::remove_all(base);
    const fs::path ev = base / "evento", docs = base / "docs", salida = argc > 1 ? fs::path(argv[1]) : base / "salida";
    fs::create_directories(salida);
    setCarpetaPlantillas(fs::path(BA_WEB) / "evento" / "plantilla");

    Evento e;
    e.nombre = "Copa de Prueba";
    e.idioma = "es";
    Bloque b;
    b.id = "b1";
    b.nombre = "La final";
    e.bloques.push_back(b);

    poner(docs / "archivos/reglamento.pdf", "PDF-PUBLICO");
    poner(docs / "archivos/sueldos.pdf", "PDF-INTERNO");
    poner(docs / "miniaturas/a1.jpg", "TAPA");
    poner(ev / "Tema/logo-1.png", "LOGO");
    poner(ev / "Tema/otro.png", "NO-USADO");

    PedidoExportar p;
    p.web = BA_WEB;
    p.destino = salida;
    p.nombre = "copa";
    p.carpetaTema = ev / "Tema";
    p.tema = {{"marca", {{"nombre", "Copa"}, {"logo", "logo-1.png"}}}, {"alcance", {{"publico", "todo"}}}};
    ExtrasVivo x;
    x.vivos = json::array({{{"plataforma", "youtube"}, {"nombre", "YouTube"}, {"enVivo", true}, {"url", "https://www.youtube.com/watch?v=aaaaaaaaaaa"},
                            {"embed", "https://www.youtube.com/embed/aaaaaaaaaaa?autoplay=1&mute=1&playsinline=1"}},
                           {{"plataforma", "twitch"}, {"url", "https://www.twitch.tv/canal"}, {"embed", "https://player.twitch.tv/?channel=canal"}}});
    x.habla = "Nombre Al Micrófono";
    x.sala = {{"oficio", {{"tipo", "torneo"}, {"datos", {{"nombre", "Copa"}}}}}, {"oradores", json::array({{{"nombre", "Orador Interno"}}})}};

    // Como lo arma WebEventoViewModel: el estado ya recortado y lo reservado aparte.
    const auto armar = [&](const char* version, bool privada) {
        fs::remove_all(ev / "Web");
        setCarpetaPropia(*version ? fs::path(BA_VERSIONES) / version / "web" : fs::path());
        CHECK(generar(e, ev / "Web", true).error.empty(), "generar");
        poner(ev / "Web/cancha.jpg", "FOTO-USADA");
        poner(ev / "Web/sacada.jpg", "FOTO-VIEJA");
        json est = estadoPublico(e, SitioWeb::leer(ev / "Web", e), "en_vivo", 0, 1000, 2000, 0, x);
        est["documentos"] = json::array({{{"id", "a1"}, {"titulo", "Reglamento"}, {"pdf", "/evento/docs/a1.pdf"}, {"miniatura", "/evento/docs/a1.jpg?v=1"}}});
        est["info"] = {{"fotos", json::array({{{"foto", "cancha.jpg"}}})}, {"lugar", "Club de Prueba"}};
        const Recorte r = recortar(est, reglasPropias(), privada);
        p.cuerpo = {{"activo", true}, {"estado", r.publico}, {"reservado", r.reservado}, {"dir", (ev / "Web").string()},
                    {"docs_dir", docs.string()}, {"docs_archivos", {{"a1", "reglamento.pdf"}, {"ff", "sueldos.pdf"}}}};
    };

    // 1. La página propia, con todo público.
    armar("deportes", false);
    WebExportada r = exportarWeb(p);
    CHECK(r.error.empty() && r.carpeta == salida / "copa" && r.bytes > 0, "exportar");
    CHECK(!r.reservado && !r.sinVideo, "sin avisos");
    const fs::path c = r.carpeta;
    CHECK(leer(c / "evento/docs/a1.pdf") == "PDF-PUBLICO" && leer(c / "evento/docs/a1.jpg") == "TAPA", "el documento y su tapa");
    CHECK(leer(c / "evento/cancha.jpg") == "FOTO-USADA" && leer(c / "comun/tema/logo-1.png") == "LOGO", "la foto y el logo");
    for (const char* t : {"PDF-INTERNO", "sueldos", "FOTO-VIEJA", "NO-USADO", "Micrófono", "Orador Interno", "twitch.tv/canal"})
        CHECK(!dice(c, t), t);
    CHECK(!fs::exists(c / "evento/sitio.json") && !fs::exists(c / "evento/_/propio/reglas.json"), "ni la configuración");
    const std::string html = leer(c / "index.html"), datos = leer(c / "datos.js"), pagina = leer(c / "evento/_/propio/pagina.js");
    CHECK(html.find("\"/") == std::string::npos && html.find("evento/_/propio/pagina.js") != std::string::npos, "direcciones relativas");
    CHECK(html.find("datos.js") < html.find("evento/_/vivo.js"), "los datos, antes que la página");
    CHECK(leer(c / "evento/_/oficio.js").find("\"/evento/") == std::string::npos && !pagina.empty(), "también en el código");
    CHECK(datos.find("\"evento/docs/a1.jpg\"") != std::string::npos && datos.find("\"terminado\"") != std::string::npos, "el estado, quieto");
    CHECK(datos.find("autoplay=1") == std::string::npos && datos.find("\"delVivo\":true") != std::string::npos, "el video no arranca solo");

    // 2. De nuevo: reemplaza la suya; una carpeta ajena con ese nombre no se toca.
    poner(c / "viejo.txt", "x");
    CHECK(exportarWeb(p).carpeta == c && !fs::exists(c / "viejo.txt"), "reemplaza la anterior");
    poner(salida / "mia/tesis.doc", "MI TESIS");
    p.nombre = "mia";
    CHECK(exportarWeb(p).carpeta == salida / "mia-2" && leer(salida / "mia/tesis.doc") == "MI TESIS", "la carpeta ajena queda");

    // 3. Lo que pide la clave no sale, y se avisa.
    armar("deportes", false);
    p.cuerpo["reservado"]["documentos"] = json::array(); // aunque el estado público los nombrara por error
    p.nombre = "conclave";
    r = exportarWeb(p);
    CHECK(r.error.empty() && r.reservado && !dice(r.carpeta, "PDF-PUBLICO") && !dice(r.carpeta, "Reglamento"), "documentos reservados");

    // 4. Un evento privado no se exporta, y no queda nada a medio hacer.
    armar("iglesias", true);
    p.nombre = "boda";
    r = exportarWeb(p);
    CHECK(!r.error.empty() && r.carpeta.empty() && !fs::exists(salida / "boda") && !fs::exists(salida / "boda.armando"), "privada: no");

    armar("reuniones", false);
    CHECK(!exportarWeb(p).error.empty(), "la que hasta el nombre lo pide con clave, tampoco");
    armar("actos", false);
    CHECK(!exportarWeb(p).error.empty(), "ni la que pide con clave el oficio entero: quedaría vacía");

    // 5. El sitio general (la versión completa): el cierre es la primera, y están las demás.
    armar("", false);
    p.nombre = "general";
    r = exportarWeb(p);
    CHECK(r.error.empty() && leer(r.carpeta / "index.html") == leer(r.carpeta / "cierre.html"), "termina en el cierre");
    CHECK(fs::exists(r.carpeta / "portada.html") && fs::exists(r.carpeta / "evento/_/sitio.css"), "y tiene portada y estilo");
    CHECK(leer(r.carpeta / "cierre.html").find("\"/evento") == std::string::npos, "relativo");

    // Los datos que la página pide de Web/ van; otro .json que haya quedado ahí, no.
    armar("deportes", false);
    const fs::path otra = base / "propia";
    fs::create_directories(otra);
    fs::copy(fs::path(BA_VERSIONES) / "deportes" / "web", otra, fs::copy_options::recursive);
    std::ofstream(otra / "pagina.js", std::ios::app) << "\nfetch(\"decisiones.json\");\n";
    setCarpetaPropia(otra);
    poner(ev / "Web/decisiones.json", R"({"sesiones":["ANTERIOR"]})");
    poner(ev / "Web/apuntes.json", R"({"x":"NO-VA"})");
    p.nombre = "concejo";
    r = exportarWeb(p);
    CHECK(r.error.empty() && leer(r.carpeta / "datos.js").find("ANTERIOR") != std::string::npos && !dice(r.carpeta, "NO-VA"), "los datos que pide");

    // 6. Sin página, sin carpeta: se dice.
    p.cuerpo = json::object();
    CHECK(!exportarWeb(p).error.empty(), "sin página");
    armar("deportes", false);
    p.destino = base / "no-existe";
    CHECK(!exportarWeb(p).error.empty(), "sin carpeta");

    setCarpetaPropia({});
    if (g_fallos == 0) std::printf("test_exportar_web OK\n");
    return g_fallos == 0 ? 0 : 1;
}
