// ============================================================================
// src/motor/Cuidado.hpp — el programa de una salida con las caras tapadas
//
//   intersrc video:programa ! (a NV12) ! baocultar ! intersink video:programa:cuidado
//
// Es OTRO productor: el programa de siempre queda limpio, y cada consumidor elige cuál lee (la
// transmisión, este; la grabación, el que diga la configuración). Por eso «tapar en YouTube y
// dejar limpia la grabación» no cuesta nada más.
//
// UNA FALLA NO DEJA PASAR LA IMAGEN: baocultar tapa entero lo que no se pudo mirar, y si se cae
// este pipeline, el que lo lee se queda sin cuadros (nunca con los del programa limpio) hasta que
// se rearme solo.
//
// Hilos: lo crea y lo toca el del motor (con su candado). `foto` se lee con el candado del motor.
// ============================================================================
#pragma once

#include <gst/gst.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>

namespace ba::motor {

class Reloj;

class Cuidado {
   public:
    /// `fuente`: el productor que lee («video:programa»).
    Cuidado(Reloj& reloj, std::string fuente);
    ~Cuidado();
    Cuidado(const Cuidado&) = delete;
    Cuidado& operator=(const Cuidado&) = delete;

    /// {tapar, estilo («pixelar» | «color»), color, detalle, confianza, sostener_ms, margen, demora_ms,
    /// modelos y detector (las pruebas)}.
    /// Andando: `tapar` rige desde el primer cuadro que todavía no salió.
    void poner(const nlohmann::json& ajustes);
    /// Dónde no se tapa y qué hay encima de eso (ver baocultar: «libres» y «tapadas»).
    void zonas(const std::string& libres, const std::string& tapadas);
    bool mismas(const std::string& libres, const std::string& tapadas) const { return libres == libres_ && tapadas == tapadas_; }
    /// Los mensajes del pipeline, y rearmarlo si se cayó.
    void tic();

    std::string productor() const { return fuente_ + ":cuidado"; }
    /// Lo que suma a la latencia de lo que lee.
    std::int64_t demoraNs() const { return demoraNs_; }
    /// {estado: «apagado» | «tapando» | «entero» | «caido», caras, ms, motivo, tapar, …}.
    nlohmann::json foto() const;
    const std::string& error() const { return error_; }

   private:
    void armar();
    void desarmar();
    void aplicar();

    Reloj& reloj_;
    std::string fuente_, libres_, tapadas_, error_;
    nlohmann::json ajustes_ = nlohmann::json::object(), ultimo_ = nlohmann::json::object();
    std::int64_t demoraNs_ = 0, reintentoNs_ = 0;
    int intentos_ = 0;
    GstElement* pipeline_ = nullptr;
    GstElement* filtro_ = nullptr;
};

} // namespace ba::motor
