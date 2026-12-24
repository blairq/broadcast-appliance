// ============================================================================
// src/app/evento/ExportarWeb.hpp — la página del evento, en una carpeta para cualquier hosting
//
// La página vive en esta máquina: con el programa cerrado no se ve. Esto la deja quieta en una
// carpeta que se sube tal cual a donde sea (o se abre con doble clic), con los documentos
// públicos, las fotos y los enlaces a los videos.
//
// QUÉ SALE. Lo mismo que ve cualquiera sin la clave: se parte del estado YA recortado
// (PaginaPropia.hpp) y nunca de los datos del evento. Lo reservado no sale en ninguna forma,
// tampoco sus documentos, y de Web/ se copia solo lo que la página nombra. Una página privada
// no se exporta: sin la clave no queda nada para mostrar.
//
// CÓMO QUEDA. Las direcciones pasan a ser relativas (sirve en una subcarpeta) y lo que la página
// le pide a la sala está en datos.js; evento/_/estatico.js se lo contesta. No se conecta con nada.
// ============================================================================
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ba::evento {

struct PedidoExportar {
    /// Lo mismo que se le manda a la sala: {estado, reservado, dir (Web/ del evento), docs_dir, docs_archivos}.
    nlohmann::json cuerpo;
    nlohmann::json tema;                ///< el del evento, resuelto (ba::tema::resolver); {} si no tiene
    std::filesystem::path carpetaTema;  ///< <evento>/Tema
    std::filesystem::path web;          ///< la carpeta Web del programa (evento/, comun/)
    std::filesystem::path destino;      ///< adentro se crea la carpeta de la página
    std::string nombre;                 ///< cómo se llama esa carpeta
};

struct WebExportada {
    std::filesystem::path carpeta; ///< donde quedó; vacía si hubo error
    std::string error;             ///< ya traducido
    bool reservado = false;        ///< la página tiene cosas con clave, que no salieron
    bool sinVideo = false;         ///< el evento terminó y ningún enlace lleva a su video
    std::uintmax_t bytes = 0;
    std::vector<std::string> grandes; ///< los documentos de más de kArchivoGrandeWeb
};

/// Más que esto, varios hostings gratuitos no aceptan el archivo.
constexpr std::uintmax_t kArchivoGrandeWeb = 25 * 1024 * 1024;

/// Copia documentos: va fuera de la interfaz. Si en `destino` ya hay una exportada con ese nombre,
/// la reemplaza recién cuando la nueva está entera; una carpeta que no es de esto no se toca.
WebExportada exportarWeb(const PedidoExportar& p);

} // namespace ba::evento
