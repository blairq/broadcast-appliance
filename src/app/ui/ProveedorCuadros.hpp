// ============================================================================
// src/app/ui/ProveedorCuadros.hpp — De dónde saca VideoItem sus cuadros
//
// Lo único que la vista de video necesita del servicio de cuadros: «la última
// imagen de <clave> si es más nueva que la que tengo» y un aviso cuando llegan
// cuadros nuevos. FrameService es el de verdad; el banco de la sala
// (tests/bench_sala_conferencia.cpp) usa uno falso, sin motor ni canales.
// ============================================================================

#pragma once

#include <QImage>
#include <QObject>
#include <QString>

#include <cstdint>

namespace ba::app {

class ProveedorCuadros : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;

    /// La última imagen de `clave` si es más nueva que `serial` (y lo actualiza).
    /// `intervaloUs`: cada cuánto, como mucho, quiere cuadros quien lee (0: todos): el
    /// servicio puede leer el canal más espaciado si nadie quiere más (celdas chicas).
    virtual bool ultimo(const QString& clave, QImage& out, std::uint64_t& serial, std::int64_t intervaloUs) const = 0;
    /// La hora de lo que muestra la última imagen de `clave` (µs del reloj monotónico: cuándo
    /// la compuso el motor o la publicó el gateway); 0 = no se sabe. Es lo que mide si un
    /// video avanza parejo (VideoItem: el ritmo de lo que se dibuja, ui/Fluidez).
    virtual std::int64_t origenUs(const QString& clave) const {
        (void)clave;
        return 0;
    }
    /// Una vista empieza (`si`) o deja de MOSTRAR `clave`: visible, en la parte que se ve y con
    /// la ventana sin minimizar. Cuenta: cada `true` va con su `false`. El servicio puede dejar
    /// de pedir lo que nadie muestra ni lee.
    virtual void mirar(const QString& clave, bool si) {
        (void)clave;
        (void)si;
    }

   signals:
    /// Llegó al menos un cuadro nuevo (de cualquier clave): una vez por vuelta, no por cuadro.
    void framesUpdated();
};

} // namespace ba::app
