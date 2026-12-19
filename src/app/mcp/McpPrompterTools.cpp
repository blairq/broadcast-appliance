// ============================================================================
// src/app/mcp/McpPrompterTools.cpp — el teleprompter, por MCP
//
// Lo mismo que hace la pagina Teleprompter: los discursos (que viven en la
// carpeta del evento, no en una biblioteca aparte), quien esta conectado, y
// el control. Todo pasa por el MISMO ViewModel que la pantalla, asi que lo
// que cambia el asistente se ve en el acto y no hay dos verdades.
//
// Para que sirve de verdad: escribir y acortar discursos. "Este discurso dura
// nueve minutos y tengo seis" es exactamente el trabajo que conviene delegar,
// y para hacerlo hace falta leer el texto, medirlo y volver a escribirlo.
// ============================================================================

#include "mcp/McpService.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "i18n/I18nTexto.hpp"
#include "ui/Discursos.hpp"
#include "ui/PrompterViewModel.hpp"
#include "mcp/InterfazMcp.hpp"
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

namespace ba::app::mcp {
namespace {

/// El estado como lo ve un cliente MCP. Aparte de la herramienta porque se
/// arma despues de una consulta asincrona.
json estadoDe(PrompterViewModel& p) {
    json conectados = json::array();
    for (const QVariant& v : p.conectados()) {
        const QVariantMap m = v.toMap();
        conectados.push_back(json{{"vista", m.value("vista").toString().toStdString()},
                                  {"nombre", m.value("nombre").toString().toStdString()},
                                  {"ip", m.value("ip").toString().toStdString()}});
    }
    const QVariantMap e = p.estado();
    return json{{"prompter", p.elegido().toStdString()},
                {"enLinea", p.enLinea()},
                {"cargado", p.cargado().toStdString()},
                {"corriendo", e.value("corriendo", false).toBool()},
                {"palabras", e.value("palabras", 0).toInt()},
                {"ppm", e.value("ppm", Discursos::kPpm).toInt()},
                {"avancePct", static_cast<int>(p.avance() * 100)},
                {"faltaSeg", p.faltaSeg()},
                {"duracionSeg", e.value("duracionSeg", 0).toInt()},
                {"aviso", e.value("aviso").toString().toStdString()},
                {"conectados", conectados},
                {"oradores", p.oradores()},
                {"controles", p.controles()}};
}

/// El argumento `prompter` (cuál): elige ese en la página, así el operador ve lo
/// mismo que toca el asistente. "" o el error.
std::string elegir(PrompterViewModel& p, const json& a) {
    if (!a.contains("prompter")) return {};
    const QString id = QString::fromStdString(a.value("prompter", std::string()));
    if (!p.hayPrompter(id))
        return ba::i18n::llenar(ba::i18n::traducir("mcp", "No hay un teleprompter «%1». prompter_lista dice cuáles hay."), {id.toStdString()});
    p.setElegido(id);
    return {};
}

json argPrompter() {
    return {{"type", "string"},
            {"description", QT_TRANSLATE_NOOP("mcp", "cuál teleprompter (su id, de prompter_lista); sin esto, el que está elegido en la página")}};
}

} // namespace

void McpService::registerPrompterTools() {
    core_.addCategory("prompter", ba::i18n::traducir("mcp", "Teleprompter"),
                      ba::i18n::traducir("mcp", "Los discursos que lee el orador (carpeta del evento), el control del texto "
                      "(arrancar, velocidad, avisos) y qué pantallas hay conectadas."));
    auto* p = static_cast<PrompterViewModel*>(vm_.prompter());
    if (p == nullptr) return;

    {
        Tool t;
        t.name = "prompter_lista";
        t.title = ba::i18n::traducir("mcp", "Los teleprompters (varios, cada uno con su texto y su página)");
        t.category = "prompter";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Sin argumentos: los teleprompters del evento ({id, nombre, titulo cargado, corriendo, oradores}) "
                        "y cuál está elegido. Cada uno tiene su texto, su velocidad y su página: el principal en /prompter/, "
                        "los demás en /prompter/<id>/ (el enlace y el QR, en la página Teleprompter). `agregar: nombre` crea "
                        "uno (queda elegido); `quitar: id` lo saca; `renombrar: {id, nombre}`; `elegir: id` lo elige. Las "
                        "demás herramientas prompter_* y el cue «teleprompter» del guion reciben `prompter` (el id). Para el detalle de reproducción (posición, velocidad, textos disponibles) de uno: prompter_estado.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"agregar", {{"type", "string"}}},
                           {"quitar", {{"type", "string"}}},
                           {"elegir", {{"type", "string"}}},
                           {"renombrar",
                            {{"type", "object"}, {"properties", {{"id", {{"type", "string"}}}, {"nombre", {{"type", "string"}}}}}}}}}};
        t.examples = {R"({})", R"({"agregar": "Atril del invitado"})", R"({"renombrar": {"id": "principal", "nombre": "Atril de la presidencia"}})"};
        t.run = [p](const json& a, Done done) {
            if (a.contains("agregar")) {
                const QVariantMap r = p->agregarPrompter(QString::fromStdString(a.value("agregar", std::string())));
                if (r.contains("error")) return done(ToolResult::error(r.value("error").toString().toStdString()));
            }
            if (a.contains("quitar"))
                if (const QString e = errorDe([&] { p->quitarPrompter(QString::fromStdString(a.value("quitar", std::string()))); }); !e.isEmpty())
                    return done(ToolResult::error(e.toStdString()));
            if (a.contains("renombrar"))
                if (const QString e = errorDe([&] { p->renombrarPrompter(QString::fromStdString(a["renombrar"].value("id", std::string())),
                                                           QString::fromStdString(a["renombrar"].value("nombre", std::string()))); });
                    !e.isEmpty())
                    return done(ToolResult::error(e.toStdString()));
            if (a.contains("elegir"))
                if (const std::string e = elegir(*p, {{"prompter", a.value("elegir", std::string())}}); !e.empty())
                    return done(ToolResult::error(e));
            p->consultar([p, done](bool) {
                done(ToolResult().data({{"prompters", qvToJson(p->prompters())}, {"elegido", p->elegido().toStdString()}}));
            });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_estado";
        t.title = ba::i18n::traducir("mcp", "Cómo está el teleprompter");
        t.category = "prompter";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Que discurso esta cargado, si esta corriendo, por donde va, a que velocidad, "
                        "cuanto falta, y que pantallas hay conectadas (atril y control).");
        t.details = QT_TRANSLATE_NOOP("mcp", "Antes de que alguien suba al atril, lo que importa es `oradores`: si es 0, la tablet "
                    "esta apagada o nadie abrio el enlace. Eso conviene decirlo AHORA, no con el orador "
                    "parado ahi.");
        // Se le pregunta al gateway ANTES de contestar: la pagina solo consulta
        // mientras esta a la vista, y por MCP el estado tiene que estar fresco
        // aunque el operador este mirando otra pantalla.
        t.inputSchema = {{"type", "object"}, {"properties", {{"prompter", argPrompter()}}}};
        t.run = [p](const json& a, Done done) {
            if (const std::string e = elegir(*p, a); !e.empty()) return done(ToolResult::error(e));
            p->consultar([p, done](bool) { done(ToolResult().data(estadoDe(*p))); });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_documentos";
        t.title = ba::i18n::traducir("mcp", "Los discursos que hay");
        t.category = "prompter";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Los discursos de una carpeta de Discursos/ (del evento abierto), con cuantas "
                        "palabras tienen y cuanto dura leerlos. Sin `carpeta`, los de la raiz.");
        t.inputSchema = {{"type", "object"},
                         {"properties", {{"carpeta", {{"type", "string"}, {"default", ""}}}}}};
        t.run = [p](const json& a, Done done) {
            if (!p->sinEvento().isEmpty()) {
                done(ToolResult::error(p->sinEvento().toStdString()));
                return;
            }
            // Se lee la carpeta pedida sin mover la que está mirando el operador.
            const QString carpeta = QString::fromStdString(a.value("carpeta", ""));
            const QStringList carpetasHay = p->discursos().carpetas();
            if (!carpetasHay.contains(carpeta))
                return done(ToolResult::error(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "No hay una carpeta «%1» en Discursos/."), {carpeta.toStdString()})));
            const QString cargado = p->cargado();
            json docs = json::array();
            for (const QVariant& v : p->discursos().listar(carpeta)) {
                const QVariantMap m = v.toMap();
                docs.push_back(json{{"rel", m.value("rel").toString().toStdString()},
                                    {"palabras", m.value("palabras").toInt()},
                                    {"duracionSeg", m.value("duracionSeg").toInt()},
                                    {"cargado", m.value("rel").toString() == cargado}});
            }
            json carpetas = json::array();
            for (const QString& c : carpetasHay)
                carpetas.push_back(c.toStdString());
            done(ToolResult().data(
                json{{"carpeta", a.value("carpeta", "")}, {"documentos", docs}, {"carpetas", carpetas}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_leer";
        t.title = ba::i18n::traducir("mcp", "Leer un discurso");
        t.category = "prompter";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "El texto completo de un discurso, por su ruta relativa "
                        "(\"intendente.txt\" o \"Apertura/intendente.txt\").");
        t.inputSchema = {
            {"type", "object"}, {"required", {"rel"}}, {"properties", {{"rel", {{"type", "string"}}}}}};
        t.run = [p](const json& a, Done done) {
            // Del disco, sin pasar por el editor: el operador puede tener ese
            // u otro discurso abierto con cambios sin guardar, y leer no los pisa.
            const std::string rel = a["rel"].get<std::string>();
            bool ok = false;
            const QString texto = p->discursos().leer(QString::fromStdString(rel), &ok);
            if (!ok) {
                done(ToolResult::error(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "No pude abrir '%1'. prompter_documentos lista los que hay."), {rel})));
                return;
            }
            const int palabras = Discursos::contarPalabras(texto);
            done(ToolResult().data(json{{"rel", rel},
                                        {"texto", texto.toStdString()},
                                        {"palabras", palabras},
                                        {"duracionSeg", Discursos::duracionSeg(palabras, p->ppm())}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_escribir";
        t.title = ba::i18n::traducir("mcp", "Escribir un discurso");
        t.category = "prompter";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Escribe (o crea) un discurso y lo guarda en la carpeta del evento. PISA lo que "
                        "hubiera. No lo manda al teleprompter: eso es prompter_cargar.");
        t.details = QT_TRANSLATE_NOOP("mcp", "Para escribir o acortar un discurso: prompter_leer, contar cuanto dura "
                    "(140 palabras por minuto), reescribir y guardar. Un renglon vacio separa parrafos, "
                    "y el control del operador puede saltar de parrafo en parrafo: conviene que cada uno "
                    "sea una idea. Nada de markdown ni asteriscos: esto se lee en voz alta y en la tablet "
                    "se ve tal cual.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"rel", "texto"}},
                         {"properties", {{"rel", {{"type", "string"}}}, {"texto", {{"type", "string"}}}}}};
        t.examples = {
            R"({"rel": "Apertura/intendente.txt", "texto": "Buenas noches a todos.\n\nGracias por venir."})"};
        t.run = [p](const json& a, Done done) {
            const QString rel = QString::fromStdString(a["rel"].get<std::string>());
            const QString texto = QString::fromStdString(a["texto"].get<std::string>());
            // Por RUTA, no por nombre: "Apertura/intendente.txt" crea la
            // carpeta si falta. (`crear` le sacaria la barra: toma un nombre
            // suelto para la carpeta que se esta mirando.)
            const QString err = p->escribirDoc(rel, texto);
            if (!err.isEmpty()) {
                done(ToolResult::error(err.toStdString()));
                return;
            }
            const int palabras = Discursos::contarPalabras(texto);
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Guardado."))
                     .data(json{{"rel", rel.toStdString()},
                                {"palabras", palabras},
                                {"duracionSeg", Discursos::duracionSeg(palabras)}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_archivos";
        t.title = ba::i18n::traducir("mcp", "Ordenar los discursos");
        t.category = "prompter";
        t.clase = Clase::Escritura;
        t.destructivaSi = {"accion", {"borrar"}}; // a la papelera del evento
        t.description = QT_TRANSLATE_NOOP("mcp", "Lo mismo que la lista de la página Prompter: `accion` carpeta (crea `nombre`), renombrar "
                        "(`rel` → `nombre`), mover (`rel` a la carpeta `carpeta`, \"\" = la raíz) o borrar (`rel`).");
        t.inputSchema = {{"type", "object"},
                         {"required", {"accion"}},
                         {"properties",
                          {{"accion", {{"type", "string"}, {"enum", {"carpeta", "renombrar", "mover", "borrar"}}}},
                           {"rel", {{"type", "string"}}},
                           {"nombre", {{"type", "string"}}},
                           {"carpeta", {{"type", "string"}}}}}};
        t.run = [p](const json& a, Done done) {
            const std::string acc = a.value("accion", "");
            const QString rel = QString::fromStdString(a.value("rel", std::string()));
            const QString nombre = QString::fromStdString(a.value("nombre", std::string()));
            QString err;
            if (acc == "carpeta") err = errorDe([&] { p->crearCarpeta(nombre); });
            else if (acc == "renombrar") err = errorDe([&] { p->renombrar(rel, nombre); });
            else if (acc == "mover") err = errorDe([&] { p->mover(rel, QString::fromStdString(a.value("carpeta", std::string()))); });
            else if (acc == "borrar") err = errorDe([&] { p->borrar(rel); });
            else err = QString::fromStdString(ba::i18n::traducir("mcp", "accion: carpeta, renombrar, mover o borrar"));
            done(err.isEmpty() ? ToolResult::ok(ba::i18n::traducir("mcp", "Listo.")) : ToolResult::error(err.toStdString()));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_cargar";
        t.title = ba::i18n::traducir("mcp", "Mandar un discurso al teleprompter");
        t.category = "prompter";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Manda un discurso a la pantalla del orador. Queda LISTO pero PARADO: arrancarlo "
                        "es otra cosa (prompter_control).");
        t.inputSchema = {{"type", "object"},
                         {"required", {"rel"}},
                         {"properties", {{"rel", {{"type", "string"}}}, {"prompter", argPrompter()}}}};
        t.run = [p](const json& a, Done done) {
            if (const std::string e = elegir(*p, a); !e.empty()) return done(ToolResult::error(e));
            const QString err = errorDe([&] { p->cargar(QString::fromStdString(a["rel"].get<std::string>())); });
            if (!err.isEmpty()) {
                done(ToolResult::error(err.toStdString()));
                return;
            }
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Cargado y parado. El orador ya lo ve en el atril.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "prompter_control";
        t.title = ba::i18n::traducir("mcp", "Manejar el texto que está al aire");
        t.category = "prompter";
        t.clase = Clase::Escritura;
        t.reversible = true;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Arranca o para el texto, cambia la velocidad, salta a una parte o le escribe un aviso al "
            "orador. Lo que no se manda, no se toca. `panico` para en seco sin mover la posicion.");
        t.details = QT_TRANSLATE_NOOP("mcp", "Cuidado con `corriendo`: del otro lado hay una persona leyendo en voz alta. Arrancar "
                    "o parar el texto sin que lo pida es de las pocas cosas que se notan al aire al "
                    "instante. La velocidad de fabrica (140 ppm) es la de una lectura normal en "
                    "castellano; si el orador va mas lento, bajala de a 10.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"corriendo", {{"type", "boolean"}}},
                           {"ppm", {{"type", "integer"}, {"minimum", 40}, {"maximum", 400}}},
                           {"avancePct", {{"type", "integer"}, {"minimum", 0}, {"maximum", 100}}},
                           {"parrafo", {{"type", "integer"}, {"minimum", 0}}},
                           {"aviso", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "vacio lo saca")}}},
                           {"panico", {{"type", "boolean"}}},
                           {"espejo", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "texto espejado (para el vidrio del prompter)")}}},
                           {"prompter", argPrompter()}}}};
        t.examples = {R"({"aviso": "Redondeá"})", R"({"ppm": 130})", R"({"prompter": "atril-invitado", "corriendo": true})"};
        t.run = [p](const json& a, Done done) {
            if (const std::string e = elegir(*p, a); !e.empty()) return done(ToolResult::error(e));
            // El espejo es de la pantalla del prompter: vale aunque la sala no esté corriendo.
            if (a.contains("espejo")) {
                p->setEspejo(a.value("espejo", false));
                if (a.size() == 1 + (a.contains("prompter") ? 1 : 0))
                    return done(ToolResult::ok(a.value("espejo", false) ? ba::i18n::traducir("mcp", "Espejado.")
                                                                        : ba::i18n::traducir("mcp", "Sin espejo.")));
            }
            if (!p->enLinea()) {
                done(ToolResult::error(ba::i18n::traducir("mcp", "El teleprompter no contesta: el servidor no esta corriendo.")));
                return;
            }
            std::string hecho;
            if (a.value("panico", false)) {
                p->panico();
                hecho += ba::i18n::traducir("mcp", "parado en seco") + "; ";
            }
            if (a.contains("ppm")) {
                p->setPpm(a["ppm"].get<int>());
                hecho += ba::i18n::llenar(ba::i18n::traducir("mcp", "velocidad %1 ppm"),
                                          {std::to_string(a["ppm"].get<int>())}) + "; ";
            }
            if (a.contains("avancePct")) {
                p->irA(a["avancePct"].get<int>() / 100.0);
                hecho += ba::i18n::llenar(ba::i18n::traducir("mcp", "saltado al %1%"),
                                          {std::to_string(a["avancePct"].get<int>())}) + "; ";
            }
            if (a.contains("parrafo")) {
                p->irAParrafo(a["parrafo"].get<int>());
                hecho += ba::i18n::llenar(ba::i18n::traducir("mcp", "al parrafo %1"),
                                          {std::to_string(a["parrafo"].get<int>())}) + "; ";
            }
            if (a.contains("aviso")) {
                p->avisar(QString::fromStdString(a["aviso"].get<std::string>()));
                hecho += (a["aviso"].get<std::string>().empty()
                              ? ba::i18n::traducir("mcp", "aviso sacado")
                              : ba::i18n::llenar(ba::i18n::traducir("mcp", "aviso \"%1\""),
                                                 {a["aviso"].get<std::string>()})) + "; ";
            }
            if (a.contains("corriendo")) {
                p->arrancar(a["corriendo"].get<bool>());
                hecho += (a["corriendo"].get<bool>() ? ba::i18n::traducir("mcp", "arrancado")
                                                     : ba::i18n::traducir("mcp", "parado")) + "; ";
            }
            if (hecho.empty()) {
                if (a.contains("prompter") && a.size() == 1)
                    return done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Elegido «%1»."), {a.value("prompter", std::string())})));
                done(ToolResult::error(ba::i18n::traducir(
                    "mcp", "No mandaste nada que hacer. Ver help {\"tool\": \"prompter_control\"}.")));
                return;
            }
            done(ToolResult::ok(hecho));
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
