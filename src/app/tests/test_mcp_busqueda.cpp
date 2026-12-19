// test_mcp_busqueda.cpp — el buscador de herramientas
//
// Lo que se prueba no es "que devuelva algo": es que devuelva LO QUE SIRVE
// para una consulta escrita como la escribiría una persona. Las consultas de
// abajo salieron de probar el buscador anterior y ver qué traía:
//
//   "poner musica"      -> scene_switch, guest_source_add, share_take
//   "silenciar a alguien" -> chat_wait, guion_cue, scene_protect
//
// Ninguna de esas era la respuesta. `medio_poner` y `audio_set` existen y no
// aparecían, porque su documentación no dice "música" ni "silenciar": la
// escribió alguien que ya sabía cómo se llamaban.
//
// Por eso cada caso de acá es "esta consulta tiene que traer ESTA herramienta
// entre las primeras", que es lo único que importa del otro lado.
#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "i18n/I18nIdioma.hpp"
#include "mcp/McpEtiquetas.hpp"
#include "mcp/McpIndice.hpp"

using namespace ba::app::mcp;

int g_fallos = 0;
#define CHECK(cond, que)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("  FALLO: %s\n", (que));                                                             \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)

namespace {

/// Las herramientas de verdad, con su nombre y un título parecido al real.
/// No hace falta la descripción: si el buscador necesita la descripción para
/// encontrar algo, es que falta una etiqueta, que es justo lo que se prueba.
const std::pair<const char*, const char*> kHerramientas[] = {
    // Las que entran por el corpus y NO estan aca se agregan SIN TITULO, y el
    // titulo pesa 3,0 en el ranking: quedan peor rankeadas que en el aparato de
    // verdad y el banco las cuenta como perdidas cuando no lo son. Si agregas
    // un caso al corpus con una herramienta nueva, ponela tambien aca.
    {"help", "Sistema de ayuda"},
    {"media_carpetas", "Cómo están ordenados los medios"},
    {"media_ordenar", "Mover, renombrar, crear carpetas y borrar"},
    {"ventana_captura", "Ver la interfaz"},
    {"carruseles_listar", "Qué carruseles de láminas hay"},
    {"carrusel_laminas_ver", "Las láminas de un carrusel"},
    {"laminas_ir", "Saltar a una lámina"},
    {"laminas_buscar", "Buscar una lámina por lo que dice"},
    {"laminas_aplicar", "Poner un carrusel en una escena"},
    {"laminas_armar", "Armar un carrusel a mano"},
    {"laminas_editar", "Cambiar un carrusel ya armado"},
    {"laminas_desarmar", "Desarmar un PDF o un PowerPoint"},
    {"laminas_sin_analizar", "La próxima lámina sin etiquetas"},
    {"laminas_etiquetar", "Guardar lo que se ve en una lámina"},
    {"grafico_listar", "Gráficos que hay"},
    {"grafico_probar", "Ver cómo queda un gráfico"},
    {"grafico_repertorio", "Qué se puede usar en un gráfico declarativo"},
    {"agente_configurar", "Prender, apagar o cambiar el motor de un rol"},
    {"help_search", "Buscar en la ayuda"},
    {"status", "Estado general"},
    {"scene_list", "Las escenas"},
    {"scene_switch", "Poner una escena al aire"},
    {"scene_create", "Crear una escena"},
    {"scene_delete", "Borrar una escena"},
    {"scene_protect", "Proteger una escena"},
    {"crear_fuente", "Agregar una fuente"},
    {"source_remove", "Quitar una fuente"},
    {"guest_source_add", "Poner a un invitado en una escena"},
    {"audio_set", "Ajustar un canal de audio"},
    {"audio_sincro", "Sincronizar labios y voz"},
    {"audio_eq", "Ecualizador"},
    {"audio_compressor", "Compresor"},
    {"audio_measure", "Medir el nivel"},
    {"stream_start", "Empezar a transmitir"},
    {"stream_stop", "Terminar la transmision"},
    {"record_start", "Empezar a grabar"},
    {"foto_programa", "Ver el programa"},
    {"foto_invitado", "Ver a una persona"},
    {"room_status", "Estado de la sala"},
    {"room_link", "El enlace de la sala"},
    {"participant_admit", "Admitir a un invitado"},
    {"participant_kick", "Sacar a un invitado"},
    {"chat_send", "Mandar un mensaje"},
    {"share_take", "Poner un archivo compartido en la escena"},
    {"speaker_next", "El orador que sigue"},
    {"speaker_time", "El tiempo del orador"},
    {"media_list", "Los archivos"},
    {"media_find", "Buscar un archivo"},
    {"medio_poner", "Usar un archivo"},
    {"grafico_mostrar", "Poner un grafico al aire"},
    {"rotulo_vincular", "Vincular un rotulo"},
    {"log_leer", "Leer el registro"},
    {"prompter_cargar", "Cargar un texto"},
    {"pantalla_listar", "Qué pantallas hay"},
    {"pantalla_mostrar", "Mostrar algo en una pantalla"},
    {"pantalla_parar", "Dejar de mostrar"},
    {"superficie_listar", "Qué páginas del aparato están vivas"},
    {"superficie_mostrar", "Cambiarle la página a una superficie viva"},
    {"qr_generar", "Generar un codigo"},
    {"identidad_leer", "Leer un documento de identidad"},
    {"identidad_tipos", "Que documentos de identidad entiende"},
    {"documento_texto", "Leer el texto de un documento"},
    {"qr_exportar", "Dejar un código en un archivo"},
    {"evento_correr", "Correr el guion"},
    {"alert_create", "Crear una alerta"},
    {"agente_encargar", "Encargarle algo a un rol"},
    {"youtube_live_start", "Empezar el vivo"},
    {"twitch_chat", "El chat de Twitch"},
    {"ui_show_page", "Ir a una pagina"},
    {"operator_ask", "Preguntarle al operador"},
    {"transition_set", "La transicion"},
    {"ndi_sources", "Fuentes NDI"},
    {"video_input_add", "Agregar una camara"},
    {"settings_set", "Cambiar una configuracion"},
    // Las de 2026-10-08 (configuraciones, panorámica, asamblea, histórico).
    {"configuraciones_listar", "Las configuraciones"},
    {"configuracion_crear", "Crear una configuracion"},
    {"configuracion_cambiar", "Pasar a otra configuracion"},
    {"configuracion_editar", "Renombrar, describir o borrar una configuracion"},
    {"video_panoramica", "Unir varias camaras en una imagen (panoramica o 360), en una llamada"},
    {"asamblea_revisar", "Revisar si la asamblea esta lista"},
    {"asamblea_escenas_base", "Las escenas de la asamblea"},
    {"historico_buscar", "Buscar en todos los eventos"},
    {"botonera_cara", "Poner la cara de un boton (foto o video corto)"},
    {"record_start", "Grabar"},
    // Los drivers y su cuarentena (2026-10-26).
    {"drivers_listar", "Los drivers y su cuarentena"},
    {"driver_probar", "Probar un driver de nuevo"},
    {"drivers_revisar", "Revisar todos los drivers"},
};

// --- La bateria de preguntas tipicas ----------------------------------------
//
// El corpus vive en datos/preguntas.json y lo comparten DOS bancos de prueba:
// este (el buscador, sin modelo ni red) y tools/entrenar/bateria-modelo.py (el modelo).
// Un solo corpus para los dos, o se van separando y dejan de comparar lo mismo.
//
// QUE MIDE ESTE. Si la herramienta que hace falta esta entre las primeras que
// devuelve el buscador. Es lo que decide si se le pueden dar al modelo DIEZ
// herramientas en vez de 264 —medido: 2.400 tokens contra 36.500, y un acierto
// mas—. Si el buscador no la trae, el modelo no puede elegirla: no la vio.
struct Caso {
    std::string pregunta;
    std::vector<std::string> herramientas;
};

std::vector<Caso> leerCorpus(const std::string& archivo, bool& ok) {
    std::vector<Caso> out;
    std::ifstream f(archivo);
    if (!f) {
        std::printf("  FALLO: no se pudo abrir %s\n", archivo.c_str());
        ok = false;
        return out;
    }
    nlohmann::json j;
    try {
        f >> j;
    } catch (const std::exception& e) {
        std::printf("  FALLO: %s no es JSON valido: %s\n", archivo.c_str(), e.what());
        ok = false;
        return out;
    }
    for (const auto& c : j["casos"]) {
        Caso k;
        k.pregunta = c.value("pregunta", "");
        for (const auto& h : c["herramientas"])
            k.herramientas.push_back(h.get<std::string>());
        if (!k.pregunta.empty() && !k.herramientas.empty()) out.push_back(std::move(k));
    }
    return out;
}

/// El puesto de la PRIMERA aceptable, o -1 si no esta entre `tope`.
int puestoDeAlguna(const Indice& i, const Caso& c, std::size_t tope) {
    const auto r = i.buscar(c.pregunta, tope);
    for (std::size_t n = 0; n < r.size(); ++n)
        for (const std::string& h : c.herramientas)
            if (i.doc(r[n].doc).id == h) return static_cast<int>(n);
    return -1;
}

Indice armarIndice() {
    Indice i;
    for (const auto& [nombre, titulo] : kHerramientas) {
        Documento d;
        d.id = nombre;
        d.clase = "herramienta";
        d.nombre = nombre;
        d.titulo = titulo;
        d.etiquetas = etiquetasDe(nombre);
        i.agregar(std::move(d));
    }
    i.armar();
    return i;
}

/// El mismo indice, mas las herramientas que nombra el corpus y que la tabla
/// de arriba no tiene. Sin esto, un caso sobre una herramienta que existe de
/// verdad pero no esta en la tabla fallaria por una razon que no es la que se
/// quiere medir.
Indice armarIndiceCon(const std::vector<Caso>& casos) {
    Indice i;
    std::set<std::string> puestas;
    for (const auto& [nombre, titulo] : kHerramientas) {
        Documento d;
        d.id = nombre;
        d.clase = "herramienta";
        d.nombre = nombre;
        d.titulo = titulo;
        d.etiquetas = etiquetasDe(nombre);
        i.agregar(std::move(d));
        puestas.insert(nombre);
    }
    for (const Caso& c : casos)
        for (const std::string& h : c.herramientas) {
            if (!puestas.insert(h).second) continue;
            Documento d;
            d.id = h;
            d.clase = "herramienta";
            d.nombre = h;
            d.etiquetas = etiquetasDe(h);
            i.agregar(std::move(d));
        }
    i.armar();
    return i;
}

/// La posición de `quien` en los resultados, o -1 si no está.
int puesto(const Indice& i, const std::string& consulta, const std::string& quien) {
    const std::vector<Resultado> r = i.buscar(consulta, 12);
    for (std::size_t k = 0; k < r.size(); ++k)
        if (i.doc(r[k].doc).id == quien) return static_cast<int>(k);
    return -1;
}

void exigir(const Indice& i, const std::string& consulta, const std::string& quien, int dentroDe = 3) {
    const int p = puesto(i, consulta, quien);
    if (p >= 0 && p < dentroDe) return;
    ++g_fallos;
    std::printf("  FALLO: \"%s\" no trajo %s entre los primeros %d (puesto %d)\n", consulta.c_str(),
                quien.c_str(), dentroDe, p);
    const std::vector<Resultado> r = i.buscar(consulta, 5);
    for (const Resultado& x : r)
        std::printf("         trajo: %s\n", i.doc(x.doc).id.c_str());
}

} // namespace

