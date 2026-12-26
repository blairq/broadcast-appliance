// ============================================================================
// src/core/platform/Paths.cpp — Logica comun de rutas (sin #ifdef)
// ============================================================================

#include "platform/Paths.hpp"
#include "persist/ArchivoConfig.hpp"
#include "persist/Escritor.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <iterator>
#include <mutex>
#include <set>

#include <cstdlib>
#ifndef _WIN32
#include <stdlib.h>
#endif
#include <string>
#include <system_error>

namespace ba::platform {

std::filesystem::path launcherJsonFor(const std::filesystem::path& datos) {
    std::error_code ec;
    if (!std::filesystem::exists(datos / "launcher.json", ec) &&
        std::filesystem::exists(datos / "Config" / "launcher.json", ec))
        return datos / "Config" / "launcher.json";
    return datos / "launcher.json";
}

std::filesystem::path executableDir() {
    const std::filesystem::path exe = executablePath();
    return exe.empty() ? std::filesystem::path{} : exe.parent_path();
}

std::filesystem::path bundleRootFor(const std::filesystem::path& exeDir) {
    if (exeDir.empty()) {
        return exeDir;
    }
    // `lexically_normal` quita un separador final: sin eso `filename()` de
    // "/x/bin/64bit/" es vacio y no se reconoce el layout.
    const std::filesystem::path dir = exeDir.lexically_normal();
    const std::filesystem::path norm = dir.has_filename() ? dir : dir.parent_path();

    // <root>/bin/64bit/<exe>
    if (norm.filename() == "64bit" && norm.parent_path().filename() == "bin") {
        return norm.parent_path().parent_path();
    }
    // <X>.app/Contents/MacOS/<exe>  -> root = Contents/Resources. El layout va
    // en Resources porque en Contents/ solo pueden ir las carpetas estandar de
    // una .app: cualquier otra cosa hace que codesign la rechace.
    if (norm.filename() == "MacOS" && norm.parent_path().filename() == "Contents") {
        return norm.parent_path() / "Resources";
    }
    // <root>/<exe> (launcher en la raiz del bundle)
    return norm;
}

std::filesystem::path bundleRoot() { return bundleRootFor(executableDir()); }

std::filesystem::path dataRootFor(const std::filesystem::path& bundle) {
    if (bundle.empty()) return bundle;
    const std::filesystem::path b = bundle.lexically_normal();
    const std::filesystem::path norm = b.has_filename() ? b : b.parent_path();
    // <X>.app/Contents/Resources -> <dir de la .app>/<X> Datos. Lo que se
    // escribe adentro de la .app rompe el sello de su firma: macOS la vuelve a
    // verificar entera (varios GB) y no reconoce su identidad para los
    // permisos de cámara y micrófono.
    if (norm.filename() == "Resources" && norm.parent_path().filename() == "Contents") {
        const std::filesystem::path app = norm.parent_path().parent_path();
        if (app.extension() == ".app") return app.parent_path() / (app.stem().string() + " Datos");
    }
    return norm;
}

std::filesystem::path dataRoot() {
    if (std::filesystem::path p = rutaDelEntorno(kDataRootEnv); !p.empty()) return p;
    return dataRootFor(bundleRoot());
}

std::filesystem::path carpetaPrivada(const std::filesystem::path& p) {
    static std::mutex mu;
    static std::set<std::filesystem::path> vistas;
    std::error_code ec;
    {
        const std::lock_guard<std::mutex> lk(mu);
        if (vistas.count(p) != 0 && std::filesystem::is_directory(p, ec)) return p;
    }
    std::filesystem::create_directories(p, ec);
    if (ec) return {};
    std::filesystem::permissions(p, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace,
                                 ec);
    const std::lock_guard<std::mutex> lk(mu);
    vistas.insert(p);
    return p; // sin permisos (FAT): igual sirve
}

std::filesystem::path stateDir() {
    const std::filesystem::path root = dataRoot();
    return root.empty() ? std::filesystem::path{} : carpetaPrivada(root / "Runtime");
}

std::filesystem::path cacheDir() {
    const std::filesystem::path root = dataRoot();
    return root.empty() ? std::filesystem::path{} : carpetaPrivada(root / "Cache");
}

std::filesystem::path credentialsDir() {
    const std::filesystem::path root = dataRoot();
    return root.empty() ? std::filesystem::path{} : carpetaPrivada(root / "Credenciales");
}

void redirectUserDirs() {
    const std::filesystem::path cache = cacheDir();
    if (cache.empty()) return;
    ponerEntorno("BA_CACHE_DIR", cache);
    ponerEntorno("XDG_CACHE_HOME", cache);                 // Qt, fontconfig, Mesa (Linux)
    ponerEntorno("QML_DISK_CACHE_PATH", cache / "qml");    // QML compilado (todas las plataformas)
    ponerEntorno("MESA_SHADER_CACHE_DIR", cache / "mesa"); // por si XDG no alcanza
    ponerEntorno("__GL_SHADER_DISK_CACHE_PATH", cache / "nvidia");
}

std::string configActiva(const std::filesystem::path& datos) {
    std::string txt;
    if (!ba::persist::leerArchivo(datos / "configuraciones.json", txt)) return {};
    const nlohmann::json j = nlohmann::json::parse(txt, nullptr, false);
    return j.is_object() && j.contains("activa") && j["activa"].is_string() ? j["activa"].get<std::string>() : std::string();
}

bool ponerConfigActiva(const std::filesystem::path& datos, const std::string& nombre) {
    return ba::persist::guardarJson(datos / "configuraciones.json", nlohmann::json{{"activa", nombre}});
}

std::filesystem::path configRootFor(const std::filesystem::path& datos) {
    const std::string n = configActiva(datos);
    std::error_code ec;
    if (!n.empty() && n.find("..") == std::string::npos && n.find('/') == std::string::npos &&
        n.find('\\') == std::string::npos) {
        const auto dir = datos / "Configuraciones" / std::filesystem::path(std::u8string(n.begin(), n.end()));
        if (std::filesystem::is_directory(dir, ec)) return dir;
    }
    return datos;
}

std::filesystem::path configRoot() {
    if (std::filesystem::path p = rutaDelEntorno(kConfigRootEnv); !p.empty()) return p;
    return configRootFor(dataRoot());
}

std::string rutaGuardable(const std::filesystem::path& p) {
    if (p.empty()) return {};
    std::error_code ec;
    const auto abs = std::filesystem::weakly_canonical(p, ec);
    // Primero la configuración (lo suyo), después la máquina (Modelos/, Herramientas/…).
    for (const auto& base : {configRoot(), dataRoot()}) {
        const auto raiz = std::filesystem::weakly_canonical(base, ec);
        const auto rel = abs.lexically_relative(raiz);
        if (!ec && !rel.empty() && *rel.begin() != "..") {
            const std::u8string u = rel.generic_u8string();
            return std::string(u.begin(), u.end());
        }
    }
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

std::filesystem::path rutaDeDatos(const std::string& guardada) {
    if (guardada.empty()) return {};
    const std::filesystem::path p(std::u8string(guardada.begin(), guardada.end()));
    std::error_code ec;
    if (p.is_relative()) {
        // De la configuración si está ahí (o si es una carpeta suya); si no, de la máquina.
        const auto enConfig = configRoot() / p;
        if (std::filesystem::exists(enConfig, ec)) return enConfig;
        const auto enMaquina = dataRoot() / p;
        if (std::filesystem::exists(enMaquina, ec)) return enMaquina;
        const std::string primera = p.begin() != p.end() ? p.begin()->string() : std::string();
        for (const char* c : kCarpetasDeConfiguracion)
            if (primera == c) return enConfig;
        return enMaquina;
    }
    if (std::filesystem::exists(p, ec)) return p;
    // La carpeta de datos se movió: desde la primera carpeta conocida de los datos.
    static const char* const kCarpetas[] = {"Modelos", "Media", "Graficos", "Eventos", "Recordings", "Plugins",
                                            "Herramientas", "Miniaturas", "Fotos", "Shares"};
    std::filesystem::path resto;
    bool desde = false;
    for (const auto& parte : p) {
        if (!desde)
            for (const char* c : kCarpetas)
                if (parte == c) desde = true;
        if (desde) resto /= parte;
    }
    if (desde) {
        for (const auto& base : {configRoot(), dataRoot()}) {
            const auto nueva = base / resto;
            if (std::filesystem::exists(nueva, ec)) return nueva;
        }
    }
    return p;
}

} // namespace ba::platform
