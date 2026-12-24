// test_oficio.cpp — lo común a los diez oficios: deshacer, datos raros y archivos tocados a mano
#include "OficioPrueba.hpp"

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
}
} // namespace

int main() {
    loRaro();
    deshacer();
    return fin();
}
