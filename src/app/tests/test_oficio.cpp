// test_oficio.cpp — lo común a los diez oficios: deshacer, datos raros y archivos tocados a mano
#include "OficioPrueba.hpp"
#include "oficio/PedidoDeEscena.hpp"

#include <set>

namespace {
/// Ninguna acción con datos raros rompe nada, y toda acción que se ofrece existe.
void loRaro() {
    for (const Oficio& o : oficios()) {
        json d = o.vacio();
        const Momento m;
        CHECK(!hacer(o, d, "inventada", {}, m).empty() && d == o.vacio(),
              "una acción que no existe da error y no cambia nada");
        const json ofrece = o.acciones();
        for (const auto& [accion, ayuda] : ofrece.items()) {
            for (const json& a : {json::object(), json{{"id", 7},
                                                       {"texto", 3},
                                                       {"titulo", json::array()},
                                                       {"minutos", "x"},
                                                       {"equipos", {1, nullptr, {{"nombre", 5}}}},
                                                       {"integrantes", {1}},
                                                       {"nombres", {1}}}}) {
                json c = d;
                const std::string e = hacer(o, c, accion, a, m);
                CHECK(e.find("No conozco la acción") == std::string::npos,
                      (std::string(o.tipo) + "/" + accion + " se ofrece y no existe").c_str());
                (void)o.rotulos(o.vista(c, m));
            }
        }
        CHECK(completar(o, json::array()) == o.vacio(), "un archivo roto vuelve a lo vacío");
        json tocado = o.vacio();
        tocado[o.vacio().begin().key()] = nullptr;
        (void)o.vista(completar(o, tocado), m);
    }
}

/// Un tropiezo que no es de JSON (un número fuera de rango, un std::stoi con letras) no
/// cierra el programa: la acción se niega y los datos quedan como estaban.
void otroTropiezo() {
    static const Oficio rompe{"rompe",
                              [] { return json{{"n", 1}}; },
                              [](json& d, const std::string& a, const json&, const Momento&) -> std::string {
                                  d["n"] = 2;
                                  if (a == "rango") (void)std::string("x").at(5);
                                  if (a == "numero") (void)std::stoi("muchas");
                                  if (a == "otra") throw std::runtime_error("cualquiera");
                                  return {};
                              },
                              [](const json& d, const Momento&) { return d; },
                              [](const json&) { return json::object(); },
                              [] { return json::object(); },
                              ""};
    const Momento m;
    for (const char* a : {"rango", "numero", "otra"}) {
        json d = rompe.vacio();
        CHECK(!hacer(rompe, d, a, {}, m).empty() && d == rompe.vacio(), a);
    }
}

/// «Repetir» un evento (Configuraciones::copiarParaRepetir) lleva solo lo de las herramientas que
/// saben empezar de nuevo (`reiniciar`); el resto empieza vacío, sin aviso. Cada herramienta tiene
/// que decidirlo: o sabe reiniciarse, o está en esta lista con el motivo. Una nueva que no haga
/// ninguna de las dos cosas falla acá, en lugar de perder su programa en silencio al repetir.
void repetirEsUnaDecision() {
    // Las que hoy empiezan vacías al repetir. Sacarla de acá cuando aprenda `reiniciar`.
    static const std::set<std::string> empiezanVacias{
        "acuerdos",  // OurMeet: «Preparar la próxima» hace lo suyo dentro del mismo evento
        "agenda",    // OurSummit: pierde el programa al repetir (conferencias.md, 4): falta su reiniciar
        "cartelera", // OurSigns: no se repite un evento, se sigue con el mismo lugar
        "torneo",    // OurMatch: un torneo nuevo se arma de cero
    };
    for (const Oficio& o : oficios()) {
        const bool sabe = o.acciones().contains("reiniciar");
        CHECK(sabe != (empiezanVacias.count(o.tipo) > 0),
              (std::string(o.tipo) + (sabe ? ": ya sabe reiniciar, sacala de la lista" : ": no sabe reiniciar y no está en la lista")).c_str());
        if (!sabe) continue;
        for (const bool lista : {false, true}) {
            json d = o.vacio();
            CHECK(hacer(o, d, "reiniciar", {{"lista", lista}}, {}).empty(), (std::string(o.tipo) + ": reiniciar lo vacío anda").c_str());
        }
    }
}

void deshacer() {
    Mesa mesa(*buscar("nombres"));
    const Momento m;
    CHECK(!mesa.puedeDeshacer(m) && !mesa.hacer("deshacer", {}, m).empty(), "de entrada no hay nada");
    CHECK(mesa.hacer("pegar", {{"texto", "Ana\nBeto"}}, m).empty() && mesa.hacer("siguiente", {}, m).empty(),
          "dos pasos");
    CHECK(!mesa.hacer("quitar", {{"id", "zz"}}, m).empty(), "uno que falla no cuenta");
    CHECK(mesa.hacer("deshacer", {}, m).empty() && mesa.vista(m)["privado"]["actual"].is_null(),
          "vuelve al paso anterior");
    CHECK(mesa.vista(m)["privado"]["puedeDeshacer"] == true, "y queda uno");
    // Un teléfono no deshace lo de la computadora; lo suyo, sí.
    Momento tel;
    tel.deAfuera = true;
    const json pagina{{"soloDeAfuera", true}}; // lo pone ControlWeb a una página con permisos propios
    CHECK(!mesa.hacer("deshacer", pagina, tel).empty(), "desde el teléfono, lo que se hizo en la computadora no vuelve");
    CHECK(mesa.hacer("siguiente", {}, tel).empty() && mesa.hacer("deshacer", pagina, tel).empty(), "lo que hizo el teléfono, sí");
}
/// El precio equivocado, no el turno que se llamó después.
void deshacerPorSeparado() {
    Momento m;
    m.ahoraMs = 1'000'000'000'000LL;
    Mesa mesa(*buscar("clase"));
    CHECK(!mesa.hacer("inventada", {}, m).empty() && mesa.pasos().empty(), "un error no es un paso");
    // Con un oficio de mentira se ve mejor: una lista con id y un número.
    static const Oficio prueba{"prueba",
                               [] { return json{{"cosas", json::array()}, {"n", 0}, {"auto", 0}, {"sueltas", json::array()}}; },
                               [](json& d, const std::string& a, const json& x, const Momento&) -> std::string {
                                   if (a == "sumar") d["cosas"].push_back(x["cosa"]);
                                   else if (a == "precio") (*porId(d["cosas"], x["id"]))["precio"] = x["precio"];
                                   else if (a == "quitar") quitarPorId(d["cosas"], x["id"]);
                                   else if (a == "mover") mover(d["cosas"], x["id"], x["n"]);
                                   else if (a == "turno") d["n"] = d["n"].get<int>() + 1;
                                   else if (a == "contar") d["auto"] = d["auto"].get<int>() + 1;
                                   else if (a == "suelta") d["sueltas"].push_back(x["t"]);
                                   return {};
                               },
                               [](const json& d, const Momento&) { return d; },
                               [](const json&) { return json::array(); },
                               [] { return json::object(); },
                               "",
                               nullptr,
                               nullptr,
                               nullptr,
                               [](const std::string& a, const json&, const json&, const json& d) {
                                   return a == "turno" ? "el turno " + d["n"].dump() : std::string();
                               }};
    Mesa t(prueba);
    const json solo{{"sinDeshacer", true}};
    t.hacer("sumar", {{"cosa", {{"id", "a"}, {"nombre", "Milanesa"}, {"precio", 10}}}}, m);
    t.hacer("sumar", {{"cosa", {{"id", "b"}, {"nombre", "Flan"}, {"precio", 5}}}}, m);
    t.hacer("precio", {{"id", "a"}, {"precio", 99}}, m);
    t.hacer("turno", {}, m);
    t.hacer("contar", solo, m), t.hacer("contar", solo, m);
    const json p = t.pasos();
    CHECK(p.size() == 4 && p[0]["que"] == "el turno 1" && p[1]["que"] == "Milanesa" && p[2]["que"] == "Flan",
          "cada paso dice de qué habla, y lo que se hace solo no aparece");
    CHECK(t.vista(m)["privado"]["pasos"].size() == 4, "la vista los trae");
    CHECK(t.hacer("deshacer", {{"paso", p[1]["id"]}}, m).empty() && t.datos()["cosas"][0]["precio"] == 10 &&
              t.datos()["n"] == 1 && t.datos()["auto"] == 2,
          "vuelve el precio y no toca el turno ni lo que se contó");
    CHECK(t.pasos().size() == 3 && t.pasos()[0]["que"] == "el turno 1", "y los demás siguen ahí");
    CHECK(!t.hacer("deshacer", {{"paso", p[1]["id"]}}, m).empty(), "el mismo dos veces, no");
    // Guardado y vuelto a abrir.
    const json g = json::parse(t.paraGuardar().dump());
    Mesa otra(prueba, t.datos());
    otra.retomar(g, m.ahoraMs + 60'000);
    CHECK(otra.pasos().size() == 3 && otra.hacer("deshacer", {}, m).empty() && otra.datos()["n"] == 0 && otra.datos()["auto"] == 2,
          "sobrevive a cerrar, y deshacer lo último no borra lo que se contó solo");
    CHECK(otra.hacer("deshacer", {}, m).empty() && otra.datos()["cosas"].size() == 1, "y el de antes");
    Mesa distinta(prueba);
    distinta.retomar(g, m.ahoraMs);
    CHECK(!distinta.puedeDeshacer(m), "con otro documento, no");
    Mesa vieja(prueba, t.datos());
    vieja.retomar(g, m.ahoraMs + 24LL * 3600 * 1000);
    CHECK(!vieja.puedeDeshacer(m), "de ayer, no");
    json roto = g;
    roto["pasos"][0]["vuelta"] = json::array({{{"op", "remove"}, {"path", "/no/hay"}}});
    Mesa conRoto(prueba, t.datos());
    conRoto.retomar(roto, m.ahoraMs);
    CHECK(!conRoto.puedeDeshacer(m), "un archivo tocado a mano no rompe nada");
    // Lo que choca se dice y no cambia nada.
    t.hacer("precio", {{"id", "a"}, {"precio", 20}}, m), t.hacer("precio", {{"id", "a"}, {"precio", 30}}, m);
    const json antes = t.datos();
    CHECK(!t.hacer("deshacer", {{"paso", t.pasos()[1]["id"]}}, m).empty() && t.datos() == antes, "lo mismo se tocó después");
    t.hacer("deshacer", {}, m), t.hacer("deshacer", {}, m);
    // Sacar, mover y las listas sin id.
    t.hacer("quitar", {{"id", "a"}}, m), t.hacer("turno", {}, m);
    CHECK(t.hacer("deshacer", {{"paso", t.pasos()[1]["id"]}}, m).empty() && t.datos()["cosas"][0]["id"] == "a", "vuelve a su lugar");
    t.hacer("mover", {{"id", "a"}, {"n", 1}}, m), t.hacer("turno", {}, m);
    CHECK(t.hacer("deshacer", {{"paso", t.pasos()[1]["id"]}}, m).empty() && t.datos()["cosas"][0]["id"] == "a", "el orden también");
    t.hacer("suelta", {{"t", "uno"}}, m), t.hacer("suelta", {{"t", "dos"}}, m);
    CHECK(t.hacer("deshacer", {{"paso", t.pasos()[1]["id"]}}, m).empty() && t.datos()["sueltas"] == json::array({"dos"}), "sin id, por lo que dice");
    // Se borró a alguien: no queda copia en los pasos.
    t.hacer("quitar", {{"id", "b"}, {"sinVuelta", true}}, m);
    CHECK(!t.puedeDeshacer(m) && t.paraGuardar().dump().find("Flan") == std::string::npos, "se olvida lo anterior");
    for (int i = 0; i < 200; ++i) t.hacer(i % 3 ? "turno" : "contar", i % 3 ? json::object() : solo, m);
    CHECK(t.paraGuardar()["pasos"].size() <= 60 && t.puedeDeshacer(m), "con tope");
}
/// Lo que se marcó recién se va; lo que la ventana siguió anotando sola, no.
void deshacerConLoQueLlego() {
    Momento m;
    m.ahoraMs = 1'000'000'000'000LL;
    static const Oficio prueba{"prueba",
                               [] { return json{{"momentos", json::array()}, {"votos", 0}, {"notas", json::array()}, {"ahora", nullptr}}; },
                               [](json& d, const std::string& a, const json& x, const Momento&) -> std::string {
                                   if (a == "marcar") d["momentos"].push_back(x["m"]), d["ahora"] = x["m"]["id"], d["notas"].push_back(json{{"de", x["m"]["id"]}});
                                   else if (a == "camara") d["momentos"].back()["camara"] = x["c"], d["notas"].back()["c"] = x["c"];
                                   else if (a == "voto") d["votos"] = d["votos"].get<int>() + 1;
                                   return {};
                               },
                               [](const json& d, const Momento&) { return d; },
                               [](const json&) { return json::array(); },
                               [] { return json::object(); },
                               ""};
    Mesa t(prueba);
    t.hacer("marcar", {{"m", {{"id", "a"}}}}, m);
    t.hacer("marcar", {{"m", {{"id", "b"}}}}, m);
    t.hacer("camara", {{"c", "Mesa"}, {"sinDeshacer", true}}, m);
    for (int i = 0; i < 3; ++i) t.hacer("voto", {{"sinDeshacer", true}}, m);
    CHECK(t.puedeDeshacer(m) && t.hacer("deshacer", {}, m).empty(), "se deshace");
    CHECK(t.datos()["momentos"] == json::array({json{{"id", "a"}}}) && t.datos()["ahora"] == "a", "se va el momento, con su cámara");
    CHECK(t.datos()["votos"] == 3, "los votos que llegaron después quedan");
    CHECK(t.datos()["notas"].size() == 1, "y en una lista sin id, como estaba");
    Mesa otra(prueba, t.datos());
    otra.retomar(json::parse(t.paraGuardar().dump()), m.ahoraMs);
    CHECK(otra.hacer("deshacer", {}, m).empty() && otra.datos()["momentos"].empty() && otra.datos()["votos"] == 3 && !otra.puedeDeshacer(m),
          "y el de antes también, con el programa vuelto a abrir");
}
/// Un chico sin permiso de imagen detrás de otro: la misma escena, aunque en el medio alguien puso otra.
void laEscenaQuePide() {
    PedidoDeEscena p;
    const auto pide = [](const char* escena, const char* para) { return json::array({json{{"escena", escena}, {"para", para}}}); };
    CHECK(p.tomar(pide("General", "a"), "Placa", true).empty(), "al abrir el programa no toca el aire");
    CHECK(p.tomar(pide("General", "b"), "Placa", false) == "General", "la pide");
    CHECK(p.tomar(pide("General", "b"), "Primer plano", false).empty(), "si alguien la cambió a mano, no la pisa");
    CHECK(p.tomar(pide("General", "c"), "Primer plano", false) == "General", "otra persona: de nuevo");
    CHECK(p.tomar(pide("General", "d"), "General", false).empty(), "si ya se ve, nada");
    CHECK(p.tomar(json::array(), "General", false).empty() && p.tomar(pide("General", "d"), "Placa", false) == "General", "dejó de pedirla y volvió");
    // Sin permiso de imagen: mientras dure, no se queda otra con cámaras, la ponga quien la ponga.
    PedidoDeEscena c;
    json cuidar = pide("General", "bruno");
    cuidar[0]["cuidar"] = true;
    CHECK(c.tomar(cuidar, "Primer plano", true) == "General", "al reabrir con alguien sin permiso arriba, también");
    CHECK(c.tomar(cuidar, "General", false).empty() && c.tomar(cuidar, "Primer plano", false) == "General", "alguien puso otra: vuelve");
    CHECK(c.tomar(cuidar, "Volvemos", false, false).empty(), "una placa se respeta");
    CHECK(c.tomar(cuidar, "Primer plano", false) == "General", "y al salir de la placa, de nuevo");
    CHECK(c.tomar(pide("Entrega", "dario"), "General", false) == "Entrega" && c.tomar(pide("Entrega", "dario"), "Primer plano", false).empty(), "con el que sigue, como siempre");
    PedidoDeEscena q;
    CHECK(q.tomar(json::array({json{{"escena", "Mañana"}, {"alAbrir", true}}}), "Placa", true) == "Mañana", "salvo que lo diga");
}
} // namespace

int main() {
    otroTropiezo();
    repetirEsUnaDecision();
    loRaro();
    deshacer();
    deshacerPorSeparado();
    deshacerConLoQueLlego();
    laEscenaQuePide();
    return fin();
}
