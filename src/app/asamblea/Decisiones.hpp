// SPDX-License-Identifier: GPL-2.0-or-later
//
// Decisiones: lo que el cuerpo decidió en cada sesión, para buscarlo después en la página
// («¿qué se resolvió de mi calle?»). Una sesión entra cuando Secretaría la publica, nunca
// sola: un ensayo con votos no termina en la página. Config/decisiones.json.
//
// Con el video del vivo, cada expediente lleva el segundo en que se empezó a tratar: la
// página abre la grabación ahí, sin cortar nada.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>

namespace ba::app::asamblea {

class Decisiones {
   public:
    using json = nlohmann::json;
    explicit Decisiones(const std::filesystem::path& datos);

    /// El vivo por el que sale la sesión `abrio` ({id, desde_ms}); vacío no cambia nada. true si es nuevo.
    bool anotarVideo(std::int64_t abrio, const json& video);
    /// Los expedientes con su momento del video: {…, video: {youtube, s}}. Se saca `inicio_ms`.
    json conVideo(std::int64_t abrio, json expedientes) const;

    /// Publica la sesión, o la reemplaza si ya estaba (una votación anulada después del cierre).
    void publicar(std::int64_t abrio, const std::string& dia, const std::string& nombre, const json& expedientes);
    /// La saca de la página. false si no estaba.
    bool retirar(std::int64_t abrio);
    bool publicada(std::int64_t abrio) const;

    /// {sesiones: [{dia, nombre, expedientes}]}, la más nueva primero, sin la sesión `menos`.
    json paraLaWeb(std::int64_t menos) const;

   private:
    void guardar() const;
    std::filesystem::path archivo_;
    json datos_; ///< {sesiones: [{abrio, dia, nombre, expedientes}], videos: {"<abrio>": {id, desde_ms}}}
};

} // namespace ba::app::asamblea
