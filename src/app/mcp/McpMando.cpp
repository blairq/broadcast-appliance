// src/app/mcp/McpMando.cpp — ver el .hpp

#include "mcp/McpMando.hpp"

#include "i18n/I18nTexto.hpp"
#include "mcp/McpCore.hpp"


#include <algorithm>
#include <filesystem>
#include <memory>

namespace ba::app::mcp {

void registrarHerramientasDeAire(McpCore& core, MandoDeAire mando) {
    // Compartido por todas (vive lo que el núcleo: las herramientas lo guardan).
    const auto m = std::make_shared<const MandoDeAire>(std::move(mando));
    const auto existe = [m](const std::string& s) {
        const auto names = m->escenas();
        return std::find(names.begin(), names.end(), s) != names.end();
    };
    const auto noExiste = [m](const std::string& s) {
        std::string names;
        for (const auto& n : m->escenas()) names += (names.empty() ? "" : ", ") + n;
        return ToolResult::error(
            ba::i18n::llenar(ba::i18n::traducir("mcp", "No existe la escena '%1'. Escenas: %2."), {s, names}));
    };

    // --- El negro y la placa ------------------------------------------------------------
    {
        Tool t;
        t.name = "aire_ftb";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Fundido a negro (FTB)");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "manda la salida a negro");
        t.aireSi = AireSi::AlActivar;
        t.description = QT_TRANSLATE_NOOP("mcp", "Fundido a negro de TODO lo que sale (encima del programa, sin tocar las escenas). `activar` "
                        "true/false, `ms` de fundido (de fábrica 800), `audio`: bajar (de fábrica: el audio baja con "
                        "el negro) o mantener. Activarlo al aire es una acción de aire (pide confirmación si lo pide "
                        "algo automático); sacarlo, no. Cada salida tiene su negro (`salida`); con `todas` true, "
                        "todas las salidas a la vez (la tecla de tapar: no depende de la salida elegida).");
        t.inputSchema = {{"type", "object"},
                         {"required", {"activar"}},
                         {"properties",
                          {{"activar", {{"type", "boolean"}}},
                           {"ms", {{"type", "integer"}, {"minimum", 0}, {"maximum", 10000}}},
                           {"audio", {{"type", "string"}, {"enum", {"bajar", "mantener"}}}},
                           {"todas", {{"type", "boolean"}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            if (a.contains("todas") && a["todas"].is_boolean() && a["todas"].get<bool>() && m->salidas) {
                // Todas: si una falla, las demás igual (lo que se quiere tapar, se tapa).
                std::string error;
                for (const std::string& s : m->salidas())
                    if (const std::string e =
                            m->ftb(s, a.value("activar", false), a.value("ms", 800), a.value("audio", std::string("bajar")));
                        !e.empty())
                        error = e;
                if (!error.empty()) return done(ToolResult::error(error));
                return done(ToolResult().data(m->estadoPlaca(salida)));
            }
            if (const std::string e =
                    m->ftb(salida, a.value("activar", false), a.value("ms", 800), a.value("audio", std::string("bajar")));
                !e.empty())
                return done(ToolResult::error(e));
            done(ToolResult().data(m->estadoPlaca(salida)));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "aire_placa";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Placa de seguridad");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "tapa la salida con una placa");
        t.aireSi = AireSi::AlActivar;
        t.description = QT_TRANSLATE_NOOP("mcp", "Una placa encima de todo lo que sale (\"Cuarto intermedio\", \"Volvemos enseguida\", \"Minuto "
                        "de silencio\"…), con `texto`, una `imagen` opcional (ruta) y `ms` de fundido (600). Con `audio`: \"bajar\" "
                        "tampoco se oye nada (de fabrica, \"mantener\"); al sacarla vuelve. No depende "
                        "de las escenas. Activarla al aire pide confirmación si la pide algo automático; sacarla, no. "
                        "Sobrevive a una caída de la app. Cada salida tiene su placa (`salida`). Si la puso el oficio (sesión "
                        "reservada, cuarto intermedio…), no se saca ni se cambia desde acá: da error y dice por qué (`placa_porque`).");
        t.inputSchema = {{"type", "object"},
                         {"required", {"activar"}},
                         {"properties",
                          {{"activar", {{"type", "boolean"}}},
                           {"texto", {{"type", "string"}}},
                           {"imagen", {{"type", "string"}}},
                           {"audio", {{"type", "string"}, {"enum", {"mantener", "bajar"}}}},
                           {"ms", {{"type", "integer"}, {"minimum", 0}, {"maximum", 10000}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            if (const std::string e = m->placa(salida, a.value("activar", false), a.value("texto", std::string()),
                                               a.value("imagen", std::string()), a.value("ms", 600),
                                               a.value("audio", std::string("mantener")));
                !e.empty())
                return done(ToolResult::error(e));
            done(ToolResult().data(m->estadoPlaca(salida)));
        };
        core.addTool(std::move(t));
    }

    // --- Las escenas: corte directo, el bus de preview, TAKE y T-bar -------------------
    {
        Tool t;
        t.name = "scene_switch";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Poner una escena al aire (corte directo)");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "cambia la escena al aire");
        t.description = QT_TRANSLATE_NOOP("mcp", "Pone una escena al aire YA, sin pasar por el preview: es «corta a la camara 2», "
                        "«pone la apertura». Cambia la escena del programa (con la transicion configurada). "
                        "Lo que se ve y oye en la "
                        "transmision cambia EN EL ACTO, sin pasar por el bus de preview.");
        t.details =
            QT_TRANSLATE_NOOP("mcp", "Es el corte de urgencia: sale ya. Para lo demas, la forma de trabajar de una mesa es "
            "`scene_preview` (armar el proximo plano) -> mirarlo con `foto_fuente` -> `preview_al_aire`. "
            "Dos pasos parece mas lento y es al reves: lo que esta roto se ve ANTES de salir al aire, "
            "no despues.");
        t.inputSchema = {
            {"type", "object"},
            {"properties", {{"name", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Nombre de la escena.")}}}}},
            {"required", {"name"}}};
        t.examples = {R"({"name": "Entrevista"})"};
        t.run = [&core, m, existe, noExiste](const json& a, Done done) {
            const std::string name = a["name"];
            if (!existe(name)) return done(noExiste(name));
            if (const std::string e = m->poner(core.salidaDe(a), name); !e.empty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No se pudo: %1"), {e})));
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Al aire: %1"), {name})));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "scene_preview";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Armar la próxima escena (sin sacarla al aire)");
        t.category = "escenas";
        t.clase = Clase::Escritura;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Pone una escena en el bus de PREVIEW: queda armada para el proximo `preview_al_aire`. NO cambia "
            "lo que se ve en la transmision.");
        t.details =
            QT_TRANSLATE_NOOP("mcp", "Asi se opera una mesa de switcher: se arma el proximo plano, se MIRA (`foto_fuente` con "
            "el mismo nombre da la foto de como va a salir), y recien ahi `preview_al_aire`.\n\n"
            "Armar la escena que YA esta al aire no tiene sentido (el take cortaria a lo mismo) y se "
            "rechaza.\n\n"
            "`scene_list` dice cual esta armada y cual al aire.");
        t.inputSchema = {
            {"type", "object"}, {"properties", {{"name", {{"type", "string"}}}}}, {"required", {"name"}}};
        t.examples = {R"({"name": "06 Debate invitados"})"};
        t.run = [&core, m, existe, noExiste](const json& a, Done done) {
            const std::string name = a["name"];
            if (!existe(name)) return done(noExiste(name));
            if (const std::string e = m->armar(core.salidaDe(a), name); !e.empty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No se armo: %1"), {e})));
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "Armada: %1. Mirala con foto_fuente y sacala con preview_al_aire."), {name})));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "scene_cut";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "CUT: corte seco a la armada");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "corta la armada al aire");
        t.description = QT_TRANSLATE_NOOP("mcp", "Pone al aire la escena armada con un CORTE (sin transicion), aunque la global sea un fundido. "
                        "Deja armada la que salia.");
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            const std::string armada = m->armada(salida);
            if (armada.empty()) return done(ToolResult::error(ba::i18n::traducir("mcp", "No hay nada armado (scene_preview).")));
            if (const std::string e = m->take(salida, "cut", 0); !e.empty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No se pudo: %1"), {e})));
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "AL AIRE (corte): %1"), {armada})));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "transicion_manual";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "T-bar: transición a mano");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "lleva la transición a mano (T-bar)");
        t.description = QT_TRANSLATE_NOOP("mcp", "Lleva la transicion hacia la escena armada a mano: `t` de 0 a 1 (la palanca). Con `soltar`, "
                        "termina: pasada la mitad queda al aire, si no vuelve. Para un fader de la botonera: "
                        "{\"t\": \"{{valor}}\"} con el fader de 0 a 1.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"t"}},
                         {"properties", {{"t", {{"type", "number"}, {"minimum", 0}, {"maximum", 1}}}, {"soltar", {{"type", "boolean"}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            if (const std::string e = m->tbar(salida, a.value("t", 0.0), a.value("soltar", false)); !e.empty())
                return done(ToolResult::error(e));
            done(ToolResult().data({{"al_aire", m->alAire(salida)}, {"hacia", m->manualHacia(salida)}}));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "preview_al_aire";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "TAKE: sacar al aire la escena armada");
        t.category = "escenas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "pasa el preview al aire");
        t.description = QT_TRANSLATE_NOOP("mcp", "Pasa al aire la escena que estaba ARMADA en preview, con la transición configurada. Deja armada la "
            "que salia, para poder volver de un golpe.");
        t.details = QT_TRANSLATE_NOOP("mcp", "Sin nada armado no hace nada y lo dice: armar primero con `scene_preview`.\n\n"
                    "Que el plano que SALE del aire quede armado es como funciona cualquier mesa: "
                    "despues de un take, volver a lo anterior es un solo take mas.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"transicion", {{"type", "string"}, {"enum", {"cut", "fade", "swipe", "slide", "fade_to_color"}},
                                           {"description", QT_TRANSLATE_NOOP("mcp", "otra transicion solo para este take (si no, la de entrada de la escena o la global)")}}},
                           {"ms", {{"type", "integer"}, {"minimum", 0}, {"maximum", 10000}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            const std::string armada = m->armada(salida);
            if (armada.empty())
                return done(ToolResult::error(
                    ba::i18n::traducir("mcp", "No hay nada armado. Arma el proximo plano con scene_preview {\"name\": ...}.")));
            if (const std::string e = m->take(salida, a.value("transicion", std::string()), a.value("ms", -1)); !e.empty())
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No se pudo: %1"), {e})));
            done(ToolResult::ok(ba::i18n::llenar(ba::i18n::traducir("mcp", "AL AIRE: %1. Queda armada: %2."), {armada, m->armada(salida)})));
        };
        core.addTool(std::move(t));
    }

    // --- La transmisión -------------------------------------------------------------------
    {
        Tool t;
        t.name = "stream_start";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Salir al aire (transmitir)");
        t.category = "salidas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "arranca o cambia la transmisión");
        t.openWorld = true;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "Empieza a transmitir por RTMP. Sin argumentos usa el servidor configurado y la clave de la "
            "variable de entorno. La clave NUNCA se guarda en disco.");
        t.details = QT_TRANSLATE_NOOP("mcp", "Si YA esta transmitiendo: al mismo destino no hace nada (lo dice); a OTRO destino da error "
                    "con `activo_en` (no cambia nada), salvo `cambiar_en_caliente`: true, que corta y arranca al "
                    "nuevo. `destino`: el id de un destino adicional (stream_destinos) o \"todos\": arranca esos, "
                    "ademas del principal (cada destino sale con el programa de SU salida). Con `salida` (otra que la por "
                    "omisión), su transmision principal: ahí `server` y `key` son obligatorios (la clave no se guarda). "
                    "En algunos sistemas una persona tiene que confirmar algo antes de transmitir: si falta, da error y "
                    "dice qué; eso lo confirma la persona en su ventana, no lo des por hecho.");
        t.inputSchema = {
            {"type", "object"},
            {"properties",
             {{"server", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "rtmp://... (opcional).")}}},
              {"key", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "Clave de transmision (solo en memoria).")}}},
              {"cambiar_en_caliente", {{"type", "boolean"}, {"description", QT_TRANSLATE_NOOP("mcp", "estando al aire, pasar a este destino")}}},
              {"destino", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "id de un destino adicional o \"todos\"")}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            if (a.contains("destino")) {
                const std::string e = m->iniciarDestino(a.value("destino", std::string()));
                if (!e.empty()) return done(ToolResult::error(e));
                return done(ToolResult().text(ba::i18n::traducir("mcp", "Destino iniciado.")).data(json{{"destinos", m->destinos()}}));
            }
            // La misma operación del modelo que el botón (el vivo queda en el bus y el histórico).
            // Se contesta con lo que de verdad pasó (el motor la hace en su hilo de salidas).
            const auto igual = std::make_shared<bool>(false);
            const MandoDeAire::Inicio r = m->transmitir(
                salida, a.value("server", std::string()), a.value("key", std::string()), a.value("cambiar_en_caliente", false),
                [done, igual, m](const MandoDeAire::Resultado& x) {
                    if (!x.ok)
                        return done(ToolResult::error(ba::i18n::llenar(
                            ba::i18n::traducir("mcp", "No arranco: %1. Si falta la clave: pasala en `key` o en la variable %2."),
                            {x.error, m->variableClave()})));
                    if (*igual) return done(ToolResult::ok(ba::i18n::traducir("mcp", "Ya estaba transmitiendo a ese destino: no cambio nada.")));
                    done(ToolResult::ok(ba::i18n::traducir("mcp", "Transmitiendo.")));
                });
            if (!r.ok) {
                if (!r.activoEn.empty()) {
                    ToolResult x = ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "Ya esta transmitiendo a %1: NO se cambio nada. Para pasar a "
                                                                                       "este destino: `cambiar_en_caliente`: true "
                                                                                       "(corta un instante)."),
                                                                    {r.activoEn}));
                    x.structured = json{{"activo_en", r.activoEn}};
                    return done(x);
                }
                return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No arranco: %1. Si falta la clave: pasala en `key` o en la "
                                                                               "variable %2."),
                                                           {r.error, m->variableClave()})));
            }
            *igual = r.yaIgual; // la respuesta llega después de esto
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "stream_stop";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Cortar la transmisión");
        t.category = "salidas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "corta la transmisión");
        t.destructive = true;
        t.description =
            QT_TRANSLATE_NOOP("mcp", "BAJA del aire: corta la transmision que esta saliendo. Detiene la transmision en vivo. Con "
            "`destino` (id o \"todos\"), corta solo ese destino adicional y el principal sigue. Con `salida`, la "
            "transmision principal de esa salida (las demás siguen).");
        t.inputSchema = {{"type", "object"}, {"properties", {{"destino", {{"type", "string"}}}}}};
        t.run = [&core, m](const json& a, Done done) {
            if (a.contains("destino")) {
                m->detenerDestino(a.value("destino", std::string()));
                return done(ToolResult::ok(ba::i18n::traducir("mcp", "Destino cortado; el resto sigue.")));
            }
            m->cortarTransmision(core.salidaDe(a));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Transmision detenida.")));
        };
        core.addTool(std::move(t));
    }

    // --- La grabación -----------------------------------------------------------------------
    {
        Tool t;
        t.name = "record_start";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.title = ba::i18n::traducir("mcp", "Grabar");
        t.category = "salidas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "EMPEZAR a grabar el programa en disco, con la carpeta y el formato de la "
                        "configuracion. Es para cuando todavia no se esta grabando.");
        t.run = [&core, m](const json& a, Done done) {
            const std::string salida = core.salidaDe(a);
            if (m->grabacion(salida).value("activa", false))
                return done(ToolResult::ok(ba::i18n::traducir("mcp", "Ya esta grabando.")));
            const json d = m->disco();
            if (d.value("horas", -1.0) >= 0 && d.value("horas", -1.0) < m->discoMinimoH)
                return done(ToolResult::error(ba::i18n::traducir("mcp", "Queda disco para menos de 15 minutos a este bitrate: no se arranca sola. "
                                              "Liberá espacio o que el operador lo arranque desde Salidas.")));
            // La grabación arranca en el hilo de salidas del motor (nadie espera el
            // codificador): se contesta cuando el motor dice lo que pasó (en ESTE hilo, el
            // control), con el archivo que abrió o por qué no.
            const std::string e = m->grabar(salida, [m, d, done](const MandoDeAire::Resultado& x) {
                if (!x.ok)
                    return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "La grabación no arrancó: %1"), {x.error})));
                const std::string& archivo = x.archivo;
                done(ToolResult()
                         .text(ba::i18n::llenar(ba::i18n::traducir("mcp", "Grabando en %1."), {archivo}))
                         .data(json{{"archivo", archivo},
                                    {"contenedor_real", std::filesystem::path(archivo).extension().string()},
                                    {"contenedor_pedido", m->contenedor()},
                                    {"horas_restantes", d.value("horas", -1.0)}}));
            });
            if (!e.empty()) return done(ToolResult::error(ba::i18n::llenar(ba::i18n::traducir("mcp", "No arranco: %1"), {e})));
        };
        core.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "record_stop";
        t.porSalida = true;
        t.hilo = Hilo::Control;
        t.destructive = true;
        t.title = ba::i18n::traducir("mcp", "Detener grabación");
        t.category = "salidas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "corta la grabación");
        t.description = QT_TRANSLATE_NOOP("mcp", "PARA de grabar: cierra el archivo y deja de escribir en disco. Con `salida`, la grabación de esa salida.");
        t.run = [&core, m](const json& a, Done done) {
            m->pararGrabacion(core.salidaDe(a));
            done(ToolResult::ok(ba::i18n::traducir("mcp", "Grabacion detenida.")));
        };
        core.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
