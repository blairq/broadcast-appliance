// ============================================================================
// src/core/rostros/Ocultar.hpp — qué tapar en cada cuadro para que no se vea una cara
//
// PARA QUE. Una clase, un acto escolar o un torneo con chicos que sale por YouTube: las caras se
// tapan en lo que se publica. Esto decide QUÉ tapar; lo pinta `baocultar` (src/gst-plugins/rostros).
//
// De fábrica se tapan todas. Si se eligió «solo chicos» o se marcó a alguien para dejarlo a la vista,
// quien mira el cuadro dice de cada cara qué duda hay de que pueda verse (rostros/SeVe.hpp): acá se la destapa
// recién después de varias vistas seguidas sin dudas, y a la primera duda se la vuelve a tapar.
//
// ANTE LA DUDA, SE TAPA. El detector mira unas pocas veces por segundo, así que la imagen sale un
// poco después (`demora`) y cada cuadro se decide sabiendo lo que se vio ANTES y DESPUÉS:
//   - entre dos vistas de la misma cara, se tapa todo lo que ocupó en las dos;
//   - una cara que aparece se tapa también un rato para atrás (ya estaba y no se la veía bien);
//   - para destapar una hace falta certeza en la vista de antes Y en la de después;
//   - una que se pierde se sigue tapando donde estaba, cada vez más grande (`sostener`);
//   - si no se llegó a mirar hasta ese cuadro (el detector se cayó, se trabó o no da abasto), se
//     tapa el cuadro ENTERO. Nunca sale limpio por una falla.
//
// Aun así una cara se puede escapar (de espaldas a medias, muy lejos, a oscuras): ningún detector
// las ve todas. Es una ayuda, no una garantía, y así lo dice la interfaz.
// ============================================================================
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace ba::rostros {

/// Una caja en fracciones del cuadro (0..1).
struct CajaF {
    double x = 0, y = 0, ancho = 0, alto = 0;
};

/// Todavía no se averiguó si puede verse. Hasta que se sepa, se tapa.
inline constexpr double kSinMirar = -1;

/// Una cara vista en un análisis.
struct Vista {
    CajaF caja;
    double confianza = 0;
    double duda = 1; ///< 0: seguro puede mostrarse; 1: no se sabe, se tapa (rostros/SeVe.hpp); kSinMirar: lo dice averiguado()
};

/// "x,y,ancho,alto;x,y,ancho,alto" → cajas (lo que no se entiende se saltea).
std::vector<CajaF> leerCajas(const std::string& texto);

class Ocultador {
   public:
    struct Ajustes {
        double confianza = 0.5;        ///< para una cara nueva
        double confianzaSeguir = 0.3;  ///< para una que ya se venía siguiendo
        std::int64_t sostenerNs = 1'500'000'000; ///< cuánto se sigue tapando una que se perdió
        std::int64_t anticiparNs = 400'000'000;  ///< cuánto antes de verla se la tapa
        double margen = 0.35;          ///< cuánto se agranda cada lado, en caras
        int confirmar = 5;             ///< vistas seguidas sin dudas para dejar ver una cara
        double dudaMax = 0.35;         ///< en ninguna de esas puede pasar de esto
        double dudaMedia = 0.08;       ///< ni el promedio de esto
    };
    struct Decision {
        bool entero = false;        ///< tapar el cuadro entero
        std::vector<CajaF> cajas;   ///< si no, estas (ya con su margen)
        int aLaVista = 0;           ///< caras que se dejan ver porque hay certeza
    };

    void poner(const Ajustes& a) { a_ = a; }
    /// Lo que vio el detector en el cuadro de la hora `t`. Las horas van para adelante.
    void visto(std::int64_t t, const std::vector<Vista>& caras);
    /// Lo que se averiguó después de las caras del cuadro de la hora `t` (las mismas cajas que en visto): reconocer
    /// tarda más que encontrar, y no puede frenar a quien encuentra. Las que siguen en kSinMirar no cambian nada.
    void averiguado(std::int64_t t, const std::vector<Vista>& caras);
    /// Otro video (otro tamaño, un salto): lo visto ya no vale.
    void olvidar();
    /// Cambió a quién se deja ver: hasta averiguarlo de nuevo, se tapan todas.
    void dudarDeTodas();

    /// Zonas que se muestran (la cámara del docente) y, encima de ellas, las que se tapan igual (un
    /// recuadro con el aula). Valen desde `desde`; antes, y para lo que está por salir, ninguna: un
    /// cambio de escena no destapa lo que no era.
    void zonas(std::vector<CajaF> libres, std::vector<CajaF> tapadas, std::int64_t desde);

    /// Qué tapar en el cuadro de la hora `t`.
    Decision decidir(std::int64_t t) const;
    /// Lo mismo sin poder esperar a la mirada siguiente (la tarjeta «Rostros», que no demora la
    /// imagen): con lo último visto, más grande, y entero si hace rato que no se mira. Tapa menos bien.
    Decision decidirYa(std::int64_t t) const;
    /// De estas caras, en qué orden conviene averiguar si pueden verse: primero las que ya se están
    /// dejando ver (sin mirarlas otra vez se tapan) y después las que hace más que no se miran.
    std::vector<std::size_t> orden(std::int64_t t, const std::vector<Vista>& caras) const;
    /// La hora del último cuadro que miró el detector (-1 si ninguno).
    std::int64_t ultima() const { return ultima_; }
    /// Cuántas caras vio la última vez.
    int cantidad() const { return cantidad_; }

   private:
    struct Paso {
        std::int64_t t;
        CajaF caja;
        double duda = 1;
        bool seguida = false; ///< estaba en la mirada de antes: es la misma cara
        int racha = 0;       ///< cuántas veces seguidas, hasta esta, se la averiguó sin pasar dudaMax
        bool segura = false; ///< con esta y las anteriores alcanza para dejarla ver
    };
    struct Pista {
        std::deque<Paso> pasos;
    };
    bool mostrada(const CajaF& cara, std::int64_t t) const;
    void repasar(std::deque<Paso>& pasos) const;
    int pistaDe(const CajaF& cara, std::int64_t t, const std::vector<bool>& usada) const;

    Ajustes a_;
    std::deque<Pista> pistas_;
    std::deque<std::int64_t> miradas_; ///< las horas de los análisis, en orden
    std::int64_t ultima_ = -1;
    int cantidad_ = 0;
    std::size_t vuelta_ = 0; ///< cuántas veces se miró (el turno de orden())
    std::vector<CajaF> libres_, tapadas_;
    std::int64_t zonasDesde_ = 0;
};

} // namespace ba::rostros
