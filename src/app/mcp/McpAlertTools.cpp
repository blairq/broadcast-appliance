// ============================================================================
// src/app/mcp/McpAlertTools.cpp — Disparadores (alertas) por MCP
//
// El asistente programa lo que hay que vigilar (alert_create) y el servidor le
// avisa cuando pasa: en la pestaña Asistente el aviso se escribe en su chat;
// cualquier otro cliente puede esperar con alert_wait (una llamada que vuelve
// apenas hay un evento, sin temporizadores del lado del agente). Las acciones
// de un disparador (herramientas MCP) se ejecutan aca, en el acto.
// ============================================================================

#include <QPointer>
#include "agent/AlertEngine.hpp"
#include "i18n/I18nTexto.hpp"
#include "mcp/McpService.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "plugins/Plugins.hpp"
#include "mcp/InterfazMcp.hpp"
#include "agent/Notificador.hpp"

namespace ba::app::mcp {

void McpService::registerAlertTools() {
    core_.addCategory(
        "alertas", ba::i18n::traducir("mcp", "Disparadores (alertas)"),
        ba::i18n::traducir("mcp", "Pedirle al servidor que vigile algo (saturación, silencio, fin de un tema, tiempo de un "
        "orador, lobby, chat, cortes, disco, temporizadores) y que avise o actúe solo. Evita tener "
        "que consultar cada tanto: el aviso llega al chat del asistente."));
    agent::AlertEngine& eng = vm_.alerts();

    // Acciones de los disparadores: se ejecutan como llamadas MCP normales.
    // Con el rol `disparador` (sin parar la transmisión ni la grabación, sin
    // sacar gente, sin ajustes ni plugins, salvo lo que la regla permita en
    // `permitir_aire`), y lo que hicieron queda en alert_events.
    connect(&eng, &agent::AlertEngine::fired, this, [this, &eng](const json& ev) {
        const std::uint64_t id = ev.value("id", std::uint64_t{0});
        CallContext ctx{"disparador-" + std::to_string(id), "disparador", "disparador"};
        for (const auto& p : ev.value("permitir_aire", json::array()))
            if (p.is_string()) ctx.permitidas.insert(p.get<std::string>());
        for (const auto& a : ev.value("actions", json::array())) {
            if (!a.is_object() || !a.contains("tool")) continue;
            const std::string tool = a.value("tool", std::string());
            QPointer<QObject> vivo(this);
            core_.callTool({{"name", tool}, {"arguments", a.value("arguments", json::object())}},
                           [vivo, &eng, id, tool](const json& r) {
                               if (!vivo) return;
                               std::string texto;
                               for (const auto& c : r.value("content", json::array()))
                                   if (c.value("type", "") == "text") texto += c.value("text", "");
                               const json sc = r.value("structuredContent", json::object());
                               eng.anotarResultado(id, tool, !r.value("isError", false), texto,
                                                   sc.is_object() && sc.value("bloqueada_por_rol", false));
                           },
                           ctx);
        }
    });

    {
        Tool t;
        t.name = "notificador_agregar";
        t.title = ba::i18n::traducir("mcp", "Agregar un notificador");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Crea (o cambia, con `id`) un notificador: `tipo` webhook, telegram (`chat_id`) o smtp "
                        "(`servidor`, `puerto` 465 o 587, `usuario`, `de`, `para`). El SECRETO (URL del webhook, token del "
                        "bot, contraseña del mail) NO va por aca: lo carga una persona en la pagina Asistente, seccion "
                        "Notificaciones. No se lo pidas al operador por el chat.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"tipo"}},
                         {"properties",
                          {{"id", {{"type", "string"}}},
                           {"tipo", {{"type", "string"}, {"enum", {"webhook", "telegram", "smtp"}}}},
                           {"nombre", {{"type", "string"}}},
                           {"chat_id", {{"type", "string"}}},
                           {"servidor", {{"type", "string"}}},
                           {"puerto", {{"type", "integer"}}},
                           {"usuario", {{"type", "string"}}},
                           {"de", {{"type", "string"}}},
                           {"para", {{"type", "string"}}}}}};
        t.run = [this](const json& a, Done done) {
            const json r = vm_.notificador().agregar(a, "");
            if (r.contains("error")) return done(ToolResult::error(r.value("error", std::string())));
            done(ToolResult().text(ba::i18n::traducir("mcp", "Creado. Falta que una persona cargue el secreto en la interfaz.")).data(r));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "notificador_probar";
        t.title = ba::i18n::traducir("mcp", "Probar un notificador");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Manda un aviso de prueba por el notificador `id` y dice si llego.");
        t.inputSchema = {{"type", "object"}, {"required", {"id"}}, {"properties", {{"id", {{"type", "string"}}}}}};
        t.run = [this](const json& a, Done done) {
            vm_.notificador().enviar(a.value("id", std::string()), ba::i18n::traducir("mcp", "Prueba de Broadcast Appliance"),
                                     ba::i18n::traducir("mcp", "Si te llego esto, los avisos funcionan."), [done](bool ok, const std::string& d) {
                                         if (!ok) return done(ToolResult::error(d));
                                         done(ToolResult::ok(ba::i18n::traducir("mcp", "Llego.")));
                                     });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "notificador_enviar";
        t.title = ba::i18n::traducir("mcp", "Mandar un aviso afuera y saber si llegó");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Manda `titulo` y `texto` por los notificadores `ids` (de notificador_listar; vacío = todos) y "
                        "contesta cuando se sabe: `llegaron` (ids) y `fallaron` ([{id, detalle}]). Si no llega, insiste con "
                        "espera creciente (5 s, 20 s, 1 min) antes de darlo por fallado: la respuesta puede tardar hasta un "
                        "minuto y medio. Sirve para anotar «avisado» solo con el envío confirmado.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"titulo", "texto"}},
                         {"properties",
                          {{"titulo", {{"type", "string"}}},
                           {"texto", {{"type", "string"}}},
                           {"ids", {{"type", "array"}, {"items", {{"type", "string"}}}}}}}};
        t.run = [this](const json& a, Done done) {
            auto& n = vm_.notificador();
            std::vector<std::string> ids;
            if (a.contains("ids") && a["ids"].is_array())
                for (const json& i : a["ids"])
                    if (i.is_string()) ids.push_back(i.get<std::string>());
            if (ids.empty())
                for (const json& x : n.lista())
                    if (x.value("tiene_secreto", false)) ids.push_back(x.value("id", std::string()));
            if (ids.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "No hay ningún notificador con su secreto cargado.")));
            struct Juntar {
                std::size_t faltan;
                json llegaron = json::array(), fallaron = json::array();
            };
            auto j = std::make_shared<Juntar>(Juntar{ids.size()});
            for (const std::string& id : ids)
                n.enviarInsistiendo(id, a.value("titulo", std::string()), a.value("texto", std::string()),
                                    [j, id, done](bool ok, const std::string& detalle) {
                                        if (ok) j->llegaron.push_back(id);
                                        else j->fallaron.push_back({{"id", id}, {"detalle", detalle}});
                                        if (--j->faltan > 0) return;
                                        done(ToolResult().data(json{{"llegaron", j->llegaron}, {"fallaron", j->fallaron}}));
                                    });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "notificador_borrar";
        t.destructive = true;
        t.title = ba::i18n::traducir("mcp", "Borrar un notificador");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Borra el notificador `id` (de notificador_listar) y su secreto guardado: las alertas dejan de avisar por "
                                                 "ese webhook, Telegram o correo.");
        t.inputSchema = {{"type", "object"}, {"required", {"id"}}, {"properties", {{"id", {{"type", "string"}}}}}};
        t.run = [this](const json& a, Done done) {
            if (!vm_.notificador().borrar(a.value("id", std::string()))) return done(ToolResult::error(ba::i18n::traducir("mcp", "no hay ese notificador")));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Borrado.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_types";
        t.title = ba::i18n::traducir("mcp", "Qué se puede vigilar");
        t.category = "alertas";
        t.clase = Clase::Lectura;
        // Documentación fija: en el pool (F3-03), aunque la interfaz no ande.
        t.hilo = Hilo::Foto;
        t.description = QT_TRANSLATE_NOOP("mcp", "Referencia tecnica: que parametros admite cada tipo y con que valores vienen. "
                        "Es documentacion, no hace nada.");
        t.details = QT_TRANSLATE_NOOP("mcp", "No crea ningun disparador: para eso es `alert_create`.");
        t.run = [](const json&, Done done) { done(ToolResult().data(agent::AlertEngine::types())); };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_create";
        t.title = ba::i18n::traducir("mcp", "Crear un disparador");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "AVISAME CUANDO: crea un disparador que avisa solo al pasar algo (entra alguien, hay silencio "
            "al aire, satura el audio, se cae un invitado). Crea un disparador que el servidor evalua solo "
            "(cada 250 ms) y dispara un aviso cuando pasa. "
            "`notify`: [\"llm\"] = te lo escribe en el chat (despierta al asistente), [\"ui\"] = aviso en "
            "pantalla (por defecto las dos). `actions`: herramientas MCP a ejecutar en el acto al dispararse "
            "(p. ej. bajar un volumen, cambiar de escena). `once`: se apaga despues del primer aviso. "
            "`cooldownSec`: minimo entre avisos. Tipos y parametros: alert_types.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"type",
               {{"type", "string"},
                // Los tipos salen del motor: un tipo nuevo no queda afuera.
                {"enum",
                 [] {
                     json e = json::array();
                     for (const auto& t : agent::AlertEngine::types())
                         e.push_back(t.value("type", ""));
                     return e;
                 }()}}},
              {"name", {{"type", "string"}}},
              {"params", {{"type", "object"}}},
              {"message", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Texto propio que acompaña al aviso.")}}},
              {"notify", {{"type", "array"}, {"items", {{"type", "string"}, {"enum", {"llm", "ui"}}}}}},
              {"actions",
               {{"type", "array"},
                {"items",
                 {{"type", "object"},
                  {"properties", {{"tool", {{"type", "string"}}}, {"arguments", {{"type", "object"}}}}},
                  {"required", {"tool"}}}}}},
              {"once", {{"type", "boolean"}}},
              {"sonido", {{"type", "string"}, {"enum", {"ninguno", "aviso", "critico"}},
                          {"description", QT_TRANSLATE_NOOP("mcp", "suena para el operador (crítico: hasta que se reconoce)")}}},
              {"reconocer", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "queda como alarma hasta que alguien la reconoce")}}},
              {"permitir_aire",
               {{"type", "array"}, {"items", {{"type", "string"}}},
                {"description", QT_TRANSLATE_NOOP("mcp", "herramientas que el disparador puede usar aunque el rol `disparador` no las tenga "
                                "(stream_stop, record_stop, settings_set…); solo fuera del aire, y en vivo igual "
                                "piden confirmación")}}},
              {"notificar",
               {{"type", "array"}, {"items", {{"type", "string"}}},
                {"description", QT_TRANSLATE_NOOP("mcp", "ids de notificadores (notificador_listar): aviso por Telegram, mail o webhook")}}},
              {"cooldownSec", {{"type", "number"}, {"minimum", 0}}}}},
            {"required", {"type"}}};
        t.examples = {
            R"({"type": "audio_peak", "params": {"source": "*", "thresholdDb": -1}})",
            R"({"type": "media_end", "params": {"source": "Musica"}, "actions": [{"tool": "scene_switch", "arguments": {"scene": "Principal"}}]})",
            R"({"type": "speaker_time", "params": {"remainingSec": 30}})",
            R"({"type": "timer", "name": "Pausa", "params": {"in": 600}, "message": "Pasaron 10 minutos: toca la pausa."})"};
        t.run = [&eng, this](const json& a, Done done) {
            if (!a.value("permitir_aire", json::array()).empty() && core_.hayAire())
                return done(ToolResult::error(ba::i18n::traducir("mcp", "`permitir_aire` no se cambia al aire: hacelo fuera de la emisión.")));
            const json r = eng.create(a);
            if (r.contains("error")) return done(ToolResult::error(r["error"].get<std::string>()));
            done(ToolResult().text(ba::i18n::llenar(ba::i18n::traducir("mcp", "Disparador %1 activo."), {r["id"].get<std::string>()})).data(r));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_reconocer";
        t.title = ba::i18n::traducir("mcp", "Reconocer alarmas");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Reconoce una alarma (`id` del evento, de alert_events o alert_list) o todas (`todas`: true): "
                        "deja de sonar la crítica y sale de la lista de la tarjeta Sistema. Sin argumentos, lista "
                        "las que esperan.");
        t.inputSchema = {{"type", "object"},
                         {"properties", {{"id", {{"type", "integer"}}}, {"todas", {{"type", "boolean"}}}}}};
        t.run = [&eng](const json& a, Done done) {
            if (a.value("todas", false) || a.contains("id")) {
                const int n = eng.reconocer(a.value("todas", false) ? 0 : a.value("id", std::uint64_t{0}));
                return done(ToolResult().data(json{{"reconocidas", n}, {"quedan", eng.activas()}}));
            }
            // Con la misma regla que la franja roja de la app (AlertEngine::criticas).
            const agent::AlertEngine::Criticas c = eng.criticas();
            done(ToolResult().data(json{{"activas", eng.activas()},
                                        {"criticas", {{"hay", c.hay}, {"silenciadas", c.silenciadas}, {"sonando", c.sonando}}}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_fabrica";
        t.title = ba::i18n::traducir("mcp", "Disparadores de fábrica");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Los disparadores que vienen prendidos: silencio al aire del programa (crítico), saturación del "
            "programa, la transmisión pierde cuadros o se cae (crítico), poco disco (menos de 30 min, también sin "
            "grabar), entrada sin señal (crítico) e invitado caído. `restablecer`: true los vuelve a poner como "
            "vinieron (los propios no se tocan).");
        t.inputSchema = {{"type", "object"}, {"properties", {{"restablecer", {{"type", "boolean"}}}}}};
        t.run = [&eng](const json& a, Done done) {
            const json r = eng.fabrica(a.value("restablecer", false));
            done(ToolResult().data(json{{"fabrica", r}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_list";
        t.title = ba::i18n::traducir("mcp", "Disparadores activos");
        t.category = "alertas";
        t.clase = Clase::Lectura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Los disparadores con su estado (activo, cuantas veces se disparo, la ultima vez) y "
                        "los plugins que "
                        "se declaran disparadores (`plugins`: se prenden y apagan con plugin_activar).");
        // Los disparadores, del vigía (seguro entre hilos: al día aunque la interfaz no
        // ande); los plugins (sus procesos son de la interfaz), de una copia.
        auto* pl = vm_.plugins();
        auto plugins = std::make_shared<CopiaDeLaInterfaz>(std::function<json()>([pl]() {
            json dePlugins = json::array();
            if (pl != nullptr)
                for (const auto& p : pl->listar())
                    if (p.value("disparador", false))
                        dePlugins.push_back({{"id", p.value("id", "")},
                                             {"nombre", p.value("nombre", "")},
                                             {"estado", p.value("estado", "")},
                                             {"descripcion", p.value("descripcion", "")}});
            return dePlugins;
        }));
        t.hilo = Hilo::Foto;
        t.run = [this, &eng, plugins, espera = EsperaDeLaCopia::deLosAjustes()](const json&, Done done) {
            const CopiaDeLaInterfaz::Lectura c = plugins->leer(core_, espera.ms);
            done(ToolResult().data(json{{"alerts", eng.list()},
                                        {"plugins", c.valor.is_array() ? c.valor : json::array()},
                                        {"interfaz", estadoDeLaCopia(c)}}));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_update";
        t.title = ba::i18n::traducir("mcp", "Cambiar un disparador");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Activa/desactiva (`enabled`) o cambia parametros, mensaje, avisos o acciones de un disparador. "
            "`silenciada`: true le saca el sonido (sus alarmas siguen apareciendo en la tarjeta Sistema).");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"id", {{"type", "string"}}},
                           {"enabled", {{"type", "boolean"}}},
                           {"params", {{"type", "object"}}},
                           {"message", {{"type", "string"}}},
                           {"notify", {{"type", "array"}}},
                           {"actions", {{"type", "array"}}},
                           {"once", {{"type", "boolean"}}},
                           {"sonido", {{"type", "string"}, {"enum", {"ninguno", "aviso", "critico"}}}},
                           {"silenciada", {{"type", "boolean"},
                                           {"description", QT_TRANSLATE_NOOP("mcp", "true: no suena (sus alarmas siguen apareciendo, con su color)")}}},
                           {"reconocer", {{"type", "boolean"}}},
                           {"permitir_aire", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                           {"notificar", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                           {"cooldownSec", {{"type", "number"}}}}},
                         {"required", {"id"}}};
        t.run = [&eng, this](const json& a, Done done) {
            if (a.contains("permitir_aire") && core_.hayAire())
                return done(ToolResult::error(ba::i18n::traducir("mcp", "`permitir_aire` no se cambia al aire: hacelo fuera de la emisión.")));
            const json r = eng.update(a["id"].get<std::string>(), a);
            if (r.contains("error")) return done(ToolResult::error(r["error"].get<std::string>()));
            done(ToolResult().data(r));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_delete";
        t.title = ba::i18n::traducir("mcp", "Borrar disparadores");
        t.category = "alertas";
        t.clase = Clase::Escritura;
        t.destructive = true;
        t.description = QT_TRANSLATE_NOOP("mcp", "Borra un disparador de alertas (`id`, de alert_list) o todos (`all`: true): esa condición deja de "
                                                 "vigilarse.");
        t.inputSchema = {{"type", "object"},
                         {"properties", {{"id", {{"type", "string"}}}, {"all", {{"type", "boolean"}}}}}};
        t.run = [&eng](const json& a, Done done) {
            if (a.value("all", false)) {
                eng.clear();
            } else if (!a.contains("id") || !eng.remove(a["id"].get<std::string>())) {
                return done(ToolResult::error(ba::i18n::traducir("mcp", "No existe ese disparador (alert_list los muestra).")));
            }
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Listo.")));
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_events";
        t.title = ba::i18n::traducir("mcp", "Avisos recientes");
        t.category = "alertas";
        t.clase = Clase::Lectura;
        // El vigía es seguro entre hilos y corre en el plano de control: en el pool (F3-03).
        t.hilo = Hilo::Foto;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Los avisos disparados (los mas nuevos al final). `sinceId` para leer solo los nuevos.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"sinceId", {{"type", "integer"}, {"minimum", 0}}},
              {"limit", {{"type", "integer"}, {"minimum", 1}, {"maximum", 200}, {"default", 30}}}}}};
        t.run = [&eng](const json& a, Done done) {
            const json evs = eng.events(a.value("sinceId", std::uint64_t{0}), a.value("limit", 30));
            ToolResult r;
            r.data(json{{"events", evs}, {"lastId", eng.lastEventId()}});
            for (const auto& e : evs)
                if (e.value("untrusted", false)) r.untrusted = true;
            done(r);
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "alert_wait";
        t.title = ba::i18n::traducir("mcp", "Esperar el próximo aviso");
        t.category = "alertas";
        t.clase = Clase::Lectura;
        // Espera en el vigía (plano de control), no en la interfaz: en el pool (F3-03).
        t.hilo = Hilo::Foto;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Vuelve apenas salta un disparador (o al vencer `timeoutSec`, max. 300) con los avisos "
            "nuevos "
            "desde `sinceId`. Para clientes que no reciben los avisos en su chat: una sola llamada en vez de "
            "consultar cada tanto.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"sinceId", {{"type", "integer"}, {"minimum", 0}}},
              {"timeoutSec", {{"type", "integer"}, {"minimum", 1}, {"maximum", 300}, {"default", 120}}}}}};
        t.run = [&eng](const json& a, Done done) {
            const std::uint64_t since = a.value("sinceId", eng.lastEventId());
            eng.wait(since, a.value("timeoutSec", 120) * 1000, [done, &eng](json evs) {
                ToolResult r;
                r.data(json{{"events", evs}, {"lastId", eng.lastEventId()}, {"timedOut", evs.empty()}});
                for (const auto& e : evs)
                    if (e.value("untrusted", false)) r.untrusted = true;
                done(r);
            });
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
