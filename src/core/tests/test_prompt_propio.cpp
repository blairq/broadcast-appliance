// ============================================================================
// src/core/tests/test_prompt_propio.cpp — el agregado del oficio (programa/PromptPropio.hpp)
//
//   1. El flujo sale con los roles por su nombre, los pasos numerados de corrido y lo que falta.
//   2. El marco se llena entero; sin algo que no traiga, no queda un hueco.
//   3. Con algo roto o vacío no hay agregado (el asistente queda con el prompt general).
// ============================================================================
#include "programa/PromptPropio.hpp"

#include <cstdio>
#include <string>

namespace {
int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", std::string(msg).c_str(), #cond, __LINE__);            \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)
} // namespace

int main() {
    using namespace ba::programa;
    using std::string;
    const string w = R"({"objetivo": "Jugar", "resultado": "La tabla",
        "roles": [{"id": "op", "nombre": "Operador", "que": "Maneja"}],
        "etapas": [{"id": "antes", "nombre": "Antes", "pasos": [
                       {"id": "a", "nombre": "Cargar", "quien": ["op"], "pantalla": "Inicio", "que": "Cargar todo.", "resultado": "Listo."}]},
                   {"id": "despues", "nombre": "Después", "pasos": [
                       {"id": "b", "nombre": "Sumar", "quien": ["op"], "pantalla": "Marcador", "que": "Sumar al 100%.", "resultado": "Tabla.",
                        "falta": "Que se calcule sola."},
                       {"id": "c", "nombre": "Corte", "quien": ["op"], "pantalla": "Trabajo", "que": "Avisar.", "resultado": "Vuelve.",
                        "cuando": "Se ve amarillo.", "toca": "«Placa».", "comprueba": "Queda verde."}]}]})";
    const string f = flujoEnTexto(w);
    CHECK(f.find("- **Operador**: Maneja\n") != string::npos, "1: los roles");
    CHECK(f.find("### Antes\n1. **Cargar** (Operador, «Inicio»): Cargar todo. → Listo.\n") != string::npos, "1: un paso");
    CHECK(f.find("### Después\n2. **Sumar** (Operador, «Marcador»)") != string::npos, "1: sigue la cuenta");
    CHECK(f.find("⚠ Que se calcule sola.") != string::npos, "1: lo que falta");
    CHECK(f.find("Avisar. ⚡ Se ve amarillo. ☞ «Placa». → Vuelve. ✓ Queda verde.\n") != string::npos, "1: cuándo, qué toca y cómo se sabe");

    const string t = promptPropio("[%1] [%2] [%1] [%3] [%4]", "OurX", "Sos X", w, {"Plugins", "Twitch"});
    CHECK(t.rfind("[OurX] [Sos X] [OurX] [Jugar", 0) == 0, "2: el nombre y el prompt");
    CHECK(t.find("[- Plugins\n- Twitch\n]") != string::npos, "2: lo que no trae");
    CHECK(t.find("100%.") != string::npos, "2: un % del texto queda igual");
    CHECK(promptPropio("%4", "X", "p", w, {}) == "—", "2: no falta nada");

    CHECK(flujoEnTexto("{roto").empty() && flujoEnTexto("[]").empty() && flujoEnTexto("{}").empty(), "3: no es un flujo");
    CHECK(promptPropio("", "X", "p", w, {}).empty(), "3: sin marco");
    CHECK(promptPropio("%1", "X", "", w, {}).empty(), "3: sin prompt");
    CHECK(promptPropio("%1", "X", "p", "", {}).empty(), "3: sin flujo");

    if (g_fallos == 0) std::puts("OK test_prompt_propio");
    return g_fallos == 0 ? 0 : 1;
}
