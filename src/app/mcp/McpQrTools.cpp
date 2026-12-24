// ============================================================================
// src/app/mcp/McpQrTools.cpp — los codigos QR, por MCP
//
// Lo mismo que la pestaña Códigos QR y por el mismo ViewModel: lo que genera
// o guarda el asistente aparece en la pantalla del operador en el acto.
//
// Para que sirve de verdad: "hace el QR del WiFi de la sala y mandalo al
// televisor del hall", "generame el QR de este formulario para el folleto".
// Son cosas de armar una vez y usar todo el evento.
// ============================================================================

#include <QJsonDocument>

#include "mcp/McpService.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "i18n/I18nTexto.hpp"
#include "qr/Iconos.hpp"
#include "ui/EnlacesViewModel.hpp"
#include "ui/EventoViewModel.hpp"
#include "ui/QrViewModel.hpp"
#include "sala/Direcciones.hpp"
#include "mcp/InterfazMcp.hpp"
#include "ui/CapturaError.hpp"

using ::ba::app::errorDe;

namespace ba::app::mcp {
namespace {

/// Los campos de estilo que se aceptan, con su forma. Se declaran una vez y
/// los usan las dos herramientas que dibujan.
json esquemaEstilo() {
    return json{
        {"primario", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "color del codigo (#000000)")}}},
        {"secundario", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "si esta, degradado de primario a este")}}},
        {"fondo", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "#FFFFFF o \"transparent\"")}}},
        {"puntos",
         {{"type", "string"},
          {"enum", {"cuadrados", "redondeados", "circulos", "separados", "muy-redondeados"}}}},
        {"ojos", {{"type", "string"}, {"enum", {"cuadrados", "redondeados"}}}},
        {"marco", {{"type", "string"}, {"enum", {"ninguno", "simple", "redondeado"}}}},
        {"correccion", {{"type", "string"}, {"enum", {"baja", "media", "alta", "maxima"}}}},
        {"icono", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "id de un icono para el centro (qr_listar los da)")}}},
        {"iconoColor", {{"type", "string"}}}};
}

QVariantMap aMapa(const json& o) {
    QVariantMap m;
    if (!o.is_object()) return m;
    for (const auto& [k, v] : o.items()) {
        if (v.is_string())
            m[QString::fromStdString(k)] = QString::fromStdString(v);
        else if (v.is_number_float())
            m[QString::fromStdString(k)] = v.get<double>();
        else if (v.is_number_integer())
            m[QString::fromStdString(k)] = v.get<int>();
        else if (v.is_boolean())
            m[QString::fromStdString(k)] = v.get<bool>();
    }
    return m;
}

} // namespace

