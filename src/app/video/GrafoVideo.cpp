// src/app/video/GrafoVideo.cpp — ver GrafoVideo.hpp

#include "video/GrafoVideo.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <tuple>

namespace ba::app::video {

using json = nlohmann::json;

namespace {

/// Grilla del editor: columnas de 220 (tarjetas de 180 y lugar para el cable), paso 20.
constexpr int kColumna = 220;

bool esFiltro(const std::string& t) {
    return t == "color" || t == "croma" || t == "recorte" || t == "obs" || t == "gst" || t == "retardo" ||
           t == "rostros" || t == "normalizar" || t == "sincro" || t == "superres" || t == "ptz" || t == "seguir" || t == "vista360";
}

json fabrica(const std::string& tipo) {
    if (tipo == "color") return {{"brillo", 0.0}, {"contraste", 1.0}, {"saturacion", 1.0}, {"gamma", 1.0}};
    if (tipo == "croma")
        return {{"clave", 0x00B140}, {"similitud", 0.4}, {"suavidad", 0.08}, {"derrame", 0.1}};
    if (tipo == "recorte")
        return {{"izquierda", 0.0}, {"arriba", 0.0},    {"derecha", 0.0},
                {"abajo", 0.0},     {"espejoH", false}, {"espejoV", false}};
    if (tipo == "salida") return {{"nombre", ""}};
    // Una imagen 360 (equirectangular) vista como una cámara común: hacia dónde mira
    // (`yaw` -180..180, `pitch` -90..90, en grados), cuánto abre (`fov`, el campo
    // vertical) y el tamaño del cuadro que sale (`ancho` x `alto`; 0 = como entra).
    // El elemento ba360: en la GPU, ba360gl o ba360d3d12 (lo elige el motor).
    if (tipo == "vista360" || tipo == "panoramica") {
        const bool pano = tipo == "panoramica";
        json p{{"yaw", 0.0},       {"pitch", 0.0},      {"fov", 90.0},       {"tira_campo", 180.0},
               {"ancho", pano ? 0 : 1920}, {"alto", pano ? 0 : 1080},
               {"modo", pano ? "lentes" : "equirect"}, {"ver", pano ? "tira" : "vista"}, {"mezcla", 5.0},
               {"guia", "ninguna"}, {"guia_x", 0.5},     {"guia_y", 0.5},     {"guia_ancho", 0.5}, {"guia_alto", 0.5},
               {"guia_grosor", 3.0}, {"guia_color", 0xFF00FF00LL}};
        for (int i = 1; i <= kMaxLentes360; ++i) {
            const std::string b = "lente" + std::to_string(i) + "_";
            p[b + "tipo"] = pano ? "normal" : "ojo";
            for (const auto& [k, v] : std::initializer_list<std::pair<const char*, double>>{
                     {"x", 0.5}, {"y", 0.5}, {"radio", 0.5}, {"campo", pano ? 60.0 : 190.0}, {"yaw", 0},
                     {"pitch", 0}, {"roll", 0}, {"k1", 0}, {"k2", 0}})
                p[b + k] = v;
        }
        // La Panorámica (del estudio): un stream por cámara, lado a lado en su lienzo
        // (lente_ancho x lente_alto cada uno), unidas en una imagen; de fábrica la tira,
        // del tamaño de la suma de las resoluciones. `nombre`: la fuente en las escenas.
        if (pano) {
            p["lente_ancho"] = 1920;
            p["lente_alto"] = 1080;
            p["nombre"] = "";
        }
        return p;
    }
    // `ms` (lo que se mide) manda sobre `cuadros` si es > 0.
    if (tipo == "retardo") return {{"cuadros", 0}, {"ms", 0}};
    // Una fuente que declara mal su color o su entrelazado: lo que dice
    // (declarado) y cómo es en verdad. El motor impone la colorimetría real en
    // las caps antes de convertir (capssetter). `desentrelazar`: no (lo que diga
    // la señal) | descartar | retro | mezclar | lineal | yadif | yadif2x; `campo`:
    // arriba | abajo.
    if (tipo == "normalizar")
        return {{"matriz_declarada", "709"}, {"rango_declarado", "limitado"}, {"matriz_real", "709"},
                {"rango_real", "limitado"},  {"desentrelazar", "no"},         {"campo", "arriba"}};
    // La huella para medir desfases (la pone video_sincronia y la saca al terminar).
    if (tipo == "sincro") return {{"auto", false}};
    // El elemento barostros (src/gst-plugins/rostros). `uso`: para qué la usa
    // Personas (mirar | autoalta | puerta | seguir; "" = nadie, la puso el
    // usuario); `auto`: la puso Personas sola (y la saca cuando no la necesita).
    // `fps`: análisis por segundo; `reconocer`: el vector de cada cara (Personas
    // lo pide siempre que la usa); `detector`: auto | vision | yunet. EL OVERLAY:
    // `marcar`, `estilo` (recuadro | esquinas | relleno | tapar | pixelar),
    // `color` (ARGB), `grosor`, `texto` (plantilla: {nombre} {cargo} {id}
    // {confianza} {n}), `texto_posicion` (arriba | abajo), `texto_tamano`.
    if (tipo == "rostros")
        return {{"uso", ""},           {"auto", false},          {"activo", true},       {"fps", 5.0},
                {"reconocer", false},  {"detector", "auto"},     {"confianza", 0.7},     {"marcar", false},
                {"estilo", "recuadro"}, {"color", 0xFFFFC83CLL}, {"grosor", 4},          {"texto", ""},
                {"texto_posicion", "arriba"}, {"texto_tamano", 0.035}};
    // Superresolución x2 (el plugin de GStreamer basuperres): `motor` auto | apple |
    // fsr | onnx (con `modelo`, la ruta del .onnx), `nitidez` (FSR), `proveedor`
    // (onnx: auto | cpu | coreml | dml), `activo`. Lo que la sigue trabaja al doble.
    // `plugin`: el id de un plugin de superresolución (video/SuperRes: el catálogo y
    // los instalados); la app lo traduce al motor y el modelo de ESTA máquina al
    // mandar el grafo (CoreML en la Mac, ONNX/DirectML o TensorRT en Windows…).
    if (tipo == "superres")
        return {{"plugin", ""},        {"motor", "auto"}, {"modelo", ""},   {"escala_red", 2},
                {"nitidez", 0.2},      {"proveedor", "auto"}, {"activo", true}, {"esperar", 0},
                {"unidades", "auto"}}; // CoreML: auto (Neural Engine), ane, gpu, cpu
    // El PTZ digital (baptz): uno por entrada, se crea solo y no se quita (se
    // apaga con `activo`); va donde se lo ponga. Lo maneja Cámaras PTZ.
    if (tipo == "ptz") return {{"activo", true}};
    // El seguimiento (baseguir): lee las caras de una tarjeta Rostros que esté
    // antes y decide el encuadre. `objetivo`: "" (nadie) | "id:N" | "persona:<id>"
    // | "x,y" (la cara más cercana a ese punto) | "mayor" | "centro".
    // `zoom`: 0 = no lo toca; >0 = el zoom que busca; `aire` (lugar arriba de la
    // cabeza), `suavidad` (s), `zona_muerta`, `perdida_s` (cuánto espera).
    if (tipo == "seguir")
        return {{"activo", true}, {"auto", false}, {"objetivo", ""},     {"zoom", 0.0},       {"tamano_cara", 0.0},
                {"aire", 0.12},   {"suavidad", 0.6},   {"zona_muerta", 0.04}, {"perdida_s", 3.0}};
    if (tipo == "obs") return {{"filtro", ""}, {"ajustes", json::object()}};
    // Un módulo de GStreamer: el elemento y sus propiedades (lo que cambia de fábrica).
    // `esperar` (ms): 0 entrega el cuadro anterior (1 cuadro de latencia, nunca
    // frena el video); más espera el de ahora (sin latencia, puede frenar).
    if (tipo == "gst") return {{"elemento", ""}, {"propiedades", json::object()}, {"esperar", 0}};
    // Un controlador: el molde de una tarjeta (`tarjeta` = su tipo, `params` =
    // sus parámetros) que manejan todas las tarjetas conectadas a su `ctl`.
    if (tipo == "control") return {{"tarjeta", ""}, {"params", json::object()}};
    // Por puerto: {"in_0": {x, y, ancho, alto, opacidad, orden}} (lo ejecuta el estudio).
    // `nombre`: la fuente con la que se pone en las escenas. Sin capas: mosaico.
    if (tipo == "compositor")
        return {{"ancho", 0}, // 0: el tamaño del lienzo del estudio
                {"alto", 0},
                {"fondo", 0xFF000000LL},
                {"nombre", ""},
                {"capas", json::object()}};
    // Una Mezcla de GStreamer: el módulo (`elemento`) y sus propiedades, las de cada pad
    // (`pads`: {"sink_0": {"xpos": 10}}), sus plantillas de pads ([{nombre, pedido}],
    // de la introspección; de ahí salen los puertos), el lienzo y la fuente (`nombre`).
    if (tipo == "mezcla")
        return {{"elemento", ""}, {"propiedades", json::object()}, {"pads", json::object()},
                {"plantillas", json::array()}, {"ancho", 0}, {"alto", 0}, {"nombre", ""}};
    if (tipo == "entrada" || tipo == "escena") return {{"fuente", ""}};
    return json::object();
}

std::string titulo(const std::string& tipo) {
    if (tipo == "entrada") return ba::i18n::traducir("grafo", "Entrada");
    if (tipo == "escena") return ba::i18n::traducir("grafo", "A la escena");
    if (tipo == "color") return ba::i18n::traducir("grafo", "Color");
    if (tipo == "croma") return ba::i18n::traducir("grafo", "Croma");
    if (tipo == "recorte") return ba::i18n::traducir("grafo", "Recorte y espejo");
    if (tipo == "vista360") return ba::i18n::traducir("grafo", "Vista 360");
    if (tipo == "panoramica") return ba::i18n::traducir("grafo", "Panorámica");
    if (tipo == "salida") return ba::i18n::traducir("grafo", "Salida");
    if (tipo == "retardo") return ba::i18n::traducir("grafo", "Retardo");
    if (tipo == "normalizar") return ba::i18n::traducir("grafo", "Normalizar");
    if (tipo == "sincro") return ba::i18n::traducir("grafo", "Sincronía");
    if (tipo == "rostros") return ba::i18n::traducir("grafo", "Rostros");
    if (tipo == "ptz") return "PTZ";
    if (tipo == "seguir") return ba::i18n::traducir("grafo", "Seguimiento");
    if (tipo == "obs") return ba::i18n::traducir("grafo", "Filtro");
    if (tipo == "gst") return ba::i18n::traducir("grafo", "Módulo");
    if (tipo == "superres") return ba::i18n::traducir("grafo", "Superresolución");
    if (tipo == "control") return ba::i18n::traducir("grafo", "Controlador");
    if (tipo == "compositor") return ba::i18n::traducir("grafo", "Compositor");
    if (tipo == "mezcla") return ba::i18n::traducir("grafo", "Mezcla de GStreamer");
    return tipo;
}

/// Un id legible y estable a partir del nombre de la entrada (sin acentos ni espacios).
std::string slug(const std::string& original) {
    // Las letras con tilde, a su letra (UTF-8: «Cámara» -> «camara»).
    static const std::pair<const char*, char> kTildes[] = {
        {"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ü", 'u'}, {"ñ", 'n'},
        {"Á", 'a'}, {"É", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ú", 'u'}, {"Ü", 'u'}, {"Ñ", 'n'}};
    std::string s = original;
    for (const auto& [con, sin] : kTildes)
        for (size_t p = s.find(con); p != std::string::npos; p = s.find(con, p))
            s.replace(p, std::strlen(con), 1, sin);
    std::string out;
    bool guion = false;
    for (unsigned char c : s) {
        // Los bytes de un acento (UTF-8) se saltean ANTES de preguntar nada:
        // con el locale de la app, isalnum/tolower los toman por Latin-1 y
        // los cambian, y el id queda con UTF-8 roto (el json se cae al guardar).
        if (c >= 0x80) continue;
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')) {
            out += static_cast<char>(c);
            guion = false;
        } else if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
            guion = false;
        } else if (!guion && !out.empty()) {
            out += '-';
            guion = true;
        }
    }
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    return out.empty() ? "entrada" : out;
}

/// Mezcla `b` en `a`: los objetos clave por clave (a cualquier profundidad),
/// lo demás se reemplaza, y un null saca la clave (como JSON merge patch).
void mezclar(json& a, const json& b) {
    if (!a.is_object() || !b.is_object()) {
        a = b;
        return;
    }
    for (auto it = b.begin(); it != b.end(); ++it) {
        if (it.value().is_null())
            a.erase(it.key());
        else
            mezclar(a[it.key()], it.value());
    }
}

/// El número de un puerto a pedido con ese prefijo («in_3» con «in_» -> 3); -1 si no es.
int indiceEn(const std::string& puerto, const std::string& prefijo) {
    if (prefijo.empty() || puerto.rfind(prefijo, 0) != 0 || puerto.size() <= prefijo.size() || puerto.size() > prefijo.size() + 6)
        return -1;
    for (size_t i = prefijo.size(); i < puerto.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(puerto[i]))) return -1;
    return std::stoi(puerto.substr(prefijo.size()));
}

int indicePedido(const std::string& puerto) { return indiceEn(puerto, "in_"); }

/// El prefijo de una plantilla a pedido de GStreamer («sink_%u» -> «sink_»); "" si no tiene «%».
std::string prefijoPlantilla(const std::string& plantilla) {
    const auto p = plantilla.find('%');
    return p == std::string::npos ? std::string() : plantilla.substr(0, p);
}

} // namespace

