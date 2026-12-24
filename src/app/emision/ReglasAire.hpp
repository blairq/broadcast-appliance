// ============================================================================
// src/app/emision/ReglasAire.hpp — lo que un oficio pone como condición sobre lo que sale
//
//   LA PLACA CON DUEÑO. Una sesión reservada, un cuarto intermedio o una clase tapada ponen la
//     placa y dicen por qué. Mientras sea suya, nadie más la saca, la cambia ni le devuelve el
//     sonido (la ventana «Salir en vivo», los botones, el asistente): se les contesta el motivo.
//     Tapar MÁS (el negro) se puede siempre. Si además calla, tampoco empieza nada que salga
//     sin ella (la señal limpia, una cámara grabada aparte); y si es reservada, no se graba.
//   LO QUE FALTA PARA SALIR, Y PARA GRABAR. Un texto para cada cosa: mientras no esté vacío, no
//     empieza ninguna transmisión (o grabación), se pida desde donde se pida. Con algo ya
//     saliendo (o grabándose) no se vuelve a preguntar.
//   LO QUE QUEDA DEBAJO. Si un oficio tapa encima de otra placa (la de espera «Ya empezamos»,
//     que no es de nadie, u otra con dueño), al destapar vuelve la de abajo, con su texto y su
//     sonido: no se apaga. Si no, destapar durante la espera dejaba ver y oír la sala antes
//     de empezar de verdad.
//
// No se guarda: tras un corte de luz la placa vuelve puesta y sin dueño (el oficio la vuelve a
// tomar si le corresponde; si no, que alguien la pueda sacar), y lo que salía se retoma.
//
// Uno por AppRuntime. Seguro entre hilos (lo escribe la interfaz, lo lee el dueño del motor). Sin Qt.
// ============================================================================
#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace ba::app::salidas {

class ReglasAire {
   public:
    struct Dueno {
        std::string quien;  ///< quién la tapó ("" = nadie en particular)
        std::string porque; ///< lo que se le contesta a los demás, ya traducido
        bool calla = false;     ///< tapa también el sonido: no empieza nada que salga sin la placa
        bool reservada = false; ///< de lo que pasa no queda nada: tampoco la grabación con la placa
    };

    /// Por qué `quien` no puede tocar la placa de `salida` ("" = puede).
    std::string placaTomada(const std::string& salida, const std::string& quien) const {
        const std::lock_guard<std::mutex> l(mu_);
        const auto it = duenos_.find(salida);
        return it == duenos_.end() || it->second.quien == quien ? std::string() : it->second.porque;
    }
    Dueno duenoDePlaca(const std::string& salida) const {
        const std::lock_guard<std::mutex> l(mu_);
        const auto it = duenos_.find(salida);
        return it == duenos_.end() ? Dueno{} : it->second;
    }
    /// Desde ahora la placa de `salida` es de `d` (sin `quien`, de nadie).
    void tomarPlaca(const std::string& salida, Dueno d) {
        const std::lock_guard<std::mutex> l(mu_);
        if (d.quien.empty())
            duenos_.erase(salida);
        else
            duenos_[salida] = std::move(d);
    }

    /// La placa que había antes de que `encima` tapara (para volver a ella al destapar).
    struct Debajo {
        std::string texto, imagen;
        bool calla = false;
        Dueno dueno;        ///< de quién era (quien "" = de nadie, la de espera)
        std::string encima; ///< quién tapó encima
    };
    /// `encima` tapa una placa que ya estaba: se recuerda la de abajo (una sola por salida; si
    /// ya hay una, queda la primera: es la que estaba antes de todo).
    void guardarDebajo(const std::string& salida, Debajo d) {
        const std::lock_guard<std::mutex> l(mu_);
        debajo_.emplace(salida, std::move(d));
    }
    /// Lo que había debajo de lo que tapó `quien` en `salida`, y lo olvida; nullopt si nada.
    std::optional<Debajo> sacarDebajo(const std::string& salida, const std::string& quien) {
        const std::lock_guard<std::mutex> l(mu_);
        const auto it = debajo_.find(salida);
        if (it == debajo_.end() || it->second.encima != quien) return std::nullopt;
        Debajo d = std::move(it->second);
        debajo_.erase(it);
        return d;
    }
    /// Se olvida lo de abajo de `salida` (la placa se sacó del todo, o se soltó).
    void olvidarDebajo(const std::string& salida) {
        const std::lock_guard<std::mutex> l(mu_);
        debajo_.erase(salida);
    }

    /// La salida de la que una nueva tiene que copiar la placa: una que tapó un oficio ("" = ninguna).
    std::string salidaTapada() const {
        const std::lock_guard<std::mutex> l(mu_);
        return duenos_.empty() ? std::string() : duenos_.begin()->first;
    }
    /// La placa sigue puesta y es de `quien`, pero ya se puede volver a guardar y a sacar lo de aparte.
    void soltarGuardado(const std::string& quien) {
        const std::lock_guard<std::mutex> l(mu_);
        for (auto& [id, d] : duenos_)
            if (d.quien == quien) d.calla = d.reservada = false;
    }

