// ============================================================================
// src/app/comun/ClavesMiradas.hpp — qué claves de video mira alguien ahora
//
// La regla de FrameService para no leerle al motor lo que nadie ve (leer una vista es lo
// que la mantiene andando en la placa). Una clave se quiere si:
//   - alguna vista la muestra (`mirar`, una cuenta: VideoItem), o
//   - alguien la leyó hace menos que la gracia (`leida`: el control web, los instrumentos, el
//     MCP, que leen sin mostrar). La gracia también cuenta desde que la última vista la
//     dejó: cambiar de página y volver no la duerme.
// La hora la pone quien llama (µs, un reloj que no vuelve atrás). Sin candado: un solo hilo.
// ============================================================================
#pragma once

#include <QHash>
#include <QString>

#include <cstdint>

namespace ba::app {

class ClavesMiradas {
   public:
    static constexpr std::int64_t kGraciaUs = 3'000'000;

    /// Una vista empieza (`si`) o deja de mostrar `clave`. Devuelve si pasó de nadie a alguien.
    bool mirar(const QString& clave, bool si, std::int64_t ahoraUs) {
        Una& u = claves_[clave];
        if (si) return ++u.vistas == 1;
        if (u.vistas > 0 && --u.vistas == 0) u.leidaUs = ahoraUs;
        return false;
    }
    /// Alguien leyó `clave` sin mostrarla.
    void leida(const QString& clave, std::int64_t ahoraUs) { claves_[clave].leidaUs = ahoraUs; }
    bool quiere(const QString& clave, std::int64_t ahoraUs) const {
        const auto it = claves_.constFind(clave);
        return it != claves_.cend() && (it->vistas > 0 || ahoraUs - it->leidaUs < kGraciaUs);
    }

   private:
    struct Una {
        int vistas = 0;
        std::int64_t leidaUs = -kGraciaUs;
    };
    QHash<QString, Una> claves_;
};

} // namespace ba::app
