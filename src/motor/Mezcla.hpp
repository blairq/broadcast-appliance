// ============================================================================
// src/motor/Mezcla.hpp — un bus de audio del motor (bamezcla de baipc; sin él, audiomixer)
//
// Un pipeline propio por bus (PROGRAMA, una pista, los retornos de una salida…):
//
//   batoma <id>:mezcla ! volume (fader, mute) ! level ─┐
//   batoma <id>:mezcla ! volume ! level ───────────────┼─► bamezcla ! [balimitador] ! [ebur128level]
//   …                                                   ┘     ! level ! intersink bus:<nombre>
//                                            (pad: ganancia de escena con fundido)
//   (sin hilo por rama: la entrega de cada entrada deja el audio en la cola de su batoma,
//   sin esperar, y UN repartidor por bus lo empuja a los pads del mezclador; ver
//   src/gst-plugins/ipc/entrega.cpp. Sin baipc, `intersrc <id>:audio`, con su cola que
//   tira lo viejo.)
//
// El PROGRAMA lleva el limitador del máster (balimitador, −1 dBTP de fábrica) y
// el medidor de loudness (ebur128level: momentáneo, corto, integrado, LRA y true
// peak) a la salida, después del limitador: lo que se mide es lo que sale.
//
// - Reloj y base_time del estudio: las horas de las entradas valen tal cual.
// - El mezclador es en vivo aunque no tenga entradas (force-live) y arranca con
//   la primera que llega sin rebobinar (start-time-selection=first).
// - Espera la latencia del estudio más un margen (min-upstream-latency): una
//   entrada lenta que se enchufa andando no llega tarde. El pipeline suma lo que
//   declaran sus elementos (el bloque de salida, el limitador).
// - Las ramas se agregan y se sacan andando, sin cortar las demás.
//
// La ganancia de ESCENA (el audio de una fuente de escena suena solo si su
// escena está al aire) es aparte del fader del operador: va en el pad del
// mezclador y cambia con un fundido.
//
// Con `panorama` (los buses de la Matriz, F3-08) cada rama lleva además un
// `audiopanorama` (balance): con el volumen, una ganancia por canal (ponerCanales).
//
// Con `retornos` el mezclador es `baretornos` (los mix-minus de todos los invitados
// de una salida en un solo bus: ver src/gst-plugins/ipc/retornos.cpp) y no hay cola:
//   batoma <id>:mezcla ! volume ! identity ─► baretornos ! fakesink
//                                (pad: escena y «oyente»)    └► BA.Audio.Return[.<salida>].<n>
// ============================================================================
#pragma once

#include "Edad.hpp"

#include "Piezas.hpp"

#include <gst/gst.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <mutex>
#include <string>
#include "ajustes/Ajustes.hpp"

namespace ba::motor {

class Reloj;

class Mezcla {
   public:
    struct Opciones {
        bool limitador = false; ///< balimitador a la salida (el máster)
        bool loudness = false;  ///< ebur128level a la salida
        bool medidores = true;  ///< un `level` por entrada (los retornos no lo necesitan)
        /// Si no está vacío, el bus sale a ese anillo del gateway (baanillosink) en vez
        /// de a un intersink (p. ej. BA.Audio.Return.1).
        std::string anillo;
        /// ≥ 0: espera esto fijo y no la latencia del estudio (los buses de oído: los
        /// retornos, la escucha «directo»; lo que llega más tarde, no entra).
        std::int64_t latenciaFijaNs = -1;
        /// > 0: la anticipación del limitador (ms; de fábrica la suya, 5). Un bus de oído usa
        /// la mínima: cada ms de anticipación es un ms más de demora en el oído.
        double anticipoLimitadorMs = -1;
        /// Una ganancia por canal en cada rama (ponerCanales): los buses de la Matriz.
        bool panorama = false;
        /// Los retornos de los invitados de una salida (baretornos, plugin baipc): suma una
        /// vez y escribe a cada invitado la suma sin su voz en su anillo (ponerAnillos,
        /// ponerOyente). Cada retorno con su limitador (anticipoLimitadorMs); lo que sale
        /// del bus (la suma entera) no va a ningún lado. Sin `limitador` ni `anillo`.
        bool retornos = false;
    };
    Mezcla(Reloj& reloj, std::string nombre, Opciones op);
    Mezcla(Reloj& reloj, std::string nombre) : Mezcla(reloj, std::move(nombre), Opciones{}) {}
    ~Mezcla();
    Mezcla(const Mezcla&) = delete;
    Mezcla& operator=(const Mezcla&) = delete;

    const std::string& nombre() const { return nombre_; }
    /// Lo que entrega el bus (para otros pipelines: `intersrc producer-name=…`).
    std::string productor() const { return "bus:" + nombre_; }
    bool anda() const { return pipeline_ != nullptr; }
    const std::string& error() const { return error_; }

    /// Suma la entrada `id` (lee `<id>:audio`). Si ya está, nada.
    void agregar(const std::string& id);
    void quitar(const std::string& id);
    bool tiene(const std::string& id) const;
    /// El fader (lineal, 0…4) y el mute del operador.
    void ponerNivel(const std::string& id, double lineal);
    void ponerMute(const std::string& id, bool mute);
    /// La ganancia de escena (0…1) con un fundido de `ms`.
    void ponerEscena(const std::string& id, double ganancia, int ms);
    /// Con `panorama`: la ganancia de cada canal (lineal, 0…8; la Matriz: nivel y pan). Es el
    /// fader (el mayor de los dos) y el balance (baja el otro): exacto para cualquier par.
    void ponerCanales(const std::string& id, double izq, double der);