namespace {

/// Un parámetro documentado: clave, tipo (numero | entero | texto | si_no |
/// opcion | color), qué hace y, según el tipo, rango u opciones.
json param(const char* clave, const char* tipo, const std::string& descripcion, json extra = json::object()) {
    json p{{"clave", clave}, {"tipo", tipo}, {"descripcion", descripcion}};
    for (auto it = extra.begin(); it != extra.end(); ++it) p[it.key()] = it.value();
    return p;
}

} // namespace

std::string GrafoVideo::ayudaTextoOverlay() {
    return ba::i18n::traducir("grafo", "EL TEXTO DEL OVERLAY (tarjeta Rostros, parámetro `texto`) es una plantilla: se escribe lo que se quiera y "
           "estas marcas se reemplazan por lo de cada cara:\n"
           "  {nombre}     quién es (lo pone Personas cuando la reconoce; vacío si no)\n"
           "  {cargo}      su cargo, de su ficha en Personas\n"
           "  {id}         el número de la cara (se conserva mientras se mueve)\n"
           "  {confianza}  qué tan segura está la detección («91 %»)\n"
           "  {n}          cuántas caras hay en el cuadro\n"
           "Lo que queda vacío no deja separadores colgando: «{nombre} — {cargo}» sin cargo muestra solo el nombre, y "
           "si no queda nada no hay cartel. Ejemplos: «{nombre}», «{nombre} — {cargo}», «Cara {id}», «{confianza}», "
           "«{nombre} #{id}». `texto_posicion`: arriba | abajo de la cara (si arriba no entra, va abajo); "
           "`texto_tamano`: fracción del alto del video (0,035 = 3,5 %); el color es el de la marca (`color`). Vacío = sin texto.");
}

