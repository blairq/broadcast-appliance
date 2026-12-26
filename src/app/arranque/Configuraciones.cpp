// src/app/arranque/Configuraciones.cpp — ver Configuraciones.hpp

#include "arranque/Configuraciones.hpp"

#include "evento/EventoStore.hpp"
#include "evento/FotosConfig.hpp"
#include "evento/Padron.hpp"
#include "i18n/I18nPerfiles.hpp"
#include "oficio/Oficio.hpp"
#include "persist/ArchivoConfig.hpp"
#include "persist/ColaEscritura.hpp"
#include "platform/Paths.hpp"
#include "programa/Programa.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QThreadPool>

#include <algorithm>
#include <map>
#include <vector>

namespace ba::app {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {
fs::path deU8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string aU8(const fs::path& p) {
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

/// El guion `ruta` pasa a llamarse `nombre`, en una carpeta con ese nombre (la arma el
/// almacén, como a uno nuevo) a la que se mudan sus cosas. Devuelve la ruta que queda
/// (la vieja si algo falla: mejor con el nombre de la plantilla que sin guion).
std::string renombrarGuion(evento::EventoStore& store, const fs::path& raiz, const std::string& ruta,
                           const std::string& nombre) {
    bool ok = false;
    evento::Evento ev = store.cargar(ruta, &ok);
    if (!ok) return ruta;
    ev.nombre = nombre;
    std::string err;
    const std::string nueva = store.crear(nombre, &err);
    if (nueva.empty()) return ruta;
    std::error_code ec;
    for (const auto& x : fs::directory_iterator(raiz / ruta, ec)) {
        const fs::path destino = raiz / nueva / x.path().filename();
        fs::remove_all(destino, ec); // el esqueleto vacío que armó crear
        fs::rename(x.path(), destino, ec);
        if (ec) return ruta;
    }
    fs::remove_all(raiz / ruta, ec);
    store.guardar(nueva, ev, &err);
    return nueva;
}

/// Los idiomas en que se buscan las plantillas del programa: el del operador, sus respaldos
/// y al final el original (el español, que siempre las tiene).
std::vector<std::string> idiomasDeDemos() {
    const ba::i18n::Perfil& op = ba::i18n::actual();
    std::vector<std::string> v;
    if (!op.codigo.empty() && !op.pseudo) v.push_back(op.codigo);
    v.insert(v.end(), op.respaldo.begin(), op.respaldo.end());
    v.push_back("es");
    return v;
}

/// Las plantillas del programa son por idioma (Demos/<código>/<nombre>, de assets/demo,
/// tools/generar/plantillas.py): la lista es la del idioma del operador (o la del primero de
/// sus respaldos que las tenga). Cambiar el idioma del operador cambia la lista al reiniciar.
fs::path carpetaDemos() {
    const fs::path raiz = ba::platform::bundleRoot() / "Demos";
    std::error_code ec;
    for (const std::string& c : idiomasDeDemos())
        if (fs::is_directory(raiz / deU8(c), ec)) return raiz / deU8(c);
    return raiz / "es";
}

/// Una plantilla del programa por su nombre: la del idioma del operador y, si no está (una
/// guardada con el nombre en otro idioma), la del primero que la tenga.
fs::path demoPorNombre(const std::string& nombre) {
    const fs::path raiz = ba::platform::bundleRoot() / "Demos";
    std::error_code ec;
    for (const std::string& c : idiomasDeDemos())
        if (fs::is_directory(raiz / deU8(c) / deU8(nombre), ec)) return raiz / deU8(c) / deU8(nombre);
    for (const auto& e : fs::directory_iterator(raiz, ec))
        if (fs::is_directory(e.path() / deU8(nombre), ec)) return e.path() / deU8(nombre);
    return carpetaDemos() / deU8(nombre);
}

/// Sin archivo (o roto): vacío, nunca null.
json leerJson(const fs::path& p) { return ba::persist::leerObjetoJson(p); }

/// Los cuadros por segundo de un lienzo como los guarda video.fps: "25" o "30000/1001" ("" =
/// sin cambiar).
bool cpsValido(const std::string& cps) {
    if (cps.empty()) return true;
    const std::size_t barra = cps.find('/');
    const auto cifras = [](const std::string& s) {
        return !s.empty() && s.size() <= 6 && s.front() != '0' &&
               std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    return barra == std::string::npos ? cifras(cps) : cifras(cps.substr(0, barra)) && cifras(cps.substr(barra + 1));
}

/// Por el escritor único: entero o nada, bajado al disco.
void escribirJson(const fs::path& p, const json& j) { ba::persist::guardarJson(p, j); }

std::uintmax_t bytesDe(const fs::path& dir) {
    std::uintmax_t n = 0;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) n += it->file_size(ec);
    return n;
}

/// Copia una configuración entera, menos lo que no se lleva (grabaciones, lo que
/// compartieron los invitados, lo preparado para restaurar). `sinHistorial` (un evento
/// nuevo): tampoco sus eventos, lo exportado ni la sesión (orden del día, quórum, votos).
std::string copiar(const fs::path& de, const fs::path& a, bool conGrabaciones, bool sinHistorial = false) {
    ba::persist::cola().vaciar(); // lo encolado (el guion, el padrón…), en el disco antes de copiar
    std::error_code ec;
    fs::create_directories(a, ec);
    for (const auto& e : fs::directory_iterator(de, ec)) {
        const std::string n = aU8(e.path().filename());
        if (n == "configuracion.json" || n == "Shares" || n == "Logs" || n == "Runtime" || (!conGrabaciones && n == "Recordings")) continue;
        if (sinHistorial && (n == "Eventos" || n == "Recordings" || n == "Exportado" || n == "Papelera")) continue;
        std::error_code e2;
        if (e.is_directory())
            fs::copy(e.path(), a / e.path().filename(), fs::copy_options::recursive | fs::copy_options::skip_existing, e2);
        else
            fs::copy_file(e.path(), a / e.path().filename(), fs::copy_options::skip_existing, e2);
        if (e2) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo copiar %1: %2"), {n, e2.message()});
    }
    fs::remove_all(a / "Config" / ".restaurar", ec);
    // Config/sesiones/: las sesiones anteriores enteras, también lo que se trató en reserva.
    // oficio.copia.json: la copia de los datos de antes, con la gente que estaba.
    if (sinHistorial)
        for (const char* f : {"orden-del-dia.json", "quorum.json", "votaciones-oficiales.json", "sesion-cuerpo.json", "al-aire.json", "sesiones", "oficio.copia.json"})
            fs::remove_all(a / "Config" / f, ec);
    return {};
}

/// Lo de fábrica que trae el programa (Graficos/, Extensiones/) y le falta.
void sembrar(const fs::path& a) {
    for (const char* d : {"Graficos", "Extensiones"}) {
        std::error_code ec;
        const fs::path de = ba::platform::bundleRoot() / d;
        if (fs::is_directory(de, ec))
            fs::copy(de, a / d, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
    }
}
/// La mosca de la bandera va en las plantillas de la completa. En una versión especializada, un proyecto
/// nuevo arranca sin ella: no es de su oficio y la gente no sabe de dónde salió.
void sacarBandera(const fs::path& a) {
    const fs::path app = a / "Config" / "app.json";
    json j = ba::persist::leerConfig(app);
    if (!j.is_object() || !j.contains("scenes") || !j["scenes"].is_array()) return;
    bool saco = false;
    for (json& e : j["scenes"]) {
        if (!e.is_object() || !e.contains("sources") || !e["sources"].is_array()) continue;
        json quedan = json::array();
        for (const json& f : e["sources"]) {
            const json aj = f.is_object() ? f.value("settings", json::object()) : json::object();
            if (aj.is_object() && aj.contains("file") && aj["file"] == "Media/bandera-malvinas.png") saco = true;
            else quedan.push_back(f);
        }
        e["sources"] = std::move(quedan);
    }
    if (saco) ba::persist::guardarConfigYa(app, j);
}
/// «repetir:<evento>» y «repetir-lista:<evento>»: el evento de donde sale; vacío si no es eso.
std::string aRepetir(const std::string& desde, bool* conLista = nullptr) {
    for (const char* p : {"repetir:", "repetir-lista:"})
        if (desde.rfind(p, 0) == 0) {
            if (conLista != nullptr) *conLista = std::string(p) == "repetir-lista:";
            return desde.substr(std::string(p).size());
        }
    return {};
}

/// Lo preparado para darlo otra vez con otra gente (la misma clase, otro curso): ajustes, medios,
/// documentos, guion, textos y página. Lo que pasó y quiénes estaban no va: de la carpeta del evento
/// se lleva solo lo nombrado acá, así un archivo nuevo no se copia sin querer. `conLista`: la gente
/// también, sin marcar que vino.
std::string copiarParaRepetir(const fs::path& de, const fs::path& a, bool conLista) {
    if (const std::string e = copiar(de, a, false, true); !e.empty()) return e;
    std::error_code ec;
    // Los datos de la herramienta de la versión: los que saben empezar de nuevo; los demás, vacíos.
    if (const json doc = leerJson(a / "Config" / "oficio.json"); doc.is_object()) {
        json nuevo = json::object();
        for (const auto& [tipo, datos] : doc.items()) {
            const oficio::Oficio* o = oficio::buscar(tipo);
            if (o == nullptr || !o->acciones().contains("reiniciar")) continue;
            json d = oficio::completar(*o, datos);
            if (!oficio::hacer(*o, d, "reiniciar", {{"lista", conLista}}, {}).empty()) continue;
            // La lista del curso, sin las marcas de a quién ya le tocó.
            if (conLista && o->acciones().contains("alumnos")) {
                json nombres = json::array();
                for (const auto& x : datos.value("alumnos", json::array()))
                    if (x.is_object()) nombres.push_back(x.value("nombre", std::string()));
                oficio::hacer(*o, d, "alumnos", {{"nombres", nombres}}, {});
            }
            nuevo[tipo] = d;
        }
        ba::persist::guardarConfigYa(a / "Config" / "oficio.json", nuevo);
    }
    evento::EventoStore viejo(de / "Eventos");
    std::string ruta = viejo.enCurso();
    if (ruta.empty()) ruta = viejo.ultimoTocado();
    if (ruta.empty()) return {};
    const fs::path origen = de / "Eventos" / deU8(ruta), destino = a / "Eventos" / deU8(ruta);
    fs::create_directories(destino, ec);
    for (const char* n : {"evento.json", "tema.json", "Medios", "Discursos", "Web"}) {
        if (!fs::exists(origen / n, ec)) continue;
        fs::copy(origen / n, destino / n, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo copiar %1: %2"), {n, ec.message()});
    }
    // El vivo de aquella vez no es el de esta.
    if (json sitio = leerJson(destino / "Web" / "sitio.json"); sitio.is_object() && sitio.erase("vivos") > 0)
        escribirJson(destino / "Web" / "sitio.json", sitio);
    if (conLista) {
        json p = leerJson(origen / "padron.json");
        json gente = json::array();
        for (const auto& x : p.is_object() ? p.value("gente", json::array()) : json::array()) {
            evento::Asistente q = evento::Asistente::deJson(x);
            q.estado = evento::Asistente{}.estado;
            q.llegoMs = 0;
            q.porDonde.clear();
            q.registro.clear();
            q.codigo.clear(); // al abrirlo le toca uno nuevo: con el de la otra vez no se entra ni se vota
            gente.push_back(q.aJson());
        }
        if (!gente.empty()) escribirJson(destino / "padron.json", {{"gente", gente}});
    }
    return {};
}

/// Copia TOTAL de un evento, menos los códigos de la gente (`sinCodigos`). (Copia es copia: web, guion, padrón, medios, orden del día,
/// votaciones, historial, grabaciones, lo compartido…). Solo quedan afuera lo de la app
/// andando (Logs/, Runtime/), su ficha (configuracion.json: la nueva tiene la suya) y el
/// estado al aire (al-aire.json: una copia no sale al aire sola al abrirla). Va sumando
/// en `hechos` los bytes copiados (el progreso que ve el operador).
std::string copiarTodo(const fs::path& de, const fs::path& a, std::atomic<std::uintmax_t>* hechos) {
    ba::persist::cola().vaciar(); // lo encolado (el guion, el padrón…), en el disco antes de copiar
    std::error_code ec;
    fs::create_directories(a, ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo crear %1: %2"), {aU8(a), ec.message()});
    for (auto it = fs::recursive_directory_iterator(de, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::path rel = fs::relative(it->path(), de, ec);
        if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo copiar: %1"), {ec.message()});
        const std::string arriba = aU8(*rel.begin());
        if (arriba == "configuracion.json" || arriba == "Logs" || arriba == "Runtime" ||
            (it.depth() == 1 && arriba == "Config" && aU8(rel.filename()) == "al-aire.json") ||
            (arriba == "Config" && rel.string().find(".restaurar") != std::string::npos)) {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            continue;
        }
        std::error_code e2;
        if (it->is_symlink(e2))
            fs::copy_symlink(it->path(), a / rel, e2);
        else if (it->is_directory(e2))
            fs::create_directories(a / rel, e2);
        else if (it->is_regular_file(e2)) {
            fs::create_directories((a / rel).parent_path(), e2);
            fs::copy_file(it->path(), a / rel, fs::copy_options::overwrite_existing, e2);
            if (!e2 && hechos) *hechos += it->file_size(e2);
        }
        if (e2) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo copiar %1: %2"), {aU8(rel), e2.message()});
    }
    return ec ? ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo recorrer %1: %2"), {aU8(de), ec.message()}) : std::string();
}

/// Los códigos de la gente (con uno se entra y se vota) son de un solo evento: en la copia van vacíos y al
/// abrirla les toca uno nuevo. Con los papelitos ya repartidos no se vota en ella. Una votación que quedó
/// abierta tampoco sigue: sus habilitados son los códigos de antes.
void sinCodigos(const fs::path& a) {
    std::error_code ec;
    const auto vaciar = [](json& gente) {
        bool habia = false;
        for (json& x : gente)
            if (x.is_object() && !x.value("codigo", json()).is_null() && x["codigo"] != "") x["codigo"] = "", habia = true;
        return habia;
    };
    std::vector<fs::path> padrones;
    for (const auto& e : fs::recursive_directory_iterator(a / "Eventos", ec))
        if (e.path().filename() == "padron.json") padrones.push_back(e.path());
    for (const fs::path& p : padrones)
        if (json j = leerJson(p); j.is_object() && j.contains("gente") && j["gente"].is_array() && vaciar(j["gente"])) escribirJson(p, j);
    for (const char* n : {"oficio.json", "oficio.copia.json"}) {
        const fs::path oficio = a / "Config" / n;
        json doc = leerJson(oficio);
        bool habia = false;
        if (doc.is_object())
            for (auto& [tipo, d] : doc.items())
                if (d.is_object() && d.contains("miembros") && d["miembros"].is_array()) habia = vaciar(d["miembros"]) || habia;
        if (habia) ba::persist::guardarConfigYa(oficio, doc);
    }
}
} // namespace

json eventoDeEscenario(const std::string& escenario) {
    if (escenario.empty()) return nullptr;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(carpetaDemos(), ec)) {
        if (!e.is_directory()) continue;
        const json meta = leerJson(e.path() / "configuracion.json");
        if (meta.value("plantillaDatos", json::object()).value("escenario", std::string()) != escenario) continue;
        for (const auto& ev : fs::directory_iterator(e.path() / "Eventos", ec)) {
            const json j = leerJson(ev.path() / "evento.json");
            if (j.contains("bloques") || j.contains("linea")) return j;
        }
    }
    return nullptr;
}

Configuraciones::Configuraciones(std::function<QString()> reiniciar, QObject* parent)
    : QObject(parent), reiniciar_(std::move(reiniciar)) {
    progresoCopia_.setInterval(300);
    connect(&progresoCopia_, &QTimer::timeout, this, &Configuraciones::copiaCambio);
    // Antes que nadie (la primera conexión): quien lea por este aviso, lee del disco.
    connect(this, &Configuraciones::cambio, this, [this]() {
        for (Leida* l : {&lista_, &papelera_, &plantillas_, &plantillasAdmin_}) l->hasta = {};
    });
    // Cada vez que cambia la lista (crear, borrar, renombrar), se vuelve a medir.
    connect(this, &Configuraciones::cambio, this, [this]() {
        if (avisandoTamanos_) return; // el aviso de la medición misma
        if (midiendo_) otraVez_ = true; // cambió mientras se medía: al terminar, de nuevo
        else medir();
    });
    medir();
}

void Configuraciones::medir() {
    if (midiendo_.exchange(true)) return;
    QPointer<Configuraciones> yo(this);
    const fs::path raiz = datos() / "Configuraciones";
    QThreadPool::globalInstance()->start([yo, raiz]() {
        std::map<std::string, Tamano> t;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(raiz, ec)) {
            const std::string n = aU8(e.path().filename());
            if (!e.is_directory() || n.empty() || n[0] == '.') continue;
            t[n] = {bytesDe(e.path()), bytesDe(e.path() / "Recordings")};
        }
        for (const auto& e : fs::directory_iterator(raiz / ".papelera", ec))
            if (e.is_directory()) t[".papelera/" + aU8(e.path().filename())] = {bytesDe(e.path()), 0};
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [yo, t = std::move(t)]() mutable {
                if (!yo) return;
                {
                    std::lock_guard<std::mutex> l(yo->tamanosM_);
                    yo->tamanos_ = std::move(t);
                }
                yo->midiendo_ = false;
                yo->avisandoTamanos_ = true;
                emit yo->cambio();
                yo->avisandoTamanos_ = false;
                if (yo->otraVez_) {
                    yo->otraVez_ = false;
                    yo->medir();
                }
            },
            Qt::QueuedConnection);
    });
}

fs::path Configuraciones::datos() const { return ba::platform::dataRoot(); }
fs::path Configuraciones::carpeta(const std::string& nombre) const { return datos() / "Configuraciones" / deU8(nombre); }

std::string Configuraciones::nombreValido(const std::string& n) {
    if (n.empty() || n.size() > 60) return ba::i18n::traducir("configuraciones", "el nombre tiene que tener entre 1 y 60 letras");
    if (n[0] == '.' || n.find_first_of("/\\:*?\"<>|") != std::string::npos || n.find("..") != std::string::npos)
        return ba::i18n::traducir("configuraciones", "el nombre no puede tener / \\ : * ? \" < > | ni empezar con punto");
    return {};
}

std::string Configuraciones::activa() const { return ba::platform::configActiva(datos()); }

namespace {
/// La que arma el programa la primera vez, mientras nadie haya hecho nada en ella: ni un evento
/// (la jornada del día la crea el programa solo) ni una grabación.
bool nadieLaUso(const fs::path& conf) {
    const auto conAlgo = [](const fs::path& d) {
        std::error_code ec;
        return fs::is_directory(d, ec) && !fs::is_empty(d, ec);
    };
    if (conAlgo(conf / "Recordings")) return false;
    const fs::path eventos = conf / "Eventos";
    if (!conAlgo(eventos)) return true;
    for (const evento::Ficha& f : evento::EventoStore(eventos).listar())
        if (!f.datos.automatico || f.bloques > 0 || conAlgo(eventos / deU8(f.carpeta) / "Grabaciones")) return false;
    return true;
}
} // namespace

json Configuraciones::listar() const {
    json out = json::array();
    std::error_code ec;
    const std::string act = activa();
    for (const auto& e : fs::directory_iterator(datos() / "Configuraciones", ec)) {
        const std::string n = aU8(e.path().filename());
        if (!e.is_directory() || n.empty() || n[0] == '.') continue;
        const json meta = leerJson(e.path() / "configuracion.json");
        const bool sinUsar = !meta.contains("desde") && nadieLaUso(e.path());
        out.push_back({{"nombre", n},
                       {"sin_usar", sinUsar},
                       {"activa", n == act},
                       {"descripcion", meta.value("descripcion", std::string())},
                       {"creada_ms", meta.value("creada_ms", 0LL)},
                       {"desde", meta.value("desde", std::string())},
                       {"plantilla", meta.value("plantilla", false)}});
        // La primera, que arma el programa: la carpeta no cambia, lo que se lee va en el idioma de la ventana.
        if (n == "Principal") out.back()["titulo"] = ba::i18n::traducir("configuraciones", "Principal");
        std::lock_guard<std::mutex> l(tamanosM_);
        if (const auto it = tamanos_.find(n); it != tamanos_.end()) {
            out.back()["bytes"] = it->second.total;
            out.back()["bytes_grabaciones"] = it->second.grabaciones;
        } else
            out.back()["midiendo"] = true; // todavía no se sabe cuánto ocupa
    }
    std::sort(out.begin(), out.end(), [](const json& a, const json& b) { return a["nombre"] < b["nombre"]; });
    return out;
}

json Configuraciones::demos() const {
    json out = json::array();
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(carpetaDemos(), ec)) {
        if (!e.is_directory()) continue;
        const json meta = leerJson(e.path() / "configuracion.json");
        out.push_back({{"nombre", aU8(e.path().filename())}, {"descripcion", meta.value("descripcion", std::string())}});
    }
    return out;
}

std::string Configuraciones::crear(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                                   bool conGrabaciones) {
    const std::string e = crearSinAvisar(nombre, desde, descripcion, conGrabaciones);
    if (e.empty()) emit cambio();
    return e;
}

std::string Configuraciones::crearSinAvisar(const std::string& nombre, const std::string& desde,
                                            const std::string& descripcion, bool conGrabaciones) {
    if (const std::string e = nombreValido(nombre); !e.empty()) return e;
    const fs::path dst = carpeta(nombre);
    std::error_code ec;
    if (fs::exists(dst, ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "ya hay una configuración «%1»"), {nombre});
    std::string err;
    std::string desc = descripcion;
    if (desde.empty() || desde == "vacia") {
        fs::create_directories(dst / "Config", ec);
        if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo crear %1: %2"), {aU8(dst), ec.message()});
    } else if (desde.rfind("demo:", 0) == 0) {
        const fs::path de = demoPorNombre(desde.substr(5));
        if (!fs::is_directory(de, ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ninguna demo «%1»"), {desde.substr(5)});
        err = copiar(de, dst, true);
        if (desc.empty()) desc = leerJson(de / "configuracion.json").value("descripcion", std::string());
    } else if (desde.rfind("evento:", 0) == 0) {
        // evento:<carpeta del evento>/<inicio|cierre|ultima>: su foto de Config/ + lo demás de la actual.
        const std::string resto = desde.substr(7);
        const auto barra = resto.rfind('/');
        if (barra == std::string::npos) return "evento:<carpeta>/<inicio|cierre|ultima>";
        const fs::path eventos = ba::platform::configRoot() / "Eventos";
        const json foto = leerJson(eventos / deU8(resto.substr(0, barra)) / "config" / (resto.substr(barra + 1) + ".json"));
        if (!foto.contains("archivos")) return ba::i18n::traducir("configuraciones", "no encuentro esa foto de la configuración del evento");
        err = copiar(ba::platform::configRoot(), dst, false);
        if (err.empty()) {
            fs::remove_all(dst / "Config", ec);
            evento::FotosConfig fc(ba::platform::configRoot() / "Config", eventos / ".objetos");
            for (const auto& [rel, info] : foto["archivos"].items()) {
                const json contenido = fc.leer(info.value("sha", std::string()));
                if (contenido.is_null()) continue;
                // Lo tapado (secretos) toma el valor de la configuración de ahora.
                const json actual = leerJson(ba::platform::configRoot() / "Config" / deU8(rel));
                escribirJson(dst / "Config" / deU8(rel),
                             evento::FotosConfig::conTapadosDe(json{{"x", contenido}}, json{{"x", actual}})["x"]);
            }
        }
    } else {
        // "actual" u otra configuración por su nombre.
        const fs::path de = desde == "actual" ? ba::platform::configRoot() : carpeta(desde);
        if (!fs::is_directory(de, ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ninguna configuración «%1»"), {desde});
        err = copiar(de, dst, conGrabaciones);
    }
    if (!err.empty()) {
        fs::remove_all(dst, ec);
        return err;
    }
    sembrar(dst);
    escribirJson(dst / "configuracion.json", {{"descripcion", desc},
                                              {"creada_ms", QDateTime::currentMSecsSinceEpoch()},
                                              {"desde", desde.empty() ? std::string("vacia") : desde}});
    return {};
}

std::string Configuraciones::nuevoEvento(const std::string& nombre, const std::string& desde,
                                         const std::string& descripcion, const std::string& cps) {
    const std::string e = crearEvento(nombre, desde, descripcion, nullptr, cps);
    if (e.empty()) emit cambio();
    return e;
}

std::string Configuraciones::origenDe(const std::string& desde, std::filesystem::path* de) const {
    std::error_code ec;
    const std::string origen = desde.empty() ? std::string("cero") : desde;
    if (origen == "cero" || origen.rfind("evento:", 0) == 0) return {};
    if (const std::string r = aRepetir(origen); !r.empty()) return origenDe(r, de);
    if (origen.rfind("plantilla:", 0) == 0 || origen.rfind("demo:", 0) == 0) {
        const std::string n = origen.substr(origen.find(':') + 1);
        const fs::path demo = demoPorNombre(n);
        // La copia propia marcada como plantilla (una del programa editada) le gana a la original.
        const bool propia = fs::is_directory(carpeta(n), ec) && leerJson(carpeta(n) / "configuracion.json").value("plantilla", false);
        *de = propia ? carpeta(n) : fs::is_directory(demo, ec) ? demo : carpeta(n);
        return fs::is_directory(*de, ec) ? std::string() : ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ninguna plantilla «%1»"), {n});
    }
    *de = origen == "actual" ? ba::platform::configRoot() : carpeta(origen);
    return fs::is_directory(*de, ec) ? std::string() : ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {origen});
}

std::string Configuraciones::crearEvento(const std::string& nombre, const std::string& desde,
                                         const std::string& descripcion, std::atomic<std::uintmax_t>* hechos,
                                         const std::string& cps) {
    if (const std::string e = nombreValido(nombre); !e.empty()) return e;
    if (!cpsValido(cps))
        return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "«%1» no son cuadros por segundo (25, 50, 30000/1001…)"), {cps});
    const fs::path dst = carpeta(nombre);
    std::error_code ec;
    if (fs::exists(dst, ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "ya hay un evento «%1»"), {nombre});
    std::string err;
    const std::string origen = desde.empty() ? std::string("cero") : desde;
    fs::path de;
    if (origen == "cero") {
        fs::create_directories(dst / "Config", ec);
        if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo crear %1: %2"), {aU8(dst), ec.message()});
    } else if (origen.rfind("evento:", 0) == 0) {
        // Cómo estaba un evento cerrado: la foto de su Config/ (no es una copia del evento).
        err = crearSinAvisar(nombre, origen, descripcion);
        if (err.empty()) {
            for (const char* d : {"Eventos", "Recordings", "Exportado"}) fs::remove_all(dst / d, ec);
            for (const char* f : {"orden-del-dia.json", "quorum.json", "votaciones-oficiales.json", "sesion-cuerpo.json", "al-aire.json", "sesiones", "oficio.copia.json"})
                fs::remove_all(dst / "Config" / f, ec);
        }
    } else {
        // Copiando el actual, otro evento o una plantilla: COPIA TOTAL.
        if (const std::string e = origenDe(origen, &de); !e.empty()) return e;
        bool conLista = false;
        const bool total = aRepetir(origen, &conLista).empty();
        err = total ? copiarTodo(de, dst, hechos) : copiarParaRepetir(de, dst, conLista);
        if (total && err.empty()) sinCodigos(dst);
    }
    if (!err.empty()) {
        fs::remove_all(dst, ec);
        return err;
    }
    sembrar(dst);
    if (!ba::programa::esLaCompleta() && !de.empty() && aRepetir(origen).empty() && leerJson(de / "configuracion.json").value("plantilla", false))
        sacarBandera(dst);
    // Su evento en curso: el de la copia (su guion, su web, su padrón…); si no hay uno en
    // curso, el que trae (una plantilla trae su guion sin marcarlo en curso: antes se
    // creaba uno vacío y el guion de la plantilla no llegaba); si no trae ninguno (de
    // cero, de una foto), uno nuevo con su nombre.
    evento::EventoStore store(dst / "Eventos");
    std::string ruta = store.enCurso();
    if (ruta.empty()) {
        ruta = store.ultimoTocado();
        // El guion de una plantilla se llama como ella («‹Asamblea General›», un texto
        // para completar): toma el nombre del evento nuevo, y su carpeta también (con
        // ese nombre salen la web, el padrón y las grabaciones).
        if (!ruta.empty() && !de.empty() && (!aRepetir(origen).empty() || leerJson(de / "configuracion.json").value("plantilla", false)))
            ruta = renombrarGuion(store, dst / "Eventos", ruta, nombre);
        std::string e2;
        if (!ruta.empty()) store.iniciar(ruta, QDateTime::currentMSecsSinceEpoch(), &e2);
    }
    if (ruta.empty()) {
        std::string e2;
        ruta = store.crear(nombre, &e2);
        if (ruta.empty()) {
            fs::remove_all(dst, ec);
            return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo crear su guion: %1"), {e2});
        }
        store.iniciar(ruta, QDateTime::currentMSecsSinceEpoch(), &e2);
    }
    // El lienzo de la región que se eligió (F2-17): se ofrece al crear, nunca se cambia solo.
    if (!cps.empty()) {
        // Es un archivo de Config/ (con su esquema) que todavía no guarda nadie por la cola.
        const fs::path app = dst / "Config" / "app.json";
        json j = ba::persist::leerConfig(app);
        j["video"]["fps"] = cps.find('/') == std::string::npos ? json(std::stoi(cps)) : json(cps);
        ba::persist::guardarConfigYa(app, j);
    }
    escribirJson(dst / "configuracion.json", {{"descripcion", descripcion},
                                              {"creada_ms", QDateTime::currentMSecsSinceEpoch()},
                                              {"desde", origen},
                                              {"evento", ruta}});
    return {};
}

QString Configuraciones::nuevoEventoAparte(const QString& nombre, const QString& desde, bool abrir,
                                           std::function<void(QString)> listo, const QString& cpsQ) {
    const std::string n = nombre.toStdString(), d = desde.toStdString(), cps = cpsQ.toStdString();
    if (!cpsValido(cps))
        return QString::fromStdString(ba::i18n::llenar(ba::i18n::traducir("configuraciones", "«%1» no son cuadros por segundo (25, 50, 30000/1001…)"), {cps}));
    if (!copia_.isEmpty()) return QString::fromStdString(ba::i18n::llenar(ba::i18n::traducir("configuraciones", "ya se está copiando «%1»"), {copia_.value("nombre").toString().toStdString()}));
    if (const std::string e = nombreValido(n); !e.empty()) return QString::fromStdString(e);
    std::error_code ec;
    if (fs::exists(carpeta(n), ec)) return tr("ya hay un evento «%1»").arg(nombre);
    fs::path de;
    if (const std::string e = origenDe(d, &de); !e.empty()) return QString::fromStdString(e);
    // Lo que va a copiar (para el progreso): lo medido, o se mide ahora.
    std::uintmax_t total = 0;
    if (!de.empty()) {
        std::lock_guard<std::mutex> l(tamanosM_);
        const auto it = tamanos_.find(aU8(de.filename()));
        if (it != tamanos_.end()) total = it->second.total;
    }
    // `origen`: el evento del que se copia (si es uno de la lista): no se borra ni se renombra mientras tanto.
    const std::string origen = !de.empty() && de.parent_path() == datos() / "Configuraciones" ? aU8(de.filename()) : std::string();
    copia_ = QVariantMap{{"nombre", nombre}, {"origen", QString::fromStdString(origen)}, {"hechos", 0.0},
                         {"total", static_cast<double>(total)}};
    emit copiaCambio();
    progresoCopia_.start();
    QPointer<Configuraciones> yo(this);
    auto hechos = std::make_shared<std::atomic<std::uintmax_t>>(0);
    copiaContador_ = hechos;
    QThreadPool::globalInstance()->start([yo, n, d, cps, abrir, hechos, listo = std::move(listo), total, de]() mutable {
        std::uintmax_t t = total;
        if (t == 0 && !de.empty()) t = bytesDe(de);
        QMetaObject::invokeMethod(
            QCoreApplication::instance(), [yo, t]() { if (yo && !yo->copia_.isEmpty()) yo->copia_["total"] = static_cast<double>(t); },
            Qt::QueuedConnection);
        const std::string e = yo ? yo->crearEvento(n, d, {}, hechos.get(), cps) : ba::i18n::traducir("configuraciones", "se cerró la app");
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [yo, n, e, abrir0 = abrir, listo = std::move(listo)]() {
                if (!yo) return;
                // Con algo al aire no se abre (reinicia): queda creado (se mira al terminar la copia).
                const bool abrir = abrir0 && yo->puedeCambiar().empty();
                yo->progresoCopia_.stop();
                yo->copia_.clear();
                yo->copiaContador_.reset();
                emit yo->copiaCambio();
                QString res = QString::fromStdString(e);
                if (e.empty()) {
                    emit yo->cambio();
                    if (abrir) {
                        if (const std::string e2 = yo->activar(n); !e2.empty()) res = QString::fromStdString(e2);
                    }
                }
                emit yo->nuevoEventoListo(QString::fromStdString(n), res, abrir && res.isEmpty());
                if (listo) listo(res);
                if (abrir && res.isEmpty()) yo->reiniciar();
            },
            Qt::QueuedConnection);
    });
    return {};
}

json Configuraciones::separarEventos(const fs::path& datos) {
    json hecho = json::array();
    json marcas = leerJson(datos / "migraciones.json");
    if (marcas.value("un-evento-por-carpeta", false)) return hecho;
    std::error_code ec;
    const fs::path raiz = datos / "Configuraciones";
    const fs::path respaldo = datos / "Respaldos" / ("eventos-antes-de-separar-" + std::to_string(QDateTime::currentSecsSinceEpoch()));
    std::vector<fs::path> carpetas;
    for (const auto& e : fs::directory_iterator(raiz, ec))
        if (e.is_directory() && !aU8(e.path().filename()).empty() && aU8(e.path().filename())[0] != '.')
            carpetas.push_back(e.path());
    for (const fs::path& c : carpetas) {
        evento::EventoStore st(c / "Eventos");
        const std::string enCurso = st.enCurso();
        // Los eventos «propios» (no las jornadas que se crean solas).
        std::vector<evento::Ficha> propios;
        for (const auto& f : st.listar())
            if (!st.datos(f.carpeta).automatico) propios.push_back(f);
        if (propios.size() <= 1) continue;
        // Se queda el en curso; si el en curso es una jornada (o ninguno), el último tocado.
        std::string queda = enCurso;
        if (std::none_of(propios.begin(), propios.end(), [&](const evento::Ficha& f) { return f.carpeta == queda; }))
            queda = st.ultimoTocado();
        if (std::none_of(propios.begin(), propios.end(), [&](const evento::Ficha& f) { return f.carpeta == queda; }))
            queda = propios.front().carpeta;
        fs::create_directories(respaldo / c.filename(), ec);
        fs::copy(c / "Eventos", respaldo / c.filename() / "Eventos", fs::copy_options::recursive, ec);
        for (const auto& f : propios) {
            if (f.carpeta == queda) continue;
            // El nombre de la carpeta nueva: el del evento (válido y sin pisar otra).
            std::string base = f.nombre.empty() ? aU8(fs::path(deU8(f.carpeta)).filename()) : f.nombre;
            for (char& ch : base)
                if (std::string("/\\:*?\"<>|").find(ch) != std::string::npos) ch = '-';
            while (!base.empty() && base[0] == '.') base.erase(0, 1);
            if (base.size() > 50) base.resize(50);
            if (base.empty()) base = "Evento";
            std::string nombre = base;
            for (int i = 2; fs::exists(raiz / deU8(nombre), ec); ++i) nombre = base + " (" + std::to_string(i) + ")";
            const fs::path dst = raiz / deU8(nombre);
            if (const std::string e = copiar(c, dst, false, true); !e.empty()) {
                fs::remove_all(dst, ec);
                hecho.push_back({{"evento", f.nombre}, {"de", aU8(c.filename())}, {"error", e}});
                continue;
            }
            const fs::path hoja = fs::path(deU8(f.carpeta)).filename();
            fs::create_directories(dst / "Eventos", ec);
            fs::rename(c / "Eventos" / deU8(f.carpeta), dst / "Eventos" / hoja, ec);
            if (ec) { // otro disco: copiar y borrar
                ec.clear();
                fs::copy(c / "Eventos" / deU8(f.carpeta), dst / "Eventos" / hoja, fs::copy_options::recursive, ec);
                if (!ec) fs::remove_all(c / "Eventos" / deU8(f.carpeta), ec);
            }
            // Las fotos de Config/ de sus capítulos (por contenido).
            fs::copy(c / "Eventos" / ".objetos", dst / "Eventos" / ".objetos",
                     fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
            evento::EventoStore nuevo(dst / "Eventos");
            const std::string h = aU8(hoja);
            if (nuevo.datos(h).estado != "terminado") nuevo.iniciar(h, QDateTime::currentMSecsSinceEpoch());
            escribirJson(dst / "configuracion.json", {{"descripcion", ba::i18n::llenar(ba::i18n::traducir("configuraciones", "Separado de «%1»"), {aU8(c.filename())})},
                                                      {"creada_ms", QDateTime::currentMSecsSinceEpoch()},
                                                      {"desde", aU8(c.filename())},
                                                      {"evento", h}});
            hecho.push_back({{"evento", f.nombre}, {"de", aU8(c.filename())}, {"a", nombre}});
        }
    }
    marcas["un-evento-por-carpeta"] = true;
    escribirJson(datos / "migraciones.json", marcas);
    return hecho;
}

std::string Configuraciones::marcarPlantilla(const std::string& nombre, bool plantilla) {
    std::error_code ec;
    if (!fs::is_directory(carpeta(nombre), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {nombre});
    json meta = leerJson(carpeta(nombre) / "configuracion.json");
    meta["plantilla"] = plantilla;
    escribirJson(carpeta(nombre) / "configuracion.json", meta);
    emit cambio();
    return {};
}

json Configuraciones::plantillasAdmin() const {
    const json ajustes = leerJson(datos() / "plantillas.json");
    const json orden = ajustes.value("orden", json::array()), ocultas = ajustes.value("ocultas", json::array());
    const json nombres = ajustes.value("nombres", json::object()), descs = ajustes.value("descripciones", json::object());
    const auto en = [](const json& arr, const std::string& v) { return std::find(arr.begin(), arr.end(), v) != arr.end(); };
    std::map<std::string, json> t; // por carpeta
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(carpetaDemos(), ec)) {
        if (!e.is_directory()) continue;
        const json meta = leerJson(e.path() / "configuracion.json");
        const std::string id = aU8(e.path().filename());
        t[id] = {{"id", id}, {"descripcion", meta.value("descripcion", std::string())},
                 {"datos", meta.value("plantillaDatos", json::object())}, {"programa", true}, {"propia", false}};
    }
    const std::string act = activa();
    for (const auto& c : listar()) {
        if (!c.value("plantilla", false)) continue;
        const std::string id = c.value("nombre", std::string());
        const json meta = leerJson(carpeta(id) / "configuracion.json");
        json& x = t[id];
        if (!x.is_object()) x = {{"id", id}, {"programa", false}, {"datos", json::object()}};
        x["propia"] = true;
        if (!meta.value("descripcion", std::string()).empty()) x["descripcion"] = meta.value("descripcion", std::string());
        if (meta.contains("plantillaDatos") && meta["plantillaDatos"].is_object()) x["datos"] = meta["plantillaDatos"];
    }
    std::vector<json> l;
    for (auto& [id, x] : t) {
        const json d = x.value("datos", json::object());
        json o{{"id", id},
               {"carpeta", id},
               {"nombre", nombres.value(id, id)},
               {"descripcion", descs.value(id, x.value("descripcion", std::string()))},
               {"escenario", d.value("escenario", std::string())},
               {"icono", d.value("icono", std::string("▣"))},
               {"visible", !en(ocultas, id)},
               {"programa", x.value("programa", false)},
               {"propia", x.value("propia", false)},
               {"editada", x.value("programa", false) && x.value("propia", false)},
               {"activa", id == act}};
        // Lo ordenado a mano primero (en ese orden); después el orden de fábrica.
        const auto it = std::find(orden.begin(), orden.end(), id);
        o["_pos"] = it != orden.end() ? static_cast<int>(it - orden.begin()) : 1000 + d.value("orden", 500);
        l.push_back(o);
    }
    std::stable_sort(l.begin(), l.end(), [](const json& a, const json& b) { return a["_pos"].get<int>() < b["_pos"].get<int>(); });
    json out = json::array();
    for (auto& o : l) {
        o.erase("_pos");
        out.push_back(o);
    }
    return out;
}

json Configuraciones::plantillas() const {
    json out = json::array();
    for (const auto& p : plantillasAdmin())
        if (p.value("visible", true))
            out.push_back({{"nombre", p["nombre"]}, {"carpeta", p["carpeta"]}, {"descripcion", p["descripcion"]},
                           {"demo", p["programa"]}, {"escenario", p["escenario"]}, {"icono", p["icono"]}});
    return out;
}

std::string Configuraciones::plantillaAjustar(const std::string& id, const json& cambios) {
    bool hay = false;
    for (const auto& p : plantillasAdmin()) hay = hay || p.value("id", std::string()) == id;
    if (!hay) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay una plantilla «%1»"), {id});
    json a = leerJson(datos() / "plantillas.json");
    if (!a.is_object()) a = json::object();
    if (cambios.contains("nombre") && cambios["nombre"].is_string()) {
        const std::string n = cambios["nombre"];
        if (n.empty() || n == id) a["nombres"].erase(id);
        else a["nombres"][id] = n;
    }
    if (cambios.contains("descripcion") && cambios["descripcion"].is_string()) a["descripciones"][id] = cambios["descripcion"];
    if (cambios.contains("visible") && cambios["visible"].is_boolean()) {
        json oc = a.value("ocultas", json::array());
        oc.erase(std::remove(oc.begin(), oc.end(), id), oc.end());
        if (!cambios["visible"].get<bool>()) oc.push_back(id);
        a["ocultas"] = oc;
    }
    escribirJson(datos() / "plantillas.json", a);
    emit cambio();
    return {};
}

std::string Configuraciones::plantillaMover(const std::string& id, int delta) {
    std::vector<std::string> ids;
    for (const auto& p : plantillasAdmin()) ids.push_back(p.value("id", std::string()));
    const auto it = std::find(ids.begin(), ids.end(), id);
    if (it == ids.end()) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay una plantilla «%1»"), {id});
    const int i = static_cast<int>(it - ids.begin()), j = std::clamp(i + delta, 0, static_cast<int>(ids.size()) - 1);
    if (i == j) return {};
    std::swap(ids[static_cast<std::size_t>(i)], ids[static_cast<std::size_t>(j)]);
    json a = leerJson(datos() / "plantillas.json");
    if (!a.is_object()) a = json::object();
    a["orden"] = ids;
    escribirJson(datos() / "plantillas.json", a);
    emit cambio();
    return {};
}

std::string Configuraciones::plantillaParaEditar(const std::string& id) {
    std::error_code ec;
    if (!fs::is_directory(carpeta(id), ec)) {
        // Del programa: una copia propia, marcada como plantilla con sus datos (le gana a la original).
        const fs::path demo = demoPorNombre(id);
        if (!fs::is_directory(demo, ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay una plantilla «%1»"), {id});
        if (const std::string e = crearSinAvisar(id, "demo:" + id, "", false); !e.empty()) return e;
        const json original = leerJson(demo / "configuracion.json");
        json meta = leerJson(carpeta(id) / "configuracion.json");
        meta["plantilla"] = true;
        if (original.contains("plantillaDatos")) meta["plantillaDatos"] = original["plantillaDatos"];
        if (meta.value("descripcion", std::string()).empty()) meta["descripcion"] = original.value("descripcion", std::string());
        escribirJson(carpeta(id) / "configuracion.json", meta);
    }
    if (id != activa())
        if (const std::string e = activar(id); !e.empty()) return e;
    emit cambio();
    return {};
}

std::string Configuraciones::plantillaRestablecer(const std::string& id) {
    for (const auto& p : plantillasAdmin())
        if (p.value("id", std::string()) == id) {
            if (!p.value("editada", false)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "«%1» no tiene cambios propios para sacar"), {id});
            if (p.value("activa", false)) return ba::i18n::traducir("configuraciones", "está abierta: pasá a otro evento antes de restablecerla");
            return borrar(id);
        }
    return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay una plantilla «%1»"), {id});
}

std::string Configuraciones::plantillaDesdeActual(const std::string& nombre, const std::string& escenario) {
    const std::string e = plantillaDesdeActualSinAvisar(nombre, escenario);
    if (e.empty()) emit cambio();
    return e;
}

std::string Configuraciones::plantillaDesdeActualSinAvisar(const std::string& nombre, const std::string& escenario) {
    if (const std::string e = crearSinAvisar(nombre, "actual", "", false); !e.empty()) return e;
    json meta = leerJson(carpeta(nombre) / "configuracion.json");
    meta["plantilla"] = true;
    if (!escenario.empty()) meta["plantillaDatos"] = {{"escenario", escenario}};
    escribirJson(carpeta(nombre) / "configuracion.json", meta);
    return {};
}

void Configuraciones::aparte(std::function<std::string()> trabajo, std::function<void(std::string)> listo) {
    QPointer<Configuraciones> yo(this);
    QThreadPool::globalInstance()->start([yo, trabajo = std::move(trabajo), listo = std::move(listo)]() mutable {
        const std::string e = yo ? trabajo() : ba::i18n::traducir("configuraciones", "se cerró la app");
        QMetaObject::invokeMethod(
            yo ? static_cast<QObject*>(yo.data()) : QCoreApplication::instance(),
            [yo, e, listo = std::move(listo)]() {
                if (yo && e.empty()) emit yo->cambio();
                if (listo) listo(e);
            },
            Qt::QueuedConnection);
    });
}

void Configuraciones::crearAparte(const std::string& nombre, const std::string& desde, const std::string& descripcion,
                                  bool conGrabaciones, std::function<void(std::string)> listo) {
    aparte([this, nombre, desde, descripcion, conGrabaciones]() {
        return crearSinAvisar(nombre, desde, descripcion, conGrabaciones);
    }, std::move(listo));
}

void Configuraciones::plantillaDesdeActualAparte(const std::string& nombre, const std::string& escenario,
                                                 std::function<void(std::string)> listo) {
    aparte([this, nombre, escenario]() { return plantillaDesdeActualSinAvisar(nombre, escenario); }, std::move(listo));
}

std::string Configuraciones::activar(const std::string& nombre) {
    std::error_code ec;
    if (!fs::is_directory(carpeta(nombre), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {nombre});
    if (!ba::platform::ponerConfigActiva(datos(), nombre))
        return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo escribir %1"), {"configuraciones.json"});
    emit cambio();
    return {};
}

std::string Configuraciones::renombrar(const std::string& de, const std::string& a) {
    if (const std::string e = nombreValido(a); !e.empty()) return e;
    if (de == activa()) return ba::i18n::traducir("configuraciones", "el evento abierto no se renombra (abrí otro primero)");
    if (const std::string e = enUsoPorLaCopia(de); !e.empty()) return e;
    std::error_code ec;
    if (!fs::is_directory(carpeta(de), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {de});
    if (fs::exists(carpeta(a), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "ya hay un evento «%1»"), {a});
    fs::rename(carpeta(de), carpeta(a), ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo renombrar: %1"), {ec.message()});
    emit cambio();
    return {};
}

std::string Configuraciones::describir(const std::string& nombre, const std::string& descripcion) {
    std::error_code ec;
    if (!fs::is_directory(carpeta(nombre), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {nombre});
    json meta = leerJson(carpeta(nombre) / "configuracion.json");
    meta["descripcion"] = descripcion;
    escribirJson(carpeta(nombre) / "configuracion.json", meta);
    emit cambio();
    return {};
}

std::string Configuraciones::borrar(const std::string& nombre) {
    if (nombre == activa()) return ba::i18n::traducir("configuraciones", "el evento abierto no se borra (abrí otro primero)");
    if (const std::string e = enUsoPorLaCopia(nombre); !e.empty()) return e;
    std::error_code ec;
    if (nombreValido(nombre) != "" || !fs::is_directory(carpeta(nombre), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay ningún evento «%1»"), {nombre});
    const fs::path pap = datos() / "Configuraciones" / ".papelera" /
                         deU8(nombre + "-" + std::to_string(QDateTime::currentSecsSinceEpoch()));
    fs::create_directories(pap.parent_path(), ec);
    fs::rename(carpeta(nombre), pap, ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo mover a la papelera: %1"), {ec.message()});
    emit cambio();
    return {};
}

namespace {
// «<nombre>-<segundos>» (como lo deja borrar): el nombre y cuándo; sin sufijo, la carpeta entera.
// «.borrando»: lo deja vaciar mientras lo borra (o si se cortó la app a mitad): vale como muy viejo.
std::pair<std::string, long long> enPapelera(const std::string& id) {
    if (id.size() > 9 && id.compare(id.size() - 9, 9, ".borrando") == 0) return {id.substr(0, id.size() - 9), 1};
    const auto guion = id.rfind('-');
    if (guion == std::string::npos || guion == 0 || guion + 1 == id.size() ||
        id.find_first_not_of("0123456789", guion + 1) != std::string::npos)
        return {id, 0};
    return {id.substr(0, guion), std::stoll(id.substr(guion + 1)) * 1000};
}
} // namespace

std::string Configuraciones::enUsoPorLaCopia(const std::string& nombre) const {
    if (copia_.isEmpty()) return {};
    const QString n = QString::fromStdString(nombre);
    if (copia_.value("nombre").toString() == n) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "«%1» se está creando (copiando): esperá a que termine"), {nombre});
    if (copia_.value("origen").toString() == n)
        return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "se está copiando «%1» a «%2»: esperá a que termine"), {nombre, copia_.value("nombre").toString().toStdString()});
    return {};
}

json Configuraciones::papelera() const {
    json out = json::array();
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(datos() / "Configuraciones" / ".papelera", ec)) {
        if (!e.is_directory()) continue;
        const std::string id = aU8(e.path().filename());
        const auto [n, ms] = enPapelera(id);
        if (ms == 1 && vaciando_) continue; // se está borrando ahora
        out.push_back({{"id", id}, {"nombre", n}, {"borrado_ms", ms}});
        std::lock_guard<std::mutex> l(tamanosM_);
        if (const auto it = tamanos_.find(".papelera/" + id); it != tamanos_.end()) out.back()["bytes"] = it->second.total;
    }
    std::sort(out.begin(), out.end(), [](const json& a, const json& b) { return a["borrado_ms"] > b["borrado_ms"]; });
    return out;
}

std::string Configuraciones::vaciarPapelera(const std::string& id) {
    if (vaciando_) return ba::i18n::traducir("configuraciones", "ya se está vaciando la papelera");
    std::vector<std::string> ids;
    for (const json& p : papelera())
        if (id.empty() || p.value("id", std::string()) == id) ids.push_back(p.value("id", std::string()));
    if (ids.empty()) return id.empty() ? ba::i18n::traducir("configuraciones", "la papelera está vacía") : ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay nada «%1» en la papelera"), {id});
    vaciar(ids);
    return {};
}

int Configuraciones::vaciarViejos(int dias) {
    if (vaciando_) return 0;
    const long long limite = (QDateTime::currentSecsSinceEpoch() - static_cast<long long>(dias) * 86400) * 1000;
    std::vector<std::string> ids;
    for (const json& p : papelera())
        if (const long long ms = p.value("borrado_ms", 0LL); ms > 0 && ms < limite) ids.push_back(p.value("id", std::string()));
    if (!ids.empty()) vaciar(ids);
    return static_cast<int>(ids.size());
}

void Configuraciones::vaciar(const std::vector<std::string>& ids) {
    // Con grabaciones son GB: en otro hilo. Antes se renombran (así ya no figuran ni se recuperan a medias).
    const fs::path pap = datos() / "Configuraciones" / ".papelera";
    std::vector<fs::path> aBorrar;
    std::error_code ec;
    for (const std::string& id : ids) {
        const fs::path p = pap / deU8(id);
        fs::path tmp = p;
        tmp += ".borrando";
        fs::rename(p, tmp, ec);
        aBorrar.push_back(ec ? p : tmp);
    }
    vaciando_ = true;
    emit cambio();
    QPointer<Configuraciones> yo(this);
    QThreadPool::globalInstance()->start([yo, aBorrar]() {
        std::error_code e2;
        for (const fs::path& p : aBorrar) fs::remove_all(p, e2);
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [yo]() {
                if (!yo) return;
                yo->vaciando_ = false;
                emit yo->cambio();
            },
            Qt::QueuedConnection);
    });
}

std::string Configuraciones::recuperar(const std::string& id, const std::string& como) {
    std::error_code ec;
    const fs::path de = datos() / "Configuraciones" / ".papelera" / deU8(id);
    if (id.empty() || id.find_first_of("/\\") != std::string::npos || id.find("..") != std::string::npos ||
        !fs::is_directory(de, ec))
        return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no hay nada «%1» en la papelera"), {id});
    if (enPapelera(id).second == 1) return ba::i18n::traducir("configuraciones", "eso quedó a medio borrar: no se puede recuperar");
    const std::string n = como.empty() ? enPapelera(id).first : como;
    if (const std::string e = nombreValido(n); !e.empty()) return e;
    if (fs::exists(carpeta(n), ec)) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "ya hay un evento «%1»: recuperalo con otro nombre"), {n});
    fs::rename(de, carpeta(n), ec);
    if (ec) return ba::i18n::llenar(ba::i18n::traducir("configuraciones", "no se pudo sacar de la papelera: %1"), {ec.message()});
    emit cambio();
    return {};
}

namespace {
QVariantList aQvl(const json& j) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).array().toVariantList();
}
} // namespace

const QVariantList& Configuraciones::leida(Leida& l, json (Configuraciones::*leer)() const) const {
    if (std::chrono::steady_clock::now() >= l.hasta) {
        l.lista = aQvl((this->*leer)());
        l.hasta = std::chrono::steady_clock::now() + std::chrono::seconds(1); // desde que se terminó de leer
    }
    return l.lista;
}
QVariantList Configuraciones::listaUi() const { return leida(lista_, &Configuraciones::listar); }
QVariantList Configuraciones::demosUi() const { return aQvl(demos()); }
QVariantList Configuraciones::papeleraUi() const { return leida(papelera_, &Configuraciones::papelera); }
void Configuraciones::recuperarUi(const QString& id) { return avisarError(QString::fromStdString(recuperar(id.toStdString()))); }
void Configuraciones::vaciarPapeleraUi(const QString& id) { return avisarError(QString::fromStdString(vaciarPapelera(id.toStdString()))); }
QString Configuraciones::crearUi(const QString& n, const QString& d, const QString& desc) {
    return QString::fromStdString(crear(n.toStdString(), d.toStdString(), desc.toStdString()));
}
bool Configuraciones::repetirUi(const QString& nombre, const QString& desde, bool conLista, bool abrir) {
    return nuevoEventoUi(nombre, (conLista ? "repetir-lista:" : "repetir:") + (desde.isEmpty() ? QStringLiteral("actual") : desde), abrir);
}
bool Configuraciones::nuevoEventoUi(const QString& n, const QString& desde, bool abrir, const QString& cps) {
    // Una copia puede ser de varios GB (grabaciones): en otro hilo, con progreso (`copia`).
    if (n.toStdString() == activa() && abrir) return sinError(tr("ya es el evento abierto"));
    return sinError(nuevoEventoAparte(n, desde, abrir, {}, cps));
}
void Configuraciones::marcarPlantillaUi(const QString& n, bool p) {
    avisarError(QString::fromStdString(marcarPlantilla(n.toStdString(), p)));
}
QVariantList Configuraciones::plantillasUi() const { return leida(plantillas_, &Configuraciones::plantillas); }
QVariantList Configuraciones::plantillasAdminUi() const { return leida(plantillasAdmin_, &Configuraciones::plantillasAdmin); }
void Configuraciones::plantillaAjustarUi(const QString& id, const QVariantMap& c) {
    avisarError(QString::fromStdString(plantillaAjustar(id.toStdString(), json::parse(QJsonDocument::fromVariant(c).toJson().toStdString(), nullptr, false))));
}
void Configuraciones::plantillaMoverUi(const QString& id, int d) { return avisarError(QString::fromStdString(plantillaMover(id.toStdString(), d))); }
void Configuraciones::plantillaEditarUi(const QString& id) {
    if (const std::string e = plantillaParaEditar(id.toStdString()); !e.empty()) return avisarError(QString::fromStdString(e));
    avisarError(reiniciar());
}
void Configuraciones::plantillaRestablecerUi(const QString& id) { return avisarError(QString::fromStdString(plantillaRestablecer(id.toStdString()))); }
void Configuraciones::plantillaBorrarUi(const QString& id) {
    for (const auto& p : plantillasAdmin())
        if (p.value("id", std::string()) == id.toStdString()) {
            if (p.value("programa", false)) return avisarError(tr("las del programa no se borran: ocultala (o restablecela si la editaste)"));
            if (p.value("activa", false)) return avisarError(tr("está abierta: pasá a otro evento antes de borrarla"));
            return avisarError(QString::fromStdString(borrar(id.toStdString())));
        }
    avisarError(tr("no hay una plantilla «%1»").arg(id));
}
void Configuraciones::plantillaDesdeActualUi(const QString& n, const QString& esc) {
    avisarError(QString::fromStdString(plantillaDesdeActual(n.trimmed().toStdString(), esc.toStdString())));
}
std::string Configuraciones::puedeCambiar() const {
    if (!alAire()) return {};
    return ba::i18n::traducir("mcp", "hay una transmisión o una grabación en curso: abrir otro evento reinicia "
                                     "la app y la corta. Esperá a que termine (o que el operador lo pida).");
}

void Configuraciones::cambiarUi(const QString& n) {
    if (n.toStdString() == activa()) return avisarError(tr("ya es la activa"));
    if (const std::string e = puedeCambiar(); !e.empty()) return avisarError(QString::fromStdString(e));
    if (const std::string e = activar(n.toStdString()); !e.empty()) return avisarError(QString::fromStdString(e));
    avisarError(reiniciar());
}
void Configuraciones::renombrarUi(const QString& de, const QString& a) {
    avisarError(QString::fromStdString(renombrar(de.toStdString(), a.toStdString())));
}
QString Configuraciones::describirUi(const QString& n, const QString& d) {
    return QString::fromStdString(describir(n.toStdString(), d.toStdString()));
}
void Configuraciones::borrarUi(const QString& n) { return avisarError(QString::fromStdString(borrar(n.toStdString()))); }

} // namespace ba::app

#include "moc_Configuraciones.cpp"
