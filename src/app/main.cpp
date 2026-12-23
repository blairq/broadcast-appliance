// ============================================================================
// src/app/main.cpp — Punto de entrada de ba-app (Proceso A)
//
// Un solo despacho para todas las plataformas (solo el ENTRY POINT difiere:
// wWinMain en Windows, main en el resto):
//
//   --engine-selftest    autotest del motor de emision (GStreamer)
//   --preparar-gstreamer que GStreamer arme su lista de plugins y salir (lo llama el instalador)
//   --no-ui              modo consola aunque haya pantalla
//   --sonda-drivers      prueba drivers en un proceso aparte (lo lanza la app)
//   (default)            interfaz grafica si hay Qt y pantalla; si no, consola
//
// "Hay pantalla": Windows y macOS siempre; Linux si hay WAYLAND_DISPLAY o
// DISPLAY (por SSH no hay y se cae a la consola, que avisa si el motor no
// puede arrancar sin contexto grafico).
// ============================================================================

#include "diag/DiarioDeArranque.hpp"
#include "diag/Registro.hpp"
#include "diag/SalidaAsincrona.hpp"
#include "platform/Herramientas.hpp"
#include "platform/Paths.hpp"
#include "arranque/Registrar.hpp"
#include "i18n/I18nIdioma.hpp"
#include "modulos/Modulos.hpp"
#include "dispositivos/SondaReal.hpp"
#include "security/CredentialStore.hpp"

#include <algorithm>
#include <exception>
#include <typeinfo>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// shellapi.h necesita windows.h antes (bloque aparte: clang-format no lo reordena).
#include <shellapi.h>
#else
#include <sys/resource.h>
#endif

#if BA_HAVE_MOTOR
#include "Reloj.hpp" // iniciarGStreamer
#include "emision/EngineSelfTest.hpp"
#include "arranque/ModoConsola.hpp"
#endif
#if BA_APP_HAVE_GUI
#include "arranque/GuiMode.hpp"
#endif

namespace {

/// Una excepción que nadie atajó: que quede escrito cuál fue y que el proceso
/// TERMINE. En Windows, terminate() → abort() abría un cuadro de diálogo que
/// nadie ve y la app quedaba congelada hasta que el launcher la mataba por
/// latido (pasó dos veces el 2026-10-10: un mensaje de ONNX Runtime en cp1252
/// metido en un JSON). Así el launcher la relanza enseguida y el registro dice
/// qué pasó.
void alTerminar() {
    std::string que = ba::i18n::traducir("app", "terminate sin excepción");
    if (const std::exception_ptr ep = std::current_exception()) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception& e) {
            que = ba::i18n::llenar(ba::i18n::traducir("app", "excepción sin atajar (%1): %2"), {typeid(e).name(), e.what()});
        } catch (...) {
            que = ba::i18n::traducir("app", "excepción sin atajar (de un tipo que no es std::exception)");
        }
    }
    std::fprintf(stderr, "ba-app: %s\n", que.c_str());
    std::fflush(stderr);
    ba::diag::registro().linea(ba::diag::Nivel::Error, "app", 0, que);
    std::abort();
}

void instalarFinPorExcepcion() {
    std::set_terminate(alTerminar);
#if defined(_WIN32)
    // Sin cuadros de diálogo que esperen un clic: ni el de abort() ni el de
    // «el programa dejó de funcionar». Termina, y el launcher se entera ya.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#endif
}

bool hasFlag(int argc, char** argv, const char* flag) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], flag) == 0) {
            return true;
        }
    }
    return false;
}

[[maybe_unused]] bool hasDisplay() {
#if defined(_WIN32) || defined(__APPLE__)
    return true;
#else
    const char* wl = std::getenv("WAYLAND_DISPLAY");
    const char* x = std::getenv("DISPLAY");
    return (wl != nullptr && *wl != '\0') || (x != nullptr && *x != '\0');
#endif
}

