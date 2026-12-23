// src/motor/APedido.hpp — los plugins de GStreamer que se cargan recién cuando algo los pide
//
// La primera vez que se abre una instalación, GStreamer carga cada plugin que encuentra para
// armar su lista. Los que el programa no usa por su cuenta (datos/gst-a-pedido.json) van en
// otra carpeta, que GStreamer no mira (platform::gstAPedido), y se cargan acá cuando un
// filtro, un proyecto, un plugin o el asistente nombra uno de sus elementos.
//
// Corre después de gst_init, desde cualquier hilo. Sin esa carpeta (el GStreamer de extern/,
// en desarrollo) no hay nada a pedido: están todos en el registro.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace ba::motor {

/// Un elemento a pedido, con lo que dice su ficha (sin cargarlo).
struct ElementoAPedido {
    std::string nombre, titulo, clase, descripcion;
    std::string plugin, paquete, licencia;
    std::vector<std::string> entradas; ///< sus pads fijos de video, si son otros que «sink»
};

/// Los que hay en este sistema (los que tienen su biblioteca en la carpeta), por nombre.
const std::map<std::string, ElementoAPedido>& elementosAPedido();

/// Si `elemento` es a pedido y no está cargado, carga su plugin (y los que ese usa por
/// dentro). Devuelve si GStreamer tiene el elemento.
bool asegurarElemento(const std::string& elemento);

/// Lo mismo con todos los que nombra una cadena de gst-launch o una dirección («s3://…»).
/// Antes de gst_parse_launch de algo que escribió un usuario, un plugin o el asistente.
void asegurarCadena(const std::string& cadena);

} // namespace ba::motor
