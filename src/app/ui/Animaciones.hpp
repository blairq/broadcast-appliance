// ============================================================================
// src/app/ui/Animaciones.hpp — qué animaciones de QML corren ahora (diagnóstico)
//
// Mientras corre UNA animación, la ventana se dibuja entera en cada refresco del monitor (60 por
// segundo o más), aunque lo animado esté en una página escondida. Eso no se nota mirando la app:
// se nota en la placa de una notebook. Esto recorre la interfaz y dice cuáles son, de qué archivo
// y si lo que animan se ve. Lo pide video_fluidez {animaciones: true}; no corre solo.
//
// Lo que NO ve: las que lanza un Behavior (Qt no dice si están corriendo).
// ============================================================================
#pragma once

#include <nlohmann/json.hpp>

namespace ba::app {

/// Por cada ventana visible: {titulo, estado, expuesta, corriendo: [{archivo, tipo, se_ve, infinita, cuantas}]}.
/// En el hilo de la interfaz.
nlohmann::json animacionesCorriendo();

} // namespace ba::app
