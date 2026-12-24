// ============================================================================
// src/app/oficio/Oficio.hpp — la herramienta central de cada oficio (modelo, sin Qt)
//
// El torneo de quien transmite deportes, el cancionero de una iglesia, el plan de la clase
// de un docente… Cada uno es un documento JSON y tres funciones:
//
//   aplicar   una acción («resultado», «siguiente») cambia el documento, o devuelve el error
//             y no cambia nada (el documento se restaura afuera, en `hacer`);
//   vista     lo que se muestra, ya calculado (la tabla, la llave, el quórum). Lo que cuelga
//             de «privado» es del operador; el resto es público y sale en la página del evento
//             (docs/funciones/OFICIOS.md);
//   rotulos   qué cambia con eso en la imagen y en el teleprompter; se manda solo si cambió:
//               {grafico, valores}   los valores de ese gráfico en las escenas que lo tienen
//               {ocultar: grafico}   lo saca de la pantalla
//               {vaciar: grafico}    lo saca y además le borra lo que el oficio le había puesto: sin datos
//               {prompter: texto, titulo}  lo que lee quien conduce
//               {escena: nombre, para}  la saca al aire, una vez por pedido (al abrir el programa no, salvo
//                                    «alAbrir»). `para`: de qué es (el id de la persona); si cambia, se
//                                    pide de nuevo aunque la escena sea la misma (PedidoDeEscena.hpp).
//                                    `cuidar`: mientras lo pida, no deja al aire otra que tenga cámaras
//             Con {grafico}, {ocultar} o {vaciar}: `fuente` (solo esa), `soloAlAire` (solo en la escena que se
//             ve; sin eso, en todas: así ya está bien cuando sale) y `avisar` (decir si no está).
//   archivo   (opcional) un texto para guardar en la carpeta del evento (la minuta, la planilla).
//
// Deshacer es común a los diez (Mesa, Vuelta.hpp): ningún tipo lo escribe; si quiere, le pone nombre a lo
// que se hizo (`dice`).
//
// Cada tipo vive en su archivo (oficio/Torneo.cpp…) con su prueba (tests/test_oficio_torneo.cpp).
// La ventana (qml/interfaces/trabajo/), el asistente (herramienta MCP «oficio») y los tests
// usan las mismas acciones: ninguna regla vive en el QML. Todo es puro: la hora la pasa quien
// llama, así se prueba sin esperar.
// ============================================================================
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace ba::app::oficio {

using json = nlohmann::json;

/// Lo de afuera que una acción puede necesitar.
struct Momento {
    std::int64_t ahoraMs = 0;          ///< reloj de pared
    std::int64_t grabaDesdeMs = 0;     ///< cuándo empezó la grabación; 0 = no se graba
    std::int64_t transmiteDesdeMs = 0; ///< cuándo se salió en vivo; 0 = no se transmite
    std::int64_t retardoMs = 0;        ///< cuánto más tarde ve esto quien mira el vivo
    std::string grabaArchivo;          ///< el primer tramo de lo que se está grabando (comun/Tramos.hpp), o ""
    std::string escena;                ///< la que está al aire
    std::string dia;                   ///< hoy, «YYYY-MM-DD» (el de la máquina)
    std::string hora;                  ///< «HH:mm»
    int diaSemana = 0;                 ///< 1 = lunes … 7 = domingo
    unsigned azar = 0;                 ///< para sortear
    /// La acción viene del asistente o de un teléfono, y no de la ventana: hay cosas que decide una persona.
    bool deAfuera = false;
    bool porTelefono = false; ///< y es un teléfono emparejado, no el asistente
    /// La medianoche de un día «YYYY-MM-DD» en el huso del evento, en ms de época. Puede faltar.
    std::function<std::int64_t(const std::string& dia)> medianoche;
    std::string tema;       ///< el tema elegido para la interfaz de esta versión, o ""
    std::string carpetaWeb; ///< la carpeta Web del evento abierto (UTF-8), o "": ahí quedan las imágenes
};

struct Oficio {
    const char* tipo;
    json (*vacio)();
    std::string (*aplicar)(json& d, const std::string& accion, const json& a, const Momento& m);
    json (*vista)(const json& d, const Momento& m);
    json (*rotulos)(const json& vista);
    /// Las acciones, para el asistente: {accion: «qué hace y qué campos lleva»}.
    json (*acciones)();
    /// La clave del documento que comparten todos los proyectos de la instalación (el
    /// cancionero), o "".
    const char* compartido;
    /// Un texto para llevar: {nombre: «minuta.txt», texto}; null si no hay nada que guardar.
    json (*archivo)(const json& d, const std::string& cual, const Momento& m) = nullptr;
    /// La vista entera para el asistente y los teléfonos, sin lo que solo se ve en la ventana. Sin esto, va igual.
    json (*paraAfuera)(json vista) = nullptr;
    /// Por qué «deshacer» no puede volver de `ahora` a `antes`; "" si puede. Sin esto, siempre puede.
    std::string (*noVuelve)(const json& ahora, const json& antes, const Momento& m) = nullptr;
    /// (Opcional) Qué se hizo, en pocas palabras, para «Deshacer: …» («el gol de Pérez», «el precio de la
    /// milanesa»). Sin esto, o si da "", se nombra sola la cosa que cambió (Vuelta.hpp).
    std::string (*dice)(const std::string& accion, const json& a, const json& antes, const json& despues) = nullptr;
    /// (Opcional) Lo que se puede hacer con una tecla o un pedal aunque el programa esté atrás:
    /// [{accion, nombre, datos?, id?}]. `nombre` es lo que se lee al elegir la tecla y al apretarla («Tapar la
    /// pantalla»); `id`, para que una misma acción tenga dos teclas con datos distintos. La tecla de fábrica
    /// va en Config/atajos.json de cada plantilla, con la acción «oficio_<id o accion>».
    json (*teclas)() = nullptr;
};

const std::vector<Oficio>& oficios();
const Oficio* buscar(const std::string& tipo);

/// Aplica la acción sobre una copia: si falla, `d` queda como estaba. "" o el error.
std::string hacer(const Oficio& o, json& d, const std::string& accion, const json& a, const Momento& m);
/// La vista sin «privado»: lo que se puede publicar.
json publico(json vista);
/// El documento con lo que le falte según `vacio` (un archivo viejo o editado a mano no rompe nada).
json completar(const Oficio& o, json d);

/// Un oficio con su documento y lo que se hizo: lo que maneja el programa.
class Mesa {
   public:
    explicit Mesa(const Oficio& o, json d = nullptr) : o_(&o), d_(completar(o, std::move(d))) {}
    const Oficio& oficio() const { return *o_; }
    const json& datos() const { return d_; }
    /// Lo mismo que `oficio::hacer`, y además «deshacer»: la última acción que cambió algo, o la que diga
    /// `paso` (el `id` de `pasos`), sin tocar lo que se hizo después. En los datos de cualquier acción:
    ///   `sinDeshacer`  no cuenta para deshacer (lo que la ventana hace sola);
    ///   `sinVuelta`    y además se olvida todo lo anterior (se borraron los datos de alguien).
    std::string hacer(const std::string& accion, const json& a, const Momento& m);
    /// ¿Hay algo para deshacer, y se puede (`Oficio::noVuelve`)?
    bool puedeDeshacer(const Momento& m) const;
    /// Lo que se puede deshacer, lo último primero: [{id, accion, que, ms}]. `que` puede ser "".
    json pasos(std::size_t hasta = 8) const;
    /// La vista del tipo, con `privado.puedeDeshacer` y `privado.pasos`.
    json vista(const Momento& m) const;
    /// Los pasos para guardarlos, y para retomarlos al volver a abrir: solo si el documento es el mismo y
    /// son de hace menos de medio día.
    json paraGuardar() const;
    void retomar(const json& guardado, std::int64_t ahoraMs);
    /// Escribe en `carpeta` el texto `cual` del tipo (`Oficio::archivo`). Su ruta, o vacía si no hay.
    std::filesystem::path guardarArchivo(const std::filesystem::path& carpeta, const std::string& cual,
                                         const Momento& m) const;

   private:
    /// Un paso: `vuelta` es lo que hay que aplicarle al documento que dejó para tener el de antes (JSON
    /// Patch: el documento entero, treinta veces, pesa).
    struct Paso {
        int id = 0;
        std::string accion, que;
        std::int64_t ms = 0;
        json vuelta;
        bool solo = false; ///< lo hizo la ventana sola: no se ofrece, pero la cadena lo necesita
        bool deAfuera = false; ///< lo pidió un teléfono o el asistente: desde afuera solo se deshace esto
    };
    const Paso* ultimo() const;
    /// Como quedaría sin ese paso, que es el último a mano: lo que se hizo solo después queda.
    json sinElUltimo(std::vector<Paso>::const_iterator cual) const;
    std::string deshacer(int id, const Momento& m, bool soloDeAfuera = false);
    std::string noVuelve(const json& antes, const Momento& m) const { return o_->noVuelve != nullptr ? o_->noVuelve(d_, antes, m) : std::string(); }
    void anotar(Paso p);

    const Oficio* o_;
    json d_;
    std::vector<Paso> pasos_;
    int siguiente_ = 1;
};

// --- Lo que comparten ---------------------------------------------------------------------
std::string recortar(const std::string& s);
/// Texto de un campo (también si vino como número), recortado; "" si no está.
std::string texto(const json& a, const char* clave);
/// Entero de un campo (también si vino como texto); `otro` si no está o no es un número.
int entero(const json& a, const char* clave, int otro = 0);
bool logico(const json& a, const char* clave, bool otro = false);
/// Las líneas con algo escrito.
std::vector<std::string> lineas(const std::string& t);
/// Las columnas de una línea: por tabulación, «;» o «|», la primera que haya.
std::vector<std::string> columnas(const std::string& linea);
/// Un id nuevo para la lista: `prefijo` y el número que sigue.
std::string idNuevo(const json& lista, const std::string& prefijo);
json* porId(json& lista, const std::string& id);
const json* porId(const json& lista, const std::string& id);
/// Lo mismo, con el error puesto si no está.
json* pedirPorId(json& lista, const json& a, std::string& error);
bool quitarPorId(json& lista, const std::string& id);
/// Lo corre `lugares` (negativo = para arriba), sin salirse.
void mover(json& lista, const std::string& id, int lugares);
/// Copia de `a` a `item` los textos de `claves` que vengan.
void copiarTextos(json& item, const json& a, std::initializer_list<const char*> claves);
/// Pasa al siguiente de una lista con estados pendiente | actual | hecho. false si no quedan.
bool avanzar(json& lista, std::int64_t ahoraMs);
bool retroceder(json& lista, std::int64_t ahoraMs);
std::string noConozco(const std::string& accion);
std::string mmss(std::int64_t seg);

// Un archivo por oficio.
Oficio torneo();
Oficio clase();
Oficio acuerdos();
Oficio cancionero();
Oficio acreditacion();
Oficio agenda();
Oficio programa();
Oficio cartelera();
Oficio nombres();

/// De la cartelera: la escena que toca a esa hora según la programación, o "".
std::string escenaProgramada(const json& d, const Momento& m);

} // namespace ba::app::oficio
