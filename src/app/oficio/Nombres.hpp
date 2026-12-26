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
// El tipo (`nombres()`) y sus acciones se usan como los demás: ver Oficio.hpp. Acá va
// solo lo que se prueba suelto.
// ============================================================================
#pragma once

#include <string>
#include <vector>

namespace ba::app::oficio::llamado {

struct Leido {
    std::string nombre, apellido, mencion, pronunciacion, grupo, frase;
    std::string imagen;    ///< permiso de imagen: si | no | "" (no dice)
    std::string documento; ///< DNI, legajo o matrícula: distingue a dos tocayos
};
/// Lo que se le pide a `leer` y lo que cuenta además de los nombres.
struct Lectura {
    // Lo que eligió quien mira, si el programa no podía saberlo solo.
    std::string como;   ///< sin títulos: «apellido», «nombre» o «completo» en la primera columna
    std::string imagen; ///< con dos columnas que pueden ser el permiso, el título de la que vale
    std::string nombre; ///< con títulos y ninguno que sea el nombre, el título de la que lo trae
    // Lo que encontró.
    std::vector<std::string> titulos;  ///< los de la planilla, si los trae
    std::vector<std::string> imagenes; ///< los títulos que pueden ser el permiso de imagen
    std::string imagenUsada;           ///< el de la columna que se leyó como permiso ("" = ninguna)
    bool sinNombre = false;            ///< trae títulos y ninguno dice cuál es el nombre
    std::vector<std::string> dudas;    ///< celdas del permiso que no se entendieron, como venían
};
/// Lo mismo, con lo que eligió quien mira y lo que hay que preguntarle.
std::vector<Leido> leer(const std::string& texto, Lectura& l);
/// Una planilla o una lista pegada: un nombre por renglón, «Apellido, Nombre», o columnas
/// (tabulador, punto y coma o coma) con o sin encabezado. Sin encabezado se supone qué es cada una por
/// lo que trae: `columnas` dice qué vino primero («apellido», «nombre» o «completo»; "" si no hubo que
/// suponer), y con uno de esos valores se lo impone quien lo mira.
std::vector<Leido> leer(const std::string& texto, std::string* columnas = nullptr);

struct Aviso {
    std::string tipo;    ///< tilde | mayusculas | raro | incompleto | largo
    std::string propone; ///< cómo quedaría ("" si no hay propuesta)
};
std::vector<Aviso> avisosDe(const std::string& nombre);

/// Sin tildes, en minúscula y sin espacios de más: para saber si dos nombres son el mismo.
std::string clave(const std::string& s);

} // namespace ba::app::oficio::llamado
