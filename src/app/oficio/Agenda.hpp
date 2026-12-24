// ============================================================================
// src/app/oficio/Agenda.hpp — la agenda de charlas con su reloj (OurSummit)
//
// Las charlas de uno o varios días, en una o varias salas. Todo puro: sin Qt, sin
// disco y con el reloj inyectado. Lo que se guarda es lo ANUNCIADO y lo que pasó
// (empezó, terminó, minutos de más); a qué hora va a ser cada una se calcula
// siempre, así un atraso corre todo lo que sigue y al recuperarse vuelve solo.
//
// Las reglas del corrimiento, por cada fila (un día en una sala):
//   1. Una sala no atrasa a la otra.
//   2. Nada empieza antes de su hora anunciada: hay gente que entra solo a esa charla.
//   3. Una pausa se achica hasta su mínimo antes de correr lo que sigue.
//   4. Una charla fija no se corre: si no se llega, se dice cuántos minutos faltan.
//   5. Empezar una charla termina la que estaba en esa sala.
//
// Al empezar y al terminar queda anotado en qué segundo de qué grabación está cada charla
// (grabaArchivo, grabaDesdeSeg, grabaHastaSeg): con eso se corta su video después. Con dos salas,
// solo las de la que se transmite: la otra no está en esa grabación.
// Lo que usa el programa es `ba::app::oficio::agenda()` (Oficio.hpp), al final de Agenda.cpp.
// ============================================================================
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ba::oficio::agenda {

struct Momento {
    int64_t ahoraMs = 0;
    /// La medianoche de un día «YYYY-MM-DD» en el huso del evento, en ms de época.
    std::function<int64_t(const std::string& dia)> medianoche;
    int64_t grabaDesdeMs = 0; ///< cuándo empezó la grabación; 0 = no se graba
    std::string grabaArchivo; ///< el primer tramo de lo que se está grabando (comun/Tramos.hpp), o ""
    int64_t transmiteDesdeMs = 0; ///< cuándo se salió en vivo; 0 = no se transmite
};

/// El programa para la imagen, de lo que devuelve `calcular`: {programa, ahora}, los valores de los dos
/// gráficos del plugin «cartelera». null si no queda nada por mostrar.
nlohmann::json enPantalla(const nlohmann::json& calculado);
nlohmann::json auspiciantesEnPantalla(const nlohmann::json& calculado);

/// Los cargos de un panel, uno por persona y en su orden, separados por punto y coma.
std::vector<std::string> cargosDe(const nlohmann::json& charla);

/// Hace una acción sobre `datos` (vacío = una agenda nueva): {ok: true, datos, id?, nota?} o
/// {ok: false, error}. Las acciones y sus campos, en `acciones()`.
nlohmann::json aplicar(const nlohmann::json& datos, const std::string& accion, const nlohmann::json& args, const Momento& m);

/// Todo lo que muestra la ventana: las charlas en orden con lo calculado (inicioMs, finMs,
/// preguntasMs, horaEstimada, atrasoMin, faltanMin), `filas`, `enCurso` (la fila que lleva la ventana),
/// `actual` y `actuales`. Con varias salas, `porSala` trae la fila de cada una, y `capitulos`, los de cada
/// video: [{dia, de: «vivo» | «grabacion», n, marcas, texto}].
nlohmann::json calcular(const nlohmann::json& datos, const Momento& m);

/// Lo mismo, solo con lo que puede ver cualquiera: sin contactos, notas, pruebas ni cuentas
/// de auspiciantes, y con el documento solo si hay permiso. `avisos` ({sala: texto}) es lo que muestra
/// el reloj del orador, que abre cualquiera con la dirección.
nlohmann::json publico(const nlohmann::json& datos, const Momento& m);

/// Un texto para llevar: {nombre, texto}. `cual`: «auspiciantes» (las veces y el tiempo de cada logo),
/// «capitulos» o «cortes» (dónde empieza y termina cada charla en la grabación). null si no hay nada.
nlohmann::json archivo(const nlohmann::json& datos, const std::string& cual, const Momento& m);

/// [{accion, que, datos: {campo: qué es}}], para la ayuda del asistente.
nlohmann::json acciones();

} // namespace ba::oficio::agenda