/// CUANTO TARDA. La busqueda tiene que ser instantanea y no «rapida»: corre
/// ANTES de que el modelo empiece a pensar, en el camino de un operador que
/// acaba de gritar «hay acople» con el aire encendido. Si costara decenas de
/// milisegundos habria que empezar a decidir cuando vale la pena buscar, y esa
/// decision no la queremos tener.
///
/// Se mide con las frases REACTIVAS, que son las peores: varias palabras
/// comunes, sin el nombre de ninguna herramienta.
void velocidad(const Indice& i) {
    static const char* kReactivas[] = {
        "acopla el microfono",
        "hay acople",
        "se esta acoplando el audio, cortalo",
        "suena un pitido horrible",
        "esta saturando el audio",
        "el invitado no se escucha",
        "no se escucha nada al aire",
        "se escucha un zumbido de fondo",
        "el microfono queda abierto y se escucha todo",
    };
    constexpr int kVueltas = 200;
    const auto t0 = std::chrono::steady_clock::now();
    std::size_t resultados = 0;
    for (int v = 0; v < kVueltas; ++v)
        for (const char* q : kReactivas)
            resultados += i.buscar(q, 8).size();
    const auto t1 = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    const int cuantas = kVueltas * static_cast<int>(std::size(kReactivas));
    const double porBusqueda = us / cuantas;
    std::printf("  velocidad: %.0f us por busqueda (%d busquedas reactivas, %zu resultados)\n", porBusqueda,
                cuantas, resultados);
    // Tope generoso a proposito: lo que se vigila es que no se vaya a otro
    // orden de magnitud, no el numero exacto de esta maquina.
    if (porBusqueda > 2000.0) {
        std::printf("FALLO: la busqueda dejo de ser instantanea (%.0f us)\n", porBusqueda);
        ++g_fallos;
    }
    if (resultados == 0) {
        std::printf("FALLO: ninguna frase reactiva devolvio nada\n");
        ++g_fallos;
    }
}

