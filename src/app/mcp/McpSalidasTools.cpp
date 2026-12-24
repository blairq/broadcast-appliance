// ============================================================================
// src/app/mcp/McpSalidasTools.cpp — las salidas del aparato, por MCP
//
// docs/planes/PLAN-SALIDAS.md, etapa 3. Cada salida es un operador completo (su
// aire y su armada, su mezcla, sus destinos, su grabación…). Acá están:
//
//   - salida_crear / salida_editar / salida_borrar, por el mismo modelo que la
//     GUI (AppRuntime::crearSalida…): lo que hace el asistente lo ve el operador
//     en el acto (salidas_listar está en McpFoto.cpp: contesta con la interfaz
//     trabada);
//   - ui_salida_activa: cuál maneja la interfaz del operador;
//   - el resumen por salida que usan `status` y `salidas_listar` (uno solo; lo
//     copia la interfaz para ellas, ver McpService::fuentesDeFoto);
//   - lo que el núcleo necesita para las herramientas de salida (Tool::porSalida):
//     qué salidas hay y si una sale (McpCore::setSalidas);
//   - conmutadorDe: el conmutador de la salida de la llamada en curso, para las
//     herramientas de escenas (cada una lo pide acá, ninguna lo resuelve sola).
// ============================================================================

#include "arranque/RuntimeMotor.hpp"
#include "emision/VentanillaMotor.hpp"
#include "diag/Recursos.hpp"
#include "escenas/Conmutador.hpp"
#include "i18n/I18nTexto.hpp"
#include "mcp/McpService.hpp"
#include "mcp/McpToolsCommon.hpp"
#include "ui/RecursosViewModel.hpp"
#include "ui/SalidasViewModel.hpp"
#include "mcp/InterfazMcp.hpp"

