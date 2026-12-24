// test_superficies.cpp — quién está vivo del otro lado, y que nadie se haga pasar por otra
//
//   - Una tele que dijo la clave del evento es CONOCIDA: una desconocida con el mismo id no
//     cambia lo que dice («Vidriera · p1 · ok» con la tele apagada).
//   - Con la tabla llena, 64 desconocidas no sacan a las conocidas (antes salía la más vieja,
//     fuera cual fuera, y todas las de verdad figuraban caídas).
//   - Por el canal: la conexión recuerda si entró con la clave.

#include "Superficies.hpp"

#include <cstdio>
#include <string>

using ba::gateway::Superficies;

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

nlohmann::json de(const Superficies& s, const std::string& id) {
    for (const auto& v : s.vivas())
        if (v.value("id", std::string()) == id) return v;
    return nullptr;
}
} // namespace

int main() {
    Superficies s;
    s.latido("pantalla", "cartelera-p1", "Vidriera · p1 · ok", 0x0100007f, true);
    CHECK(de(s, "cartelera-p1").value("conocida", false), "la que dijo la clave es conocida");
    s.latido("pantalla", "cartelera-p1", "Vidriera · p1 · ok (falsa)", 0x0200007f, false);
    CHECK(de(s, "cartelera-p1").value("que", std::string()) == "Vidriera · p1 · ok", "una desconocida no habla por ella");
    s.latido("pantalla", "cartelera-p1", "Vidriera · p1 · sin sonido", 0x0100007f, true);
    CHECK(de(s, "cartelera-p1").value("que", std::string()) == "Vidriera · p1 · sin sonido", "ella sí sigue diciendo lo suyo");

    s.latido("pantalla", "suelta", "algo", 0, false);
    CHECK(!de(s, "suelta").value("conocida", true), "sin clave, desconocida (pero entra)");

    for (int i = 0; i < 200; ++i) s.latido("pantalla", "falsa-" + std::to_string(i), "x", 0, false);
    CHECK(!de(s, "cartelera-p1").is_null(), "doscientas inventadas no sacan a la conocida");
    CHECK(s.vivas().size() <= Superficies::kMax, "la tabla sigue con tope");

    // Llena de conocidas: una desconocida no entra; otra conocida sí.
    Superficies t;
    for (std::size_t i = 0; i < Superficies::kMax; ++i) t.latido("pantalla", "tele-" + std::to_string(i), "ok", 0, true);
    t.latido("pantalla", "intrusa", "ok", 0, false);
    CHECK(de(t, "intrusa").is_null() && !de(t, "tele-0").is_null(), "con todas conocidas, la desconocida no entra");
    t.latido("pantalla", "tele-nueva", "ok", 0, true);
    CHECK(!de(t, "tele-nueva").is_null(), "una conocida nueva sí, en lugar de la más vieja");

    // Por el canal.
    Superficies c;
    c.conectar("superficie:a", "pantalla", "a", 0, nlohmann::json::object(), true);
    c.conectar("superficie:b", "pantalla", "b", 0, nlohmann::json::object(), false);
    CHECK(c.conocida("superficie:a") && !c.conocida("superficie:b") && !c.conocida("superficie:z"), "la conexión recuerda si dijo la clave");

    std::printf("== test_superficies: %s ==\n", g_fallas == 0 ? "OK" : "FALLOS");
    return g_fallas == 0 ? 0 : 1;
}
