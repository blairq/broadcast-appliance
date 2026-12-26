// ============================================================================
// src/app/emision/FuentesApp.cpp — ver FuentesApp.hpp
// ============================================================================
#include "emision/FuentesApp.hpp"
#include "i18n/I18nTexto.hpp"
#include "platform/Paths.hpp"

#include <cstdio>
#include <filesystem>
#include <atomic>
#include <mutex>
#include <shared_mutex>

namespace ba::app::fuentes {

using json = nlohmann::json;

namespace {
std::mutex gMu;
std::map<std::string, Tipo> gTipos;
std::map<std::string, Instancia> gVivas; // por nombre
std::uint64_t gProximo = 1;
std::uint64_t gVersion = 0;
Salida gSalida;
/// Quien entrega un cuadro lo tiene compartido MIENTRAS llama a la salida: lo pintan
/// varios hilos (el de los gráficos, el de los subtítulos…) y, al apagarse el motor,
/// ponerSalida(nullptr) espera a que terminen antes de que el motor se vaya.
std::shared_mutex gSalidaUso;
Cambiar gCambiar;
Consultas gConsultas;
DesdeLaInterfaz gInterfaz;

/// Lo de la interfaz, si el que llama es ella (si no, vacío: van las Consultas).
DesdeLaInterfaz desdeLaInterfaz() {
    std::lock_guard<std::mutex> l(gMu);
    if (gInterfaz.hilo != std::this_thread::get_id()) return {};
    return gInterfaz;
}
std::atomic<ApiMotor*> gMotor{nullptr};
std::map<std::string, std::map<int, json>> gExtras;
std::function<void(const std::string&)> gAvisoExtras;
std::function<void(const Instancia&, const Instancia&)> gAvisoAjustes;
} // namespace

ApiMotor* motorApp() { return gMotor.load(); }
void ponerMotorApp(ApiMotor* e) { gMotor = e; }

void registrar(Tipo t) {
    std::lock_guard<std::mutex> l(gMu);
    gTipos[t.id] = std::move(t);
}

bool tipo(const std::string& id, Tipo& out) {
    std::lock_guard<std::mutex> l(gMu);
    auto it = gTipos.find(id);
    if (it == gTipos.end()) return false;
    out = it->second;
    return true;
}

std::vector<Tipo> tipos() {
    std::lock_guard<std::mutex> l(gMu);
    std::vector<Tipo> v;
    for (const auto& [k, t] : gTipos)
        v.push_back(t);
    return v;
}

json conDefectos(const std::string& id, const json& ajustes) {
    json d;
    {
        std::lock_guard<std::mutex> l(gMu);
        auto it = gTipos.find(id);
        d = it != gTipos.end() ? it->second.defectos : json::object();
    }
    if (!d.is_object()) d = json::object();
    if (ajustes.is_object())
        for (auto it = ajustes.begin(); it != ajustes.end(); ++it) {
            if (it->is_object() && d.contains(it.key()) && d[it.key()].is_object())
                d[it.key()].update(*it); // la letra: lo que falta queda de fábrica
            else
                d[it.key()] = *it;
        }
    return d;
}

void alta(const std::string& nombre, const std::string& t, const json& ajustes) {
    const json a = conDefectos(t, ajustes);
    Instancia antes, ahora;
    std::function<void(const Instancia&, const Instancia&)> aviso;
    {
        std::lock_guard<std::mutex> l(gMu);
        Instancia& i = gVivas[nombre];
        antes = i;
        if (i.id == 0) i.id = gProximo++;
        i.nombre = nombre;
        i.tipo = t;
        i.ajustes = a;
        i.version = ++gVersion;
        ahora = i;
        aviso = gAvisoAjustes;
    }
    if (aviso && antes.id != 0 && antes.tipo == t && antes.ajustes != a) aviso(antes, ahora);
}

void ponerAvisoAjustes(std::function<void(const Instancia&, const Instancia&)> fn) {
    std::lock_guard<std::mutex> l(gMu);
    gAvisoAjustes = std::move(fn);
}

void baja(const std::string& nombre) {
    std::lock_guard<std::mutex> l(gMu);
    gVivas.erase(nombre);
}

void bajaTodas() {
    std::lock_guard<std::mutex> l(gMu);
    gVivas.clear();
}

std::vector<Instancia> de(const std::string& t) {
    std::lock_guard<std::mutex> l(gMu);
    std::vector<Instancia> v;
    for (const auto& [n, i] : gVivas)
        if (i.tipo == t) v.push_back(i);
    return v;
}

void ponerSalida(Salida s) {
    std::unique_lock<std::shared_mutex> uso(gSalidaUso);
    std::lock_guard<std::mutex> l(gMu);
    gSalida = std::move(s);
}

void empujar(std::uint64_t id, const std::uint8_t* bgra, int ancho, int alto, int stride) {
    if (bgra == nullptr || ancho <= 0 || alto <= 0) return;
    std::shared_lock<std::shared_mutex> uso(gSalidaUso);
    std::string nombre;
    {
        std::lock_guard<std::mutex> l(gMu);
        for (const auto& [n, i] : gVivas)
            if (i.id == id) nombre = n;
        if (nombre.empty() || !gSalida) return;
    }
    // gSalida no cambia mientras se tenga `uso` (ponerSalida lo pide exclusivo).
    gSalida(nombre, bgra, ancho, alto, stride > 0 ? stride : ancho * 4);
}

void ponerCambiar(Cambiar c) {
    std::lock_guard<std::mutex> l(gMu);
    gCambiar = std::move(c);
}

bool cambiarAjustes(const std::string& nombre, const json& cambios) {
    if (const DesdeLaInterfaz i = desdeLaInterfaz(); i.encargar && i.listar) {
        bool existe = false;
        for (const auto& [n, t] : i.listar()) existe = existe || n == nombre;
        if (!existe) return false;
        i.encargar("fuente_ajustes", [nombre, cambios]() { cambiarAjustes(nombre, cambios); });
        return true;
    }
    Cambiar c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gCambiar;
    }
    return c && c(nombre, cambios);
}

