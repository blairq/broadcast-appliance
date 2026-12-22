// ============================================================================
// src/core/modulos/Modulos.hpp — las secciones del programa que se pueden apagar
//
// EL PROBLEMA. El programa creció hasta hacer de todo (cuentas, asistente, tótems,
// asamblea, plugins…) y todo arrancaba siempre, lo use alguien o no. En una notebook
// con la placa integrada, eso es lo que la vuelve lenta: hilos, relojes, procesos y
// páginas de cosas que ese equipo no va a usar nunca.
//
// LA IDEA. Cada sección es un MÓDULO declarado una sola vez, acá: qué páginas del riel,
// qué tarjetas del tablero y qué herramientas del MCP son suyas, de qué otros depende y
// qué arranca. El resto del programa no sabe la lista: pregunta `prendido("totems")` y,
// si no, ni crea ni arranca lo suyo. Apagado no es escondido.
//
// QUÉ NO ES UN MÓDULO: el motor, las escenas, las entradas, la mezcla, la emisión, la
// grabación, el tablero, la configuración, el registro y las salidas. Sin eso no hay
// programa, así que no hay cómo apagarlo.
//
// SE LEE UNA VEZ, al arrancar, y vale para toda la corrida: nadie tiene que contemplar que
// un módulo desaparezca con el aire andando. Lo que se cambia se guarda y queda pendiente
// hasta el próximo arranque.
//
// ES DE LA MÁQUINA (<datos>/Config/modulos.json), no del evento: lo que se apaga depende
// de lo que aguanta este equipo, y un evento nuevo no tiene que volver a prender todo.
//
// DE FÁBRICA, TODO PRENDIDO. Y ante la duda también: si el archivo falta, está roto o
// nombra algo que no existe, se prende todo y se avisa. Un archivo dañado no puede dejar
// a nadie sin una sección que necesita. El archivo guarda lo APAGADO (no lo prendido):
// un módulo que se agregue en una versión nueva aparece solo.
//
// UNA VERSIÓN MÁS CHICA (-DBA_MODULOS_EXCLUIDOS="asistente;pruebas" al configurar) deja
// módulos afuera del todo: van siempre apagados, no se pueden prender y el paquete no lleva
// lo que solo usaban ellos (cmake/BaModulos.cmake). De fábrica, ninguno.
//
// Los ids son para siempre: están en el archivo, en el MCP y en las opciones de
// compilación. No se traducen ni se renombran.
// ============================================================================
#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ba::modulos {

struct Modulo {
    const char* id;
    const char* nombre;      ///< QT_TRANSLATE_NOOP, contexto «modulos»
    const char* descripcion; ///< qué se deja de tener al apagarlo (contexto «modulos»)
    const char* arranca;     ///< qué trabajo se ahorra (contexto «modulos»)
    std::vector<std::string> dependeDe;    ///< ids: sin ellos, este no anda
    std::vector<std::string> paginas;      ///< ids del riel (ui/RielConfig)
    std::vector<std::string> tarjetas;     ///< tipos del tablero (pantallas/Tarjetas)
    std::vector<std::string> herramientas; ///< MCP: «totem_» = todas las que empiezan así; sin «_» al final, esa
};

/// Todos, en el orden en que se listan.
const std::vector<Modulo>& catalogo();
/// nullptr si no existe.
const Modulo* porId(std::string_view id);

/// De quién es cada cosa; "" si es del núcleo (que no se apaga).
std::string dePagina(std::string_view pagina);
std::string deTarjeta(std::string_view tarjeta);
std::string deHerramienta(std::string_view herramienta);

using Apagados = std::set<std::string>;

/// Los que esta versión no trae (BA_MODULOS_EXCLUIDOS, con los que dependen de ellos).
const Apagados& excluidos();
/// "a,b" → {"a", "b"} con los que dependen de ellos; lo que no existe se ignora (lo frena CMake).
Apagados deLista(std::string_view separadosPorComa);

/// Suma los que dependen de uno apagado.
Apagados normalizar(Apagados a);
/// Apaga `id` y los que dependen de él. :returns: los que se apagaron recién (vacío: ya estaba, o no existe).
std::vector<std::string> apagar(Apagados& a, std::string_view id);
/// Prende `id` y lo que necesita. :returns: los que se prendieron recién.
std::vector<std::string> prender(Apagados& a, std::string_view id);

struct Perfil {
    const char* id;
    const char* nombre;      ///< contexto «modulos»
    const char* descripcion; ///< contexto «modulos»
    Apagados apagados;
};
/// completa (de fábrica), conferencia, asamblea, switcher.
const std::vector<Perfil>& perfiles();
const Perfil* perfilPorId(std::string_view id);
/// El perfil que coincide exacto con lo apagado, o «a_medida».
std::string perfilDe(const Apagados& a);

/// Lo que dice el archivo. Ausente: todo prendido, sin aviso. Roto o con un id
/// desconocido: todo prendido y el porqué en `aviso` (traducido).
/// Entiende {"apagados": [...]} y, escrito a mano, {"perfil": "switcher"} solo.
Apagados leer(const std::filesystem::path& archivo, std::string* aviso = nullptr);
bool guardar(const std::filesystem::path& archivo, const Apagados& a);

// --- Los de este proceso ---------------------------------------------------------

/// Lee el archivo y fija lo apagado para toda la corrida. Se llama una vez, antes de armar
/// nada y con un solo hilo. Sin llamarla (los tests, los demás procesos), todo prendido.
/// :returns: el aviso de `leer`, para el registro.
std::string iniciar(const std::filesystem::path& archivo);
/// ¿Anda en esta corrida? Un id que no existe da true: preguntar mal no apaga nada.
bool prendido(std::string_view id);
/// Lo apagado en esta corrida.
const Apagados& apagadosAhora();
/// Lo guardado (más lo que esta versión no trae): lo que va a regir al próximo arranque. Desde cualquier hilo.
Apagados apagadosGuardados();
/// Guarda para el próximo arranque. :returns: false si no se pudo escribir.
bool ponerParaDespues(const Apagados& a);
/// Lo guardado no es lo que está andando.
bool pendienteDeReinicio();

} // namespace ba::modulos
