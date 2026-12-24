// ============================================================================
// src/app/arranque/AppSettings.cpp — ver AppSettings.hpp
// ============================================================================

#include "arranque/AppSettings.hpp"
#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"
#include "platform/Paths.hpp"
#include "security/CredentialStore.hpp"
#include "arranque/RutasPortables.hpp"
#include "emision/InputSpecs.hpp"
#include "persist/ColaEscritura.hpp"
#include "persist/Esquema.hpp"
#include "escenas/RefEscena.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include "ipc/LugaresSala.hpp"
#include "ipc/RangoRtc.hpp"

namespace ba::app {

namespace {
/// Hay token del túnel de Cloudflare (entorno o Configuración → Cloudflare).
bool tokenCloudflare() {
    const char* e = std::getenv("BA_TUNNEL_TOKEN");
    if (e != nullptr && *e != '\0') return true;
    return ba::security::CredentialStore::bundle().exists("cloudflare-token");
}

using json = nlohmann::json;
namespace fs = std::filesystem;

template <typename T> T get(const json& j, const char* key, T def) {
    if (!j.is_object() || !j.contains(key)) {
        return def;
    }
    try {
        return j.at(key).get<T>();
    } catch (...) {
        return def;
    }
}

} // namespace

std::string& configRecuperada() {
    static std::string r;
    return r;
}

namespace {

json readJson(const fs::path& path, bool& exists) {
    // Lo último: lo encolado en el escritor si todavía no llegó al disco.
    std::string bytes;
    exists = ba::persist::cola().leer(path, bytes);
    if (!exists) {
        return json::object();
    }
    json j = json::parse(bytes, nullptr, /*allow_exceptions=*/false, /*ignore_comments=*/true);
    if (j.is_discarded() || !j.is_object()) {
        // Dos generaciones: si la actual está rota, la anterior (la que había
        // antes del último guardado) suele estar bien.
        fs::path prev = path;
        prev += ".anterior";
        std::string anterior;
        ba::persist::cola().leer(prev, anterior);
        json pj = json::parse(anterior, nullptr, false, true);
        // El proximo guardado pisaria el archivo roto: se deja una copia para
        // poder recuperar escenas a mano.
        fs::path backup = path;
        backup += ".corrupto";
        ba::persist::cola().escribir(backup, bytes);
        if (pj.is_object()) {
            std::printf("ba-app: %s\n", ba::i18n::llenar(ba::i18n::traducir("config", "%1 no es JSON válido; se cargó la generación anterior (%2)"), {path.string(), prev.string()}).c_str());
            configRecuperada() = path.filename().string();
            return pj;
        }
        std::printf("ba-app: %s\n", ba::i18n::llenar(ba::i18n::traducir("config", "%1 no es JSON válido; se usan valores por defecto (copia en %2)"), {path.string(), backup.string()}).c_str());
        return json::object();
    }
    return j;
}

/// Lo encola en el escritor durable (persist/ColaEscritura.hpp): un corte a mitad
/// nunca deja un archivo roto y el hilo que guarda no toca el disco. Antes de
/// reemplazarlo, la versión que estaba (si era JSON válido) queda como .anterior.
bool writeJson(const fs::path& path, const json& j, std::string* /*err: el escritor reintenta y lo anota*/) {
    ba::persist::Pedido pedido;
    pedido.antes = [path]() {
        std::string actual;
        if (!ba::persist::leerArchivo(path, actual)) return;
        if (json::parse(actual, nullptr, false, true).is_object()) {
            fs::path prev = path;
            prev += ".anterior";
            ba::persist::escribir(prev, actual);
        }
    };
    ba::persist::cola().escribir(path, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n",
                                 std::move(pedido));
    return true;
}

SourceSpec sourceFromJson(const json& s) {
    SourceSpec spec;
    spec.id = get<std::string>(s, "id", "");
    spec.name = get<std::string>(s, "name", spec.id);
    // Lo guardado tiene las rutas relativas a los datos (portable): las de ahora.
    spec.settingsJson = rutasAbsolutas(s.value("settings", json::object())).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    spec.visible = get(s, "visible", true);
    spec.volume = get(s, "volume", 1.0f);
    spec.muted = get(s, "muted", false);
    const json r = s.value("rect", json::array({0.0, 0.0, 1.0, 1.0}));
    if (r.is_array() && r.size() == 4) {
        spec.rect = CanvasRect{r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()};
    }
    const json rc = s.value("recorte", json());
    if (rc.is_array() && rc.size() == 4)
        for (int i = 0; i < 4; ++i)
            spec.recorte[i] = rc[i].is_number() ? rc[i].get<float>() : 0.0f;
    if (s.contains("efectos")) spec.efectos.aplicar(s["efectos"]);
    return spec;
}

json sourceToJson(const SourceSpec& s) {
    json settings = json::parse(s.settingsJson.empty() ? "{}" : s.settingsJson, nullptr, false);
    if (settings.is_discarded()) {
        settings = json::object();
    }
    json j{{"id", s.id},
           {"name", s.name},
           {"settings", rutasRelativas(settings)}, // portable: rutas relativas a los datos
           {"visible", s.visible},
           {"volume", s.volume},
           {"muted", s.muted},
           {"rect", {s.rect.x, s.rect.y, s.rect.w, s.rect.h}}};
    if (s.recorte[0] + s.recorte[1] + s.recorte[2] + s.recorte[3] > 0)
        j["recorte"] = {s.recorte[0], s.recorte[1], s.recorte[2], s.recorte[3]};
    if (!s.efectos.vacio()) j["efectos"] = s.efectos.aJson();
    return j;
}

/// El esquema de app.json (persist/Esquema.hpp):
///   1  lo de antes de versionar: fuentes con los tipos de la época de OBS;
///   2  todas las fuentes con el tipo del motor (inputs::alMotor).
constexpr int kEsquemaApp = 2;
/// gateway.json y launcher.json: el 1 (todavía sin pasos).
constexpr int kEsquemaGateway = 1;
constexpr int kEsquemaLauncher = 1;

/// 1 → 2: cada fuente guardada con un tipo de antes, al del motor (una vez).
void fuentesAlMotor(json& j) {
    const auto pasar = [](json& lista) {
        if (!lista.is_array()) return;
        for (auto& s : lista) {
            SourceSpec spec = sourceFromJson(s);
            if (inputs::alMotor(spec).cambio) s = sourceToJson(spec);
        }
    };
    if (j.contains("scenes") && j["scenes"].is_array())
        for (auto& sc : j["scenes"])
            if (sc.is_object() && sc.contains("sources")) pasar(sc["sources"]);
    if (j.contains("sources")) pasar(j["sources"]); // formato viejo: sin escenas
    if (j.contains("audioInputs")) pasar(j["audioInputs"]);
}

std::string relativeToRoot(const fs::path& p, const fs::path& root) {
    const fs::path rel = p.lexically_relative(root);
    return (!rel.empty() && *rel.begin() != "..") ? rel.generic_string() : p.string();
}

} // namespace

fs::path appConfigPath(const fs::path& dataRoot) { return dataRoot / "Config" / "app.json"; }
fs::path gatewayConfigPath(const fs::path& dataRoot) { return dataRoot / "Config" / "gateway.json"; }
fs::path launcherConfigPath(const fs::path&) {
    // Es de la MÁQUINA (no de la configuración).
    return ba::platform::launcherJsonFor(ba::platform::dataRoot());
}

AppConfig defaultAppConfig(const fs::path& dataRoot) {
    AppConfig c;
    c.rec.directory = (dataRoot / "Recordings").string();
    SceneConfig main;
    main.name = "Principal";
    SourceSpec bg;
    bg.id = "color_source_v3";
    bg.name = "Fondo";
    bg.settingsJson = "{\"color\":4280295456,\"width\":" + std::to_string(c.video.baseWidth) +
                      ",\"height\":" + std::to_string(c.video.baseHeight) + "}"; // del tamaño del lienzo
    main.sources.push_back(bg);
    SourceSpec title;
    title.id = "text_ft2_source_v2";
    title.name = "Titulo";
    title.settingsJson = std::string(R"({"text":"Broadcast Appliance","font":{"face":")") + kDefaultFontFace +
                         R"(","size":96}})";
    title.rect = CanvasRect{0.05f, 0.05f, 0.6f, 0.12f};
    main.sources.push_back(title);
    c.scenes.push_back(main);
    c.currentScene = main.name;
    darIdsAEscenas(c);
    return c;
}

