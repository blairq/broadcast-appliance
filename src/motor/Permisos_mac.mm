// ============================================================================
// src/motor/Permisos_mac.mm — ver Permisos.hpp
// ============================================================================
#include "Permisos.hpp"

#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>

#include <atomic>
#include <chrono>
#include <cstdint>

namespace ba::motor {

namespace {
enum Estado { NoSeSabe, Pedido, Contestado };
// Sin destructor: los mira el hilo del Vigía mientras el proceso sale.
std::atomic<int> g_estado[2] = {NoSeSabe, NoSeSabe};
std::atomic<std::int64_t> g_miradoMs[2] = {0, 0};
} // namespace

bool permisoContestado(Permiso p) {
    const int cual = p == Permiso::Camara ? 1 : 0;
    std::atomic<int>& estado = g_estado[cual];
    if (estado.load() == Contestado) return true;
    // Pedido: la respuesta avisa sola. Al sistema se le vuelve a preguntar, por las dudas, cada 5 s.
    const std::int64_t ahora =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (estado.load() == Pedido && ahora - g_miradoMs[cual].load() < 5000) return false;
    g_miradoMs[cual] = ahora;
    @autoreleasepool {
        AVMediaType tipo = p == Permiso::Camara ? AVMediaTypeVideo : AVMediaTypeAudio;
        NSString* clave = p == Permiso::Camara ? @"NSCameraUsageDescription" : @"NSMicrophoneUsageDescription";
        // Sin la explicación de uso (un test suelto), pedirlo mata al proceso: ahí no hay qué esperar.
        if ([AVCaptureDevice authorizationStatusForMediaType:tipo] != AVAuthorizationStatusNotDetermined ||
            [[NSBundle mainBundle] objectForInfoDictionaryKey:clave] == nil) {
            estado.store(Contestado);
            return true;
        }
        int nadie = NoSeSabe;
        if (estado.compare_exchange_strong(nadie, Pedido)) {
            std::atomic<int>* e = &estado;
            // Contesta en otro hilo, cuando la persona elige (o enseguida, si no hay a quién preguntarle).
            [AVCaptureDevice requestAccessForMediaType:tipo completionHandler:^(BOOL) { e->store(Contestado); }];
        }
    }
    return estado.load() == Contestado;
}

bool permisoPendiente(Permiso p) { return g_estado[p == Permiso::Camara ? 1 : 0].load() == Pedido; }

} // namespace ba::motor
