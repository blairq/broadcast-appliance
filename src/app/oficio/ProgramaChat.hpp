// ============================================================================
// src/app/oficio/ProgramaChat.hpp — el chat juega: votaciones y sorteos del programa
//
// Lo que se saca de la pantalla queda en `d["resultados"]`.
//
// Votar es escribir el número (o la opción) en el chat de cualquier plataforma; anotarse en un
// sorteo, escribir una palabra. Cada persona cuenta una vez por plataforma: si vota de nuevo,
// vale lo último. Hay una sola cosa por vez, votación o sorteo, en `d["juego"]`.
//
// Un mensaje que es una suscripción, un regalo, un raid, un Super Chat o un miembro nuevo queda en
// `d["avisos"]`, esté o no abierto algo. En la pantalla salen de a uno, en fila.
//
// Los mensajes los pasa el programa (StudioViewModel) con la acción `contar`, solo los nuevos.
// Lo que se ve es lo mismo en la escena (el gráfico «votacion»), la página y la ventana.
// ============================================================================
#pragma once

#include "oficio/Oficio.hpp"

#include <optional>

namespace ba::app::oficio::chat {

/// nullopt si la acción no es de acá; si no, "" o el error.
std::optional<std::string> aplicar(json& d, const std::string& accion, const json& a, const Momento& m);
/// Lo que se muestra, o null si no hay nada: {tipo, estado, titulo, total, enPantallaMs, hastaMs, opciones, empate, palabra, ganador, fuente}.
json vista(const json& d, const Momento& m);
/// Lo que ve solo quien conduce: {juego (la vista, también cuando no es público), anotados, quedan, salio (quien ganó, antes de mostrarlo), mostrado, resultados,
/// faltan (segundos para que cierre, de a cinco; -1 si no tiene hora)}.
json privado(const json& d, const Momento& m);
/// Si lo que está abierto sale también en la página, o solo en la escena.
bool esPublico(const json& d);
/// Los valores de un gráfico del programa con los colores que se eligieron, si se eligió alguno.
json conColores(json valores, const json& colores);
/// Los valores del gráfico «votacion» (o que se esconda), con los colores de `d["colores"]`.
json rotulo(const json& vista, const json& colores, int faltan);
/// La alerta que se ve ahora (suscripción, regalo, raid, Super Chat, miembro), o null: {tipo, nombre, fuente, cantidad, monto, texto, prueba}.
json alerta(const json& d, const Momento& m);
/// Cuántos suscriptores son: el regalo, los que regaló; un raid o un Super Chat, ninguno.
int suscripciones(const json& aviso);
/// A quién se le agradece en la página, si se eligió: los nombres, sin la plata ni lo que escribieron.
json gracias(const json& d);
/// Hay algo abierto que cuenta mensajes (o que espera los últimos, después de cerrarlo).
bool escucha(const json& d);
/// Si alguno de estos mensajes puede cambiar algo (un aviso, un voto, alguien nuevo en el sorteo). Con miles de
/// anotados, cada `contar` cuesta: la charla que no vota ni se anota no se pasa.
bool importa(const json& d, const json& mensajes);
/// Un sorteo con gente anotada y sin ganador: sacarlo o reemplazarlo pierde la lista.
bool hayGente(const json& d);
json acciones();

} // namespace ba::app::oficio::chat