namespace ba::app::mcp {

escenas::Conmutador& conmutadorDe(InterfazMcp& vm, const std::string& salida) {
    // callTool ya validó la salida; si justo la borraron, la por omisión (no se cae).
    escenas::Conmutador* c = vm.conmutadores().de(salida);
    return c != nullptr ? *c : vm.conmutadores().porOmision();
}

escenas::Conmutador& conmutadorDe(const McpCore& core, InterfazMcp& vm, const json& args) {
    return conmutadorDe(vm, core.salidaDe(args));
}

json resumenSalidas(const FotoMotor& f) {
    // Lo del motor (parte Equipo) y, de cada salida, lo guardado, la armada y la placa (Salidas).
    json out = json::array();
    for (const json& s : f.equipo.motor.value("salidas", json::array())) {
        const bool porOmision = s.value("por_omision", false);
        const FotoMotor::Salida* x = f.salida(porOmision ? std::string() : s.value("id", std::string()));
        json o = s;
        o["color"] = x != nullptr ? x->color : std::string();
        o["armada"] = x != nullptr ? x->armada : std::string();
        o["codificador"] = x != nullptr ? x->codificador : std::string();
        o["placa"] = x != nullptr ? x->placa : json::object();
        out.push_back(std::move(o));
    }
    return out;
}

void McpService::registerSalidasTools() {
    AppRuntime& rt = rt_;
    InterfazMcp& vm = vm_;
    // Lo que el núcleo necesita para las herramientas de salida: qué salidas hay
    // (para validar `salida`, por id o nombre) y si una sale (la guarda de aire).
    // La lista, la que publica el reloj del motor (se lee desde cualquier hilo: el núcleo
    // valida `salida` en el hilo de la herramienta, F3-03).
    core_.setSalidas([&rt]() { return rt.salidasPublicadas(); },
        [&rt](const std::string& id) { return rt.engine().haySalidaEn(id); });

    const json idProp = {{"type", "string"},
                         {"description", QT_TRANSLATE_NOOP("mcp", "Id de la salida (letras, números, - y _).")}};
    {
        Tool t;
        t.name = "salida_crear";
        t.title = ba::i18n::traducir("mcp", "Crear una salida");
        t.category = "salidas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "Una salida nueva, andando en el acto (con su programa, su preview y su mezcla), hasta el tope. Usa las "
            "mismas entradas y escenas que las demás. Cada salida es otra composición y, al transmitir o grabar, otros "
            "codificadores: la respuesta trae `recursos` (lo de sistema_recursos) y un `aviso` si la máquina ya está "
            "cerca del límite.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"id"}},
                         {"properties",
                          {{"id", idProp},
                           {"nombre", {{"type", "string"}}},
                           {"color", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "#RRGGBB (tally, multiview).")}}}}}};
        t.examples = {R"({"id": "youtube2", "nombre": "YouTube 2", "color": "#2E86DE"})"};
        RecursosViewModel* rec = vm_.recursos();
        // Crearla se le pide al dueño del motor; lo demás, cuando contesta (con la foto al día).
        t.run = [&vm, rec](const json& a, Done done) {
            const std::string id = a.value("id", std::string());
            // La misma operación que la página (SalidasViewModel), con el resultado.
            vm.salidas().crearSalida(
                id, a.value("nombre", id), a.value("color", std::string()),
                [&vm, rec, done](const std::string& e) {
                    if (!e.empty()) return done(ToolResult::error(e));
                    json out{{"salidas", resumenSalidas(vm.ventanilla().foto())}};
                    // El margen de la máquina: el tope lo pone el operador; si aguanta, lo dice esto.
                    if (rec != nullptr) {
                        const json inf = rec->muestreador().informe(0, 1);
                        const json mg = inf.value("margen", json::object());
                        out["recursos"] = {{"estado", inf.value("estado", std::string("desconocido"))}, {"margen", mg}};
                        const std::string estado = inf.value("estado", std::string());
                        const double pct = mg.value("pct", json()).is_number() ? mg["pct"].get<double>() : -1.0;
                        if (estado == "aviso" || estado == "critico" || (pct >= 0 && pct < 20))
                            out["aviso"] = ba::i18n::llenar(
                                ba::i18n::traducir("mcp", "La máquina ya está cerca del límite (%1, margen %2 %): transmitir o "
                                                          "grabar con esta salida puede no dar abasto. Mirá sistema_recursos."),
                                {mg.value("limita", std::string("?")), pct >= 0 ? std::to_string(static_cast<int>(pct)) : "?"});
                    }
                    done(ToolResult().data(out));
                });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "salida_editar";
        t.title = ba::i18n::traducir("mcp", "Cambiar el nombre, el color o el codificador de una salida (o el tope)");
        t.category = "salidas";
        t.clase = Clase::Escritura;
        t.description = QT_TRANSLATE_NOOP("mcp", "`id` con `nombre`, `color` (#RRGGBB) y/o `codificador` (el de video de esa salida: auto, nvenc, qsv, amf, "
            "vaapi, videotoolbox o x264; vacío = el de la configuración; la por omisión usa siempre el de la "
            "configuración; rige desde lo próximo que arranque en ella). `tope` (1 a 16) cambia cuántas salidas "
            "puede tener el aparato (no baja de las que ya hay: borrá alguna antes).");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"id", idProp},
                           {"nombre", {{"type", "string"}}},
                           {"color", {{"type", "string"}}},
                           {"codificador", {{"type", "string"}}},
                           {"tope", {{"type", "integer"}, {"minimum", 1}, {"maximum", 16}}}}}};
        t.examples = {R"({"id": "youtube2", "nombre": "YouTube en inglés"})", R"({"id": "youtube2", "codificador": "x264"})",
                      R"({"tope": 6})"};
        t.run = [&vm](const json& a, Done done) {
            const bool cambia = a.contains("nombre") || a.contains("color") || a.contains("codificador");
            if (!cambia && !a.contains("tope"))
                return done(ToolResult::error(
                    ba::i18n::traducir("mcp", "Falta qué cambiar: `nombre`, `color`, `codificador` o `tope`.")));
            json cambios = json::object();
            for (const char* k : {"nombre", "color", "codificador"})
                if (a.contains(k)) cambios[k] = a[k];
            // La misma operación que la página (en el dueño del motor); la respuesta, con la foto al día.
            vm.salidas().editar(
                a.value("id", std::string()), cambios, a.contains("tope") ? a.value("tope", 0) : -1,
                [&vm, done](const std::string& e) {
                    if (!e.empty()) return done(ToolResult::error(e));
                    const FotoMotor& f = vm.ventanilla().foto();
                    done(ToolResult().data(json{{"tope", f.tope}, {"salidas", resumenSalidas(f)}}));
                });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "salida_borrar";
        t.title = ba::i18n::traducir("mcp", "Borrar una salida");
        t.category = "salidas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "borra una salida (corta lo que sale de ella)");
        t.destructive = true;
        t.description = QT_TRANSLATE_NOOP("mcp", "Para todo lo que sale de ella (transmisiones, grabación, repetición, señal limpia) y la saca. La por "
            "omisión no se borra. Si tiene destinos guardados, `destinos` dice qué pasa con ellos: el id de otra "
            "salida (pasan a ella) o «borrar» (se borran con su clave); sin decirlo no se borra nada y el error dice "
            "cuántos tiene. Preguntale al operador antes de borrarlos.");
        t.inputSchema = {{"type", "object"},
                         {"required", {"id"}},
                         {"properties",
                          {{"id", idProp},
                           {"destinos",
                            {{"type", "string"},
                             {"description", QT_TRANSLATE_NOOP("mcp", "Sus destinos guardados: el id de otra salida o «borrar».")}}}}}};
        t.run = [&vm](const json& a, Done done) {
            vm.salidas().borrar(
                a.value("id", std::string()), a.value("destinos", std::string()),
                [&vm, done](const std::string& e) {
                    if (!e.empty()) return done(ToolResult::error(e));
                    done(ToolResult().data(json{{"salidas", resumenSalidas(vm.ventanilla().foto())}}));
                });
        };
        core_.addTool(std::move(t));
    }
    {
        Tool t;
        t.name = "ocultar_rostros";
        t.porSalida = true;
        t.title = ba::i18n::traducir("mcp", "Tapar las caras en lo que se transmite");
        t.category = "salidas";
        t.clase = Clase::Aire;
        t.porQueAire = QT_TRANSLATE_NOOP("mcp", "cambia qué caras se ven en lo que se transmite");
        t.aireSi = AireSi::AlCambiar;
        t.idempotent = true;
        t.description = QT_TRANSLATE_NOOP("mcp", "Tapa las caras en lo que se transmite, por todas las salidas a la vez (YouTube, Twitch, la vertical): para cuando hay "
            "chicos o gente que no dio permiso. Se analiza en esta computadora. `modo`: «tapar»; «listo» (no "
            "tapa, pero mira: al pasar a «tapar» sale tapado desde el primer cuadro, sin cortar); «apagado». Sin argumentos dice "
            "cómo va. No es infalible: puede escaparse una cara muy lejana, a oscuras o tapada a medias. Decíselo a quien lo pida.");
        t.details = QT_TRANSLATE_NOOP("mcp", "`quienes`: «todos» (de fábrica) o «chicos», que deja ver a los adultos. Ese modo se equivoca: a veces deja ver a un chico. Si hay "
            "chicos sin permiso, usá «todos», y decilo. `personas`: ids de `rostro_listar` que no se tapan cuando se las reconoce sin dudas; "
            "ante la duda se tapan. `ahora.a_la_vista`: cuántas se están dejando ver. `ahora.aviso`: por qué no se puede hacer lo elegido "
            "(entonces se tapa a todos). La grabación queda limpia salvo `grabacion: true` (rige desde la próxima). `ver`: las fuentes que no se tapan, por "
            "ejemplo la cámara de quien da la clase; si otra cámara va encima, ahí se tapa. `detalle: 2` también busca caras "
            "lejanas y usa unas cuatro veces más procesador. Si el detector falla o no llega a tiempo, tapa el cuadro ENTERO: "
            "`ahora.estado` «entero» con el `motivo`. Si ya se transmite sin estar «listo», la transmisión se corta y vuelve "
            "tapada en unos segundos. Vale para todas las salidas, también las que se creen después; `salida` solo elige de cuál "
            "se informa `ahora`, y `salidas` trae las demás. Mientras tapa no sale lo que no se puede tapar: la señal limpia a la red ni subir "
            "una grabación sin tapar. No tapa el programa en la computadora, las pantallas de la sala ni lo que ven los que "
            "entraron por el enlace.");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"modo", {{"type", "string"}, {"enum", {"apagado", "listo", "tapar"}}}},
                           {"grabacion", {{"type", "boolean"}}},
                           {"ver", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                           {"quienes", {{"type", "string"}, {"enum", {"todos", "chicos"}}}},
                           {"personas", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                           {"estilo", {{"type", "string"}, {"enum", {"pixelar", "color"}}}},
                           {"color", {{"type", "string"}, {"description", QT_TRANSLATE_NOOP("mcp", "#RRGGBB")}}},
                           {"detalle", {{"type", "integer"}, {"minimum", 1}, {"maximum", 2}}}}}};
        t.examples = {R"({"modo": "tapar"})", R"({"modo": "tapar", "ver": ["Cámara 1"], "grabacion": false})", R"({"modo": "listo"})"};
        // Solo el motor y la configuración: en el dueño (F3-03).
        t.hilo = Hilo::Control;
        t.run = [this, &rt](const json& a, Done done) {
            const std::string salida = core_.salidaDe(a);
            json cambios = json::object();
            for (const char* k : {"modo", "grabacion", "ver", "quienes", "personas", "estilo", "color", "detalle"})
                if (a.contains(k)) cambios[k] = a[k];
            if (!cambios.empty())
                if (const std::string e = rt.editarSalida(salida, {{"cuidado", cambios}}); !e.empty()) return done(ToolResult::error(e));
            const std::string id = salida.empty() ? std::string(ApiMotor::kSalidaPorOmision) : salida;
            json out = json::object();
            const json todas = rt.salidas();
            json cadaUna = json::array();
            for (const json& s : todas.value("salidas", json::array())) {
                const std::string suya = s.value("id", std::string());
                if (suya == id) out = s.value("cuidado", json::object());
                cadaUna.push_back({{"id", suya}, {"estado", rt.engine().cuidadoEstado(suya).value("estado", std::string("apagado"))}});
            }
            if (cadaUna.size() > 1) out["salidas"] = std::move(cadaUna);
            if (!out.contains("modo")) out["modo"] = "apagado";
            out["salida"] = id;
            out["ahora"] = rt.engine().cuidadoEstado(salida);
            done(ToolResult().data(out));
        };
        core_.addTool(std::move(t));
    }
    // La activa de ESTA interfaz (SalidasViewModel): la que manejan Dirección, Escenas y
    // el Mezclador del operador. No cambia nada de lo que sale ni la salida por omisión
    // de las herramientas (esas siguen con `salida`); se recuerda en Config/interfaz.json.
    {
        Tool t;
        t.name = "ui_salida_activa";
        t.title = ba::i18n::traducir("mcp", "La salida que maneja la interfaz");
        t.category = "interfaz";
        t.clase = Clase::Ui;
        t.idempotent = true;
        t.description = QT_TRANSLATE_NOOP("mcp", "Cambia la salida ACTIVA de la interfaz del operador (la que muestran y manejan Dirección, Escenas y el "
            "Mezclador), con `salida` (id o nombre, como en salidas_listar). Sin `salida`, dice cuál es. No toca lo que "
            "sale ni lo que hacen las demás herramientas: esas usan su `salida` (o la por omisión).");
        t.inputSchema = {{"type", "object"},
                         {"properties",
                          {{"salida",
                            {{"type", "string"},
                             {"description", QT_TRANSLATE_NOOP("mcp", "Id o nombre de la salida (salidas_listar).")}}}}}};
        t.run = [this, &vm](const json& a, Done done) {
            SalidasViewModel& s = vm.salidas();
            if (const std::string pedida = a.value("salida", std::string()); !pedida.empty()) {
                std::string err;
                const std::string id = core_.resolverSalida(pedida, err); // "" = la por omisión
                if (!err.empty()) return done(ToolResult::error(err));
                s.setActiva(QString::fromStdString(id.empty() ? std::string(ApiMotor::kSalidaPorOmision) : id));
            }
            const QVariantMap datos = s.activaDatos();
            done(ToolResult().data(json{{"activa", s.activa().toStdString()},
                                        {"nombre", datos.value("nombre").toString().toStdString()},
                                        {"varias", s.varias()}}));
        };
        core_.addTool(std::move(t));
    }
}

} // namespace ba::app::mcp