    /// Con `retornos`: la entrada `id` es la voz del invitado `n` (0 = de nadie): no está en su retorno.
    void ponerOyente(const std::string& id, int n);
    /// Con `retornos`: los que escribe, invitado → anillo. Los que siguen no se cortan.
    void ponerAnillos(const std::map<int, std::string>& anillos);
    /// (Solo retornos) Los retornos que escriben silencio (el programa tapado sin sonido).
    void ponerCallados(const std::set<int>& callados);

    /// El volumen de todo el bus (lineal, 0…1) con un fundido de `ms` (el FTB baja el audio).
    void ponerMaster(double lineal, int ms);
    /// El limitador del máster: prendido y techo (dBTP). false si este bus no lo tiene.
    bool ponerLimitador(bool activo, double techoDb);
    /// El AGC lento hacia el objetivo de loudness, antes del limitador (balimitador agc).
    bool ponerAgc(bool activo, double objetivoLufs);
    /// Lo llama el motor seguido: medidores, latencia, fundidos.
    void tic();
    /// {latencia_ms, pico_db, rms_db, limitador: {activo, techo_db, reduccion_db, agc, agc_db},
    ///  loudness: {momentaneo, corto, integrado, lra, true_peak_db}, entradas: {id: {…}}}
    nlohmann::json estado() const;
    /// Su pipeline con una referencia (para el análisis por elemento); nullptr si no anda.
    GstElement* pipelineRef() const;
    /// El pico del bus (dBFS, el mayor de los canales; -120 sin señal).
    double picoDb() const;
    /// El maestro por canal (L, R), en dB: pico (300 ms) y RMS del último `level` (50 ms).
    void nivelMaestro(double pico[2], double rms[2]) const;
    /// Cuánto después de su hora sale lo que entrega el bus (ns): lo que tiene
    /// que esperar quien lo consume (la escucha, la grabación, el gateway), o
    /// todo le llega tarde.
    std::int64_t latenciaSalidaNs() const;

   private:
    struct Rama {
        GstElement* src = nullptr;
        GstElement* vol = nullptr;
        GstElement* pan = nullptr; ///< audiopanorama (con `panorama`)
        GstElement* nivel = nullptr;
        GstPad* pad = nullptr; ///< el del mezclador
        int oyente = 0;        ///< con `retornos`: de qué invitado es la voz
        double fader = 1.0;
        bool mute = false;
        double escena = 1.0, escenaDesde = 1.0, escenaHacia = 1.0;
        std::int64_t fundidoDesdeNs = 0, fundidoNs = 0;
        double picoDb = -120, rmsDb = -120;
        bool deToma = false;           ///< src es una batoma (sin hilo: la empuja el repartidor del bus)
        std::uint64_t adelantados = 0; ///< los bloques que batoma tiró por llegar más adelantados que su cola
        std::uint64_t adelantadosAvisados = 0;
        std::int64_t avisoAdelantadoNs = 0;
        std::uint64_t tarde = 0; ///< los que batoma tiró porque el mezclador ya había pasado su hora
        std::uint64_t tardeAvisados = 0;
        std::int64_t avisoTardeNs = 0;
    };
    /// Arma el pipeline con `desc` (el constructor).
    void armar(const std::string& desc);
    void aplicarLatencia();
    void soltar(Rama& r);

    Reloj& reloj_;
    MedidorEdad edadSalida_; ///< la edad de lo que sale (medida)
    std::string nombre_, error_;
    GstElement* pipeline_ = nullptr;
    GstElement* mezclador_ = nullptr;
    GstElement* limitador_ = nullptr;
    GstElement* master_ = nullptr;
    double masterDesde_ = 1, masterHacia_ = 1, master_v_ = 1;
    std::int64_t masterDesdeNs_ = 0, masterNs_ = 0;
    nlohmann::json loudness_ = nlohmann::json::object();
    mutable std::mutex mu_;
    unsigned serieRamas_ = 0; ///< sufijo de los nombres de elementos (únicos aunque dos ids se limpien igual)
    bool panorama_ = false;
    std::map<std::string, Rama> ramas_;
    std::int64_t latenciaNs_ = -1;
    std::int64_t salidaNs_ = 0;
    std::int64_t consultaNs_ = 0;
    LatenciaAparte latencia_;
    double picoDb_ = -120, rmsDb_ = -120;
    double picoCanal_[2] = {-120, -120}, rmsCanal_[2] = {-120, -120}; ///< el maestro, por canal
    bool medidores_ = true;
    std::int64_t latenciaFijaNs_ = -1;
};

/// El margen sobre la latencia del estudio que esperan los mezcladores
/// (Configuración → avanzado: «audio.margenMezclaMs», 30 ms de siempre).
inline std::int64_t margenMezclaNs() { return ajustes::msANs("audio.margenMezclaMs", 30); }

/// Lo que espera un bus de OÍDO (retornos, escucha directo/afl/selección) a sus entradas:
/// fijo y corto, no la latencia del estudio (Configuración → avanzado: «audio.oidoMs», 20
/// ms). Es el mecanismo de `latenciaFijaNs`: lo que llega más tarde no entra a ese bus.
/// Al oído le llega eso más el bloque de salida (10 ms), la anticipación del limitador (1)
/// y el margen del sink (2): ~25-30 ms desde la captura (test_lazo_latencia).
inline std::int64_t latenciaOidoNs() { return ajustes::msANs("audio.oidoMs", 20); }

} // namespace ba::motor
