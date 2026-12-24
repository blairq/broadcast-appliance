// SPDX-License-Identifier: GPL-2.0-or-later
// ============================================================================
// src/app/evento/PaginaPropia.hpp — la página web propia de una versión
//
// Cada versión (versiones/<id>/web/) puede traer su página del evento: OurMatch el árbol del
// torneo, OurClass los documentos de la clase… Se instala en Web/evento/propio y trae:
//
//   portada.html   la página: una sola para antes, durante y después
//   pagina.js      lo que la arma; estilo.css y tema.css cómo se ve
//   reglas.json    qué NO sale al público (abajo)
//
// QUÉ VE EL PÚBLICO. La dirección del evento la puede abrir cualquiera, así que lo que no
// corresponde se saca ACÁ, antes de mandarlo a la sala, y no en la página (esconderlo con
// JavaScript no lo esconde). reglas.json dice, con rutas del estado («asamblea.integrantes»,
// «preguntas.*.nombre»; «*» es cada elemento de una lista):
//
//   ocultar     no sale nunca (los nombres de los alumnos, los de los consorcistas)
//   con_clave   sale solo para quien abrió el enlace con la clave (los acuerdos de una reunión):
//               la sala lo da en /api/v1/evento/reservado, y sin la clave no dice nada
//
// En con_clave va la clave de arriba entera («documentos») o una parte del oficio, con su ruta
// («oficio.datos.partidos.*.arbitro»). Con claves enteras el enlace que se manda es el que lleva la
// clave. Si todo lo reservado son partes del oficio, la página es pública: su enlace va pelado y el
// de la clave, aparte, suma esas partes (la sala lo dice con `parteConClave`, no con `conClave`).
//
// LA FICHA. Lo fijo de la página (el lugar, los avisos, las próximas fechas, los oradores…) se
// guarda en <evento>/pagina.json. No va en Web/ porque esa carpeta se sirve entera.
// ============================================================================
#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

namespace ba::evento {

/// Dónde está la página propia de esta versión (Web/evento/propio). La pone la app al arrancar;
/// si la carpeta no está (la versión completa), el evento usa el sitio general.
void setCarpetaPropia(const std::filesystem::path& dir);
std::filesystem::path carpetaPropia();
/// ¿Esta versión trae su página? (hay portada.html en la carpeta propia).
bool hayPaginaPropia();
/// Las reglas de la página propia ({} si no hay). Si reglas.json está roto, `*error` lo dice y
/// quien publica no publica nada: sin reglas no se sabe qué hay que esconder.
nlohmann::json reglasPropias(std::string* error = nullptr);
/// ¿La página de esta versión esconde lo que está en `ruta` («preguntas.*.nombre»)? Lo que la página no
/// muestra, la imagen tampoco. Con las reglas rotas, sí.
bool ocultaEnLaPagina(const std::string& ruta);
/// ¿La página de esta versión muestra algo solo con la clave del enlace? (se lee una vez)
bool reservaConClave();
/// ¿La página es pública y el enlace con clave le suma una parte del oficio?
bool sumaConClave();

/// El estado partido en lo que ve cualquiera y lo que pide la clave.
struct Recorte {
    nlohmann::json publico = nlohmann::json::object();
    /// Con la clave, el valor entero de cada clave de arriba (pisa al público). Vacío = nada con clave.
    nlohmann::json reservado = nlohmann::json::object();
    bool parte = false; ///< lo reservado son solo partes del oficio: sin la clave la página vale igual
};
/// `privada`: este evento es solo para quien recibió el enlace (un casamiento, una despedida; la
/// persona lo elige, sitio.json → privada). Con clave va TODO menos lo técnico, así un dato nuevo
/// del estado nace reservado.
Recorte recortar(const nlohmann::json& estado, const nlohmann::json& reglas, bool privada = false);
/// Los documentos que el oficio no deja publicar (oficio.datos.sinPublicar: [id], por ejemplo las
/// láminas de un orador que no dio permiso) salen del estado y de los archivos que sirve la sala
/// ({id: archivo}), aunque en los documentos del evento figuren como públicos.
void sacarSinPermiso(nlohmann::json& estado, nlohmann::json& archivos);

/// La ficha de la página (<evento>/pagina.json), con solo los campos conocidos y bien formados.
nlohmann::json leerFicha(const std::filesystem::path& carpetaEvento);
/// Cambia los campos que vienen (null o vacío saca el campo). "" o el error.
std::string cambiarFicha(const std::filesystem::path& carpetaEvento, const nlohmann::json& campos);
/// Lo que queda de una ficha después de sacar lo desconocido, lo mal formado y los enlaces que no
/// son http(s): una página pública no puede llevar un «javascript:».
nlohmann::json limpiarFicha(const nlohmann::json& ficha);

} // namespace ba::evento
