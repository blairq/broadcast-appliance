// src/app/oficio/Clase.cpp — la clase: los momentos con su tiempo, la consigna con su reloj, los
// materiales de cada momento, la tarea y a quién le toca contestar (sin repetir hasta que pasen todos)
#include "oficio/Oficio.hpp"

#include "i18n/I18nTexto.hpp"

#include <algorithm>

namespace ba::app::oficio {
namespace {
using ba::i18n::llenar;
using ba::i18n::traducir;

/// El minuto en que arranca lo que está pasando, en la grabación y en el vivo (que empiezan en momentos
/// distintos). Queda guardado: sirve con el programa cerrado, para mandarle al que faltó el tema que se
/// perdió. Si se vuelve al tema en la misma grabación, vale la primera vez; en otra (se cortó y se volvió a
/// grabar, o el ensayo y la clase), vale la nueva: la de antes ya no es de esta clase o quedó cortada.
void anotarVideo(json& momentos, const Momento& m) {
    for (auto& x : momentos) {
        if (texto(x, "estado") != "actual") continue;
        const bool otroVideo = m.grabaDesdeMs > 0 && !m.grabaArchivo.empty() && entero(x, "videoSeg", -1) >= 0 &&
                               texto(x, "videoRuta") != m.grabaArchivo;
        if (otroVideo) x.erase("videoSeg");
        const auto anotar = [&](const char* clave, std::int64_t desdeMs) {
            if (desdeMs <= 0 || entero(x, clave, -1) >= 0) return false;
            x[clave] = std::max<std::int64_t>(0, x.value("empezoMs", 0LL) - desdeMs) / 1000;
            return true;
        };
        if (anotar("videoSeg", m.grabaDesdeMs)) {
            x["video"] = m.grabaArchivo.substr(m.grabaArchivo.find_last_of("/\\") + 1);
            x["videoRuta"] = m.grabaArchivo;
        }
        anotar("vivoSeg", m.transmiteDesdeMs);
    }
}

/// El plan es el guion que el docente ya armó: se copia de ahí, así no lo escribe dos veces.
void seguir(json& d, const json& a, const Momento& m) {
    const json viejos = d["momentos"];
    json n = json::array();
    const int actual = entero(a, "actual", -1);
    for (const auto& b : a.value("momentos", json::array())) {
        const std::string clave = texto(b, "clave");
        json x{{"id", ""}, {"clave", clave}, {"estado", "pendiente"}, {"empezoMs", 0}, {"terminoMs", 0}};
        for (const auto& v : viejos)
            if (texto(v, "clave") == clave) x = v;
        x["titulo"] = texto(b, "titulo");
        x["minutos"] = std::clamp(entero(b, "minutos"), 0, 600);
        const int i = static_cast<int>(n.size());
        const bool era = texto(x, "estado") == "actual";
        if (i == actual) {
            if (!era) x["empezoMs"] = m.ahoraMs, x["terminoMs"] = 0;
            x["estado"] = "actual";
        } else if (era || i < actual) {
            if (era) x["terminoMs"] = m.ahoraMs;
            x["estado"] = "hecho";
        }
        n.push_back(x);
    }
    // Los id, después de copiar los que ya estaban: así uno nuevo no repite el de otro.
    for (auto& x : n)
        if (texto(x, "id").empty()) {
            json todos = viejos;
            todos.insert(todos.end(), n.begin(), n.end());
            x["id"] = idNuevo(todos, "m");
        }
    d["momentos"] = n;

    json materiales = json::array();
    for (const auto& x : d["materiales"])
        if (!logico(x, "delGuion")) materiales.push_back(x);
    for (const auto& doc : a.value("documentos", json::array()))
        for (const auto& s : doc.value("secciones", json::array()))
            for (const auto& x : n)
                if (s.is_string() && texto(x, "clave") == s.get<std::string>())
                    materiales.push_back({{"id", texto(doc, "id") + "-" + texto(x, "id")},
                                          {"titulo", ""},
                                          {"documento", texto(doc, "id")},
                                          {"enlace", ""},
                                          {"momento", x["id"]},
                                          {"delGuion", true}});
    d["materiales"] = materiales;
}

/// Qué parte de la grabación es cada tema, para darle al que faltó solo el que se perdió. Va hasta que
/// empieza el que sigue en ese video; `hastaSeg` 0 = hasta el final. `tapado`: si ese video tiene las caras
/// tapadas de punta a punta (cada grabación dice lo suyo).
json cortes(const json& momentos, const json& tapados) {
    json out = json::array();
    for (const auto& x : momentos) {
        const int desde = entero(x, "videoSeg", -1);
        if (desde < 0 || texto(x, "videoRuta").empty()) continue;
        int hasta = 0;
        for (const auto& y : momentos)
            if (const int s = entero(y, "videoSeg", -1);
                s > desde && texto(y, "videoRuta") == texto(x, "videoRuta") && (hasta == 0 || s < hasta))
                hasta = s;
        out.push_back({{"id", texto(x, "id") + "@" + std::to_string(desde)},
                       {"titulo", texto(x, "titulo")},
                       {"archivo", texto(x, "videoRuta")},
                       {"desdeSeg", desde},
                       {"hastaSeg", hasta},
                       {"tapado", tapados.is_object() && tapados.value(texto(x, "videoRuta"), false)}});
    }
    return out;
}

json vacio() {
    return {{"tema", ""},
            {"objetivo", ""},
            {"momentos", json::array()},
            {"consigna", nullptr},
            {"tareas", json::array()},
            {"materiales", json::array()},
            {"alumnos", json::array()},
            {"sorteado", ""},
            {"entrada", ""},
            {"alias", json::object()},
            {"soloVoz", json::array()},
            {"visto", ""},
            {"permiso", false},
            {"permisoGrabar", false},
            {"videoTapado", false},
            {"videosTapados", json::object()},
            {"carasVistas", false},
            {"paginaLista", false}};
}

std::string aplicar(json& d, const std::string& accion, const json& a, const Momento& m) {
    std::string e;
    if (accion == "seguir") {
        seguir(d, a, m);
        anotarVideo(d["momentos"], m);
        return {};
    }
    if (accion == "clase") {
        copiarTextos(d, a, {"tema", "objetivo"});
        return {};
    }
    if (accion == "momentos") { // el plan entero, una línea por momento: «Inicio; 5»
        json n = json::array();
        for (const std::string& l : lineas(texto(a, "texto"))) {
            const auto c = columnas(l);
            if (c[0].empty()) continue;
            n.push_back({{"id", idNuevo(n, "m")},
                         {"titulo", c[0]},
                         {"minutos", std::clamp(c.size() > 1 ? entero({{"n", c[1]}}, "n") : 0, 0, 600)},
                         {"estado", "pendiente"},
                         {"empezoMs", 0},
                         {"terminoMs", 0}});
        }
        if (n.empty())
            return traducir("oficio", "Escribí al menos un momento, uno por línea: «Explicación; 15».");
        d["momentos"] = n;
        return {};
    }
    if (accion == "momento") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["momentos"].push_back({{"id", idNuevo(d["momentos"], "m")},
                                     {"titulo", texto(a, "titulo")},
                                     {"minutos", std::clamp(entero(a, "minutos"), 0, 600)},
                                     {"estado", "pendiente"},
                                     {"empezoMs", 0},
                                     {"terminoMs", 0}});
            return {};
        }
        json* x = pedirPorId(d["momentos"], a, e);
        if (x == nullptr) return e;
        copiarTextos(*x, a, {"titulo"});
        if (a.contains("minutos")) (*x)["minutos"] = std::clamp(entero(a, "minutos"), 0, 600);
        return {};
    }
    if (accion == "siguiente") {
        if (!avanzar(d["momentos"], m.ahoraMs)) return traducir("oficio", "No quedan momentos en el plan.");
        anotarVideo(d["momentos"], m);
        return {};
    }
    if (accion == "anterior")
        return retroceder(d["momentos"], m.ahoraMs) ? "" : traducir("oficio", "Ya estás en el primero.");
    if (accion == "otra_vez" || accion == "reiniciar") {
        // «otra_vez»: la ventana vuelve a empezar una clase ya dada (el ensayo, o la misma al otro día): todo
        // sigue igual salvo por dónde va. «reiniciar»: la próxima clase, del mismo curso (lista) o de otro.
        for (const auto& [clave, valor] : a.items())
            if (clave != "lista" && clave != "sinDeshacer" && clave != "sinVuelta")
                return llenar(traducir("oficio", "«%1» no lleva «%2»: solo «lista» (true: el mismo curso)."), {accion, clave});
        const bool otraVez = accion == "otra_vez", mismoCurso = otraVez || logico(a, "lista");
        // Desde afuera no se borra a quién no se muestra: eso lo decide el docente.
        if (!mismoCurso && m.deAfuera)
            return traducir("oficio", "Eso lo hace el docente, con «Repetir para otro curso». Con lista: true se reinicia el mismo curso.");
        for (auto& x : d["momentos"]) {
            x["estado"] = "pendiente", x["empezoMs"] = 0, x["terminoMs"] = 0;
            x.erase("videoSeg"), x.erase("video"), x.erase("videoRuta"), x.erase("vivoSeg");
        }
        d["consigna"] = nullptr;
        d["sorteado"] = d["visto"] = "";
        d["videoTapado"] = false, d["videosTapados"] = json::object();
        for (auto& x : d["alumnos"]) x["paso"] = false;
        if (otraVez) return {};
        d["entrada"] = "";
        // El permiso de salir en vivo es de «esta clase»: en la próxima se vuelve a confirmar.
        d["permiso"] = false;
        // Quién es cada uno, a quién no se muestra y que las familias saben que se graba son del curso.
        if (!mismoCurso) {
            d["alumnos"] = json::array();
            d["alias"] = json::object(), d["soloVoz"] = json::array(), d["permisoGrabar"] = false;
        }
        return {};
    }
    if (accion == "entrada") { // lo pone la ventana: la página del curso muestra «Entrar a la clase»
        d["entrada"] = texto(a, "enlace");
        return {};
    }
    if (accion == "quien_es") {
        if (texto(a, "nombre").empty()) return traducir("oficio", "Falta el nombre.");
        // «No es un alumno» lo deja verse aunque se grabe: eso lo dice el docente, que lo ve.
        if (m.deAfuera && texto(a, "alumno").empty())
            return traducir("oficio", "Eso lo confirma el docente, en «Asistencia».");
        d["alias"][texto(a, "nombre")] = texto(a, "alumno");
        return {};
    }
    if (accion == "solo_voz") {
        const std::string alumno = texto(a, "alumno");
        if (alumno.empty()) return traducir("oficio", "Falta el nombre.");
        const bool si = !a.contains("si") || logico(a, "si");
        // Marcar se puede desde cualquier lado; volver a mostrar a alguien, solo el docente.
        if (!si && m.deAfuera) return traducir("oficio", "Eso lo confirma el docente, en «Asistencia».");
        json n = json::array();
        for (const auto& x : d["soloVoz"])
            if (x != alumno) n.push_back(x);
        if (si) n.push_back(alumno);
        d["soloVoz"] = n;
        return {};
    }
    if (accion == "renombrar_alumno") {
        const std::string de = texto(a, "de"), nuevo = texto(a, "a");
        if (de.empty() || nuevo.empty()) return traducir("oficio", "Falta el nombre.");
        for (auto& x : d["soloVoz"])
            if (x == de) x = nuevo;
        for (auto& [entro, es] : d["alias"].items())
            if (es == de) es = nuevo;
        for (auto& x : d["alumnos"])
            if (texto(x, "nombre") == de) x["nombre"] = nuevo;
        if (texto(d, "sorteado") == de) d["sorteado"] = nuevo;
        return {};
    }
    if (accion == "permiso" || accion == "permiso_grabar") {
        // «permiso»: las familias autorizaron que la clase salga en vivo; «permiso_grabar»: saben que se graba.
        // Darlo es del docente, que tiene el papel firmado: el asistente o un teléfono solo pueden quitarlo.
        const bool si = !a.contains("si") || logico(a, "si");
        if (si && m.deAfuera) return traducir("oficio", "Eso lo confirma el docente en «Si transmitís».");
        d[accion == "permiso" ? "permiso" : "permisoGrabar"] = si;
        return {};
    }
    if (accion == "pagina_lista") { // la ventana prendió una vez preguntar y contestar desde la página
        d["paginaLista"] = true;
        return {};
    }
    if (accion == "caras_vistas") { // las caras se tapan de fábrica una sola vez: después vale lo que se eligió
        d["carasVistas"] = true;
        return {};
    }
    if (accion == "video_tapado") { // tapado de punta a punta: si se destapó un momento, ya no
        const bool empieza = logico(a, "empieza");
        d["videoTapado"] = logico(a, "si") && (empieza || logico(d, "videoTapado"));
        if (!m.grabaArchivo.empty()) {
            if (!d["videosTapados"].is_object()) d["videosTapados"] = json::object();
            d["videosTapados"][m.grabaArchivo] = d["videoTapado"];
        }
        return {};
    }
    if (accion == "visto") { // el resultado que ya se miró no vuelve a aparecer
        d["visto"] = texto(a, "clave");
        return {};
    }
    if (accion == "consigna") {
        if (texto(a, "titulo").empty()) return traducir("oficio", "Escribí la consigna.");
        const int min = std::clamp(entero(a, "minutos"), 0, 600);
        d["consigna"] = {{"titulo", texto(a, "titulo")},
                         {"detalle", texto(a, "detalle")},
                         {"hastaMs", min > 0 ? m.ahoraMs + min * 60000LL : 0}};
        return {};
    }
    if (accion == "mas_tiempo") {
        if (!d["consigna"].is_object()) return traducir("oficio", "No hay ninguna consigna en pantalla.");
        d["consigna"]["hastaMs"] = std::max<std::int64_t>(m.ahoraMs, d["consigna"].value("hastaMs", 0LL)) +
                                   std::clamp(entero(a, "minutos", 1), 1, 600) * 60000LL;
        return {};
    }
    if (accion == "cerrar_consigna") {
        d["consigna"] = nullptr;
        return {};
    }
    if (accion == "tarea") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["tareas"].push_back({{"id", idNuevo(d["tareas"], "t")},
                                   {"titulo", texto(a, "titulo")},
                                   {"detalle", texto(a, "detalle")},
                                   {"entrega", texto(a, "entrega")}});
            return {};
        }
        json* x = pedirPorId(d["tareas"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"titulo", "detalle", "entrega"});
        return e;
    }
    if (accion == "material") {
        if (texto(a, "id").empty()) {
            if (texto(a, "titulo").empty()) return traducir("oficio", "Falta el título.");
            d["materiales"].push_back({{"id", idNuevo(d["materiales"], "x")},
                                       {"titulo", texto(a, "titulo")},
                                       {"documento", texto(a, "documento")},
                                       {"enlace", texto(a, "enlace")},
                                       {"momento", texto(a, "momento")}});
            return {};
        }
        json* x = pedirPorId(d["materiales"], a, e);
        if (x != nullptr) copiarTextos(*x, a, {"titulo", "documento", "enlace", "momento"});
        return e;
    }
    if (accion == "quitar") {
        for (const char* l : {"momentos", "tareas", "materiales"})
            if (quitarPorId(d[l], texto(a, "id"))) return {};
        pedirPorId(d["tareas"], a, e);
        return e;
    }
    if (accion == "mover") {
        for (const char* l : {"momentos", "tareas", "materiales"})
            mover(d[l], texto(a, "id"), entero(a, "lugares"));
        return {};
    }
    if (accion == "alumnos") { // la lista para sortear; las marcas de quién ya pasó siguen por nombre
        std::vector<std::string> nombres;
        if (a.contains("nombres") && a["nombres"].is_array()) {
            for (const auto& x : a["nombres"])
                if (x.is_string() && !recortar(x.get<std::string>()).empty())
                    nombres.push_back(recortar(x.get<std::string>()));
        } else {
            nombres = lineas(texto(a, "nombres"));
        }
        json n = json::array();
        for (const std::string& s : nombres) {
            bool paso = false;
            for (const auto& x : d["alumnos"])
                paso = paso || (texto(x, "nombre") == s && logico(x, "paso"));
            n.push_back({{"nombre", s}, {"paso", paso}});
        }
        d["alumnos"] = n;
        return {};
    }
    if (accion == "listo_sorteo") {
        d["sorteado"] = "";
        return {};
    }
    if (accion == "sortear") {
        std::vector<json*> faltan;
        for (auto& x : d["alumnos"])
            if (!logico(x, "paso")) faltan.push_back(&x);
        if (faltan.empty()) {
            for (auto& x : d["alumnos"]) {
                x["paso"] = false;
                // Al empezar otra vuelta, no el mismo dos veces seguidas.
                if (d["alumnos"].size() == 1 || texto(x, "nombre") != texto(d, "sorteado"))
                    faltan.push_back(&x);
            }
        }
        if (faltan.empty()) return traducir("oficio", "Cargá primero los nombres de los alumnos.");
        json& x = *faltan[m.azar % faltan.size()];
        x["paso"] = true;
        d["sorteado"] = x["nombre"];
        return {};
    }
    return noConozco(accion);
}

