// ============================================================================
// src/app/oficio/Cancionero.hpp — las letras y las lecturas de una celebración
//
// Lo que maneja quien pasa las letras: el orden de hoy (cantos, lecturas y momentos), qué
// parte se ve y el silencio. Los cantos salen de una biblioteca que es de la instalación
// (`biblioteca`): una letra se carga una vez y sirve para todas las semanas. El orden es del
// proyecto y lleva su propia copia de cada letra, así un proyecto viejo no cambia solo.
//
//   datos:
//     biblioteca: [{id, clase: canto|texto, titulo, cita, autor, licencia, publicarLetra, soloSala,
//                   estribilloSiempre, letra, cantado: [días]}]
//                 // los ids no se repiten entre computadoras ni se reusan: llevan la hora en que se guardó
//     orden:      [{id, tipo: canto|lectura|momento, canto, titulo, cita, fuente, quien, autor,
//                   licencia, letra, publicarLetra, soloSala, hoy: [claves], quieto, noSale, deAntes,
//                   partes: [{id, clase, estrofa, numero, texto}]}]
//                 // estrofa: a cuál pertenece la parte; numero: el que se dice, sin contar estribillos;
//                 // autor, licencia y letra: la copia del canto, para abrir el proyecto en otra computadora;
//                 // hoy: lo que se eligió para hoy (soloSala, publicarLetra) y manda sobre el canto guardado
//     marcas:     [{id, item, titulo, tipo, seg, fin, graba, mano}]  // cuándo empezó cada parte, contado
//                 // desde el comienzo de la grabación `graba`; `mano`: la marcó una persona, con su fin
//     tramos:     [{archivo, graba}]  // el primer archivo de cada grabación
//     actual:     {item, parte} | null    // parte "" = todavía no se mostró nada de ese item
//     ultimo:     {item, parte} | null    // lo último que se vio antes de limpiar, para «anterior»
//     vuelve:     "<id de parte>" | ""    // a dónde sigue después de un estribillo pedido
//     visible, silencio, tapado: bool     // si la parte actual está en pantalla; todo quieto; las
//                                         // casas no ven ni oyen
//     proyector:  letra | cartel | negro
//     serie: n                            // para los ids del orden, que no se reusan
//     ensayo: bool                        // lo que se muestra no cuenta para «Lo que se cantó»
//     muestra: [partes] | null            // cómo quedaría cortada una letra, antes de guardarla
//
// Las reglas que cuidan la celebración:
//   - Un toque de «siguiente» nunca pasa del final de un canto a la letra de otro: primero
//     deja la imagen limpia, y recién el toque que sigue empieza lo próximo.
//   - Y si ese otro toque llega enseguida, es uno de más: no hace nada.
//   - En silencio, «siguiente» no hace nada: lo termina a propósito quien lo empezó.
//   - Una parte que no se transmite se tapa sola al llegar; destaparla lo decide una persona, y lo
//     que destapó no se vuelve a tapar mientras siga en esa parte.
//   - Lo que no se transmite tampoco dice su nombre en la página.
//   - Un canto del orden es el de la biblioteca solo si el título o la letra coinciden: un proyecto
//     hecho en otra computadora no toma autor, permiso ni letra de otro canto con el mismo id.
//   - Una estrofa larga se reparte sola: el gráfico «letra» muestra hasta tres renglones y lo
//     que no entra se perdería sin aviso.
//   - La letra sale en la página solo si el canto dice `publicarLetra`: suele tener dueño.
//
// Puro, sin Qt y sin reloj: se prueba en tests/test_oficio_cancionero.cpp.
// ============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ba::app::oficio::letras {

using json = nlohmann::json;

/// Cuántos renglones muestra el gráfico «letra» y cuántas letras entran en cada uno.
inline constexpr int kRenglones = 3;
inline constexpr int kAncho = 52;

/// Una letra pegada, en partes: se corta en cada renglón vacío, «Estribillo:» o «Coro:»
/// marca la que sigue y lo que no entra en pantalla se reparte. Con `estribilloSiempre`, un
/// estribillo escrito una sola vez se repite después de cada estrofa.
json partesDeLetra(const std::string& letra, bool estribilloSiempre);
/// Una lectura en partes que entran en pantalla, cortada donde termina una frase si se puede.
json partesDeLectura(const std::string& texto);

json vacio();
/// Hace `accion` sobre `datos`. "" o por qué no (y entonces `datos` queda como estaba). `sello`: algo que
/// no se repite (la hora, en el programa), para que un canto nuevo tenga un id que no use otra computadora.
std::string aplicar(json& datos, const std::string& accion, const json& args, const std::string& sello = {});
/// Anota en qué archivo empezó la grabación `graba`.
void anotarTramo(json& d, std::int64_t graba, const std::string& archivo);
/// Anota desde y hasta qué segundo estuvo tapado lo que se graba. `antes`: ya estaba tapado.
void anotarTapado(json& d, bool antes, std::int64_t graba, std::int64_t seg);
/// Anota en qué segundo de la grabación empezó la parte en curso, si cambió. `antes`: los datos de antes.
void anotarMinuto(json& datos, const json& antes, std::int64_t graba, std::int64_t seg);
/// Un momento marcado a mano: la primera vez empieza y la segunda termina; con `desde`, ese pedazo.
std::string marcar(json& datos, const json& args, std::int64_t graba, std::int64_t seg);
/// Anota en el canto que se ve que se cantó ese día («YYYY-MM-DD»), para el informe de uso. Uno que vino
/// con un proyecto de otra computadora se guarda en la biblioteca (con `sello` para su id).
void anotarCantado(json& datos, const std::string& dia, const std::string& sello = {});

/// Un canto de un archivo de texto o de OpenLyrics: {titulo, autor, letra}.
json cantoDeArchivo(const std::string& nombre, const std::string& contenido);
/// Suma a la biblioteca los de `archivos` ([{nombre, texto}]) que no estén, o solo dice cuáles
/// entrarían; el resumen queda en `traer`. `soloSala`: la letra de todos queda solo en la sala.
std::string traer(json& datos, const json& archivos, const std::string& carpeta, bool guardar,
                  bool soloSala = false, const std::string& sello = {});
/// El orden para imprimir o mandar, en HTML: quién lee, las citas, los silencios y, si se pide, las letras.
std::string hojaDelDia(const json& datos, const std::string& titulo, bool conLetras);
/// Una fila por canto y por día, para el informe de la licencia (CSV).
std::string loQueSeCanto(const json& datos);
/// Lo que ve la ventana: los datos más `viene`, `avisos`, `cortes`, `marcando`, `enCasa` y `efectos`.
json vista(const json& datos);
/// Lo que sale en la página ({orden, actual}): sin quién lee, sin licencias y sin letras con dueño.
json publico(const json& datos);

} // namespace ba::app::oficio::letras
