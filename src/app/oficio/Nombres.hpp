// SPDX-License-Identifier: GPL-2.0-or-later
// ============================================================================
// src/app/oficio/Nombres.hpp — los nombres de un acto: a quién se llama, en qué
// orden y cómo se dice
//
// Un egresado se escucha y se lee UNA vez. La lista llega de una planilla, cambia
// hasta esa mañana y la leen dos personas a la vez: quien la dice y quien la mira en
// pantalla. Por eso hay UNA sola lista, y de ella salen el rótulo, lo que lee el
// locutor, la página de las familias y el minuto de cada uno en el video.
//
// NADA SE CORRIGE SOLO. Lo que parece mal (una tilde que falta, todo en mayúsculas,
// alguien dos veces) se avisa con una propuesta, y decide una persona.
//
// VOLVER A PEGAR NO EMPIEZA DE NUEVO. Si secretaría manda otra planilla, quien ya
// estaba conserva la pronunciación, la nota, si se revisó y si ya pasó. Lo que cambia
// se puede ver antes (`comparar`).
//
// C++ puro sobre JSON, sin reloj: la hora entra en `Contexto`. Los efectos (el
// rótulo, el teleprompter) no se hacen acá: se devuelven y los hace quien llama.
// ============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ba::app::oficio::nombres {

/// Lo que pasa afuera cuando se hace una acción (ms de época; 0 = no se está haciendo).
struct Contexto {
    std::int64_t ahoraMs = 0;
    std::int64_t grabaDesdeMs = 0;
    std::int64_t transmiteDesdeMs = 0;
};

struct Resultado {
    std::string error;                              ///< "" = salió bien
    nlohmann::json efectos = nlohmann::json::array(); ///< [{que: grafico|ocultar|escena|prompter, …}]
    nlohmann::json respuesta;                       ///< lo que devuelve la acción (comparar, planilla…)
};

/// Una lista sin nadie, con las opciones de fábrica.
nlohmann::json vacio();

/// Hace una acción sobre `datos`. Si hay error, `datos` queda como estaba.
///
///   pegar      {texto, grupo?, titulo?, clase?: egresados|autoridades, modo?: actualizar|sumar}
///   comparar   {texto, grupo?}                  → {nuevos, faltan, cambian}: qué haría `pegar`
///   agregar    {nombre, grupo?, mencion?, pronunciacion?, nota?, imagen?, antesDe?, despuesDe?}
///   editar     {id, nombre?, mencion?, pronunciacion?, nota?, imagen?: si|no|"", apellido?}
///   aceptar    {id}                             la forma propuesta por los avisos
///   revisar    {id? | grupo? , si?}             alguien de la institución leyó ese nombre
///   quitar     {id}
///   mover      {id, lugar? | paso? , grupo?}    lugar: desde 0
///   ordenar    {grupo}                          por apellido
///   grupo      {id?, titulo?, clase?, lugar?}   crea, o cambia si trae id
///   quitar_grupo {id}
///   siguiente | anterior | ocultar
///   llamar     {id}
///   ausente    {id?}                            sin id, el que se está nombrando
///   llego      {id, cuando?: ahora|final}
///   ensayo     {si}                             al terminar vuelve todo a como estaba
///   reiniciar                                   nadie llamado todavía
///   video      {url, id?, seg?}                 con id y seg se corrige el corrimiento
///   opciones   {publicar?, segundosPorNombre?, fuente?, grafico?, escenaEntrega?,
///               escenaSinImagen?, locutor?, antesSeg?}
///   planilla | minutos                          → {archivo, texto}
///   enlaces    {pagina}                         → {archivo, texto}: la página de cada familia
Resultado aplicar(nlohmann::json& datos, const std::string& accion, const nlohmann::json& args, const Contexto& c);

/// Las acciones con sus datos, para la ayuda del asistente (`oficio` con {"accion": "ver"}).
nlohmann::json acciones();

/// Lo que ve la ventana: los grupos con los avisos de cada uno, `actual`, `siguiente`,
/// `despues`, `van`, `total`, `ausentes`, `avisos`, `sinRevisar`, `faltanSeg`, `lectura`.
nlohmann::json vista(const nlohmann::json& datos);

/// Lo que puede ver cualquiera en la página. Los nombres salen según `publicar`
/// (nada | inicial | completo) y nunca los de quien no dio permiso de imagen. Un ausente
/// sale como pendiente: que alguien faltó no se publica.
nlohmann::json publico(const nlohmann::json& datos);

/// Lo que lee el locutor: quién está en pantalla y quiénes siguen, con su pronunciación.
std::string lectura(const nlohmann::json& datos);

// --- Lo que se prueba suelto -----------------------------------------------------

struct Leido {
    std::string nombre, apellido, mencion, pronunciacion, grupo;
};
/// Una planilla o una lista pegada: un nombre por renglón, «Apellido, Nombre», o columnas
/// (tabulador o punto y coma) con o sin encabezado.
std::vector<Leido> leer(const std::string& texto);

struct Aviso {
    std::string tipo;    ///< tilde | mayusculas | raro | incompleto | largo | repetido
    std::string propone; ///< cómo quedaría ("" si no hay propuesta)
};
std::vector<Aviso> avisosDe(const std::string& nombre);

/// Sin tildes, en minúscula y sin espacios de más: para saber si dos nombres son el mismo.
std::string clave(const std::string& s);

} // namespace ba::app::oficio::nombres
