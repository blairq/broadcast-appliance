// ============================================================================
// src/motor/Entrada.hpp — una entrada del motor: su pipeline de GStreamer
//
// Lo mismo que hacía `ba_gst_fuente` adentro de OBS, sin OBS. Arma la cadena
// con los mismos ajustes (JSON) y la termina en dos `intersink`:
//     <id>:video   el video normalizado al lienzo (formato, color, cuadros, píxel cuadrado)
//     <id>:audio   F32, 48 kHz, estéreo
// Los consumidores (la mezcla de audio, la composición, el monitor de la
// entrada) los leen con `intersrc producer-name=…`, en otros pipelines.
//
// AJUSTES (los de ba_gst_fuente):
//   uri              srt://, rtmp://, rtsp://, udp://, http(s)://, file://
//   pipeline         la parte de origen del video, como en gst-launch
//   pipeline_audio   la parte de origen del audio
//   camara, camara_modo   una cámara del equipo por su id estable («1920x1080@30»)
//   microfono        el id estable del micrófono que usa `pipeline_audio` (para esperarlo)
//   rack             el rack de audio (barack fuente=<rack>), primero en la cadena del audio
//   filtros          {"video":[…], "audio":[…], "alfa":bool} (JSON o texto JSON)
//   filtros_audio    [… ] (los de audio, aparte)
//   normalizar (true), audio (true), estudio (true), latencia, desfase (ms, audio y video),
//   desfase_audio (ms, solo el audio: la «sincronía» de la app), desfase_video (ms, solo
//   el video: la tarjeta «retardo»), ntp_sync (true)
//   superres, superres_motor, superres_modelo   (la superresolución vieja: un filtro más)
//   nombre           el que se muestra en la placa «sin señal» (de fábrica, el id)
//
// TIPOS (lo que antes daba OBS; arman la cadena solos, con transparencia):
//   tipo=color     color (#RRGGBB o #AARRGGBB), ancho, alto (de fábrica, el lienzo)
//   tipo=imagen    archivo (PNG, JPEG…; con su alfa)
//   tipo=texto     texto, fuente («Sans»), tamano (pt, 48), negrita, color, contorno,
//                  color_contorno, alineacion (izquierda|centro|derecha), vertical
//                  (arriba|centro|abajo), ancho, alto. Fondo transparente.
//   tipo=pantalla  indice (la pantalla), cursor (true)
//   tipo=app       la app le empuja cuadros BGRA (`empujar`): gráficos, chat, subtítulos.
//                  El último cuadro sigue saliendo hasta que llega otro (imagefreeze).
//   medio (false)    un archivo con controles (play/pausa/ir a/bucle): `local_file`,
//                    `looping`, `clear_on_media_end`
//
// LA HORA: una entrada en vivo usa el reloj y el base_time del estudio: sus
// horas valen tal cual en la mezcla. No espera al reloj: entrega apenas tiene
// (intersink sync=false); los mezcladores esperan la latencia del estudio.
// Un archivo marca su propio ritmo (identity sync=true) con su propio base_time
// (cada salto lo cambia) y el pad que entrega lleva la diferencia (offset).
//
// LA PLACA (M5.1): el video en vivo pasa por un pipeline aparte que nunca se
// rearma: `intersrc <id>:crudo:video ! input-selector ! intersink <id>:video`,
// con la placa «<nombre> — sin señal» en la otra entrada del selector. El
// selector no espera (deja pasar cada cuadro apenas llega); el vigilante de tic
// pasa a la placa si no llega nada por `entradas.sinSenal` (3 s de fábrica) y
// la sonda de la entrada vuelve a la señal con el primer cuadro (sin cuadro
// congelado ni negro). Antes era un fallbackswitch: retenía cada cuadro. Los
// archivos no la llevan (parados no se ven).
//
// Se rearma sola: el dispositivo que no está se espera (vigía de dispositivos),
// un error se reintenta con espera creciente (0,2 / 0,5 / 1 / 2 s), y una
// entrada en vivo que deja de dar datos 10 s sin error se rearma.
// ============================================================================
#pragma once

