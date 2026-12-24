// ============================================================================
// src/core/modulos/Modulos.cpp — ver Modulos.hpp
// ============================================================================
#include "modulos/Modulos.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/ArchivoConfig.hpp"
#include "persist/Escritor.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <mutex>
#include <system_error>

#ifndef BA_MODULOS_EXCLUIDOS // lo pone src/core/CMakeLists.txt
#define BA_MODULOS_EXCLUIDOS ""
#endif

namespace ba::modulos {

namespace {

using ba::i18n::llenar;
using ba::i18n::traducir;

bool tiene(const std::vector<std::string>& v, std::string_view x) { return std::find(v.begin(), v.end(), x) != v.end(); }

struct Proceso {
    std::filesystem::path archivo;
    Apagados ahora; ///< fijo desde `iniciar`: se lee sin candado
    std::mutex mu;
    Apagados guardados;
};
Proceso& proceso() {
    static Proceso p;
    return p;
}

} // namespace

const std::vector<Modulo>& catalogo() {
    static const std::vector<Modulo> c = {
        {"youtube", "YouTube", QT_TRANSLATE_NOOP("modulos", "La cuenta de YouTube: crear y manejar vivos, videos y el chat. Transmitir con la clave a mano sigue andando."),
         QT_TRANSLATE_NOOP("modulos", "las consultas a YouTube y su chat"), {}, {"youtube"}, {}, {"youtube_"}},
        {"twitch", "Twitch", QT_TRANSLATE_NOOP("modulos", "La cuenta de Twitch: el canal, el vivo y el chat. Transmitir con la clave a mano sigue andando."),
         QT_TRANSLATE_NOOP("modulos", "las consultas a Twitch y su chat"), {}, {"twitch"}, {}, {"twitch_"}},
        {"facebook", "Facebook", QT_TRANSLATE_NOOP("modulos", "Las páginas de Facebook: vivos, videos y comentarios. Transmitir con la clave a mano sigue andando."),
         QT_TRANSLATE_NOOP("modulos", "las consultas a Facebook y sus comentarios"), {}, {"facebook"}, {}, {"facebook_"}},
        // La voz, los modelos locales y la traducción van con el asistente: comparten el
        // reconocedor, el servidor del modelo y los flujos de texto (ui/AsistenteViewModel).
        {"asistente", QT_TRANSLATE_NOOP("modulos", "Asistente, voz y modelos locales"),
         QT_TRANSLATE_NOOP("modulos", "El asistente de IA, el dictado, los subtítulos y la traducción automáticos, el texto a voz y los modelos que corren en esta máquina."),
         QT_TRANSLATE_NOOP("modulos", "el agente, el reconocedor de voz y el servidor del modelo local"), {}, {"asistente"}, {},
         {"assistant_", "modelo_local_", "voz_", "voces", "traduccion_", "traducciones", "traducir", "glosario_", "subtitulos_", "cc_",
          "ia_estado", "texto_a_voz", "guest_chat_pending", "guest_reply_suggest"}},
        {"agentes", QT_TRANSLATE_NOOP("modulos", "Agentes automáticos"),
         QT_TRANSLATE_NOOP("modulos", "Los roles que trabajan solos: recepción, limpieza, mirar imágenes."),
         QT_TRANSLATE_NOOP("modulos", "las corridas de los roles"), {"asistente"}, {"agentes"}, {}, {"agente_", "imagen_preguntar"}},
        {"personas", QT_TRANSLATE_NOOP("modulos", "Personas y rostros"),
         QT_TRANSLATE_NOOP("modulos", "La libreta de personas y reconocerlas por la cara."),
         QT_TRANSLATE_NOOP("modulos", "el reconocimiento de caras sobre las cámaras"), {}, {"personas"}, {},
         {"rostro_", "persona_", "padron_puerta"}},
        // Los tótems hablan (la voz del asistente) y reconocen (Personas); se configuran en su página.
        {"totems", QT_TRANSLATE_NOOP("modulos", "Tótems de registro"),
         QT_TRANSLATE_NOOP("modulos", "Registrar gente en un tótem, por voz y con el documento."),
         QT_TRANSLATE_NOOP("modulos", "la conversación y la cámara de cada tótem"), {"asistente", "personas"}, {}, {}, {"totem_", "identidad_"}},
        {"atencion", QT_TRANSLATE_NOOP("modulos", "Atención por voz"),
         QT_TRANSLATE_NOOP("modulos", "Atender hablando a quien se conecta a la sala o a la asamblea."),
         QT_TRANSLATE_NOOP("modulos", "la conversación con quien espera"), {"asistente"}, {}, {}, {"atencion_"}},
        // La central (DCN), el debate, el recinto, la sesión remota y el orden del día van
        // juntos: todos leen el mismo cuerpo y la misma fila de oradores (ui/AsambleaViewModel).
        {"asamblea", QT_TRANSLATE_NOOP("modulos", "Asamblea"),
         QT_TRANSLATE_NOOP("modulos", "La central de conferencia, el recinto, el debate, el quórum, el orden del día y la sesión remota."),
         QT_TRANSLATE_NOOP("modulos", "la conexión con la central y la sesión remota"), {}, {"asamblea"}, {},
         {"asamblea_", "dcn_", "debate_", "recinto_", "banca_", "sesion_", "cuerpo_", "integrante_", "presidencia_", "quorum_",
          "remotos_", "orden_del_dia_", "seguir_microfono", "seguir_microfono_estado"}},
        {"publico", QT_TRANSLATE_NOOP("modulos", "Público"),
         QT_TRANSLATE_NOOP("modulos", "Las preguntas de la gente y su moderación. La votación de la sala sigue."),
         QT_TRANSLATE_NOOP("modulos", "la consulta de la cola de preguntas"), {}, {"publico"}, {},
         {"pregunta_", "preguntas_", "publico_pagina", "chat_a_preguntas"}},
        {"prompter", QT_TRANSLATE_NOOP("modulos", "Teleprompter"), QT_TRANSLATE_NOOP("modulos", "Los discursos y el control del atril."),
         QT_TRANSLATE_NOOP("modulos", "el seguimiento del texto"), {}, {"prompter"}, {}, {"prompter_"}},
        {"plugins", QT_TRANSLATE_NOOP("modulos", "Plugins de Python"),
         QT_TRANSLATE_NOOP("modulos", "Los programas en Python para equipos, tarjetas y automatizaciones."),
         QT_TRANSLATE_NOOP("modulos", "un proceso de Python por plugin"), {}, {"plugins"}, {}, {"plugin_"}},
        // Sin página: la vista es de las interfaces de trabajo (qml/interfaces/trabajo/Microfonos.qml).
        // Los controles del equipo uno por uno (dcn_*) son de la asamblea.
        {"microfonos", QT_TRANSLATE_NOOP("modulos", "Micrófonos de mesa"),
         QT_TRANSLATE_NOOP("modulos", "Que el micrófono que se abre en la mesa (sistema Bosch) dé la palabra, ponga el nombre y elija la cámara."),
         QT_TRANSLATE_NOOP("modulos", "el seguimiento de los micrófonos de la sala"), {"plugins"}, {}, {}, {"microfonos_"}},
        {"carruseles", QT_TRANSLATE_NOOP("modulos", "Carruseles"), QT_TRANSLATE_NOOP("modulos", "Las láminas que pasan solas y su tarjeta."),
         QT_TRANSLATE_NOOP("modulos", "el seguimiento del carrusel de la escena"), {}, {}, {"carrusel"}, {"carrusel_", "carruseles_", "laminas_"}},
        {"qr", QT_TRANSLATE_NOOP("modulos", "Códigos QR"),
         QT_TRANSLATE_NOOP("modulos", "La biblioteca y el estudio de diseño. Los QR de los enlaces siguen."),
         QT_TRANSLATE_NOOP("modulos", "el dibujo de los QR en las escenas"), {}, {"qr"}, {}, {"qr_"}},
        {"botonera", QT_TRANSLATE_NOOP("modulos", "Botonera y control web"),
         QT_TRANSLATE_NOOP("modulos", "Manejar el programa desde una tablet, un Stream Deck, MIDI o el navegador, y los atajos de teclado propios."),
         QT_TRANSLATE_NOOP("modulos", "la búsqueda de aparatos, las caras de los botones y la réplica al navegador"), {}, {"botonera"}, {},
         {"botonera_", "control_web_", "atajo_", "atajos_"}},
        // Sin página: la de Pantallas maneja también los monitores de esta máquina, que son
        // una salida y no se apagan.
        {"pantallas_red", QT_TRANSLATE_NOOP("modulos", "Pantallas de la red"),
         QT_TRANSLATE_NOOP("modulos", "Los televisores y Chromecast de la red. Los monitores de esta máquina siguen."),
         QT_TRANSLATE_NOOP("modulos", "la búsqueda en la red"), {}, {}, {}, {"pantalla_"}},
        {"multiview", "Multiview", QT_TRANSLATE_NOOP("modulos", "El muro de varias fuentes con tally y vúmetros."),
         QT_TRANSLATE_NOOP("modulos", "el video de cada fuente del muro"), {}, {"multiview"}, {}, {"multiview"}},
        {"historico", QT_TRANSLATE_NOOP("modulos", "Histórico"),
         QT_TRANSLATE_NOOP("modulos", "Consultar los eventos pasados. La bitácora se sigue escribiendo."),
         QT_TRANSLATE_NOOP("modulos", "la lectura de los eventos guardados"), {}, {"historico"}, {}, {"historico_"}},
        {"pruebas", QT_TRANSLATE_NOOP("modulos", "Pruebas y capacidad"),
         QT_TRANSLATE_NOOP("modulos", "La prueba de sala, la de asamblea, la capacidad de la máquina y la medición del enlace."),
         QT_TRANSLATE_NOOP("modulos", "las mediciones"), {}, {"pruebas"}, {}, {"prueba_", "pruebas_", "capacidad_", "internet_"}},
    };
    return c;
}

const Modulo* porId(std::string_view id) {
    for (const Modulo& m : catalogo())
        if (id == m.id) return &m;
    return nullptr;
}

std::string dePagina(std::string_view pagina) {
    for (const Modulo& m : catalogo())
        if (tiene(m.paginas, pagina)) return m.id;
    return {};
}

std::string deTarjeta(std::string_view tarjeta) {
    for (const Modulo& m : catalogo())
        if (tiene(m.tarjetas, tarjeta)) return m.id;
    return {};
}

std::string deHerramienta(std::string_view h) {
    for (const Modulo& m : catalogo())
        for (const std::string& f : m.herramientas)
            if (f.back() == '_' ? h.substr(0, f.size()) == f : h == f) return m.id;
    return {};
}

Apagados normalizar(Apagados a) {
    // Hasta que no cambie: las dependencias pueden encadenarse.
    for (bool cambio = true; cambio;) {
        cambio = false;
        for (const Modulo& m : catalogo())
            if (a.count(m.id) == 0 && std::any_of(m.dependeDe.begin(), m.dependeDe.end(), [&](const std::string& d) { return a.count(d) > 0; }))
                cambio = a.insert(m.id).second || cambio;
    }
    return a;
}

std::vector<std::string> apagar(Apagados& a, std::string_view id) {
    if (porId(id) == nullptr) return {};
    Apagados b = a;
    b.emplace(id);
    b = normalizar(std::move(b));
    std::vector<std::string> nuevos;
    std::set_difference(b.begin(), b.end(), a.begin(), a.end(), std::back_inserter(nuevos));
    a = std::move(b);
    return nuevos;
}

std::vector<std::string> prender(Apagados& a, std::string_view id) {
    std::vector<std::string> nuevos, porVer{std::string(id)};
    while (!porVer.empty()) {
        const Modulo* m = porId(porVer.back());
        porVer.pop_back();
        if (m == nullptr) continue;
        if (a.erase(m->id) > 0) nuevos.push_back(m->id);
        porVer.insert(porVer.end(), m->dependeDe.begin(), m->dependeDe.end());
    }
    std::sort(nuevos.begin(), nuevos.end());
    return nuevos;
}

Apagados deLista(std::string_view lista) {
    Apagados a;
    while (!lista.empty()) {
        const std::size_t c = lista.find(',');
        const std::string id(lista.substr(0, c));
        if (porId(id) != nullptr) a.insert(id);
        lista = c == std::string_view::npos ? std::string_view() : lista.substr(c + 1);
    }
    return normalizar(std::move(a));
}

const Apagados& excluidos() {
    static const Apagados a = deLista(BA_MODULOS_EXCLUIDOS);
    return a;
}

const std::vector<Perfil>& perfiles() {
    static const std::vector<Perfil> p = [] {
        Apagados todos;
        for (const Modulo& m : catalogo()) todos.insert(m.id);
        return std::vector<Perfil>{
            {"completa", QT_TRANSLATE_NOOP("modulos", "Completa"), QT_TRANSLATE_NOOP("modulos", "Todo prendido, como viene de fábrica."), {}},
            {"conferencia", QT_TRANSLATE_NOOP("modulos", "Conferencia"),
             QT_TRANSLATE_NOOP("modulos", "Una charla o entrevista con invitados, público y redes; sin asamblea, asistente ni plugins."),
             {"agentes", "asamblea", "asistente", "atencion", "microfonos", "personas", "plugins", "pruebas", "totems"}},
            {"asamblea", QT_TRANSLATE_NOOP("modulos", "Asamblea"),
             QT_TRANSLATE_NOOP("modulos", "Una sesión con central de conferencia, votación y pantallas; sin asistente, tótems ni plugins."),
             {"agentes", "asistente", "atencion", "carruseles", "facebook", "microfonos", "plugins", "pruebas", "totems", "twitch"}},
            {"switcher", QT_TRANSLATE_NOOP("modulos", "Switcher"),
             QT_TRANSLATE_NOOP("modulos", "Solo mezclar, grabar y transmitir: cámaras, escenas, audio e invitados."), todos},
        };
    }();
    return p;
}

const Perfil* perfilPorId(std::string_view id) {
    for (const Perfil& p : perfiles())
        if (id == p.id) return &p;
    return nullptr;
}

std::string perfilDe(const Apagados& a) {
    for (const Perfil& p : perfiles())
        if (p.apagados == a) return p.id;
    return "a_medida";
}

Apagados leer(const std::filesystem::path& archivo, std::string* aviso) {
    if (aviso != nullptr) aviso->clear();
    std::error_code ec;
    if (!std::filesystem::exists(archivo, ec)) return {};
    const auto todoPrendido = [&](const std::string& porque) {
        if (aviso != nullptr)
            *aviso = llenar(traducir("modulos", "modulos.json no se entiende (%1): se prenden todos los módulos"), {porque});
        return Apagados{};
    };
    std::string txt;
    if (!ba::persist::leerArchivo(archivo, txt)) return todoPrendido(traducir("modulos", "no se pudo leer"));
    const nlohmann::json j = nlohmann::json::parse(txt, nullptr, false);
    if (!j.is_object()) return todoPrendido(traducir("modulos", "no es un objeto JSON"));
    const auto lista = j.find("apagados");
    if (lista == j.end()) {
        const auto p = j.find("perfil");
        if (p == j.end()) return todoPrendido(traducir("modulos", "no dice «apagados» ni «perfil»"));
        const Perfil* perfil = p->is_string() ? perfilPorId(p->get<std::string>()) : nullptr;
        if (perfil == nullptr) return todoPrendido(traducir("modulos", "el perfil no existe"));
        return perfil->apagados;
    }
    if (!lista->is_array()) return todoPrendido(traducir("modulos", "«apagados» no es una lista"));
    Apagados a;
    for (const auto& x : *lista) {
        const std::string id = x.is_string() ? x.get<std::string>() : std::string();
        if (porId(id) == nullptr) return todoPrendido(llenar(traducir("modulos", "no existe el módulo «%1»"), {id}));
        a.insert(id);
    }
    return normalizar(std::move(a));
}

bool guardar(const std::filesystem::path& archivo, const Apagados& a) {
    std::error_code ec;
    std::filesystem::create_directories(archivo.parent_path(), ec);
    const Apagados n = normalizar(a);
    // El perfil va para quien abra el archivo: manda «apagados».
    return ba::persist::guardarJson(archivo, nlohmann::json{{"apagados", n}, {"perfil", perfilDe(n)}});
}

std::string iniciar(const std::filesystem::path& archivo) {
    std::string aviso;
    Proceso& p = proceso();
    p.archivo = archivo;
    p.ahora = leer(archivo, &aviso);
    p.ahora.insert(excluidos().begin(), excluidos().end());
    const std::lock_guard<std::mutex> l(p.mu);
    p.guardados = p.ahora;
    return aviso;
}

bool prendido(std::string_view id) {
    const Apagados& a = proceso().ahora;
    return (a.empty() || a.count(std::string(id)) == 0) && (excluidos().empty() || excluidos().count(std::string(id)) == 0);
}

const Apagados& apagadosAhora() { return proceso().ahora; }

Apagados apagadosGuardados() {
    Proceso& p = proceso();
    const std::lock_guard<std::mutex> l(p.mu);
    return p.guardados;
}

bool ponerParaDespues(const Apagados& a) {
    Proceso& p = proceso();
    Apagados n = normalizar(a);
    n.insert(excluidos().begin(), excluidos().end());
    const std::lock_guard<std::mutex> l(p.mu);
    if (p.archivo.empty() || !guardar(p.archivo, n)) return false;
    p.guardados = n;
    return true;
}

bool pendienteDeReinicio() { return apagadosGuardados() != proceso().ahora; }

} // namespace ba::modulos
