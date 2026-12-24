// SPDX-License-Identifier: GPL-2.0-or-later
//
// Las reglas de los micrófonos de mesa (Bosch DCN), sin Qt ni equipo: a quién seguir, de dónde
// salen las personas, cómo está la conexión y qué frena el seguimiento. Las usan
// asamblea/SeguirMicrofono y asamblea/MicrofonosSala; se prueban en tests/test_microfonos.cpp.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <string>

namespace ba::app::asamblea::microfonos {

using json = nlohmann::json;

/// Un micrófono según la central: si está abierto y desde (o hasta) cuándo.
struct Mic {
    bool abierto = false;
    std::int64_t desde = 0;
};

/// Lo que hace falta para decidir a quién seguir.
struct Momento {
    std::map<std::string, Mic> mics;   ///< por banca
    std::string alAire;                ///< la banca que tiene la palabra ("" si nadie)
    bool porMicrofono = false;         ///< se la dio el seguimiento (no una persona)
    std::int64_t aManoDesde = 0;       ///< lo último que decidió una persona: lo abierto antes no cuenta
    std::set<std::string> descartadas; ///< las que se descartaron y siguen abiertas
    std::int64_t ahora = 0;
    int sostenerMs = 0; ///< cuánto tiene que llevar abierto
};

/// La banca a seguir: la última que se abrió después de la que habla y de lo último que decidió una
/// persona. "" si ninguna. Con dos abiertas no va y viene: gana la última y ahí se queda.
std::string aQuien(const Momento& m);
/// La que habla por el seguimiento ya cerró su micrófono hace `soltarMs`.
bool termino(const Momento& m, int soltarMs);

/// Lo que se sabe de lo que sale, para frenar el seguimiento.
struct Salida {
    std::string sesion;     ///< asamblea/Sesion: sin_abrir | abierta | intermedio | reservada | levantada
    bool tapada = false;    ///< con una placa o en negro
    bool enPausa = false;   ///< la agenda está en una pausa
    bool ejemplo = false;   ///< el equipo es el de ejemplo
    bool saliendo = false;  ///< se transmite o se graba
    bool probando = false;
};
/// Por qué un micrófono abierto no puede cambiar nada de lo que sale, para mostrar; "" si puede.
std::string freno(const Salida& s);

/// Las personas que ya cargó cada oficio, sin repetir: [{nombre, cargo}]. `vista` es la del operador;
/// `padron`, los anotados del evento ([{nombre}]).
json personas(const std::string& tipo, const json& vista, const json& padron);
/// La agenda del oficio está en una pausa.
bool enPausa(const std::string& tipo, const json& vista);

/// Cómo está el equipo: {estado: sin_equipo|conectando|conectado|sin_conexion, ejemplo, escucha,
/// donde, motivo}. `plugin` es su estado (asamblea/ConferenciaDcn::pluginUi).
json conexion(const std::string& plugin, const json& central, const json& config);
/// El error de la conexión en palabras de quien usa el programa.
std::string enPalabras(const std::string& motivo);

/// Qué haría ese micrófono al abrirse, para mostrarlo mientras se prueba. `hace`: {modo, rotulo, camara}.
std::string queHaria(const json& asiento, const json& hace);

/// Los micrófonos de la mesa: {asientos: [{banca, id, nombre, unidad, conectada, abierto, pide, camara,
/// posicion, probado}], sueltos: [{unidad, abierto, pide, probado}]}. `soloConMicrofono`: solo los que
/// tienen uno asignado (sin bancas cargadas aparte).
json mesa(const json& integrantes, const json& central, const std::set<int>& probados, bool soloConMicrofono);

} // namespace ba::app::asamblea::microfonos