void McpService::registerQrTools() {
    core_.addCategory("qr", ba::i18n::traducir("mcp", "Códigos QR"),
                      ba::i18n::traducir("mcp", "Generar códigos QR (enlace, WiFi, contacto, reunión, y los del propio aparato: "
                      "conferencia, teleprompter, rótulos), guardarlos en la biblioteca y exportarlos."));
    auto* q = static_cast<QrViewModel*>(vm_.qr());
    if (q == nullptr) return;
    // Los tipos que existen (los de qr_listar): un tipo mal escrito se rechaza en la
    // validación en vez de guardar en silencio el que hubiera quedado en el editor.
    json tipos = json::array();
    for (const QVariant& v : q->tipos())
        tipos.push_back(v.toMap().value("id").toString().toStdString());
    const json esquemaTipo = {{"type", "string"}, {"enum", tipos}, {"description", QT_TRANSLATE_NOOP("mcp", "uno de qr_listar (enlace para una url)")}};

    {
        Tool t;
        t.name = "qr_listar";
        t.title = ba::i18n::traducir("mcp", "Los códigos guardados, y qué se puede generar");
        t.category = "qr";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Los codigos de la biblioteca (del aparato y del evento), los TIPOS que se pueden "
                        "generar con sus campos, y los iconos que pueden ir al centro.");
        t.details = QT_TRANSLATE_NOOP("mcp", "Los tipos con `delAparato: true` (sala, prompter, rotulos) NO llevan datos: el "
                    "contenido lo arma el sistema con la clave que corresponda en ese momento. Por eso se "
                    "guardan sin texto y salen siempre al dia.\n\n`para_elegir`: lo que acepta `qr` en "
                    "pantalla_mostrar y en una fuente «Código QR» (crear_fuente {type: ba_qr, settings: {qr}}): los del "
                    "aparato SIEMPRE (\"aparato:publico\", \"aparato:sala\", \"aparato:prompter\", "
                    "\"aparato:rotulos\"), aunque no esten guardados, y los guardados por su id.");
        t.run = [q](const json&, Done done) {
            json guardados = json::array();
            for (const QVariant& v : q->todos()) {
                const QVariantMap m = v.toMap();
                guardados.push_back(json{{"id", m.value("id").toString().toStdString()},
                                         {"nombre", m.value("nombre").toString().toStdString()},
                                         {"tipo", m.value("tipo").toString().toStdString()},
                                         {"ambito", m.value("ambito").toString().toStdString()},
                                         {"contenido", m.value("contenido").toString().toStdString()}});
            }
            json tipos = json::array();
            for (const QVariant& v : q->tipos()) {
                const QVariantMap m = v.toMap();
                json campos = json::array();
                for (const QVariant& c : m.value("campos").toList())
                    campos.push_back(c.toMap().value("clave").toString().toStdString());
                tipos.push_back(json{{"id", m.value("id").toString().toStdString()},
                                     {"que_es", m.value("ayuda").toString().toStdString()},
                                     {"campos", campos},
                                     {"delAparato", m.value("delAparato").toBool()}});
            }
            json ic = json::array();
            for (const qr::Icono& i : qr::iconos())
                ic.push_back(i.id);
            // Para elegir en una pantalla (pantalla_mostrar {qr}) o en una escena (fuente ba_qr):
            // los del aparato siempre («aparato:publico»…) y los guardados.
            json elegir = json::array();
            for (const QVariant& v : q->paraElegir()) {
                const QVariantMap m = v.toMap();
                elegir.push_back(json{{"qr", m.value("value").toString().toStdString()}, {"que_es", m.value("label").toString().toStdString()}});
            }
            done(ToolResult().data(json{{"guardados", guardados}, {"para_elegir", elegir}, {"tipos", tipos}, {"iconos", ic}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "qr_mostrar";
        t.title = ba::i18n::traducir("mcp", "Mostrarle al operador un QR (y para copiar)");
        t.category = "qr";
        t.clase = Clase::Lectura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Abre en la pantalla del operador una ventana con el código QR de `texto` (una URL, un enlace de la conferencia, "
            "un PIN…), una `descripcion` grande, el texto seleccionable y los botones «Copiar al portapapeles» y "
            "«Abrir». USALO SIEMPRE que le pases una URL o un dato largo al operador: desde el chat no lo puede copiar "
            "cómodo; así lo escanea con el celular o lo copia con un clic. `color` (verde, azul, rojo, amarillo, "
            "naranja, violeta, rosa, celeste, gris o #rrggbb) pinta el marco: con varios QR a la vez, poné uno de "
            "cada color y decile «escaneá el QR verde». Cada llamada abre una ventana nueva.");
        t.inputSchema = {
            {"type", "object"},
            {"required", {"texto"}},
            {"properties",
             {{"texto", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "lo que va en el QR (p. ej. la URL)")}}},
              {"descripcion", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "qué es, en grande (p. ej. «Enlace para los invitados»)")}}},
              {"mensaje", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "una línea de explicación (opcional)")}}},
              {"color",
               {{"type", "string"},
                {"description", QT_TRANSLATE_NOOP("mcp", "verde (de fábrica), azul, rojo, amarillo, naranja, violeta, rosa, celeste, gris o #rrggbb")}}}}}};
        t.examples = {R"({"texto": "https://sala.ejemplo.com/invitados/#room=sala1", "descripcion": "Enlace para los invitados", "color": "verde"})",
                      R"({"texto": "https://sala.ejemplo.com/sesion/", "descripcion": "Sesión remota", "color": "azul"})"};
        InterfazMcp* vmp = &vm_;
        t.run = [vmp](const json& a, Done done) {
            const std::string texto = a.value("texto", std::string());
            if (texto.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "falta `texto`")));
            if (texto.size() > 2000) return done(ToolResult::error(ba::i18n::traducir("mcp", "demasiado largo para un QR legible (más de 2000 caracteres)")));
            std::string color = a.value("color", std::string("verde"));
            for (auto& c : color) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            emit vmp->mostrarQr(QString::fromStdString(texto),
                                QString::fromStdString(a.value("descripcion", a.value("titulo", std::string()))),
                                QString::fromStdString(a.value("mensaje", std::string())), QString::fromStdString(color));
            done(ToolResult::ok(ba::i18n::llenar(
                ba::i18n::traducir("mcp", "Listo: el operador ve el QR %1 con el botón para copiar."), {color})));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "qr_generar";
        t.title = ba::i18n::traducir("mcp", "Generar un código (sin guardarlo)");
        t.category = "qr";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Arma el codigo y devuelve QUE DICE y su SVG, sin tocar la biblioteca ni lo que el "
                        "operador este diseñando. Para guardarlo: qr_guardar. Para dejarlo en un archivo: "
                        "qr_exportar.");
        t.details = QT_TRANSLATE_NOOP("mcp", "El estilo es opcional: sin el sale negro, cuadrado y sin adornos, que es lo que "
                    "siempre se lee.\n\n"
                    "OJO CON EL ESTILO: un icono al centro tapa modulos, asi que sube la correccion de "
                    "errores solo. Y no hay ojos circulares porque NO SE LEEN (se midio: un ojo mas "
                    "redondo que `redondeados` deja de escanear).");
        t.inputSchema = {
            {"type", "object"},
            {"required", {"tipo"}},
            {"properties",
             {{"tipo", esquemaTipo},
              {"datos", {{"type", "object"}, {"description", QT_TRANSLATE_NOOP("mcp", "los campos del tipo (qr_listar)")}}},
              {"estilo", {{"type", "object"}, {"properties", esquemaEstilo()}}}}}};
        t.examples = {
            R"({"tipo": "wifi", "datos": {"red": "Estudio", "clave": "…"}, "estilo": {"icono": "wifi", "primario": "#1d4ed8"}})"};
        t.run = [q](const json& a, Done done) {
            const QString tipo = QString::fromStdString(a["tipo"].get<std::string>());
            const QVariantMap datos = aMapa(a.value("datos", json::object()));
            const QString texto = q->contenidoDe(tipo, datos);
            if (texto.isEmpty()) {
                done(ToolResult::error(ba::i18n::traducir(
                    "mcp", "No pude armar el contenido: ¿es un tipo que existe y estan sus campos? "
                           "(qr_listar los da). Los del aparato necesitan el servidor corriendo.")));
                return;
            }
            const QString s = q->svgSuelto(tipo, datos, aMapa(a.value("estilo", json::object())));
            if (s.isEmpty()) {
                done(ToolResult::error(ba::i18n::traducir("mcp", "El texto no entra en un codigo QR: acortalo o baja la correccion.")));
                return;
            }
            done(ToolResult().data(
                json{{"dice", texto.toStdString()}, {"svg", s.toStdString()}, {"bytes", s.size()}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "qr_guardar";
        t.title = ba::i18n::traducir("mcp", "Guardar un código en la biblioteca");
        t.category = "qr";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Lo deja guardado para usarlo despues. `ambito`: \"global\" (del aparato, sirve "
                        "para todos los eventos) o \"evento\" (viaja con este). Con `id` de uno que ya "
                        "existe, lo reemplaza.");
        t.inputSchema = {
            {"type", "object"},
            {"required", {"nombre", "tipo"}},
            {"properties",
             {{"nombre", {{"type", "string"}, {"minLength", 1}}},
              {"tipo", esquemaTipo},
              {"ambito", {{"type", "string"}, {"enum", {"global", "evento"}}, {"default", "global"}}},
              {"datos", {{"type", "object"}}},
              {"estilo", {{"type", "object"}, {"properties", esquemaEstilo()}}},
              {"id", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "para reemplazar uno que ya existe")}}}}}};
        t.run = [q](const json& a, Done done) {
            // Directo a la biblioteca, no por el editor: el operador puede tener
            // un código a medio diseñar y eso no se pisa. La lista se entera sola
            // (bibliotecaCambio) y, si ese código está abierto sin cambios, se recarga.
            QVariantMap datos;
            const json jd = a.value("datos", json::object());
            for (const auto& [k, v] : jd.items())
                if (v.is_string()) datos[QString::fromStdString(k)] = QString::fromStdString(v.get<std::string>());
            const QString tipo = QString::fromStdString(a["tipo"].get<std::string>());
            QString id;
            const QString err = q->guardarCodigo(QString::fromStdString(a.value("ambito", "global")),
                                                 QString::fromStdString(a.value("id", std::string())),
                                                 QString::fromStdString(a["nombre"].get<std::string>()), tipo, datos,
                                                 aMapa(a.value("estilo", json::object())), &id);
            if (!err.isEmpty()) {
                done(ToolResult::error(err.toStdString()));
                return;
            }
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Guardado como «%1»."),
                                                 {a["nombre"].get<std::string>()}))
                     .data(json{{"id", id.toStdString()}, {"dice", q->paraProyectar(id).value("texto").toString().toStdString()}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "qr_borrar";
        t.title = ba::i18n::traducir("mcp", "Borrar un código guardado");
        t.category = "qr";
        t.clase = Clase::Escritura;
        t.destructive = true;
        t.description = QT_TRANSLATE_NOOP("mcp", "Lo saca de la biblioteca. No toca lo que ya se haya exportado ni lo que este en "
                        "una pantalla.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"id"}},
                         {"properties",
                          {{"id", {{"type", "string"}}},
                           {"ambito", {{"type", "string"}, {"enum", {"global", "evento"}}}}}}};
        t.run = [q](const json& a, Done done) {
            if (a.contains("ambito")) q->setAmbito(QString::fromStdString(a["ambito"].get<std::string>()));
            const QString err = errorDe([&] { q->borrar(QString::fromStdString(a["id"].get<std::string>())); });
            done(err.isEmpty() ? ToolResult::ok(ba::i18n::traducir("mcp", "Borrado.")) : ToolResult::error(err.toStdString()));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "qr_exportar";
        t.title = ba::i18n::traducir("mcp", "Dejar un código en un archivo");
        t.category = "qr";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Escribe el codigo en Exportado/, como PNG (para pegar en algo) o SVG (para "
                        "imprimir a cualquier tamaño sin que se vea borroso). Con `id` exporta uno "
                        "guardado; si no, se arma con `tipo`/`datos`/`estilo` como en qr_generar.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"id", {{"type", "string"}}},
              {"tipo", esquemaTipo},
              {"datos", {{"type", "object"}}},
              {"estilo", {{"type", "object"}, {"properties", esquemaEstilo()}}},
              {"nombre", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "el del archivo")}}},
              {"formato", {{"type", "string"}, {"enum", {"png", "svg"}}, {"default", "png"}}},
              {"px", {{"type", "integer"}, {"minimum", 64}, {"maximum", 4096}, {"default", 1024}}}}}};
        t.run = [q](const json& a, Done done) {
            QString s;
            QString nombre = QString::fromStdString(a.value("nombre", ""));
            if (a.contains("id")) {
                s = q->svgDe(QString::fromStdString(a["id"].get<std::string>()));
                if (nombre.isEmpty())
                    for (const QVariant& v : q->todos())
                        if (v.toMap().value("id").toString() == QString::fromStdString(a["id"]))
                            nombre = v.toMap().value("nombre").toString();
            } else if (a.contains("tipo")) {
                s = q->svgSuelto(QString::fromStdString(a["tipo"].get<std::string>()),
                                 aMapa(a.value("datos", json::object())),
                                 aMapa(a.value("estilo", json::object())));
            } else {
                done(ToolResult::error(ba::i18n::traducir("mcp", "Falta `id` (uno guardado) o `tipo` (para armar uno nuevo).")));
                return;
            }
            if (s.isEmpty()) {
                done(ToolResult::error(ba::i18n::traducir("mcp", "No pude generar ese codigo.")));
                return;
            }
            const QString ruta = q->escribir(s, nombre, QString::fromStdString(a.value("formato", "png")),
                                             a.value("px", 1024));
            if (ruta.isEmpty()) {
                done(ToolResult::error(ba::i18n::traducir("mcp", "No pude escribir el archivo.")));
                return;
            }
            done(
                ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Guardado en %1"), {ruta.toStdString()}))
                    .data(json{{"ruta", ruta.toStdString()}}));
        };
        core_.addTool(std::move(t));
    }
    // --- Los enlaces del aparato (la página Enlaces, por el mismo modelo) -----------
    {
        Tool t;
        t.name = "enlaces_listar";
        t.title = ba::i18n::traducir("mcp", "Todos los enlaces del aparato, con su estado");
        t.category = "qr";
        t.clase = Clase::Lectura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Cada servicio web del aparato en una lista: invitados, tablero, público, teleprompter, rótulos, "
            "corrección, botonera, Companion, sesión remota, presidencia, web del evento, televisores, túnel y "
            "consola. De cada uno: `led` (ok, aviso, apagado, error) y `estado` en palabras, si se puede "
            "prender o apagar (`activable`, `activo`), el enlace de la red local (`local`) y el de afuera "
            "(`remoto`, solo con el túnel andando). Los que son por persona (`porPersona`) no traen enlace: "
            "se dan en su página (`pagina`). Para pasarle uno al operador, `qr_mostrar` con ese enlace. Los que "
            "piden aprobación por aparato (`aprueba`: botonera, control, satellite, invitados) traen cuántos "
            "esperan (`pendientes`) y quiénes (`solicitudes`): solo para informar; los aprueba el operador en "
            "Servicios (el control web, también con control_web_resolver, que pide su aprobación).");
        t.inputSchema = {{"type", "object"}, {"properties", json::object()}};
        InterfazMcp* vmp = &vm_;
        t.run = [vmp](const json&, Done done) {
            EnlacesViewModel* e = vmp->enlacesVm();
            if (e == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "no disponible")));
            const QJsonDocument d = QJsonDocument::fromVariant(QVariantMap{{"servicios", e->servicios()},
                                                                           {"hay_tunel", e->hayTunel()},
                                                                           {"direccion_fija", e->direccionFija()},
                                                                           {"aviso_tunel", e->avisoTunel()}});
            done(ToolResult().data(json::parse(d.toJson(QJsonDocument::Compact).toStdString(), nullptr, false)));
        };
        core_.addTool(std::move(t));
    }
    // --- Las direcciones de los servicios (sala/Direcciones: la única fuente) --------
    {
        Tool t;
        t.name = "direcciones";
        t.title = ba::i18n::traducir("mcp", "Las direcciones de los servicios (red local y afuera)");
        t.category = "qr";
        t.clase = Clase::Lectura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "De dónde sale TODO enlace: lo calcula la conferencia con lo que sabe (dónde escucha, la IP de la máquina, si el "
            "túnel está listo). `local`: la IP de la red y el puerto de la conferencia; `remoto`: el túnel (o null). Por "
            "servicio (invitados, sesion, presidencia, botonera, control, prompter, rotulos, correccion, tablero, "
            "publico, pantalla, companion, evento): `local` (la de la red; nunca 127.0.0.1), `remoto` (por el túnel) "
            "y, si falta alguno, `motivo_local`/`motivo_remoto`. Para los de la sala, pasá el local; el remoto es "
            "para quien está afuera. Los enlaces con clave (tablero, prompter, rótulos…) dalos con su herramienta.");
        t.inputSchema = {{"type", "object"}, {"properties", json::object()}};
        InterfazMcp* vmp = &vm_;
        t.run = [vmp](const json&, Done done) { done(ToolResult().data(vmp->direcciones().catalogo())); };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "enlace_activar";
        t.title = ba::i18n::traducir("mcp", "Prender o apagar un servicio web");
        t.category = "qr";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Prende o apaga un servicio de `enlaces_listar` que sea `activable`: `invitados` (abre o cierra la "
            "conferencia con llave), `companion` (la API HTTP de la botonera), `satellite` "
            "(Companion Satellite) o `tunel` (la salida a internet: reinicia la conferencia, los invitados se "
            "reconectan). Es el interruptor de la lista de servicios; para ajustar uno con sus opciones: la "
            "conferencia con room_set (lobby, cupo, `locked`) y el túnel con acceso_remoto_configurar.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"id", "activo"}},
                         {"properties",
                          {{"id", {{"type", "string"}, {"enum", {"invitados", "companion", "satellite", "tunel"}}}},
                           {"activo", {{"type", "boolean"}}}}}};
        t.examples = {R"({"id": "invitados", "activo": false})"};
        InterfazMcp* vmp = &vm_;
        t.run = [vmp](const json& a, Done done) {
            EnlacesViewModel* e = vmp->enlacesVm();
            if (e == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "no disponible")));
            // Como acceso_remoto_*: con el evento corriendo, el túnel (reinicia la sala) no lo toca el asistente.
            if (a.value("id", std::string()) == "tunel")
                if (vmp->alAire())
                    return done(ToolResult::error(ba::i18n::traducir("mcp", "Se está transmitiendo o grabando: el túnel no se toca hasta que termine "
                                                  "(reinicia la conferencia). Si hace falta, lo hace el operador desde la app.")));
            const QString err = errorDe([&] { e->activar(QString::fromStdString(a.value("id", std::string())), a.value("activo", false)); });
            if (!err.isEmpty()) return done(ToolResult::error(err.toStdString()));
            done(ToolResult::ok(a.value("activo", false) ? ba::i18n::traducir("mcp", "Prendido.")
                                                         : ba::i18n::traducir("mcp", "Apagado.")));
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
