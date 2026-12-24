// ============================================================================
// src/motor/Retardo.hpp — el retardo de una transmisión: qué sale y cuándo
//
// Lo que se transmite sale unos segundos después de pasar, y lo que todavía no salió se
// puede tirar (una clave en la pantalla, el mapa que mira quien juega en contra). La
// grabación y las vistas no pasan por acá: van con lo de ahora.
//
// Trabaja con lo YA codificado (nada se vuelve a codificar), en dos carriles: video y audio.
//
//   AL EMPEZAR no hay nada guardado para mandar. En vez de dejar la conexión muda, el primer
//     tramo entre dos cuadros clave sale en el momento y se repite hasta juntar el retardo.
//     Por eso el retardo real es un número entero de esos tramos (el pedido, o un poco más).
//   TAPAR (el negro de seguridad) tira lo retenido y sigue sin retardo desde el primer cuadro
//     clave de lo tapado: quien mira pasa de lo último que vio al negro, y lo del medio no
//     sale nunca.
//   DESTAPAR vuelve a juntar el retardo repitiendo lo último tapado (un negro mudo). Para eso
//     tiene que haber algo tapado que repetir: quien lo usa no destapa antes de kTapadoMinimoNs.
//
// La hora que lleva cada cuadro al salir es la suya más lo que se lo demoró: para lo que
// sigue (el muxer, la red) es una señal en vivo como cualquiera, sin saltos para atrás.
//
// Puro: la hora la pasa quien llama y `T` es lo que lleva cada cuadro (motor/RetardoSalida.cpp
// pone un GstSample), así se prueba sin GStreamer ni esperar (tests/test_retardo.cpp).
// ============================================================================
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace ba::motor {

template <class T>
class Retardo {
   public:
    /// `ts`: la hora del contenido; `llego`: cuándo entró. Los dos en la hora del estudio (ns).
    struct Cuadro {
        T dato;
        bool video = true;
        bool clave = false; ///< se decodifica solo (en el audio no se mira)
        std::int64_t ts = 0, dur = 0, llego = 0;
    };
    /// Un cuadro que ya tiene que salir, con lo que se le suma a su hora.
    struct Sale {
        Cuadro cuadro;
        std::int64_t corre = 0;
    };

    /// Lo último que entra puede haberse compuesto justo antes de tapar o de destapar: ese
    /// rato de más no sale.
    static constexpr std::int64_t kMargenNs = 400'000'000;
    /// Tapado, lo que entra sale recién después de esto: si el aviso de destapar llega un poco
    /// tarde (lo lleva otro proceso), lo que ya se destapó todavía está acá y se tira.
    static constexpr std::int64_t kResguardoNs = 500'000'000;
    /// Menos que esto no se repite: sería un tartamudeo.
    static constexpr std::int64_t kTramoMinimoNs = 300'000'000;
    static constexpr std::int64_t kTramoMaximoNs = 12'000'000'000;
    /// Cuánto hay que dejarlo tapado (desde que terminó el fundido) para que al destapar haya un
    /// tramo que repetir: los dos márgenes, el tramo más corto y lo que tardan el cuadro clave en
    /// llegar y el codificador. Antes de eso la conexión se queda sin datos todo el retardo.
    static constexpr std::int64_t kTapadoMinimoNs = 2 * kMargenNs + kResguardoNs + kTramoMinimoNs + 600'000'000;

    /// `hayVideo`: sin video (una radio) no hay cuadros clave y cada cuadro de audio sirve.
    Retardo(std::int64_t retardoNs, bool hayVideo) : retardo_(retardoNs), hayVideo_(hayVideo) {}

    void entra(Cuadro c) {
        const bool guia = c.video == hayVideo_; // el carril que marca los tramos
        const bool clave = guia && (c.clave || !hayVideo_);
        if (modo_ == Modo::Juntando) {
            if (clave && c.ts >= destapado_) {
                empezarARetener(c.ts);
            } else {
                return; // lo de después de destapar todavía no puede salir
            }
        }
        if (modo_ == Modo::Vivo) {
            if (c.ts < desde_) return;                 // lo de antes de tapar
            if (!arranco_ && !clave) return;           // se empieza en un cuadro clave
            if (!arranco_ && guia) arranco_ = true, inicio_ = c.ts;
            if (c.ts < inicio_) return;
            if (clave && !tapado_ && c.ts - inicio_ >= kTramoMinimoNs) {
                cerrarTramo(c.ts);
                empezarARetener(c.ts);
            } else {
                if (clave && tapado_ && c.ts > inicio_) cerrarTramo(c.ts);
                recordar(c);
                poner(c, tapado_ ? kResguardoNs : 0);
                return;
            }
        }
        // Reteniendo. Lo del audio que es de antes del corte sale sin demora, y es parte
        // de lo que se está repitiendo.
        if (c.ts < corte_) {
            if (guia || c.ts < tramoDesde_ || c.ts >= tramoDesde_ + tramoLargo_) return;
            if (tramoEsElDeAhora_) poner(c, 0);
            for (std::int64_t n = 0; n < vueltas_; ++n) poner(c, primera_ + n * tramoLargo_);
            return;
        }
        poner(c, corre_);
    }

    /// Tira lo retenido. Lo que entre con hora desde `ahora` más el margen (y `fundidoNs`, lo
    /// que tarda en taparse) sale sin retardo.
    void tapar(std::int64_t ahora, std::int64_t fundidoNs = 0) {
        if (tapado_) return;
        for (auto& carril : cola_) tirados_ += carril.size(), carril.clear();
        modo_ = Modo::Vivo;
        tapado_ = true, arranco_ = false;
        desde_ = ahora + fundidoNs + kMargenNs;
        corre_ = 0;
        olvidar();
    }

    /// Vuelve a retener: lo de desde `ahora` sale con el retardo entero, y hasta entonces se
    /// repite lo último tapado.
    void destapar(std::int64_t ahora) {
        if (!tapado_) return;
        tapado_ = false;
        modo_ = Modo::Juntando;
        destapado_ = ahora;
        // Lo que alcanza a verse ya destapado no se repite.
        const std::int64_t seguro = ahora - kMargenNs - kResguardoNs;
        if (arranco_) cerrarTramo(std::min(seguro, ultimoGuia_ + durGuia_));
        for (auto& carril : cola_) carril.clear();
        primera_ = salidoGuia_ > 0 ? salidoGuia_ + durGuia_ - tramoDesde_ : 0;
        vueltas_ = 0;
    }

    /// Lo que ya tiene que salir a esta hora, en orden.
    std::vector<Sale> toca(std::int64_t ahora) {
        if (modo_ == Modo::Juntando && tramoLargo_ > 0)
            // Todavía no se sabe cuántas vueltas: se pone de a una.
            while (primera_ + vueltas_ * tramoLargo_ + tramoDesde_ + demora_ <= ahora) ponerVuelta();
        std::vector<Sale> out;
        for (;;) {
            auto* a = &cola_[0];
            if (a->empty() || (!cola_[1].empty() && cola_[1].begin()->first < a->begin()->first)) a = &cola_[1];
            if (a->empty() || a->begin()->first > ahora) return out;
            Sale s = std::move(a->begin()->second);
            a->erase(a->begin());
            const std::int64_t hora = s.cuadro.ts + s.corre;
            std::int64_t& ultima = salido_[s.cuadro.video ? 0 : 1];
            if (hora <= ultima) continue; // dos veces lo mismo, o para atrás: no
            ultima = hora;
            if (s.cuadro.video == hayVideo_) salidoGuia_ = hora;
            out.push_back(std::move(s));
        }
    }

    /// Cuándo hay que volver a llamar a `toca`, si no entra nada antes.
    std::optional<std::int64_t> proximo() const {
        std::optional<std::int64_t> p;
        for (const auto& carril : cola_)
            if (!carril.empty() && (!p || carril.begin()->first < *p)) p = carril.begin()->first;
        if (modo_ == Modo::Juntando && tramoLargo_ > 0) {
            const std::int64_t v = primera_ + vueltas_ * tramoLargo_ + tramoDesde_ + demora_;
            if (!p || v < *p) p = v;
        }
        return p;
    }

    /// Lo que tarda ahora en salir lo que entra (0 = tapado, o juntando el primer tramo).
    std::int64_t retardoAhora() const { return modo_ == Modo::Reteniendo ? corre_ : 0; }
    bool tapado() const { return tapado_; }
    std::uint64_t tirados() const { return tirados_; }

   private:
    enum class Modo {
        Vivo,      ///< sale lo que entra (tapado, o el primer tramo)
        Juntando,  ///< destapado: se repite el tramo hasta el próximo cuadro clave
        Reteniendo ///< todo sale `corre_` después
    };

    void poner(const Cuadro& c, std::int64_t corre) {
        cola_[c.video ? 0 : 1].emplace(c.llego + corre, Sale{c, corre});
    }
    void recordar(const Cuadro& c) {
        if (c.video == hayVideo_) {
            durGuia_ = c.dur > 0 ? c.dur : ultimoGuia_ > 0 && c.ts > ultimoGuia_ ? c.ts - ultimoGuia_ : 1'000'000;
            ultimoGuia_ = c.ts, demora_ = c.llego - c.ts;
        }
        // Sin cuadros clave a la vista, lo guardado para repetir no crece para siempre.
        if (c.ts - inicio_ < kTramoMaximoNs) ahora_.push_back(c);
    }
    void olvidar() {
        ahora_.clear(), tramo_.clear();
        tramoDesde_ = tramoLargo_ = 0;
        vueltas_ = 0;
    }
    /// Lo juntado desde el último cuadro clave hasta `hasta` pasa a ser el tramo que se repite
    /// (si alcanza para uno; si no, sigue el de antes).
    void cerrarTramo(std::int64_t hasta) {
        if (hasta - inicio_ >= kTramoMinimoNs) {
            tramo_.clear();
            std::copy_if(ahora_.begin(), ahora_.end(), std::back_inserter(tramo_), [&](const Cuadro& c) { return c.ts < hasta; });
            tramoDesde_ = inicio_, tramoLargo_ = std::min(hasta - inicio_, kTramoMaximoNs);
        }
        std::erase_if(ahora_, [&](const Cuadro& c) { return c.ts < hasta; });
        inicio_ = hasta;
    }
    void ponerVuelta() {
        for (const Cuadro& c : tramo_) poner(c, primera_ + vueltas_ * tramoLargo_);
        ++vueltas_;
    }
    /// Desde el cuadro clave `ts` todo se retiene: se completan las vueltas que faltan para que
    /// salga, por lo menos, `retardo_` después.
    void empezarARetener(std::int64_t ts) {
        corte_ = ts;
        tramoEsElDeAhora_ = modo_ == Modo::Vivo;
        if (tramoEsElDeAhora_) primera_ = ts - tramoDesde_, vueltas_ = 0; // la primera vuelta, después de la original
        modo_ = Modo::Reteniendo;
        if (tramoLargo_ <= 0) {
            corre_ = retardo_; // nada para repetir (se destapó enseguida): queda un hueco
            return;
        }
        while (primera_ + vueltas_ * tramoLargo_ + tramoDesde_ < ts + retardo_) ponerVuelta();
        corre_ = primera_ + vueltas_ * tramoLargo_ + tramoDesde_ - ts;
        ahora_.clear(), tramo_.clear();
    }

    std::int64_t retardo_;
    bool hayVideo_;
    Modo modo_ = Modo::Vivo;
    bool tapado_ = false, arranco_ = false, tramoEsElDeAhora_ = true;
    std::int64_t desde_ = INT64_MIN, destapado_ = 0; ///< desde qué hora vale lo que entra
    std::int64_t inicio_ = 0;                        ///< el último cuadro clave que salió sin retardo
    std::int64_t ultimoGuia_ = 0, durGuia_ = 0, demora_ = 0;
    std::vector<Cuadro> ahora_, tramo_; ///< lo que se va juntando, y lo que se repite
    std::int64_t tramoDesde_ = 0, tramoLargo_ = 0;
    std::int64_t primera_ = 0, vueltas_ = 0; ///< lo que se corre la primera vuelta, y cuántas van
    std::int64_t corte_ = 0, corre_ = 0;     ///< desde qué cuadro se retiene, y cuánto
    std::array<std::multimap<std::int64_t, Sale>, 2> cola_; ///< video y audio, por cuándo salen
    std::array<std::int64_t, 2> salido_{INT64_MIN, INT64_MIN};
    std::int64_t salidoGuia_ = 0;
    std::uint64_t tirados_ = 0;
};

} // namespace ba::motor
