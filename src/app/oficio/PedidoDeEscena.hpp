// src/app/oficio/PedidoDeEscena.hpp — cuándo la escena que pide un oficio se saca al aire
//
// Una vez por pedido: si después alguien pone otra a mano, no se la pisa. Es un pedido nuevo cuando
// cambia la escena, cuando cambia `para` (otra persona que tampoco puede salir de cerca: la misma escena,
// pero al aire puede haber quedado otra) o cuando se había dejado de pedir.
//
// Con `cuidar` (un chico sin permiso de imagen en la tarima) no alcanza con una vez: mientras dure, si otra
// escena con cámaras queda al aire, la haya puesto quien la haya puesto, se vuelve a sacar ésa. También al
// abrir el programa. Una placa se respeta: ahí no se ve a nadie.
#pragma once

#include "oficio/Oficio.hpp"

namespace ba::app::oficio {

class PedidoDeEscena {
   public:
    /// La que hay que sacar ahora, o "". `rotulos`: los del oficio; `alAire`: la escena que se ve;
    /// `alAbrir`: es la primera vuelta al abrir el programa (solo valen los que traen «alAbrir» o «cuidar»).
    /// `seVeGente`: si la que está al aire tiene alguna cámara; solo importa con «cuidar».
    std::string tomar(const json& rotulos, const std::string& alAire, bool alAbrir, bool seVeGente = true) {
        const json* r = nullptr;
        for (const json& x : rotulos)
            if (x.is_object() && x.contains("escena")) r = &x;
        const std::string que = r != nullptr ? texto(*r, "escena") : std::string();
        const std::string pedido = que.empty() ? std::string() : que + '\n' + texto(*r, "para");
        const bool nuevo = pedido != ultimo_;
        ultimo_ = pedido;
        if (que.empty() || que == alAire) return {};
        if (nuevo && (!alAbrir || logico(*r, "alAbrir"))) return que;
        return logico(*r, "cuidar") && seVeGente ? que : std::string();
    }
    void olvidar() { ultimo_.clear(); }

   private:
    std::string ultimo_;
};

} // namespace ba::app::oficio
