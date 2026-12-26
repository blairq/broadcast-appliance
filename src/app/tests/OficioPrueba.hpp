// tests/OficioPrueba.hpp — lo que comparten las pruebas de los oficios (test_oficio_*.cpp)
#pragma once

#include "oficio/Oficio.hpp"

#include <cstdio>

using namespace ba::app::oficio;

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                                                                          \
    do {                                                                                                     \
        if (!(c)) {                                                                                          \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__);                                              \
            ++g_fallas;                                                                                      \
        }                                                                                                    \
    } while (0)

/// Un oficio con su documento, para escribir las pruebas como una sesión.
struct Sesion {
    const Oficio* o;
    json d;
    Momento m;
    std::string error;
    explicit Sesion(const char* tipo) : o(buscar(tipo)), d(o->vacio()) {
        m.ahoraMs = 1'000'000'000'000LL;
        m.dia = "2026-10-24";
        m.hora = "15:00";
        m.diaSemana = 6;
    }
    bool operator()(const char* accion, const json& a = json::object()) {
        error = hacer(*o, d, accion, a, m);
        return error.empty();
    }
    json v() const { return o->vista(d, m); }
    json rotulo(const char* grafico) const {
        for (const auto& r : o->rotulos(v()))
            if (r.value("grafico", std::string()) == grafico) return r["valores"];
        return nullptr;
    }
};

int fin() {
    std::printf(g_fallas == 0 ? "todo bien\n" : "%d fallas\n", g_fallas);
    return g_fallas == 0 ? 0 : 1;
}
} // namespace
