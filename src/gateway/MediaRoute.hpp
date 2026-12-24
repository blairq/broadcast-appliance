// ============================================================================
// src/gateway/MediaRoute.hpp — A donde van (y de donde vienen) los medios de
//                              un participante
//
// Cada participante que publica medios tiene UNA sesion WebRTC durante toda su
// estadia. Lo que cambia al admitirlo es la RUTA, no la conexion:
//
//   Lobby(k)    sube -> BA.Lobby.<k> / BA.Audio.Lobby.<k> (solo lo ve el
//               operador, nunca el programa)
//               baja <- feed del OPERADOR (BA.Operator); su voz solo si
//               `talk` (conversacion privada); con `atiende`, la voz del
//               asistente que lo atiende (BA.Audio.Atendedor)
//   Program(n)  sube -> BA.Guest.<n> / BA.Audio.Guest.<n> (+ pantalla en
//               BA.GuestShare.<n>)
//               baja <- programa + retorno de audio (o los de su `salida`)
//   Backstage(k) (modo oradores, esperando turno)
//               sube -> camara a BA.Backstage.<k> si tiene lugar de preview
//               (chica, solo la vista del operador; nunca el programa)
//               baja <- programa + retorno de audio (o los de su `salida`).
//               Sin preview (k = 0) es tambien la ruta de lo que SOLO MIRA una
//               salida: una pantalla, la vista de un remoto (deSalida)
//   Escena(k)   (una pantalla de la sala que muestra una escena que no es el
//               programa, docs/funciones/PANTALLAS.md) no sube nada
//               baja <- BA.Escena.<k> + retorno de audio
//   Atencion    (un integrante que ESPERA en la sesion remota y lo atiende
//               el asistente hablando, docs/funciones/ATENCION.md)
//               sube -> solo su microfono, a BA.Audio.Atencion (la app lo pasa
//               a texto; nunca va a la mezcla ni al aire)
//               baja <- la voz del que atiende (BA.Audio.Atendedor), solo a el
//   Registro(k) (una persona que se registra hablando frente a un tótem,
//               docs/funciones/REGISTRO-TOTEM.md; k = 1..kMaxTotems)
//               sube -> su microfono, a BA.Audio.Registro.<k> (la app lo pasa
//               a texto; nunca va a la mezcla ni al aire), y su camara, a
//               BA.Registro.<k> (la app reconoce la cara; se puede mirar)
//               baja <- la voz del asistente de ese canal (BA.Audio.RegistroVoz.<k>),
//               solo a esa conexion; con `talk`, mezclada con la voz de quien la
//               atiende por web (RegistroAtiende con talk del mismo canal)
//   RegistroAtiende(k) (una persona que atiende el registro desde la web, la
//               pagina /registro-atiende/; k = el canal de la conversacion que
//               mira, 0 = ninguna)
//               sube -> su microfono: solo con `talk` (la esta atendiendo), y
//               solo a la bajada de ese tótem (nunca a la mezcla, ni a la app)
//               baja <- la camara del tótem del canal k y lo que se oye ahi: la
//               voz de la persona y la del asistente, mezcladas
//   None        nada (desconectado / sin lugar)
//
// La SALIDA (docs/planes/PLAN-SALIDAS.md): el aparato tiene N salidas y lo que
// baja con Program o Backstage es la de `salida`: "" = la por omision (BA.Program
// + BA.Audio.ContentForReturn, como siempre); si no, BA.Salida.<id> +
// BA.Audio.Salida.<id> (ipc/CanalesSalida.hpp). Una salida que no existe (o que
// todavia no llego de la app) baja como la por omision: ver SalidasConocidas.
//
// Asi un invitado del lobby solo ve al operador (nunca a los demas del lobby
// ni al programa, donde aparecen los de adentro), y admitirlo es instantaneo.
// ============================================================================
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "ipc/CanalesRegistro.hpp"
#include "ipc/LugaresSala.hpp"