json vista(const json& d, const Momento& m) {
    json momentos = json::array(), tiempos = json::object();
    int total = 0, faltan = 0;
    std::string temas; // «0:00 Repaso», como los lee YouTube para separar el video en capítulos
    // Si se cortó y se volvió a grabar hay dos videos: los minutos que se copian son los del último.
    std::string ultimo;
    std::int64_t desde = -1;
    for (const auto& x : d["momentos"])
        if (entero(x, "videoSeg", -1) >= 0 && x.value("empezoMs", 0LL) > desde)
            desde = x.value("empezoMs", 0LL), ultimo = texto(x, "video");
    for (const auto& x : d["momentos"]) {
        const int video = texto(x, "video") == ultimo ? entero(x, "videoSeg", -1) : -1;
        const int vivo = entero(x, "vivoSeg", -1);
        momentos.push_back({{"id", x["id"]},
                            {"titulo", x["titulo"]},
                            {"minutos", x["minutos"]},
                            {"estado", x["estado"]},
                            {"videoSeg", video < 0 ? json(nullptr) : json(video)},
                            {"vivoSeg", vivo < 0 ? json(nullptr) : json(vivo)}});
        if (video >= 0) temas += mmss(video) + " " + texto(x, "titulo") + "\n";
        tiempos[texto(x, "id")] = {
            {"empezoMs", x["empezoMs"]}, {"terminoMs", x["terminoMs"]}, {"video", texto(x, "video")}};
        total += entero(x, "minutos");
        if (texto(x, "estado") == "pendiente") faltan += entero(x, "minutos");
        if (texto(x, "estado") == "actual") {
            const auto van = static_cast<int>((m.ahoraMs - x.value("empezoMs", 0LL)) / 60000);
            faltan += std::max(0, entero(x, "minutos") - van);
        }
    }
    int pasaron = 0;
    for (const auto& x : d["alumnos"])
        pasaron += logico(x, "paso") ? 1 : 0;
    return {{"tema", d["tema"]},
            {"objetivo", d["objetivo"]},
            {"momentos", momentos},
            {"consigna", d["consigna"]},
            {"tareas", d["tareas"]},
            {"materiales", d["materiales"]},
            {"entrada", d["entrada"]},
            {"privado",
             {{"tiempos", tiempos},
              {"temas", temas},
              {"cortes", cortes(d["momentos"], d.value("videosTapados", json::object()))},
              {"minutos", total},
              {"faltanMinutos", faltan},
              {"alumnos", d["alumnos"]},
              {"pasaron", pasaron},
              {"sorteado", d["sorteado"]},
              {"alias", d["alias"]},
              {"soloVoz", d["soloVoz"]},
              {"visto", d["visto"]},
              {"permiso", d["permiso"]},
              {"permisoGrabar", logico(d, "permisoGrabar")},
              {"videoTapado", logico(d, "videoTapado")},
              {"carasVistas", d["carasVistas"]},
              {"paginaLista", logico(d, "paginaLista")}}}};
}

