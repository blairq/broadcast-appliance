// test_retardo.cpp — el retardo de una transmisión (Retardo.hpp), sin GStreamer
//
// Una señal inventada de 30 cuadros por segundo con un cuadro clave cada 2 s y audio cada
// 20 ms, que llega 150 ms después de su hora (el audio, 80). Se mira qué sale y cuándo:
// al empezar, en régimen, al tapar (lo retenido no sale nunca) y al destapar.

#include "Retardo.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace ba::motor;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                     \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++fallos;                                                        \
        }                                                                    \
    } while (0)

constexpr std::int64_t kMs = 1'000'000, kS = 1000 * kMs, kInicio = 100 * kS;

struct Salido {
    bool video, clave;
    std::int64_t deCuando, hora, salio;
};

/// Pasa la señal por el retardo, de a un milisegundo. `cada` corre una vez por ms.
struct Banco {
    Retardo<int> r;
    bool conVideo;
    std::int64_t clavesCada = 2 * kS, claveExtra = -1;
    std::int64_t demoraV = 150 * kMs, demoraA = 80 * kMs;
    std::vector<Salido> salidos;
    Banco(std::int64_t retardo, bool video = true) : r(retardo, video), conVideo(video) {}
    std::int64_t ahora = kInicio, v = 0, a = 0, ultimaClave = -1;

    void hasta(std::int64_t s) {
        for (; ahora < kInicio + s; ahora += kMs) {
            for (; conVideo && kInicio + v * kS / 30 + demoraV <= ahora; ++v) {
                const std::int64_t ts = kInicio + v * kS / 30;
                const bool pedida = claveExtra >= 0 && ts >= claveExtra;
                const bool clave = ultimaClave < 0 || ts - ultimaClave >= clavesCada || pedida;
                if (pedida) claveExtra = -1;
                if (clave) ultimaClave = ts;
                r.entra({0, true, clave, ts, kS / 30, ahora});
            }
            for (; kInicio + a * 20 * kMs + demoraA <= ahora; ++a)
                r.entra({0, false, true, kInicio + a * 20 * kMs, 20 * kMs, ahora});
            for (const auto& s2 : r.toca(ahora))
                salidos.push_back({s2.cuadro.video, s2.cuadro.clave, s2.cuadro.ts, s2.cuadro.ts + s2.corre, ahora});
        }
    }
    /// El hueco más largo de un carril, por la hora que llevan los cuadros, desde `desde`.
    std::int64_t hueco(bool video, std::int64_t desde = 0, std::int64_t hastaT = INT64_MAX) const {
        std::int64_t antes = -1, peor = 0;
        for (const auto& s : salidos) {
            if (s.video != video || s.hora < desde || s.hora > hastaT) continue;
            if (antes >= 0) peor = std::max(peor, s.hora - antes);
            antes = s.hora;
        }
        return peor;
    }
    bool siempreParaAdelante() const {
        std::int64_t u[2] = {-1, -1};
        for (const auto& s : salidos) {
            if (s.hora <= u[s.video]) return false;
            u[s.video] = s.hora;
        }
        return true;
    }
    /// Sale a la hora que lleva, más lo que ya traía de demora: para la red es una en vivo.
    bool enHora() const {
        for (const auto& s : salidos)
            if (const std::int64_t d = s.salio - s.hora; d < 0 || d > demoraV + 80 * kMs) return false;
        return true;
    }
    /// Salió algo hecho entre esas dos horas.
    bool salioDe(std::int64_t desde, std::int64_t hastaT) const {
        for (const auto& s : salidos)
            if (s.deCuando >= desde && s.deCuando < hastaT) return true;
        return false;
    }
};

void enRegimen() {
    Banco b(15 * kS);
    b.hasta(1 * kS);
    CHECK(!b.salidos.empty() && b.salidos.back().hora > kInicio + 800 * kMs, "la conexión tiene datos desde el principio");
    b.hasta(60 * kS);
    CHECK(b.r.retardoAhora() == 16 * kS, "el retardo es un número entero de tramos: 15 pedidos, 16 reales");
    CHECK(b.siempreParaAdelante() && b.enHora(), "sin saltos para atrás y cada cuadro a su hora");
    CHECK(b.hueco(true) <= 34 * kMs, "el video no tiene huecos, tampoco mientras se junta");
    CHECK(b.hueco(false) <= 100 * kMs, "el audio, a lo sumo el del empalme");
    const Salido u = b.salidos.back();
    CHECK(u.salio - u.deCuando >= 16 * kS, "lo que sale es de hace 16 segundos");
}