AppConfig loadAppConfig(const fs::path& path, const fs::path& dataRoot, bool sinSesionRemota) {
    bool exists = false;
    json j = readJson(path, exists);
    if (exists) ba::persist::migrar(j, kEsquemaApp, {fuentesAlMotor}, path.filename().string());
    AppConfig c = defaultAppConfig(dataRoot);
    c.configPath = path;
    if (!exists) {
        std::string err;
        if (saveAppConfig(path, c, dataRoot, &err)) {
            std::printf("ba-app: %s\n", ba::i18n::llenar(ba::i18n::traducir("config", "configuración por defecto escrita en %1"), {path.string()}).c_str());
        }
        return c;
    }

    const json video = j.value("video", json::object());
    c.video.baseWidth = get(video, "width", c.video.baseWidth);
    c.video.baseHeight = get(video, "height", c.video.baseHeight);
    c.video.outputWidth = get(video, "outputWidth", c.video.baseWidth);
    c.video.outputHeight = get(video, "outputHeight", c.video.baseHeight);
    // fps: un número (30) o "30000/1001" / "29.97" para las cadencias NTSC.
    if (video.contains("fps") && video["fps"].is_string()) {
        if (!fpsDeTexto(video["fps"].get<std::string>(), c.video.fpsNum, c.video.fpsDen)) c.video.fpsNum = 30, c.video.fpsDen = 1;
    } else {
        c.video.fpsNum = get(video, "fps", 30);
        c.video.fpsDen = 1;
    }
    c.video.formato = get(video, "formato", c.video.formato);
    c.video.color = get(video, "color", c.video.color);
    c.video.rango = get(video, "rango", c.video.rango);
    c.legalizar = get<std::string>(video, "legalizar", "no");
    c.placaReposoS = std::clamp(get(video, "placaReposoS", c.placaReposoS), 5, 3600);
    c.temaWeb = get<std::string>(j.value("web", json::object()), "tema", c.temaWeb);
    {
        const json en = j.value("entradas", json::object());
        c.sinSenalMs = std::clamp(get(en, "sinSenalMs", c.sinSenalMs), 200, 60000);
        c.rearmarSinDatosS = std::clamp(get(en, "rearmarSinDatosS", c.rearmarSinDatosS), 3, 600);
        c.reintentoEntradaMaxMs = std::clamp(get(en, "reintentoMaxMs", c.reintentoEntradaMaxMs), 200, 120000);
    }
    const json mej = video.value("mejora", json::object());
    c.mejora.activa = get(mej, "activa", c.mejora.activa);
    c.mejora.ruido = get(mej, "ruido", c.mejora.ruido);
    c.mejora.color = get(mej, "color", c.mejora.color);
    c.mejora.nitidez = get(mej, "nitidez", c.mejora.nitidez);

    const json enc = j.value("encoder", json::object());
    c.encoder.videoEncoder = get<std::string>(enc, "video", "auto");
    c.encoder.videoBitrateKbps = get(enc, "bitrateKbps", 6000);
    c.encoder.audioBitrateKbps = get(enc, "audioBitrateKbps", 160);
    c.encoder.keyintSec = get(enc, "keyintSec", 2);
    c.encoder.preset = get<std::string>(enc, "preset", "veryfast");
    c.encoder.rateControl = get<std::string>(enc, "rateControl", "CBR");

    const json rec = j.value("record", json::object());
    c.record = get(rec, "enabled", false);
    const fs::path recDir = get<std::string>(rec, "dir", "Recordings");
    c.rec.directory = (recDir.is_absolute() ? recDir : dataRoot / recDir).string();
    c.rec.container = get<std::string>(rec, "container", "mkv");
    c.rec.remuxAlTerminar = get(rec, "remux", true);
    c.rec.calidad = get<std::string>(rec, "calidad", "como_stream");
    c.rec.calidadCrf = get(rec, "crf", 18);
    c.rec.pistas.clear();
    if (rec.contains("pistas") && rec["pistas"].is_array())
        for (const auto& p : rec["pistas"])
            if (p.is_number_integer()) c.rec.pistas.push_back(p.get<int>());
    {
        const std::string copia = get<std::string>(rec, "copiaDir", "");
        c.rec.copiaDir = copia.empty() || fs::path(copia).is_absolute() ? copia : (dataRoot / copia).string();
    }
    c.replaySegundos = get(rec, "replaySegundos", 0);
    c.rec.colchonSeg = std::clamp(get(rec, "colchonSeg", c.rec.colchonSeg), 5, 600);
    {
        const json d = j.value("disco", json::object());
        c.discoApurosS = std::clamp(get(d, "apurosS", c.discoApurosS), 0.5, 60.0);
        c.discoRecuperadoS = std::clamp(get(d, "recuperadoS", c.discoRecuperadoS), 5, 3600);
    }
    c.estudioTopeMs = get(j.value("estudio", json::object()), "topeMs", -1);

    const json st = j.value("stream", json::object());
    c.stream = get(st, "enabled", false);
    c.streamCfg.server = get<std::string>(st, "server", "");
    c.reintentoTransmisionMaxS = std::clamp(get(st, "reintentoMaxS", c.reintentoTransmisionMaxS), 1, 300);
    c.streamKeyEnv = get<std::string>(st, "keyEnv", "BA_STREAM_KEY");

    const json g = j.value("guests", json::object());
    c.guests = std::clamp(get(g, "count", 2), 0, ba::ipc::kMaxInvitados);
    c.guestVideo = get(g, "video", true);
    c.guestAudio = get(g, "audio", true);
    c.guestAudioPreset = get<std::string>(g, "audioPreset", "podium");
    c.returnFeeds = get(j, "returnFeeds", true);
    const json conf = j.value("conference", json::object());
    c.operatorVideo = get<std::string>(conf, "operatorVideo", "");
    c.operatorAudio = get<std::string>(conf, "operatorAudio", "");

    const json tr = j.value("transition", json::object());
    c.transition.type = get<std::string>(tr, "type", "fade");
    c.transition.durationMs = get(tr, "durationMs", 300);
    const json ui = j.value("ui", json::object());
    c.theme = get<std::string>(ui, "theme", "dark");
    c.balistica = get<std::string>(ui, "balistica", "pico");
    // Con otra clave que la de antes («previewWidth») a propósito: aquella se guardaba siempre
    // (960) y no la leía nadie, la vista salía a 1280 igual. Tomarla ahora le achicaría la
    // vista a quien nunca lo pidió.
    c.previewWidth = get(ui, "previewAncho", 1280);
    const json mcp = j.value("mcp", json::object());
    c.mcpEnabled = get(mcp, "enabled", true);
    c.mcpPort = std::clamp(get(mcp, "port", 8790), 1024, 65535);
    c.mcpApproval = get<std::string>(mcp, "approval", "invitados");
    if (c.mcpApproval != "siempre" && c.mcpApproval != "nunca") c.mcpApproval = "invitados";
    c.mcpAprobacionMin = std::clamp(get(mcp, "aprobacionMin", c.mcpAprobacionMin), 1, 240);
    if (j.contains("ajustes") && j["ajustes"].is_object()) c.ajustes = j["ajustes"];
    {
        const json ml = j.value("modeloLocal", json::object());
        c.modeloContexto = std::clamp(get(ml, "contexto", c.modeloContexto), 2048, 262144);
        c.modeloCapasGpu = std::clamp(get(ml, "capasGpu", c.modeloCapasGpu), 0, 999);
    }

    if (j.contains("scenes") && j["scenes"].is_array()) {
        c.scenes.clear();
        for (const auto& sc : j["scenes"]) {
            SceneConfig scene;
            scene.name = get<std::string>(sc, "name", "Escena");
            scene.id = get<std::string>(sc, "id", "");
            scene.folder = get<std::string>(sc, "folder", "");
            scene.protegida = get<bool>(sc, "protegida", false);
            for (const auto& s : sc.value("sources", json::array())) scene.sources.push_back(sourceFromJson(s));
            c.scenes.push_back(scene);
        }
    } else if (j.contains("sources") && j["sources"].is_array()) {
        // Formato viejo: una lista de fuentes sin escenas.
        c.scenes.clear();
        SceneConfig scene;
        scene.name = "Principal";
        for (const auto& s : j["sources"]) {
            scene.sources.push_back(sourceFromJson(s));
        }
        c.scenes.push_back(scene);
    }
    if (sinSesionRemota)
        for (auto& e : c.scenes)
            for (auto& s : e.sources) inputs::remotoALaSala(s);
    if (j.contains("audioInputs") && j["audioInputs"].is_array()) {
        c.audioInputs.clear();
        for (const auto& s : j["audioInputs"]) c.audioInputs.push_back(sourceFromJson(s));
    }
    if (j.contains("gruposAudio") && j["gruposAudio"].is_object())
        for (const auto& [g, v] : j["gruposAudio"].items())
            if (v.is_number()) c.gruposAudio[g] = std::max(0.0f, v.get<float>());
    if (c.scenes.empty()) {
        c.scenes.push_back(SceneConfig{"Principal", {}});
    }
    c.escenasIdsNuevos = darIdsAEscenas(c);
    c.currentScene = get<std::string>(j, "currentScene", c.scenes.front().name);
    if (findScene(c, c.currentScene) == nullptr) {
        c.currentScene = c.scenes.front().name;
    }
    return c;
}

