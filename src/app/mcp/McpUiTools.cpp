// ============================================================================
// src/app/mcp/McpUiTools.cpp — Interfaz (paginas, avisos, dashboard, ventanas
// de salida) y sistema (videos disponibles, registros, salud, salir)
// ============================================================================

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QVariant>

#include <algorithm>
#include <map>
#include <deque>

#include "arranque/RuntimeConfig.hpp"
#include "platform/Paths.hpp"
#include "mcp/McpService.hpp"
#include "ui/VideoViewModel.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "i18n/I18nTexto.hpp"
#include "pantallas/Catalogo.hpp"
#include "pantallas/Monitores.hpp"
#include "pantallas/Ventanas.hpp"
#include "ui/DashboardModel.hpp"
#include "ui/FrameService.hpp"
#include "ui/MultiviewViewModel.hpp"
#include "ui/RielConfig.hpp"
#include "mcp/InterfazMcp.hpp"
#include "ui/EscritorioViewModel.hpp"
#include "ui/SystemViewModel.hpp"

namespace ba::app::mcp {
namespace {

/// Los ids de las paginas, para el `enum` del esquema. Salen del catalogo
/// (ui/RielConfig.hpp), que es el unico lugar donde estan declaradas: una
/// pagina nueva aparece aca sin tocar nada.
json idsDePaginas() {
    json out = json::array();
    for (const QString& id : RielConfig::idsDePaginas())
        out.push_back(id.toStdString());
    return out;
}

/// El indice de pagina de un id, o -1.
int paginaDeId(InterfazMcp& vm, const std::string& id) {
    auto* riel = static_cast<RielConfig*>(vm.riel());
    return riel == nullptr ? -1 : riel->paginaDeId(QString::fromStdString(id));
}

} // namespace

void McpService::registerUiTools() {
    core_.addCategory(
        "interfaz", ba::i18n::traducir("mcp", "Interfaz de la app"),
        ba::i18n::traducir("mcp", "Navegar páginas, avisos en pantalla, tarjetas del dashboard, fondo y ventanas de salida "
        "(multiview en otro monitor)."));
    core_.addCategory("sistema", ba::i18n::traducir("mcp", "Sistema"), ba::i18n::traducir("mcp", "Videos disponibles, registros, salud, salir."));
    InterfazMcp& vm = vm_;
    auto* self = this;
    auto* dash = static_cast<DashboardModel*>(vm.dashboard());
    // Las ventanas sueltas (pantallas/Ventanas.hpp): video, páginas y paneles.
    VentanasModel* windows = vm.ventanasModelo();
    MonitoresModel* monitores = vm.monitoresModelo();

    {
        Tool t;
        t.name = "multiview";
        t.destructivaSi = "borrar"; // borrar=true borra
        t.title = ba::i18n::traducir("mcp", "Multiview: ver y armar las multivistas (y sacarlas a una ventana)");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Las multivistas (pestañas de la página Multiview): varias fuentes en un muro con separación de color y "
            "borde por cuadro. Sin argumentos devuelve todas y cuál está elegida, y qué fuentes se pueden poner. "
            "`vista` (id o nombre) elige con cuál trabajar (si no, la elegida); `nueva` crea una con ese nombre (con "
            "`copiar`: copia de la elegida); `renombrar` y `borrar` (siempre queda una). Lo demás cambia SOLO lo que "
            "mandes en esa vista (se guarda y lo siguen sus ventanas en vivo). `ventana`: true abre una ventana de "
            "salida con esa vista: en `monitor` (id, número de orden o nombre de `monitores`) y, con "
            "`pantalla_completa`, ocupándolo entero. "
            "`todas_en_ventanas`: una ventana por multivista, una por monitor (los que no son el principal) en pantalla "
            "completa; `cerrar_ventanas`: las cierra. La respuesta trae `ventana` de cada multivista (\"salida:<n>\"): "
            "para acomodarlas como quieras (zona, tamaño exacto, maximizada, otro monitor) usá ventana_mover con ese id. "
            "Fuentes: \"program\", \"armada\", \"guest:N\", \"share:N\", \"entrada:<nombre>\".");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"vista", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "id o nombre de la multivista")}}},
              {"nueva", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "nombre de una multivista nueva (queda elegida)")}}},
              {"copiar", {{"type", "boolean"}, {"default", false}}},
              {"renombrar", {{"type", "string"}}},
              {"borrar", {{"type", "boolean"}, {"default", false}}},
              {"restablecer", {{"type", "boolean"}, {"default", false}, {"description", QT_TRANSLATE_NOOP("mcp", "vuelve la multivista elegida a la de fábrica (con su nombre)")}}},
              {"fuentes", {{"type", "array"}, {"items", {{"type", "string"}}}, {"description", QT_TRANSLATE_NOOP("mcp", "en orden")}}},
              {"distribucion", {{"type", "string"}, {"enum", {"control", "grid", "focus", "pip", "row"}}}},
              {"separacion", {{"type", "integer"}, {"description", QT_TRANSLATE_NOOP("mcp", "px (a 1920 de ancho), 0-60")}}},
              {"fondo", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "color de la separación (#rrggbb)")}}},
              {"borde", {{"type", "integer"}, {"description", QT_TRANSLATE_NOOP("mcp", "px por cuadro (a 1920 de ancho), 0-20")}}},
              {"colorBorde", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "#rrggbb")}}},
              {"nombres", {{"type", "boolean"}}},
              {"tamNombres", {{"type", "integer"}}},
              {"tally", {{"type", "boolean"}}},
              {"grosorTally", {{"type", "integer"}, {"description", QT_TRANSLATE_NOOP("mcp", "px (a 1920 de ancho), 1-12; de fábrica 2")}}},
              {"vumetros", {{"type", "boolean"}}},
              {"ventana", {{"type", "boolean"}, {"default", false}}},
              {"monitor", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "con ventana: id, numero de orden o nombre del monitor (ver `monitores`)")}}},
              {"pantalla_completa", {{"type", "boolean"}, {"default", false}}},
              {"todas_en_ventanas", {{"type", "boolean"}, {"default", false}}},
              {"cerrar_ventanas", {{"type", "boolean"}, {"default", false}}}}}};
        t.examples = {R"({"todas_en_ventanas": true})",
                      R"({"vista": "Invitados", "ventana": true, "monitor": "2", "pantalla_completa": true})",
                      R"({"nueva": "Cámaras", "fuentes": ["entrada:Cámara 1", "entrada:Cámara 2"], "distribucion": "grid", "ventana": true})",
                      R"({"vista": "Control", "separacion": 10, "fondo": "#000000", "borde": 3, "colorBorde": "#ffffff"})"};
        t.run = [&vm, windows](const json& a, Done done) {
            if (a.value("restablecer", false)) {
                vm.multivistas().restablecer();
                return done(ToolResult::ok(ba::i18n::traducir("mcp", "La multivista elegida volvió a la de fábrica.")));
            }
            QString id = vm.multivistas().actual();
            if (a.contains("vista")) {
                const QString q = QString::fromStdString(a.value("vista", std::string()));
                QString hallado;
                for (const QVariant& v : vm.multivistas().lista()) {
                    const QVariantMap m = v.toMap();
                    if (m.value("id").toString() == q || m.value("nombre").toString().compare(q, Qt::CaseInsensitive) == 0)
                        hallado = m.value("id").toString();
                }
                if (hallado.isEmpty())
                    return done(ToolResult::error(
                        ba::i18n::llenar(ba::i18n::traducir("mcp", "no hay una multivista «%1»"), {q.toStdString()})));
                id = hallado;
                vm.multivistas().setActual(id);
            }
            if (a.contains("nueva")) id = vm.multivistas().nueva(QString::fromStdString(a.value("nueva", std::string())), a.value("copiar", false));
            if (a.value("borrar", false)) {
                if (!vm.multivistas().borrar(id)) return done(ToolResult::error(ba::i18n::traducir("mcp", "es la única multivista: siempre queda una")));
                id = vm.multivistas().actual();
            }
            if (a.contains("renombrar")) vm.multivistas().renombrar(id, QString::fromStdString(a.value("renombrar", std::string())));
            QVariantMap cambios;
            for (const char* k : {"fuentes", "distribucion", "separacion", "fondo", "borde", "colorBorde", "nombres",
                                  "tamNombres", "tally", "vumetros", "grosorTally"})
                if (a.contains(k)) cambios[k] = jsonToQv(a[k]);
            if (!cambios.isEmpty()) vm.multivistas().cambiarDe(id, cambios);
            if (a.value("cerrar_ventanas", false)) vm.multivistas().cerrarVentanas();
            if (a.value("todas_en_ventanas", false)) vm.multivistas().abrirTodas();
            else if (a.value("ventana", false))
                vm.multivistas().abrirEnVentana(id, QString::fromStdString(a.value("monitor", std::string())),
                                           a.value("pantalla_completa", false));
            json disp = json::array();
            for (const QString& k : static_cast<FrameService*>(vm.frames())->keys()) disp.push_back(k.toStdString());
            if (auto* vg = vm.videoVista()) // las entradas, de la foto del motor
                for (const QString& e : vg->entradas()) disp.push_back("entrada:" + e.toStdString());
            // La ventana de cada multivista (para ventana_mover).
            json vistas = qvToJson(vm.multivistas().lista());
            for (auto& v : vistas) {
                v["ventana"] = nullptr;
                if (windows != nullptr)
                    if (const int w = windows->ventanaDe("multiview:" + QString::fromStdString(v.value("id", std::string())));
                        w > 0)
                        v["ventana"] = "salida:" + std::to_string(w);
            }
            done(ToolResult().data({{"elegida", vm.multivistas().actual().toStdString()},
                                    {"multivistas", vistas},
                                    {"monitores", qvToJson(vm.escritorio().monitores())},
                                    {"fuentes_disponibles", disp}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ui_show_page";
        t.title = ba::i18n::traducir("mcp", "Mostrar una página");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "Cambia la pagina que ve el operador. Las que hay salen del catalogo de la "
                        "interfaz (ver el enum de `page`): si se agrega una pagina nueva al programa, "
                        "aparece aca sola.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"page", {{"type", "string"}, {"enum", idsDePaginas()}}},
              {"seccion",
               {{"type", "string"},
                {"description", QT_TRANSLATE_NOOP("mcp", "Con page=configuracion: a que seccion ir (el nombre tal cual lo "
                                "muestra la lista, p. ej. \"Video\", \"Red de la conferencia\", "
                                "\"Apariencia\"). Con page=camaras: \"recinto\" (la grilla de bancas) "
                                "o el nombre de una entrada. Con page=audio: \"estudio\" (todo el audio, "
                                "cada fuente con su cadena), \"racks\", \"matriz\", \"mesa\" (automixer) o el "
                                "nombre de una fuente (abre su rack). Con page=video: \"<entrada>[/<tarjeta>]\". Con "
                                "page=historico: \"<evento>[/<pestaña>]\" (resumen, tiempo, grabaciones, config, "
                                "archivos). Con page=asamblea: conferencia[/sala|unidades|votacion|conexion|avanzado], "
                                "recinto, orden, informes, votacion, conexiones o debate. Con page=personas: \"libreta\" o \"registro\" (los tótems de registro). Con page=latencias: \"mapa\" (los tiempos de cada "
                                "entrada a cada salida) o \"sincronia\" (la latencia del estudio, quién la marca, la clase "
                                "de cada entrada, reloj y red: la vista única de sincronización). Con page=pruebas: \"sala\", "
                                "\"capacidad\", \"asamblea\", \"enlace\" o \"historial\". Sin esto queda la que estaba.")}}}}},
            {"required", {"page"}}};
        t.run = [self, &vm](const json& a, Done done) {
            QQuickWindow* w = self->mainWindow_ ? self->mainWindow_() : nullptr;
            if (w == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            const int pagina = paginaDeId(vm, a["page"].get<std::string>());
            if (pagina < 0)
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No conozco la pagina \"%1\"."),
                                                               {a["page"].get<std::string>()})));
            w->setProperty("page", pagina);
            // Llevarlo a la seccion ANTES de mostrar la pagina haria que se
            // vea un salto; despues, no se nota.
            if (a.contains("seccion") && a["seccion"].is_string()) {
                const QString s = QString::fromStdString(a["seccion"].get<std::string>());
                if (a["page"] == "configuracion") vm.setSeccionConfig(s);
                else emit vm.mostrarSeccion(QString::fromStdString(a["page"].get<std::string>()), s);
            }
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Pagina: %1"), {a["page"].get<std::string>()})));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ui_ir";
        t.title = ba::i18n::traducir("mcp", "Ir a una pantalla de la interfaz por pasos");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "En las versiones con interfaz por pasos (clases, iglesias, deportes…), lleva la ventana al "
                        "inicio, a la pantalla de trabajo o a un paso de la preparacion. Tambien cambia el tema y abre "
                        "una de sus ventanas. Para mirarlo, capture_ui.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"donde",
                            {{"type", "string"},
                             {"description", QT_TRANSLATE_NOOP("mcp", "`inicio`, `trabajo`, `preparar` o el numero del paso, desde 1. Con uno que "
                                             "no existe, contesta cuales hay.")}}},
                           {"tema", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "El tema de colores, por su id. Con uno que no existe, contesta cuales hay.")}}},
                           {"abrir",
                            {{"type", "string"},
                             {"enum", {"vivo", "avanzado", "qr_invitados", "anotar", "asistente", "salir", "cerrar"}},
                             {"description", QT_TRANSLATE_NOOP("mcp", "Una ventana de esa pantalla, sin apretar nada adentro: `vivo` (Salir en vivo), `avanzado` (el menu, en "
                                             "la preparacion), `qr_invitados` (donde estan los invitados), `anotar` (donde esta el padron), "
                                             "`asistente` (sus opciones, en el inicio), `salir` (la pregunta al cerrar). `cerrar` las cierra.")}}}}}};
        t.run = [self, &vm](const json& a, Done done) {
            QQuickWindow* w = self->mainWindow_ ? self->mainWindow_() : nullptr;
            if (w == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            if (w->metaObject()->indexOfMethod("irA(QVariant)") < 0)
                return done(ToolResult::error(ba::i18n::traducir("mcp", "Esta version no tiene la interfaz por pasos: usa `ui_show_page`.")));
            // Cada función contesta "" o lo que hay para elegir.
            const auto pedir = [w, &a](const char* funcion, const char* campo) -> QString {
                const std::string que = a.value(campo, std::string());
                QVariant hay;
                if (!que.empty()) QMetaObject::invokeMethod(w, funcion, Q_RETURN_ARG(QVariant, hay), Q_ARG(QVariant, QString::fromStdString(que)));
                return hay.toString();
            };
            const std::string donde = a.value("donde", std::string()), tema = a.value("tema", std::string()), abrir = a.value("abrir", std::string());
            if (const QString hay = pedir("irA", "donde"); !hay.isEmpty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No hay una pantalla \"%1\". Las que hay: %2"),
                                                               {donde, hay.toStdString()})));
            if (const QString hay = pedir("ponerTema", "tema"); !hay.isEmpty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No hay un tema \"%1\". Los que hay: %2"),
                                                               {tema, hay.toStdString()})));
            if (!abrir.empty()) emit vm.abrirPanel("ventana", QString::fromStdString(abrir));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Listo. Miralo con capture_ui.")));
        };
        core_.addTool(std::move(t));
    }
    {
        // Los paneles y diálogos que se abren con un botón: sin esto no había
        // forma de mostrarlos (ni de verlos con capture_ui) sin tocar la pantalla.
        static const std::map<std::string, std::vector<std::string>> kPaneles{
            {"video", {"superresolucion", "entrada_virtual", "catalogo"}}, {"escenas", {"efectos"}},
            {"historico", {"registro"}},
            {"youtube", {"nuevo_evento"}},
            {"salidas", {"destino"}},
            {"guion", {"guion", "padron", "publico", "orden", "web", "documentos", "eventos"}}};
        Tool t;
        t.name = "ui_abrir_panel";
        t.title = ba::i18n::traducir("mcp", "Abrir un panel o diálogo de una página");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "Muestra la página `page` y abre su panel `panel` (el mismo que abre su botón), o lo "
                        "cierra con panel=\"cerrar\". Paneles: video → superresolucion (redes, placa, modelos, "
                        "entrenar), entrada_virtual, catalogo (módulos de GStreamer); escenas → efectos (con "
                        "`fuente`: la elige en el editor de la escena que se edita y muestra su transparencia, borde "
                        "difuso y sombra); historico → registro (qué se anota en cada evento, disco y retención); youtube → nuevo_evento; salidas → destino (servidor y clave); guion → las pestañas de la página del evento (guion, padron, publico, orden, web, documentos, eventos). Para mirarlo, capture_ui.");
        json enumPaginas = json::array();
        for (const auto& [p, l] : kPaneles) enumPaginas.push_back(p);
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"page", {{"type", "string"}, {"enum", enumPaginas}}},
                           {"panel", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "uno de los de esa página, o \"cerrar\"")}}},
                           {"fuente", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "escenas → efectos: la fuente a elegir")}}}}},
                         {"required", {"page", "panel"}}};
        t.examples = {R"({"page": "video", "panel": "superresolucion"})", R"({"page": "video", "panel": "cerrar"})",
                      R"({"page": "escenas", "panel": "efectos", "fuente": "Zócalo"})"};
        t.run = [self, &vm](const json& a, Done done) {
            QQuickWindow* w = self->mainWindow_ ? self->mainWindow_() : nullptr;
            if (w == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            const std::string pag = a.value("page", std::string()), panel = a.value("panel", std::string());
            const auto it = kPaneles.find(pag);
            if (it == kPaneles.end()) return done(ToolResult::error(ba::i18n::traducir("mcp", "Esa página no tiene paneles para abrir por acá.")));
            if (panel != "cerrar" && std::find(it->second.begin(), it->second.end(), panel) == it->second.end()) {
                std::string l;
                for (const auto& x : it->second) l += (l.empty() ? "" : ", ") + x;
                return done(ToolResult::error(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "«%1» no es un panel de %2: %3 o cerrar."), {panel, pag, l})));
            }
            const int pagina = paginaDeId(vm, pag);
            if (pagina < 0)
                return done(
                    ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No conozco la pagina \"%1\"."), {pag})));
            std::string pedido = panel;
            if (pag == "escenas" && panel == "efectos") {
                const std::string f = a.value("fuente", std::string());
                if (f.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "escenas → efectos: falta `fuente` (escena_fuentes_ver las muestra).")));
                pedido = "efectos:" + f;
            }
            w->setProperty("page", pagina);
            emit vm.abrirPanel(QString::fromStdString(pag), QString::fromStdString(pedido));
            done(ToolResult::ok(panel == "cerrar"
                                    ? ba::i18n::llenar(ba::i18n::traducir("mcp", "Paneles de %1 cerrados."), {pag})
                                    : ba::i18n::llenar(ba::i18n::traducir("mcp", "Abierto: %1 → %2"), {pag, panel})));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ui_page_window";
        t.title = ba::i18n::traducir("mcp", "Sacar una página a su ventana");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "Abre una pagina en su PROPIA ventana, para mandarla a otro monitor.");
        t.details =
            QT_TRANSLATE_NOOP("mcp", "No la saca de la ventana principal: abre otra vista de lo mismo. Las dos se mantienen "
            "sincronizadas solas (todas las paginas leen su estado del mismo lugar), asi que el operador "
            "puede tener el guion en un monitor y las escenas en el otro.\n\n"
            "El operador hace lo mismo con clic derecho en el icono del riel. Si esa pagina ya esta "
            "afuera, no se abre otra igual.\n\n"
            "Cerrar la ventana no pierde nada: la pagina sigue en la ventana principal.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"page", {{"type", "string"}, {"enum", idsDePaginas()}}},
              {"seccion",
               {{"type", "string"},
                {"description", QT_TRANSLATE_NOOP("mcp", "Solo con page=configuracion: a que seccion ir (el nombre tal cual lo "
                                "muestra la lista, p. ej. \"Video\", \"Red de la conferencia\", "
                                "\"Apariencia\"). Sin esto queda la que estaba.")}}},
              {"cerrar", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "true: cierra su ventana (vuelve a la principal)")}}}}},
            {"required", {"page"}}};
        t.run = [self, &vm](const json& a, Done done) {
            QQuickWindow* w = self->mainWindow_ ? self->mainWindow_() : nullptr;
            if (w == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            const int idx = paginaDeId(vm, a["page"].get<std::string>());
            if (idx < 0)
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No conozco la pagina \"%1\"."),
                                                               {a["page"].get<std::string>()})));
            auto* riel = static_cast<RielConfig*>(vm.riel());
            const QString titulo = riel->tituloDePagina(idx);
            // `cerrar`: la ventana se cierra y la página queda en la principal (el Asistente
            // vuelve a mostrar su terminal ahí).
            if (a.value("cerrar", false)) {
                QMetaObject::invokeMethod(w, "traerPagina", Q_ARG(QVariant, QString::fromStdString(a["page"].get<std::string>())));
                return done(ToolResult::ok(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "\"%1\" vuelve a la ventana principal."), {titulo.toStdString()})));
            }
            QMetaObject::invokeMethod(w, "sacarAVentana", Q_ARG(QVariant, idx), Q_ARG(QVariant, titulo));
            if (a["page"] == "configuracion" && a.contains("seccion") && a["seccion"].is_string())
                vm.setSeccionConfig(QString::fromStdString(a["seccion"].get<std::string>()));
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "\"%1\" abierta en su propia ventana."),
                                                 {titulo.toStdString()})));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ui_panel_window";
        t.title = ba::i18n::traducir("mcp", "Sacar un panel a su ventana");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Abre el padron, la cola de preguntas, la urna, el carrusel o el control PTZ de una camara en su "
            "PROPIA ventana, para mandarla a otro monitor.");
        t.details =
            QT_TRANSLATE_NOOP("mcp", "MAS FINO QUE `ui_page_window`, que saca una pagina entera. En un evento esa es la "
            "diferencia entre tener «Publico» en el segundo monitor y tener la cola de preguntas en "
            "uno y la urna en otro: cuando hay alguien moderando y alguien conduciendo, cada uno "
            "mira lo suyo.\n\n"
            "Los tres:\n"
            "- `padron`: quienes vienen y quienes llegaron. Es el que va en el mostrador de la "
            "entrada.\n"
            "- `preguntas`: la cola del publico, para moderarla.\n"
            "- `votacion`: la urna, para abrirla y cerrarla en vivo.\n"
            "- `carrusel`: el control del carrusel.\n"
            "- `mezclador`: el Mezclador (lo que sale de cada entrada, las salidas con el loudness "
            "y la matriz desplegable). Lo que muestra lo lee `mezclador_estado`.\n"
            "- `ptz`: el control PTZ de la camara `entrada`, con su imagen en vivo para apuntar "
            "con el mouse (clic: centrar; cuadro: encuadrar). Uno por camara: `ba:panel:ptz:<entrada>`.\n\n"
            "No saca nada de la ventana principal: abre otra vista de lo mismo, y las dos se "
            "mantienen sincronizadas solas. Cerrarla no pierde nada.\n\n"
            "Despues se la manda al monitor que corresponda con `ventana_mover`: la ventana se llama "
            "`ba:panel:<id>` y `ventana_listar` la muestra. Si ese panel ya esta afuera, no se abre "
            "otro igual.\n\n"
            "El operador hace lo mismo con el boton ⧉ del panel.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"panel",
               {{"type", "string"}, {"enum", {"padron", "preguntas", "votacion", "carrusel", "mezclador", "ptz"}}}},
              {"entrada", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Con panel=ptz: la entrada de video.")}}},
              {"cosa",
               {{"type", "string"},
                {"description", QT_TRANSLATE_NOOP("mcp", "En vez de `panel`: CUALQUIER cosa de catalogo_listar que vaya a un monitor "
                                "(una tarjeta del tablero «tarjeta:aire», una pagina «pagina:guion», el "
                                "programa, una escena, una multiview...).")}}}}}};
        t.examples = {R"({"panel": "preguntas"})", R"({"panel": "ptz", "entrada": "Cámara 1"})",
                      R"({"cosa": "tarjeta:aire"})"};
        t.run = [self, &vm, windows](const json& a, Done done) {
            QQuickWindow* w = self->mainWindow_ ? self->mainWindow_() : nullptr;
            if (w == nullptr || windows == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            // Todo es una cosa del catálogo: el panel de siempre o cualquier otra.
            std::string id = a.value("cosa", a.value("panel", std::string()));
            if (id.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "Falta `panel` o `cosa` (catalogo_listar).")));
            if (id == "ptz") {
                const std::string entrada = a.value("entrada", std::string());
                if (entrada.empty())
                    return done(ToolResult::error(ba::i18n::traducir("mcp", "Falta `entrada`: la camara (ver ptz_camaras).")));
                id = "ptz:" + entrada;
            }
            CatalogoVisible* cat = vm.catalogoVisible();
            const CatalogoVisible::Cosa* cosa = cat ? cat->buscar(QString::fromStdString(id)) : nullptr;
            if (cosa == nullptr || cosa->dibujo.isEmpty())
                return done(ToolResult::error(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "\"%1\" no es algo que se pueda abrir en una ventana: "
                                              "catalogo_listar {\"donde\": \"monitor\"} dice que hay."),
                    {id})));
            const std::string titulo = cosa->titulo.toStdString();
            // Por el modelo de las ventanas (el mismo que usa el boton ⧉): se recuerda.
            QString err;
            const int vid = windows->abrirCon({QString::fromStdString(id)}, {}, &err);
            if (vid == 0) return done(ToolResult::error(err.toStdString()));
            const std::string modo = cosa->dibujo.value("modo").toString().toStdString();
            const std::string nombre = modo == "pagina" ? "ba:pagina:" + id.substr(7)
                                       : modo == "panel" ? "ba:panel:" + cosa->dibujo.value("panel").toString().toStdString()
                                                         : "ba:salida:" + std::to_string(vid);
            done(ToolResult::ok(ba::i18n::llenar(
                ba::i18n::traducir("mcp", "\"%1\" abierto en su propia ventana (%2), que se recuerda al reiniciar. Con "
                                          "`ventana_mover` (o output_window) se la manda al monitor que corresponda; "
                                          "para dejarlo FIJO en un monitor, `monitor_asignar`."),
                {titulo, nombre})));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ui_notify";
        t.title = ba::i18n::traducir("mcp", "Aviso en pantalla");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "Muestra un aviso corto (toast) en la app del operador, con un nivel: info, ok, warn o error.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"message", {{"type", "string"}}},
              {"level",
               {{"type", "string"}, {"enum", {"info", "ok", "warn", "error"}}, {"default", "info"}}}}},
            {"required", {"message"}}};
        t.run = [&vm](const json& a, Done done) {
            emit vm.notify(QString::fromStdString(a["message"]),
                           QString::fromStdString(a.value("level", std::string("info"))));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Aviso mostrado.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "dashboard_list";
        t.untrustedConGente = true; // nombres, datos o video de invitados si hay gente
        t.title = ba::i18n::traducir("mcp", "Dashboard y ventanas de salida");
        t.category = "interfaz";
        t.clase = Clase::Lectura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Tarjetas del dashboard (id, tipo, posicion), tipos que se pueden agregar, fondo, ventanas "
            "sueltas abiertas (cosas del catalogo, disposicion, monitor, pantalla completa) y monitores "
            "conectados (en su orden fisico, con su id estable).");
        t.run = [&vm, dash, windows](const json&, Done done) {
            json kinds = json::array();
            for (const QString& k : dash->cardKinds())
                kinds.push_back(json{{"kind", k.toStdString()}, {"title", dash->kindTitle(k).toStdString()}});
            json bg = json::array();
            for (const QString& k : dash->background())
                bg.push_back(k.toStdString());
            // Los monitores de Salidas → Pantallas (orden físico, ids estables).
            json screens = qvToJson(vm.escritorio().monitores());
            json ventanas = json::array();
            if (windows != nullptr)
                for (const FilaVentana& v : windows->ventanas()) {
                    json c = json::array();
                    for (const QString& x : v.cosas) c.push_back(x.toStdString());
                    ventanas.push_back(json{{"id", v.id},
                                            {"ventana", "salida:" + std::to_string(v.id)},
                                            {"cosas", c},
                                            {"distribucion", v.distribucion.toStdString()},
                                            {"monitor", v.monitor.toStdString()},
                                            {"pantallaCompleta", v.pantallaCompleta}});
                }
            done(ToolResult().data(json{{"cards", modelRows(*dash)},
                                        {"cardKinds", kinds},
                                        {"background",
                                         {{"feeds", bg},
                                          {"layout", dash->backgroundLayout().toStdString()},
                                          {"dim", dash->backgroundDim()}}},
                                        {"outputWindows", ventanas},
                                        {"screens", screens}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "dashboard_card";
        t.title = ba::i18n::traducir("mcp", "Agregar / quitar tarjeta");
        t.category = "interfaz";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Agrega una tarjeta al dashboard (kind de dashboard_list; monitor lleva `source` = clave de "
            "video) o quita una por id. reset=true vuelve a la disposicion por defecto.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"add", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Tipo de tarjeta.")}}},
                           {"source", {{"type", "string"}}},
                           {"remove", {{"type", "integer"}}},
                           {"reset", {{"type", "boolean"}}}}}};
        t.run = [dash](const json& a, Done done) {
            if (a.value("reset", false)) dash->resetLayout();
            if (a.contains("remove")) dash->removeCard(a["remove"]);
            if (a.contains("add")) {
                const QString kind = QString::fromStdString(a["add"]);
                if (!dash->cardKinds().contains(kind))
                    return done(ToolResult::error(ba::i18n::traducir("mcp", "Tipo de tarjeta desconocido (dashboard_list).")));
                dash->addCard(kind, QString::fromStdString(a.value("source", std::string())));
            }
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Dashboard actualizado.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "dashboard_background";
        t.title = ba::i18n::traducir("mcp", "Fondo del dashboard");
        t.category = "interfaz";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Fondo del dashboard: videos sueltos (claves de feeds_list) con su disposición, o una de las "
                        "multivistas de la página Multiview (`multiview`: su id o su nombre; sale con sus fuentes y su "
                        "estilo, en vivo). `feeds` vuelve a los videos sueltos. `dim` oscurece (0..1).");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"feeds", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                           {"multiview", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "id o nombre de una multivista (ver multiview listar)")}}},
                           {"layout", {{"type", "string"}, {"enum", {"grid", "focus", "pip", "row", "control", "multiview"}}, {"description", QT_TRANSLATE_NOOP("mcp", "multiview: sigue a la página Multiview (fuentes y estilo)")}}},
                           {"dim", {{"type", "number"}, {"minimum", 0}, {"maximum", 1}}}}}};
        t.run = [dash, &vm](const json& a, Done done) {
            if (a.contains("feeds")) {
                QStringList l;
                for (const auto& k : a["feeds"])
                    l << QString::fromStdString(k.get<std::string>());
                dash->setBackground(l);
                if (dash->backgroundLayout().startsWith("multiview")) dash->setBackgroundLayout("grid");
            }
            if (a.contains("layout")) dash->setBackgroundLayout(QString::fromStdString(a["layout"]));
            if (a.contains("multiview")) {
                const QString pedida = QString::fromStdString(a.value("multiview", std::string())).trimmed();
                QString id;
                QStringList hay;
                for (const QVariant& v : vm.multivistas().lista()) {
                    const QVariantMap m = v.toMap();
                    hay << m.value("nombre").toString();
                    if (m.value("id").toString() == pedida || m.value("nombre").toString().compare(pedida, Qt::CaseInsensitive) == 0)
                        id = m.value("id").toString();
                }
                if (id.isEmpty())
                    return done(ToolResult::error(
                        ba::i18n::llenar(ba::i18n::traducir("mcp", "No hay ninguna multivista «%1». Hay: %2"),
                                         {pedida.toStdString(), hay.join(", ").toStdString()})));
                dash->setBackgroundLayout("multiview:" + id);
            }
            if (a.contains("dim")) dash->setBackgroundDim(a["dim"]);
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Fondo actualizado.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "output_window";
        t.title = ba::i18n::traducir("mcp", "Ventanas sueltas (video, paneles, páginas)");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Abre una ventana suelta con cosas del catalogo (`cosas`: ids de catalogo_listar: el programa, una "
            "escena, una multiview, un invitado «video:guest:1», un panel, una pagina) o con videos por su clave "
            "(`open`: program, guest:1...), o cambia/cierra una existente (`id`: el numero de dashboard_list o "
            "de «salida:<n>»): monitor, pantalla completa, disposicion. Las ventanas se recuerdan al reiniciar; "
            "para dejar algo FIJO en un monitor, monitor_asignar.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"cosas",
               {{"type", "array"}, {"items", {{"type", "string"}}}, {"description", QT_TRANSLATE_NOOP("mcp", "Ids de catalogo_listar.")}}},
              {"open",
               {{"type", "array"}, {"items", {{"type", "string"}}}, {"description", QT_TRANSLATE_NOOP("mcp", "Videos por su clave (feeds_list).")}}},
              {"id", {{"type", "integer"}, {"description", QT_TRANSLATE_NOOP("mcp", "Ventana existente.")}}},
              {"close", {{"type", "boolean"}}},
              {"layout", {{"type", "string"}, {"enum", {"grid", "focus", "pip", "row"}}}},
              {"screen", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Monitor: id, numero de orden o nombre (monitor_listar).")}}},
              {"fullscreen", {{"type", "boolean"}}}}}};
        t.examples = {R"({"cosas": ["programa"], "screen": "2", "fullscreen": true})",
                      R"({"open": ["program", "guest:1", "guest:2"], "layout": "pip", "screen": "2"})"};
        t.run = [windows, monitores](const json& a, Done done) {
            if (windows == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            int id = a.value("id", 0);
            const QString layout = QString::fromStdString(a.value("layout", std::string("grid")));
            if (a.contains("cosas") || a.contains("open")) {
                QStringList cosas;
                for (const auto& k : a.value("cosas", json::array()))
                    if (k.is_string()) cosas << QString::fromStdString(k.get<std::string>());
                for (const auto& k : a.value("open", json::array()))
                    if (k.is_string()) cosas << VentanasModel::cosaDeClave(QString::fromStdString(k.get<std::string>()));
                QString err;
                id = windows->abrirCon(cosas, layout, &err);
                if (id == 0) return done(ToolResult::error(err.toStdString()));
            } else if (id == 0) {
                return done(ToolResult::error(ba::i18n::traducir("mcp", "Indica `cosas`, `open` o el `id` de una ventana (dashboard_list).")));
            }
            if (windows->ventana(id).isEmpty())
                return done(ToolResult::error(ba::i18n::llenar(
                    ba::i18n::traducir("mcp", "No hay una ventana %1 (dashboard_list)."), {std::to_string(id)})));
            if (a.value("close", false)) {
                windows->cerrar(id);
                return done(ToolResult::ok(
                    ba::i18n::llenar(ba::i18n::traducir("mcp", "Ventana %1 cerrada."), {std::to_string(id)})));
            }
            if (a.contains("layout")) windows->setDistribucion(id, layout);
            if (a.contains("screen")) {
                const QString m = monitores ? monitores->resolver(QString::fromStdString(a["screen"].get<std::string>())) : QString();
                if (m.isEmpty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "No conozco ese monitor: monitor_listar dice cuales hay.")));
                windows->setMonitor(id, m);
            }
            if (a.contains("fullscreen")) windows->setPantallaCompleta(id, a["fullscreen"].get<bool>());
            done(ToolResult::ok(ba::i18n::llenar(
                ba::i18n::traducir("mcp", "Ventana salida:%1 lista (%2)."),
                {std::to_string(id), windows->ventana(id).value("titulo").toString().toStdString()})));
        };
        core_.addTool(std::move(t));
    }

    // --- Sistema -----------------------------------------------------------------
    {
        Tool t;
        t.name = "feeds_list";
        t.untrustedConGente = true; // nombres, datos o video de invitados si hay gente
        t.title = ba::i18n::traducir("mcp", "Videos disponibles");
        t.category = "sistema";
        t.clase = Clase::Lectura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Claves de video que la app puede mostrar o capturar (program, armada, guest:N, share:N, "
            "lobby:K, backstage:K, registro:K (la cámara de un tótem de registro), operator) con su etiqueta "
            "y si ahora tienen imagen.\n\n"
            "`armada` es la escena del bus de preview, renderizada aunque no este al aire: es el "
            "monitor de preview de una mesa. Solo tiene imagen si hay algo armado (scene_preview).");
        t.run = [&vm](const json&, Done done) {
            auto* frames = static_cast<FrameService*>(vm.frames());
            QStringList keys = frames->keys();
            for (int k = 1; k <= 8; ++k) {
                keys << QString("lobby:%1").arg(k) << QString("backstage:%1").arg(k);
            }
            for (int k = 1; k <= FrameService::kRegistroSlots; ++k) keys << QString("registro:%1").arg(k);
            keys << "operator";
            json out = json::array();
            for (const QString& k : keys) {
                QImage img;
                std::uint64_t serial = 0;
                // (dormida: tiene imagen, nadie la mira ahora; leerla la despertaría)
                const bool live = frames->dormida(k) || frames->latest(k, img, serial);
                if (!live && (k.startsWith("lobby:") || k.startsWith("backstage:") || k.startsWith("registro:")))
                    continue; // los vacios no suman
                out.push_back(json{
                    {"key", k.toStdString()}, {"label", frames->label(k).toStdString()}, {"hasImage", live}});
            }
            done(ToolResult().data(json{{"feeds", out}}));
        };
        core_.addTool(std::move(t));
    }
    // --- La barra de navegacion ---------------------------------------------
    // Tiene vista (Configuracion -> Apariencia), asi que se puede
    // publicar: la regla es que no se expone un setter que no se vea en
    // ningun lado (ver docs/funciones/EXTENSIONES.md).
    {
        Tool t;
        t.name = "ui_barra";
        t.title = ba::i18n::traducir("mcp", "La barra de navegacion");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.description = QT_TRANSLATE_NOOP("mcp", "Donde va la barra lateral, de que tamaño y que paginas muestra.");
        t.details =
            QT_TRANSLATE_NOOP("mcp", "Sin argumentos, informa como esta. Con ellos, cambia lo que se le diga y deja el resto.\n\n"
            "`posicion`: izquierda (por defecto), derecha, arriba o abajo. Arriba y abajo convienen en "
            "pantallas anchas y bajas, donde lo que falta es altura.\n\n"
            "`tamano`: el lado del boton en pixeles, de 30 a 64. 34 es chico, 42 normal, 54 grande.\n\n"
            "`expandir`: si la barra se abre en arbol al pasarle el puntero por encima. En reposo es la "
            "misma tira de iconos; abierta se eleva del fondo y muestra los grupos con el nombre de "
            "cada pagina, y la seccion donde uno se apoya se abre sola. Flota sobre la pagina, no la "
            "corre. Solo aplica con la barra a la izquierda o a la derecha: arriba y abajo lo que falta "
            "es altura y un arbol seria un menu colgando.\n\n"
            "`anchoAbierto`: cuanto mide abierta, de 180 a 360 pixeles.\n\n"
            "`mostrar` y `esconder`: listas de paginas por nombre, los mismos que toma ui_show_page. "
            "Esconder una NO la desactiva: la pagina sigue existiendo, el asistente la sigue usando y "
            "se puede abrir en su propia ventana; lo unico que se esconde es su boton. Configuracion "
            "no se puede esconder, porque es por donde se vuelve.\n\n"
            "El cambio se ve al toque y se guarda solo en Config/riel.json.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"posicion", {{"type", "string"}, {"enum", {"izquierda", "derecha", "arriba", "abajo"}}}},
              {"tamano", {{"type", "integer"}, {"minimum", 30}, {"maximum", 64}}},
              {"separadores", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "Lineas entre los grupos.")}}},
              {"expandir",
               {{"type", "boolean"},
                {"description", QT_TRANSLATE_NOOP("mcp", "Que se abra en arbol al pasarle el puntero (solo en vertical).")}}},
              {"anchoAbierto", {{"type", "integer"}, {"minimum", 180}, {"maximum", 360}}},
              {"mostrar", {{"type", "array"}, {"items", {{"type", "string"}}}}},
              {"esconder", {{"type", "array"}, {"items", {{"type", "string"}}}}},
              {"restaurar", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "Todo como viene de fabrica.")}}}}}};
        t.run = [&vm](const json& a, Done done) {
            auto* riel = static_cast<RielConfig*>(vm.riel());
            if (riel == nullptr) return done(ToolResult::error(ba::i18n::traducir("mcp", "La interfaz grafica no esta abierta.")));
            if (a.value("restaurar", false)) riel->restaurar();
            if (a.contains("posicion"))
                riel->setPosicion(QString::fromStdString(a["posicion"].get<std::string>()));
            if (a.contains("tamano")) riel->setTamano(a["tamano"].get<int>());
            if (a.contains("separadores")) riel->setSeparadores(a["separadores"].get<bool>());
            if (a.contains("expandir")) riel->setExpandir(a["expandir"].get<bool>());
            if (a.contains("anchoAbierto")) riel->setAnchoAbierto(a["anchoAbierto"].get<int>());
            for (const char* cual : {"mostrar", "esconder"}) {
                if (!a.contains(cual) || !a[cual].is_array()) continue;
                const bool ver = std::string(cual) == "mostrar";
                for (const json& p : a[cual]) {
                    if (!p.is_string()) continue;
                    const int pagina = paginaDeId(vm, p.get<std::string>());
                    if (pagina < 0)
                        return done(ToolResult::error(ba::i18n::llenar(
                            ba::i18n::traducir("mcp", "No conozco la pagina \"%1\"."), {p.get<std::string>()})));
                    riel->setVisible(pagina, ver);
                }
            }

            json paginas = json::array();
            for (const QVariant& v : riel->paginas()) {
                const QVariantMap m = v.toMap();
                paginas.push_back(json{{"titulo", m.value("titulo").toString().toStdString()},
                                       {"visible", m.value("visible").toBool()},
                                       {"grupo", m.value("grupo").toString().toStdString()}});
            }
            done(ToolResult().data(json{{"posicion", riel->posicion().toStdString()},
                                        {"tamano", riel->tamano()},
                                        {"separadores", riel->separadores()},
                                        {"expandir", riel->expandir()},
                                        {"anchoAbierto", riel->anchoAbierto()},
                                        {"escondidas", riel->escondidas()},
                                        {"paginas", paginas}}));
        };
        core_.addTool(std::move(t));
    }

    {
        Tool t;
        t.name = "system_update";
        t.title = ba::i18n::traducir("mcp", "Actualizar el sistema");
        t.category = "sistema";
        t.clase = Clase::Escritura;
        t.destructive = true;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Actualiza el programa desde una carpeta con la version nueva (descomprimida, FUERA de la "
            "carpeta del "
            "sistema). La app se cierra, el launcher reemplaza SOLO el programa (los datos no se tocan: "
            "Config/, Credenciales/, Logs/, Recordings/, Shares/, Runtime/, Cache/, Respaldos/, Agentes/ y "
            "Media/; Credenciales/ y Config/ ademas se respaldan) y vuelve a abrir sola: esta sesion MCP "
            "se corta y hay que reconectar en ~20 s. Los agentes ya instalados siguen andando; si esta "
            "version fija otra, la pestaña Asistente ofrece actualizarlos. Con check=true solo valida la "
            "carpeta. rollback=true vuelve a la version anterior.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"path", {{"type", "string"}}},
                           {"check", {{"type", "boolean"}, {"default", false}}},
                           {"rollback", {{"type", "boolean"}}}}}};
        t.run = [&vm](const json& a, Done done) {
            auto* sys = static_cast<SystemViewModel*>(vm.system());
            if (a.value("rollback", false)) {
                const QString e = sys->startRollback();
                return done(e.isEmpty()
                                ? ToolResult::ok(ba::i18n::traducir("mcp", "Volviendo a la version anterior: la app se reinicia."))
                                : ToolResult::error(e.toStdString()));
            }
            const QString path = QString::fromStdString(a.value("path", std::string()));
            const QString err = sys->checkUpdate(path);
            if (!err.isEmpty()) return done(ToolResult::error(err.toStdString()));
            if (a.value("check", false)) return done(ToolResult::ok(ba::i18n::traducir("mcp", "La carpeta es una version valida.")));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Actualizando: la app se cierra y vuelve a abrir sola en unos segundos.")));
            QTimer::singleShot(500, sys, [sys, path]() { sys->startUpdate(path); });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "app_quit";
        t.title = ba::i18n::traducir("mcp", "Cerrar la aplicación");
        t.category = "sistema";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "cierra el programa");
        t.destructive = true;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Cierra la aplicacion (corta transmision y grabacion; el servidor MCP tambien se cierra).");
        t.run = [&vm](const json&, Done done) {
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Cerrando la aplicacion.")));
            QTimer::singleShot(300, &vm, [&vm]() { emit vm.quitRequested(); });
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