/// Lo que va a la pantalla del aula sale también de las preguntas y las votaciones: lo arma la ventana (Maestros.qml).
json rotulos(const json&) { return json::array(); }

json acciones() {
    return {{"clase", "tema, objetivo"},
            {"seguir", "la usa la ventana: copia el plan del guion y marca por dónde va"},
            {"momentos", "texto: el plan entero, una línea por momento, «título; minutos»"},
            {"momento", "id (para cambiar uno), titulo, minutos"},
            {"siguiente", "pasa al momento que sigue"},
            {"anterior", "vuelve"},
            {"reiniciar",
             "la próxima clase, para otro curso: el plan desde el principio, sin alumnos ni minutos del video. "
             "lista (true): del mismo curso, con quién es cada uno, a quién no se muestra y el permiso de grabar. "
             "El permiso de salir en vivo se vuelve a confirmar"},
            {"otra_vez", "la usa la ventana al volver a empezar una clase ya dada: solo vuelve el plan al principio"},
            {"entrada", "la usa la ventana: el enlace para entrar, que la página muestra hasta que termina"},
            {"quien_es", "nombre (con el que entró), alumno (el de la lista; vacío, que no es un alumno, solo lo dice el docente)"},
            {"solo_voz", "alumno, si (true o false): a ese alumno no se lo muestra; al darle la palabra sale solo la voz. "
                         "Volver a mostrarlo (false) lo decide el docente"},
            {"renombrar_alumno", "de, a: el nombre corregido, también en sus marcas"},
            {"permiso", "si (true o false): las familias autorizaron que la clase salga en vivo; sin eso no se transmite. "
                        "Darlo lo confirma el docente en la ventana; acá solo se puede quitar"},
            {"permiso_grabar", "si (true o false): las familias saben que la clase se graba; sin eso, ni el permiso de transmitir, no se graba. "
                               "Darlo lo confirma el docente en la ventana; acá solo se puede quitar"},
            {"pagina_lista", "la usa la ventana"},
            {"visto", "la usa la ventana"},
            {"caras_vistas", "la usa la ventana"},
            {"video_tapado", "la usa la ventana: si la grabación tiene las caras tapadas de punta a punta"},
            {"consigna", "titulo, detalle, minutos: lo que tienen que hacer ahora, con su cuenta regresiva"},
            {"mas_tiempo", "minutos"},
            {"cerrar_consigna", ""},
            {"tarea", "id (para cambiarla), titulo, detalle, entrega (AAAA-MM-DD)"},
            {"material", "id (para cambiarlo), titulo, documento (id), enlace, momento (id)"},
            {"alumnos", "nombres: lista, solo para sortear quién contesta. NO es la lista del curso: «Asistencia» no la lee. "
                        "Para cargar el curso, un padron_anotar por alumno"},
            {"sortear", "elige a quién le toca, sin repetir"},
            {"listo_sorteo", "ya contestó: saca su nombre de la ventana"},
            {"mover", "id, lugares (negativo sube)"},
            {"quitar", "id"}};
}
/// «Deshacer» pedido por el asistente o un teléfono no devuelve un permiso ni vuelve a mostrar a un alumno:
/// es la misma regla que en `aplicar`, por la otra puerta.
std::string noVuelve(const json& ahora, const json& antes, const Momento& m) {
    if (!m.deAfuera) return {};
    bool devuelve = (logico(antes, "permiso") && !logico(ahora, "permiso")) ||
                    (logico(antes, "permisoGrabar") && !logico(ahora, "permisoGrabar"));
    for (const auto& x : ahora.value("soloVoz", json::array())) {
        bool sigue = false;
        for (const auto& y : antes.value("soloVoz", json::array())) sigue = sigue || y == x;
        devuelve = devuelve || !sigue;
    }
    return devuelve ? traducir("oficio", "Eso lo confirma el docente en la ventana.") : std::string();
}
} // namespace
Oficio clase() {
    Oficio o{"clase", vacio, aplicar, vista, rotulos, acciones, ""};
    o.noVuelve = noVuelve;
    return o;
}
} // namespace ba::app::oficio