json GrafoVideo::parametrosDe(const std::string& tipo) {
    json l = json::array();
    if (tipo == "rostros") {
        l.push_back(param("activo", "si_no", ba::i18n::traducir("grafo", "Analizar; si no, la imagen solo pasa.")));
        l.push_back(param("fps", "numero", ba::i18n::traducir("grafo", "Análisis por segundo (la imagen pasa siempre a su ritmo)."), {{"min", 0.5}, {"max", 30}}));
        l.push_back(param("reconocer", "si_no", ba::i18n::traducir("grafo", "Sacar el vector de cada cara para la libreta de Personas (lo prende sola Personas cuando usa la cámara).")));
        l.push_back(param("detector", "opcion", ba::i18n::traducir("grafo", "Quién encuentra las caras: auto (Apple Vision en la Mac si no hace falta reconocer; si no, YuNet), vision o yunet."), {{"opciones", {"auto", "vision", "yunet"}}}));
        l.push_back(param("confianza", "numero", ba::i18n::traducir("grafo", "Descarta las detecciones dudosas."), {{"min", 0.1}, {"max", 1}}));
        l.push_back(param("marcar", "si_no", ba::i18n::traducir("grafo", "Dibujar el overlay sobre cada cara.")));
        l.push_back(param("estilo", "opcion", ba::i18n::traducir("grafo", "Cómo se marca: recuadro, esquinas, relleno (translúcido), tapar (color sólido) o pixelar. Tapar y pixelar no demoran la imagen, así que una cara puede verse un instante: para lo que se transmite, usá «Ocultar rostros»."), {{"opciones", {"recuadro", "esquinas", "relleno", "tapar", "pixelar"}}}));
        l.push_back(param("color", "color", ba::i18n::traducir("grafo", "Color de la marca y del texto (ARGB, 0xFFFFC83C de fábrica).")));
        l.push_back(param("grosor", "entero", ba::i18n::traducir("grafo", "Grosor del borde en píxeles del video."), {{"min", 1}, {"max", 40}}));
        l.push_back(param("texto", "texto", ba::i18n::traducir("grafo", "Plantilla del texto sobre cada cara: {nombre} {cargo} {id} {confianza} {n} (ver la ayuda del texto).")));
        l.push_back(param("texto_posicion", "opcion", ba::i18n::traducir("grafo", "Dónde va el texto."), {{"opciones", {"arriba", "abajo"}}}));
        l.push_back(param("texto_tamano", "numero", ba::i18n::traducir("grafo", "Alto del texto, en fracción del alto del video."), {{"min", 0.01}, {"max", 0.2}}));
        l.push_back(param("uso", "texto", ba::i18n::traducir("grafo", "Para qué la usa Personas (mirar, autoalta, puerta, seguir); vacío = la puso el usuario. Lo maneja la app.")));
    } else if (tipo == "seguir") {
        l.push_back(param("activo", "si_no", ba::i18n::traducir("grafo", "Seguir; si no, pasa sin hacer nada.")));
        l.push_back(param("objetivo", "texto", ba::i18n::traducir("grafo", "A quién: vacío (nadie) | id:N (la cara número N) | persona:X (id de su ficha o su nombre) | x,y (la cara más cercana a ese punto de la toma, 0..1) | mayor (la más grande) | centro (la más cercana al centro).")));
        l.push_back(param("zoom", "numero", ba::i18n::traducir("grafo", "El zoom que busca; 0 = no tocarlo."), {{"min", 0}, {"max", 8}}));
        l.push_back(param("tamano_cara", "numero", ba::i18n::traducir("grafo", "Qué parte del alto ocupa la cara (calcula el zoom); 0 = no ajustarlo."), {{"min", 0}, {"max", 1}}));
        l.push_back(param("aire", "numero", ba::i18n::traducir("grafo", "Cuánto queda la cara arriba del centro, en fracción del alto (deja aire arriba de la cabeza)."), {{"min", -0.5}, {"max", 0.5}}));
        l.push_back(param("suavidad", "numero", ba::i18n::traducir("grafo", "Constante de tiempo del movimiento, en segundos."), {{"min", 0.05}, {"max", 10}}));
        l.push_back(param("zona_muerta", "numero", ba::i18n::traducir("grafo", "Lo que se puede correr la cara sin mover nada (que no tiemble)."), {{"min", 0}, {"max", 0.5}}));
        l.push_back(param("perdida_s", "numero", ba::i18n::traducir("grafo", "Segundos que la busca donde estaba antes de soltarla."), {{"min", 0}, {"max", 60}}));
    } else if (tipo == "ptz") {
        l.push_back(param("activo", "si_no", ba::i18n::traducir("grafo", "Encender o apagar el PTZ digital de esta entrada (también en Cámaras PTZ).")));
    } else if (tipo == "color") {
        l.push_back(param("brillo", "numero", ba::i18n::traducir("grafo", "Suma luz (-1..1)."), {{"min", -1}, {"max", 1}}));
        l.push_back(param("contraste", "numero", ba::i18n::traducir("grafo", "1 = sin cambio."), {{"min", 0}, {"max", 2}}));
        l.push_back(param("saturacion", "numero", ba::i18n::traducir("grafo", "0 = blanco y negro, 1 = sin cambio."), {{"min", 0}, {"max", 2}}));
        l.push_back(param("gamma", "numero", ba::i18n::traducir("grafo", "1 = sin cambio."), {{"min", 0.2}, {"max", 3}}));
    } else if (tipo == "croma") {
        l.push_back(param("clave", "color", ba::i18n::traducir("grafo", "El color de fondo a sacar (RGB, 0x00B140 = verde).")));
        l.push_back(param("similitud", "numero", ba::i18n::traducir("grafo", "Cuánto se parece un color para irse."), {{"min", 0}, {"max", 1}}));
        l.push_back(param("suavidad", "numero", ba::i18n::traducir("grafo", "Suavidad del borde."), {{"min", 0}, {"max", 1}}));
        l.push_back(param("derrame", "numero", ba::i18n::traducir("grafo", "Quita el reflejo del color en la persona."), {{"min", 0}, {"max", 1}}));
    } else if (tipo == "recorte") {
        for (const char* k : {"izquierda", "arriba", "derecha", "abajo"})
            l.push_back(param(k, "numero", ba::i18n::traducir("grafo", "Cuánto se recorta de ese lado (fracción del cuadro; queda transparente)."), {{"min", 0}, {"max", 0.5}}));
        l.push_back(param("espejoH", "si_no", ba::i18n::traducir("grafo", "Espejo horizontal.")));
        l.push_back(param("espejoV", "si_no", ba::i18n::traducir("grafo", "Espejo vertical.")));
    } else if (tipo == "vista360" || tipo == "panoramica") {
        if (tipo == "panoramica") {
            l.push_back(param("nombre", "texto", ba::i18n::traducir("grafo", "La fuente con la que se pone en las escenas.")));
            l.push_back(param("lente_ancho", "entero", ba::i18n::traducir("grafo", "Ancho del stream de cada cámara (su franja en el lienzo)."), {{"min", 64}, {"max", 7680}}));
            l.push_back(param("lente_alto", "entero", ba::i18n::traducir("grafo", "Alto del stream de cada cámara."), {{"min", 64}, {"max", 4320}}));
        } else {
            l.push_back(param("modo", "opcion", ba::i18n::traducir("grafo", "Lo que entra: equirectangular, un ojo de pez, dos lado a lado o varias cámaras lado a lado (`lentes` las cuenta la tarjeta: de 1 a 8)."), {{"opciones", {"equirect", "ojo", "dos-ojos", "lentes"}}}));
        }
        l.push_back(param("ver", "opcion", ba::i18n::traducir("grafo", "Lo que sale: la vista (una cámara común: el PTZ), la tira (la panorámica), el panorama (la esfera entera) o la entrada con los círculos y las franjas (para calibrar)."), {{"opciones", {"vista", "tira", "panorama", "entrada"}}}));
        l.push_back(param("yaw", "numero", ba::i18n::traducir("grafo", "Hacia dónde mira, de costado (grados): el pan (en la tira, su centro)."), {{"min", -180}, {"max", 180}}));
        l.push_back(param("pitch", "numero", ba::i18n::traducir("grafo", "Hacia arriba o abajo (grados): el tilt."), {{"min", -90}, {"max", 90}}));
        l.push_back(param("fov", "numero", ba::i18n::traducir("grafo", "La vista: cuánto abre (grados, vertical): el zoom."), {{"min", 10}, {"max", 170}}));
        l.push_back(param("tira_campo", "numero", ba::i18n::traducir("grafo", "La tira: cuántos grados de costado entran."), {{"min", 10}, {"max", 360}}));
        l.push_back(param("ancho", "entero", ba::i18n::traducir("grafo", "Ancho del cuadro que sale (0 = como entra: en la Panorámica, la suma de las cámaras)."), {{"min", 0}, {"max", 16384}}));
        l.push_back(param("alto", "entero", ba::i18n::traducir("grafo", "Alto del cuadro que sale (0 = como entra)."), {{"min", 0}, {"max", 8192}}));
        l.push_back(param("mezcla", "numero", ba::i18n::traducir("grafo", "Franja donde se mezclan dos cámaras que se pisan (grados)."), {{"min", 0}, {"max", 40}}));
        for (int i = 1; i <= kMaxLentes360; ++i) {
            const std::string b = "lente" + std::to_string(i) + "_", cual = std::to_string(i);
            l.push_back(param((b + "tipo").c_str(), "opcion", ba::i18n::llenar(ba::i18n::traducir("grafo", "Ojo de pez o común (lente %1)"), {cual}), {{"opciones", {"ojo", "normal"}}}));
            const auto lp = [&](const char* k, const std::string& d, double mn, double mx) {
                l.push_back(param((b + k).c_str(), "numero", ba::i18n::llenar(d, {cual}), {{"min", mn}, {"max", mx}}));
            };
            lp("x", ba::i18n::traducir("grafo", "Centro óptico, de costado (fracción de su franja) (lente %1)"), -0.5, 1.5);
            lp("y", ba::i18n::traducir("grafo", "Centro óptico, de arriba abajo (fracción del alto) (lente %1)"), -0.5, 1.5);
            lp("radio", ba::i18n::traducir("grafo", "Ojo de pez: radio del círculo (fracción del alto) (lente %1)"), 0.05, 1.5);
            lp("campo", ba::i18n::traducir("grafo", "Lo que cubre (grados): el círculo, o el ancho si es común (lente %1)"), 10, 270);
            lp("yaw", ba::i18n::traducir("grafo", "Cómo encaja: hacia dónde mira, de costado (grados) (lente %1)"), -180, 180);
            lp("pitch", ba::i18n::traducir("grafo", "Cómo encaja: inclinación (grados) (lente %1)"), -90, 90);
            lp("roll", ba::i18n::traducir("grafo", "Cómo encaja: rotación sobre su eje (grados) (lente %1)"), -180, 180);
            lp("k1", ba::i18n::traducir("grafo", "Deformación k1 (barril < 0 < cojín) (lente %1)"), -1, 1);
            lp("k2", ba::i18n::traducir("grafo", "Deformación k2 (lente %1)"), -1, 1);
        }
        l.push_back(param("guia", "opcion", ba::i18n::traducir("grafo", "Un dibujo encima para calibrar a mano: se ajustan las cámaras hasta que lo filmado coincida."), {{"opciones", {"ninguna", "rectangulo", "circulo", "grilla", "cruz", "esfera"}}}));
        l.push_back(param("guia_x", "numero", ba::i18n::traducir("grafo", "Centro de la guía, de costado (fracción de la salida)."), {{"min", -1}, {"max", 2}}));
        l.push_back(param("guia_y", "numero", ba::i18n::traducir("grafo", "Centro de la guía, de arriba abajo."), {{"min", -1}, {"max", 2}}));
        l.push_back(param("guia_ancho", "numero", ba::i18n::traducir("grafo", "Ancho de la guía (fracción; en la grilla, el paso)."), {{"min", 0}, {"max", 2}}));
        l.push_back(param("guia_alto", "numero", ba::i18n::traducir("grafo", "Alto de la guía (fracción; en la grilla, el paso)."), {{"min", 0}, {"max", 2}}));
        l.push_back(param("guia_grosor", "numero", ba::i18n::traducir("grafo", "Grosor de la línea (píxeles)."), {{"min", 0.5}, {"max", 40}}));
        l.push_back(param("guia_color", "color", ba::i18n::traducir("grafo", "Color de la guía (ARGB).")));
    } else if (tipo == "retardo") {
        l.push_back(param("cuadros", "entero", ba::i18n::traducir("grafo", "Cuadros de atraso."), {{"min", 0}, {"max", 120}}));
        l.push_back(param("ms", "entero", ba::i18n::traducir("grafo", "Milisegundos de atraso (manda sobre `cuadros` si es > 0).")));
    } else if (tipo == "superres") {
        l.push_back(param("plugin", "texto", ba::i18n::traducir("grafo", "El id de un plugin de superresolución (video_superres_plugins).")));
        l.push_back(param("motor", "opcion", ba::i18n::traducir("grafo", "auto, apple, fsr u onnx."), {{"opciones", {"auto", "apple", "fsr", "onnx"}}}));
        l.push_back(param("modelo", "texto", ba::i18n::traducir("grafo", "Con motor onnx: la ruta del .onnx.")));
        l.push_back(param("escala_red", "entero", ba::i18n::traducir("grafo", "Cuánto agranda el modelo (2 = x2).")));
        l.push_back(param("nitidez", "numero", ba::i18n::traducir("grafo", "Nitidez (FSR)."), {{"min", 0}, {"max", 2}}));
        l.push_back(param("proveedor", "opcion", ba::i18n::traducir("grafo", "ONNX: dónde corre."), {{"opciones", {"auto", "cpu", "coreml", "dml"}}}));
        l.push_back(param("unidades", "opcion", ba::i18n::traducir("grafo", "CoreML: dónde corre (auto = Neural Engine)."), {{"opciones", {"auto", "ane", "gpu", "cpu"}}}));
        l.push_back(param("esperar", "entero", ba::i18n::traducir("grafo", "ms: 0 entrega el cuadro anterior (nunca frena); más espera el de ahora.")));
        l.push_back(param("activo", "si_no", ba::i18n::traducir("grafo", "Encender o apagar.")));
    } else if (tipo == "salida") {
        l.push_back(param("nombre", "texto", ba::i18n::traducir("grafo", "El nombre de la fuente que se publica para las escenas.")));
    }
    else if (tipo == "normalizar") {
        l.push_back(param("matriz_declarada", "opcion", ba::i18n::traducir("grafo", "La matriz de color que dice la fuente."), {{"opciones", {"601", "709", "2020"}}}));
        l.push_back(param("matriz_real", "opcion", ba::i18n::traducir("grafo", "La que es en verdad (si es distinta, se corrige)."), {{"opciones", {"601", "709", "2020"}}}));
        l.push_back(param("rango_declarado", "opcion", ba::i18n::traducir("grafo", "El rango que dice la fuente."), {{"opciones", {"limitado", "completo"}}}));
        l.push_back(param("rango_real", "opcion", ba::i18n::traducir("grafo", "El rango de verdad (lavado o empastado = está mal)."), {{"opciones", {"limitado", "completo"}}}));
        l.push_back(param("desentrelazar", "opcion", ba::i18n::traducir("grafo", "Forzar el desentrelazado (una que dice progresiva y no es); no = lo que diga la señal."),
                          {{"opciones", {"no", "descartar", "retro", "mezclar", "lineal", "yadif", "yadif2x"}}}));
        l.push_back(param("campo", "opcion", ba::i18n::traducir("grafo", "Qué campo va primero."), {{"opciones", {"arriba", "abajo"}}}));
    } else if (tipo == "compositor") {
        l.push_back(param("ancho", "entero", ba::i18n::traducir("grafo", "Ancho del lienzo; 0 = el del estudio.")));
        l.push_back(param("alto", "entero", ba::i18n::traducir("grafo", "Alto del lienzo; 0 = el del estudio.")));
        l.push_back(param("fondo", "color", ba::i18n::traducir("grafo", "Color de fondo (ARGB, 0xFF000000 = negro).")));
        l.push_back(param("nombre", "texto", ba::i18n::traducir("grafo", "La fuente con la que se pone en las escenas.")));
        l.push_back(param("capas", "texto", ba::i18n::traducir("grafo", "Por puerto, {\"in_N\": {x, y, ancho, alto (0..1 del lienzo), opacidad, orden, ajuste encajar|llenar}}; sin capas, mosaico.")));
    } else if (tipo == "mezcla") {
        l.push_back(param("elemento", "texto", ba::i18n::traducir("grafo", "El módulo de GStreamer de varias entradas (video_modulos: los que dicen `mezcla`).")));
        l.push_back(param("propiedades", "texto", ba::i18n::traducir("grafo", "Sus propiedades, con los nombres de GStreamer (video_filtros con el id las lista).")));
        l.push_back(param("pads", "texto", ba::i18n::traducir("grafo", "Las propiedades de cada entrada, por puerto: {\"sink_0\": {\"xpos\": 10, \"alpha\": 0.5}} (video_filtros con el id y `puerto` las lista).")));
        l.push_back(param("ancho", "entero", ba::i18n::traducir("grafo", "Ancho de lo que sale; 0 = el del estudio.")));
        l.push_back(param("alto", "entero", ba::i18n::traducir("grafo", "Alto de lo que sale; 0 = el del estudio.")));
        l.push_back(param("nombre", "texto", ba::i18n::traducir("grafo", "La fuente con la que se pone en las escenas.")));
    } else if (tipo == "gst") {
        l.push_back(param("elemento", "texto", ba::i18n::traducir("grafo", "El módulo de GStreamer (video_modulos).")));
        l.push_back(param("propiedades", "texto", ba::i18n::traducir("grafo", "Sus propiedades, con los nombres de GStreamer (video_filtros las lista).")));
        l.push_back(param("esperar", "entero", ba::i18n::traducir("grafo", "ms: 0 entrega el cuadro anterior; más espera el de ahora.")));
    }
    return l;
}

