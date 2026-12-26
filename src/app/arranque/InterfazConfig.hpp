// ============================================================================
// src/app/arranque/InterfazConfig.hpp — lo que recuerda la interfaz, guardado (modelo)
//
// Config/interfaz.json: valores sueltos por clave (anchos de los divisores,
// pestañas…). Portable: al lado de la app, nunca en el sistema. Se lee UNA vez (al
// crearlo) y queda en memoria; cada cambio se encola en el escritor de la persistencia.
// interfaz-equipo.json es lo mismo para lo que no es de un evento sino de quien usa el
// programa (el tema): va en la raíz y vale para todos los eventos.
// ============================================================================
#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

namespace ba::app::config {

class InterfazConfig {
   public:
    explicit InterfazConfig(std::filesystem::path dataRoot, const std::string& archivo = "interfaz.json");

    /// El valor guardado, o null si no hay.
    nlohmann::json valor(const std::string& clave) const;
    void guardar(const std::string& clave, const nlohmann::json& valor);

   private:
    std::filesystem::path archivo_;
    nlohmann::json datos_; ///< lo del archivo, leído al crearlo
};

} // namespace ba::app::config