    /// Lo que falta para transmitir ("" = nada).
    void exigirParaSalir(std::string falta) {
        const std::lock_guard<std::mutex> l(mu_);
        falta_ = std::move(falta);
    }
    std::string faltaParaSalir() const {
        const std::lock_guard<std::mutex> l(mu_);
        return retoma_ > 0 ? std::string() : falta_;
    }
    /// Lo que falta para grabar ("" = nada): lo mismo que para transmitir, u otra cosa.
    void exigirParaGrabar(std::string falta) {
        const std::lock_guard<std::mutex> l(mu_);
        faltaGrabar_ = std::move(falta);
    }

    // --- Por qué no puede empezar ("" = puede) ---------------------------------------------
    // Lo tapado va primero y vale también para lo que se retoma: es lo que pasa ahora en la sala.
    std::string noTransmite(bool yaTransmite) const { return yaTransmite ? std::string() : faltaParaSalir(); }
    std::string noGraba(bool yaGraba) const {
        const std::lock_guard<std::mutex> l(mu_);
        if (std::string p = tapado(&Dueno::reservada); !p.empty()) return p;
        return yaGraba || retoma_ > 0 ? std::string() : faltaGrabar_;
    }
    /// Una cámara grabada aparte: no lleva la placa.
    std::string noGrabaAparte(bool yaGraba) const {
        if (std::string p = noSaleAparte(); !p.empty()) return p;
        return noGraba(yaGraba);
    }
    /// La señal limpia, que tampoco la lleva: a un servidor es transmitir; a disco, grabar.
    std::string noLimpia(bool aServidor, bool yaTransmite, bool yaGraba) const {
        if (std::string p = noSaleAparte(); !p.empty()) return p;
        return aServidor ? noTransmite(yaTransmite) : noGraba(yaGraba);
    }

    /// Mientras vive, lo que se pide es volver a lo que ya salía (tras un corte): no se pregunta.
    class Retoma {
       public:
        explicit Retoma(ReglasAire& r) : r_(r) { sumar(1); }
        ~Retoma() { sumar(-1); }
        Retoma(const Retoma&) = delete;
        Retoma& operator=(const Retoma&) = delete;

       private:
        void sumar(int n) {
            const std::lock_guard<std::mutex> l(r_.mu_);
            r_.retoma_ += n;
        }
        ReglasAire& r_;
    };

   private:
    /// El porqué de la primera placa con esa marca, en la salida que sea. Con `mu_` tomado.
    std::string tapado(bool Dueno::*marca) const {
        for (const auto& [id, d] : duenos_)
            if (d.*marca) return d.porque;
        return {};
    }
    std::string noSaleAparte() const {
        const std::lock_guard<std::mutex> l(mu_);
        return tapado(&Dueno::calla);
    }

    mutable std::mutex mu_;
    std::map<std::string, Dueno> duenos_; ///< por id de salida
    std::map<std::string, Debajo> debajo_; ///< por id de salida
    std::string falta_, faltaGrabar_;
    int retoma_ = 0;
};

/// Pone o saca la placa de `salida` (id `id`) en `motor` con las reglas: el dueño, y lo que
/// queda debajo. `M` es el motor de la app (o uno de prueba): placa(activar, texto, imagen, ms,
/// salida, calla) → bool, estadoPlaca(salida) → json, lastError(). "" o el error.
template <class M>
std::string ponerPlaca(M& motor, ReglasAire& reglas, const std::string& id, bool activar, const std::string& texto,
                       const std::string& imagen, int ms, const std::string& salida, bool calla, const ReglasAire::Dueno& dueno) {
    if (std::string porque = reglas.placaTomada(id, dueno.quien); !porque.empty()) return porque;
    if (!activar && !dueno.quien.empty()) {
        // Destapa quien tapó encima de otra placa (la de espera): vuelve la de abajo, no se apaga.
        if (std::optional<ReglasAire::Debajo> d = reglas.sacarDebajo(id, dueno.quien)) {
            if (!motor.placa(true, d->texto, d->imagen, ms, salida, d->calla)) return motor.lastError();
            d->dueno.calla = d->calla;
            reglas.tomarPlaca(id, d->dueno);
            return {};
        }
    }
    const auto antes = motor.estadoPlaca(salida);
    const ReglasAire::Dueno duenoAntes = reglas.duenoDePlaca(id);
    if (!motor.placa(activar, texto, imagen, ms, salida, calla)) return motor.lastError();
    if (activar && !dueno.quien.empty() && antes.value("placa", false) && duenoAntes.quien != dueno.quien)
        reglas.guardarDebajo(id, {antes.value("placa_texto", std::string()), antes.value("placa_imagen", std::string()),
                                  antes.value("placa_audio", false), duenoAntes, dueno.quien});
    if (!activar) reglas.olvidarDebajo(id);
    ReglasAire::Dueno d = activar ? dueno : ReglasAire::Dueno{};
    d.calla = calla;
    reglas.tomarPlaca(id, std::move(d));
    return {};
}

} // namespace ba::app::salidas
