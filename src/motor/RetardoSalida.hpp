// ============================================================================
// src/motor/RetardoSalida.hpp — el retardo de una transmisión, entre el codificador y la red
//
//   codificador ─ intersink ─► [intersrc ─ appsink]  Retardo  [appsrc ─ intersink] ─► cada envío
//
// Lee lo codificado (el video y el audio de una Transmision) y lo vuelve a publicar con otro
// nombre, demorado: los envíos (el principal y el de respaldo) leen de ahí sin saber que hay
// un retardo, y una reconexión no lo pierde. Qué sale y cuándo lo decide Retardo.hpp.
// ============================================================================
#pragma once

#include "GstAdelantado.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace ba::motor {

class Reloj;

class RetardoSalida {
   public:
    struct Config {
        std::string video, audio; ///< de qué productores lee ("" = no hay)
        std::string nombre;       ///< con qué nombre publica (más «.v» y «.a»)
        std::int64_t retardoNs = 0;
        /// Que el codificador saque un cuadro clave ya (el corte de tapar empieza en uno).
        std::function<void()> pedirClave;
    };
    RetardoSalida(Reloj& reloj, Config cfg);
    ~RetardoSalida();
    RetardoSalida(const RetardoSalida&) = delete;
    RetardoSalida& operator=(const RetardoSalida&) = delete;

    /// "" o el error.
    std::string iniciar();
    std::string productorVideo() const;
    std::string productorAudio() const;
    /// Tira lo retenido: desde que termine el fundido sale lo de ahora, sin retardo.
    void tapar(std::int64_t fundidoNs);
    /// Vuelve a juntar el retardo; lo de ahora en adelante sale demorado.
    void destapar();
    /// Los errores del pipeline: se rearma (se pierde lo retenido).
    void tic();
    /// Lo que tarda ahora en salir lo que entra (0 = tapado o juntando).
    std::int64_t retardoNs() const;

   private:
    struct Interno;
    std::unique_ptr<Interno> i_;
};

} // namespace ba::motor
