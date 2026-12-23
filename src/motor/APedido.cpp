// src/motor/APedido.cpp — ver APedido.hpp

#include "APedido.hpp"

#include "Reloj.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"
#include "platform/GstEntorno.hpp"

#include <gst/gst.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <system_error>

namespace ba::motor {

namespace fs = std::filesystem;
using ba::i18n::llenar;
using ba::i18n::traducir;
using json = nlohmann::json;

namespace {
struct Plugin {
    std::string archivo; ///< la ruta entera, en UTF-8 (la que quiere GLib)
    std::vector<std::string> necesita;
    bool visto = false; ///< ya se cargó o ya falló: no se insiste
};
struct Lista {
    std::map<std::string, Plugin> plugins;
    std::map<std::string, ElementoAPedido> elementos;
    std::map<std::string, std::string> esquemas; ///< «s3» → plugin
};

std::string utf8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return {s.begin(), s.end()};
}

fs::path biblioteca(const fs::path& dir, const std::string& plugin) {
#if defined(_WIN32)
    return dir / ("gst" + plugin + ".dll");
#elif defined(__APPLE__)
    return dir / ("libgst" + plugin + ".dylib");
#else
    return dir / ("libgst" + plugin + ".so");
#endif
}

Lista leer() {
    Lista r;
    const fs::path dir = ba::platform::gstAPedido();
    if (dir.empty()) return r;
    std::ifstream in(dir / "gst-a-pedido.json");
    const json d = json::parse(in, nullptr, false);
    if (!d.is_object()) return r;
    const json plugins = d.value("plugins", json::object());
    for (const auto& [nombre, p] : plugins.items()) {
        const fs::path archivo = biblioteca(dir, nombre);
        std::error_code ec;
        if (!fs::is_regular_file(archivo, ec)) continue; // no viene en este sistema
        r.plugins[nombre] = {utf8(archivo), p.value("necesita", std::vector<std::string>()), false};
        for (const std::string& e : p.value("esquemas", std::vector<std::string>())) r.esquemas[e] = nombre;
        const json elementos = p.value("elementos", json::object());
        for (const auto& [el, x] : elementos.items())
            r.elementos[el] = {el,
                               x.value("nombre", std::string()),
                               x.value("clase", std::string()),
                               x.value("descripcion", std::string()),
                               nombre,
                               p.value("paquete", std::string()),
                               p.value("licencia", std::string()),
                               x.value("entradas", std::vector<std::string>())};
    }
    return r;
}

Lista& lista() {
    static Lista l = leer();
    return l;
}

/// Uno por vez. Recursivo: un plugin carga primero los que usa por dentro.
std::recursive_mutex& candado() {
    static auto* m = new std::recursive_mutex; // vive lo que el proceso (como el del Vigía)
    return *m;
}

void cargar(const std::string& nombre) {
    const std::lock_guard<std::recursive_mutex> l(candado());
    const auto it = lista().plugins.find(nombre);
    if (it == lista().plugins.end() || it->second.visto) return;
    it->second.visto = true;
    for (const std::string& n : it->second.necesita) cargar(n);
    const auto desde = std::chrono::steady_clock::now();
    GError* e = nullptr;
    GstPlugin* p = gst_plugin_load_file(it->second.archivo.c_str(), &e);
    if (p == nullptr) {
        registrar(Nivel::Aviso, llenar(traducir("motor", "GStreamer: el plugin «%1» no se pudo cargar: %2"),
                                       {nombre, e != nullptr ? ba::diag::utf8Valido(e->message) : std::string()}));
        g_clear_error(&e);
        return;
    }
    // El proveedor de dispositivos de ASIO carga cada driver ASIO instalado en cada búsqueda
    // (platform::kPluginsDelSistema): asiosrc y asiosink quedan, él no.
    if (GstPluginFeature* f = gst_registry_lookup_feature(gst_registry_get(), "asiodeviceprovider")) {
        gst_registry_remove_feature(gst_registry_get(), f);
        gst_object_unref(f);
    }
    gst_object_unref(p);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - desde).count();
    registrar(Nivel::Info, llenar(traducir("motor", "GStreamer: plugin «%1» cargado a pedido (%2 ms)"), {nombre, std::to_string(ms)}));
}
} // namespace

const std::map<std::string, ElementoAPedido>& elementosAPedido() { return lista().elementos; }

bool asegurarElemento(const std::string& elemento) {
    if (!gst_is_initialized()) return false;
    if (const auto it = lista().elementos.find(elemento); it != lista().elementos.end()) cargar(it->second.plugin);
    GstElementFactory* f = gst_element_factory_find(elemento.c_str());
    if (f == nullptr) return false;
    gst_object_unref(f);
    return true;
}

void asegurarCadena(const std::string& cadena) {
    if (!gst_is_initialized() || lista().plugins.empty()) return;
    const auto deNombre = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_'; };
    std::set<std::string> piden;
    for (std::size_t i = 0; i < cadena.size();) {
        if (!deNombre(cadena[i])) {
            ++i;
            continue;
        }
        std::size_t j = i;
        while (j < cadena.size() && deNombre(cadena[j])) ++j;
        const std::string palabra = cadena.substr(i, j - i);
        if (cadena.compare(j, 3, "://") == 0) {
            if (const auto e = lista().esquemas.find(palabra); e != lista().esquemas.end()) piden.insert(e->second);
        } else if (j == cadena.size() || cadena[j] != '=') { // «regex=…» es una propiedad
            if (const auto e = lista().elementos.find(palabra); e != lista().elementos.end()) piden.insert(e->second.plugin);
        }
        i = j;
    }
    for (const std::string& p : piden) cargar(p);
}

} // namespace ba::motor
