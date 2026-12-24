// ============================================================================
// src/gateway/Superficies.hpp — quién está vivo del otro lado
//
// POR QUE EXISTE ESTO. Mandarle una página a un televisor y que el comando
// salga bien NO quiere decir que la página se esté viendo. Pasó de verdad: el
// aparato aceptó la orden, abrió el receptor, y ahí quedó —"force loading"— sin
// cargar nunca; del lado del operador todo decía «mostrando». Un estado que
// miente es peor que no tener estado.
//
// La única forma de saberlo es que lo diga QUIEN LA MUESTRA. Cada superficie
// web del aparato (la pantalla, el carrusel, el teleprompter, los rótulos)
// manda un latido cada pocos segundos con qué es y qué está mostrando. Si deja
// de latir, no está.
//
// ES DE SOLO INFORMAR, pero no de cualquiera. Lo que dice es «existo y muestro
// esto», y de eso depende que el programa avise que una tele se apagó: si
// cualquiera en la red pudiera decir «soy la Vidriera y ando», una tele apagada
// figuraría andando. Por eso la que dice la clave de la página del evento (la
// que ya tiene en su dirección, #k=) es CONOCIDA: una desconocida no puede
// hablar en nombre de una conocida (mismo id) ni sacarla de la tabla cuando se
// llena. Y lo que llega de afuera no se cree a ciegas: el texto se recorta, la
// tabla tiene tope, y lo que se guarda son datos, no ordenes.
// ============================================================================
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include "ajustes/Ajustes.hpp"

namespace ba::gateway {

class Superficies {
   public:
    /// Cuánto vale un latido. Las páginas laten cada 5 s, así que 15 aguanta
    /// dos perdidos sin declarar muerta una que está bien.
    static std::int64_t kVivaMs() { return ba::ajustes::entero64("superficies.vivaS", 15) * 1000; }
    static constexpr std::size_t kMax = 64;

    /// Una superficie CONECTADA por WebSocket: además de decir que está viva,
    /// se le puede mandar algo. Es la diferencia entre mirar y poder actuar:
    /// con el latido solo sabemos que una pantalla está mostrando algo viejo;
    /// con el canal abierto se le cambia sin volver a castear nada.
    struct Conectada {
        std::string pid; ///< la conexión (para mandarle)
        std::string tipo;
        std::string que;
        std::string ip;
        std::int64_t desdeMs = 0;
        /// Lo que la página dijo de sí al entrar, según su tipo (el teleprompter: cuál
        /// es `p`, su `vista` y su `nombre`). Datos, recortados; nunca órdenes.
        nlohmann::json extra = nlohmann::json::object();
        bool conocida = false; ///< entró con la clave del evento
    };

    /// Una página dice que está viva. `tipo` es qué es ("carrusel",
    /// "pantalla", "prompter"...), `id` la identifica entre recargas, `que`
    /// es lo que está mostrando ahora mismo.
    /// :returns: true si es una pantalla de video (programa o escena) y hace 30 s que
    ///           no se anota lo que dice: su retardo, fps y cuánto tarda en decodificar,
    ///           que sin el log solo se ven en vivo desde la cabina.
    /// `conocida`: dijo la clave del evento. Una desconocida no pisa a una conocida con el mismo id,
    /// y con la tabla llena sale la más vieja de las desconocidas (si son todas conocidas, la
    /// desconocida no entra).
    bool latido(const std::string& tipo, const std::string& id, const std::string& que, std::uint32_t ip,
                bool conocida = false);
    /// Las que latieron hace menos de kVivaMs().
    nlohmann::json vivas() const;

    // --- Las que están conectadas por el canal ---------------------------------
    /// Entra una, ya con su clave dicha si la necesita (docs/arquitectura/06-canal-web.md). `pid` es su
    /// conexión.
    void conectar(const std::string& pid, const std::string& tipo, const std::string& id, std::uint32_t ip = 0,
                  const nlohmann::json& extra = nlohmann::json::object(), bool conocida = false);
    /// Si la conexión entró con la clave del evento.
    bool conocida(const std::string& pid) const;
    /// Cambia un dato de `extra` (el nombre que le pusieron, por ejemplo).
    void ponerExtra(const std::string& pid, const std::string& clave, const std::string& valor);
    /// Las conectadas de ese tipo, enteras.
    std::vector<Conectada> conectadas(const std::string& tipo) const;
    void desconectar(const std::string& pid);
    /// Qué está mostrando (lo dice ella misma por el canal).
    void dice(const std::string& pid, const std::string& que);
    /// La conexión de esa superficie por su `id`, o vacío.
    std::string conexionDe(const std::string& id) const;
    /// Todas las conexiones de ese tipo (para mandarle a todas las pantallas); "" = todas.
    std::vector<std::string> conexionesDe(const std::string& tipo) const;
    /// El tipo de una conexión ("" si no es una superficie conectada).
    std::string tipoDe(const std::string& pid) const;

   private:
    struct Viva {
        std::string tipo, que, ip;
        std::int64_t desdeMs = 0; ///< cuándo se la vio por primera vez
        std::int64_t vistaMs = 0;
        std::uint64_t latidos = 0;
        std::int64_t anotadaMs = 0; ///< la última vez que fue al log
        bool conocida = false;      ///< dijo la clave del evento
    };
    mutable std::mutex m_;
    std::map<std::string, Viva> por_;
    /// pid -> lo conectado por canal.
    std::map<std::string, Conectada> canal_;
};

} // namespace ba::gateway
