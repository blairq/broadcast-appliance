// ============================================================================
// src/core/rostros/SeVe.hpp — ¿esta cara puede verse, o se tapa?
//
// Lo que elige quien opera en «Ocultar rostros»: tapar a todos (de fábrica) o solo a los chicos, y a quién
// dejar a la vista. De cada cara dice la DUDA (0: seguro puede verse; 1: no se sabe). Con eso decide
// Ocultar.hpp, que pide varias vistas seguidas sin dudas.
//
// ANTE LA DUDA, SE TAPA: una cara chica, de costado, a oscuras o que el detector vio a medias da 1 sin
// preguntarle a ningún modelo. «Solo chicos» NO ES CONFIABLE (los números, en
// docs/funciones/OCULTAR-ROSTROS.md) y la interfaz lo dice.
// ============================================================================
#pragma once

#include <cstdint>
#include <vector>

#include "rostros/Rostros.hpp"

namespace ba::rostros {

/// ¿Se distingue lo suficiente como para preguntar quién es o qué edad tiene? `altoPx`: el alto de la cara en
/// la imagen de verdad (el recorte puede venir achicado).
bool seDistingue(const std::uint8_t* bgra, int ancho, int alto, const Cara& cara, double altoPx);

/// La duda según el parecido con alguien marcado (coseno de SFace). Medido con las cuatro personas (adultas) de un video de aula: dos
/// distintas llegaron a 0,49; la misma dio 0,58 o más el 95 % de las veces en la que peor salió.
double dudaDeParecido(float parecido);

/// Las caras de una ficha que sirven para dejarla ver: las que se parecen a la primera, que es la que eligió
/// quien opera. El anotado automático le suma otras con menos exigencia, y una ajena destaparía a otro.
std::vector<std::vector<float>> lasSuyas(const std::vector<std::vector<float>>& caras);

class SeVe {
   public:
    /// `soloChicos`: los adultos se ven. `marcadas`: los vectores (de 128) de quienes se ven siempre.
    void poner(bool soloChicos, std::vector<std::vector<float>> marcadas);
    /// Se tapa a todos: no hay nada que averiguar.
    bool todos() const { return !soloChicos_ && marcadas_.empty(); }
    /// Los modelos que hacen falta. Sin alguno, esa pregunta queda en duda (y se tapa); el motivo, en error().
    void abrir(Motor& m, const std::string& modelos);
    const std::string& error() const { return error_; }
    /// La duda de esta cara (sus puntos, en píxeles de `bgra`).
    double duda(const Motor& m, const std::uint8_t* bgra, int ancho, int alto, const Cara& cara, double altoPx) const;

   private:
    bool soloChicos_ = false, hayEdad_ = false, hayQuien_ = false;
    std::vector<std::vector<float>> marcadas_;
    std::string error_;
};

} // namespace ba::rostros