json GrafoVideo::eventosDe(const std::string& tipo) {
    // Lo que cada tarjeta manda y escucha, todo con mecanismos estándar de
    // GStreamer (eventos propios, mensajes al bus, metas). Se ve en Racks.
    if (tipo == "rostros")
        return {{"manda",
                 {ba::i18n::traducir("grafo", "evento «ba/rostros» hacia abajo y hacia arriba (json con las caras: id, x, y, ancho, alto 0..1, "
                  "confianza, nombre, cargo, persona, toma; ventana del PTZ, video, detector, ms, pts)"),
                  ba::i18n::traducir("grafo", "meta GstVideoRegionOfInterestMeta «face» en cada cuadro (parámetro «ba-rostro»)"),
                  ba::i18n::traducir("grafo", "mensaje de elemento «ba-rostros» al bus (el mismo json y el cuadro analizado)")}},
                {"escucha",
                 {ba::i18n::traducir("grafo", "«ba/ptz» (la ventana del PTZ: para dar cada cara también en la toma)"),
                  ba::i18n::traducir("grafo", "«ba/control» con rostros_etiquetas (quién es cada cara, lo manda Personas)")}}};
    if (tipo == "seguir")
        return {{"manda",
                 {ba::i18n::traducir("grafo", "evento «ba/encuadre» hacia arriba y hacia abajo (x, y, zoom, suavidad, id; o soltar=true)"),
                  ba::i18n::traducir("grafo", "mensaje de elemento «ba-seguir» al bus (estado, a quién sigue, el encuadre)")}},
                {"escucha",
                 {ba::i18n::traducir("grafo", "«ba/rostros» venga de antes o de después"), ba::i18n::traducir("grafo", "«ba/ptz» (dónde está la ventana)"),
                  ba::i18n::traducir("grafo", "«ba/control» con seguir_objetivo")}}};
    if (tipo == "ptz")
        return {{"manda", {ba::i18n::traducir("grafo", "evento «ba/ptz» hacia abajo cuando cambia la ventana (x, y, zoom, moviendo)")}},
                {"escucha", {ba::i18n::traducir("grafo", "«ba/encuadre» venga de antes o de después (lo sigue 1,5 s; si no llega más, suelta)")}}};
    return json::object();
}

json GrafoVideo::catalogo() {
    json out = json::array();
    const std::tuple<const char*, std::string, const char*> tipos[] = {
        {"color", ba::i18n::traducir("grafo", "Brillo, contraste, saturación y gamma."), "entrada"},
        {"croma", ba::i18n::traducir("grafo", "Saca un fondo de color (verde de fábrica): queda transparente."), "entrada"},
        {"recorte", ba::i18n::traducir("grafo", "Recorta los bordes (quedan transparentes) y da vuelta la imagen."), "entrada"},
        {"vista360",
         ba::i18n::traducir("grafo", "Una cámara 360 (imagen equirectangular) vista como una cámara común: hacia dónde mira y cuánto abre. "
         "Corre en la placa de video (OpenGL en Mac y Linux, Direct3D 12 en Windows): la imagen no baja a la "
         "memoria de la máquina."),
         "entrada"},
        {"rostros",
         ba::i18n::traducir("grafo", "Encuentra, sigue y reconoce caras (elemento barostros): mira la toma entera de la cámara, sin demorar "
         "la imagen. Con «marcar», un overlay sobre cada cara (recuadro, esquinas, relleno, tapar o pixelar; para no mostrar caras en lo "
         "que se transmite, mejor «Ocultar rostros», que espera a mirar antes de mostrar) con un texto ({nombre}, {cargo}, {id}, {confianza}). Publica las caras en cada cuadro (metas de región de "
         "GStreamer) y en eventos «ba/rostros» para el resto de la cadena; Personas y el seguimiento del PTZ la "
         "usan."),
         "entrada"},
        {"ptz",
         ba::i18n::traducir("grafo", "Pan, tilt y zoom digital (elemento baptz): uno por entrada, va donde se lo ponga en la cadena. Lo manejan "
         "Cámaras PTZ, el joystick y los presets; sigue el encuadre que le pida una tarjeta Seguimiento (evento "
         "«ba/encuadre», venga de antes o de después) y publica su ventana («ba/ptz»)."),
         "entrada"},
        {"seguir",
         ba::i18n::traducir("grafo", "Sigue a una cara (elemento baseguir, no toca la imagen): lee las caras de una tarjeta Rostros (antes o "
         "después), elige a quién (`objetivo`) y le manda el encuadre al PTZ (antes o después) con eventos de "
         "GStreamer. Con una cámara motorizada, la app la mueve con pulsos."),
         "entrada"},
        {"normalizar",
         ba::i18n::traducir("grafo", "Corrige una fuente que declara mal su color (BT.601/709/2020, rango limitado/completo: la "
         "imagen se ve lavada o empastada) o su entrelazado. No copia píxeles: le dice al que convierte "
         "cómo es la señal de verdad."),
         "entrada"},
        {"retardo",
         ba::i18n::traducir("grafo", "Atrasa la imagen (`ms`, o `cuadros`): para sincronizar una cámara con otra o con el audio."),
         "entrada"},
        {"superres",
         ba::i18n::traducir("grafo", "Duplica la resolución (Apple en macOS 26, FSR 1 en cualquier GPU, o una red ONNX entrenada con la "
         "cámara): lo que la sigue trabaja al doble y la escena la recibe grande. Compensa el audio solo."),
         "entrada"},
        {"salida", ba::i18n::traducir("grafo", "Publica la imagen de ese punto como una fuente con nombre, para cualquier escena."),
         "entrada"},
        {"compositor", ba::i18n::traducir("grafo", "Junta varias entradas en una imagen (mosaico, imagen en imagen). Es del estudio."),
         "estudio"},
        {"mezcla",
         ba::i18n::traducir("grafo", "Cualquier módulo de GStreamer de varias entradas (compositor, glvideomixer, d3d12compositor, glmosaic, "
         "smpte, shapewipe, glstereomix…): sus entradas son las del módulo (a pedido o fijas) y cada una se "
         "cablea desde cualquier entrada; se ajustan sus propiedades y las de cada entrada (xpos, alpha, zorder…). "
         "Sale como una fuente con nombre para cualquier escena. En la placa si el módulo puede (Direct3D 12 en "
         "Windows, OpenGL en Mac y Linux). Se elige el módulo en el catálogo («+ Agregar como mezcla»). Es del estudio."),
         "estudio"},
        {"panoramica",
         ba::i18n::traducir("grafo", "Une varias cámaras (hasta 8, un stream cada una) en una sola imagen: una fila de cámaras comunes "
         "(la tira, del tamaño de la suma de sus resoluciones) o una 360 de ojos de pez (la vista, como un "
         "PTZ). Corrige la deformación de cada una y cómo encajan (centro, campo, montaje, distorsión) con "
         "una guía encima para calibrar. Todo en la placa. Es del estudio: un cable de cada cámara."),
         "estudio"},
        {"control",
         ba::i18n::traducir("grafo", "Maneja con UN ajuste las tarjetas iguales de varias entradas (la misma corrección de color "
         "en todas las cámaras): un cable de control a cada una."),
         "estudio"},
    };
    for (const auto& [t, d, a] : tipos)
        out.push_back(
            {{"tipo", t}, {"titulo", titulo(t)}, {"descripcion", d}, {"params", fabrica(t)}, {"parametros", parametrosDe(t)},
             {"eventos", eventosDe(t)}, {"ambito", a}});
    for (json& e : out)
        if (e.value("tipo", std::string()) == "rostros") e["texto_overlay"] = ayudaTextoOverlay();
    return out;
}

bool GrafoVideo::tipoValido(const std::string& t) {
    return esFiltro(t) || t == "salida" || esComposicion(t) || t == "control";
}

bool GrafoVideo::esComposicion(const std::string& t) { return t == "compositor" || t == "panoramica" || t == "mezcla"; }

std::string GrafoVideo::plantillaDePuerto(const Nodo& n, const std::string& puerto) {
    for (const auto& t : n.params.value("plantillas", json::array())) {
        const std::string nom = t.is_object() ? t.value("nombre", std::string()) : std::string();
        if (nom.empty()) continue;
        if (!t.value("pedido", false) ? nom == puerto : indiceEn(puerto, prefijoPlantilla(nom)) >= 0) return nom;
    }
    return {};
}

std::string GrafoVideo::idEntrada(const std::string& fuente) { return slug(fuente) + ".entrada"; }
std::string GrafoVideo::idEscena(const std::string& fuente) { return slug(fuente) + ".escena"; }

const GrafoVideo::Nodo* GrafoVideo::nodo(const std::string& id) const {
    for (const auto& n : nodos_)
        if (n.id == id) return &n;
    return nullptr;
}

