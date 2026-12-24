// ============================================================================
// src/app/emision/ReglasAire.hpp — lo que un oficio pone como condición sobre lo que sale
//
//   LA PLACA CON DUEÑO. Una sesión reservada, un cuarto intermedio o una clase tapada ponen la
//     placa y dicen por qué. Mientras sea suya, nadie más la saca, la cambia ni le devuelve el
//     sonido (la ventana «Salir en vivo», los botones, el asistente): se les contesta el motivo.
//     Tapar MÁS (el negro) se puede siempre.
//   LO QUE FALTA PARA SALIR. Un texto: mientras no esté vacío, no empieza ninguna transmisión,
//     se pida desde donde se pida. Con algo ya saliendo no se vuelve a preguntar.
//
// No se guarda: tras un corte de luz la placa vuelve puesta y sin dueño (el oficio la vuelve a
// tomar si le corresponde; si no, que alguien la pueda sacar), y lo que salía se retoma.
//
// Uno por AppRuntime. Seguro entre hilos (lo escribe la interfaz, lo lee el dueño del motor). Sin Qt.
// ============================================================================
#pragma once

#include <map>
#include <mutex>
#include <string>
#include <utility>

namespace ba::app::salidas {

class ReglasAire {
   public:
    struct Dueno {
        std::string quien;  ///< quién la tapó ("" = nadie en particular)
        std::string porque; ///< lo que se le contesta a los demás, ya traducido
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

    /// Lo que falta para transmitir ("" = nada).
    void exigirParaSalir(std::string falta) {
        const std::lock_guard<std::mutex> l(mu_);
        falta_ = std::move(falta);
    }
    std::string faltaParaSalir() const {
        const std::lock_guard<std::mutex> l(mu_);
        return retoma_ > 0 ? std::string() : falta_;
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
    mutable std::mutex mu_;
    std::map<std::string, Dueno> duenos_; ///< por id de salida
    std::string falta_;
    int retoma_ = 0;
};

} // namespace ba::app::salidas