int dispatch(int argc, char** argv) {
    // La sonda de drivers (dispositivos/SondaDrivers.hpp): la app se lanza a sí misma
    // para cargar y probar un driver de terceros FUERA de su proceso. Antes que nada:
    // sin registro, sin diario de arranque ni nada que la confunda con la app.
    if (argc > 1 && std::strcmp(argv[1], ba::app::dispositivos::sonda::kBandera) == 0)
        return ba::app::dispositivos::sonda::principalDeLaApp(argc, argv);
#ifndef _WIN32
    // El tope de archivos abiertos (lo sube el launcher; esto, si se lanza sola):
    // cada pipeline del motor usa dos, y el de 256 de una app del Finder no alcanza.
    if (struct rlimit rl{}; getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur < 8192) {
        rl.rlim_cur = rl.rlim_max == RLIM_INFINITY ? 8192 : std::min<rlim_t>(8192, rl.rlim_max);
        setrlimit(RLIMIT_NOFILE, &rl);
    }
#endif
    // El launcher manda stdout y stderr a Logs/app.log. Hacia un archivo el CRT
    // pasa stdout a buffer completo y en un crash se pierde justo lo ultimo que
    // se dijo: se vuelca por linea, y se fija aca, antes del primer printf de
    // CUALQUIER modo (setvbuf solo vale antes de usar el stream; los modos no
    // lo repiten). stderr ya es sin buffer en todas las plataformas.
    //
    // El CRT de Microsoft trata _IOLBF como _IOFBF (buffer completo): en
    // Windows va sin buffer. El tamaño: 0 es valido en glibc ("elegi vos"),
    // pero el CRT de Microsoft exige 2 <= size <= INT_MAX: con 0 dispara su
    // invalid parameter handler y el proceso muere con 0xC0000409 (el ucrtbase
    // de Wine no valida y el CI no lo veia). Con _IONBF lo ignora, pero un
    // valor valido no cuesta nada.
#if defined(_WIN32)
    std::setvbuf(stdout, nullptr, _IONBF, BUFSIZ);
#else
    std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
#endif
    // Y que escribir al archivo nunca trabe a nadie: un disco que se traba
    // (un SSD por USB reseteándose) dejaba al motor, a la interfaz y al latido
    // esperando la escritura, y el supervisor mataba la app (SalidaAsincrona.hpp).
    ba::diag::desacoplarSalidaEstandar();
    std::atexit([] {
        ba::diag::registro().vaciar(500); // lo que quedó en la cola del registro
        ba::diag::vaciarSalidaEstandar(500);
    });
    instalarFinPorExcepcion();
    // Portable: caches de Qt/fontconfig/shaders al bundle (antes de Qt y GStreamer).
    ba::platform::redirectUserDirs();
    // ffmpeg, ffprobe, yt-dlp, deno y gst-launch del bundle, primeros en el
    // PATH: los heredan los plugins, la terminal y el asistente (nadie baja
    // nada). Datos/Herramientas, si existe, va antes (un yt-dlp más nuevo).
    ba::platform::prepararHerramientas(ba::platform::dataRoot() / "Herramientas");
    // El registro, ANTES que nada: lo primero que puede fallar es el arranque,
    // y si el registro se abre despues, eso no queda escrito en ningun lado.
    ba::app::registrarTodo(ba::platform::dataRoot());
    // El idioma del operador (de la máquina): lo que escribe el programa, en ese idioma.
    ba::i18n::usar(ba::i18n::idiomaDeLaMaquina(ba::platform::dataRoot()));
#if BA_HAVE_MOTOR
    // Al final de una instalación: que GStreamer revise acá sus plugins (la primera vez son
    // varios segundos) y la primera apertura ya encuentre la lista hecha.
    if (hasFlag(argc, argv, "--preparar-gstreamer")) {
        std::string error;
        if (ba::motor::iniciarGStreamer(&error)) return 0;
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
#endif
    // Las secciones apagadas (modulos/Modulos.hpp): una vez, antes de armar nada, y valen para
    // toda la corrida. Después del idioma: el aviso de un archivo roto sale traducido.
    if (const std::string aviso = ba::modulos::iniciar(ba::platform::dataRoot() / "Config" / "modulos.json"); !aviso.empty())
        ba::diag::registro().linea(ba::diag::Nivel::Aviso, "modulos", 0, aviso);
    if (const auto& apagados = ba::modulos::apagadosAhora(); !apagados.empty()) {
        std::string lista;
        for (const std::string& id : apagados) lista += (lista.empty() ? "" : ", ") + id;
        ba::diag::registro().info(ba::i18n::llenar(ba::i18n::traducir("modulos", "módulos apagados en esta corrida: %1"), {lista}));
    }
    // El diario de arranque: anota que se esta cargando para que, si algo se
    // lleva puesto el arranque, la proxima vez se saltee en vez de volver a
    // morir en el mismo lugar. Ver diag/DiarioDeArranque.hpp.
    ba::diag::abrirDiario(ba::platform::dataRoot() / "Runtime" / "arranque.json");
    // Credenciales en claro de versiones anteriores -> Credenciales/ cifradas.
    ba::security::CredentialStore::bundle().importLegacy(ba::platform::configRoot()); // lee Config/ (las viejas en claro)
#if BA_HAVE_MOTOR
    if (hasFlag(argc, argv, "--engine-selftest")) {
        return ba::app::runEngineSelfTest(argc, argv);
    }
#if BA_APP_HAVE_GUI
    if (!hasFlag(argc, argv, "--no-ui") && hasDisplay()) {
        return ba::app::runGui(argc, argv);
    }
#endif
    return ba::app::runOperate(argc, argv);
#else
    // Sin GStreamer no hay programa: una validación cruzada que solo compila.
    std::printf("ba-app: %s\n", ba::i18n::traducir("app", "compilado sin GStreamer: no hay motor de emisión").c_str());
    return 77; // 77 = saltado, igual que en la suite de CTest
#endif
}

} // namespace

#if defined(_WIN32)

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    LPWSTR* argvW = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> store;
    for (int i = 0; argvW != nullptr && i < argc; ++i) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, nullptr, 0, nullptr, nullptr);
        std::string s(static_cast<std::size_t>(n > 0 ? n - 1 : 0), '\0');
        WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, s.data(), n, nullptr, nullptr);
        store.push_back(s);
    }
    LocalFree(argvW);
    std::vector<char*> argv;
    for (auto& s : store) {
        argv.push_back(s.data());
    }
    argv.push_back(nullptr);
    return dispatch(static_cast<int>(store.size()), argv.data());
}

#if !defined(_MSC_VER)
// MinGW GUI CRT espera `WinMain` (narrow); se puentea a `wWinMain`.
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR, int nCmdShow) {
    return wWinMain(hInstance, hPrevInstance, nullptr, nCmdShow);
}
#endif

#else

int main(int argc, char** argv) { return dispatch(argc, argv); }

#endif