std::vector<GrafoVideo::Cable> GrafoVideo::entrantes(const std::string& id) const {
    std::vector<Cable> out;
    for (const auto& c : cables_)
        if (c.hacia == id) out.push_back(c);
    return out;
}

std::vector<GrafoVideo::Cable> GrafoVideo::salientes(const std::string& id) const {
    std::vector<Cable> out;
    for (const auto& c : cables_)
        if (c.desde == id) out.push_back(c);
    return out;
}

std::vector<GrafoVideo::Puerto> GrafoVideo::puertosEntrada(const Nodo& n) const {
    if (n.tipo == "entrada" || n.tipo == "control") return {};
    // Un filtro tiene además su entrada de control (de un controlador).
    if (esFiltro(n.tipo)) return {{"in", "video", false}, {"ctl", "control", false}};
    if (n.tipo == "mezcla") {
        // Los del módulo: cada plantilla fija es un puerto; cada una a pedido, los
        // conectados (en orden) y uno libre, como el compositor.
        std::vector<Puerto> out;
        for (const auto& t : n.params.value("plantillas", json::array())) {
            const std::string nom = t.is_object() ? t.value("nombre", std::string()) : std::string();
            if (nom.empty()) continue;
            const std::string pre = prefijoPlantilla(nom);
            if (!t.value("pedido", false) || pre.empty()) {
                out.push_back({nom, "video", false});
                continue;
            }
            std::vector<int> usados;
            for (const auto& c : entrantes(n.id))
                if (indiceEn(c.entrada, pre) >= 0) usados.push_back(indiceEn(c.entrada, pre));
            std::sort(usados.begin(), usados.end());
            for (int i : usados) out.push_back({pre + std::to_string(i), "video", false});
            out.push_back({pre + std::to_string(usados.empty() ? 0 : usados.back() + 1), "video", true});
        }
        return out;
    }
    if (n.tipo != "compositor" && n.tipo != "panoramica") return {{"in", "video", false}};
    // A pedido: los conectados, en orden, y uno libre al final (en la Panorámica, hasta 8:
    // el puerto in_k es la cámara k+1, y su franja en el lienzo).
    std::vector<int> usados;
    for (const auto& c : entrantes(n.id))
        if (indicePedido(c.entrada) >= 0) usados.push_back(indicePedido(c.entrada));
    std::sort(usados.begin(), usados.end());
    std::vector<Puerto> out;
    for (int i : usados)
        out.push_back({"in_" + std::to_string(i), "video", false});
    const int libre = usados.empty() ? 0 : usados.back() + 1;
    if (n.tipo != "panoramica" || libre < kMaxLentes360) out.push_back({"in_" + std::to_string(libre), "video", true});
    return out;
}

std::vector<GrafoVideo::Puerto> GrafoVideo::puertosSalida(const Nodo& n) const {
    if (n.tipo == "escena" || n.tipo == "salida") return {};
    if (n.tipo == "control") return {{"ctl", "control", false}};
    return {{"out", "video", false}};
}

std::string GrafoVideo::idNuevo(const std::string& grupo, const std::string& tipo) const {
    const std::string base = (grupo.empty() ? std::string("estudio") : slug(grupo)) + "." + tipo;
    if (nodo(base) == nullptr) return base;
    for (int i = 2;; ++i) {
        const std::string id = base + "-" + std::to_string(i);
        if (nodo(id) == nullptr) return id;
    }
}

bool GrafoVideo::llega(const std::string& desde, const std::string& hasta) const {
    std::vector<std::string> pila{desde};
    std::set<std::string> visto;
    while (!pila.empty()) {
        const std::string n = pila.back();
        pila.pop_back();
        if (n == hasta) return true;
        if (!visto.insert(n).second) continue;
        for (const auto& c : cables_)
            if (c.desde == n) pila.push_back(c.hacia);
    }
    return false;
}

bool GrafoVideo::asegurarPtz(const std::string& fuente) {
    if (nodo(idEntrada(fuente)) == nullptr) return false;
    for (const auto& n : nodos_)
        if (n.grupo == fuente && n.tipo == "ptz") return false;
    std::string e;
    return !agregar("ptz", fuente, idEntrada(fuente), json::object(), &e).empty();
}

bool GrafoVideo::reubicar(const std::string& id, const std::string& despues, std::string* error) {
    Nodo* n = nullptr;
    for (auto& x : nodos_)
        if (x.id == id) n = &x;
    if (n == nullptr || !esFiltro(n->tipo)) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no es una tarjeta que se pueda mover en la cadena"), {id});
        return false;
    }
    if (despues == id) return true;
    const std::string grupo = n->grupo;
    // Se saca de donde está (lo de antes sigue a lo de después)...
    std::vector<Cable> antes = entrantes(id);
    antes.erase(std::remove_if(antes.begin(), antes.end(), [](const Cable& c) { return c.entrada == "ctl"; }),
                antes.end());
    const std::vector<Cable> sale = salientes(id);
    if (antes.size() != 1) {
        if (error)
            *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no está en una cadena simple (tiene %2 entradas)"),
                                      {id, std::to_string(antes.size())});
        return false;
    }
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) { return (c.desde == id || c.hacia == id) && c.entrada != "ctl"; }),
                  cables_.end());
    for (const auto& c : sale) cables_.push_back({antes[0].desde, antes[0].salida, c.hacia, c.entrada});
    // ...y se intercala después de `despues` (vacío = justo antes de la escena).
    std::string desde = despues;
    if (desde.empty()) {
        desde = idEntrada(grupo);
        for (const auto& c : entrantes(idEscena(grupo))) desde = c.desde;
    }
    const Nodo* d = nodo(desde);
    if (d == nullptr || d->grupo != grupo || puertosSalida(*d).empty()) {
        // No se pudo: vuelve a donde estaba.
        cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                     [&](const Cable& c) { return c.desde == antes[0].desde && c.salida == antes[0].salida; }),
                      cables_.end());
        cables_.push_back(antes[0]);
        for (const auto& c : sale) cables_.push_back(c);
        if (error)
            *error = ba::i18n::llenar(
                ba::i18n::traducir("grafo", "no hay una tarjeta «%1» de esta entrada después de la cual ponerla"), {desde});
        return false;
    }
    for (auto& c : cables_)
        if (c.desde == desde && c.entrada != "ctl") c.desde = id;
    cables_.push_back({desde, "out", id, "in"});
    n = nullptr;
    for (auto& x : nodos_)
        if (x.id == id) n = &x;
    n->x = d->x + kColumna;
    n->y = d->y;
    return true;
}

bool GrafoVideo::asegurarEntrada(const std::string& fuente) {
    const std::string ie = idEntrada(fuente), is = idEscena(fuente);
    bool creo = false;
    if (nodo(ie) == nullptr) {
        // Debajo de las que ya hay: cada entrada en su franja.
        int y = 0;
        for (const auto& n : nodos_)
            if (n.tipo == "entrada") y = std::max(y, n.y + 200);
        nodos_.push_back({ie, "entrada", fuente, fuente, 0, y, json{{"fuente", fuente}}});
        creo = true;
    }
    if (nodo(is) == nullptr) {
        const int y = nodo(ie)->y;
        nodos_.push_back({is, "escena", titulo("escena"), fuente, kColumna * 2, y, json{{"fuente", fuente}}});
        cables_.push_back({ie, "out", is, "in"});
        creo = true;
    }
    return creo;
}

std::vector<std::string> GrafoVideo::entradas() const {
    std::vector<std::string> out;
    for (const auto& n : nodos_)
        if (n.tipo == "entrada") out.push_back(n.grupo);
    return out;
}

std::string GrafoVideo::agregar(const std::string& tipo, const std::string& grupo, const std::string& despues,
                                const json& params, std::string* error) {
    if (!tipoValido(tipo)) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "no existe la tarjeta «%1»"), {tipo});
        return {};
    }
    if (tipo == "obs" && (!params.is_object() || params.value("filtro", std::string()).empty())) {
        if (error) *error = ba::i18n::traducir("grafo", "falta qué filtro de OBS (`filtro`)");
        return {};
    }
    if ((tipo == "gst" || tipo == "mezcla") && (!params.is_object() || params.value("elemento", std::string()).empty())) {
        if (error) *error = ba::i18n::traducir("grafo", "falta qué módulo de GStreamer (`elemento`)");
        return {};
    }
    if (tipo == "mezcla" && !(params.contains("plantillas") && params["plantillas"].is_array() && !params["plantillas"].empty())) {
        if (error)
            *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "faltan las entradas del módulo «%1» (`plantillas`)"),
                                      {params.value("elemento", std::string())});
        return {};
    }
    if (tipo == "ptz")
        for (const auto& m : nodos_)
            if (m.grupo == grupo && m.tipo == "ptz") {
                if (error)
                    *error = ba::i18n::llenar(
                        ba::i18n::traducir("grafo", "«%1» ya tiene su PTZ (%2): se mueve con video_tarjeta_mover"),
                        {grupo, m.id});
                return {};
            }
    Nodo n;
    n.tipo = tipo;
    n.etiqueta = titulo(tipo);
    n.params = fabrica(tipo);
    if (params.is_object())
        for (auto it = params.begin(); it != params.end(); ++it)
            n.params[it.key()] = it.value();
    // Un compositor (una mezcla) o un controlador es del estudio: suelto, a la derecha de todo.
    if (esComposicion(tipo) || tipo == "control") {
        n.grupo = "";
        n.id = idNuevo("", tipo);
        int x = 0;
        for (const auto& m : nodos_)
            x = std::max(x, m.x + kColumna);
        n.x = x;
        n.y = 0;
        nodos_.push_back(std::move(n));
        return nodos_.back().id;
    }
    if (grupo.empty() || nodo(idEntrada(grupo)) == nullptr) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no es una entrada del grafo"), {grupo});
        return {};
    }
    std::string desde = despues;
    if (desde.empty()) {
        desde = idEntrada(grupo);
        for (const auto& c : entrantes(idEscena(grupo)))
            desde = c.desde;
    }
    const Nodo* d = nodo(desde);
    if (d == nullptr || puertosSalida(*d).empty()) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "no hay una tarjeta «%1» de la que colgarla"), {desde});
        return {};
    }
    n.grupo = grupo;
    n.id = idNuevo(grupo, tipo);
    n.x = d->x + kColumna;
    n.y = d->y + (tipo == "salida" ? 140 : 0);
    if (tipo != "salida") {
        // Intercalado: lo que salía de `desde` sale ahora de la nueva, y lo
        // que venía después en la misma fila se corre una columna.
        for (auto& c : cables_)
            if (c.desde == desde) c.desde = n.id;
        for (auto& m : nodos_)
            if (m.grupo == grupo && m.x >= n.x && m.y == n.y && m.id != desde) m.x += kColumna;
    }
    cables_.push_back({desde, "out", n.id, "in"});
    nodos_.push_back(std::move(n));
    return nodos_.back().id;
}

