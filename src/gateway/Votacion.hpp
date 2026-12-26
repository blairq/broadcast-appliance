// ============================================================================
// src/gateway/Votacion.hpp — la urna
//
// DOS COSAS DISTINTAS, Y NO SE MEZCLAN:
//
//   ENCUESTA   Abierta: vota cualquiera que tenga el enlace, una vez por
//              teléfono. Es enganche —«¿de qué tema quieren que hablemos?»— y
//              sus números son INDICATIVOS. No sirve para decidir nada.
//
//   VOTACIÓN   Formal: vota quien está en el padrón con derecho a voto y está
//              presente, una vez cada uno, identificándose con un código. Es
//              lo que hace que lo que se decide en una asamblea valga.
//
// Se llaman distinto a propósito y el resultado dice cuál fue. La tentación de
// tener «una votación con un interruptor de rigor» termina en alguien leyendo
// al aire el resultado de una encuesta como si fuera una decisión.
//
// EL CÓDIGO NO ES EL NAVEGADOR. En la formal, `quien` (el id que el teléfono se
// inventa) NO alcanza: se borra el sitio y se vota de nuevo. Lo que identifica
// es un código corto que se le da a cada persona al acreditarla, y el gateway
// solo sabe qué códigos son válidos —se los pasa A, que es quien tiene el
// padrón—. Un código, un voto.
//
// EL QUÓRUM ES DEL PADRÓN, NO DE LA URNA. Cuántos podían votar lo dice A
// cuando abre la votación; acá solo se cuenta cuántos votaron. Sin eso, una
// votación con dos votos a favor y ninguno en contra parecería unánime cuando
// en realidad no vino nadie.
//
// SECRETA quiere decir que no se guarda quién votó qué, no que no se sepa
// quién votó: para el acta hace falta saber que Fulano votó (si no, no hay
// cómo probar el quórum) y puede no corresponder saber qué votó.
//
// LA URNA ES DE A; ESTO ES SU BORDE. Los teléfonos llegan acá, así que acá se
// valida y se cuenta al instante; pero cada cambio va a la app (evento
// «votacion», con la `foto()`), que la guarda en la carpeta del evento. Si la
// sala se reinicia en medio de una votación, la app se la devuelve entera
// (`restaurar`) y la urna sigue donde estaba. En una SECRETA la foto no lleva
// quién votó qué —solo quiénes votaron y cuántos votos tiene cada opción—: lo
// que vuelve de una caída queda «sellado» (cuenta, pero ya no se puede cambiar).
//
// LOS CÓDIGOS NO SE GUARDAN EN CLARO. Son la credencial de voto: la urna los guarda (y
// la foto los lleva, y la app los escribe en votacion.json) como su MARCA, un HMAC con
// una clave que vive cifrada en el almacén de credenciales (setClaveCodigos). Con el
// archivo solo no se puede votar por nadie; un código corto tampoco se adivina probando,
// sin la clave. Una foto vieja con los códigos en claro se pasa a marcas al restaurarla.
//
// UNA BOLETA POR SOCIO, NO POR CÓDIGO. El que trae tres poderes vota con un solo código y tiene
// cuatro boletas: la suya y las tres que representa. Cada boleta es de un socio (su id) y hay
// una sola: si el representado llega y se acredita, su boleta pasa a él, salvo que ya se haya
// votado por ella. Cada una tiene su peso (el coeficiente de la unidad; 1 si votan todos igual).
//
// LA SECRETA NO SE DEDUCE. Con la urna abierta, el recuento no sale de acá: quien mira «votó
// Ana» y «a favor: 6» al mismo tiempo sabe qué votó Ana. Hasta cerrar se dice solo quiénes y
// cuántos; en la foto que guarda la app, el recuento va cifrado con la clave del almacén. Y qué
// votó cada uno no se lo dice la sala a nadie, tampoco al teléfono desde el que votó: el de la mesa
// pasa de mano en mano. Cerrada, por coeficiente, cuánto sumó cada opción no sale ni se guarda: los
// coeficientes los conocen todos, y con ellos la suma dice quién la votó. Sale solo lo que se decidió
// con la regla de esa votación (`decision`): si se aprobó, o quién salió.
//
// SE PUEDE PROBAR. Cada boleta tiene un comprobante: dice que está entre las contadas, no qué
// votó (si lo dijera, se podría exigir o vender). Y cada votación cerrada lleva la huella de lo
// que dice y la de la anterior: cambiar una, sacarla o reordenarlas rompe la cadena
// (`cadenaIntacta`).
// ============================================================================
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ba::gateway {

class Votacion {
   public:
    /// Tope de opciones. Más que esto no entra en la pantalla de un teléfono
    /// ni se puede leer al aire.
    static constexpr std::size_t kMaxOpciones = 10;
    static constexpr std::size_t kMaxTexto = 200;

    enum class Modo { Encuesta, Formal };
    static const char* nombreDeModo(Modo m);
    static bool modoDeNombre(const std::string& s, Modo& out);

    /// Los pesos se suman en millonésimas: 0,1 + 0,2 en coma flotante no da 0,3, y un
    /// coeficiente mal sumado cambia un resultado ajustado.
    static constexpr std::int64_t kPesoUno = 1000000;
    static std::int64_t pesoDe(double p);

    struct Boleta {
        std::string id;     ///< el socio (su id del padrón); vacío = el del código
        std::string nombre;
        std::int64_t peso = kPesoUno;
        bool poder = false; ///< es de otro, que le dio su poder (no otra unidad suya)
    };
    /// Quien vota con un código: lo suyo (si le corresponde) y lo que representa.
    struct Votante {
        std::string nombre;
        std::vector<Boleta> boletas;
    };
    using Votantes = std::map<std::string, Votante>; ///< código -> quién

    struct Apertura {
        std::string pregunta;
        std::vector<std::string> opciones;
        Modo modo = Modo::Encuesta;
        bool secreta = false;
        /// Si lo que salga decide. Una encuesta nunca.
        bool vinculante = false;
        /// Se cuentan también los pesos (voto por coeficiente).
        bool ponderada = false;
        Votantes habilitados;
        int podian = 0;             ///< cuántos tienen derecho, vinieran o no
        std::int64_t podianPeso = 0;
        int presentes = 0;          ///< cuántos socios había, en persona o representados
        std::int64_t presentesPeso = 0;
        /// Con qué mayoría se decide (la escribe y la lee la app: evento/Acreditacion). Queda
        /// fija al abrir y va al historial: la regla no se cambia con los votos en la mano.
        /// La urna lee de ella: `sumas` (en una secreta por coeficiente, decir cuánto sumó cada opción),
        /// `reservarPocos` (con menos de cinco votos secretos, no decir el reparto), `miembros` y
        /// `miembrosPeso` (la base de «todos los miembros», si no son los que podían votar) y `blanco`
        /// (qué opción es el voto en blanco: no gana).
        nlohmann::json regla = nlohmann::json::object();
        std::int64_t ahoraMs = 0;
    };

    /// Abre una. Reemplaza la que hubiera abierta: una por vez, porque en una
    /// sala nadie puede atender dos preguntas a la vez y dos urnas abiertas es
    /// la forma más rápida de mezclar los resultados.
    /// :param habilitados: en la formal, los códigos que pueden votar, con el
    ///     nombre de cada uno. En la encuesta se ignora.
    /// :param cuantosPodian: cuántos tenían derecho, según el padrón. Es lo que
    ///     permite decir «votaron 12 de 40» en vez de solo «12».
    /// :returns: false si no hay pregunta o no hay al menos dos opciones.
    bool abrir(const std::string& pregunta, const std::vector<std::string>& opciones, Modo modo, bool secreta,
               const std::map<std::string, std::string>& habilitados, int cuantosPodian,
               std::int64_t ahoraMs);
    /// La entera: con boletas, pesos y la regla.
    bool abrir(const Apertura& a);

    /// Con la formal abierta, quiénes pueden votar AHORA: el que llegó tarde entra, y al que se
    /// fue sin votar se le saca la boleta. Lo ya votado no se toca. false si no hay una formal.
    bool actualizarHabilitados(const Votantes& habilitados, int podian, std::int64_t podianPeso, int presentes,
                               std::int64_t presentesPeso);

    /// Cierra la que esté abierta. Los votos quedan: el resultado se sigue
    /// mirando después, y el acta se arma con eso.
    bool cerrar(std::int64_t ahoraMs = 0);
    bool hayAbierta() const;
    /// ¿Hay una formal abierta? Encima de ésa no se abre otra (AdminApi).
    bool formalAbierta() const;

    /// Vota. `quien` es el navegador (encuesta) y `codigo` la persona
    /// (formal). Volver a votar CAMBIA el voto mientras esté abierta: alguien
    /// que se equivocó de botón tiene que poder arreglarlo, y cerrar la urna es
    /// lo que lo vuelve definitivo. En la formal, solo desde el mismo teléfono.
    /// `boleta`: cuál (el número que da estadoPublico); -1 = todas las del código, iguales.
    /// :returns: un motivo vacío si contó; si no, por qué no.
    /// `boletaId` (el `id` de cada boleta en estadoPublico) dice cuál, sin depender del orden: si llegó
    /// alguien que había dado su poder, la lista se corre y la posición apunta a otra persona.
    std::string votar(const std::string& quien, const std::string& codigo, int opcion, int boleta = -1,
                      const std::string& boletaId = {});
    /// El código estable de un motivo de votar() («cerrada», «sin_codigo»…), para que la
    /// página no dependa de cómo está escrita la frase (la frase sigue yendo aparte).
    static const char* codigoDeMotivo(const std::string& motivo);

    /// Lo que ve el operador: el recuento, si está abierta y quién votó (o
    /// solo cuántos, si es secreta).
    nlohmann::json estado() const;
    /// ¿Es de alguien de esta votación, aunque ya no le quede nada por votar?
    bool conoce(const std::string& codigo) const;
    /// Lo que ve un teléfono: la pregunta, las opciones, qué votó él y —si se
    /// dejó— cómo va. `codigo` vacío en la encuesta.
    nlohmann::json estadoPublico(const std::string& quien, const std::string& codigo) const;

    /// Todas las votaciones que se cerraron, en orden. Es lo que hace posible
    /// el acta: una asamblea vota varios puntos y el acta los lleva todos, no
    /// el último. Se guarda al CERRAR, que es cuando el resultado es firme.
    nlohmann::json historial() const;
    /// ¿Las huellas del historial cierran? (ver arriba). Sirve para uno leído de un archivo.
    static bool cadenaIntacta(const nlohmann::json& historial);
    /// Además de intacta, ¿llega hasta la última que se anotó afuera? La cadena sola no nota que le
    /// borraron el final: quien guarda cuántas hubo (`n`) y la huella de la última lo compara acá.
    static bool cadenaCompleta(const nlohmann::json& historial, int n, const std::string& ultimaHuella);
    /// Vacía el historial. Es para empezar un evento nuevo.
    void olvidarHistorial();

    /// Si el resultado se ve mientras está abierta. En una votación formal
    /// suele NO quererse: ver que va perdiendo cambia lo que vota el que
    /// todavía no votó.
    void setMostrarEnVivo(bool si);

    /// Todo lo que hace falta para volver a armarla (ver arriba): lo que la app guarda.
    nlohmann::json foto() const;
    /// La clave de las marcas de los códigos (ver arriba). Antes de abrir o restaurar.
    void setClaveCodigos(const std::string& clave);
    /// La marca de un código («c:» + HMAC); "" si no hay código.
    std::string marca(const std::string& codigo) const;
    /// La vuelve a armar desde una foto (la que guardó la app). Una vacía la deja sin nada.
    void restaurar(const nlohmann::json& foto);

   private:
    mutable std::mutex m_;
    bool abierta_ = false;
    bool hubo_ = false; ///< false hasta que se abrió una por primera vez
    Modo modo_ = Modo::Encuesta;
    bool secreta_ = false;
    bool enVivo_ = false;
    std::string pregunta_;
    std::vector<std::string> opciones_;
    std::int64_t desdeMs_ = 0;
    std::int64_t hastaMs_ = 0;
    int cuantosPodian_ = 0;
    std::string claveCodigos_; ///< ver setClaveCodigos
    /// marca del código -> nombre, los que pueden votar en la formal.
    std::map<std::string, std::string> habilitados_;
    bool vinculante_ = false;
    bool ponderada_ = false;
    std::int64_t podianPeso_ = 0;
    int presentes_ = 0;
    std::int64_t presentesPeso_ = 0;
    nlohmann::json regla_ = nlohmann::json::object();
    /// Las boletas de la formal: la marca del socio (o la del código, si no vino su id) -> de
    /// quién es y qué código la vota.
    struct Emitible {
        std::string nombre;
        std::string dueno; ///< la marca del código que la vota
        std::int64_t peso = kPesoUno;
        bool porPoder = false;
    };
    std::map<std::string, Emitible> boletas_;
    /// Sube cada vez que cambian los habilitados o de quién es cada boleta, aunque el total sea
    /// el mismo (llegó quien había dado su poder): el teléfono vuelve a preguntar qué puede votar.
    int versionLista_ = 0;
    /// boleta -> la marca del teléfono desde el que se votó.
    std::map<std::string, std::string> aparatos_;
    /// quién votó qué. La clave es la boleta (formal) o el navegador (encuesta).
    std::map<std::string, int> votos_;
    /// Lo que volvió de una caída en una secreta: cuántos votos por opción (los votantes
    /// están en votos_ con -1: sellados).
    std::vector<int> sellados_;
    /// Los votos sellados no se pudieron leer (la foto se restauró con otra clave): no hay resultado,
    /// y decir «rechazado» con todos a favor es peor que decir que hay que repetirla.
    bool ilegible_ = false;
    std::vector<std::int64_t> selladosPeso_;

    std::vector<nlohmann::json> historial_;
    /// Guarda la que está abierta en el historial. Se llama al cerrar y al
    /// abrir otra encima: una que se reemplaza sin cerrar igual paso.
    void archivarSinLock();

    /// Si el recuento puede salir ahora (una secreta abierta, no).
    bool recuentoALaVistaSinLock() const { return !(secreta_ && abierta_); }
    void contarSinLock(std::vector<int>& votos, std::vector<std::int64_t>& pesos) const;
    std::int64_t pesoVotadoSinLock() const;
    /// Las boletas ya votadas cuyo socio no está en la lista nueva (se fue): cuántas y cuánto pesan.
    struct Base {
        int cuantos = 0;
        std::int64_t peso = 0;
    };
    Base ponerHabilitadosSinLock(const Votantes& hs);
    /// Las boletas de un código, en orden estable.
    std::vector<std::string> boletasDeSinLock(const std::string& dueno) const;
    std::string marcaDe(const char* que, const std::string& valor) const;
    std::string comprobanteSinLock(const std::string& boleta) const;
    /// Cifra (y descifra) el recuento de una secreta para la foto.
    std::string cifrar(const std::string& texto, const std::string& sal) const;
    nlohmann::json recuentoSinLock() const;
    /// Una secreta por coeficiente: cuánto sumó cada opción no sale ni se guarda (salvo `regla.sumas`).
    bool sinSumasSinLock() const;
    /// Una secreta con muy pocos votos: ni cuántos tuvo cada opción (si lo pide `regla.reservarPocos`).
    bool sinRepartoSinLock() const;
    nlohmann::json recuentoVisibleSinLock() const;
    /// Lo que se decidió con la regla de esta votación: {mayoria, veredicto}, o en una elección {primeros}.
    bool baseDelCuerpoSinLock() const; ///< la mayoría del asunto se cuenta sobre todo el cuerpo
    nlohmann::json decisionSinLock() const;
    nlohmann::json estadoSinLock(bool archivando = false) const;
};

} // namespace ba::gateway