namespace ba::gateway {

/// El tope de invitados en el programa. El cupo se cambia en caliente hasta acá:
/// el gateway crea los canales de un lugar cuando el cupo lo alcanza
/// (MediaPump::ampliar) y las sesiones WebRTC del pool son livianas hasta que
/// alguien se conecta, así que no hace falta reiniciar la sala.
using ::ba::ipc::kMaxInvitados; // un solo número para los dos procesos (ipc/LugaresSala)
/// Las conversaciones de registro a la vez (canales de audio 1..kMaxTotems, ruta
/// Registro). Son voces que la app pasa a texto y voces sintetizadas que contestan: cada
/// una cuesta un oído y una voz en la app, por eso un tope chico y fijo, el MISMO para los dos
/// procesos (ipc/CanalesRegistro.hpp).
inline constexpr int kMaxTotems = ba::ipc::kCanalesRegistro;
/// Quienes atienden el registro por web con medios a la vez (cada una mira, escucha y le
/// habla a un tótem por su propia sesión WebRTC del pool).
inline constexpr int kMaxAtiendenRegistro = 4;

struct MediaRoute {
    /// Backstage: admitido en modo oradores, esperando su turno: RECIBE el
    /// programa pero lo que manda no va a ningun lado (ni al programa).
    /// Remoto: un integrante remoto con la palabra (docs/funciones/SESION-REMOTA.md R3): lo que
    /// manda va a BA.Audio.Remoto.<n> / BA.Remoto.<n>; no recibe nada por acá (el
    /// programa lo ve en su página).
    /// Escena: una pantalla que muestra la escena del canal `index` (BA.Escena.<k>,
    /// 0..) en vez del programa; no sube nada.
    /// Atencion: el integrante que espera en la sesión remota, atendido hablando. Un
    /// solo canal (la voz del que atiende es una sola: de a uno, ver sala::Turnos).
    /// Registro: una persona que se registra hablando frente a un tótem, por el canal
    /// `index` (1..kMaxTotems): sube solo su micrófono y le baja la voz de ese canal.
    /// RegistroAtiende: quien atiende el registro desde la web, mirando el canal `index`
    /// (0 = ninguno); con `talk`, la está atendiendo y su voz baja a ese tótem.
    enum class Kind : uint8_t { None, Program, Lobby, Backstage, Remoto, Escena, Atencion, Registro, RegistroAtiende };
    Kind kind = Kind::None;
    int index = 0;     ///< slot del programa (1..guests) o del lobby (1..lobbySlots)
    bool talk = false; ///< el operador le habla (le llega su voz; adentro, mezclada con el retorno: IFB)
    /// Lobby: lo atiende el asistente HABLANDO (docs/funciones/ATENCION.md). Su voz sube a
    /// BA.Audio.Lobby.<k> (la app la pasa a texto) y le baja la voz del que atiende
    /// (BA.Audio.Atendedor), no la del operador. Si el operador además le habla (`talk`),
    /// gana el operador: dos voces en el mismo track se pisan.
    bool atiende = false;
    /// Program y Backstage: de qué salida baja lo que recibe ("" = la por omisión). En
    /// las demás rutas no se usa (una Escena es siempre una escena, con el sonido de la
    /// por omisión).
    std::string salida{};
    /// Se le pidió apagar la cámara («mute-cam»): lo que manda de su cámara no va a ningún lado,
    /// obedezca o no su navegador. Si no, con una pestaña trabada o un navegador tocado, la
    /// imagen de quien no se puede mostrar seguía saliendo.
    bool sinCamara = false;