bool GrafoVideo::quitar(const std::string& id, std::string* error) {
    const Nodo* n = nodo(id);
    if (n == nullptr) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "no existe la tarjeta «%1»"), {id});
        return false;
    }
    if (n->tipo == "entrada" || n->tipo == "escena") {
        if (error) *error = ba::i18n::traducir("grafo", "la entrada y la escena no se quitan");
        return false;
    }
    if (n->tipo == "ptz") {
        if (error) *error = ba::i18n::traducir("grafo", "el PTZ de la entrada no se quita: se apaga (activo) o se mueve de lugar");
        return false;
    }
    // Un filtro (una entrada, una salida) se puentea: lo de antes sigue a lo de después.
    std::vector<Cable> antes = entrantes(id);
    const std::vector<Cable> despues = salientes(id);
    antes.erase(std::remove_if(antes.begin(), antes.end(), [](const Cable& c) { return c.entrada == "ctl"; }),
                antes.end());
    const bool puentear = esFiltro(n->tipo) && antes.size() == 1;
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) { return c.desde == id || c.hacia == id; }),
                  cables_.end());
    if (puentear)
        for (const auto& c : despues)
            cables_.push_back({antes[0].desde, antes[0].salida, c.hacia, c.entrada});
    nodos_.erase(std::remove_if(nodos_.begin(), nodos_.end(), [&](const Nodo& x) { return x.id == id; }),
                 nodos_.end());
    return true;
}

std::string GrafoVideo::conectar(const std::string& desde, const std::string& salida,
                                 const std::string& hacia, const std::string& entrada, std::string* error) {
    const Nodo* d = nodo(desde);
    const Nodo* h = nodo(hacia);
    if (d == nullptr || h == nullptr) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "no existe «%1»"), {d == nullptr ? desde : hacia});
        return {};
    }
    const auto ps = puertosSalida(*d);
    const std::string sal = salida.empty() ? (ps.empty() ? std::string() : ps[0].id) : salida;
    if (std::none_of(ps.begin(), ps.end(), [&](const Puerto& p) { return p.id == sal; })) {
        if (error)
            *error = salida.empty()
                         ? ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene salida"), {d->etiqueta})
                         : ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene salida «%2»"), {d->etiqueta, salida});
        return {};
    }
    const std::string tipoSal =
        std::find_if(ps.begin(), ps.end(), [&](const Puerto& p) { return p.id == sal; })->tipo;
    const auto pe = puertosEntrada(*h);
    std::string ent = entrada;
    if (ent.empty()) {
        // El primer puerto del mismo tipo (en un compositor, el libre; en una mezcla, el
        // primero fijo sin cable o, si no, el libre de los a pedido).
        if ((h->tipo == "compositor" || h->tipo == "panoramica") && tipoSal == "video") ent = pe.back().id;
        if (h->tipo == "mezcla" && tipoSal == "video")
            for (const auto& p : pe) {
                const auto ocupado = std::any_of(cables_.begin(), cables_.end(),
                                                 [&](const Cable& c) { return c.hacia == hacia && c.entrada == p.id; });
                if (ent.empty() && (p.pedido || !ocupado)) ent = p.id;
            }
        for (const auto& p : pe)
            if (ent.empty() && p.tipo == tipoSal) ent = p.id;
    }
    const auto puerto = std::find_if(pe.begin(), pe.end(), [&](const Puerto& p) { return p.id == ent; });
    const bool valida = puerto != pe.end() || (h->tipo == "compositor" && indicePedido(ent) >= 0) ||
                        (h->tipo == "panoramica" && indicePedido(ent) >= 0 && indicePedido(ent) < kMaxLentes360) ||
                        (h->tipo == "mezcla" && !plantillaDePuerto(*h, ent).empty());
    if (!valida) {
        if (error)
            *error = !entrada.empty()
                         ? ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene entrada «%2»"), {h->etiqueta, entrada})
                     : tipoSal == "control"
                         ? ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene entrada de control"), {h->etiqueta})
                         : ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene entrada"), {h->etiqueta});
        return {};
    }
    const std::string tipoEnt = puerto != pe.end() ? puerto->tipo : "video";
    if (tipoEnt != tipoSal) {
        if (error)
            *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "un cable de %1 no va a una entrada de %2"), {tipoSal, tipoEnt});
        return {};
    }
    // Un controlador maneja tarjetas de SU tipo (y del mismo filtro o módulo).
    if (tipoSal == "control") {
        const json& m = d->params;
        const std::string t = m.value("tarjeta", std::string());
        const bool igual = t == h->tipo &&
                           (t != "obs" || m["params"].value("filtro", std::string()) ==
                                              h->params.value("filtro", std::string())) &&
                           (t != "gst" || m["params"].value("elemento", std::string()) ==
                                              h->params.value("elemento", std::string()));
        if (!igual) {
            if (error)
                *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» maneja tarjetas de otro tipo que «%2»"),
                                          {d->etiqueta, h->etiqueta});
            return {};
        }
    }
    if (desde == hacia || llega(hacia, desde)) {
        if (error) *error = ba::i18n::traducir("grafo", "ese cable cerraría un círculo");
        return {};
    }
    // Una sola cosa por puerto de entrada: el cable nuevo reemplaza al que llegaba.
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) { return c.hacia == hacia && c.entrada == ent; }),
                  cables_.end());
    cables_.push_back({desde, sal, hacia, ent});
    return ent;
}

bool GrafoVideo::desconectar(const std::string& desde, const std::string& salida, const std::string& hacia,
                             const std::string& entrada) {
    const auto antes = cables_.size();
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) {
                                     return c.desde == desde && c.hacia == hacia &&
                                            (salida.empty() || c.salida == salida) &&
                                            (entrada.empty() || c.entrada == entrada);
                                 }),
                  cables_.end());
    return cables_.size() != antes;
}

bool GrafoVideo::ajustar(const std::string& id, const json& params, std::string* error) {
    for (auto& n : nodos_) {
        if (n.id != id) continue;
        if (!params.is_object()) return true;
        for (auto it = params.begin(); it != params.end(); ++it) {
            if (it.key() == "etiqueta" && it.value().is_string()) {
                n.etiqueta = it.value().get<std::string>();
                continue;
            }
            // `local`: lo propio de una tarjeta manejada por un controlador.
            if (it.key() == "local" && it.value().is_object() && esFiltro(n.tipo)) {
                mezclar(n.params["local"], it.value());
                continue;
            }
            if (!n.params.contains(it.key())) {
                if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no tiene «%2»"), {n.etiqueta, it.key()});
                return false;
            }
            json& viejo = n.params[it.key()];
            // Los ajustes de un filtro de OBS y las capas de un compositor se
            // mezclan clave por clave (no se pisan enteros).
            if (viejo.is_object() && it.value().is_object()) {
                mezclar(viejo, it.value());
                continue;
            }
            if ((viejo.is_number() && !it.value().is_number()) ||
                (viejo.is_boolean() && !it.value().is_boolean()) ||
                (viejo.is_string() && !it.value().is_string())) {
                if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no es de ese tipo"), {it.key()});
                return false;
            }
            viejo = it.value();
        }
        return true;
    }
    if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "no existe la tarjeta «%1»"), {id});
    return false;
}

void GrafoVideo::quitarEntrada(const std::string& fuente) {
    std::set<std::string> ids;
    for (const auto& n : nodos_)
        if (n.grupo == fuente) ids.insert(n.id);
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) { return ids.count(c.desde) || ids.count(c.hacia); }),
                  cables_.end());
    nodos_.erase(
        std::remove_if(nodos_.begin(), nodos_.end(), [&](const Nodo& n) { return ids.count(n.id) > 0; }),
        nodos_.end());
}

std::string GrafoVideo::renombrar(const std::string& id, const std::string& nombre) {
    const Nodo* n = nodo(id);
    if (n == nullptr || !n->grupo.empty() || nombre.empty()) return id;
    std::string nuevo = "estudio." + slug(nombre);
    if (nuevo == id) return id;
    for (int i = 2; nodo(nuevo) != nullptr; ++i)
        nuevo = "estudio." + slug(nombre) + "-" + std::to_string(i);
    for (auto& x : nodos_)
        if (x.id == id) x.id = nuevo;
    for (auto& c : cables_) {
        if (c.desde == id) c.desde = nuevo;
        if (c.hacia == id) c.hacia = nuevo;
    }
    return nuevo;
}

bool GrafoVideo::mover(const std::string& id, int x, int y) {
    for (auto& n : nodos_)
        if (n.id == id) {
            n.x = x;
            n.y = y;
            return true;
        }
    return false;
}

void GrafoVideo::limpiar(const std::string& grupo) {
    std::vector<std::string> sacar;
    for (const auto& n : nodos_)
        if (n.grupo == grupo && n.tipo != "entrada" && n.tipo != "escena") sacar.push_back(n.id);
    const std::string ie = idEntrada(grupo), is = idEscena(grupo);
    // También lo que entraba a su escena desde afuera.
    cables_.erase(std::remove_if(cables_.begin(), cables_.end(),
                                 [&](const Cable& c) {
                                     return c.hacia == is ||
                                            std::find(sacar.begin(), sacar.end(), c.desde) != sacar.end() ||
                                            std::find(sacar.begin(), sacar.end(), c.hacia) != sacar.end();
                                 }),
                  cables_.end());
    nodos_.erase(std::remove_if(nodos_.begin(), nodos_.end(),
                                [&](const Nodo& x) {
                                    return std::find(sacar.begin(), sacar.end(), x.id) != sacar.end();
                                }),
                 nodos_.end());
    if (nodo(ie) != nullptr && nodo(is) != nullptr) cables_.push_back({ie, "out", is, "in"});
}

bool GrafoVideo::trivial(const std::string& grupo) const {
    for (const auto& n : nodos_)
        if (n.grupo == grupo && n.tipo != "entrada" && n.tipo != "escena") return false;
    const std::string ie = idEntrada(grupo), is = idEscena(grupo);
    // Ni cables de su entrada hacia afuera (un compositor) ni de afuera a su escena.
    for (const auto& c : cables_)
        if ((c.desde == ie || c.hacia == is) && !(c.desde == ie && c.hacia == is)) return false;
    const auto e = entrantes(is);
    return e.size() == 1 && e[0].desde == ie;
}

