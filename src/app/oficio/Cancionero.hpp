// ============================================================================
// src/app/oficio/Cancionero.hpp — las letras y las lecturas de una celebración
//
// Lo que maneja quien pasa las letras: el orden de hoy (cantos, lecturas y momentos), qué
// parte se ve y el silencio. Los cantos salen de una biblioteca que es de la instalación
// (`biblioteca`): una letra se carga una vez y sirve para todas las semanas. El orden es del
// proyecto y lleva su propia copia de cada letra, así un proyecto viejo no cambia solo.
//
//   datos:
//     biblioteca: [{id, titulo, autor, licencia, publicarLetra, estribilloSiempre, letra}]
//     orden:      [{id, tipo: canto|lectura|momento, canto, titulo, cita, fuente, quien,
//                   publicarLetra, quieto, partes: [{id, clase, estrofa, numero, texto}]}]
//                 // estrofa: a cuál pertenece la parte; numero: el que se dice, sin contar estribillos
//     marcas:     [{item, titulo, seg, archivo}]  // en qué segundo de la grabación empezó cada parte
//     actual:     {item, parte} | null    // parte "" = todavía no se mostró nada de ese item
//     vuelve:     "<id de parte>" | ""    // a dónde sigue después de un estribillo pedido
//     visible, silencio: bool             // si la parte actual está en pantalla; todo quieto
//     serie: n                            // para los ids, que no se reusan
//
// Las reglas que cuidan la celebración:
//   - Un toque de «siguiente» nunca pasa del final de un canto a la letra de otro: primero
//     deja la imagen limpia, y recién el toque que sigue empieza lo próximo.
//   - En silencio, «siguiente» solo termina el silencio: no muestra nada.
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
/// Hace `accion` sobre `datos`. "" o por qué no (y entonces `datos` queda como estaba).
std::string aplicar(json& datos, const std::string& accion, const json& args);
/// Anota en qué segundo de `archivo` empezó la parte en curso, si cambió. `antes`: los datos de antes.
void anotarMinuto(json& datos, const json& antes, std::int64_t seg, const std::string& archivo);
/// Lo que ve la ventana: los datos más `viene`, `avisos`, `cortes` y `efectos`.
json vista(const json& datos);
/// Lo que sale en la página ({orden, actual}): sin quién lee, sin licencias y sin letras con dueño.
json publico(const json& datos);

} // namespace ba::app::oficio::letras