void ponerConsultas(Consultas c) {
    std::lock_guard<std::mutex> l(gMu);
    gConsultas = std::move(c);
}

void ponerDesdeLaInterfaz(DesdeLaInterfaz d) {
    std::lock_guard<std::mutex> l(gMu);
    gInterfaz = std::move(d);
}

std::vector<std::pair<std::string, std::string>> listar() {
    if (const DesdeLaInterfaz i = desdeLaInterfaz(); i.listar) return i.listar();
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    return c.listar ? c.listar() : std::vector<std::pair<std::string, std::string>>{};
}

json ajustesDe(const std::string& nombre) {
    // Desde la interfaz, solo la foto: lo que no está (todavía no llegó la parte Video, o
    // no existe) es vacío, no una entrada directa al motor.
    if (const DesdeLaInterfaz i = desdeLaInterfaz(); i.ajustes) {
        const std::optional<json> a = i.ajustes(nombre);
        return a && a->is_object() ? *a : json::object();
    }
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    json a = c.ajustes ? c.ajustes(nombre) : json::object();
    return a.is_object() ? a : json::object();
}

std::string propiedadElemento(const std::string& entrada, const std::string& elemento, const std::string& prop,
                              const std::string& valor) {
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    return c.propiedad ? c.propiedad(entrada, elemento, prop, valor) : ba::i18n::traducir("emision", "no hay motor");
}

json propiedadesElemento(const std::string& entrada, const std::string& elemento) {
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    json o = c.propiedades ? c.propiedades(entrada, elemento) : json::object();
    return o.is_object() ? o : json::object();
}

namespace {
Consultas consultas() {
    std::lock_guard<std::mutex> l(gMu);
    return gConsultas;
}
} // namespace

bool crearGlobal(const std::string& nombre, const std::string& tipo, const json& ajustes, bool monitor,
                 const std::vector<int>& pistas) {
    // Desde la interfaz: al dueño, sin esperar (la que ya está, se deja como está).
    if (const DesdeLaInterfaz i = desdeLaInterfaz(); i.encargar && i.listar) {
        for (const auto& [n, t] : i.listar())
            if (n == nombre) return true;
        i.encargar("fuente_global_crear", [nombre, tipo, ajustes, monitor, pistas]() {
            const Consultas c = consultas();
            if (!c.crearGlobal || !c.crearGlobal(nombre, tipo, ajustes, monitor, pistas))
                std::printf("ba-app: %s\n", ba::i18n::llenar(ba::i18n::traducir("emision", "no se pudo crear la entrada «%1»"), {nombre}).c_str());
        });
        return true;
    }
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    return c.crearGlobal && c.crearGlobal(nombre, tipo, ajustes, monitor, pistas);
}

void quitarGlobal(const std::string& nombre) {
    if (const DesdeLaInterfaz i = desdeLaInterfaz(); i.encargar) {
        i.encargar("fuente_global_quitar", [nombre]() {
            if (const Consultas c = consultas(); c.quitarGlobal) c.quitarGlobal(nombre);
        });
        return;
    }
    Consultas c;
    {
        std::lock_guard<std::mutex> l(gMu);
        c = gConsultas;
    }
    if (c.quitarGlobal) c.quitarGlobal(nombre);
}

void ponerFiltrosExtra(const std::string& entrada, int orden, const json& filtros) {
    std::function<void(const std::string&)> aviso;
    {
        std::lock_guard<std::mutex> l(gMu);
        auto& m = gExtras[entrada];
        const bool vacio = !filtros.is_array() || filtros.empty();
        const auto it = m.find(orden);
        if (vacio ? it == m.end() : (it != m.end() && it->second == filtros)) return; // igual que antes
        if (vacio)
            m.erase(orden);
        else
            m[orden] = filtros;
        aviso = gAvisoExtras;
    }
    if (aviso) aviso(entrada);
}

json filtrosExtra(const std::string& entrada) {
    std::lock_guard<std::mutex> l(gMu);
    json out = json::array();
    auto it = gExtras.find(entrada);
    if (it != gExtras.end())
        for (const auto& [orden, fs] : it->second)
            for (const auto& f : fs) out.push_back(f);
    return out;
}

void ponerAvisoExtras(std::function<void(const std::string&)> fn) {
    std::lock_guard<std::mutex> l(gMu);
    gAvisoExtras = std::move(fn);
}

std::string rutaDelEvento(const std::string& r) {
    if (r.empty()) return r;
    const std::filesystem::path p(std::u8string(r.begin(), r.end()));
    if (p.is_absolute()) return r;
    // Antes quedaba relativa a la carpeta de trabajo del proceso, que la app no fija.
    const std::u8string u = (ba::platform::configRoot() / p).lexically_normal().u8string();
    return std::string(u.begin(), u.end());
}

std::string colorDelMotor(const json& v, const char* def) {
    if (!v.is_number()) return def;
    const auto c = static_cast<std::uint32_t>(v.get<std::int64_t>());
    const unsigned a = (c >> 24) & 0xFF, b = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, r = c & 0xFF;
    char out[16];
    std::snprintf(out, sizeof out, "#%02X%02X%02X%02X", a, r, g, b);
    return out;
}

} // namespace ba::app::fuentes
