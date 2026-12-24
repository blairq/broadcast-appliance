// test_sesion.cpp — la sesión del cuerpo: abrir con quórum, la votación voto por voto, el
// cuarto intermedio y la sesión reservada (nada al aire ni guardado).
#include <QCoreApplication>
#include <QTemporaryDir>

#include <cstdio>

#include "asamblea/Quorum.hpp"
#include "asamblea/Sesion.hpp"

using ba::app::asamblea::Quorum;
using ba::app::asamblea::Sesion;
using json = nlohmann::json;

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                                   \
    do {                                                              \
        if (!(c)) {                                                   \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__);       \
            ++g_fallas;                                               \
        } else {                                                      \
            std::printf("ok: %s\n", m);                               \
        }                                                             \
    } while (0)
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    const std::filesystem::path datos = dir.path().toStdString();
    const json cuerpo = json::array({{{"id", "a"}, {"nombre", "Ana"}, {"banca", "1"}, {"bloque", "X"}},
                                     {{"id", "b"}, {"nombre", "Beto"}, {"banca", "2"}},
                                     {{"id", "c"}, {"nombre", "Caro"}, {"banca", "3"}},
                                     {{"id", "d"}, {"nombre", "Dani"}, {"banca", "4"}},
                                     {{"id", "s"}, {"nombre", "Secretaría"}, {"banca", ""}}});
    std::vector<std::string> conectados;
    bool tapado = false, frenado = false, abierto = false;
    std::string placa, tema;
    std::int64_t deCero = 0;
    std::int64_t reloj = 1700000000000;
    Sesion* s = nullptr;
    Quorum q(datos, [&] { return s != nullptr ? static_cast<int>(s->presentes().size()) : 0; }, [&] { return 4; });
    Sesion::Ganchos g;
    g.integrantes = [&] { return cuerpo; };
    g.conectados = [&] { return conectados; };
    g.quorum = [&] { return q.estado(); };
    g.tapar = [&](bool t, const std::string& texto) { tapado = t; placa = texto; };
    g.reservar = [&](bool r) { frenado = r; };
    g.algoAbierto = [&] { return abierto; };
    g.cargarOficial = [&](const json& r) { return q.cargarOficial(r); };
    g.celulares = [&](const std::string& t) { tema = t; };
    g.deCero = [&](std::int64_t abrio, bool) { deCero = abrio; };
    g.ahora = [&] { return reloj += 1000; };
    Sesion sesion(datos, g);
    s = &sesion;

    CHECK(sesion.bancas() == 4, "la secretaría no tiene banca: no cuenta");
    sesion.presente("a", true);
    sesion.presente("b", true);
    CHECK(!sesion.presente("s", true).empty(), "sin banca no da quórum");
    CHECK(!sesion.abrir().empty() && sesion.situacion() == "sin_abrir", "2 de 4: no abre");
    conectados = {"c", "a"};
    CHECK(sesion.presentes().size() == 3, "la remota suma; nadie cuenta dos veces");
    CHECK(sesion.abrir().empty() && sesion.situacion() == "abierta", "3 de 4: abre");
    CHECK(!sesion.abrir().empty(), "no se abre dos veces");

    CHECK(sesion.votacionAbrir({{"asunto", "Ordenanza 1"}, {"punto", 2}}).empty() && tema == "Ordenanza 1", "la votación, también en los celulares");
    CHECK(!sesion.intermedio(10).empty(), "con una votación abierta no hay cuarto intermedio");
    CHECK(!sesion.votar("d", "afirmativo").empty(), "el ausente no vota");
    sesion.votar("a", "afirmativo");
    sesion.votar("b", "negativo");
    CHECK(!sesion.proclamar().empty() && q.oficiales().empty(), "falta un voto: no se proclama");
    CHECK(sesion.estado()["votacion"]["faltan"] == json::array({"Caro"}), "dice quién falta");
    {
        Sesion otra(datos, g);
        CHECK(otra.estado()["votacion"]["afirmativos"] == 1, "se cayó el programa: los votos siguen");
    }
    sesion.votar("c", "abstencion", "celular");
    CHECK(!sesion.proclamar().empty(), "1 a 1: pide el desempate");
    CHECK(sesion.proclamar("negativo").empty() && q.oficiales()[0]["aprobado"] == false && q.oficiales()[0]["desempate"] == "negativo",
          "desempata la presidencia");
    CHECK(q.oficiales()[0]["nominal"].size() == 4 && q.oficiales()[0]["nominal"][3]["voto"] == "ausente" && q.oficiales()[0]["punto"] == 2,
          "cómo votó cada banca, con los ausentes y su punto");
    CHECK(tema.empty(), "se cierra en los celulares");

    CHECK(sesion.votacionAbrir({{"asunto", "Moción"}, {"metodo", "mano"}}).empty() && tema.empty(), "a mano alzada: sin celulares");
    sesion.contar({{"afirmativos", 2}});
    CHECK(!sesion.proclamar().empty(), "2 votos y 3 presentes: no cierra");
    sesion.contar({{"negativos", 1}});
    CHECK(sesion.proclamar().empty() && q.oficiales()[1]["aprobado"] == true, "cierra: 2 a 1");
    sesion.votacionAbrir({{"asunto", "Otra"}});
    CHECK(!sesion.votacionAnular("").empty() && sesion.votacionAnular("se pidió otra redacción").empty(), "anular pide el motivo");

    CHECK(sesion.intermedio(15).empty() && tapado && placa.find("Volvemos") != std::string::npos, "cuarto intermedio: placa con la hora de vuelta");
    CHECK(sesion.reanudar().empty() && !tapado && !frenado, "vuelve");
    CHECK(!sesion.reservar("").empty(), "reservada: pide el motivo");
    CHECK(sesion.reservar("legajo de personal").empty() && tapado && frenado, "reservada: tapada y sin guardar");
    CHECK(placa.find("legajo") == std::string::npos, "la placa no dice el motivo");
    tapado = frenado = false;
    CHECK(!sesion.vigilar(), "nada abierto: nada que cerrar");
    abierto = true;
    CHECK(sesion.vigilar() && tapado && frenado, "alguien lo destapó: se vuelve a cerrar");
    abierto = false;
    sesion.votacionAbrir({{"asunto", "Sanción"}, {"metodo", "secreta"}});
    CHECK(tema.empty(), "reservada: el tema no va a los celulares");
    sesion.contar({{"afirmativos", 3}});
    CHECK(sesion.proclamar().empty() && q.oficiales().back()["reservada"] == true && q.publicos().size() == 2, "su resultado no se publica");
    CHECK(sesion.reanudar().empty() && !tapado && !frenado, "vuelve a ser pública");

    sesion.presente("b", false);
    CHECK(q.estado()["hay_quorum"] == false && !sesion.votacionAbrir({{"asunto", "Sin quórum"}}).empty(), "sin quórum no se vota");
    CHECK(!sesion.nueva().empty(), "con la sesión abierta no se empieza otra");
    CHECK(sesion.levantar().empty(), "se levanta");
    const std::string acta = sesion.anexoActa();
    for (const char* t : {"Se abre la sesión", "Se retira Beto", "legajo de personal", "Sin quórum", "Se levanta la sesión"})
        CHECK(acta.find(t) != std::string::npos, t);
    CHECK(deCero == 0, "todavía no se borró nada");
    CHECK(sesion.nueva().empty() && sesion.presentes().size() == 2 && sesion.anexoActa().empty(), "otra sesión, de cero (quedan los conectados)");
    CHECK(deCero > 0, "y avisa cuál terminó, para guardar y borrar sus votaciones");

    if (g_fallas == 0) std::printf("test_sesion: todo bien\n");
    return g_fallas == 0 ? 0 : 1;
}
