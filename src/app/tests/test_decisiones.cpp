// test_decisiones.cpp — lo decidido en cada sesión: se publica a pedido, se corrige, se retira,
// y cada expediente sabe en qué segundo del video se trató.
#include <QCoreApplication>
#include <QTemporaryDir>

#include <cstdio>

#include "asamblea/Decisiones.hpp"
#include "persist/ColaEscritura.hpp"

using ba::app::asamblea::Decisiones;
using json = nlohmann::json;

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                             \
    do {                                                        \
        if (!(c)) {                                             \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__); \
            ++g_fallas;                                         \
        } else {                                                \
            std::printf("ok: %s\n", m);                         \
        }                                                       \
    } while (0)
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    const std::filesystem::path datos = dir.path().toStdString();
    const std::int64_t a = 1700000000000, b = 1700600000000;
    const json exp = json::array({{{"numero", "12"}, {"titulo", "Bacheo de la calle Alem"}, {"inicio_ms", a + 600000}},
                                  {{"numero", "13"}, {"titulo", "Antes del vivo"}, {"inicio_ms", a - 1}},
                                  {{"numero", "14"}, {"titulo", "Sin tratar"}, {"inicio_ms", 0}}});
    {
        Decisiones d(datos);
        CHECK(d.paraLaWeb(0)["sesiones"].empty(), "de fábrica no hay nada publicado");
        CHECK(!d.anotarVideo(a, json::object()), "sin vivo no se anota un video");
        CHECK(d.anotarVideo(a, {{"id", "abc"}, {"desde_ms", a}}), "se anota el vivo");
        CHECK(!d.anotarVideo(a, {{"id", "abc"}, {"desde_ms", a + 90000}}), "al reconectar al mismo vivo, el comienzo no cambia");
        const json c = d.conVideo(a, exp);
        CHECK(c[0]["video"]["youtube"] == "abc" && c[0]["video"]["s"] == 595, "el momento del video, cinco segundos antes");
        CHECK(!c[1].contains("video") && !c[2].contains("video"), "lo que no está en el video no lleva enlace");
        CHECK(!c[0].contains("inicio_ms"), "la hora interna no sale");
        d.publicar(a, "2023-11-14", "Sesión 1", c);
        d.publicar(b, "2023-11-21", "Sesión 2", json::array());
        CHECK(d.publicada(a) && d.publicada(b), "las dos publicadas");
        CHECK(d.paraLaWeb(0)["sesiones"][0]["nombre"] == "Sesión 2", "la más nueva primero");
        CHECK(d.paraLaWeb(b)["sesiones"].size() == 1, "la que está abierta no se repite");
        json corregida = c;
        corregida[0]["resultado"] = "Rechazado";
        d.publicar(a, "2023-11-14", "Sesión 1", corregida);
        const json w = d.paraLaWeb(b);
        CHECK(w["sesiones"].size() == 1 && w["sesiones"][0]["expedientes"][0]["resultado"] == "Rechazado", "corregir reemplaza");
        CHECK(!w["sesiones"][0].contains("abrio"), "sale solo lo público");
    }
    ba::persist::cola().vaciar();
    {
        Decisiones d(datos);
        CHECK(d.publicada(a), "queda guardado");
        CHECK(d.retirar(a) && !d.publicada(a) && !d.retirar(a), "se puede retirar");
    }
    ba::persist::cola().vaciar();
    std::printf(g_fallas ? "%d fallas\n" : "todo bien\n", g_fallas);
    return g_fallas ? 1 : 0;
}
