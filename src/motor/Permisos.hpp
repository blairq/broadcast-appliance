// ============================================================================
// src/motor/Permisos.hpp — el permiso de macOS para el micrófono y la cámara
//
// Mientras nadie contesta el aviso de macOS, abrir el micrófono (o solo enumerar
// las placas: GStreamer las abre para preguntarles) deja trabado al hilo que lo
// pide, sin límite. Con el aviso a la vista, el programa se colgaba al elegir una
// plantilla y al salir (24/12). Entonces: se pide el permiso sin esperar y nada
// toca el dispositivo hasta que la persona contesta, que sí o que no.
// ============================================================================
#pragma once

namespace ba::motor {

enum class Permiso { Microfono, Camara };

#if defined(__APPLE__)
/// ¿Ya contestó la persona (que sí o que no)? Si no, lo pide (una vez) y vuelve enseguida.
bool permisoContestado(Permiso p);
/// ¿Está pedido y sin contestar? Solo mira lo que ya se sabe: no le pregunta nada al sistema.
bool permisoPendiente(Permiso p);
#else
inline bool permisoContestado(Permiso) { return true; }
inline bool permisoPendiente(Permiso) { return false; }
#endif

} // namespace ba::motor
