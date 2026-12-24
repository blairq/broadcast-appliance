// ============================================================================
// src/app/ui/EnlaceAsamblea.hpp — la asamblea, la puerta y la urna, conectadas
//
// Tres modelos hablan de la misma gente: el padrón del evento (la puerta, el QR, el rostro), la
// asamblea (oficio/Acreditacion: unidades, poderes, estatuto) y la urna de la sala. Acá se copia
// de uno a otro; ninguna regla vive acá:
//
//   cambió la asamblea  → el padrón (Padron::tomarMiembros)
//   cambió el padrón    → la asamblea (acción «padron»)
//   cualquiera de los dos, con una votación abierta → la urna (VotacionSala::padronCambio)
//   la urna cerró       → el asunto y el acta (acción «votacion»)
//
// Al abrir un evento manda la asamblea: su documento es del proyecto y trae lo que el padrón no
// sabe. Con otro oficio elegido, no hace nada y vota el padrón, como siempre.
// ============================================================================
#pragma once

#include <QObject>

#include <filesystem>

namespace ba::app {

class EventoViewModel;
class OficioViewModel;
namespace sala {
class VotacionSala;
}

class EnlaceAsamblea : public QObject {
    Q_OBJECT
   public:
    EnlaceAsamblea(OficioViewModel& oficio, EventoViewModel& evento, sala::VotacionSala& urna, QObject* parent = nullptr);
    ~EnlaceAsamblea() override;

   private:
    /// Esta versión lleva una asamblea y ya hay lista.
    bool hayMiembros() const;
    void deLaAsamblea();
    void delPadron();

    OficioViewModel& oficio_;
    EventoViewModel& evento_;
    sala::VotacionSala& urna_;
    std::filesystem::path de_; ///< el evento con el que se copió la última vez
    bool copiando_ = false;
};

} // namespace ba::app