/// UN OPERADOR EN OTRO IDIOMA. La descripción que lee el modelo queda en castellano
/// (ver traducirParaVer), así que el índice tiene las dos lenguas: las etiquetas del
/// original MÁS las traducidas, con las reglas del idioma más las letras, tildes y
/// vacías del original (McpIndice.cpp, sumarDelOriginal). Con un idioma de mentira
/// cuyas letras son solo las cirílicas (como el ruso): ahí «cámara» se partía en «c»
/// y «mara», y las etiquetas traducidas reemplazaban a las del original.
void otroIdioma() {
    namespace fs = std::filesystem;
    using nlohmann::json;
    const fs::path base = fs::temp_directory_path() / "ba-test-mcp-busqueda";
    fs::remove_all(base);
    const auto escribir = [](const fs::path& p, const json& j) {
        fs::create_directories(p.parent_path());
        std::ofstream(p) << j.dump(2);
    };
    escribir(base / "idiomas" / "es.json",
             {{"codigo", "es"}, {"nombre", "Español"}, {"locale", "es_AR"}, {"fuente", true},
              {"buscador", {{"letras", {{"á", "á"}, {"ñ", "ñ"}}}, {"sinTildes", {{"á", "a"}, {"ñ", "n"}}},
                            {"vacias", {"a", "de", "la", "el"}}}}});
    escribir(base / "idiomas" / "zz.json",
             {{"codigo", "zz"}, {"nombre", "Zeta"}, {"locale", "zz_ZZ"},
              {"buscador", {{"letras", {{"з", "з"}, {"в", "в"}, {"у", "у"}, {"к", "к"}}}, {"vacias", {"в"}}}}});
    // La fila de la familia `audio_`, tal cual está en McpEtiquetas.cpp.
    escribir(base / "i18n" / "zz.json",
             {{"total", 1}, {"traducidos", 1},
              {"mensajes", {{"mcp-etiquetas", {{"audio sonido volumen nivel ganancia db decibeles mezcla mixer canal "
                                                "pista se escucha se oye suena",
                                                "звук"}}}}}});
    ba::i18n::carpetas(base / "idiomas", base / "i18n");
    ba::i18n::usar("zz");

    const std::vector<std::string> e = etiquetasDe("audio_set");
    const auto tiene = [&e](const char* t) { return std::find(e.begin(), e.end(), t) != e.end(); };
    CHECK(tiene("звук") && tiene("volumen") && tiene("silenciar"),
          "otro idioma: las etiquetas traducidas SE SUMAN a las del original");
    CHECK(Indice::terminos("la cámara в звук") == (std::vector<std::string>{"camara", "звук"}),
          "otro idioma: sus letras y vacías más las del original");
    const Indice z = armarIndice();
    exigir(z, "звук", "audio_set", 8); // es de la familia: empata con las otras audio_*
    exigir(z, "silenciar a alguien", "audio_set");

    ba::i18n::carpetas({}, {});
    ba::i18n::usar("es");
    fs::remove_all(base);
}