#include <limits>

#include "Piezas.hpp"
#include "diag/RitmoCuadros.hpp"
#include "diag/SondasCuadros.hpp"
#include "ReglasEntrada.hpp"
#include "Sondas.hpp"
#include "Trabajos.hpp"

#include <gst/gst.h>

#include <nlohmann/json.hpp>

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace ba::motor {

struct Rotulo; // Entrada.cpp: un texto para dibujar

/// Los mensajes de nuestros elementos de una entrada («ba-rostros» de
/// barostros, «ba-seguir» de baseguir…): el nombre, el JSON de su campo `json` y
/// el cuadro si lo trae (puede ser nulo; quien lo quiera conservar le suma una
/// referencia). Se llama en el bucle del motor, con la entrada tomada: hay que
/// devolver enseguida. Varios pueden escuchar.
using AvisoElemento = std::function<void(const std::string& entrada, const std::string& nombre, const std::string& json,
                                         GstSample* cuadro)>;
/// Devuelve un número para dejar de escuchar.
int escucharElementos(AvisoElemento aviso);
void dejarDeEscuchar(int id);
/// Cuánto espera la placa de una entrada sin uso antes de desarmarse (sus hilos
/// y su trabajo). Desarmarla y rearmarla cuesta una negociación D3D12: con poco
/// tiempo, cada cambio de escena la rearma. Configuración: «Placa de entradas sin uso».
void ponerReposoPlaca(int segundos);
/// Configuración → Cámaras y entradas: cuánto sin cuadros hasta la placa «sin
/// señal» (rige al armar cada entrada), cuánto sin datos ni error hasta
/// rearmarla, y la espera más larga entre reintentos de una que no arma.
void ponerAjustesEntradas(int sinSenalMs, int rearmarSinDatosS, int reintentoMaxMs);

class Reloj;

/// Cómo nace una Entrada (lo decide el motor ANTES de que se arme, en el trabajador): sin
/// esto una entrada nacía «en uso» y armaba su placa (dos hilos: intersrc e imagefreeze) y
/// su cadena andando, aunque fuera un lugar vacío que nadie mira; el motor la ponía sin uso
/// a los 200 ms, y la placa recién se desarmaba a los 2 minutos (con cupo 200, ~530 hilos al
/// arrancar). `sinGente(canal)`: ¿el canal de anillo que lee es un lugar vacío?
struct InicioEntrada {
    bool enUso = true;
    std::function<bool(const std::string& canal)> sinGente;
};

class Entrada {
   public:
    using Inicio = InicioEntrada;
    Entrada(Reloj& reloj, const Lienzo& lienzo, std::string id, const nlohmann::json& ajustes, const Inicio& inicio = {});
    ~Entrada();
    Entrada(const Entrada&) = delete;
    Entrada& operator=(const Entrada&) = delete;

    const std::string& id() const { return id_; }
    /// Cambia los ajustes: rearma solo si hace falta (las propiedades vivas de los filtros, en vivo).
    /// Ajustes nuevos. Rearmar va al trabajador (ver trabajar); `despues` se llama
    /// desde ese hilo al terminar (el motor lo usa para aplicar lo que cambió).
    void actualizar(const nlohmann::json& ajustes, std::function<void()> despues = {});
    /// LO QUE TARDA (armar, desarmar, ajustes, controles) va a un trabajador, en
    /// orden y con el candado de la entrada: el bucle del motor no espera a una
    /// entrada ocupada, la saltea (tic) o usa lo último que supo (estado). `antes` corre en
    /// el mismo trabajador pero SIN el candado (lo lento que no toca la entrada).
    void trabajar(std::function<void()> f, std::function<void()> antes = {});
    bool ocupada() const { return ocupadas_.load() > 0; }
    /// Espera los trabajos pendientes (al morir: no desde el hilo del motor).
    void esperarTrabajos();
    /// Lo llama el hilo de las entradas del motor (~20 veces por segundo, sin el candado
    /// del motor): bus, reintentos, vigías, latencia.
    void tic();
    /// Lo último que se supo de la entrada (lo arma refrescarEstado). Barato: no toca
    /// GStreamer, así el motor lo puede pedir con su candado tomado (la foto).
    nlohmann::json estado() const;
    /// Arma el estado de nuevo (busca sus filtros, lee lo que informan): toca los
    /// candados de GStreamer, así que NUNCA con el candado del motor (lo llama el hilo
    /// del informe del motor, o Motor::estado antes de tomarlo). Ocupada: lo deja como estaba.
    void refrescarEstado() const;
    /// Su pipeline con una referencia (análisis y pruebas); nullptr si no anda.
    GstElement* pipelineRef() const;
    /// Una propiedad de un elemento de la cadena (por nombre: ba_f_<id>, ba_fa_<id>), en vivo.
    std::string propiedad(const std::string& elemento, const std::string& prop, const std::string& valor);
    /// Las propiedades legibles de un elemento de la cadena (vacío si no está).
    nlohmann::json leerPropiedades(const std::string& elemento) const;
    /// Análisis por elemento (Sondas.hpp): empezar pone las sondas en su pipeline;
    /// terminar las saca y devuelve cuánto agregó cada elemento y en qué memoria va. Si
    /// la entrada se rearmó en el medio, lo medido hasta ahí con `rearmada: true`.
    void analizarEmpezar();
    nlohmann::json analizarTerminar();
    /// El canal de control: un evento «ba/control» (GST_EVENT_CUSTOM_DOWNSTREAM_OOB)
    /// con estos campos recorre la cadena; cada elemento que lo entiende lo usa.
    /// Se recuerda (se suma a lo anterior): una cadena rearmada lo recibe de nuevo.
    void control(const nlohmann::json& campos);

    /// tipo=app: los cuadros los empuja la app (Motor::empujarCuadro).
    bool deApp() const { return deApp_; }
    bool daVideo() const;
    /// ¿La está mostrando alguien (una composición o una vista)? Si no, deja pasar
    /// 2 cuadros por segundo antes de los filtros (ver Motor::actualizarUso) y, al
    /// rato, desarma la placa (sus hilos); se rearma apenas alguien la usa.
    void ponerEnUso(bool si);
    bool enUso() const { return enUso_; }
    /// LUGARES VACÍOS EN REPOSO: el canal de anillo que lee (el video si tiene, si no el
    /// audio; "" si no lee un anillo tal cual). El motor le dice si en ese canal hay
    /// alguien (Motor::ponerLugares): sin nadie, su pipeline queda armado en READY (sin
    /// hilos ni trabajo) y pasa a PLAYING cuando llega alguien. Una de video que se está
    /// mostrando sigue andando (la placa del lugar vacío se ve).
    std::string canalAnillo() const;
    void ponerSinGente(bool si);
    bool enReposo() const { return dormida_.load(); }
    bool daAudio() const;
    /// El nivel del audio que entrega (después de su cadena), por canal y en dB:
    /// pico (lo más alto de 300 ms) y RMS (300 ms); -100 si hace más de 1 s que no llega.
    void nivelAudio(float pico[2], float rms[2]) const;
    std::string productorVideo() const { return id_ + ":video"; }
    /// La toma ENTERA, antes del recorte del PTZ digital (para verla al lado de lo
    /// recortado y manejar el recorte encima). Sin filtro PTZ, la misma de siempre.
    std::string productorEntera() const { return hayEntera_ ? id_ + ":entera:video" : productorVideo(); }
    /// ¿Está mostrando la placa «sin señal»?
    bool enPlaca() const;
    /// ¿Su señal está LLEGANDO? Recién armada (o rearmada al volver a usarse) en la placa y
    /// sin ningún cuadro de la señal todavía, dentro de kEsperaSenalUs. Lo que mira el
    /// TAKE para no sacar al aire una escena con la placa en el lugar de un invitado que
    /// llega un instante después (Composicion::Opciones::esperarEntrada). Sin candado.
    bool esperandoSenal() const;
    /// No da video (un micrófono, un tono): su capa en una escena nunca va a tener cuadro y
    /// el TAKE no la espera. Sin candado.
    bool sinVideo() const { return !daVideoSinCandado_.load(); }
    /// tipo=app con «espera»: false, a la que todavía no se le empujó nada (un zócalo que nadie
    /// lanzó), o una imagen sin archivo elegido: no se ve y puede no dar cuadros nunca, así que
    /// el TAKE no la espera. Sin candado.
    bool sinEstrenar() const { return opcional_.load() && !estrenada_.load(); }
    static constexpr std::int64_t kEsperaSenalUs = 10'000'000;
    /// Lo que dura al aire un cuadro de la placa (sale a 1 cps) y un margen para la composición.
    static constexpr std::int64_t kPlacaCuadroUs = 1'100'000;
    std::string productorAudio() const { return id_ + ":audio"; }
    /// Lo que pide de latencia (ns, 0 si no midió) y si pasa el tope del estudio.
    std::int64_t latenciaPropia() const { return pide_.load(); }
    bool llegaTarde() const { return llegaTarde_.load(); }
    /// Lo que tarda su audio desde la captura hasta salir de la entrada, p95 de ~10 s (ms;
    /// NaN sin medir): si llega a tiempo a los buses de oído (Motor, F2-01).
    double edadAudioP95Ms() const;

    /// tipo=app: un cuadro nuevo (BGRA, `stride` bytes por fila). false si no es de ese tipo.
    bool empujar(const std::uint8_t* bgra, int ancho, int alto, int stride);

    // --- Medios (medio = true) ---
    /// play, pausa, reiniciar, parar. "" o el error.
    std::string controlMedio(const std::string& accion);
    void irA(std::int64_t ms);
    /// none, playing, paused, stopped, ended, error
    std::string estadoMedio() const;
    bool esMedio() const { return medio_; }
    std::int64_t tiempoMs() const;
    std::int64_t duracionMs() const;

   private:
    void leer(const nlohmann::json& a);
    nlohmann::json estadoFiltros() const;
    /// Guarda la propiedad `estado` de los elementos que la tienen (antes de desarmar).
    void guardarEstados();
    bool enviarControl();
    void armar();
    void desarmar();
    void programarReintento();
    void procesarMensaje(GstMessage* m);
    void medirLatencia();
    /// true: no llegan datos y se encargó rearmarla (un lugar de la conferencia no: se avisa).
    bool vigilarDatos();
    void irANs(std::int64_t ns);
    void corregirOffset();
    void armarSalida();
    std::string textoPlaca() const; ///< con mu_ tomado
    /// Rotula la placa (queda en el caché): sin mu_, en el trabajador, antes de armarSalida.
    void rotularPlaca();
    std::atomic<bool> rearmando_{false}; ///< la rearmada de la placa ya está pedida al trabajador
    void sondearEventos(GstElement* e, const std::string& filtro);
    bool enPlacaSinLock() const;
    void desarmarSalida();
    /// El productor que escribe la cadena (la que se rearma): el crudo si hay placa.
    bool hayEntera_ = false; ///< la cadena tiene la derivación antes del PTZ (productorEntera)
    std::string productorCrudoVideo() const { return conPlaca_ ? id_ + ":crudo:video" : id_ + ":video"; }
    static GstPadProbeReturn alSalir(GstPad* pad, GstPadProbeInfo* info, gpointer d);

    Reloj& reloj_;
    Lienzo lienzo_;
    std::string id_;
    /// timed: leerPropiedades no espera más de un instante (ver ahí).
    mutable std::timed_mutex mu_;
    /// Sus trabajos, en orden, en los hilos compartidos del motor (Trabajos.hpp): sin un
    /// hilo por entrada (eran std::async encadenados).
    FilaDeTrabajo fila_;
    std::atomic<int> ocupadas_{0};
    std::atomic<bool> usoPendiente_{false}; ///< ponerEnUso llegó con la entrada ocupada: lo hace tic
    void ponerEnUsoYa();                     ///< con mu_ tomado
    // El reposo de un lugar vacío (ponerSinGente).
    std::atomic<bool> sinGente_{false};
    std::atomic<bool> reposoPendiente_{false}; ///< llegó con la entrada ocupada: lo hace tic
    std::atomic<bool> reposoEncargado_{false}; ///< el cambio ya está pedido al trabajador
    std::atomic<bool> dormida_{false};         ///< el pipeline está en READY por el reposo
    std::uint64_t despiertaNs_ = 0, datosAlDespertar_ = 0; ///< para medir el primer dato al despertar
    bool quiereDormir() const { return sinGente_.load() && !(daVideo() && enUso_.load()) && !medio_; }
    void aplicarReposoYa(); ///< con mu_ tomado: encarga el cambio si hace falta
    void cambiarReposo();   ///< en el trabajador
    /// El lector común (bavideoanillocomun): pocos cuadros si nadie la mira.
    void ponerCpsDelAnillo();
    // Los anillos que lee el lector común (leer): sin la cola de atrás.
    bool anilloComunV_ = false, anilloComunA_ = false;
    mutable std::mutex canalesM_;
    std::string canalVideo_, canalAudio_; ///< bajo canalesM_
    /// ¿Lee de un anillo del gateway (un lugar de la conferencia, el remoto, la grilla)? Su
    /// video y su audio (cada rama por su lado) traen la hora del estudio.
    bool videoDeAnillo() const;
    bool audioDeAnillo() const;
    /// Cuántos cuadros guarda la cola de antes de los filtros: los de la ventana de latencia
    /// del estudio si lee un anillo (los invitados), si no 1 (el último).
    int cuadrosDeVentana() const;
    std::string controlMedioYa(const std::string& accion);
    void irAYa(std::int64_t ms);
    nlohmann::json estadoYa() const;
    void controlYa(const nlohmann::json& campos);
    std::string propiedadYa(const std::string& elemento, const std::string& prop, const std::string& valor);
    void actualizarYa(const nlohmann::json& ajustes); ///< con mu_ tomado
    /// Lo que obliga a rearmar (todo menos las propiedades vivas de los filtros). Con mu_ tomado.
    std::string firmaDeArmado() const;
    mutable std::mutex anteriorM_;
    mutable nlohmann::json estadoAnterior_;  ///< bajo anteriorM_: el último estado (para cuando está ocupada)
    mutable std::string medioAnterior_ = "none";
    mutable std::atomic<std::int64_t> tiempoAnteriorMs_{0}, duracionAnteriorMs_{0};
    mutable std::mutex propiedadesM_;
    mutable std::map<std::string, nlohmann::json> propiedadesLeidas_; ///< bajo propiedadesM_

    // Lo pedido
    std::string uri_, descripcion_, descripcionAudio_, camara_, camaraModo_, microfono_, rack_;
    /// El modo con que se abrió la cámara (ModoVideo::json + porque, automatico); null si no es cámara.
    nlohmann::json modoCamara_;
    std::string filtrosJson_, superresMotor_, superresModelo_;
    /// tipo=ventana: la aplicación y el título (la ventana viva se busca en cada armado, Capturas).
    std::string ventanaApp_, ventanaTitulo_;
    bool ventanaCursor_ = true;
    /// La tarjeta Normalizar (una fuente que declara mal su color o su entrelazado):
    /// `colorReal_` es la colorimetría de verdad ("R:M:T:P", la de GstVideoColorimetry),
    /// que se impone en las caps ANTES de convertir o subir a la GPU; `desentrelazar_`
    /// "auto" (lo que diga la señal) | "no" | un método de `deinterlace` (yadif, linear…);
    /// `campo_` "auto" | "tff" | "bff".
    std::string colorReal_, desentrelazar_ = "auto", campo_ = "auto";
    /// Una entrada de red: `rtsp_transporte` (tcp|udp), `tls_ca` (raíces para TLS) y
    /// `reconectar_s` (primera espera al caerse). Ver OrigenRed.hpp.
    std::string transporteRtsp_, tlsCa_;
    int reconectarMs_ = 1000;
    std::int64_t rearmePedidoNs_ = 0; ///< el último rearme por un cambio de configuración (no por una caída)
    std::vector<Filtro> filtrosV_, filtrosA_;
    bool alfa_ = false, normalizar_ = true, conAudio_ = true, estudio_ = true, ntpSync_ = true, superres_ = false;
    std::int64_t latenciaMs_ = 0, desfaseMs_ = 0, desfaseAudioMs_ = 0, desfaseVideoMs_ = 0;
    bool medio_ = false, bucle_ = false, limpiarAlTerminar_ = true;
    bool deApp_ = false;   ///< tipo=app: los cuadros los empuja la app
    bool estatica_ = false; ///< color, imagen, texto, app: no se caen (sin placa «sin señal»)
    bool fija_ = false;     ///< color, imagen, texto: la imagen no cambia (los cps no importan)
    std::atomic<bool> opcional_{false};  ///< tipo=app con «espera»: false, o imagen sin archivo (sinEstrenar)
    std::atomic<bool> estrenada_{false}; ///< tipo=app: ya recibió un cuadro (sinEstrenar)
    int appAncho_ = 0, appAlto_ = 0;
    std::string firma_; ///< lo que obliga a rearmar

    // Lo armado
    GstElement* pipeline_ = nullptr;
    std::unique_ptr<Sondas> sondas_;   ///< el análisis en curso (nullptr = ninguno)
    std::unique_ptr<Sondas> sondasSalida_; ///< y el de su salida (la de la placa: input-selector)
    nlohmann::json analisisCortado_;   ///< lo medido si se rearmó durante el análisis
    GstElement* salidaV_ = nullptr; ///< el pipeline fijo con la placa (input-selector)
    bool conPlaca_ = false;          ///< lleva placa (aunque esté desarmada por falta de uso)
    std::int64_t sinUsoDesdeUs_ = 0; ///< desde cuándo nadie la usa (0: la usan)
    int revisarTareas_ = 0;          ///< vueltas en que todavía se buscan fuentes terminadas (soltarTareasTerminadas)
    std::string nombre_;
    std::string error_, errorAnotado_;
    std::string cadenaRegistrada_; ///< la última cadena que se anotó en el registro
    std::uint64_t errorAnotadoNs_ = 0;
    std::vector<std::string> avisos_;
    bool esperaDispositivo_ = false;
    bool esperaPermiso_ = false; ///< macOS: falta que la persona conteste el aviso (Permisos.hpp)
    std::uint64_t genVista_ = 0, esperaDesdeNs_ = 0;
    std::uint64_t reintentoNs_ = 0;
    int reintentos_ = 0;
    std::uint64_t rackFaltaDesde_ = 0;
    /// (GPU) La señal llegó entrelazada: se rearma con gldeinterlace (lo marca la sonda del origen).
    std::atomic<bool> entrelazada_{false}, rearmarEntrelazada_{false};
    GstClockTime baseAplicada_ = GST_CLOCK_TIME_NONE; ///< (medios) el base_time con que se puso el offset
    /// Lo en vivo que trae sus propias horas (no las del estudio): la corrección, por rama
    /// (una cámara de prueba con horas desde 0 y un micrófono con las buenas).
    std::int64_t realineadoV_ = 0, realineadoA_ = 0;
    double medVAntes_ = 0, medAAntes_ = 0; ///< la medida anterior (se corrige solo si el corrimiento es estable)
    bool ntpApagadoSolo_ = false;

    // Medios
    std::string estadoMedio_ = "none";
    std::int64_t buscarNs_ = -1;
    bool segmentoListo_ = false;
    /// Un archivo que dice que anda y no entrega: se anota una vez, con lo que hace falta para
    /// saber por qué (no se rearma solo). Con mu_ tomado, desde tic.
    void vigilarMedio(std::uint64_t datos);
    std::uint64_t medioDatos_ = 0, medioQuietoNs_ = 0; ///< lo último visto y desde cuándo no cambia (0: sin contar)
    bool medioAvisado_ = false;

    // Lo que se mide al salir (hilos de GStreamer)
    mutable std::mutex medMu_;
    std::deque<double> edades_;  ///< lo viejo que salen los últimos cuadros (ms; sin video, los bloques de audio)
    std::deque<double> edadesA_; ///< lo viejo que salen los bloques de audio (ms)
    std::uint64_t cuadros_ = 0, bloques_ = 0;
    nlohmann::json control_ = nlohmann::json::object(); ///< bajo mu_
    std::map<std::string, std::string> estados_; ///< elemento → su `estado` (sobrevive al rearmado)
    bool controlEnviado_ = false;
    std::uint64_t ultimoDatoNs_ = 0;
    /// El pico del audio que entrega la entrada (después de su cadena: filtros y rack),
    /// lineal, el más alto de los últimos 300 ms. Bajo medMu_.
    float picoAudio_ = 0;
    std::uint64_t picoAudioNs_ = 0;
    /// Lo mismo por canal (L, R) y el RMS por canal integrado a 300 ms (cuadrado
    /// medio, lineal): los vúmetros del Mezclador. Bajo medMu_.
    float picoCanal_[2] = {0, 0};
    std::uint64_t picoCanalNs_[2] = {0, 0};
    double cuadradoCanal_[2] = {0, 0};
    nlohmann::json origen_ = nlohmann::json::object(); ///< cómo llega la señal (antes de normalizar)
    nlohmann::json dispositivoAudio_ = nlohmann::json::array(); ///< los buffers del dispositivo de audio (BuffersAudio.hpp)
    nlohmann::json sale_ = nlohmann::json::object();   ///< cómo sale
    double declaradoMs_ = 0, edadP50_ = 0, edadP95_ = 0, edadP90_ = 0, edadP98_ = 0;
    /// La clase de sincronía: estudio_ = sincronizada con la sala (pide latencia al estudio);
    /// si no, «con su propia demora». claseExplicita_: la eligió el operador (si no, la de su tipo).
    bool claseExplicita_ = false;
    /// Con su propia demora: lo que se le corre la hora (audio y video juntos) para entrar al
    /// plazo del compositor sin arrastrar a las demás. Cambia con histéresis.
    std::int64_t retrasoPropioNs_ = 0, propioCandidatoNs_ = -1, propioDesdeNs_ = 0;
    /// Las edades de la ventana se midieron con el retraso propio de ahora (después de cambiarlo
    /// se espera una ventana nueva: mezclar el p90 viejo con el retraso nuevo lo hacía crecer solo).
    bool edadesConRetraso_ = true;
    std::int64_t retrasoMedidoNs_ = 0; ///< el retraso propio con que se midió el p90 de ahora
    /// Las mismas edades, el video y el audio por separado (la página Latencias): NaN = sin
    /// datos (una edad NEGATIVA vale: con desfase hacia adelante el cuadro sale con hora futura).
    double edadVP50_ = std::numeric_limits<double>::quiet_NaN(), edadVP95_ = std::numeric_limits<double>::quiet_NaN(),
           edadAP50_ = std::numeric_limits<double>::quiet_NaN(), edadAP95_ = std::numeric_limits<double>::quiet_NaN();
    std::uint64_t consultaNs_ = 0;
    LatenciaAparte latencia_; ///< la consulta de latencia, en su propio hilo
    std::shared_ptr<Rotulo> rotulo_; ///< un rótulo de texto: lo que dibuja (textoDibujado)
    /// Los eventos «ba/*» que salen de cada filtro (sondas en sus pads): para
    /// ver en la vista de video cómo se hablan las tarjetas. filtro -> "abajo:ba/rostros" -> {cuántos, último}.
   public:
    struct Eventos {
        std::mutex mu;
        std::map<std::string, std::map<std::string, std::pair<std::uint64_t, std::int64_t>>> c;
    };

   private:
    std::shared_ptr<Eventos> eventos_ = std::make_shared<Eventos>();
    std::atomic<bool> enUso_{true};
    std::atomic<bool> placaActiva_{false};          ///< el conmutador de la salida está en la placa
    std::atomic<std::int64_t> ultimoPrimarioUs_{0}; ///< el último cuadro de la señal que llegó a la salida (vigilante de «sin señal»)
    std::atomic<std::int64_t> salidaArmadaUs_{0};   ///< cuándo se armó la salida (esperandoSenal)
    std::atomic<bool> senalTrasArmar_{false};       ///< llegó un cuadro de la señal desde que se armó
    std::atomic<std::int64_t> ultimaPlacaUs_{0};    ///< cuándo pasó al aire el último cuadro de la placa
    std::atomic<bool> salidaArmada_{false};         ///< salidaV_ armada (se lee sin candado)
    std::atomic<bool> llevaPlaca_{false};           ///< conPlaca_ (se lee sin candado)
    std::atomic<bool> daVideoSinCandado_{false};    ///< daVideo() al leer los ajustes (sinVideo)
    std::atomic<bool> daAudioSinCandado_{false};    ///< daAudio() al leer los ajustes (estado: «audio»)
    /// El freno del realineo (ver medirLatencia): cuándo se corrigió cada rama,
    /// para qué lado, y hasta cuándo no se la toca si va y viene.
    struct Realineo {
        std::int64_t ultimoUs = 0, quietoHastaUs = 0;
        double ultimo = 0;
    };
    Realineo realineoV_, realineoA_;
    std::atomic<std::int64_t> ultimoPasoUs_{0}; ///< el último cuadro que pasó estando sin usar
    /// Lo mismo para un archivo, que se cuenta por la hora de sus cuadros (ver la sonda en armar).
    static constexpr int kLibresMedio = 30;
    std::atomic<int> libresMedio_{kLibresMedio};      ///< los que pasan siempre: al armar y tras cada salto
    std::atomic<std::uint64_t> ultimoPtsMedio_{0};    ///< la hora del último que pasó
    std::string origenRed_; ///< el origen de red compartido que usa («origen:<n>»; ver OrigenRed.hpp)
    VigiaDatos vigiaDatos_; ///< con mu_ tomado (ReglasEntrada.hpp)
    std::atomic<std::int64_t> pide_{0};
    std::atomic<bool> llegaTarde_{false};
    /// Los cuadros de video que salen de la entrada ya pasados de su hora para el compositor
    /// (más viejos que su latencia + un cuadro: no se van a ver; los tira el compositor). Desde
    /// que se creó la entrada; el plazo lo pone medirLatencia (0 = todavía no se sabe).
    std::atomic<std::uint64_t> tardeV_{0};
    std::atomic<std::int64_t> plazoTardeNs_{0};
    /// SONDAS: el ritmo de las horas de los cuadros que salen (µs del estudio: parejas si la hora
    /// es la del contenido) y el de cuándo salen (en ráfaga tras un cuadro clave atrasado).
    BA_SONDA(ba::diag::RitmoCuadros ritmoHora_; ba::diag::RitmoCuadros ritmoSale_;)
};

} // namespace ba::motor
