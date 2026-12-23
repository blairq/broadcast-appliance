// ============================================================================
// src/core/platform/SrtYFork.hpp — abrir procesos con SRT andando, en una Mac
//
// libsrt registra una limpieza para el hijo de cada fork() (pthread_atfork →
// CUDT::cleanupAtFork): cierra ahí sus conexiones y para eso toma sus candados. Si al
// momento del fork() uno lo tenía otro hilo, en el hijo no lo suelta nadie: el hijo queda
// colgado antes del exec, y quien lo abrió (QProcess, GSubprocess), esperándolo. Medido en
// una M1 con dos SRT andando: cerca de 1 de cada 10 procesos no arrancaba.
//
// Esa limpieza no hace falta acá: todos nuestros hijos hacen exec enseguida, y los sockets
// de SRT se cierran solos con él (FD_CLOEXEC). Se le anula el registro a libsrt al cargarse.
// ============================================================================
#pragma once

namespace ba::platform {

#if defined(__APPLE__)
/// Desde que se la llama, la libsrt que se cargue no registra su limpieza. Va antes de
/// gst_init (que carga el plugin de SRT); llamarla de nuevo no hace nada.
void srtSinLimpiezaAlFork();
/// Si ya se le anuló a una libsrt (para los tests).
bool srtSinLimpieza();
#else
inline void srtSinLimpiezaAlFork() {}
inline bool srtSinLimpieza() { return false; }
#endif

} // namespace ba::platform
