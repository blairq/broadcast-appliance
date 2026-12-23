// ============================================================================
// src/core/programa/Programa.hpp — cómo se llama esta versión y con qué ventana abre
//
// El mismo programa sale en varias versiones (la completa, la de los maestros…): lo que
// cambia lo dice un version.json al compilar (cmake/BaVersion.cmake). El resto del código
// pregunta acá y no escribe el nombre a mano.
//
// LOS TEXTOS. En el código y en los catálogos de idiomas el programa se llama siempre
// «Broadcast Appliance»: ba::i18n::traducir cambia ese nombre por el de la versión al
// entregar el texto. Así una versión nueva no toca los textos ni sus traducciones.
// ============================================================================
#pragma once

#include <string>

namespace ba::programa {

/// El nombre de fábrica, el que está escrito en los textos.
inline constexpr const char* kNombreDeFabrica = "Broadcast Appliance";

const char* id();            ///< «completa», «clases»
const char* nombre();        ///< el que se ve
const char* identificador(); ///< io.github.…
const char* repositorio();   ///< dueño/nombre en GitHub
const char* interfaz();      ///< qrc:/qml/… de la ventana principal
const char* asistente();     ///< el motor con el que el asistente se prende solo, o vacío

/// ¿Es la completa? La que ya estaba instalada: sus nombres en el sistema no cambian.
bool esLaCompleta();
/// `base` para la completa y «base-id» para las demás: lo que cada versión deja en la máquina
/// (el inicio con el sistema, la copia temporal) no se pisa con lo de otra.
std::string propio(const std::string& base);

/// Cambia el nombre de fábrica por `nombre` en un texto ya traducido.
std::string conNombre(std::string texto, const std::string& nombre);
std::string conNombre(std::string texto);

} // namespace ba::programa
