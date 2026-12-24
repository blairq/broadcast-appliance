// src/app/oficio/PedidoDeEscena.hpp — cuándo la escena que pide un oficio se saca al aire
//
// Una vez por pedido: si después alguien pone otra a mano, no se la pisa. Es un pedido nuevo cuando
// cambia la escena, cuando cambia `para` (otra persona que tampoco puede salir de cerca: la misma escena,
// pero al aire puede haber quedado otra) o cuando se había dejado de pedir.
#pragma once

#include "oficio/Oficio.hpp"

namespace ba::app::oficio {

class PedidoDeEscena {
   public:
    /// La que hay que sacar ahora, o "". `rotulos`: los del oficio; `alAire`: la escena que se ve;
    /// `alAbrir`: es la primera vuelta al abrir el programa (solo valen los que traen «alAbrir»).
    std::string tomar(const json& rotulos, const std::string& alAire, bool alAbrir) {
        const json* r = nullptr;
        for (const json& x : rotulos)
            if (x.is_object() && x.contains("escena")) r = &x;
        const std::string que = r != nullptr ? texto(*r, "escena") : std::string();
        const std::string pedido = que.empty() ? std::string() : que + '\n' + texto(*r, "para");
        if (pedido == ultimo_) return {};
        ultimo_ = pedido;
        if (que.empty() || que == alAire || (alAbrir && !logico(*r, "alAbrir"))) return {};
        return que;
    }
    void olvidar() { ultimo_.clear(); }

   private:
    std::string ultimo_;
};

} // namespace ba::app::oficio