void tapar() {
    Banco b(15 * kS);
    b.hasta(40 * kS);
    const std::int64_t t = b.ahora;
    b.r.tapar(b.ahora);
    b.claveExtra = b.ahora + Retardo<int>::kMargenNs;
    const std::size_t antes = b.salidos.size();
    b.hasta(50 * kS);
    CHECK(b.r.tapado() && b.r.retardoAhora() == 0 && b.r.tirados() > 400, "tapado no hay retardo: se tiró lo retenido");
    CHECK(!b.salioDe(t - 15 * kS, t + Retardo<int>::kMargenNs), "lo de los últimos 15 segundos no sale nunca");
    CHECK(b.salidos.size() > antes && b.salidos[antes].salio - t < 1500 * kMs, "lo tapado se ve enseguida");
    bool clave = false;
    for (std::size_t i = antes; i < b.salidos.size() && !clave; ++i)
        if (b.salidos[i].video) {
            CHECK(b.salidos[i].clave, "y empieza en un cuadro clave");
            clave = true;
        }
    CHECK(b.siempreParaAdelante() && b.enHora(), "sin saltos para atrás");
    CHECK(b.hueco(true) < 1200 * kMs, "el corte dura un segundo: la red no se cae");

    // Destapar: nada de lo nuevo sale antes de tiempo, y mientras tanto se repite lo tapado.
    const std::int64_t d = b.ahora;
    b.hasta(50 * kS + 400 * kMs); // el aviso llega 400 ms tarde: ya entró algo destapado
    b.r.destapar(b.ahora);
    b.claveExtra = b.ahora;
    b.hasta(90 * kS);
    const std::int64_t real = b.r.retardoAhora();
    CHECK(real >= 15 * kS && real <= 18 * kS, "vuelve el retardo entero");
    for (const auto& s : b.salidos)
        if (s.deCuando >= d && s.salio - s.deCuando < 15 * kS) {
            CHECK(false, "lo de después de destapar sale con el retardo");
            break;
        }
    for (const auto& s : b.salidos)
        if (s.deCuando > d - Retardo<int>::kMargenNs && s.deCuando < d + 400 * kMs && s.hora - s.deCuando > Retardo<int>::kResguardoNs) {
            CHECK(false, "lo del borde no se repite");
            break;
        }
    CHECK(b.siempreParaAdelante() && b.enHora(), "sin saltos para atrás al volver");
    CHECK(b.hueco(true, d) <= 70 * kMs, "sin huecos mientras se junta de nuevo");

    // Dos veces seguidas, y destapar sin haber tapado.
    b.r.destapar(b.ahora);
    CHECK(b.r.retardoAhora() == real, "destapar lo destapado no hace nada");
    b.r.tapar(b.ahora), b.r.tapar(b.ahora + kS);
    b.claveExtra = b.ahora + Retardo<int>::kMargenNs;
    b.hasta(95 * kS);
    CHECK(b.r.tapado() && b.siempreParaAdelante(), "tapar de nuevo");
}

void bordes() {
    // Se destapa casi en el acto: no hay nada tapado para repetir, pero nada se escapa.
    Banco b(10 * kS);
    b.hasta(30 * kS);
    const std::int64_t t = b.ahora;
    b.r.tapar(t);
    b.hasta(30 * kS + 100 * kMs);
    b.r.destapar(b.ahora);
    b.claveExtra = b.ahora;
    const std::int64_t d = b.ahora;
    b.hasta(60 * kS);
    CHECK(!b.salioDe(t - 10 * kS, t) && b.r.retardoAhora() == 10 * kS, "un toque corto también tira lo retenido");
    for (const auto& s : b.salidos)
        if (s.deCuando >= d) {
            CHECK(s.salio - s.deCuando >= 10 * kS, "y lo de después sale con el retardo");
            break;
        }
    CHECK(b.siempreParaAdelante(), "sin saltos para atrás");

    // Destapar apenas se puede (kTapadoMinimoNs): la conexión no se queda sin datos.
    for (const std::int64_t retardo : {5 * kS, 15 * kS, 30 * kS})
        for (const std::int64_t claveTarda : {50 * kMs, 200 * kMs}) {
            Banco m(retardo);
            m.hasta(retardo + 20 * kS);
            const std::int64_t t0 = m.ahora;
            m.r.tapar(t0);
            m.claveExtra = t0 + Retardo<int>::kMargenNs + claveTarda;
            m.hasta(t0 - kInicio + Retardo<int>::kTapadoMinimoNs);
            m.r.destapar(m.ahora);
            m.claveExtra = m.ahora + claveTarda;
            m.hasta(m.ahora - kInicio + retardo + 10 * kS);
            CHECK(m.hueco(true) < 1300 * kMs && m.hueco(false) < 1300 * kMs, "destapar enseguida no deja un hueco largo");
            CHECK(!m.salioDe(t0 - retardo, t0) && m.siempreParaAdelante(), "y lo retenido no sale");
        }

    // Tapado antes de juntar el retardo.
    Banco c(20 * kS);
    c.hasta(5 * kS);
    c.r.tapar(c.ahora);
    c.hasta(12 * kS);
    CHECK(!c.salioDe(kInicio + 2100 * kMs, kInicio + 5 * kS), "tapado mientras juntaba");
    CHECK(c.siempreParaAdelante(), "sin saltos para atrás");

    // Una radio: solo audio.
    Banco a(5 * kS, false);
    a.hasta(30 * kS);
    CHECK(a.r.retardoAhora() >= 5 * kS && a.r.retardoAhora() < 6 * kS && a.siempreParaAdelante(), "solo audio");
    CHECK(a.hueco(false) <= 21 * kMs, "sin huecos");
}
} // namespace

int main() {
    enRegimen();
    tapar();
    bordes();
    std::printf(fallos == 0 ? "todo bien\n" : "%d fallos\n", fallos);
    return fallos == 0 ? 0 : 1;
}
