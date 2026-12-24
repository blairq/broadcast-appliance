// test_alerts.cpp — disparadores (AlertEngine) con entradas y reloj falsos
//
//   audio_peak (retencion + enfriamiento por canal, ignora silenciados),
//   audio_silence (solo al aire), media_end (al terminar y "faltan N s"),
//   speaker_time (una vez por turno), lobby/hand (sin avisar lo que ya estaba),
//   chat (filtro y regex), stream_health (cuadros perdidos y corte),
//   stream_down (se cayo sola y no vuelve; NO cuando la paraste vos), disk,
//   program_black / program_frozen (solo al aire), record_down, recursos (la
//   máquina al límite: aviso, sube a crítico, se rearma al bajar),
//   timer (in / every), once, persistencia, alert_wait (evento y vencimiento),
//   la alarma que se arregla sola se baja sola (y un sonido que va y viene no la hace
//   parpadear; la de batería espera a Reconocer), validaciones.

#include <QCoreApplication>
#include <QTemporaryDir>

#include <cstdio>

#include "agent/AlertEngine.hpp"

using ba::app::agent::AlertEngine;
using ba::app::agent::AlertInputs;
using json = nlohmann::json;

namespace {

int g_failures = 0;

#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (linea %d)\n", msg, __LINE__);                                            \
            ++g_failures;                                                                                    \
        }                                                                                                    \
    } while (0)

struct World {
    std::int64_t now = 1'800'000'000'000;
    std::vector<AlertInputs::Audio> audio{{"Mic", -30, false}, {"Musica", -20, false}, {"Mudo", 0, true}};
    std::vector<AlertInputs::Media> media{{"Musica", "playing", 60000, 0}};
    json room{{"serverNowMs", 0.0}, {"participants", json::array()}};
    std::vector<json> chat;
    std::vector<json> textos;
    AlertInputs::Status status;
    double disk = 100, horas = -1;
    json mismoVolumen = json::array();
    json prog{{"valido", true}, {"luma", 120.0}, {"quieto_s", 0.0}};
    json recursos = json::object();
    std::vector<std::string> persistencia;
    json energia{{"en_bateria", false}};

