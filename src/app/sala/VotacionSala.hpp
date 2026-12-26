// ============================================================================
// src/app/sala/VotacionSala.hpp — la votación (o encuesta) de la sala (modelo)
//
// Abrir, cerrar y mirar la votación del público. Es una operación del modelo:
// la pide la GUI (PanelVotacion) y el MCP (votacion_abrir, votacion_recuento), todos
// por acá y con las mismas reglas:
//
//   - de dos a diez opciones (con una sola no hay nada que decidir);
//   - una FORMAL necesita el padrón del evento: votan los que tienen derecho y
//     llegaron (evento::Padron::votantes; en una asamblea, oficio/Acreditacion con sus
//     poderes y coeficientes), y si no hay ninguno no se abre (una votación donde nadie
//     puede votar da un resultado que parece válido). Lo que decide vale, salvo que se
//     diga que no: para consultar está la encuesta;
//   - con una formal abierta, el que llega o se va se le avisa a la urna (`padronCambio`);
//   - una sola por vez: con una formal abierta no se abre nada encima (se perdían sus votos y
//     la asamblea quedaba «votando» sin urna); una encuesta sí reemplaza a otra encuesta.
//
// El resultado de la sala va a `listo` (error, y la votación como la devuelve
// la sala).
// ============================================================================
#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sala/Pedido.hpp"

namespace ba::app::sala {

class VotacionSala {
   public:
    /// "" = hecho; si no, por qué no. `respuesta`: lo que contestó la sala ({votacion, …}).
    using Listo = sala::Listo;
    /// Los votantes del evento abierto, como los recibe la urna ({habilitados: [{codigo, nombre,
    /// boletas}], podian, …}: Padron::Votantes::aJson), o nada si no hay evento (no hay padrón).
    using Votantes = std::function<std::optional<nlohmann::json>()>;
    /// De qué evento es la urna que se abre (GuardadoEnEvento::etiquetaDe; "" sin evento).
    /// ¿Quedó una formal abierta? (la última respuesta de la sala)
    bool formalAbierta() const { return *formalAbierta_; }
    /// Cuántas opciones entran en una votación, «En blanco» incluido: quien carga candidatos lo
    /// dice al cargarlos, no al abrir con la sala esperando.
    static constexpr std::size_t kMaxOpciones = 10;
    /// Viaja con «abrir»: así la urna guardada del evento, que se restaura al abrirlo, no
    /// pisa una votación recién abierta.
    using Evento = std::function<std::string()>;

    VotacionSala(ConferenceClient& sala, Votantes votantes, Evento evento = {});

    /// `modo`: encuesta o formal. Devuelve el error inmediato o ""; lo que diga la sala va a `listo`.
    /// `regla`: con qué se decide ({mayoria, tipo, asunto, voto}); viaja con la votación y va al
    /// acta. `{vinculante: false}` la deja como consulta.
    std::string abrir(const std::string& pregunta, const std::vector<std::string>& opciones, const std::string& modo,
                      bool secreta, bool enVivo, Listo listo,
                      const nlohmann::json& regla = nlohmann::json::object());
    void cerrar(Listo listo);
    /// En una asamblea, los votantes con sus poderes y coeficientes (oficio/Acreditacion): si da
    /// algo, va eso y no el padrón.
    void setMiembros(Votantes f) { miembros_ = std::move(f); }
    /// Qué hacer con una formal que ya cerró (va al acta). Puede llegar más de una vez con la
    /// misma: se reconoce por su `desdeMs`.
    void setAlCerrar(std::function<void(const nlohmann::json& votacion)> f) { *alCerrar_ = std::move(f); }
    /// Una formal vinculante sigue abierta: cuántos van. Llega cada vez que se la mira.
    void setAlVotar(std::function<void(const nlohmann::json& votacion)> f) { *alVotar_ = std::move(f); }
    /// Llegó o se fue alguien (o dio un poder): si hay una formal abierta, la urna se entera.
    void padronCambio(Listo listo);
    /// Mostrar el resultado mientras está abierta.
    void setEnVivo(bool si, Listo listo);
    /// Cómo va (con `historial`, también las cerradas del evento: van al acta).
    void ver(bool historial, Listo listo);
    /// La sala avisó un cambio de la urna sin que nadie preguntara (un voto): {votacion, …}.
    void aviso(const nlohmann::json& r) { mirando({})({}, r); }

   private:
    std::optional<nlohmann::json> votantes() const;
    /// Anota si quedó una formal abierta, y sigue con `listo`.
    Listo mirando(Listo listo);

    ConferenceClient& sala_;
    Votantes votantes_, miembros_;
    Evento evento_;
    /// La última respuesta de la sala: hay una formal abierta. Compartida con las respuestas,
    /// que pueden llegar después que este objeto.
    std::shared_ptr<bool> formalAbierta_ = std::make_shared<bool>(false);
    std::shared_ptr<std::string> preguntaFormal_ = std::make_shared<std::string>(); ///< la de esa formal
    std::shared_ptr<std::function<void(const nlohmann::json&)>> alCerrar_ =
        std::make_shared<std::function<void(const nlohmann::json&)>>();
    std::shared_ptr<std::function<void(const nlohmann::json&)>> alVotar_ =
        std::make_shared<std::function<void(const nlohmann::json&)>>();
};

} // namespace ba::app::sala