bool saveAppConfig(const fs::path& path, const AppConfig& c, const fs::path& dataRoot, std::string* err) {
    json audioIns = json::array();
    for (const auto& s : c.audioInputs) {
        audioIns.push_back(sourceToJson(s));
    }
    json scenes = json::array();
    for (const auto& sc : c.scenes) {
        json sources = json::array();
        for (const auto& s : sc.sources) {
            sources.push_back(sourceToJson(s));
        }
        json j{{"name", sc.name}, {"id", sc.id}, {"folder", sc.folder}, {"sources", sources}};
        // Solo si esta: un app.json lleno de "protegida": false no dice nada.
        if (sc.protegida) j["protegida"] = true;
        scenes.push_back(std::move(j));
    }
    const json j{
        {ba::persist::kClaveEsquema, kEsquemaApp},
        {"video",
         {{"width", c.video.baseWidth},
          {"height", c.video.baseHeight},
          {"outputWidth", c.video.outputWidth},
          {"outputHeight", c.video.outputHeight},
          {"fps", c.video.fpsDen <= 1 ? json(c.video.fpsNum) : json(textoDeFps(c.video.fpsNum, c.video.fpsDen))},
          {"formato", c.video.formato},
          {"color", c.video.color},
          {"rango", c.video.rango},
          {"legalizar", c.legalizar},
          {"placaReposoS", c.placaReposoS},
          {"mejora",
           {{"activa", c.mejora.activa},
            {"ruido", c.mejora.ruido},
            {"color", c.mejora.color},
            {"nitidez", c.mejora.nitidez}}}}},
        {"encoder",
         {{"video", c.encoder.videoEncoder},
          {"bitrateKbps", c.encoder.videoBitrateKbps},
          {"audioBitrateKbps", c.encoder.audioBitrateKbps},
          {"keyintSec", c.encoder.keyintSec},
          {"preset", c.encoder.preset},
          {"rateControl", c.encoder.rateControl}}},
        {"record",
         {{"enabled", c.record},
          {"dir", relativeToRoot(c.rec.directory, dataRoot)},
          {"container", c.rec.container},
          {"remux", c.rec.remuxAlTerminar},
          {"calidad", c.rec.calidad},
          {"crf", c.rec.calidadCrf},
          {"pistas", c.rec.pistas},
          {"copiaDir", c.rec.copiaDir.empty() ? std::string() : relativeToRoot(c.rec.copiaDir, dataRoot)},
          {"replaySegundos", c.replaySegundos},
          {"colchonSeg", c.rec.colchonSeg}}},
        {"disco", {{"apurosS", c.discoApurosS}, {"recuperadoS", c.discoRecuperadoS}}},
        {"web", {{"tema", c.temaWeb}}},
        {"entradas",
         {{"sinSenalMs", c.sinSenalMs}, {"rearmarSinDatosS", c.rearmarSinDatosS}, {"reintentoMaxMs", c.reintentoEntradaMaxMs}}},
        {"modeloLocal", {{"contexto", c.modeloContexto}, {"capasGpu", c.modeloCapasGpu}}},
        {"stream",
         {{"enabled", c.stream},
          {"server", c.streamCfg.server},
          {"keyEnv", c.streamKeyEnv},
          {"reintentoMaxS", c.reintentoTransmisionMaxS}}},
        {"estudio", {{"topeMs", c.estudioTopeMs}}},
        {"guests",
         {{"count", c.guests},
          {"video", c.guestVideo},
          {"audio", c.guestAudio},
          {"audioPreset", c.guestAudioPreset}}},
        {"returnFeeds", c.returnFeeds},
        {"conference", {{"operatorVideo", c.operatorVideo}, {"operatorAudio", c.operatorAudio}}},
        {"transition", {{"type", c.transition.type}, {"durationMs", c.transition.durationMs}}},
        {"ui", {{"theme", c.theme}, {"previewAncho", c.previewWidth}, {"balistica", c.balistica}}},
        {"mcp", {{"enabled", c.mcpEnabled}, {"port", c.mcpPort}, {"approval", c.mcpApproval}, {"aprobacionMin", c.mcpAprobacionMin}}},
        {"ajustes", *c.ajustes},
        {"scenes", scenes},
        {"audioInputs", audioIns},
        {"gruposAudio", c.gruposAudio},
        {"currentScene", c.currentScene},
    };
    return writeJson(path, j, err);
}

