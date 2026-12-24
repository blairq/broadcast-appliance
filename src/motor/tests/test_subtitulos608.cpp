// SPDX-License-Identifier: GPL-2.0-or-later
// Los subtítulos dentro del video (Subtitulos608.hpp): lo que se lee del otro lado. Decodifica
// los pares como un televisor: los códigos repetidos cuentan una vez y el extendido reemplaza.
#include "Subtitulos608.hpp"

#include <cstdio>
#include <vector>

using namespace ba::motor;

static int fallas = 0;
static void ok(bool si, const char* que) {
    std::printf("%s %s\n", si ? "ok   " : "FALLA", que);
    if (!si) ++fallas;
}

struct Tele {
    std::vector<std::u32string> filas{U""};
    Par608 antes{0, 0};
    bool paridadBien = true, borro = false;
    void ver(Par608 p) {
        for (auto b : p) paridadBien = paridadBien && paridad608(b) == b;
        const std::uint8_t a = p[0] & 0x7F, b = p[1] & 0x7F;
        if (a >= 0x10 && a < 0x20) {
            if (p == antes) {
                antes = {0, 0};
                return;
            }
            antes = p;
            if (a == 0x14 && b == 0x2D) {
                filas.push_back(U"");
                if (filas.size() > 3) filas.erase(filas.begin());
            }
            if (a == 0x14 && b == 0x2C) filas = {U""}, borro = true;
            if (b < 0x30 && a != 0x12 && a != 0x13) return;
            if (a == 0x11 || a == 0x12 || a == 0x13)
                for (char32_t c = 0x20; c < 0x2200 + 0x500; ++c)
                    if (const auto k = caracter608(c); k.codigo[0] == a && k.codigo[1] == b && c != U'º') {
                        if (k.a != 0) filas.back().pop_back();
                        filas.back() += c;
                        break;
                    }
            return;
        }
        antes = {0, 0};
        for (auto x : {a, b})
            if (x != 0)
                for (char32_t c = 0x20; c < 0x100; ++c)
                    if (const auto k = caracter608(c); k.a == x && k.codigo[0] == 0 && c != 0xA0 && c != U'´' && c != U'`') {
                        filas.back() += c;
                        break;
                    }
    }
};

int main() {
    ok(paridad608(0x14) == 0x94 && paridad608(0x2C) == 0x2C && paridad608(0) == 0x80, "la paridad impar de la norma");
    {
        Codificador608 c;
        Tele t;
        Par608 p;
        c.par(0, p);
        ok(!c.activo() && p == Par608{0x80, 0x80}, "sin texto no hay nada");
        c.texto("¿Señor, ÁNGEL dijo «ação»? ¡Sí!", 3);
        std::int64_t ns = 0;
        for (int i = 0; i < 60; ++i) c.par(ns += 33'366'667, p), t.ver(p);
        ok(t.filas.back() == U"¿Señor, ÁNGEL dijo «ação»? ¡Sí!", "llegan los acentos y los signos");
        ok(t.paridadBien, "todos los bytes con su paridad");
        for (int i = 0; i < 150; ++i) c.par(ns += 33'366'667, p), t.ver(p);
        ok(t.borro && t.filas.back().empty(), "tras el silencio se borra");
    }
    {
        Codificador608 c;
        Tele t;
        Par608 p;
        c.texto("Buenas tardes a todos y a todas, vamos a dar comienzo a esta jornada con la presentación de las autoridades presentes.", 4);
        std::int64_t ns = 0;
        std::size_t ancho = 0;
        std::u32string todo;
        int salen = 0;
        for (int i = 0; i < 60 * 8; ++i) { // a 60 cuadros por segundo
            if (!c.par(ns += 16'683'333, p)) continue;
            ++salen;
            const auto n = t.filas.back().size();
            t.ver(p);
            if (t.filas.back().size() < n) todo += t.filas[t.filas.size() - 2] + U"/";
            ancho = std::max(ancho, t.filas.back().size());
        }
        ok(salen >= 238 && salen <= 241, "a 60 cuadros sale un par cada dos");
        ok(ancho <= 32 && t.filas.size() == 3, "renglones de 32, de a tres");
        ok(todo == U"Buenas tardes a todos y a todas,/vamos a dar comienzo a esta/jornada con la presentación de/", "corta entre palabras y en orden");
        c.borrar();
        c.par(ns += 40'000'000, p), t.ver(p);
        ok(t.filas.back().empty(), "borrar es ya");
    }
    ok(cabe608("Olá, você") && cabe608("Grüße") && !cabe608("Привет всем") && !cabe608("大家好"), "el ruso y el chino no entran, y se sabe");
    {
        const Par608 p{0x94, 0x2C};
        const auto n = seiSubtitulos(&p, 20);
        ok(n[4] == 0x06 && n[5] == 4 && n[6] == 71 && n[7] == 0xB5 && n.back() == 0x80, "el SEI con su tamaño");
        bool limpio = true;
        for (std::size_t i = 4; i + 2 < n.size(); ++i) limpio = limpio && !(n[i] == 0 && n[i + 1] == 0 && n[i + 2] <= 2);
        ok(limpio, "nada se confunde con un código de inicio");
        const std::uint8_t cuadro[] = {0, 0, 0, 1, 9, 0xF0, 0, 0, 0, 1, 0x67, 1, 2, 0, 0, 0, 1, 0x65, 9, 9};
        ok(lugarDelSei(cuadro, sizeof cuadro) == 13, "va antes de la imagen y después de los parámetros");
        ok(lugarDelSei(cuadro, 13) == 13, "sin imagen no se mete");
    }
    std::printf("%d fallas\n", fallas);
    return fallas == 0 ? 0 : 1;
}
