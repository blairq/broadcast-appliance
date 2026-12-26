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
    bool tapado = false, frenado = false, pausado = false, abierto = false;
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
    g.pausar = [&](bool p) { pausado = p; };
    g.algoAbierto = [&](bool) { return abierto; };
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
    CHECK(sesion.estado()["votacion"]["mayoria"] == "simple" && sesion.estado()["votacion"]["necesarios"] == 2, "la mayoría y cuántos hacen falta");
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
    CHECK(pausado && !frenado, "el cuarto intermedio pausa la transcripción; la grabación sigue, con la placa");
    tapado = false;
    abierto = true;
    CHECK(sesion.vigilar() && tapado && sesion.estado()["destapada"] == false, "destapada desde otro lado: se vuelve a tapar");
    CHECK(sesion.vigilar() && sesion.estado()["destapada"] == true, "si no se pudo, la mesa lo sabe");
    abierto = false;
    CHECK(!sesion.vigilar() && sesion.estado()["destapada"] == false, "y cuando se tapa, también");
    CHECK(sesion.intermedio(40).empty() && sesion.situacion() == "intermedio", "se alarga: otra hora de vuelta");
    CHECK(sesion.reanudar().empty() && !tapado && !frenado && !pausado, "vuelve");
    CHECK(sesion.reservar().empty() && tapado && frenado && sesion.estado()["falta_motivo"] == true, "reservada: primero se cierra, sin esperar el motivo");
    CHECK(!sesion.motivoReserva("").empty() && sesion.motivoReserva("legajo de personal").empty() && sesion.estado()["falta_motivo"] == false,
          "y el motivo después");
    CHECK(placa.find("legajo") == std::string::npos, "la placa no dice el motivo");
    tapado = frenado = false;
    CHECK(!sesion.vigilar(), "nada abierto: nada que cerrar");
    abierto = true;
    CHECK(sesion.vigilar() && tapado && frenado, "alguien lo destapó: se vuelve a cerrar");
    abierto = false;
    sesion.votacionAbrir({{"asunto", "Sanción"}, {"metodo", "secreta"}});
    CHECK(tema.empty(), "reservada: el tema no va a los celulares");
    sesion.contar({{"afirmativos", 3}});
    CHECK(sesion.estadoSinReservados().dump().find("Sanción") == std::string::npos, "el asistente no lee lo que se vota en reserva");
    CHECK(sesion.proclamar().empty() && q.oficiales().back()["reservada"] == true && q.publicos().size() == 2, "su resultado no se publica");
    CHECK(sesion.nota({{"texto", "Dijo algo de Sanción"}}).empty(), "una nota en reserva");
    CHECK(sesion.reanudar().empty() && !tapado && !frenado, "vuelve a ser pública");
    CHECK(sesion.anexoActa().find("Sanción") == std::string::npos && q.anexoActa().find("Sanción") == std::string::npos &&
              sesion.anexoActa().find("Votación en sesión reservada") != std::string::npos,
          "el acta: que se votó en reserva, y nada más");
    CHECK(sesion.estadoSinReservados().dump().find("Sanción") == std::string::npos && q.sinReservados().dump().find("Sanción") == std::string::npos &&
              q.sinReservados().size() == q.oficiales().size(),
          "ni al asistente, después");

    // Votar de nuevo con lo cargado: se corrige una banca.
    const int cual = static_cast<int>(q.oficiales().size()) + 1;
    sesion.votacionAbrir({{"asunto", "Con un error"}});
    for (const char* i : {"a", "b", "c"}) sesion.votar(i, "afirmativo");
    CHECK(sesion.proclamar().empty() && q.ultimaPublica()["asunto"] == "Con un error", "proclamada con un voto mal cargado");
    CHECK(q.anular(cual, "error de carga").empty() && q.ultimaPublica().empty(), "anulada: no queda la de antes como si fuera la de ahora");
    sesion.votacionAbrir({{"asunto", "Con un error"}, {"votos", {{"a", "afirmativo"}, {"b", "afirmativo"}, {"c", "afirmativo"}, {"d", "ausente"}}}});
    sesion.votar("b", "negativo");
    CHECK(sesion.estado()["votacion"]["listo"] == true && sesion.estado()["votacion"]["negativos"] == 1, "votar de nuevo: solo se toca el que estaba mal");
    // Se levantan para dejar sin número: no se proclama sin el motivo.
    conectados = {};
    CHECK(sesion.estado()["votacion"]["desconectados"].size() == 1 && sesion.proclamar("negativo", "x").find("Caro") != std::string::npos,
          "Caro votó y se desconectó: hasta que la mesa decida, no se proclama");
    CHECK(sesion.votoDesconectado("c", false).empty() && sesion.estado()["votacion"]["desconectados"].empty(), "se fue: queda ausente");
    CHECK(sesion.presentes().size() == 2 && !sesion.proclamar().empty(), "sin quórum no se proclama");
    CHECK(sesion.proclamar("negativo").size() > 0 && sesion.proclamar("negativo", "se retiró un bloque").empty(), "con el motivo sí, y va al acta");
    CHECK(sesion.anexoActa().find("se retiró un bloque") != std::string::npos, "el motivo, en el acta");
    conectados = {"c", "a"};
    sesion.refrescar();
    sesion.votacionAbrir({{"asunto", "Todos se abstienen"}});
    for (const char* i : {"a", "b", "c"}) sesion.votar(i, "abstencion");
    CHECK(sesion.estado()["votacion"]["empate"] == false && sesion.proclamar().empty() && q.oficiales().back()["aprobado"] == false,
          "todos se abstienen: no hay nada que desempatar, no se aprueba");
    CHECK(sesion.nota({{"texto", "Pide que conste"}, {"punto", 2}, {"orador", "Ana"}}).empty(), "una nota");

    sesion.presente("b", false);
    CHECK(q.estado()["hay_quorum"] == false && !sesion.votacionAbrir({{"asunto", "Sin quórum"}}).empty(), "sin quórum no se vota");
    CHECK(!sesion.nueva().empty(), "con la sesión abierta no se empieza otra");
    CHECK(sesion.levantar().empty(), "se levanta");
    CHECK(sesion.reabrir().empty() && sesion.situacion() == "abierta" && sesion.estado()["levanto_ms"] == 0, "se levantó por error: sigue");
    sesion.intermedio(0);
    CHECK(sesion.levantar().empty() && tapado && placa.find("terminó") != std::string::npos && sesion.estado()["tapada"] == "intermedio",
          "se levanta desde el cuarto intermedio, con la placa de cierre");
    CHECK(sesion.reabrir().empty() && sesion.situacion() == "intermedio" && tapado && sesion.levantar().empty(), "al reabrir vuelve tapada, como estaba");
    CHECK(sesion.destapar().empty() && !tapado && !pausado && !sesion.destapar().empty(), "la placa se saca cuando se quiere");
    const std::string acta = sesion.anexoActa();
    for (const char* t : {"**Presentes:** Ana (X), Beto, Caro.", "**Ausentes:** Dani.", "Nota (punto 2, Ana): Pide que conste", "Se abre la sesión", "Se retira Beto", "legajo de personal", "Sin quórum", "Se levanta la sesión"})
        CHECK(acta.find(t) != std::string::npos, t);
    {
        std::size_t k = 0;
        int seguidas = 0;
        for (std::size_t p = 0; (p = acta.find("| Hay quórum |", p)) != std::string::npos; ++p) ++k;
        for (std::size_t p = 0; (p = acta.find("| Sin quórum |", p)) != std::string::npos; ++p) ++seguidas;
        CHECK(k <= static_cast<std::size_t>(seguidas), "«Hay quórum» solo cuando vuelve a haber");
    }
    CHECK(deCero == 0, "todavía no se borró nada");
    CHECK(sesion.nueva().empty() && sesion.presentes().size() == 2 && sesion.anexoActa().empty(), "otra sesión, de cero (quedan los conectados)");
    CHECK(deCero > 0, "y avisa cuál terminó, para guardar y borrar sus votaciones");

    // Un ensayo no se archiva.
    deCero = -1;
    CHECK(sesion.ponerEnsayo(true).empty() && sesion.abrir("prueba").empty() && !sesion.ponerEnsayo(false).empty(), "el ensayo se elige antes de abrir");
    sesion.levantar();
    CHECK(sesion.nueva().empty() && deCero == 0 && !sesion.ensayo(), "termina y no deja nada");

    // --- Lo que encontró el análisis adversarial ---------------------------------------------------
    {
        // Nueve bancas: ocho en la sala y una a distancia. 5 a 4 y se le corta internet al remoto.
        QTemporaryDir d2;
        json nueve = json::array();
        for (int i = 1; i <= 9; ++i) nueve.push_back({{"id", "c" + std::to_string(i)}, {"nombre", "Concejal " + std::to_string(i)}, {"banca", std::to_string(i)}});
        std::vector<std::string> remotos{"c9"};
        Sesion* t = nullptr;
        Quorum q2(d2.path().toStdString(), [&] { return t ? static_cast<int>(t->presentes().size()) : 0; }, [] { return 9; });
        Sesion::Ganchos h;
        std::int64_t archivo = 0;
        std::string registroArchivado;
        h.integrantes = [&] { return nueve; };
        h.conectados = [&] { return remotos; };
        h.quorum = [&] { return q2.estado(); };
        h.cargarOficial = [&](const json& r) { return q2.cargarOficial(r); };
        h.ahora = [&] { return reloj += 1000; };
        std::string temaCel = "-";
        h.celulares = [&](const std::string& t) { temaCel = t; };
        h.archivar = [&](std::int64_t abrio) { archivo = abrio, registroArchivado = t->estado()["registro"].dump(); };
        Sesion s2(d2.path().toStdString(), h);
        t = &s2;
        q2.setPresentesAlLevantar([&] { return s2.presentesAlLevantar(); });
        for (int i = 1; i <= 8; ++i) s2.presente("c" + std::to_string(i), true);
        s2.abrir();
        s2.votacionAbrir({{"asunto", "Ordenanza"}});
        for (int i = 1; i <= 4; ++i) s2.votar("c" + std::to_string(i), "afirmativo");
        for (int i = 5; i <= 8; ++i) s2.votar("c" + std::to_string(i), "negativo");
        s2.votar("c9", "afirmativo", "celular");
        remotos.clear();
        s2.refrescar();
        CHECK(!s2.estado()["votacion"]["listo"].get<bool>() && s2.estado()["votacion"]["desconectados"][0]["nombre"] == "Concejal 9" &&
                  !s2.proclamar("negativo").empty(),
              "votó y se desconectó: la mesa lo ve y no se proclama hasta decidir");
        CHECK(s2.votoDesconectado("c9", true).empty() && s2.estado()["votacion"]["afirmativos"] == 5 && s2.estado()["votacion"]["alcanza"] == true,
              "la presidencia cuenta su voto: 5 a 4");
        CHECK(s2.proclamar().empty() && q2.oficiales()[0]["aprobado"] == true && q2.oficiales()[0]["nominal"][8]["voto"] == "afirmativo",
              "se proclama aprobado y su voto figura");
        CHECK(s2.anexoActa().find("Concejal 9 votó y se desconectó: la presidencia cuenta su voto") != std::string::npos, "la elección va al acta");
        // Se cae la central con todos presentes por conexión.
        remotos = {"c9"};
        for (int i = 1; i <= 8; ++i) s2.presente("c" + std::to_string(i), false);
        for (int i = 1; i <= 8; ++i) remotos.push_back("c" + std::to_string(i));
        s2.votacionAbrir({{"asunto", "Otra"}});
        for (int i = 1; i <= 9; ++i) s2.votar("c" + std::to_string(i), "afirmativo");
        remotos.clear();
        s2.refrescar();
        CHECK(s2.estado()["votacion"]["desconectados"].size() == 9, "cae la central: los nueve votos están, esperando a la mesa");
        CHECK(s2.votoDesconectado("", true).empty() && s2.estado()["votacion"]["afirmativos"] == 9 && s2.estado()["votacion"]["hay_quorum"] == true,
              "se cuentan todos: hay quórum para esta votación");
        CHECK(s2.proclamar().empty(), "y se proclama");
        // Retirar a alguien a mano sigue sacando su voto.
        for (int i = 1; i <= 6; ++i) s2.presente("c" + std::to_string(i), true);
        s2.votacionAbrir({{"asunto", "Tercera"}});
        for (int i = 1; i <= 6; ++i) s2.votar("c" + std::to_string(i), "afirmativo");
        s2.presente("c6", false);
        CHECK(s2.estado()["votacion"]["afirmativos"] == 5 && s2.estado()["votacion"]["desconectados"].empty(), "el que se retira a mano no vota");
        s2.votacionAnular("prueba");

        // Reservada, levantada, sin la placa y reabierta: lo público que sigue va al acta.
        s2.reservar("personal");
        s2.levantar();
        s2.destapar();
        s2.reabrir();
        s2.votacionAbrir({{"asunto", "Tarifa"}, {"metodo", "mano"}});
        s2.contar({{"afirmativos", 5}});
        s2.proclamar();
        s2.nota({{"texto", "NOTA PUBLICA"}});
        const std::string acta = s2.anexoActa();
        CHECK(acta.find("NOTA PUBLICA") != std::string::npos && acta.find("Aprobado: Tarifa") != std::string::npos && acta.find("Vuelve a ser pública") != std::string::npos,
              "sacada la placa, la vuelta a pública queda anotada y lo que sigue está en el acta");

        // El quórum del acta es el de cuando se levantó.
        remotos = {"c7", "c8", "c9"};
        s2.refrescar();
        s2.levantar();
        remotos.clear();
        s2.refrescar();
        CHECK(q2.anexoActa().find("Presentes al levantar la sesión: 8 (hay quórum)") != std::string::npos, "los remotos que cierran después no cambian el acta");

        // Los menores: reservar con una votación en curso tapa igual; el «|» no rompe la tabla; la medianoche lleva fecha.
        s2.reabrir();
        // Nominal abierta, en público, y se pasa a reservada: se tapa, sale de los celulares y el resultado no se publica.
        const std::size_t publicasAntes = q2.publicos().size();
        s2.votacionAbrir({{"asunto", "Sanción a Pérez"}});
        CHECK(temaCel == "Sanción a Pérez", "la nominal va a los celulares");
        CHECK(s2.reservar().empty() && s2.reservada() && temaCel.empty(), "con la nominal abierta se pasa a reservada: los celulares la dejan de ver");
        for (int i = 1; i <= 5; ++i) s2.votar("c" + std::to_string(i), "afirmativo");
        CHECK(s2.proclamar().empty() && q2.oficiales().back()["reservada"] == true && q2.publicos().size() == publicasAntes,
              "su resultado es reservado: la página no lo recibe");
        CHECK(s2.estadoSinReservados().dump().find("afirmativo") == std::string::npos || s2.estadoSinReservados()["votacion"].is_null(), "ni el asistente");
        s2.reanudar();
        s2.votacionAbrir({{"asunto", "Sumario"}, {"metodo", "mano"}});
        CHECK(s2.reservar().empty() && s2.reservada(), "con una votación en curso se pasa a reservada igual: primero se tapa");
        s2.contar({{"afirmativos", 5}});
        CHECK(s2.proclamar().empty() && q2.oficiales().back()["reservada"] == true, "y su resultado es reservado");
        s2.reanudar();
        s2.nota({{"texto", "Uno | otro\nrenglón"}});
        CHECK(s2.anexoActa().find("Uno \\| otro renglón") != std::string::npos, "un «|» o un salto en la nota no parten la tabla del acta");
        reloj += 24LL * 3600 * 1000;
        s2.nota({{"texto", "Al otro día"}});
        CHECK(s2.anexoActa().find("/") != std::string::npos, "pasada la medianoche, cada hora lleva su fecha");
        // Una conexión que va y viene justo en el número del quórum no llena el acta.
        const auto renglones = [&] { return s2.estado()["registro"].size(); };
        s2.presente("c5", false);
        remotos = {"c7", "c8", "c9"};
        s2.refrescar();
        const std::size_t antes = renglones();
        for (int i = 0; i < 3; ++i) {
            remotos = {};
            s2.refrescar();
            remotos = {"c7", "c8", "c9"};
            s2.refrescar();
        }
        CHECK(renglones() == antes, "el quórum que se pierde y vuelve en segundos no queda en el acta");
        // Los miembros fijados a mano que ya no coinciden con los de banca se avisan.
        q2.setRegla({{"miembros", 11}});
        CHECK(q2.estado()["miembros_distintos"] == true && q2.estado()["miembros_con_banca"] == 9, "11 fijados y 9 con banca: se avisa");
        q2.setRegla({{"miembros", 0}});
        s2.levantar();

        // Preparar otra sesión guarda antes la entera.
        CHECK(s2.nueva().empty() && archivo > 0 && registroArchivado.find("NOTA PUBLICA") != std::string::npos && s2.anexoActa().empty(),
              "la sesión se archiva con su registro antes de empezar otra");
    }

    if (g_fallas == 0) std::printf("test_sesion: todo bien\n");
    return g_fallas == 0 ? 0 : 1;
}