GatewaySettings loadGatewaySettings(const fs::path& path) {
    bool exists = false;
    json j = readJson(path, exists);
    if (exists) ba::persist::migrar(j, kEsquemaGateway, {}, path.filename().string());
    GatewaySettings s;
    s.guests = get(j, "guests", s.guests);
    s.guestsReserva = ba::ipc::reservaValida(get(j, "guestsReserva", s.guestsReserva));
    s.port = get(j, "port", s.port);
    s.bindAddress = get<std::string>(j, "bindAddress", s.bindAddress);
    s.urlHost = get<std::string>(j, "urlHost", s.urlHost);
    s.room = get<std::string>(j, "room", s.room);
    // Venía prendido de fábrica sin token (y sin token no anda): aparecía siempre
    // prendido. Sin token guardado se lee apagado.
    s.tunnel = get(j, "tunnel", s.tunnel) && tokenCloudflare();
    s.tunnelHostname = get<std::string>(j, "tunnelHostname", s.tunnelHostname);
    s.metricsPort = get(j, "metricsPort", s.metricsPort);
    s.programVideoW = get(j, "programVideoW", s.programVideoW);
    s.programVideoH = get(j, "programVideoH", s.programVideoH);
    s.vistasRemotas = get(j, "vistasRemotas", s.vistasRemotas);
    s.sinVideoPlacaMs = get(j, "sinVideoPlacaMs", s.sinVideoPlacaMs);
    s.pinIntentos = get(j, "pinIntentos", s.pinIntentos);
    s.pinBloqueoS = get(j, "pinBloqueoS", s.pinBloqueoS);
    if (j.contains("ajustes") && j["ajustes"].is_object()) s.ajustes = j["ajustes"];
    s.videoW = get(j, "videoW", s.videoW);
    s.videoH = get(j, "videoH", s.videoH);
    s.guestVideoW = get(j, "guestVideoW", s.guestVideoW);
    s.guestVideoH = get(j, "guestVideoH", s.guestVideoH);
    s.adminPort = get(j, "adminPort", s.adminPort);
    s.lobby = get(j, "lobby", s.lobby);
    s.autoIntake = get(j, "autoIntake", s.autoIntake);
    s.lobbySlots = std::clamp(get(j, "lobbySlots", s.lobbySlots), 0, 8);
    s.maxBackstage = std::clamp(get(j, "maxBackstage", s.maxBackstage), 0, 32);
    s.backstagePreviews = std::clamp(get(j, "backstagePreviews", s.backstagePreviews), 0, 8);
    s.maxUploadMB = get(j, "maxUploadMB", s.maxUploadMB);
    s.https = get(j, "https", s.https);
    s.httpsPort = get(j, "httpsPort", s.httpsPort);
    s.rtcPortMin = get(j, "rtcPortMin", s.rtcPortMin);
    s.rtcPortMax = get(j, "rtcPortMax", s.rtcPortMax);
    // El rango por omisión de antes (40000-40099: ~50 sesiones) no lo eligió nadie: el nuevo,
    // que alcanza para el tope de invitados (ipc/RangoRtc). Uno elegido a mano se respeta.
    if (ba::ipc::rangoRtcDeAntes(s.rtcPortMin, s.rtcPortMax)) s.rtcPortMax = static_cast<std::uint16_t>(ba::ipc::kRtcPuertoMax);
    const json w = j.value("wireguard", json::object());
    s.wgEnabled = get(w, "enabled", s.wgEnabled);
    s.wgEndpoint = get<std::string>(w, "endpoint", s.wgEndpoint);
    s.wgServerPublicKey = get<std::string>(w, "serverPublicKey", s.wgServerPublicKey);
    s.wgAddress = get<std::string>(w, "address", s.wgAddress);
    s.wgPublicAddress = get<std::string>(w, "publicAddress", s.wgPublicAddress);
    s.wgKeepalive = get(w, "keepalive", s.wgKeepalive);
    s.wgHttpPort = get(w, "httpPort", s.wgHttpPort);
    s.wgHttpsPort = get(w, "httpsPort", s.wgHttpsPort);
    if (j.contains("proxy") && j["proxy"].is_object()) s.proxy = j["proxy"];
    const json pg = j.value("pinggy", json::object());
    s.pinggyActivo = get(pg, "activo", s.pinggyActivo);
    s.pinggyRegion = get<std::string>(pg, "region", s.pinggyRegion);
    s.pinggyDominioTipo = get<std::string>(pg, "dominioTipo", s.pinggyDominioTipo);
    s.pinggyHost = get<std::string>(pg, "host", s.pinggyHost);
    s.pinggyCnameDestino = get<std::string>(pg, "cnameDestino", s.pinggyCnameDestino);
    s.pinggyPuertoTunel = get(pg, "puertoTunel", s.pinggyPuertoTunel);
    s.pinggyTurn = get(pg, "turn", s.pinggyTurn);
    s.pinggyTurnTcpPuerto = get(pg, "turnTcpPuerto", s.pinggyTurnTcpPuerto);
    s.pinggyTurnUdp = get(pg, "turnUdp", s.pinggyTurnUdp);
    s.pinggyTurnUdpPuerto = get(pg, "turnUdpPuerto", s.pinggyTurnUdpPuerto);
    s.pinggyListaBlanca = get<std::string>(pg, "listaBlanca", s.pinggyListaBlanca);
    return s;
}

