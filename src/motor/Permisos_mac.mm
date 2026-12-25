// ============================================================================
// src/motor/Permisos_mac.mm — ver Permisos.hpp
// ============================================================================
#include "Permisos.hpp"

#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>

#include <atomic>

namespace ba::motor {

namespace {
enum Estado { NoSeSabe, Pedido, Contestado };
// Sin destructor: los mira el hilo del Vigía mientras el proceso sale.
std::atomic<int> g_estado[2] = {NoSeSabe, NoSeSabe};
} // namespace

bool permisoContestado(Permiso p) {
    std::atomic<int>& estado = g_estado[p == Permiso::Camara ? 1 : 0];
    if (estado.load() == Contestado) return true;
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