    static MediaRoute program(int slot, bool talk = false) { return {Kind::Program, slot, talk}; }
    static MediaRoute lobby(int slot, bool talk, bool atiende = false) { return {Kind::Lobby, slot, talk, atiende}; }
    /// `preview`: lugar de preview de la fila (1..backstageSlots) -> su camara
    /// sube a BA.Backstage.<k> (chica, solo para la vista del operador); 0 = no sube.
    static MediaRoute backstage(int preview = 0, bool talk = false) { return {Kind::Backstage, preview, talk}; }
    static MediaRoute remoto(int canal) { return {Kind::Remoto, canal, false}; }
    static MediaRoute escena(int canal) { return {Kind::Escena, canal, false}; }
    /// Solo mira la salida `id` ("" = la por omisión): una pantalla o la vista de un
    /// remoto. Es la fila sin preview (no sube nada) con otra salida.
    static MediaRoute deSalida(const std::string& id, bool talk = false) {
        MediaRoute r = backstage(0, talk);
        r.salida = id;
        return r;
    }
    static MediaRoute atencion() { return {Kind::Atencion, 0, false}; }
    static MediaRoute registro(int canal) { return {Kind::Registro, canal, false}; }
    static MediaRoute registroAtiende(int canal, bool habla) { return {Kind::RegistroAtiende, canal, habla}; }
    /// Le llega la voz del que atiende (BA.Audio.Atendedor): el del lobby con `atiende`
    /// (si el operador no le está hablando: gana el operador) y el de la sesión remota
    /// atendido hablando. Una sola regla para MediaPump y los tests.
    bool oyeAlAtendedor() const { return kind == Kind::Atencion || (kind == Kind::Lobby && atiende && !talk); }
    /// Le llega la voz del asistente del registro del canal `k` (BA.Audio.RegistroVoz.<k>):
    /// solo la conexión que tiene ese canal.
    bool oyeVozRegistro(int k) const { return kind == Kind::Registro && index == k && k >= 1 && k <= kMaxTotems; }
    /// Mira y escucha la conversación del canal de registro `k` desde la web (la cámara del
    /// tótem, la voz de la persona y la del asistente).
    bool miraRegistro(int k) const { return kind == Kind::RegistroAtiende && index == k && k >= 1 && k <= kMaxTotems; }
    /// Además la atiende: su micrófono baja SOLO al tótem del canal `k`.
    bool hablaARegistro(int k) const { return miraRegistro(k) && talk; }
    /// Recibe la salida `id` entera, imagen y sonido ("" = la por omisión): el invitado
    /// del programa, la fila, una pantalla, la vista de un remoto.
    bool miraSalida(const std::string& id) const {
        return (kind == Kind::Program || kind == Kind::Backstage) && salida == id;
    }
    /// Conversa con el estudio (el invitado del programa, con su mix-minus): lo que le baja
    /// no se demora para alinear labios, gana la latencia (T4). Los demás que miran (la
    /// fila, una pantalla, un espectador, la consola) reciben el video a la hora de su
    /// audio (Labios.hpp, F2-11).
    bool conversa() const { return kind == Kind::Program; }
    /// Le llega el audio de retorno de la salida `id`: los que la miran, y las pantallas
    /// de escena el de la por omisión (como siempre).
    bool oyeSalida(const std::string& id) const { return miraSalida(id) || (kind == Kind::Escena && id.empty()); }
    bool operator==(const MediaRoute& o) const {
        return kind == o.kind && index == o.index && talk == o.talk && atiende == o.atiende && salida == o.salida &&
               sinCamara == o.sinCamara;
    }
    bool operator!=(const MediaRoute& o) const { return !(*this == o); }
};

/// Las salidas que hay, según la app (POST /api/v1/salidas). Decide de qué salida
/// baja de verdad lo que pide una ruta: la pedida si existe y no es la por omisión;
/// si no, "" (BA.Program). Así una pantalla que pidió una salida que se borró (o que la
/// app todavía no avisó) ve el programa en vez de nada, y vuelve sola a la suya cuando
/// aparece: la ruta pedida se guarda aparte (MediaPump).
struct SalidasConocidas {
    std::string porOmision;
    std::vector<std::string> ids; ///< todas, la por omisión incluida

    std::string vigente(const std::string& pedida) const {
        if (pedida.empty() || pedida == porOmision) return {};
        return std::find(ids.begin(), ids.end(), pedida) != ids.end() ? pedida : std::string();
    }
    MediaRoute vigente(MediaRoute r) const {
        r.salida = vigente(r.salida);
        return r;
    }
};

} // namespace ba::gateway