std::vector<std::string> GrafoVideo::salidas() const {
    std::vector<std::string> out;
    for (const auto& n : nodos_)
        if (n.tipo == "salida" && !n.params.value("nombre", std::string()).empty())
            out.push_back(n.params.value("nombre", ""));
    return out;
}

json GrafoVideo::aJson() const {
    json ns = json::array(), cs = json::array();
    for (const auto& n : nodos_)
        ns.push_back({{"id", n.id},
                      {"tipo", n.tipo},
                      {"etiqueta", n.etiqueta},
                      {"grupo", n.grupo},
                      {"x", n.x},
                      {"y", n.y},
                      {"params", n.params}});
    for (const auto& c : cables_)
        cs.push_back({{"desde", c.desde}, {"salida", c.salida}, {"hacia", c.hacia}, {"entrada", c.entrada}});
    return {{"version", 2}, {"nodos", ns}, {"cables", cs}};
}

GrafoVideo GrafoVideo::desde(const json& j) {
    GrafoVideo g;
    if (!j.is_object()) return g;
    if (j.value("version", 0) == 2) {
        std::set<std::string> ids;
        for (const auto& n : j.value("nodos", json::array())) {
            Nodo x;
            x.id = n.value("id", std::string());
            x.tipo = n.value("tipo", std::string());
            if (x.id.empty() || ids.count(x.id) ||
                !(x.tipo == "entrada" || x.tipo == "escena" || tipoValido(x.tipo)))
                continue;
            x.etiqueta = n.value("etiqueta", titulo(x.tipo));
            x.grupo = n.value("grupo", std::string());
            x.x = n.value("x", 0);
            x.y = n.value("y", 0);
            x.params = fabrica(x.tipo);
            const json p = n.value("params", json::object());
            if (p.is_object())
                for (auto it = p.begin(); it != p.end(); ++it)
                    x.params[it.key()] = it.value();
            ids.insert(x.id);
            g.nodos_.push_back(std::move(x));
        }
        for (const auto& c : j.value("cables", json::array())) {
            std::string e;
            g.conectar(c.value("desde", std::string()), c.value("salida", std::string("out")),
                       c.value("hacia", std::string()), c.value("entrada", std::string("in")),
                       &e); // valida todo
        }
        return g;
    }
    // Formato de antes: un grafo por entrada, con `in`/`out` y la salida como
    // tarjeta de paso.
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (!it.value().is_object()) continue;
        const std::string fuente = it.key();
        g.asegurarEntrada(fuente);
        const int y0 = g.nodo(idEntrada(fuente))->y;
        const std::string pre = slug(fuente) + ".";
        const auto mapear = [&](const std::string& id) {
            return id == "in" ? idEntrada(fuente) : id == "out" ? idEscena(fuente) : pre + id;
        };
        for (const auto& n : it.value().value("nodos", json::array())) {
            const std::string tipo = n.value("tipo", std::string());
            if (tipo == "in" || tipo == "out") {
                g.mover(mapear(tipo), n.value("x", 0), y0 + n.value("y", 0));
                continue;
            }
            if (!tipoValido(tipo)) continue;
            Nodo x;
            x.id = mapear(n.value("id", std::string()));
            x.tipo = tipo;
            x.etiqueta = n.value("etiqueta", titulo(tipo));
            x.grupo = fuente;
            x.x = n.value("x", 0);
            x.y = y0 + n.value("y", 0);
            x.params = fabrica(tipo);
            const json p = n.value("params", json::object());
            if (p.is_object())
                for (auto q = p.begin(); q != p.end(); ++q)
                    x.params[q.key()] = q.value();
            g.nodos_.push_back(std::move(x));
        }
        g.cables_.erase(std::remove_if(g.cables_.begin(), g.cables_.end(),
                                       [&](const Cable& c) { return c.hacia == idEscena(fuente); }),
                        g.cables_.end());
        const json cs = it.value().value("cables", json::array());
        std::map<std::string, std::string> alimenta; // quién alimentaba cada nodo
        for (const auto& c : cs)
            alimenta[mapear(c.value("hacia", std::string()))] = mapear(c.value("desde", std::string()));
        for (const auto& c : cs) {
            std::string d = mapear(c.value("desde", std::string()));
            // Una salida ya no deja pasar: lo que salía de ella sale de lo que la alimentaba.
            const Nodo* nd = g.nodo(d);
            if (nd != nullptr && nd->tipo == "salida" && alimenta.count(d)) d = alimenta[d];
            std::string e;
            g.conectar(d, "out", mapear(c.value("hacia", std::string())), "in", &e);
        }
    }
    return g;
}

const GrafoVideo::Nodo* GrafoVideo::controlador(const std::string& id) const {
    for (const auto& c : cables_)
        if (c.hacia == id && c.entrada == "ctl") return nodo(c.desde);
    return nullptr;
}

json GrafoVideo::efectivos(const Nodo& n) const {
    const Nodo* c = esFiltro(n.tipo) ? controlador(n.id) : nullptr;
    json p = n.params;
    if (c != nullptr) {
        // Lo del controlador, y encima lo propio de esta tarjeta.
        mezclar(p, c->params.value("params", json::object()));
        mezclar(p, n.params.value("local", json::object()));
    }
    p.erase("local");
    return p;
}

std::string GrafoVideo::controlarDesde(const std::string& id, std::string* error) {
    const Nodo* n = nodo(id);
    if (n == nullptr || !esFiltro(n->tipo)) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no es una tarjeta de filtro"), {id});
        return {};
    }
    if (const Nodo* c = controlador(id)) return c->id;
    json molde = n->params;
    molde.erase("local");
    const std::string etiqueta = n->etiqueta, tipo = n->tipo;
    const std::string cid = agregar("control", "", "", json{{"tarjeta", tipo}, {"params", molde}}, error);
    if (cid.empty()) return {};
    ajustar(cid, json{{"etiqueta", etiqueta + " (todas)"}}, nullptr); // agregarControlada lo saca
    // Abajo de todo, en la columna de la tarjeta: los cables de control suben
    // a cada entrada.
    int yMax = 0;
    for (const auto& m : nodos_)
        if (m.id != cid) yMax = std::max(yMax, m.y);
    mover(cid, nodo(id)->x, yMax + 200);
    if (conectar(cid, "ctl", id, "ctl", error).empty()) return {};
    return cid;
}

bool GrafoVideo::soltar(const std::string& id, std::string* error) {
    const Nodo* c = controlador(id);
    if (c == nullptr) {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no está manejada por un controlador"), {id});
        return false;
    }
    const json ef = efectivos(*nodo(id));
    desconectar(c->id, "ctl", id, "ctl");
    for (auto& n : nodos_)
        if (n.id == id) n.params = ef;
    return true;
}

std::string GrafoVideo::agregarControlada(const std::string& control, const std::string& grupo,
                                          const std::string& despues, std::string* error) {
    const Nodo* c = nodo(control);
    if (c == nullptr || c->tipo != "control") {
        if (error) *error = ba::i18n::llenar(ba::i18n::traducir("grafo", "«%1» no es un controlador"), {control});
        return {};
    }
    const std::string tipo = c->params.value("tarjeta", std::string());
    const json molde = c->params.value("params", json::object());
    const std::string etiqueta = c->etiqueta;
    const std::string id = agregar(tipo, grupo, despues, molde, error);
    if (id.empty()) return {};
    static const std::string kTodas = " (todas)";
    std::string base = etiqueta;
    if (base.size() > kTodas.size() && base.compare(base.size() - kTodas.size(), kTodas.size(), kTodas) == 0)
        base.resize(base.size() - kTodas.size());
    ajustar(id, json{{"etiqueta", base}}, nullptr);
    if (conectar(control, "ctl", id, "ctl", error).empty()) return {};
    return id;
}

json GrafoVideo::propiedades360(const json& p, int lentes) {
    const auto num = [&](const char* k, double def) { return p.value(k, def); };
    json pr{{"yaw", num("yaw", 0)},           {"pitch", num("pitch", 0)},
            {"fov", num("fov", 90)},          {"tira-campo", num("tira_campo", 180)},
            {"ancho", std::max(0, p.value("ancho", 0))}, {"alto", std::max(0, p.value("alto", 0))},
            {"modo", lentes > 0 ? std::string("lentes") : p.value("modo", std::string("equirect"))},
            {"ver", p.value("ver", std::string("vista"))}, {"mezcla", num("mezcla", 5)},
            {"guia", p.value("guia", std::string("ninguna"))}, {"guia-x", num("guia_x", 0.5)},
            {"guia-y", num("guia_y", 0.5)},   {"guia-ancho", num("guia_ancho", 0.5)},
            {"guia-alto", num("guia_alto", 0.5)}, {"guia-grosor", num("guia_grosor", 3)},
            {"guia-color", p.value("guia_color", 0xFF00FF00LL) & 0xFFFFFFFFLL}};
    if (lentes > 0) pr["lentes"] = std::clamp(lentes, 1, kMaxLentes360);
    static const std::pair<const char*, double> kLente[] = {{"x", 0.5},   {"y", 0.5},     {"radio", 0.5},
                                                            {"campo", 190}, {"yaw", 0},   {"pitch", 0},
                                                            {"roll", 0},  {"k1", 0},      {"k2", 0}};
    for (int i = 1; i <= kMaxLentes360; ++i) {
        const std::string l = "lente" + std::to_string(i);
        pr[l + "-tipo"] = p.value(l + "_tipo", std::string("ojo"));
        for (const auto& [k, def] : kLente) pr[l + "-" + k] = p.value(l + "_" + k, def);
    }
    return pr;
}

int GrafoVideo::lentesConectadas(const std::string& id) const {
    int n = 0;
    for (const auto& c : entrantes(id))
        if (const int i = indicePedido(c.entrada); i >= 0) n = std::max(n, i + 1);
    return std::min(n, kMaxLentes360);
}