bool saveGatewaySettings(const fs::path& path, const GatewaySettings& s, std::string* err) {
    // Se preserva lo que no maneja la interfaz (antes se perdía al guardar: los
    // puertos de WireGuard, lo que se agregó a mano).
    bool exists = false;
    json previo = readJson(path, exists);
    if (!previo.is_object()) previo = json::object();
    json wgPrevio = previo.value("wireguard", json::object());
    json nuevo = json{{"guests", s.guests},
                          {"guestsReserva", ba::ipc::reservaValida(s.guestsReserva)},
                          {"port", s.port},
                          {"bindAddress", s.bindAddress},
                          {"urlHost", s.urlHost},
                          {"room", s.room},
                          {"tunnel", s.tunnel},
                          {"tunnelHostname", s.tunnelHostname},
                          {"metricsPort", s.metricsPort},
                          {"programVideoW", s.programVideoW},
                          {"programVideoH", s.programVideoH},
                          {"vistasRemotas", s.vistasRemotas},
                          {"sinVideoPlacaMs", s.sinVideoPlacaMs},
                          {"pinIntentos", s.pinIntentos},
                          {"pinBloqueoS", s.pinBloqueoS},
                          {"ajustes", *s.ajustes},
                          {"videoW", s.videoW},
                          {"videoH", s.videoH},
                          {"guestVideoW", s.guestVideoW},
                          {"guestVideoH", s.guestVideoH},
                          {"adminPort", s.adminPort},
                          {"lobby", s.lobby},
                          {"autoIntake", s.autoIntake},
                          {"lobbySlots", s.lobbySlots},
                          {"maxBackstage", s.maxBackstage},
                          {"backstagePreviews", s.backstagePreviews},
                          {"maxUploadMB", s.maxUploadMB},
                          {"https", s.https},
                          {"httpsPort", s.httpsPort},
                          {"rtcPortMin", s.rtcPortMin},
                          {"rtcPortMax", s.rtcPortMax},
                          {"wireguard",
                           {{"enabled", s.wgEnabled},
                            {"endpoint", s.wgEndpoint},
                            {"serverPublicKey", s.wgServerPublicKey},
                            {"address", s.wgAddress},
                            {"publicAddress", s.wgPublicAddress},
                            {"keepalive", s.wgKeepalive},
                            {"httpPort", s.wgHttpPort},
                            {"httpsPort", s.wgHttpsPort}}},
                          {"proxy", *s.proxy},
                          {"pinggy",
                           {{"activo", s.pinggyActivo},
                            {"region", s.pinggyRegion},
                            {"dominioTipo", s.pinggyDominioTipo},
                            // Con «la que dé pinggy» el gateway no pide nombre.
                            {"host", s.pinggyDominioTipo == "azar" ? std::string() : s.pinggyHost},
                            {"cnameDestino", s.pinggyCnameDestino},
                            {"puertoTunel", s.pinggyPuertoTunel},
                            {"turn", s.pinggyTurn},
                            {"turnTcpPuerto", s.pinggyTurnTcpPuerto},
                            {"turnUdp", s.pinggyTurnUdp},
                            {"turnUdpPuerto", s.pinggyTurnUdpPuerto},
                            {"listaBlanca", s.pinggyListaBlanca}}}};
    if (wgPrevio.is_object()) {
        wgPrevio.update(nuevo["wireguard"]);
        nuevo["wireguard"] = wgPrevio;
    }
    // Lo de pinggy que no maneja la interfaz (lo agregado a mano) se conserva.
    if (json pgPrevio = previo.value("pinggy", json::object()); pgPrevio.is_object()) {
        pgPrevio.update(nuevo["pinggy"]);
        nuevo["pinggy"] = pgPrevio;
    }
    previo.update(nuevo);
    previo[ba::persist::kClaveEsquema] = kEsquemaGateway;
    return writeJson(path, previo, err);
}

