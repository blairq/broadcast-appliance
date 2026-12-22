// ============================================================================
// src/app/arranque/InicioConElSistema.cpp — ver InicioConElSistema.hpp
// ============================================================================

#include "arranque/InicioConElSistema.hpp"

#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"
#include "platform/Energia.hpp"
#include "platform/Paths.hpp"
#include "programa/Programa.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace ba::app::inicio {

namespace fs = std::filesystem;

namespace {

/// Lo que hay que abrir: la .app en macOS; el lanzador en Windows y Linux.
fs::path queAbrir() {
    const fs::path raiz = ba::platform::bundleRoot();
#if defined(__APPLE__)
    // <X>.app/Contents/Resources
    return raiz.parent_path().parent_path();
#elif defined(_WIN32)
    const fs::path l = raiz / "BroadcastAppliance.exe";
    return fs::exists(l) ? l : ba::platform::executablePath();
#else
    const fs::path l = raiz / "BroadcastAppliance";
    return fs::exists(l) ? l : ba::platform::executablePath();
#endif
}

#if defined(__APPLE__) || (!defined(_WIN32))
fs::path casa() {
    const char* h = std::getenv("HOME");
    return h != nullptr ? fs::path(h) : fs::path();
}
#endif

#if defined(__APPLE__)
fs::path archivo() {
    return casa() / "Library" / "LaunchAgents" /
           (ba::programa::propio("ar.agora.broadcast-appliance") + ".plist");
}
std::string contenido(const fs::path& app) {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
           "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
           "<plist version=\"1.0\"><dict>\n"
           "  <key>Label</key><string>" +
           ba::programa::propio("ar.agora.broadcast-appliance") +
           "</string>\n"
           "  <key>ProgramArguments</key><array><string>/usr/bin/open</string><string>" +
           app.string() +
           "</string></array>\n"
           "  <key>RunAtLoad</key><true/>\n"
           "</dict></plist>\n";
}
#elif !defined(_WIN32)
fs::path archivo() {
    const char* x = std::getenv("XDG_CONFIG_HOME");
    const fs::path base = x != nullptr && *x != '\0' ? fs::path(x) : casa() / ".config";
    return base / "autostart" / (ba::programa::propio("broadcast-appliance") + ".desktop");
}
std::string contenido(const fs::path& exe) {
    return "[Desktop Entry]\nType=Application\nName=" + std::string(ba::programa::nombre()) + "\nExec=\"" +
           exe.string() + "\"\nX-GNOME-Autostart-enabled=true\n";
}
#endif

#if defined(_WIN32)
constexpr const wchar_t* kClave = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
std::wstring valor() { return std::filesystem::path(ba::programa::propio("BroadcastAppliance")).wstring(); }
std::wstring valorEsperado() { return L"\"" + queAbrir().wstring() + L"\""; }
std::wstring leerValor() {
    wchar_t buf[2048];
    DWORD n = sizeof buf;
    if (RegGetValueW(HKEY_CURRENT_USER, kClave, valor().c_str(), RRF_RT_REG_SZ, nullptr, buf, &n) !=
        ERROR_SUCCESS)
        return {};
    return buf;
}
#else
std::string leerArchivo() {
    std::ifstream in(archivo());
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
#endif

/// ¿Hay una entrada (apunte a donde apunte)?
bool hayEntrada() {
#if defined(_WIN32)
    return !leerValor().empty();
#else
    std::error_code ec;
    return fs::exists(archivo(), ec);
#endif
}

} // namespace

bool activo() {
#if defined(_WIN32)
    return leerValor() == valorEsperado();
#else
    return hayEntrada() && leerArchivo() == contenido(queAbrir());
#endif
}

namespace {
std::mutex g_avisoMu;
std::function<void()> g_aviso;

std::string ponerSinAvisar(bool on);
} // namespace

void alCambiar(std::function<void()> f) {
    std::lock_guard<std::mutex> l(g_avisoMu);
    g_aviso = std::move(f);
}

std::string poner(bool on) {
    const std::string e = ponerSinAvisar(on);
    std::lock_guard<std::mutex> l(g_avisoMu);
    if (g_aviso) g_aviso();
    return e;
}

namespace {
std::string ponerSinAvisar(bool on) {
#if defined(_WIN32)
    if (!on) {
        const LSTATUS r = RegDeleteKeyValueW(HKEY_CURRENT_USER, kClave, valor().c_str());
        return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND ? std::string() : ba::i18n::traducir("inicio", "no se pudo sacar del inicio de Windows");
    }
    const std::wstring v = valorEsperado();
    if (RegSetKeyValueW(HKEY_CURRENT_USER, kClave, valor().c_str(), REG_SZ, v.c_str(),
                        static_cast<DWORD>((v.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS)
        return ba::i18n::traducir("inicio", "no se pudo poner en el inicio de Windows");
    return {};
#else
    std::error_code ec;
    if (!on) {
        fs::remove(archivo(), ec);
        return ec ? ba::i18n::llenar(ba::i18n::traducir("inicio", "no se pudo borrar %1"), {archivo().string()}) : std::string();
    }
    return ba::persist::escribir(archivo(), contenido(queAbrir()))
               ? std::string()
               : ba::i18n::llenar(ba::i18n::traducir("inicio", "no se pudo escribir %1"), {archivo().string()});
#endif
}
} // namespace

void revisar() {
    if (hayEntrada() && !activo()) poner(true); // se movió la carpeta: la ruta nueva
}

nlohmann::json estado() {
    nlohmann::json notas = nlohmann::json::array();
#if defined(__APPLE__)
    notas.push_back(ba::i18n::traducir("inicio", "Que la Mac se encienda al volver la luz: Ajustes del Sistema → Energía → «Arrancar "
                                                 "automáticamente después de un corte de luz» (o, como administrador, `sudo pmset autorestart 1`)."));
    notas.push_back(ba::i18n::traducir("inicio", "Que la sesión se inicie sola: Ajustes del Sistema → Usuarios y grupos → «Iniciar sesión "
                                                 "automáticamente» (no anda con FileVault prendido)."));
#elif defined(_WIN32)
    notas.push_back(ba::i18n::traducir("inicio", "Que la PC se encienda al volver la luz: en la BIOS/UEFI, «Restore on AC power loss» = Power On."));
    notas.push_back(ba::i18n::traducir("inicio", "Que la sesión se inicie sola: inicio de sesión automático de Windows (netplwiz o Autologon)."));
#else
    notas.push_back(ba::i18n::traducir("inicio", "Que la PC se encienda al volver la luz: en la BIOS/UEFI, «Restore on AC power loss» = Power On."));
    notas.push_back(ba::i18n::traducir("inicio", "Que la sesión se inicie sola: inicio de sesión automático del escritorio (GDM/LightDM/SDDM)."));
#endif
    notas.push_back(ba::i18n::traducir("inicio", "Al volver, el programa retoma solo la transmisión y la grabación que estaban andando."));
    // La tarjeta de preparación (F1-11): lo que se pudo LEER del sistema, punto por
    // punto, con cómo arreglar lo que falta. Primero lo del programa (arrancar con el
    // equipo), después lo del sistema (platform::preparacion). No se cambia nada.
    nlohmann::json prep = nlohmann::json::array();
    const bool si = activo();
    prep.push_back({{"id", "app_en_inicio"},
                    {"estado", si ? "ok" : "falta"},
                    {"titulo", ba::i18n::traducir("inicio", "El programa arranca con la sesión")},
                    {"detalle", si ? ba::i18n::traducir("inicio", "Al iniciar la sesión, el programa se abre solo.")
                                   : ba::i18n::traducir("inicio", "Al iniciar la sesión, el programa no se abre solo.")},
                    {"como", si ? std::string() : ba::i18n::traducir("inicio", "Prendé «Arrancar solo al encender el equipo» acá arriba.")}});
    for (const auto& it : ba::platform::preparacion(ba::platform::dataRoot()))
        prep.push_back({{"id", it.id}, {"estado", it.estado}, {"titulo", it.titulo}, {"detalle", it.detalle}, {"como", it.como}});
    return {{"activo", si}, {"abre", queAbrir().string()}, {"notas", notas}, {"preparacion", prep}};
}

} // namespace ba::app::inicio
