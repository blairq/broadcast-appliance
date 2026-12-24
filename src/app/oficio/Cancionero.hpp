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
//     orden:      [{id, tipo: canto|lectura|momento, canto, titulo, cita, fuente, quien,
//                   publicarLetra, soloSala, quieto, noSale, deAntes, partes: [{id, clase, estrofa, numero,
//                   texto}]}]
//                 // estrofa: a cuál pertenece la parte; numero: el que se dice, sin contar estribillos
//     marcas:     [{id, item, titulo, tipo, seg, fin, graba, mano}]  // cuándo empezó cada parte, contado
//                 // desde el comienzo de la grabación `graba`; `mano`: la marcó una persona, con su fin
//     tramos:     [{archivo, graba, desde}]  // la grabación se parte en archivos: dónde empieza cada uno
//     actual:     {item, parte} | null    // parte "" = todavía no se mostró nada de ese item
//     vuelve:     "<id de parte>" | ""    // a dónde sigue después de un estribillo pedido
//     visible, silencio, tapado: bool     // si la parte actual está en pantalla; todo quieto; las
//                                         // casas no ven ni oyen
//     proyector:  letra | cartel | negro
//     serie: n                            // para los ids, que no se reusan
//
// Las reglas que cuidan la celebración:
//   - Un toque de «siguiente» nunca pasa del final de un canto a la letra de otro: primero
//     deja la imagen limpia, y recién el toque que sigue empieza lo próximo.
//   - Y si ese otro toque llega enseguida, es uno de más: no hace nada.
//   - En silencio, «siguiente» no hace nada: lo termina a propósito quien lo empezó.
//   - Una parte que no se transmite se tapa sola al llegar; destaparla lo decide una persona.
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
/// Anota que a los `seg` segundos de la grabación `graba` se pasó a escribir en `archivo`.
void anotarTramo(json& datos, std::int64_t graba, std::int64_t seg, const std::string& archivo);
/// Anota en qué segundo de la grabación empezó la parte en curso, si cambió. `antes`: los datos de antes.
void anotarMinuto(json& datos, const json& antes, std::int64_t graba, std::int64_t seg);
/// Un momento marcado a mano: la primera vez empieza y la segunda termina; con `desde`, ese pedazo.
std::string marcar(json& datos, const json& args, std::int64_t graba, std::int64_t seg);
/// Anota en el canto que se ve que se cantó ese día («YYYY-MM-DD»), para el informe de uso.
void anotarCantado(json& datos, const std::string& dia);
/// De qué archivos sale lo que va de `desde` a `hasta` (0 = el final): [{archivo, desde, hasta}], con
/// los segundos contados adentro de cada archivo.
json pedazos(const json& tramos, std::int64_t graba, std::int64_t desde, std::int64_t hasta);

/// Un canto de un archivo de texto o de OpenLyrics: {titulo, autor, letra}.
json cantoDeArchivo(const std::string& nombre, const std::string& contenido);
/// Suma a la biblioteca los de `archivos` ([{nombre, texto}]) que no estén, o solo dice cuáles
/// entrarían; el resumen queda en `traer`.
std::string traer(json& datos, const json& archivos, const std::string& carpeta, bool guardar);
/// El orden para imprimir o mandar, en HTML: quién lee, las citas, los silencios y, si se pide, las letras.
std::string hojaDelDia(const json& datos, const std::string& titulo, bool conLetras);
/// Una fila por canto y por día, para el informe de la licencia (CSV).
std::string loQueSeCanto(const json& datos);
/// Lo que ve la ventana: los datos más `viene`, `avisos`, `cortes`, `marcando`, `enCasa` y `efectos`.
json vista(const json& datos);
/// Lo que sale en la página ({orden, actual}): sin quién lee, sin licencias y sin letras con dueño.
json publico(const json& datos);

} // namespace ba::app::oficio::letras