json GrafoVideo::configCompositor(const std::string& id) const {
    const Nodo* n = nodo(id);
    if (n != nullptr && n->tipo == "panoramica") {
        // Las cámaras lado a lado en su lienzo (sin achicar: cada una en su franja,
        // encajada; in_k es la k-ésima), y la unión sobre lo que sale (en la GPU,
        // ba360gl / ba360d3d12). Una franja sin cable queda negra.
        const json& p = n->params;
        const int la = std::max(64, p.value("lente_ancho", 1920)), al = std::max(64, p.value("lente_alto", 1080));
        const int cuantas = std::max(1, lentesConectadas(id));
        json capas = json::array();
        for (const auto& c : entrantes(id)) {
            const Nodo* d = nodo(c.desde);
            const int i = indicePedido(c.entrada);
            if (d == nullptr || d->grupo.empty() || i < 0 || i >= cuantas) continue;
            capas.push_back({{"toma", d->id},
                             {"fuente", d->grupo},
                             {"x", static_cast<double>(i) / cuantas},
                             {"y", 0.0},
                             {"ancho", 1.0 / cuantas},
                             {"alto", 1.0},
                             {"opacidad", 1.0},
                             {"ajuste", "encajar"}});
        }
        // El lienzo no pasa del máximo de una textura (16384 de lado).
        return {{"lienzo", {{"ancho", std::min(16384, cuantas * la)}, {"alto", al}}},
                {"fondo", 0xFF000000LL},
                {"capas", capas},
                {"filtros", json::array({{{"id", "vista360"}, {"elemento", "ba360"}, {"propiedades", propiedades360(p, cuantas)}}})}};
    }
    if (n != nullptr && n->tipo == "mezcla") {
        // Cada puerto conectado es un pad del módulo (el mismo nombre: «sink_1», «video_sink»),
        // con sus propiedades tal cual. Como en el compositor, lo que viene de una entrada.
        const json& p = n->params;
        const json pads = p.value("pads", json::object());
        json capas = json::array();
        std::vector<Cable> es = entrantes(id);
        std::sort(es.begin(), es.end(), [](const Cable& a, const Cable& b) { return a.entrada < b.entrada; });
        for (const auto& c : es) {
            const Nodo* d = nodo(c.desde);
            if (d == nullptr || d->grupo.empty() || plantillaDePuerto(*n, c.entrada).empty()) continue;
            const json pp = pads.is_object() ? pads.value(c.entrada, json::object()) : json::object();
            capas.push_back({{"toma", d->id},
                             {"fuente", d->grupo},
                             {"pad", c.entrada},
                             {"propiedades_pad", pp.is_object() ? pp : json::object()},
                             {"x", 0.0},
                             {"y", 0.0},
                             {"ancho", 1.0},
                             {"alto", 1.0}});
        }
        json out{{"mezclador", {{"elemento", p.value("elemento", std::string())}, {"propiedades", p.value("propiedades", json::object())}}},
                 {"capas", capas}};
        // Un lienzo propio (0 = el del estudio).
        if (p.value("ancho", 0) > 0 && p.value("alto", 0) > 0) out["lienzo"] = {{"ancho", p.value("ancho", 0)}, {"alto", p.value("alto", 0)}};
        return out;
    }
    if (n == nullptr || n->tipo != "compositor") return json::object();
    const json& p = n->params;
    // Los puertos conectados, en orden; cada uno con lo que le llega.
    struct Entra {
        int indice;
        std::string puerto;
        const Nodo* desde;
    };
    std::vector<Entra> es;
    for (const auto& c : entrantes(id)) {
        const Nodo* d = nodo(c.desde);
        // Por ahora, lo que viene de una entrada (un compositor dentro de otro, no).
        if (d == nullptr || d->grupo.empty() || indicePedido(c.entrada) < 0) continue;
        es.push_back({indicePedido(c.entrada), c.entrada, d});
    }
    const json capas = p.value("capas", json::object());
    const auto orden = [&](const Entra& e) {
        const json k = capas.value(e.puerto, json::object());
        return k.is_object() ? k.value("orden", e.indice) : e.indice;
    };
    std::sort(es.begin(), es.end(), [&](const Entra& a, const Entra& b) { return orden(a) < orden(b); });
    // Sin posición: en mosaico (la grilla más chica que entra).
    const int n_ = static_cast<int>(es.size());
    const int cols = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n_)))));
    const int filas = std::max(1, (n_ + cols - 1) / cols);
    json out = json::array();
    for (int i = 0; i < n_; ++i) {
        const Entra& e = es[static_cast<size_t>(i)];
        json k = capas.value(e.puerto, json::object());
        if (!k.is_object()) k = json::object();
        const bool ubicada = k.contains("x") || k.contains("ancho");
        // En la grilla, por el número de puerto (no se mueve si se reordena).
        int pos = 0;
        for (const auto& o : es)
            pos += o.indice < e.indice ? 1 : 0;
        out.push_back({{"toma", e.desde->id},
                       {"fuente", e.desde->grupo},
                       {"x", ubicada ? k.value("x", 0.0) : static_cast<double>(pos % cols) / cols},
                       {"y", ubicada ? k.value("y", 0.0) : static_cast<double>(pos / cols) / filas},
                       {"ancho", ubicada ? k.value("ancho", 1.0) : 1.0 / cols},
                       {"alto", ubicada ? k.value("alto", 1.0) : 1.0 / filas},
                       {"opacidad", k.value("opacidad", 1.0)},
                       {"ajuste", k.value("ajuste", std::string("encajar"))}});
    }
    return {{"ancho", p.value("ancho", 0)}, // 0: el del lienzo (lo resuelve el estudio)
            {"alto", p.value("alto", 0)},
            {"fondo", p.value("fondo", 0xFF000000LL)},
            {"capas", out}};
}

json GrafoVideo::paraFiltro(const std::string& fuente) const {
    const std::string ie = idEntrada(fuente), is = idEscena(fuente);
    // Lo que se alcanza desde la entrada por nodos de UNA entrada (los de
    // varias, y las escenas de otras entradas, los ejecuta el estudio).
    std::set<std::string> dentro{ie};
    std::vector<std::string> pila{ie};
    while (!pila.empty()) {
        const std::string n = pila.back();
        pila.pop_back();
        for (const auto& c : salientes(n)) {
            const Nodo* h = nodo(c.hacia);
            if (h == nullptr || dentro.count(h->id)) continue;
            if (!(esFiltro(h->tipo) || h->tipo == "salida")) continue;
            dentro.insert(h->id);
            pila.push_back(h->id);
        }
    }
    const auto mapear = [&](const std::string& id) {
        return id == ie ? std::string("in") : id == is ? std::string("out") : id;
    };
    json ns = json::array(), cs = json::array();
    ns.push_back({{"id", "in"}, {"tipo", "in"}});
    ns.push_back({{"id", "out"}, {"tipo", "out"}});
    for (const auto& n : nodos_)
        if (dentro.count(n.id) && n.id != ie)
            ns.push_back({{"id", n.id}, {"tipo", n.tipo}, {"params", efectivos(n)}});
    for (const auto& c : cables_)
        if (dentro.count(c.desde) && (dentro.count(c.hacia) || c.hacia == is))
            cs.push_back({{"desde", mapear(c.desde)}, {"hacia", mapear(c.hacia)}});
    // Lo que sale de esta entrada hacia otra parte (un compositor, la escena
    // de otra entrada): se publica como toma, con el id del nodo.
    std::set<std::string> tomadas;
    for (const auto& c : cables_) {
        if (c.entrada == "ctl" || !dentro.count(c.desde) || dentro.count(c.hacia) || c.hacia == is) continue;
        if (!tomadas.insert(c.desde).second) continue;
        const std::string t = "toma:" + c.desde;
        // `escena`: va a la escena de otra entrada (traer): se publica en su punto de la cadena.
        bool aEscena = false;
        for (const auto& c2 : salientes(c.desde)) {
            const Nodo* h = nodo(c2.hacia);
            aEscena = aEscena || (h != nullptr && h->tipo == "escena" && !dentro.count(c2.hacia) && c2.hacia != is);
        }
        ns.push_back({{"id", t}, {"tipo", "toma"}, {"params", {{"nombre", c.desde}, {"escena", aEscena}}}});
        cs.push_back({{"desde", mapear(c.desde)}, {"hacia", t}});
    }
    // Lo que llega a su escena desde afuera: se trae (un compositor, o la toma
    // de otra entrada).
    for (const auto& c : entrantes(is)) {
        if (dentro.count(c.desde)) continue;
        const Nodo* d = nodo(c.desde);
        if (d == nullptr) continue;
        json p = esComposicion(d->tipo)
                     ? json{{"compositor", d->id}, {"config", configCompositor(d->id).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)}}
                     : json{{"toma", d->id}, {"fuente", d->grupo}};
        ns.push_back({{"id", "traer"}, {"tipo", "traer"}, {"params", p}});
        cs.push_back({{"desde", "traer"}, {"hacia", "out"}});
    }
    return {{"nodos", ns}, {"cables", cs}};
}

json GrafoVideo::describir(const std::string& grupo, bool soloGrupo) const {
    std::set<std::string> visibles;
    for (const auto& n : nodos_)
        if (!soloGrupo || n.grupo == grupo) visibles.insert(n.id);
    std::set<std::string> externos;
    // Los nodos del estudio (un compositor) se ven siempre, como de afuera:
    // así se los puede cablear desde cualquier entrada.
    if (soloGrupo)
        for (const auto& n : nodos_)
            if (n.grupo.empty()) externos.insert(n.id);
    if (soloGrupo)
        for (const auto& c : cables_) {
            if (visibles.count(c.desde) && !visibles.count(c.hacia)) externos.insert(c.hacia);
            if (visibles.count(c.hacia) && !visibles.count(c.desde)) externos.insert(c.desde);
        }
    const auto puertos = [](const std::vector<Puerto>& ps) {
        json a = json::array();
        for (const auto& p : ps)
            a.push_back({{"id", p.id}, {"tipo", p.tipo}, {"pedido", p.pedido}});
        return a;
    };
    json ns = json::array(), cs = json::array();
    for (const auto& n : nodos_) {
        if (!visibles.count(n.id) && !externos.count(n.id)) continue;
        ns.push_back({{"id", n.id},
                      {"tipo", n.tipo},
                      {"titulo", titulo(n.tipo)},
                      {"etiqueta", n.etiqueta},
                      {"grupo", n.grupo},
                      {"x", n.x},
                      {"y", n.y},
                      {"params", n.params},
                      {"efectivos", efectivos(n)},
                      {"controlador", controlador(n.id) != nullptr ? controlador(n.id)->id : std::string()},
                      {"externo", externos.count(n.id) > 0},
                      {"entradas", puertos(puertosEntrada(n))},
                      {"salidas", puertos(puertosSalida(n))}});
    }
    for (const auto& c : cables_)
        if ((visibles.count(c.desde) || externos.count(c.desde)) &&
            (visibles.count(c.hacia) || externos.count(c.hacia)))
            cs.push_back(
                {{"desde", c.desde}, {"salida", c.salida}, {"hacia", c.hacia}, {"entrada", c.entrada}});
    return {{"nodos", ns}, {"cables", cs}, {"trivial", soloGrupo ? trivial(grupo) : false}};
}

} // namespace ba::app::video