// Los pisos de la bateria de intencion, en %: medidos el 17/10/2026, con margen.
constexpr int PISO_INTENCION_8 = 85; // 518/595 = 87 % (antes de la revision: 494, 83 %)
constexpr int PISO_INTENCION_1 = 55; // 345/595 = 58 % (antes: 321, 54 %)

int main() {
    // EL LOCALE DE LA APP. Qt pone el del sistema (UTF-8) y con él `tolower` e
    // `isalnum` rompían las tildes: «música» no encontraba nada en la app y acá
    // (locale «C») sí. Se prueba con un locale UTF-8 puesto, si la máquina lo tiene.
    for (const char* l : {"es_AR.UTF-8", "es_ES.UTF-8", "en_US.UTF-8", "C.UTF-8"})
        if (std::setlocale(LC_ALL, l) != nullptr) break;
    CHECK(Indice::terminos("Poner MÚSICA, ¿cámara? «Señal»") ==
              (std::vector<std::string>{"poner", "musica", "camara", "senal"}),
          "términos con tildes y mayúsculas, con el locale UTF-8 puesto");

    const Indice i = armarIndice();
    velocidad(i);

    // --- Las que fallaban antes ---------------------------------------------
    exigir(i, "poner musica", "medio_poner");
    exigir(i, "silenciar a alguien", "audio_set");
    exigir(i, "mutear un microfono", "audio_set");

    // --- Con las palabras de una persona, no las del codigo -----------------
    exigir(i, "echar a un invitado de la sala", "participant_kick");
    exigir(i, "dejar entrar a alguien que esta esperando", "participant_admit");
    exigir(i, "salir al aire", "stream_start");
    exigir(i, "bajar del aire", "stream_stop");
    exigir(i, "empezar a grabar", "record_start");
    exigir(i, "que se esta viendo ahora", "foto_programa");
    exigir(i, "cortar a otra camara", "scene_switch");
    exigir(i, "poner el zocalo con el nombre", "rotulo_vincular");
    exigir(i, "cuanto tiempo le queda al que habla", "speaker_time");
    exigir(i, "avisame cuando entre alguien", "alert_create");
    exigir(i, "mandar el qr a la tele", "pantalla_mostrar");
    exigir(i, "el link para invitar gente", "room_link");
    exigir(i, "ver que paso, hubo un error", "log_leer");
    exigir(i, "los graves suenan mal", "audio_eq");
    exigir(i, "se escucha desfasado de la imagen", "audio_sincro");
    exigir(i, "delegar una tarea", "agente_encargar");
    exigir(i, "preguntarle algo a la persona de cabina", "operator_ask");
    exigir(i, "fundido entre escenas", "transition_set");
    exigir(i, "camara por red", "ndi_sources", 5);
    exigir(i, "imprimir un codigo qr", "qr_exportar");
    exigir(i, "que televisores hay", "pantalla_listar");
    exigir(i, "leer el dni de la camara", "identidad_leer");
    exigir(i, "escanear el codigo de barras del documento", "identidad_leer");
    exigir(i, "que documentos de identidad acepta el totem", "identidad_tipos");
    exigir(i, "leer el texto del pdf", "documento_texto");
    exigir(i, "el televisor esta realmente mostrando algo", "superficie_listar", 4);

    // --- Como se queja un operador, que no nombra la herramienta ------------
    // Una persona en cabina no dice «audio_set»: dice que algo no anda. Estas
    // son de esa clase, y son las que se le escapaban al buscador.
    exigir(i, "el invitado no se escucha", "audio_set");
    exigir(i, "no tengo sonido", "audio_set");
    exigir(i, "cuanta gente esta esperando para entrar", "room_status");
    exigir(i, "grabar lo que estamos haciendo", "record_start");
    exigir(i, "poner el nombre de alguien en pantalla", "rotulo_vincular");
    exigir(i, "se ve todo negro", "foto_programa");

    // --- Lo de 2026-10-08, y con tildes (en la app el locale es UTF-8) -------
    exigir(i, "poner música", "medio_poner");
    exigir(i, "unir varias cámaras en una panorámica", "video_panoramica");
    exigir(i, "cámara 360 de dos lentes ojo de pez", "video_panoramica");
    exigir(i, "cambiar de configuración", "configuracion_cambiar");
    exigir(i, "crear una configuración nueva", "configuracion_crear");
    exigir(i, "qué configuraciones hay", "configuraciones_listar");
    exigir(i, "revisar si la asamblea está lista", "asamblea_revisar");
    exigir(i, "buscar en eventos anteriores", "historico_buscar");
    exigir(i, "poner una foto en un botón del stream deck", "botonera_cara");
    exigir(i, "grabar", "record_start");

    // --- La bateria del corpus compartido -----------------------------------
    {
        bool ok = true;
        const std::vector<Caso> casos = leerCorpus(BA_CORPUS_PREGUNTAS, ok);
        if (!ok) ++g_fallos;
        const Indice ic = armarIndiceCon(casos);
        int en1 = 0;
        int en3 = 0;
        int en8 = 0;
        std::vector<std::string> perdidas;
        for (const Caso& c : casos) {
            const int p = puestoDeAlguna(ic, c, 8);
            if (p == 0) ++en1;
            if (p >= 0 && p < 3) ++en3;
            if (p >= 0)
                ++en8;
            else
                perdidas.push_back(c.pregunta);
        }
        const int n = static_cast<int>(casos.size());
        std::printf("  bateria (%d preguntas): primera %d/%d | primeras 3 %d/%d | primeras 8 %d/%d\n", n, en1,
                    n, en3, n, en8, n);
        for (const std::string& q : perdidas)
            std::printf("    no la encuentra: \"%s\"\n", q.c_str());
        // Las que llegan pero NO primeras: no son un fallo —el modelo recibe
        // las ocho— pero cuanto mas arriba, mejor elige. Es la lista de trabajo
        // para las etiquetas.
        for (const Caso& c : casos) {
            const int p = puestoDeAlguna(ic, c, 8);
            if (p > 0) std::printf("    puesto %d: \"%s\"\n", p + 1, c.pregunta.c_str());
        }
        // El piso es «entre las primeras 8», porque ESO es lo que se le manda
        // al modelo. Si no esta ahi, el modelo no puede elegirla: no la vio.
        CHECK(n >= 50, "el corpus tiene suficientes preguntas como para medir algo");
        CHECK(en8 == n, "todas las preguntas encuentran su herramienta entre las primeras 8");
    }

    // --- La bateria de INTENCION: verbo + objeto del diccionario STE-ES -------
    // Las preguntas de arriba se escribieron mirando las etiquetas y llegaban
    // todas; con frases que no (el verbo y el objeto de cada sentido del
    // diccionario: «apuntar camara a una posicion guardada»), audio_set no
    // aparecia ni entre las ocho con «poner volumen de una fuente de audio».
    // El piso es el que se midio al revisar las etiquetas (17/10/2026), con
    // margen: bajarlo tiene que ser una decision, no un descuido.
    {
        std::vector<Caso> casos;
        std::ifstream f(BA_STE_ES);
        CHECK(static_cast<bool>(f), "se puede abrir datos/ste-es.json");
        if (f) {
            nlohmann::json j;
            f >> j;
            for (const auto& e : j.value("entradas", nlohmann::json::array()))
                for (const auto& sentido : e.value("sentidos", nlohmann::json::array())) {
                    Caso c;
                    c.pregunta = e.value("palabra", std::string()) + " " + sentido.value("objeto", std::string());
                    for (const auto& h : sentido.value("herramientas", nlohmann::json::array()))
                        c.herramientas.push_back(h.get<std::string>());
                    if (!c.herramientas.empty() && !sentido.value("objeto", std::string()).empty())
                        casos.push_back(std::move(c));
                }
        }
        const Indice ic = armarIndiceCon(casos);
        int en1 = 0, en8 = 0;
        for (const Caso& c : casos) {
            const int p = puestoDeAlguna(ic, c, 8);
            en1 += p == 0;
            en8 += p >= 0;
        }
        const int n = static_cast<int>(casos.size());
        std::printf("  intencion (%d, verbo + objeto de STE-ES): primera %d/%d | primeras 8 %d/%d\n", n, en1, n, en8, n);
        CHECK(n >= 400, "el diccionario tiene suficientes sentidos como para medir algo");
        CHECK(en8 * 100 >= n * PISO_INTENCION_8, "la herramienta del sentido entre las primeras 8 (piso)");
        CHECK(en1 * 100 >= n * PISO_INTENCION_1, "la herramienta del sentido primera (piso)");
    }

    // --- El nombre exacto siempre gana --------------------------------------
    for (const auto& [nombre, titulo] : kHerramientas) {
        (void)titulo;
        const int p = puesto(i, nombre, nombre);
        if (p != 0) {
            ++g_fallos;
            std::printf("  FALLO: buscar \"%s\" no la pone primera (puesto %d)\n", nombre, p);
        }
    }

    // --- Prefijos: quien busca no sabe como conjugamos ----------------------
    CHECK(puesto(i, "silenci", "audio_set") >= 0, "un prefijo encuentra la palabra entera");
    CHECK(puesto(i, "grabaci", "record_start") >= 0, "prefijo de grabacion");
    // Pero uno muy corto no puede enganchar con todo.
    CHECK(i.buscar("es", 12).empty(), "un prefijo de dos letras no trae media app");

    // --- Todas etiquetadas ---------------------------------------------------
    // Sin esto la tabla se despega del codigo sin que nadie se entere: la
    // herramienta nueva simplemente no aparece nunca en una busqueda, que es
    // el tipo de falla que no se nota.
    for (const auto& [nombre, titulo] : kHerramientas) {
        (void)titulo;
        if (etiquetasDe(nombre).empty()) {
            ++g_fallos;
            std::printf("  FALLO: %s no tiene etiquetas (ver McpEtiquetas.cpp)\n", nombre);
        }
    }

    // --- Las palabras que estan en todos lados no cuentan --------------------
    // "de", "el", "una" salian en el `porque` de casi todo y ademas inflaban
    // el bono por cubrir varias palabras de la consulta: cubrir "de" no es
    // cubrir nada. Se descartan por FRECUENCIA y no con una lista escrita a
    // mano, asi que una palabra que hoy distingue y mañana esta en todos lados
    // deja de contar sola.
    //
    // Ojo con como se prueba esto: en un corpus chico un articulo es RARO, asi
    // que el filtro no tiene por que tocarlo, y esta bien que no lo toque. Por
    // eso el umbral se prueba aparte, con un corpus donde el termino de verdad
    // esta en todos lados. Aca solo se exige lo que importa del otro lado: que
    // los articulos no den vuelta el orden.
    exigir(i, "sacar a una persona de la sala", "participant_kick");
    {
        Indice t;
        for (int k = 0; k < 10; ++k) {
            Documento d;
            d.id = "doc" + std::to_string(k);
            d.nombre = d.id;
            // "comun" esta en los diez; "raro" en uno solo.
            d.cuerpo = std::string("comun comun ") + (k == 3 ? "raro" : "otro");
            t.agregar(std::move(d));
        }
        t.armar();
        CHECK(t.buscar("comun", 10).empty(), "un termino que esta en todos no trae nada");
        const std::vector<Resultado> r = t.buscar("comun raro", 10);
        CHECK(r.size() == 1 && t.doc(r[0].doc).id == "doc3", "manda el termino que distingue");
        CHECK(r.size() == 1 && r[0].porque.size() == 1 && r[0].porque[0] == "raro",
              "y el motivo es ese, no el que esta en todos lados");
    }

    // --- Una consulta sin sentido no inventa ---------------------------------
    CHECK(i.buscar("xyzzy plugh", 12).empty(), "lo que no existe no trae nada");
    CHECK(i.buscar("", 12).empty(), "una consulta vacia no trae nada");

    // --- La línea de palabras clave (tools/list para tool_search) -------------
    // Las filas propias tal cual, sin las de la familia: «dejar de grabar» entero.
    CHECK(palabrasClave("record_stop").find("dejar de grabar") != std::string::npos,
          "palabras clave: las filas propias, como frases");
    CHECK(palabrasClave("record_stop").find("mp4") == std::string::npos,
          "palabras clave: sin las de la familia (record_)");

    otroIdioma();

#ifdef BA_MCP_JSON
    // --- Catálogo completo (docs/mcp.json: las ~862 herramientas reales) -----
    // Prueba las familias nuevas (v2.1+) y los renombres compitiendo contra
    // TODAS las herramientas reales del aparato, y exige que ninguna quede sin
    // etiquetas ni pierda buscando su nombre exacto.
    {
        std::ifstream f(BA_MCP_JSON);
        CHECK(f.good(), "abrir docs/mcp.json");
        nlohmann::json inv;
        f >> inv;
        Indice full;
        int sinEtq = 0;
        std::vector<std::string> nombres;
        for (const auto& h : inv.at("herramientas")) {
            const std::string nom = h.at("nombre").get<std::string>();
            const std::string tit = h.value("titulo", std::string());
            const std::vector<std::string> etq = etiquetasDe(nom);
            if (etq.empty()) {
                ++sinEtq;
                std::printf("  FALLO: %s (en docs/mcp.json) no tiene etiquetas\n", nom.c_str());
            }
            Documento d;
            d.id = nom;
            d.nombre = nom;
            d.titulo = tit;
            d.etiquetas = etq;
            full.agregar(std::move(d));
            nombres.push_back(nom);
        }
        full.armar();
        CHECK(sinEtq == 0, "todas las herramientas de docs/mcp.json tienen etiquetas");
        int exactoMal = 0;
        for (const std::string& nom : nombres) {
            if (puesto(full, nom, nom) != 0) {
                ++exactoMal;
                if (exactoMal <= 10)
                    std::printf("  FALLO: en catalogo completo buscar \"%s\" no la pone primera\n", nom.c_str());
            }
        }
        CHECK(exactoMal == 0, "en catalogo completo, el nombre exacto siempre gana");

        // Consultas naturales para las familias nuevas y los renombres (top 5 entre 862 tools).
        const std::pair<const char*, const char*> kNuevas[] = {
            {"leer el dni por la camara", "identidad_leer"},
            {"que documentos de identidad lee", "identidad_tipos"},
            {"medir velocidad de internet", "internet_medir"},
            {"cuanto internet hace falta", "internet_necesita"},
            {"como salio el test de velocidad", "internet_estado"},
            {"cancelar el test de velocidad", "internet_cancelar"},
            {"cambiar los colores y logo del evento", "evento_apariencia"},
            {"cambiar el tema oscuro del dashboard", "web_tema"},
            {"compactar grupos del mezclador", "mezclador_grupos"},
            {"url y qr del totem", "totem_url"},
            {"link de atencion remota del registro", "totem_url_atencion"},
            {"crear un totem de registro", "totem_crear"},
            {"proyectar el totem en la tele", "totem_proyectar"},
            {"ver programa y preview juntos", "mesa_ver"},
            {"que monitores fisicos hay conectados", "monitor_listar"},
            {"asignar salida al segundo monitor", "monitor_asignar"},
            {"guardar como estan las ventanas en los monitores", "pantallas_distribucion_capturar"},
            {"aplicar distribucion de pantallas", "pantallas_distribucion_aplicar"},
            {"ver que distribuciones de pantallas hay", "pantallas_distribuciones_listar"},
            {"cerrar todas las ventanas de pantallas", "pantallas_distribucion_cerrar"},
            {"buscar equipos en la red", "equipos_escanear"},
            {"ejecutar funcion onvif en un equipo", "equipo_funcion"},
            {"ponerle nombre a una camara", "equipo_renombrar"},
            {"ver caps y formatos mjpeg de la camara", "dispositivos_video_caps"},
            {"cuanta cpu gpu y ram usa ahora", "sistema_recursos"},
            {"prender que el asistente atienda el lobby", "atencion_configurar"},
            {"como atiende el asistente a los invitados", "atencion_estado"},
            {"probar la voz del atendedor", "atencion_voz_probar"},
            {"cuantos invitados aguanta la maquina", "capacidad_arrancar"},
            {"dejar que otro equipo me pruebe", "capacidad_recibir"},
            {"hacer un simulacro de sala con participantes", "prueba_sala_arrancar"},
            {"historial de pruebas anteriores", "pruebas_historial"},
            {"crear otra salida independiente", "salida_crear"},
            {"asignar un vivo de youtube a la salida", "salida_destino_asignar"},
            {"agregar otra cuenta de youtube", "cuenta_agregar"},
            {"ver las cuentas de cada plataforma", "cuentas_listar"},
            {"ver como viene la linea de tiempo", "linea_estado"},
            {"recortar pasos para llegar a horario", "linea_ajustar"},
            {"soltar el hold de la linea de tiempo", "linea_soltar"},
            {"editar un paso de la linea de tiempo", "linea_editar"},
            {"cerrar todos los microfonos de la central", "dcn_cerrar_todos"},
            {"ver asistencia de presentes por banca", "dcn_asistencia"},
            {"desconectar la central bosch", "dcn_desconectar"},
            {"destacar o agrandar al que habla en la grilla", "grilla_personas_destacar"},
            {"medir sincronia de la grilla de personas", "grilla_personas_medir"},
            {"generar informe del evento", "informe_generar"},
            {"agregar otro teleprompter", "prompter_lista"},
            {"cambiar reconocedor de voz a nemotron", "voz_reconocedores"},
            {"medir sincronia de audio y video", "video_sincronia"},
            {"plan de resolucion de las entradas", "resolucion_plan"},
        };
        int en1 = 0, en5 = 0;
        for (const auto& [q, esp] : kNuevas) {
            const int p = puesto(full, q, esp);
            en1 += p == 0;
            en5 += p >= 0 && p < 5;
            if (p < 0 || p >= 5) {
                ++g_fallos;
                std::printf("  FALLO [862]: \"%s\" no trajo %s entre las primeras 5 (puesto %d)\n", q, esp, p);
                for (const auto& r : full.buscar(q, 5))
                    std::printf("         trajo: %s\n", full.doc(r.doc).id.c_str());
            }
        }
        const int tot = static_cast<int>(sizeof(kNuevas) / sizeof(kNuevas[0]));
        std::printf("  catalogo completo (%zu tools, %d consultas nuevas): primera %d/%d | primeras 5 %d/%d\n",
                    nombres.size(), tot, en1, tot, en5, tot);

#ifdef BA_BUSQUEDA_CATALOGO
        // Prueba ciega de cobertura total: una consulta natural por CADA herramienta de docs/mcp.json.
        {
            std::ifstream fc(BA_BUSQUEDA_CATALOGO);
            CHECK(fc.good(), "abrir busqueda-catalogo.json");
            nlohmann::json bc;
            fc >> bc;
            int c1 = 0, c3 = 0, c8 = 0, cTot = 0;
            std::vector<std::string> perdidas;
            for (const auto& item : bc.at("casos")) {
                const std::string h = item.at("herramienta").get<std::string>();
                const std::string q = item.at("consulta").get<std::string>();
                const int p = puesto(full, q, h);
                ++cTot;
                if (p == 0) ++c1;
                if (p >= 0 && p < 3) ++c3;
                if (p >= 0 && p < 8) ++c8;
                else perdidas.push_back(h + " | \"" + q + "\"");
            }
            std::printf("  cobertura ciega (%d tools): primera %d/%d (%.1f%%) | top-3 %d/%d (%.1f%%) | top-8 %d/%d (%.1f%%)\n",
                        cTot, c1, cTot, 100.0 * c1 / std::max(1, cTot),
                        c3, cTot, 100.0 * c3 / std::max(1, cTot),
                        c8, cTot, 100.0 * c8 / std::max(1, cTot));
            if (!perdidas.empty()) {
                std::printf("  fuera de top-8 (%zu):\n", perdidas.size());
                for (size_t k = 0; k < std::min<size_t>(perdidas.size(), 40); ++k)
                    std::printf("    - %s\n", perdidas[k].c_str());
            }
            CHECK(cTot == static_cast<int>(nombres.size()), "busqueda-catalogo cubre el 100%% de docs/mcp.json");
            // Pisos de regresion para las 862 herramientas reales en prueba ciega.
            CHECK(c1 * 100 >= cTot * 80, "cobertura ciega 862 tools: al menos 80%% primera");
            CHECK(c8 * 100 >= cTot * 92, "cobertura ciega 862 tools: al menos 92%% en top-8");
        }
#endif
    }
#endif

    if (g_fallos == 0) {
        std::printf("test_mcp_busqueda: OK\n");
        return 0;
    }
    std::printf("test_mcp_busqueda: %d fallo(s)\n", g_fallos);
    return 1;
}