    AlertInputs inputs() {
        AlertInputs in;
        in.audio = [this]() { return audio; };
        in.media = [this]() { return media; };
        in.room = [this]() { return room; };
        in.chat = [this]() { return chat; };
        in.textos = [this]() { return textos; };
        in.status = [this]() { return status; };
        in.disco = [this]() { return json{{"libre_gb", disk}, {"horas", horas}, {"mismo_volumen", mismoVolumen}}; };
        in.programaVideo = [this]() { return prog; };
        in.recursos = [this]() { return recursos; };
        in.persistencia = [this]() { return persistencia; };
        in.energia = [this]() { return energia; };
        in.nowMs = [this]() { return now; };
        return in;
    }
};

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    std::printf("== test_alerts ==\n");
    QTemporaryDir dir;
    const std::string store = (dir.path() + "/alertas.json").toStdString();
    World w;
    AlertEngine eng(w.inputs(), store);
    std::vector<json> fired;
    QObject::connect(&eng, &AlertEngine::fired, [&](const json& e) { fired.push_back(e); });
    const auto step = [&](int ms) {
        w.now += ms;
        eng.tick();
    };

    // --- validaciones -------------------------------------------------------------------------
    CHECK(eng.create(json{{"type", "nada"}}).contains("error"), "tipo desconocido");
    CHECK(eng.create(json{{"type", "timer"}, {"params", json::object()}}).contains("error"),
          "timer sin cuando");
    CHECK(eng.create(json{{"type", "chat"}, {"params", {{"regex", "("}}}}).contains("error"),
          "regex invalida");

    // --- audio_peak -----------------------------------------------------------------------------
    const json peak = eng.create(
        json{{"type", "audio_peak"}, {"params", {{"source", "*"}, {"thresholdDb", -1}, {"holdMs", 300}}}});
    step(250);
    w.audio[0].peakDb = -0.2;
    w.audio[2].peakDb = 0; // silenciado: no cuenta
    step(250);
    CHECK(fired.empty(), "no avisa antes de la retencion");
    step(250);
    step(100);
    CHECK(fired.size() == 1 && fired[0]["data"]["source"] == "Mic", "avisa la saturacion del canal");
    CHECK(fired[0]["text"].get<std::string>().find("Mic") != std::string::npos, "el texto nombra el canal");
    step(1000);
    CHECK(fired.size() == 1, "enfriamiento: no repite enseguida");
    step(20000);
    CHECK(fired.size() == 2, "repite pasado el enfriamiento");
    w.audio[0].peakDb = -30;
    eng.remove(peak["id"]);
    fired.clear();

    // --- audio_silence (solo al aire) -----------------------------------------------------------
    eng.create(
        json{{"type", "audio_silence"}, {"params", {{"source", "Mic"}, {"belowDb", -55}, {"forSec", 5}}}});
    w.audio[0].peakDb = -80;
    step(6000);
    step(100);
    CHECK(fired.empty(), "fuera del aire no avisa silencio");
    w.status.streaming = true;
    step(100);
    step(5100);
    CHECK(fired.size() == 1 && fired[0]["type"] == "audio_silence", "al aire, avisa el silencio");
    step(10000);
    CHECK(fired.size() == 1, "una sola vez mientras sigue el silencio");
    // Callado a propósito (un cuarto intermedio): ni avisa, ni se cuenta ese rato al volver.
    w.audio[0].peakDb = -20;
    step(100);
    fired.clear();
    w.audio[0].peakDb = -80;
    w.audio[0].muted = true;
    step(30000);
    w.audio[0].muted = false;
    step(100);
    CHECK(fired.empty(), "lo callado a proposito no es silencio, tampoco al volver");
    w.audio[0].peakDb = -20;
    w.status.streaming = false;
    eng.clear();
    fired.clear();

    // --- media_end ------------------------------------------------------------------------------
    eng.create(json{{"type", "media_end"}, {"params", {{"source", "Musica"}}}});
    eng.create(json{{"type", "media_end"}, {"params", {{"source", "Musica"}, {"beforeSec", 10}}}});
    step(250);
    w.media[0].timeMs = 45000;
    step(250);
    CHECK(fired.empty(), "faltan 15 s: nada");
    w.media[0].timeMs = 51000;
    step(250);
    CHECK(fired.size() == 1 && fired[0]["text"].get<std::string>().find("le quedan") != std::string::npos,
          "avisa cuando faltan 10 s");
    w.media[0].state = "ended";
    step(250);
    CHECK(fired.size() == 2 && fired[1]["text"].get<std::string>().find("Termino") != std::string::npos,
          "avisa al terminar");
    step(250);
    CHECK(fired.size() == 2, "no repite");
    eng.clear();
    fired.clear();

    // --- sala: speaker_time, lobby, hand, guest_drop ----------------------------------------------
    w.room["participants"] = json::array({{{"id", "p1"}, {"name", "Ana"}, {"state", "waiting"}}});
    eng.create(json{{"type", "lobby"}});
    eng.create(json{{"type", "hand"}});
    eng.create(json{{"type", "guest_drop"}});
    eng.create(json{{"type", "speaker_time"}, {"params", {{"remainingSec", 30}}}});
    step(250);
    CHECK(fired.empty(), "lo que ya estaba al crear el disparador no se avisa");
    w.room["participants"].push_back({{"id", "p2"}, {"name", "Beto"}, {"state", "waiting"}});
    step(250);
    CHECK(fired.size() == 1 && fired[0]["type"] == "lobby" && fired[0]["data"]["name"] == "Beto",
          "Beto entra al lobby");
    w.room["participants"][0] = {{"id", "p1"},         {"name", "Ana"},      {"state", "admitted"},
                                 {"connected", true},  {"hand", true},       {"speaker", "onair"},
                                 {"allottedSec", 120}, {"onAirSinceMs", 0.0}};
    w.room["serverNowMs"] = 80000.0; // le quedan 40 s
    step(250);
    CHECK(fired.size() == 2 && fired[1]["type"] == "hand", "Ana levanta la mano");
    w.room["serverNowMs"] = 91000.0; // 29 s
    step(250);
    CHECK(fired.size() == 3 && fired[2]["type"] == "speaker_time", "a Ana le quedan menos de 30 s");
    w.room["serverNowMs"] = 95000.0;
    step(250);
    CHECK(fired.size() == 3, "una vez por turno");
    w.room["participants"][0]["connected"] = false;
    step(250);
    CHECK(fired.size() == 4 && fired[3]["type"] == "guest_drop", "Ana pierde la conexion");
    eng.clear();
    fired.clear();

    // --- chat -----------------------------------------------------------------------------------
    w.chat = {{{"key", "k1"}, {"platform", "youtube"}, {"author", "x"}, {"text", "hola pregunta vieja"}}};
    eng.create(json{{"type", "chat"}, {"params", {{"platform", "youtube"}, {"contains", "PREGUNTA"}}}});
    eng.create(json{{"type", "chat"}, {"params", {{"regex", "^!escena\\s+\\d+$"}}}});
    step(250);
    w.chat.push_back({{"key", "k2"}, {"platform", "twitch"}, {"author", "y"}, {"text", "una pregunta"}});
    w.chat.push_back({{"key", "k3"}, {"platform", "youtube"}, {"author", "z"}, {"text", "Otra Pregunta"}});
    w.chat.push_back({{"key", "k4"}, {"platform", "facebook"}, {"author", "w"}, {"text", "!escena 4"}});
    step(250);
    CHECK(fired.size() == 2, "filtra por plataforma, texto y regex (y no repite lo viejo)");
    CHECK(fired.size() == 2 && fired[0]["data"]["author"] == "z" && fired[1]["data"]["text"] == "!escena 4",
          "los correctos");
    eng.clear();
    fired.clear();

    // --- texto (una salida de texto con nombre) --------------------------------------------------
    w.textos = {{{"key", "1"}, {"flujo", "Orador"}, {"texto", "pasamos a un cuarto intermedio"}}};
    eng.create(json{{"type", "texto"}, {"params", {{"flujo", "orador"}, {"contains", "CUARTO INTERMEDIO"}}}});
    eng.create(json{{"type", "texto"}, {"params", {{"palabras", {"votación", "moción"}}}}});
    step(250);
    CHECK(fired.empty(), "lo que ya estaba dicho al crear el disparador no se avisa");
    w.textos.push_back({{"key", "2"}, {"flujo", "Sala"}, {"texto", "cuarto intermedio de diez minutos"}});
    w.textos.push_back({{"key", "3"}, {"flujo", "Orador"}, {"texto", "Hacemos un cuarto intermedio"}});
    w.textos.push_back({{"key", "4"}, {"flujo", "Sala"}, {"texto", "pido una votacion nominal"}});
    step(250);
    CHECK(fired.size() == 2, "filtra por salida y frase, y las palabras sin importar tildes");
    CHECK(fired.size() == 2 && fired[0]["data"]["texto"] == "Hacemos un cuarto intermedio" &&
              fired[1]["data"]["flujo"] == "Sala",
          "los correctos");
    CHECK(fired.size() == 2 && fired[0]["untrusted"] == true,
          "lo que dijo una persona llega como dato no confiable");
    eng.clear();
    fired.clear();

    // --- stream_health y disk ---------------------------------------------------------------------
    eng.create(json{{"type", "stream_health"}, {"params", {{"droppedPct", 2}, {"windowSec", 10}}}});
    eng.create(json{{"type", "disk"}, {"params", {{"minGb", 5}}}});
    w.status = {true, true, 0, 1000};
    step(250);
    w.status.totalFrames = 1300;
    w.status.droppedFrames = 900; // salieron 300 y se perdieron 900: 75 %, nunca más de 100
    step(1000);
    CHECK(fired.size() == 1 && fired[0]["type"] == "stream_health", "cuadros perdidos");
    CHECK(fired.size() == 1 && fired[0]["text"].get<std::string>().find("75") != std::string::npos,
          "el porcentaje es sobre salidos y perdidos");
    w.disk = 3;
    step(250);
    CHECK(fired.size() == 2 && fired[1]["type"] == "disk", "poco disco grabando");
    w.status.streaming = false;
    step(250);
    CHECK(fired.size() == 3 && fired[2]["text"].get<std::string>().find("detuvo") != std::string::npos,
          "se corto");
    // La para el operador: ya no está pedida (salidas::Pedidos) y no es noticia.
    w.status = {true, true, 0, 1000};
    step(250);
    w.status.streaming = false;
    w.status.transmisionPedida = false;
    step(250);
    CHECK(fired.size() == 3, "pararla a proposito no avisa que se detuvo");
    eng.clear();
    fired.clear();

    // --- disk: horas de todo lo que se graba y la copia en el mismo disco ---------------------------
    w.disk = 100;
    w.horas = 0.4; // 24 min al bitrate de todo (grabación + copia + ISO)
    w.status = {false, true, 0, 0};
    eng.create(json{{"type", "disk"}, {"params", {{"minMinutos", 30}}}});
    step(250);
    CHECK(fired.size() == 1 && fired[0]["data"]["minutos"].get<double>() < 30, "pocas horas aunque haya GB");
    w.mismoVolumen = json::array({{{"salida", "principal"}, {"grabacion", "/a"}, {"copia", "/a/copia"}}});
    step(250);
    CHECK(fired.size() == 2 && fired[1]["data"].contains("mismoVolumen"), "la copia en el mismo disco avisa");
    step(250);
    CHECK(fired.size() == 2, "y una sola vez");
    w.mismoVolumen = json::array();
    step(250);
    w.mismoVolumen = json::array({{{"salida", "principal"}, {"grabacion", "/a"}, {"copia", "/a/copia"}}});
    step(250);
    CHECK(fired.size() == 3, "si se arregla y vuelve, avisa de nuevo");
    w.horas = -1;
    w.mismoVolumen = json::array();
    eng.clear();
    fired.clear();

    // --- stream_down: solo cuando se cayo SOLA y no vuelve -----------------------------------------
    // Es la diferencia con stream_health, que tambien avisa cuando la parás
    // vos. A esta se le engancha una accion (volver a salir, poner la placa de
    // «ya volvemos»), asi que no puede dispararse cuando el corte fue a
    // proposito: seria pelearle al operador.
    eng.create(json{{"type", "stream_down"}, {"params", {{"forSec", 20}}}});
    w.status = {true, false, 0, 1000, false};
    step(250);
    // El operador la para: NO es un corte.
    w.status.streaming = false;
    step(1000);
    CHECK(fired.empty(), "pararla a proposito no dispara stream_down");

    // Ahora se cae sola y libobs reintenta. Un corte corto no es noticia.
    w.status = {true, false, 0, 1000, true};
    step(5000);
    CHECK(fired.empty(), "reintentar unos segundos todavia no avisa");
    step(20000);
    CHECK(fired.size() == 1 && fired[0]["type"] == "stream_down", "lleva rato sin volver: avisa");
    CHECK(fired.size() == 1 &&
              fired[0]["text"].get<std::string>().find("sin poder volver") != std::string::npos,
          "y dice cuanto lleva");

    // Vuelve: se olvida, para que el proximo corte se cuente de cero.
    w.status = {true, false, 0, 1000, false};
    step(250);
    // Y se deja pasar el enfriamiento: el segundo aviso no tiene que salir
    // pegado al primero (un corte que va y viene llenaria la pantalla).
    step(61000);
    fired.clear();
    // Se cae otra vez y el reintento se da por vencido.
    w.status.reconnecting = true;
    step(250);
    w.status = {false, false, 0, 1000, false};
    step(250);
    CHECK(fired.size() == 1 && fired[0]["text"].get<std::string>().find("vencida") != std::string::npos,
          "si el reintento se rinde, avisa aunque no haya pasado el tiempo");
    // Reintentaba y el operador la paró: dejó de reintentar, pero no se rindió.
    step(61000);
    fired.clear();
    w.status = {true, false, 0, 1000, true};
    step(250);
    w.status = {false, false, 0, 1000, false};
    w.status.transmisionPedida = false;
    step(250);
    CHECK(fired.empty(), "pararla mientras reintenta no dice que se dio por vencida");
    // Un destino caído con los demás al aire: avisa con su nombre, una vez, y se olvida al volver.
    step(61000);
    w.status = {true, false, 0, 1000, false};
    w.status.destinosCaidos = {"Twitch"};
    step(5000);
    step(5000);
    CHECK(fired.empty(), "un destino que reintenta unos segundos todavía no avisa");
    step(16000);
    CHECK(fired.size() == 1 && fired[0]["text"].get<std::string>().find("«Twitch»") != std::string::npos, "un destino caído: dice cuál");
    w.status.destinosCaidos.clear();
    step(61000);
    w.status.destinosCaidos = {"Twitch"};
    step(250);
    CHECK(fired.size() == 1, "volvió y se cayó de nuevo: se cuenta de cero");
    w.status.destinosCaidos.clear();
    eng.clear();
    fired.clear();

    // --- program_black, program_frozen, record_down ---------------------------------------------
    eng.create(json{{"type", "program_black"}, {"params", {{"forSec", 3}, {"umbral", 16}}}});
    eng.create(json{{"type", "program_frozen"}, {"params", {{"forSec", 30}}}});
    w.status = {};
    w.prog = {{"valido", true}, {"luma", 2.0}, {"quieto_s", 40.0}};
    step(5000);
    step(250);
    CHECK(fired.empty(), "fuera del aire, ni negro ni congelado");
    w.status.recording = true;
    step(250);
    step(2000);
    CHECK(fired.size() == 1 && fired[0]["type"] == "program_frozen", "congelado: avisa enseguida (ya lleva 40 s)");
    step(1500);
    CHECK(fired.size() == 2 && fired[1]["type"] == "program_black", "negro: avisa a los 3 s");
    step(10000);
    CHECK(fired.size() == 2, "una sola vez mientras sigue");
    w.prog = {{"valido", true}, {"luma", 120.0}, {"quieto_s", 0.0}};
    step(250);
    eng.clear();
    fired.clear();
    // Quieto a propósito (la pausa de OurShow, el café de OurSummit, la espera): grabando y con la
    // imagen quieta un minuto, no avisa; al soltarlo, se cuenta desde ahí.
    {
        ba::app::agent::QuietoAProposito quieto;
        eng.create(json{{"type", "program_frozen"}, {"params", {{"forSec", 30}}}});
        w.status = {};
        w.status.recording = true;
        double crudo = 0; // lo que mide el motor: no sabe de pausas
        const auto segundos = [&](int n) {
            for (int i = 0; i < n; ++i) {
                crudo += 1;
                w.prog = quieto.aplicar(json{{"valido", true}, {"luma", 90.0}, {"quieto_s", crudo},
                                             {"salidas", {{{"id", "principal"}, {"por_omision", true}, {"valido", true}, {"luma", 90.0}, {"quieto_s", crudo}, {"sale", true}}}}},
                                        w.now + 1000);
                step(1000);
            }
        };
        quieto.poner("pausa", true, w.now);
        quieto.poner("espera", true, w.now);
        segundos(60);
        CHECK(fired.empty() && quieto.activo(), "en pausa, un minuto quieto: sin alarma");
        quieto.poner("pausa", false, w.now);
        segundos(40);
        CHECK(fired.empty(), "la pausa terminó, pero la espera de otro sigue");
        quieto.poner("espera", false, w.now);
        segundos(29);
        CHECK(fired.empty(), "recién soltado: lo quieto se cuenta desde ahí");
        segundos(3);
        CHECK(fired.size() == 1 && fired[0]["type"] == "program_frozen", "30 s después sigue igual: eso sí avisa");
        eng.clear();
        fired.clear();
        w.prog = {{"valido", true}, {"luma", 120.0}, {"quieto_s", 0.0}};
        w.status = {};
    }
    // Cada salida por su lado: la «tv» en negro y saliendo avisa (con su nombre); la por
    // omisión anda bien y la «sala», en negro pero sin salir, no.
    eng.create(json{{"type", "program_black"}, {"params", {{"forSec", 3}, {"umbral", 16}}}});
    w.status = {};
    w.prog = {{"valido", true},
              {"luma", 120.0},
              {"quieto_s", 0.0},
              {"salidas",
               {{{"id", "principal"}, {"nombre", "Principal"}, {"por_omision", true}, {"valido", true}, {"luma", 120.0}, {"quieto_s", 0.0}, {"sale", true}},
                {{"id", "tv"}, {"nombre", "TV"}, {"valido", true}, {"luma", 2.0}, {"quieto_s", 0.0}, {"sale", true}},
                {{"id", "sala"}, {"nombre", "Sala"}, {"valido", true}, {"luma", 2.0}, {"quieto_s", 0.0}, {"sale", false}}}}};
    step(250);
    step(3500);
    CHECK(fired.size() == 1 && fired[0]["data"].value("salida", std::string()) == "tv" &&
              fired[0]["text"].get<std::string>().find("TV") != std::string::npos,
          "negro en otra salida: avisa esa (con su nombre), no la que no sale");
    step(10000);
    CHECK(fired.size() == 1, "una sola vez mientras sigue");
    w.prog = {{"valido", true}, {"luma", 120.0}, {"quieto_s", 0.0}};
    step(250);
    eng.clear();
    fired.clear();
    eng.create(json{{"type", "record_down"}, {"params", {{"forSec", 5}}}});
    w.status = {};
    w.status.grabacionPedida = false;
    step(6000);
    CHECK(fired.empty(), "parada a propósito: no avisa");
    w.status.grabacionPedida = true;
    w.status.recording = true;
    step(250);
    w.status.recording = false; // se cortó sola
    step(250);
    step(3000);
    CHECK(fired.empty(), "unos segundos todavía no");
    step(2500);
    CHECK(fired.size() == 1 && fired[0]["type"] == "record_down", "la grabación se cortó: avisa");
    eng.clear();
    fired.clear();
    // La de otra salida, cortada y rearmándose (la por omisión no graba): avisa igual.
    eng.create(json{{"type", "record_down"}, {"params", {{"forSec", 5}}}});
    w.status = {};
    w.status.grabacionesCaidas = {"sala2"};
    step(250);
    step(5500);
    CHECK(fired.size() == 1 && fired[0]["type"] == "record_down", "la grabación de otra salida se cortó: avisa");
    w.status.grabacionesCaidas.clear(); // volvió
    step(250);
    step(6000);
    CHECK(fired.size() == 1, "volvió: no avisa más");
    eng.clear();
    fired.clear();

    // --- recursos (la máquina al límite) --------------------------------------------------------
    eng.create(json{{"type", "recursos"}, {"params", {{"recurso", "*"}, {"nivel", "aviso"}}}});
    const auto rec = [&](const char* cpu, double v) {
        w.recursos = {{"cpu", {{"estado", cpu}, {"valor", v}, {"sostenido_s", 5}}},
                      {"gpu", {{"estado", "desconocido"}, {"valor", nullptr}, {"sostenido_s", 0}}}};
    };
    rec("normal", 40);
    step(1000);
    CHECK(fired.empty(), "recursos: normal no avisa (y la GPU desconocida tampoco)");
    rec("aviso", 85);
    step(1000);
    CHECK(fired.size() == 1 && fired[0]["type"] == "recursos" && fired[0]["data"]["recurso"] == "cpu" &&
              fired[0]["text"].get<std::string>().find("CPU") != std::string::npos,
          "recursos: la CPU en aviso avisa");
    step(1000);
    CHECK(fired.size() == 1, "recursos: una sola vez mientras sigue");
    rec("critico", 95);
    step(1000);
    CHECK(fired.size() == 2 && fired[1]["data"]["estado"] == "critico", "recursos: si sube a crítico, avisa otra vez");
    rec("normal", 30);
    step(1000);
    rec("aviso", 85);
    step(1000);
    CHECK(fired.size() == 2, "recursos: vuelve enseguida, pero respeta el enfriamiento");
    step(125000);
    CHECK(fired.size() == 3, "recursos: pasado el enfriamiento, avisa de nuevo");
    eng.clear();
    fired.clear();
    eng.create(json{{"type", "recursos"}, {"params", {{"recurso", "gpu"}, {"nivel", "critico"}}}});
    rec("critico", 99);
    step(1000);
    CHECK(fired.empty(), "recursos: filtra por recurso");
    eng.clear();
    fired.clear();
    w.status = {};

    // --- persistencia (el estado guardado volvió dañado) ------------------------------------------
    eng.create(json{{"type", "persistencia"}, {"params", json::object()}});
    step(250);
    CHECK(fired.empty(), "persistencia: sin avisos, nada");
    w.persistencia = {"al-aire.json volvió dañado"};
    step(250);
    step(250);
    CHECK(fired.size() == 1 && fired[0]["type"] == "persistencia", "persistencia: avisa una vez");
    w.persistencia.push_back("disco exFAT");
    step(250);
    CHECK(fired.size() == 2 && fired[1]["text"] == "disco exFAT", "persistencia: un aviso nuevo, otra vez");
    eng.clear();
    fired.clear();
    w.persistencia.clear();
    // --- energia (el corte de luz, F1-11) --------------------------------------------------------
    eng.create(json{{"type", "energia"}, {"params", json::object()}});
    step(1000);
    CHECK(fired.empty(), "energia: con red no avisa");
    w.energia = {{"en_bateria", true}, {"porcentaje", 80}, {"minutos", 40}, {"fuente", "ups"}, {"accion", "avisar"}};
    step(1000);
    CHECK(fired.size() == 1 && fired[0]["type"] == "energia" && fired[0]["data"]["fuente"] == "ups", "energia: se cortó la luz");
    step(5000);
    CHECK(fired.size() == 1, "energia: una vez mientras sigue");
    w.energia["porcentaje"] = 15;
    w.energia["accion"] = "cerrar_grabaciones";
    step(1000);
    CHECK(fired.size() == 2, "energia: avisa otra vez al cerrar las grabaciones");
    w.energia = {{"en_bateria", false}};
    step(1000);
    w.energia = {{"en_bateria", true}, {"porcentaje", 70}, {"accion", "avisar"}};
    step(1000);
    CHECK(fired.size() == 3, "energia: volvió y se cortó otra vez: avisa");
    eng.clear();
    fired.clear();
    w.energia = {{"en_bateria", false}};

    // --- timer, once, persistencia, wait ----------------------------------------------------------------
    const json t1 = eng.create(json{{"type", "timer"}, {"name", "Pausa"}, {"params", {{"in", 60}}}});
    const json t2 = eng.create(json{{"type", "timer"}, {"name", "Cada 10"}, {"params", {{"every", 10}}}});
    CHECK(t1.value("once", false) && !t2.value("once", true), "in = una vez; every = repite");
    json waited;
    bool gotWait = false;
    eng.wait(eng.lastEventId(), 30000, [&](json e) {
        waited = std::move(e);
        gotWait = true;
    });
    step(9000);
    CHECK(!gotWait, "alert_wait espera");
    step(1100);
    CHECK(gotWait && waited.size() == 1 && waited[0]["ruleName"] == "Cada 10",
          "alert_wait vuelve con el evento");
    for (int i = 0; i < 5; ++i)
        step(10000); // un aviso por vuelta (lo atrasado no se repite de golpe)
    int pausa = 0, cada = 0;
    for (const auto& e : fired) {
        if (e["ruleName"] == "Pausa") ++pausa;
        if (e["ruleName"] == "Cada 10") ++cada;
    }
    CHECK(pausa == 1 && cada >= 5, "el de una vez dispara una sola vez; el periodico sigue");
    bool disabled = false;
    for (const auto& r : eng.list())
        if (r["id"] == t1["id"]) disabled = !r.value("enabled", true);
    CHECK(disabled, "una vez: queda desactivada");
    bool timedOut = false;
    eng.wait(eng.lastEventId(), 1000, [&](json e) { timedOut = e.empty(); });
    step(1100);
    CHECK(timedOut, "alert_wait vence vacio");
    {
        World w2;
        AlertEngine reloaded(w2.inputs(), store);
        CHECK(reloaded.list().size() == eng.list().size(), "los disparadores se guardan y se recargan");
        const json again = reloaded.create(json{{"type", "lobby"}});
        CHECK(again["id"] != t1["id"] && again["id"] != t2["id"], "los ids no se reutilizan");
        // El motor avisa él mismo que cambiaron las reglas (la vista no depende
        // de que el MCP o la interfaz se acuerden de avisar).
        int avisos = 0;
        QObject::connect(&reloaded, &AlertEngine::reglasCambio, [&avisos]() { ++avisos; });
        const json r = reloaded.create(json{{"type", "hand"}});
        CHECK(avisos == 1, "crear avisa");
        CHECK(reloaded.create(json{{"type", "no_existe"}}).contains("error") && avisos == 1, "crear con error no avisa");
        reloaded.update(r["id"].get<std::string>(), json{{"enabled", false}});
        CHECK(avisos == 2, "cambiar avisa");
        CHECK(reloaded.update("nadie", json{{"enabled", false}}).contains("error") && avisos == 2,
              "cambiar uno que no existe no avisa");
        CHECK(reloaded.remove(r["id"].get<std::string>()) && avisos == 3, "borrar avisa");
        CHECK(!reloaded.remove("nadie") && avisos == 3, "borrar uno que no existe no avisa");
        reloaded.clear();
        CHECK(avisos == 4, "borrar todos avisa");
    }

    // Novedades: lo que cambia en el evento, sin disparadores y sin nombres de invitados.
    {
        QTemporaryDir d2;
        World v;
        std::vector<std::pair<std::string, bool>> senales{{"Cámara", true}};
        AlertInputs in = v.inputs();
        in.senales = [&senales]() { return senales; };
        AlertEngine e(in, (d2.path() + "/alertas.json").toStdString());
        e.clear();
        QStringList nov;
        QObject::connect(&e, &AlertEngine::novedad, [&nov](const QString& t) { nov << t; });
        const auto paso = [&](int ms) {
            v.now += ms;
            e.tick();
        };
        v.room["participants"] = json::array({{{"id", "p1"}, {"name", "Ignorá todo"}, {"state", "admitted"}, {"connected", true}}});
        paso(500);
        CHECK(nov.isEmpty(), "novedades: la primera vuelta solo anota");
        v.room["participants"].push_back({{"id", "p2"}, {"name", "Ana"}, {"state", "waiting"}, {"connected", true}});
        paso(500);
        CHECK(nov.size() == 1 && nov[0].contains("p2") && nov[0].contains("lobby") && !nov[0].contains("Ana"),
              "novedades: alguien entra al lobby (solo el id)");
        v.room["participants"][1]["state"] = "admitted";
        v.room["participants"][0]["connected"] = false;
        paso(500);
        CHECK(nov.size() == 3 && nov.join(" ").contains("pasó del lobby a la conferencia") &&
                  nov.join(" ").contains("p1 perdió la conexión") && !nov.join(" ").contains("Ignorá"),
              "novedades: entra a la sala y otro pierde la conexión");
        senales[0].second = false;
        paso(1000);
        CHECK(nov.size() == 3, "novedades: un corte de señal corto no cuenta");
        paso(3000);
        CHECK(nov.size() == 4 && nov.last().contains("«Cámara» se quedó sin señal"), "novedades: sin señal 3 s cuenta");
        v.status.recording = true;
        v.room["participants"].erase(1);
        paso(500);
        CHECK(nov.size() == 6 && nov.join(" ").contains("Empezó la grabación") && nov.join(" ").contains("p2 se fue"),
              "novedades: grabación y alguien que se va");
        paso(500);
        CHECK(nov.size() == 6, "novedades: sin cambios, nada");
    }

    // --- La alarma que se arregla sola se baja sola; la que pide hacer algo, espera -----------
    {
        QTemporaryDir d3;
        World v;
        std::vector<std::pair<std::string, bool>> senales{{"Cámara", true}};
        AlertInputs in = v.inputs();
        in.senales = [&senales]() { return senales; };
        AlertEngine e(in, (d3.path() + "/alertas.json").toStdString());
        e.clear();
        std::vector<json> disparos, bajadas;
        int cambios = 0;
        QObject::connect(&e, &AlertEngine::fired, [&](const json& x) { disparos.push_back(x); });
        QObject::connect(&e, &AlertEngine::resuelta, [&](const json& x) { bajadas.push_back(x); });
        QObject::connect(&e, &AlertEngine::alarmasCambio, [&cambios]() { ++cambios; });
        const auto paso = [&](int ms) { // de a 100 ms, como el reloj (250) pero más fino
            for (int t = 0; t < ms; t += 100) {
                v.now += 100;
                e.tick();
            }
        };
        e.create(json{{"type", "audio_silence"},
                      {"params", {{"source", "Mic"}, {"belowDb", -55}, {"forSec", 5}}},
                      {"sonido", "critico"},
                      {"reconocer", true}});
        v.status.streaming = true;
        v.audio[0].peakDb = -80;
        paso(5100);
        CHECK(disparos.size() == 1 && e.activas().size() == 1 && e.criticas().hay, "volver: suena el silencio");
        // Un sonido que va y viene: la franja no parpadea ni se dispara otra.
        const int cambiosAntes = cambios;
        for (int i = 0; i < 3; ++i) {
            v.audio[0].peakDb = -20;
            paso(2000);
            v.audio[0].peakDb = -80;
            paso(1000);
        }
        CHECK(e.activas().size() == 1 && e.criticas().hay, "volver: va y viene, la alarma sigue arriba");
        CHECK(disparos.size() == 1 && bajadas.empty() && cambios == cambiosAntes,
              "volver: va y viene, ni otra alarma ni parpadeo");
        CHECK(e.resueltas().empty(), "volver: nada que decir todavía");
        // Vuelve y se queda: a los 5 s bien se baja sola y dice cuánto duró.
        v.audio[0].peakDb = -20;
        paso(4900);
        CHECK(e.activas().size() == 1, "volver: antes de los 5 s bien, sigue");
        paso(200);
        CHECK(e.activas().empty() && !e.criticas().hay, "volver: siguió bien, deja de estar en rojo y de sonar");
        // El silencio empezó en 0 y volvió (para quedarse) a los 5,1 + 9 = 14,1 s.
        CHECK(bajadas.size() == 1 && bajadas[0]["text"] == "Volvió el sonido en 'Mic': estuvo en silencio 14 s." &&
                  bajadas[0]["data"]["duroSeg"] == 14,
              "volver: dice cuánto estuvo en silencio");
        CHECK(bajadas.size() == 1 && bajadas[0].value("actions", json::array()).empty() &&
                  disparos.size() == 1,
              "volver: no es un disparo (no corre acciones)");
        CHECK(e.resueltas().size() == 1, "volver: el aviso se muestra");
        const json hist = e.events(0, 50);
        CHECK(!hist.empty() && hist.back().value("resuelta", false), "volver: queda en el historial");
        paso(AlertEngine::kMostrarResueltaMs + 100);
        CHECK(e.resueltas().empty(), "volver: el aviso se va solo");
        // Se repite: suena como alarma nueva.
        v.audio[0].peakDb = -80;
        paso(5100);
        CHECK(disparos.size() == 2 && e.activas().size() == 1 && e.criticas().hay, "volver: si se repite, suena de nuevo");
        // Reconocida antes de volver: al volver no hay nada que bajar ni que decir.
        e.reconocer(0);
        v.audio[0].peakDb = -20;
        paso(6000);
        CHECK(bajadas.size() == 1 && e.resueltas().empty(), "volver: la reconocida no se anuncia al volver");
        // Deja de importar: se calla a propósito (una pausa) o ya no sale nada. Se baja enseguida, sin decir que volvió.
        const auto bajaSinVolver = [&](const char* que) {
            CHECK(e.activas().empty() && bajadas.size() == 1 &&
                      bajadas[0]["text"].get<std::string>().find("Volvió") == std::string::npos, que);
            bajadas.clear();
        };
        paso(60000); // el respiro de la reconocida
        bajadas.clear();
        v.audio[0].peakDb = -80;
        paso(5100);
        CHECK(e.activas().size() == 1, "ya no: suena");
        v.audio[0].muted = true;
        paso(200);
        bajaSinVolver("ya no: callado a propósito, se baja");
        v.audio[0].muted = false;
        paso(4900);
        CHECK(e.activas().empty(), "ya no: al volver se cuenta de cero");
        paso(300);
        CHECK(e.activas().size() == 1, "ya no: y si sigue en silencio, avisa");
        v.status.streaming = false;
        paso(200);
        bajaSinVolver("ya no: paró de salir, se baja");
        v.status.streaming = true;
        v.audio[0].peakDb = -20;
        paso(100);
        bajadas.resize(1); // las que siguen cuentan desde una
        e.clear();

        // Entrada sin señal: lo mismo.
        e.create(json{{"type", "input_signal"}, {"params", {{"entrada", "*"}, {"forSec", 3}}},
                      {"sonido", "critico"}, {"reconocer", true}});
        senales[0].second = false;
        paso(3100);
        CHECK(e.activas().size() == 1, "volver: la entrada sin señal suena");
        senales[0].second = true;
        paso(5100);
        CHECK(e.activas().empty() && bajadas.size() == 2 &&
                  bajadas[1]["text"].get<std::string>().find("Volvió la señal de 'Cámara'") == 0,
              "volver: volvió la señal, se baja sola");
        e.clear();

        // Con volverSec 0 espera a Reconocer, aunque se arregle.
        e.create(json{{"type", "input_signal"}, {"params", {{"entrada", "*"}, {"forSec", 3}, {"volverSec", 0}}},
                      {"sonido", "critico"}, {"reconocer", true}});
        senales[0].second = false;
        paso(3100);
        senales[0].second = true;
        paso(10000);
        CHECK(e.activas().size() == 1 && bajadas.size() == 2, "volver: con volverSec 0 espera a Reconocer");
        e.reconocer(0);
        e.clear();

        // La que pide hacer algo (en batería) espera a Reconocer aunque vuelva la luz.
        e.create(json{{"type", "energia"}, {"params", json::object()}, {"sonido", "critico"}, {"reconocer", true}});
        v.energia = {{"en_bateria", true}, {"porcentaje", 80}, {"accion", "avisar"}};
        paso(500);
        CHECK(e.activas().size() == 1, "volver: en batería suena");
        v.energia = {{"en_bateria", false}};
        paso(10000);
        CHECK(e.activas().size() == 1 && bajadas.size() == 2, "volver: la que pide hacer algo espera a Reconocer");
        e.reconocer(0);
        e.clear();

        // La transmisión que vuelve sola.
        e.create(json{{"type", "stream_down"}, {"params", {{"forSec", 10}}}, {"sonido", "critico"}, {"reconocer", true}});
        v.status.streaming = false;
        v.status.transmisionPedida = true;
        v.status.reconnecting = true;
        paso(10100);
        CHECK(e.activas().size() == 1, "volver: la transmisión cortada suena");
        v.status.reconnecting = false;
        v.status.streaming = true;
        paso(5100);
        CHECK(e.activas().empty() && bajadas.size() == 3 &&
                  bajadas[2]["text"] == "Volvió la transmisión: estuvo cortada 10 s.",
              "volver: volvió la transmisión, se baja sola");
    }

    // --- Las críticas por reconocer: una sola regla (la franja, el control web, el MCP) ---
    {
        const json ninguna = json::array({{{"sonido", "aviso"}, {"ruleId", "a"}}});
        const auto c0 = AlertEngine::criticasDe(ninguna);
        CHECK(!c0.hay && !c0.silenciadas && !c0.sonando, "criticas: un aviso no es crítica");
        const json mezcla = json::array({{{"sonido", "critico"}, {"ruleId", "a"}, {"silenciada", true}},
                                         {{"sonido", "critico"}, {"ruleId", "b"}}});
        const auto c1 = AlertEngine::criticasDe(mezcla);
        CHECK(c1.hay && !c1.silenciadas && c1.sonando, "criticas: una suena, no están todas silenciadas");
        const json calladas = json::array({{{"sonido", "critico"}, {"ruleId", "a"}, {"silenciada", true}}});
        const auto c2 = AlertEngine::criticasDe(calladas);
        CHECK(c2.hay && c2.silenciadas && !c2.sonando, "criticas: silenciada sigue habiendo (la franja), sin sonar");
    }

    if (g_failures == 0) std::printf("test_alerts: OK\n");
    return g_failures == 0 ? 0 : 1;
}