LauncherSettings loadLauncherSettings(const fs::path& path) {
    bool exists = false;
    json j = readJson(path, exists);
    if (exists) ba::persist::migrar(j, kEsquemaLauncher, {}, path.filename().string());
    LauncherSettings s;
    s.shadowCopy = get(j, "shadowCopy", s.shadowCopy);
    s.recoveryUi = get(j, "recoveryUi", s.recoveryUi);
    s.cuelgueS = get(j, "cuelgueS", s.cuelgueS);
    s.graciaArranqueS = get(j, "graciaArranqueS", s.graciaArranqueS);
    s.maxCaidas = get(j, "maxCaidas", s.maxCaidas);
    s.ventanaCaidasMin = get(j, "ventanaCaidasMin", s.ventanaCaidasMin);
    s.reiniciosSinPreguntar = get(j, "reiniciosSinPreguntar", s.reiniciosSinPreguntar);
    s.idioma = get(j, "idioma", s.idioma);
    if (j.contains("ajustes") && j["ajustes"].is_object()) s.ajustes = j["ajustes"];
    return s;
}

bool saveLauncherSettings(const fs::path& path, const LauncherSettings& s, std::string* err) {
    // Se preserva lo que no maneja la interfaz (appArgs/gatewayArgs).
    bool exists = false;
    json j = readJson(path, exists);
    j["shadowCopy"] = s.shadowCopy;
    j["recoveryUi"] = s.recoveryUi;
    j["cuelgueS"] = s.cuelgueS;
    j["graciaArranqueS"] = s.graciaArranqueS;
    j["maxCaidas"] = s.maxCaidas;
    j["ventanaCaidasMin"] = s.ventanaCaidasMin;
    j["reiniciosSinPreguntar"] = s.reiniciosSinPreguntar;
    j["idioma"] = s.idioma;
    j["ajustes"] = *s.ajustes;
    j[ba::persist::kClaveEsquema] = kEsquemaLauncher;
    return writeJson(path, j, err);
}

SceneConfig* findScene(AppConfig& cfg, const std::string& name) {
    // Por el id primero (escenas/RefEscena.hpp), después por el nombre.
    for (auto& s : cfg.scenes)
        if (!s.id.empty() && s.id == name) return &s;
    for (auto& s : cfg.scenes) {
        if (s.name == name) {
            return &s;
        }
    }
    return nullptr;
}

bool darIdsAEscenas(AppConfig& cfg) {
    // Un app.json de antes no tiene ids; uno editado a mano puede repetir alguno.
    std::set<std::string> usados;
    bool dio = false;
    for (auto& s : cfg.scenes) {
        if (s.id.empty() || usados.count(s.id) > 0) {
            dio = true;
            s.id = escenas::nuevoIdEscena([&](const std::string& id) {
                if (usados.count(id) > 0) return true;
                for (const auto& o : cfg.scenes)
                    if (o.id == id) return true;
                return false;
            });
        }
        usados.insert(s.id);
    }
    return dio;
}

} // namespace ba::app
