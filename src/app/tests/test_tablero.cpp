// test_tablero.cpp — lo que la sesión manda a las escenas: la votación en curso, el resultado, y nada en reservada.
#include <QCoreApplication>

#include <cstdio>

#include "asamblea/Tablero.hpp"

using ba::app::asamblea::rotulosDeSesion;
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
    const json gente = json::array({{{"nombre", "Rosa"}, {"bloque", "Vecinal"}, {"banca", "1"}, {"presente", true}, {"voto", "afirmativo"}},
                                    {{"nombre", "Julián"}, {"bloque", "Unión"}, {"banca", "2"}, {"presente", true}, {"voto", ""}},
                                    {{"nombre", "Darío"}, {"bloque", "Unión"}, {"banca", "3"}, {"presente", false}, {"voto", ""}}});
    const json punto{{"n", 3}, {"titulo", "Bicisenda"}};
    json s{{"estado", "abierta"}, {"integrantes", gente}, {"votacion", nullptr}};

    json r = rotulosDeSesion(s, json::array(), punto, "marmol");
    CHECK(r[0].value("ocultar", std::string()) == "tablero-votacion", "sin votaciones, el tablero no se ve");
    CHECK(r[1]["valores"]["titulo"] == "Bicisenda", "el punto que se trata va a su placa");

    s["votacion"] = {{"asunto", "Bicisenda"}, {"metodo", "nominal"}, {"mayoria", "simple"}, {"presentes", 2}, {"afirmativos", 1}, {"negativos", 0}, {"abstenciones", 0}};
    r = rotulosDeSesion(s, json::array(), punto, "marmol");
    CHECK(r[0]["grafico"] == "tablero-votacion" && r[0]["valores"]["resultado"] == "", "mientras se vota no hay resultado");
    CHECK(r[0]["valores"]["votos"].size() == 2, "solo los presentes ocupan un lugar");
    CHECK(r[0]["valores"]["temaVersion"] == "marmol", "sigue el tema de la ventana");

    s["votacion"]["metodo"] = "secreta";
    r = rotulosDeSesion(s, json::array(), punto, "marmol");
    CHECK(r[0]["valores"]["votos"] == "" && r[0]["valores"]["votaron"] == 1, "secreta: cuántos, nunca quién");

    s["votacion"] = nullptr;
    json o{{"asunto", "Bicisenda"}, {"metodo", "nominal"}, {"mayoria", "simple"}, {"afirmativos", 1}, {"negativos", 0}, {"abstenciones", 0}, {"aprobado", true},
           {"nominal", json::array({gente[0]})}};
    r = rotulosDeSesion(s, json::array({o}), punto, "marmol");
    CHECK(r[0]["valores"]["aprobado"] == "si" && r[0]["valores"]["votos"].size() == 1, "proclamada: el resultado, con cada voto");
    o["metodo"] = "secreta";
    r = rotulosDeSesion(s, json::array({o}), punto, "marmol");
    CHECK(r[0]["valores"]["votos"] == "", "el resultado de una secreta no lleva nombres");

    o["metodo"] = "nominal";
    o["desempate"] = "afirmativo";
    r = rotulosDeSesion(s, json::array({o}), punto, "marmol", {{"1", {-2.0, -1.5}}}, "{}");
    CHECK(r[0]["valores"]["mayoria"].get<std::string>().find("desempató") != std::string::npos, "un empate dice quién lo resolvió");
    CHECK(r[0]["valores"]["votos"][0]["x"] == -2.0 && r[0]["valores"]["coloresVersion"] == "{}", "cada banca, en su lugar de la sala");
    json reservada = o, anulada = o;
    reservada["reservada"] = true;
    anulada["anulada"] = "error";
    CHECK(rotulosDeSesion(s, json::array({o, reservada}), punto, "marmol")[0]["valores"]["asunto"] == "Bicisenda", "lo votado en reserva no tapa lo de antes");
    CHECK(rotulosDeSesion(s, json::array({o, anulada}), punto, "marmol")[0].contains("ocultar"), "anulada la última, no se muestra la anterior");

    s["estado"] = "reservada";
    r = rotulosDeSesion(s, json::array({o}), punto, "marmol");
    CHECK(r.size() == 2 && r[0].contains("ocultar") && r[1].contains("ocultar"), "reservada: no sale nada");
    return g_fallas ? 1 : 0;
}
