// ============================================================================
// src/motor/Motor.cpp — ver Motor.hpp
// ============================================================================
#include "Motor.hpp"
#include "Prioridad.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"
#include "Candado.hpp"
#include "Composicion.hpp"
#include "Entrada.hpp"
#include "Escucha.hpp"
#include "GpuPerdida.hpp"
#include "Memoria.hpp"
#include "Mezcla.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Sondas.hpp"
#include "Trabajos.hpp"
#include "OrigenRed.hpp"
#include "Vistas.hpp"
#include "ipc/CanalesSalida.hpp"
#include "ipc/LugaresSala.hpp"

#include <gst/gst.h>
#include <gst/net/net.h>

#include <gst/app/gstappsink.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>
#include "ajustes/Ajustes.hpp"
#include "platform/Hilo.hpp"

namespace ba::motor {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

static_assert(Motor::kSinMirarMs == Vistas::kSinMirarUs / 1000, "Motor::kSinMirarMs es el de Vistas");

/// Lo de Motor que necesita los tipos completos de las piezas o de GStreamer (ver Motor.hpp):
/// así Motor.hpp no los trae. Una clase anidada: ve lo privado del motor.
struct Motor::Interno {
    /// Para Composicion::Opciones::esperarEntrada: qué capas no están listas aunque pasen cuadros.
    static std::function<Composicion::Espera(const std::string&, const std::string&)> esperaDeCapas(Motor& m);
    /// Las de la composición de una escena interna, con esperaDeCapas.
    static Composicion::Opciones opcionesDeEscena(Motor& m, const Escena& e);
    /// Cada bloque del audio del programa de una salida a sus oyentes (appsink «new-sample»).
    static GstFlowReturn alAudio(GstElement* sink, gpointer d);
};

Reloj& Motor::reloj() { return *reloj_; }

bool Motor::bajarLatenciaEstudio() { return reloj_ && reloj_->bajarLatencia(); }

Motor::Motor(Config c) : cfg_(std::move(c)) {
    fijarColorSalida(cfg_.lienzo);
    reloj_ = std::make_unique<Reloj>(cfg_.reloj, cfg_.relojServidor, cfg_.relojPuerto, cfg_.relojDominio);
    reloj_->ponerTope(cfg_.topeMs);
    // La salida por omisión existe siempre (también antes de arrancar): lo que no
    // dice a qué salida apunta va a ella.
    salidas_[porOmision_].nombre = traducir("motor", "Principal");
    salidas_[porOmision_].id = porOmision_;
}

Motor::~Motor() { detener(); }

std::string Motor::iniciar() {
    BA_CANDADO(mu_);
    if (andando()) return {};
    prioridadDelProceso(); // una vez: el proceso y la topología al registro
    // LOS PLUGINS DEL COMPOSITOR, CARGADOS ACÁ (detrás del cartel de carga): si no, el primero
    // que los pide es el bucle del motor al poner la primera escena (en Windows, ~500 ms con
    // su candado: cargar las DLL de D3D12 y lo que arrastran).
    {
        const std::int64_t t0 = g_get_monotonic_time();
        int cargados = 0;
        // También los nuestros de las capas (la sombra: gstbafiltros, con todos los filtros): si
        // no, el bucle esperaba a que un trabajador terminara de cargar ese plugin (el registro
        // tiene su candado): la capa con sombra tardaba 425 ms en «crear y enganchar».
        for (const char* f : {"intersrc", "intersink", "d3d12upload", "d3d12convert", "d3d12compositor", "glupload", "glcolorconvert",
                              "gltransformation", "glshader", "glvideomixer", "audiomixer", "imagefreeze", "input-selector",
                              "basombrad3d12", "basombragl", "basombra", "bavideoanillo", "baanillo"})
            if (GstElementFactory* fab = gst_element_factory_find(f)) {
                if (GstPluginFeature* cargada = gst_plugin_feature_load(GST_PLUGIN_FEATURE(fab))) {
                    ++cargados;
                    gst_object_unref(cargada);
                }
                gst_object_unref(fab);
            }
        registrar(Nivel::Info, llenar(traducir("motor", "motor: %1 plugins de la composición cargados en %2 ms"),
                                      {std::to_string(cargados), std::to_string((g_get_monotonic_time() - t0) / 1000)}));
    }
    // EL DRIVER DE LA GPU, ADELANTADO: la primera vez que se arma una capa con sombra en D3D12
    // el driver pasa sus shaders a su código (~420 ms la primera vez después de instalar o
    // actualizar; después lo tiene en su caché). Lo hacía el bucle del motor al poner la
    // primera escena, con su candado; ahora un cuadro pasa por la sombra acá, detrás del
    // cartel de carga (con la caché caliente, unos ms).
    if (gpu() == Gpu::D3D12 && hayFabrica("basombrad3d12") && hayFabrica("d3d12upload")) {
        const std::int64_t t0 = g_get_monotonic_time();
        GstElement* p = gst_parse_launch("videotestsrc num-buffers=2 ! video/x-raw,format=RGBA,width=64,height=64 ! d3d12upload ! "
                                         "basombrad3d12 ! fakesink sync=false", nullptr);
        if (p != nullptr) {
            darContextoGpu(p);
            gst_element_set_state(p, GST_STATE_PLAYING);
            GstBus* bus = gst_element_get_bus(p);
            if (GstMessage* m = gst_bus_timed_pop_filtered(bus, 3 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR)))
                gst_message_unref(m);
            gst_object_unref(bus);
            gst_element_set_state(p, GST_STATE_NULL);
            gst_object_unref(p);
        }
        registrar(Nivel::Info, llenar(traducir("motor", "motor: la sombra de D3D12, adelantada en %1 ms"),
                                      {std::to_string((g_get_monotonic_time() - t0) / 1000)}));
    }
    escucha_ = std::make_unique<Escucha>(*reloj_, cfg_.sinkEscucha);
    // Las salidas: la por omisión y las que se crearon antes de arrancar. Una cuyo bus no se
    // pudo armar (falta un plugin: intersink, el mezclador) no frena el arranque: el motor
    // sigue sin ese bus (todo lo que lo usa mira `s.mezcla`), el error va al registro y, por
    // la cola, a alFallar (la app lo muestra), y estado() la muestra con «anda»: false. Antes
    // la por omisión hacía volver a iniciar() con el error: no arrancaba nada (ni el video).
    for (auto& [sid, s] : salidas_)
        if (const std::string e = armarSalida(sid, s); !e.empty()) {
            registrar(Nivel::Error, e);
            encolar("iniciar", [e]() { return e; });
        }
    vistas_ = std::make_unique<Vistas>(*reloj_, [this](const std::string& clave, std::int64_t* lat) -> std::string {
        // Lo llaman pedir (verPedirYa, una orden) y tic (el bucle): con el candado tomado.
        BA_CON_CANDADO(mu_);
        // «programa», «preview», «limpio» (la salida por omisión) o con «:<salida>».
        const std::string bus = clave.substr(0, clave.find(':'));
        if (bus == "programa" || bus == "preview" || bus == "limpio" || bus == "cuidado" || bus == "publico" || clave == "multiview")
            return productorDeVideoYa(clave, lat, "");
        // «escena:X» la composición de la escena; «mini:X», la chica de la línea de tiempo.
        const bool mini = clave.rfind("mini:", 0) == 0;
        if (mini || clave.rfind("escena:", 0) == 0) {
            auto& comps = mini ? vMinis_ : vEscenas_;
            auto it = comps.find(clave.substr(mini ? 5 : 7));
            if (it == comps.end() || !it->second.comp) return {};
            if (lat != nullptr) *lat = it->second.comp->latenciaSalidaNs();
            return it->second.comp->productor();
        }
        if (clave.rfind("entrada:", 0) == 0 || clave.rfind("entrada-entera:", 0) == 0) {
            // «entrada-entera:»: la toma antes del recorte del PTZ digital (Entrada::productorEntera).
            const bool entera = clave.rfind("entrada-entera:", 0) == 0;
            auto it = canales_.find(clave.substr(entera ? 15 : 8));
            if (it == canales_.end() || !it->second.entrada->daVideo()) return {};
            if (lat != nullptr) *lat = std::max<std::int64_t>(reloj_->latencia(), it->second.entrada->latenciaPropia());
            return entera ? it->second.entrada->productorEntera() : it->second.entrada->productorVideo();
        }
        return {};
    });
    vistas_->ponerDesarmador([this](std::function<void()> f) { desarmarAparte(std::move(f)); });
    seguir_ = true;
    hilo_ = std::thread([this]() { ba::platform::nombrarHilo("motor"); bucle(); });
    hiloCuadros_ = std::thread([this]() { ba::platform::nombrarHilo("motor-cuadros"); cuadros(); });
    hiloInforme_ = std::thread([this]() { ba::platform::nombrarHilo("motor-entradas"); informe(); });
    return {};
}

void Motor::detener() {
    seguir_ = false;
    colaCv_.notify_all();
    buzonesCv_.notify_all();
    if (hilo_.joinable()) hilo_.join();
    if (hiloCuadros_.joinable()) hiloCuadros_.join();
    if (hiloInforme_.joinable()) hiloInforme_.join();
    {
        std::lock_guard<std::mutex> l(buzonesM_);
        deApp_.clear();
        noDeApp_.clear();
        todas_.clear();
        buzones_.clear();
    }
    hiloId_.store(std::thread::id());
    {
        // Lo que quedó en la cola se descarta: el motor se apaga.
        std::lock_guard<std::mutex> l(colaM_);
        if (!cola_.empty())
            registrar(Nivel::Info, llenar(traducir("motor", "al apagar quedaron %1 órdenes sin correr"), {std::to_string(cola_.size())}));
        cola_.clear();
    }
    {
        // Las composiciones que se estaban desarmando usan el reloj del motor.
        std::lock_guard<std::mutex> l(desarmesM_);
        for (auto& f : desarmes_) f.wait();
        desarmes_.clear();
    }
    BA_CANDADO(mu_);
    esperanCola_.clear(); // promesas rotas: el que esperaba la cola vuelve
    if (relojPublicado_ != nullptr) {
        gst_object_unref(relojPublicado_);
        relojPublicado_ = nullptr;
    }
    for (auto& [n, t] : tomasEntrada_) {
        gst_element_set_state(t->pipeline, GST_STATE_NULL);
        gst_object_unref(t->pipeline);
    }
    tomasEntrada_.clear();
    vistas_.reset();
    for (auto& [sid, s] : salidas_) {
        desarmarSalida(s, false);
        Salida vacia; // sin nada al aire ni mandos: las entradas se van
        vacia.nombre = std::move(s.nombre);
        vacia.id = sid;
        s = std::move(vacia);
    }
    vEscenas_.clear();
    vMinis_.clear();
    matriz_.clear();
    vMulti_.reset();
    mvAux_.clear();
    escucha_.reset();
    retornos_.clear();
    canales_.clear();
    directo_.reset();
    seleccion_.reset();
    afl_.reset();
    // Las cámaras de red, cuando ya no las usa nadie: sin esto seguían recibiendo hasta que el
    // proceso salía, y se caía ahí.
    origen_red::cerrar(*reloj_);
}

// ============================================================================
// Las salidas (docs/planes/PLAN-SALIDAS.md, etapa 1)
// ============================================================================

Motor::Salida* Motor::laSalida(const std::string& id) {
    auto it = salidas_.find(id.empty() ? porOmision_ : id);
    return it == salidas_.end() ? nullptr : &it->second;
}

const Motor::Salida* Motor::laSalida(const std::string& id) const {
    auto it = salidas_.find(id.empty() ? porOmision_ : id);
    return it == salidas_.end() ? nullptr : &it->second;
}

const Motor::Mando& Motor::mandoPorOmision(const std::string& id) const { return mandoEn("", id); }

const Motor::Mando& Motor::mandoEn(const std::string& salida, const std::string& id) const {
    static const Mando kNinguno;
    const Salida* s = laSalida(salida);
    const auto& m = (s != nullptr ? *s : salidas_.at(porOmision_)).mandos;
    auto it = m.find(id);
    return it == m.end() ? kNinguno : it->second;
}

std::string Motor::noHaySalida(const std::string& id) const {
    return llenar(traducir("motor", "no hay una salida «%1»"), {id.empty() ? porOmision_ : id});
}

std::string Motor::armarSalida(const std::string& id, Salida& s) {
    // La por omisión con los nombres de siempre; las demás con su id.
    const std::string suf = id == porOmision_ ? std::string() : ":" + id;
    Mezcla::Opciones op;
    op.limitador = true;
    // Sin ebur128level: el loudness del programa lo mide la app (audio::LoudnessPrograma,
    // con su objetivo, el reinicio al salir al aire y el true peak reciente) y el del
    // motor no lo leía nadie (~4 % de un núcleo, siempre).
    op.loudness = false;
    s.mezcla = std::make_unique<Mezcla>(*reloj_, "programa" + suf, op);
    // Sin su bus (falta una pieza) la salida se arma igual sin audio: el video, lo demás (que
    // mira `s.mezcla`). estado() la muestra sin bus, con el motivo; el error vuelve al final.
    s.errorMezcla.clear();
    if (!s.mezcla->anda()) {
        s.errorMezcla = llenar(traducir("motor", "el bus PROGRAMA no arrancó: %1"), {s.mezcla->error()});
        s.mezcla.reset();
    } else {
        s.mezcla->ponerLimitador(true, s.techoDb); // el loudness que tenía (ponerLoudness)
        s.mezcla->ponerAgc(s.agc, s.objetivoLufs);
    }
    if (cfg_.video) {
        Composicion::Opciones vop;
        vop.gpu = cfg_.videoGpu;
        vop.esperarEntrada = Interno::esperaDeCapas(*this);
        Composicion::Opciones pop = vop;
        pop.dsk = true; // el PROGRAMA con DSK y clean feed
        s.programa = std::make_unique<Composicion>(*reloj_, cfg_.lienzo, "programa" + suf, pop);
        s.previewDescansa = ajustes::siNo("video.previewDescansa", false); // hasta que alguien lo mire
        if (!s.previewDescansa) s.preview = std::make_unique<Composicion>(*reloj_, cfg_.lienzo, "preview" + suf, vop);
        if (!s.programa->anda())
            registrar(Nivel::Error, llenar(traducir("motor", "el video del PROGRAMA no arrancó: %1"), {s.programa->error()}));
    }
    // Sus mix-minus (los invitados de esta salida no se oyen a sí mismos: F2-02).
    armarRetornos(s);
    for (const auto& [cid, c] : canales_) aplicarEnSalida(s, cid, 0);
    // Su audio al gateway: la por omisión, el de siempre (lo que oyen los invitados en
    // modo «programa»); las demás, el suyo (el gateway lo manda con BA.Salida.<id>).
    s.puente = armarPuente(s, id == porOmision_ ? std::string("ContentForReturn") : "Salida." + id);
    // Con emisor aparte (F3-01), también al suyo: lo codifica otro proceso.
    if (cfg_.emisores.count(id) > 0) s.puenteEmisor = armarPuente(s, ba::ipc::sufijoAudioEmisor(id));
    if (hayOyentes(id)) armarTomaAudio(id); // la pidieron antes de que existiera
    return s.errorMezcla;
}

void Motor::despertarPreview(const std::string& id, Salida& s) {
    if (!s.previewDescansa) return;
    s.previewDescansa = false;
    s.previewPedidaUs = g_get_monotonic_time();
    Composicion::Opciones op;
    op.gpu = cfg_.videoGpu;
    op.esperarEntrada = Interno::esperaDeCapas(*this);
    s.preview = std::make_unique<Composicion>(*reloj_, cfg_.lienzo, "preview" + (id == porOmision_ ? std::string() : ":" + id), op);
    if (auto it = escenas_.find(s.armada); it != escenas_.end()) s.preview->mostrar(it->second, "corte", 0);
}

void Motor::descansarPreviews() {
    constexpr std::int64_t kSinMirarUs = 3'000'000; // cambiar de página y volver no lo rearma
    if (!cfg_.video) return;
    const bool puede = ajustes::siNo("video.previewDescansa", false);
    bool cambio = false;
    for (auto& [id, s] : salidas_) {
        // El multiview muestra el de la salida por omisión (lee su productor derecho, por nombre).
        const bool enMultiview = vMulti_ && id == porOmision_;
        if (s.previewDescansa) {
            if (puede && !enMultiview) continue;
            despertarPreview(id, s);
            cambio = true;
        } else if (puede && !enMultiview && s.preview && g_get_monotonic_time() - s.previewPedidaUs > kSinMirarUs) {
            desarmarAparte(std::move(s.preview));
            s.previewDescansa = true;
            cambio = true;
        }
    }
    if (cambio || std::exchange(usoPorRepartir_, false)) actualizarUso();
}

GstElement* Motor::armarPuente(Salida& s, const std::string& canal) {
    // El programa de la salida para el gateway (o el emisor), en el anillo BA.Audio.<canal>.
    if (!s.mezcla) return nullptr;
    GstElement* p = puenteDe(*s.mezcla, canal, s.mezcla->latenciaSalidaNs() + margenMezclaNs());
    if (p != nullptr) s.puenteLatNs = s.mezcla->latenciaSalidaNs() + margenMezclaNs();
    return p;
}

GstElement* Motor::puenteDe(Mezcla& m, const std::string& canal, std::int64_t latNs) {
    if (cfg_.prefijoAnillos.empty() || !hayFabrica("baanillosink")) return nullptr;
    const std::string d = "intersrc producer-name=" + entreComillas(m.productor()) +
                          " ! queue max-size-time=" + std::to_string(ajustes::sANs("audio.colaEscuchaS", 2)) + " max-size-buffers=0 max-size-bytes=0 ! baanillosink canal=" +
                          entreComillas(anillo(canal));
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        registrar(Nivel::Aviso,
                  llenar(traducir("motor", "el programa para el gateway: %1"), {ba::diag::utf8Valido(e->message)}));
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return nullptr;
    }
    reloj_->adoptar(p);
    gst_pipeline_set_latency(GST_PIPELINE(p), static_cast<GstClockTime>(latNs));
    gst_element_set_state(p, GST_STATE_PLAYING);
    return p;
}

std::string Motor::pistasAlEmisorYa(const std::string& salida, const std::set<int>& pistas) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    const std::string id = salida.empty() ? porOmision_ : salida;
    if (cfg_.emisores.count(id) == 0 && !pistas.empty()) return llenar(traducir("motor", "la salida «%1» no tiene emisor aparte"), {id});
    // Las que ya no se piden, afuera (aparte: pasar a NULL puede esperar).
    for (auto it = s->puentesPistas.begin(); it != s->puentesPistas.end();) {
        if (pistas.count(it->first) > 0) {
            ++it;
            continue;
        }
        desarmarAparte([p = it->second.first]() {
            gst_element_set_state(p, GST_STATE_NULL);
            gst_object_unref(p);
        });
        it = s->puentesPistas.erase(it);
    }
    std::string error;
    for (int n : pistas) {
        if (n < 2 || n > 6 || s->puentesPistas.count(n) > 0) continue;
        // La pista de ESTA salida (cada una tiene las suyas): la que graba su emisor.
        Mezcla* m = pista(*s, n, true);
        const std::int64_t lat = m != nullptr ? m->latenciaSalidaNs() + margenMezclaNs() : 0;
        GstElement* p = m != nullptr ? puenteDe(*m, ba::ipc::sufijoAudioPistaEmisor(id, n), lat) : nullptr;
        if (p == nullptr)
            error = llenar(traducir("motor", "la pista %1 no llega al emisor"), {std::to_string(n)});
        else
            s->puentesPistas[n] = {p, lat};
    }
    return error;
}

std::shared_future<void> Motor::desarmarSalida(Salida& s, bool aparte) {
    // Todo junto y en orden: lo que la lee (la toma, el puente) antes que lo que la
    // hace. La toma va con su estructura: GStreamer la nombra hasta pasar a NULL.
    auto desarmar = [toma = std::move(s.toma), cuidado = std::shared_ptr<Cuidado>(std::move(s.cuidado)), puente = std::exchange(s.puente, nullptr),
                     puenteEmisor = std::exchange(s.puenteEmisor, nullptr),
                     puentesPistas = std::exchange(s.puentesPistas, {}),
                     programa = std::shared_ptr<Composicion>(std::move(s.programa)),
                     preview = std::shared_ptr<Composicion>(std::move(s.preview)),
                     mezcla = std::shared_ptr<Mezcla>(std::move(s.mezcla)),
                     retornos = std::shared_ptr<Mezcla>(std::move(s.retornos)),
                     pistas = std::make_shared<std::map<int, std::unique_ptr<Mezcla>>>(std::move(s.pistas))]() mutable {
        for (GstElement* p : {toma ? toma->pipeline : nullptr, puente, puenteEmisor})
            if (p != nullptr) {
                gst_element_set_state(p, GST_STATE_NULL);
                gst_object_unref(p);
            }
        for (auto& [n, pl] : puentesPistas) {
            gst_element_set_state(pl.first, GST_STATE_NULL);
            gst_object_unref(pl.first);
        }
        toma.reset();
        cuidado.reset();
        retornos.reset();
        pistas.reset();
        preview.reset();
        programa.reset();
        mezcla.reset();
    };
    // Las escenas que pedía su DSK (al apagar se van todas juntas).
    if (aparte)
        for (const auto& n : s.dskEscenas) soltarEscena(n);
    s.dskEscenas.clear();
    if (aparte) return desarmarAparte(std::function<void()>(std::move(desarmar)));
    desarmar();
    return {};
}

std::string Motor::crearSalidaYa(const std::string& id, const std::string& nombre) {
    BA_CON_CANDADO(mu_);
    if (id.empty()) return traducir("motor", "falta el id de la salida");
    if (id.find_first_of(":@") != std::string::npos) return traducir("motor", "el id de la salida no puede tener «:» ni «@»");
    if (salidas_.count(id) > 0) return llenar(traducir("motor", "ya hay una salida «%1»"), {id});
    esperarDesarme("salida:" + id); // una borrada con el mismo id: sus productores se llaman igual
    Salida& s = salidas_[id];
    s.id = id;
    s.nombre = nombre.empty() ? id : nombre;
    // Su mezcla arranca como la de la por omisión, pero sin nada al aire.
    for (const auto& [cid, c] : canales_) {
        Mando k = mandoPorOmision(cid);
        k.enEscena = false;
        s.mandos[cid] = k;
    }
    if (andando()) {
        if (std::string e = armarSalida(id, s); !e.empty()) {
            borrarSalidaYa(id);
            return e;
        }
        actualizarUso();
    }
    return {};
}

std::string Motor::borrarSalidaYa(const std::string& id) {
    BA_CON_CANDADO(mu_);
    if (id.empty() || id == porOmision_) return traducir("motor", "la salida por omisión no se puede borrar");
    auto it = salidas_.find(id);
    if (it == salidas_.end()) return noHaySalida(id);
    if ((escuchaModo_ == "programa" && escuchaId_ == id) || escuchaSalida_ == id) escuchar("apagado");
    if (seleccionSalida_ == id) seleccionSalida_.clear();
    std::shared_future<void> f = desarmarSalida(it->second, true);
    {
        std::lock_guard<std::mutex> l(desarmandoM_);
        desarmando_["salida:" + id] = std::move(f);
    }
    salidas_.erase(it);
    remutarMatriz(id); // los buses de la Matriz que la seguían vuelven al mute de la por omisión
    actualizarMultiview(); // el tally de lo que tenía al aire
    actualizarUso();
    return {};
}

json Motor::salidas() const {
    const auto f = instantanea();
    return f && f->contains("salidas") ? (*f)["salidas"] : json::object();
}

void Motor::bucle() {
    hiloId_.store(std::this_thread::get_id());
    prioridadDelHilo(ClaseHilo::Motor);
    while (seguir_) {
        DespuesDeLasOrdenes despues;
        {
            Tramo t("cámaras de red (sin el candado del motor, con el suyo)");
            origen_red::tic(); // las cámaras de red compartidas (tiene su propio candado)
        }
        static int vueltas = 0;
        const bool revisarUso = ++vueltas % 10 == 0; // cada ~200 ms
        {
            // Con el candado vigilado y cada tramo con nombre: una vuelta que
            // tarda dice cuál de sus partes fue (ver Candado.hpp).
            BA_CANDADO(mu_);
            despues = correrOrdenes();
            // La latencia del estudio: estable (sube si lo piden sostenido; baja con permiso).
            if (reloj_->revisarLatencia(permitirBajar_.load())) {
                const std::string quien = reloj_->laMarca();
                registrar(Nivel::Info,
                          quien.empty() ? llenar(traducir("motor", "latencia del estudio: %1 ms"),
                                                 {std::to_string(reloj_->latencia() / 1000000)})
                                        : llenar(traducir("motor", "latencia del estudio: %1 ms (la marca «%2»)"),
                                                 {std::to_string(reloj_->latencia() / 1000000), quien}));
            }
            if (revisarUso) {
                Tramo t("actualizarUso");
                actualizarUso();
                compactarSiToca();
            }
            // (El tic de cada entrada no va acá: lo da su hilo, sin este candado. Ver informe.)
            {
                Tramo t("tic de los buses de audio");
                for (auto& [sid, s] : salidas_) {
                    if (s.mezcla) s.mezcla->tic();
                    if (s.retornos) s.retornos->tic();
                    for (auto& [n, p] : s.pistas) p->tic();
                }
                if (directo_) directo_->tic();
                if (seleccion_) seleccion_->tic();
                if (afl_) afl_->tic();
                for (auto& [id, b] : matriz_) {
                    b.mezcla->tic();
                    if (b.salida) b.salida->tic(b.mezcla->latenciaSalidaNs());
                }
            }
            {
                Tramo t("tic de las composiciones");
                for (auto& [sid, s] : salidas_) {
                    if (s.programa) s.programa->tic();
                    if (s.preview) s.preview->tic();
                    // La imagen cortó (o arrancó su mezcla) en este tic: el audio, ahora.
                    if (s.audioPendiente.activo && (!s.programa || !s.programa->armando())) {
                        const Salida::AudioPendiente a = std::move(s.audioPendiente);
                        s.audioPendiente.activo = false;
                        escenaAlAireYa(a.ids, a.fundidoMs, sid);
                    }
                }
                descansarPreviews();
                for (auto& [sid, s] : salidas_)
                    if (s.cuidado) {
                        zonasCuidado(s);
                        s.cuidado->tic();
                    }
                if (vMulti_) vMulti_->tic();
                for (auto* comps : {&vEscenas_, &vMinis_})
                    for (auto& [n, c] : *comps)
                        if (c.comp) c.comp->tic();
            }
            Tramo tResto("resto de la vuelta (toma de audio, multiview, puente, escucha)");
            for (auto& [sid, s] : salidas_)
                if (s.toma) {
                    GstBus* bus = gst_element_get_bus(s.toma->pipeline);
                    while (GstMessage* m = gst_bus_pop(bus)) gst_message_unref(m);
                    gst_object_unref(bus);
                }
            for (auto& [n, a] : mvAux_) a->tic();
            if (vistas_) {
                Tramo t("tic de las vistas");
                if (vistas_->tic()) actualizarUso(); // se durmió o se despertó una que nadie miraba
            }
            if (vueltas % 2 == 0) {
                Tramo t("niveles para los vúmetros");
                publicarNiveles();
            }
            if (revisarUso || fotoPedida_.exchange(false)) {
                Tramo t("foto del estado");
                publicarInstantanea();
            }
            // Los que consumen el programa esperan lo que tarda en salir.
            for (auto& [sid, s] : salidas_) {
                // Las pistas que graba su emisor: lo mismo con la latencia de cada pista.
                for (auto& [n, pl] : s.puentesPistas) {
                    const Mezcla* m = pista(s, n, false);
                    const std::int64_t lat = m != nullptr ? m->latenciaSalidaNs() + margenMezclaNs() : pl.second;
                    if (lat > pl.second + static_cast<std::int64_t>(5 * GST_MSECOND) ||
                        lat < pl.second - static_cast<std::int64_t>(60 * GST_MSECOND)) {
                        pl.second = lat;
                        recalcularLatenciaAparte(pl.first, [p = refCompartida(pl.first), lat]() {
                            gst_pipeline_set_latency(GST_PIPELINE(p.get()), static_cast<GstClockTime>(lat));
                        });
                    }
                    GstBus* bus = gst_element_get_bus(pl.first);
                    while (GstMessage* m2 = gst_bus_pop(bus)) gst_message_unref(m2);
                    gst_object_unref(bus);
                }
                if ((s.puente == nullptr && s.puenteEmisor == nullptr) || !s.mezcla) continue;
                const std::int64_t lat = s.mezcla->latenciaSalidaNs() + margenMezclaNs();
                const bool cambia = lat > s.puenteLatNs + static_cast<std::int64_t>(5 * GST_MSECOND) ||
                                    lat < s.puenteLatNs - static_cast<std::int64_t>(60 * GST_MSECOND);
                if (cambia) s.puenteLatNs = lat;
                for (GstElement* puente : {s.puente, s.puenteEmisor}) {
                    if (puente == nullptr) continue;
                    if (cambia)
                        recalcularLatenciaAparte(puente, [p = refCompartida(puente), lat]() {
                            gst_pipeline_set_latency(GST_PIPELINE(p.get()), static_cast<GstClockTime>(lat));
                        });
                    GstBus* bus = gst_element_get_bus(puente);
                    while (GstMessage* m = gst_bus_pop(bus)) gst_message_unref(m);
                    gst_object_unref(bus);
                }
            }
            if (escucha_) {
                std::int64_t lat = 0;
                const Salida* oida = escuchaModo_ == "programa" ? laSalida(escuchaId_) : nullptr;
                if (oida != nullptr && oida->mezcla)
                    lat = oida->mezcla->latenciaSalidaNs();
                else if (escuchaModo_ == "directo" && directo_)
                    lat = directo_->latenciaSalidaNs();
                else if (escuchaModo_ == "pfl") {
                    auto c = canales_.find(escuchaId_);
                    lat = c != canales_.end() ? latenciaPfl(*c->second.entrada) : latenciaOidoNs();
                } else if (escuchaModo_ == "afl" && afl_)
                    lat = afl_->latenciaSalidaNs();
                else if (escuchaModo_ == "seleccion" && seleccion_)
                    lat = seleccion_->latenciaSalidaNs();
                escucha_->tic(lat);
            }
        }
        // Las órdenes que fallaron, a quien escucha (la app), SIN el candado: lo que haga
        // con el aviso (mostrarlo, pedir otra orden) no puede volver a pedirlo. Después, los
        // que esperaban la cola.
        despuesDeLasOrdenes(despues);
        // 20 ms, o menos si llega una orden.
        std::unique_lock<std::mutex> lc(colaM_);
        colaCv_.wait_for(lc, std::chrono::milliseconds(20), [this]() { return !cola_.empty() || !seguir_.load(); });
    }
}

void Motor::enBus(Mezcla& m, const std::string& id, const Canal& c, const Mando& k, bool incluir, int fundidoMs) {
    if (!incluir || !c.entrada->daAudio()) {
        m.quitar(id);
        return;
    }
    m.agregar(id);
    m.ponerNivel(id, k.nivel);
    m.ponerMute(id, k.mute);
    m.ponerEscena(id, c.global || k.enEscena ? 1.0 : 0.0, fundidoMs);
}

Mezcla* Motor::pista(Salida& s, int n, bool crear) {
    auto it = s.pistas.find(n);
    if (it != s.pistas.end()) return it->second.get();
    if (!crear) return nullptr;
    Mezcla::Opciones op;
    op.medidores = false;
    // Con limitador como el programa: una pista se puede publicar (otro idioma) y sin
    // él recortaba en el códec (docs/arquitectura/03-hardware-y-sonido.md §3.5).
    op.limitador = true;
    // La de la por omisión con el nombre de siempre (bus:pista<n>); las demás, con su id.
    const std::string nombre = "pista" + std::to_string(n) + (s.id == porOmision_ ? std::string() : ":" + s.id);
    auto m = std::make_unique<Mezcla>(*reloj_, nombre, op);
    Mezcla* p = m.get();
    p->ponerLimitador(true, s.techoDb); // el techo de su salida (ponerLoudness)
    s.pistas[n] = std::move(m);
    return p;
}

void Motor::aplicar(const std::string& id, int fundidoMs) {
    for (auto& [sid, s] : salidas_) aplicarEnSalida(s, id, fundidoMs);
}

// EL AUDIO POR SALIDA. La entrada se procesa una vez (su cadena, su rack) y entrega
// <id>:audio; cada salida la suma a SU bus con SU mando (fader, mute, en escena).
// Cambiar el mando de una salida toca solo su bus: el fundido de escena de otra
// no se corta.
void Motor::aplicarEnSalida(Salida& s, const std::string& id, int fundidoMs) {
    auto it = canales_.find(id);
    if (it == canales_.end()) return;
    const Canal& c = it->second;
    const Mando& k = s.mandos[id];
    const bool alPrograma = (c.pistas & 1u) != 0;
    if (s.mezcla) enBus(*s.mezcla, id, c, k, alPrograma, fundidoMs);
    // Sus mix-minus: lo mismo que su bus, menos la voz de cada invitado.
    enRetornos(s, id, c, k, fundidoMs);
    // Sus pistas 2-6: con su mando, como su bus (la grabación de cada salida lleva las suyas).
    for (int n = 2; n <= 6; ++n) {
        const bool va = (c.pistas & (1u << (n - 1))) != 0;
        if (Mezcla* p = pista(s, n, va)) enBus(*p, id, c, k, va, fundidoMs);
    }
    if (&s == salidaDeEscucha()) aplicarEscucha(id, c, k);
}

void Motor::aplicarEscucha(const std::string& id, const Canal& c, const Mando& k) {
    if (directo_) enBus(*directo_, id, c, k, c.global, 0);
    if (seleccion_) enSeleccion(id, c);
    if (afl_) {
        enBus(*afl_, id, c, k, id == escuchaId_, 0);
        if (id == escuchaId_) afl_->ponerEscena(id, 1.0, 0); // se oye aunque no esté al aire
    }
}

std::string Motor::agregarEntradaYa(const std::string& id, const json& ajustes, const json& opcionesPedidas) {
    BA_CON_CANDADO(mu_);
    const json opciones = opcionesPedidas.is_object() ? opcionesPedidas : json::object(); // {} llega como null
    if (id.empty()) return traducir("motor", "falta el id");
    if (id.find(':') != std::string::npos) return traducir("motor", "el id no puede tener «:»");
    if (canales_.count(id) > 0) return llenar(traducir("motor", "ya hay una entrada «%1»"), {id});
    esperarDesarme(id);
    Canal c;
    c.global = opciones.value("global", false);
    c.interna = opciones.value("interna", false);
    Mando k; // el mismo en todas las salidas
    k.enEscena = opciones.value("en_escena", c.global);
    k.nivel = opciones.value("nivel", 1.0);
    k.mute = opciones.value("mute", false);
    if (opciones.contains("pistas") && opciones["pistas"].is_array()) {
        c.pistas = 0;
        for (const auto& p : opciones["pistas"])
            if (p.is_number_integer() && p.get<int>() >= 1 && p.get<int>() <= 6) c.pistas |= 1u << (p.get<int>() - 1);
    }
    if (!opciones.value("audio", true)) c.pistas = 0;
    // NACE COMO VA A ESTAR: sin uso si nada la muestra (sin placa ni sus hilos) y, la de un
    // lugar vacío, en reposo (READY) desde el primer armado. Antes nacía en uso y andando
    // hasta la vuelta siguiente del motor, y la placa quedaba armada 2 minutos.
    Entrada::Inicio inicio;
    inicio.enUso = entradasEnUsoYa().count(id) > 0;
    inicio.sinGente = [this](const std::string& canal) {
        const auto lugar = lugares_.find(canal);
        return lugar != lugares_.end() && !lugar->second;
    };
    c.entrada = std::make_shared<Entrada>(*reloj_, cfg_.lienzo, id, ajustes.is_object() ? ajustes : json::object(), inicio);
    aplicarLugar(*c.entrada); // (ya nació así: por si algo cambió en el medio)
    indexarDeApp(id, c.entrada);
    canales_[id] = std::move(c);
    for (auto& [sid, s] : salidas_) s.mandos[id] = k;
    aplicar(id, 0);
    actualizarMultiview();
    return {};
}

std::string Motor::actualizarEntradaYa(const std::string& id, const json& ajustes) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    // El rearmado va al trabajador de la entrada; lo que depende de los ajustes
    // nuevos (si es de la app, si tiene audio) vuelve a la cola del motor al terminar.
    it->second.entrada->actualizar(ajustes, [this, id]() {
        // Siempre a la cola (nunca directo): al apagar, detener tiene mu_ y espera
        // a este trabajo; la cola la descarta.
        encolar("actualizarEntrada (aplicar)", [this, id]() {
            auto e = canales_.find(id);
            if (e == canales_.end()) return std::string();
            {
                // Si se rearmó, perdió lo que mostraba: un gráfico quieto se pinta una sola vez.
                std::lock_guard<std::mutex> l(buzonesM_);
                if (auto b = buzones_.find(id); b != buzones_.end() && !b->second.px.empty()) b->second.hay = true;
            }
            indexarDeApp(id, e->second.entrada); // pudo dejar de ser (o pasar a ser) de la app
            aplicarLugar(*e->second.entrada);    // pudo pasar a leer otro canal
            aplicar(id, 0);                      // pudo pasar a tener (o dejar de tener) audio
            return std::string();
        });
    });
    return {};
}

std::string Motor::publicarReloj(int puerto) {
    BA_CANDADO(mu_);
    if (relojPublicado_ != nullptr) {
        gst_object_unref(relojPublicado_);
        relojPublicado_ = nullptr;
    }
    if (puerto <= 0) return {};
    GstNetTimeProvider* p = gst_net_time_provider_new(reloj_->clock(), nullptr, puerto);
    if (p == nullptr) return llenar(traducir("motor", "no se pudo publicar el reloj en el puerto %1"), {std::to_string(puerto)});
    relojPublicado_ = GST_OBJECT(p);
    return {};
}

std::string Motor::propiedadEntradaYa(const std::string& id, const std::string& elemento, const std::string& prop,
                                    const std::string& valor) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    return it->second.entrada->propiedad(elemento, prop, valor);
}

json Motor::propiedadesEntrada(const std::string& id, const std::string& elemento) const {
    // Sin el candado del motor (lo lee la interfaz): la entrada por el índice.
    std::shared_ptr<Entrada> e;
    {
        std::lock_guard<std::mutex> l(const_cast<std::mutex&>(buzonesM_));
        auto it = todas_.find(id);
        if (it != todas_.end()) e = it->second;
    }
    json o = e ? e->leerPropiedades(elemento) : json::object();
    const_cast<Motor*>(this)->soltarEntrada(std::move(e));
    return o;
}

std::string Motor::controlEntradaYa(const std::string& id, const json& campos) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    it->second.entrada->control(campos);
    return {};
}

std::string Motor::quitarEntradaYa(const std::string& id) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    for (auto& [sid, s] : salidas_) {
        if (s.mezcla) s.mezcla->quitar(id);
        if (s.retornos) s.retornos->quitar(id);
        for (auto& [n, p] : s.pistas) p->quitar(id);
        s.mandos.erase(id);
    }
    if (directo_) directo_->quitar(id);
    if (seleccion_) seleccion_->quitar(id);
    if (afl_) afl_->quitar(id);
    // Se fue la que estaba en solo: vuelve la selección (o se apaga, sin ninguna marcada).
    if ((escuchaModo_ == "pfl" || escuchaModo_ == "afl") && escuchaId_ == id) escuchar("seleccion", "", seleccionSalida_);
    indexarDeApp(id, nullptr);
    std::shared_ptr<Entrada> e = std::move(it->second.entrada);
    canales_.erase(it);
    soltarEntrada(std::move(e));
    actualizarMultiview();
    return {};
}

std::string Motor::ponerNivelYa(const std::string& id, double lineal, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    if (canales_.count(id) == 0) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    s->mandos[id].nivel = std::clamp(lineal, 0.0, 4.0);
    aplicarEnSalida(*s, id, 0);
    return {};
}

std::string Motor::ponerMuteYa(const std::string& id, bool mute, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    if (canales_.count(id) == 0) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    s->mandos[id].mute = mute;
    if (s == &porOmision()) // las tomas de la matriz de la app siguen a la por omisión
        for (auto& [n, t] : tomasEntrada_)
            if (t->id == id) t->mute = mute;
    // Cada bus de la Matriz, al de la salida que sigue (uno que sigue a una borrada: la por omisión).
    for (auto& [bid, b] : matriz_) {
        const Salida* sigue = laSalida(b.deSalida);
        if (b.envios.count(id) > 0 && (sigue != nullptr ? sigue : &porOmision()) == s) b.mezcla->ponerMute(id, mute);
    }
    aplicarEnSalida(*s, id, 0);
    return {};
}

std::string Motor::ponerPistasYa(const std::string& id, const std::vector<int>& pistas) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    unsigned m = 0;
    for (int p : pistas) {
        if (p < 1 || p > 6) return traducir("motor", "pista fuera de rango (1…6)");
        m |= 1u << (p - 1);
    }
    it->second.pistas = m;
    aplicar(id, 0);
    return {};
}

std::function<Composicion::Espera(const std::string&, const std::string&)> Motor::Interno::esperaDeCapas(Motor& m) {
    // El TAKE no saca al aire una capa con la placa de una entrada cuya señal está llegando
    // (se rearmó al volver a usarse), ni una escena interna con capas así: se esperan como
    // una sin cuadro. Una sin video (un micrófono) o un gráfico que nadie lanzó no se espera. Lo
    // llama Composicion::tic, en el hilo del motor y con su candado (canales_, vEscenas_).
    using Espera = Composicion::Espera;
    return [&m](const std::string& id, const std::string& productor) -> Espera {
        for (const bool mini : {false, true}) {
            const std::string pre = mini ? "video:mini:" : "video:escena:";
            if (productor.rfind(pre, 0) != 0) continue;
            const auto& comps = mini ? m.vMinis_ : m.vEscenas_;
            auto it = comps.find(productor.substr(pre.size()));
            return it != comps.end() && it->second.comp && !it->second.comp->completa() ? Espera::Esperar : Espera::Normal;
        }
        // Lo que se ve viene de otra parte (traer): lo de esa entrada no dice nada.
        if (!productor.empty() && productor != id + ":video") return Espera::Normal;
        auto it = m.canales_.find(id);
        if (it == m.canales_.end() || !it->second.entrada) return Espera::Normal;
        if (it->second.entrada->sinVideo() || it->second.entrada->sinEstrenar()) return Espera::NoEsperar;
        return it->second.entrada->esperandoSenal() ? Espera::Esperar : Espera::Normal;
    };
}

Composicion::Opciones Motor::Interno::opcionesDeEscena(Motor& m, const Escena& e) {
    Composicion::Opciones op = Composicion::Opciones::de(e);
    op.esperarEntrada = esperaDeCapas(m); // lo de adentro también se espera (completa)
    return op;
}

void Motor::audioDeEscena(Salida& s, const std::string& salida, const std::vector<std::string>& ids, int fundidoMs) {
    // La imagen todavía se arma fuera del aire: suena la anterior hasta que corte (bucle).
    if (s.programa && s.programa->armando()) {
        s.audioPendiente = {true, ids, fundidoMs};
        return;
    }
    s.audioPendiente.activo = false;
    escenaAlAireYa(ids, fundidoMs, salida);
}

void Motor::escenaAlAireYa(const std::vector<std::string>& ids, int fundidoMs, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return;
    const std::set<std::string> al(ids.begin(), ids.end());
    for (auto& [id, c] : canales_) {
        if (c.global) continue;
        Mando& k = s->mandos[id];
        const bool antes = k.enEscena;
        k.enEscena = al.count(id) > 0;
        if (antes != k.enEscena) aplicarEnSalida(*s, id, fundidoMs);
    }
}

std::string Motor::definirEscenaYa(const json& j) {
    BA_CON_CANDADO(mu_);
    if (!j.is_object()) return traducir("motor", "la escena tiene que ser un objeto {nombre, capas}");
    Escena e = Escena::desdeJson(j);
    if (e.nombre.empty()) return traducir("motor", "falta el nombre de la escena");
    escenas_[e.nombre] = e;
    // Al aire o armada en alguna salida: se actualiza andando (posición, tamaño, recorte, capas).
    for (auto& [sid, s] : salidas_) {
        if (e.nombre == s.alAire && s.programa) {
            s.programa->mostrar(e);
            std::vector<std::string> ids;
            for (const auto& c : e.capas) ids.push_back(c.entrada);
            // Si todavía se arma (recién puesta), su audio sigue esperando a la imagen.
            if (s.audioPendiente.activo)
                s.audioPendiente.ids = ids;
            else
                audioDeEscena(s, sid, ids, 0);
        }
        if (e.nombre == s.armada && s.preview) s.preview->mostrar(e);
    }
    // La composición aparte de la escena y su miniatura (la de la línea, a pocos cuadros).
    for (const bool mini : {false, true}) {
        auto& comps = mini ? vMinis_ : vEscenas_;
        auto it = comps.find(e.nombre);
        if (it == comps.end() || !it->second.comp) continue;
        // Otro lienzo u otros filtros (no solo sus valores): se rearma; los consumidores
        // la siguen leyendo por el mismo nombre.
        const Lienzo l = lienzoDe(e, mini);
        Composicion& c = *it->second.comp;
        // También otro mezclador (la «Mezcla de GStreamer»: otro módulo, o una propiedad fija).
        if (c.lienzo().ancho != l.ancho || c.lienzo().alto != l.alto || !c.ponerFiltros(e.filtros) || !c.ponerMezclador(e.mezclador)) {
            std::unique_ptr<Composicion> vieja = std::move(it->second.comp);
            it->second.comp = std::make_unique<Composicion>(*reloj_, l, (mini ? "mini:" : "escena:") + e.nombre, Interno::opcionesDeEscena(*this, e));
            desarmarAparte(std::move(vieja));
        }
        it->second.comp->mostrar(e);
    }
    actualizarUso();
    return {};
}

std::string Motor::quitarEscenaYa(const std::string& nombre) {
    BA_CON_CANDADO(mu_);
    if (escenas_.erase(nombre) == 0) return llenar(traducir("motor", "no hay una escena «%1»"), {nombre});
    for (auto& [sid, s] : salidas_)
        if (s.armada == nombre) {
            s.armada.clear();
            if (s.preview) s.preview->mostrar(Escena{"", {}});
        }
    return {};
}

std::string Motor::armarYa(const std::string& nombre, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    if (nombre.empty()) { // nada armado
        s->armada.clear();
        if (s->preview) s->preview->mostrar(Escena{"", {}}, "corte", 0);
        actualizarUso();
        return {};
    }
    auto it = escenas_.find(nombre);
    if (it == escenas_.end()) return llenar(traducir("motor", "no hay una escena «%1»"), {nombre});
    s->armada = nombre;
    if (s->preview) s->preview->mostrar(it->second, "corte", 0);
    actualizarMultiview();
    actualizarUso(); // lo armado ya corre entero: el TAKE no la agarra a 2 cuadros/s
    return {};
}

void Motor::actualizarUso() {
    const std::set<std::string> uso = entradasEnUsoYa();
    for (auto& [id, c] : canales_) {
        Tramo t("uso: poner en uso una entrada");
        c.entrada->ponerEnUso(uso.count(id) > 0);
    }
}

std::set<std::string> Motor::entradasEnUsoYa() const {
    std::set<std::string> uso, leidos;
    const auto sumar = [](std::set<std::string>& a, const std::set<std::string>& s) { a.insert(s.begin(), s.end()); };
    // Con tramos: si tarda, el registro dice cuál parte (llegó a 650 ms al arrancar).
    {
        Tramo t("uso: las composiciones");
        std::vector<const Composicion*> comps{vMulti_.get()};
        for (const auto& [sid, s] : salidas_) {
            comps.push_back(s.programa.get());
            comps.push_back(s.preview.get());
        }
        // Lo armado cuenta aunque su preview descanse: sus entradas corren enteras para que el
        // TAKE no las agarre a 2 cuadros por segundo.
        for (const auto& [sid, s] : salidas_)
            if (s.previewDescansa)
                if (auto it = escenas_.find(s.armada); it != escenas_.end())
                    for (const Capa& c : it->second.capas) {
                        uso.insert(c.entrada);
                        leidos.insert(c.productor.empty() ? c.entrada + ":video" : c.productor);
                    }
        for (const Composicion* c : comps)
            if (c != nullptr) {
                sumar(uso, c->entradasEnUso());
                sumar(leidos, c->productoresEnUso());
            }
    }
    if (vistas_) {
        Tramo t("uso: las vistas");
        sumar(uso, vistas_->entradasEnUso());
        sumar(leidos, vistas_->productoresEnUso());
    }
    // Una composición interna (un compositor, una escena del DSK, la vista de
    // una escena) cuenta solo si algo en uso la lee: si no, sus capas también
    // descansan. En cadena (un compositor dentro de otro).
    std::set<const Composicion*> vistas;
    for (bool cambio = true; cambio;) {
        cambio = false;
        for (const auto* comps : {&vEscenas_, &vMinis_})
            for (const auto& [n, c] : *comps) {
                if (!c.comp || vistas.count(c.comp.get()) || !leidos.count(c.comp->productor())) continue;
                vistas.insert(c.comp.get());
                sumar(uso, c.comp->entradasEnUso());
                sumar(leidos, c.comp->productoresEnUso());
                cambio = true;
            }
    }
    return uso;
}

std::string Motor::alAireYa(const std::string& nombre, const std::string& transicion, int ms, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    auto it = escenas_.find(nombre);
    if (it == escenas_.end()) return llenar(traducir("motor", "no hay una escena «%1»"), {nombre});
    if (transicion != "corte" && transicion != "mezcla" && transicion != "empuje" && transicion != "cortina")
        return traducir("motor", "transición: corte, mezcla, empuje o cortina");
    s->alAire = nombre;
    // Con tramos: si tarda, el registro dice cuál parte.
    if (s->programa) {
        Tramo t("alAire: mostrar en el programa");
        s->programa->mostrar(it->second, transicion, ms);
    }
    {
        Tramo t("alAire: multiview");
        actualizarMultiview();
    }
    // El audio de la escena la sigue, con el mismo fundido.
    std::vector<std::string> ids;
    for (const auto& c : it->second.capas)
        if (c.visible) ids.push_back(c.entrada);
    {
        Tramo t("alAire: audio de la escena");
        audioDeEscena(*s, salida, ids, transicion == "corte" ? 0 : ms);
    }
    Tramo t("alAire: uso de las entradas");
    actualizarUso(); // las que entran, a todos sus cuadros ya
    return {};
}

std::string Motor::takeYa(const std::string& transicion, int ms, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    if (s->armada.empty()) return traducir("motor", "no hay nada armado en el preview");
    const std::string antes = s->alAire, armada = s->armada;
    const std::string e = alAire(armada, transicion, ms, salida);
    if (!e.empty()) return e;
    // Lo que estaba al aire queda armado (el take intercambia, como una mesa de corte).
    if (!antes.empty() && escenas_.count(antes) > 0) armar(antes, salida);
    return {};
}

std::string Motor::dskYa(const json& capas, int fundidoMs, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    if (!s->programa) return traducir("motor", "el motor está sin video");
    // Una capa puede ser una entrada o una ESCENA entera ({"escena": "Zócalo"}).
    json lista = capas.is_array() ? capas : json::array();
    std::set<std::string> escenasUsadas;
    for (auto& c : lista) {
        if (!c.is_object() || !c.contains("escena")) continue;
        const std::string n = c.value("escena", std::string());
        if (escenas_.count(n) == 0) return llenar(traducir("motor", "no hay una escena «%1»"), {n});
        escenasUsadas.insert(n);
        if (c.value("entrada", std::string()).empty()) c["entrada"] = "escena:" + n;
    }
    std::vector<Capa> v = Escena::desdeJson(json{{"nombre", "dsk"}, {"capas", lista}}).capas;
    for (auto& c : v) {
        if (c.entrada.rfind("escena:", 0) == 0) continue;
        if (canales_.count(c.entrada) == 0) return llenar(traducir("motor", "no hay una entrada «%1»"), {c.entrada});
    }
    // Las escenas del DSK: se piden las nuevas (antes de soltar las viejas, así no se rearman).
    for (const auto& n : escenasUsadas)
        if (s->dskEscenas.count(n) == 0) usarEscena(n);
    for (auto& c : v)
        if (c.entrada.rfind("escena:", 0) == 0) {
            auto it = vEscenas_.find(c.entrada.substr(7));
            if (it != vEscenas_.end() && it->second.comp) c.productor = it->second.comp->productor();
        }
    const bool ok = s->programa->ponerDsk(v, fundidoMs);
    for (const auto& n : s->dskEscenas)
        if (escenasUsadas.count(n) == 0) soltarEscena(n);
    s->dskEscenas = escenasUsadas;
    return ok ? std::string() : traducir("motor", "el PROGRAMA no tiene DSK");
}

std::string Motor::productorDeVideo(const std::string& clave, std::int64_t* latenciaNs, const std::string& salida) {
    BA_CANDADO(mu_);
    return productorDeVideoYa(clave, latenciaNs, salida);
}

std::string Motor::productorDeVideoYa(const std::string& clave, std::int64_t* latenciaNs, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    // «programa:<salida>» (la clave de una vista) vale lo mismo que «programa» con `salida`.
    const auto dos = clave.find(':');
    const std::string bus = clave.substr(0, dos);
    Salida* s = laSalida(dos == std::string::npos ? salida : clave.substr(dos + 1));
    // Alguien lo mira (las vistas preguntan en cada vuelta mientras están despiertas).
    if (bus == "preview" && s != nullptr) {
        s->previewPedidaUs = g_get_monotonic_time();
        if (s->previewDescansa) {
            const std::string cual = dos == std::string::npos ? salida : clave.substr(dos + 1);
            despertarPreview(cual.empty() ? porOmision_ : cual, *s);
            usoPorRepartir_ = true; // acá no: preguntan las vistas, con su candado tomado
        }
    }
    if (bus == "limpio" && s != nullptr && s->programa) {
        if (latenciaNs != nullptr) *latenciaNs = s->programa->latenciaSalidaNs();
        return s->programa->productorLimpio();
    }
    if ((bus == "cuidado" || bus == "publico") && s != nullptr && s->programa && s->cuidado) {
        if (latenciaNs != nullptr) *latenciaNs = s->programa->latenciaSalidaNs() + s->cuidado->demoraNs();
        return s->cuidado->productor();
    }
    const Composicion* c = bus == "multiview" ? vMulti_.get()
                           : s == nullptr     ? nullptr
                           : bus == "programa" || bus == "publico" ? s->programa.get()
                           : bus == "preview"  ? s->preview.get()
                                               : nullptr;
    if (c == nullptr) return {};
    if (latenciaNs != nullptr) *latenciaNs = c->latenciaSalidaNs();
    return c->productor();
}

std::string Motor::cuidarYa(const std::string& salida, const json& ajustes) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    if (!ajustes.is_object()) {
        if (s->cuidado) desarmarAparte([c = std::shared_ptr<Cuidado>(std::move(s->cuidado))]() mutable { c.reset(); });
        s->cuidado.reset();
        return {};
    }
    if (!s->programa) return traducir("motor", "el motor está sin video");
    const auto lista = [&](const char* k) {
        std::set<std::string> out;
        if (const auto it = ajustes.find(k); it != ajustes.end() && it->is_array())
            for (const json& x : *it)
                if (x.is_string()) out.insert(x.get<std::string>());
        return out;
    };
    s->cuidadoVer = lista("ver");
    s->cuidadoSinCaras = lista("sin_caras");
    if (!s->cuidado) s->cuidado = std::make_unique<Cuidado>(*reloj_, s->programa->productor());
    s->cuidado->poner(ajustes);
    zonasCuidado(*s);
    return s->cuidado->error();
}

void Motor::zonasCuidado(Salida& s) {
    std::string ver, tapar;
    const auto it = escenas_.find(s.alAire);
    if (!s.cuidadoVer.empty() && it != escenas_.end() && s.programa && s.programa->manualHacia().empty()) {
        const double W = std::max(1, cfg_.lienzo.ancho), H = std::max(1, cfg_.lienzo.alto);
        const auto caja = [&](const Capa& c) {
            char t[96];
            const auto mil = [](double v) { return static_cast<int>(std::lround(v * 10000)); }; // sin la coma del idioma
            const int n[4] = {mil(c.x / W), mil(c.y / H), mil((c.ancho > 0 ? c.ancho : W) / W), mil((c.alto > 0 ? c.alto : H) / H)};
            std::string r;
            for (int i = 0; i < 4; ++i) {
                std::snprintf(t, sizeof t, "%s%s%d.%04d", i > 0 ? "," : "", n[i] < 0 ? "-" : "", std::abs(n[i]) / 10000, std::abs(n[i]) % 10000);
                r += t;
            }
            return r + ";";
        };
        std::vector<const Capa*> capas;
        for (const Capa& c : it->second.capas)
            if (c.visible) capas.push_back(&c);
        std::stable_sort(capas.begin(), capas.end(), [](const Capa* a, const Capa* b) { return a->orden < b->orden; });
        bool hayAbajo = false;
        for (const Capa* c : capas) {
            // Una que se mueve sola (claves) no tiene una zona fija: se tapa como todas.
            if (s.cuidadoVer.count(c->entrada) > 0 && c->claves.empty() && c->productor.empty()) {
                ver += caja(*c);
                hayAbajo = true;
            } else if (hayAbajo && s.cuidadoSinCaras.count(c->entrada) == 0) {
                tapar += c->claves.empty() ? caja(*c) : std::string("0,0,1,1;");
            }
        }
        // Mientras se ve la escena de antes (o las dos), solo vale lo que es igual en las dos.
        if ((s.programa->armando() || s.programa->enTransicion() || s.programa->escena() != s.alAire) && !s.cuidado->mismas(ver, tapar))
            ver.clear();
        if (ver.empty()) tapar.clear();
    }
    s.cuidado->zonas(ver, tapar);
}

std::string Motor::multiviewYa(bool activo, int ancho, int alto) {
    BA_CON_CANDADO(mu_);
    if (!activo) {
        vMulti_.reset();
        mvAux_.clear();
        return {};
    }
    if (!cfg_.video) return traducir("motor", "el motor está sin video");
    mvAncho_ = std::clamp(ancho, 320, 3840) & ~1;
    mvAlto_ = std::clamp(alto, 180, 2160) & ~1;
    Lienzo lz = cfg_.lienzo;
    lz.ancho = mvAncho_;
    lz.alto = mvAlto_;
    vMulti_ = std::make_unique<Composicion>(*reloj_, lz, "multiview");
    if (!vMulti_->anda()) return llenar(traducir("motor", "el multiview no arrancó: %1"), {vMulti_->error()});
    // Los tres colores del tally, compartidos por todos los recuadros. Los ids internos
    // llevan «:», que las entradas de la gente no pueden tener: nunca chocan con una.
    for (const auto& [n, c] : std::vector<std::pair<std::string, std::string>>{
             {"mv:rojo", "#E0242F"}, {"mv:verde", "#2FBF3A"}, {"mv:gris", "#3A3A40"}})
        mvAux_[n] = std::make_unique<Entrada>(*reloj_, lz, n, json{{"tipo", "color"}, {"color", c}, {"ancho", 64}, {"alto", 36}});
    actualizarMultiview();
    return {};
}

void Motor::actualizarMultiview() {
    if (!vMulti_) return;
    const int W = mvAncho_, H = mvAlto_, borde = std::max(2, H / 180);
    // Rojo: al aire en ALGUNA salida. Verde y los dos recuadros de arriba: la por omisión.
    const Salida& po = porOmision();
    std::set<std::string> alAire, armada;
    for (const auto& [sid, s] : salidas_)
        if (auto it = escenas_.find(s.alAire); it != escenas_.end())
            for (const auto& c : it->second.capas) alAire.insert(c.entrada);
    if (auto it = escenas_.find(po.armada); it != escenas_.end())
        for (const auto& c : it->second.capas) armada.insert(c.entrada);
    Escena e;
    e.nombre = "multiview";
    Lienzo lz = cfg_.lienzo;
    const auto nombre = [&](const std::string& celda, const std::string& texto, int x, int y, int w, int h) {
        const std::string id = "mv:nombre:" + celda;
        const json aj{{"tipo", "texto"}, {"texto", texto}, {"tamano", std::max(9, h / 12)}, {"ancho", w}, {"alto", h / 5},
                      {"vertical", "abajo"}, {"color", "#FFFFFF"}};
        auto& p = mvAux_[id];
        if (!p) p = std::make_unique<Entrada>(*reloj_, lz, id, aj);
        Capa k;
        k.entrada = id;
        k.x = x;
        k.y = y + h - h / 5;
        k.ancho = w;
        k.alto = h / 5;
        k.orden = 3;
        e.capas.push_back(k);
    };
    const auto celda = [&](const std::string& id, const std::string& productor, const std::string& texto, const char* tally,
                           int x, int y, int w, int h) {
        Capa t;
        t.entrada = "tally:" + id;
        t.productor = std::string(tally) + ":video";
        t.x = x;
        t.y = y;
        t.ancho = w;
        t.alto = h;
        t.orden = 1;
        e.capas.push_back(t);
        Capa c;
        c.entrada = "celda:" + id;
        c.productor = productor;
        c.x = x + borde;
        c.y = y + borde;
        c.ancho = w - 2 * borde;
        c.alto = h - 2 * borde;
        c.orden = 2;
        e.capas.push_back(c);
        nombre(id, texto, x + borde, y + borde, w - 2 * borde, h - 2 * borde);
    };
    // Las dos fijas con «:» en el id (una entrada que se llame «preview» no las pisa).
    celda(":preview", "video:preview", "PREVIEW" + (po.armada.empty() ? std::string() : " · " + po.armada), "mv:verde", 0, 0, W / 2, H / 2);
    celda(":programa", "video:programa", "PROGRAMA" + (po.alAire.empty() ? std::string() : " · " + po.alAire), "mv:rojo", W / 2, 0, W / 2, H / 2);
    int i = 0;
    for (const auto& [id, c] : canales_) {
        if (!c.entrada->daVideo() || c.interna || i >= 8) continue;
        const char* tally = alAire.count(id) > 0 ? "mv:rojo" : armada.count(id) > 0 ? "mv:verde" : "mv:gris";
        celda(id, c.entrada->productorVideo(), c.entrada->estado().value("nombre", id), tally, (i % 4) * W / 4,
              H / 2 + (i / 4) * H / 4, W / 4, H / 4);
        ++i;
    }
    e.asignarClaves();
    vMulti_->mostrar(e);
}

std::string Motor::verPedirYa(const std::string& clave, int ancho, int alto, const std::string& formato) {
    // Siempre en este orden: el lock del motor y después el de las vistas (el hilo
    // del motor hace lo mismo en el tic; al revés se trababan).
    BA_CON_CANDADO(mu_);
    if (!vistas_) return traducir("motor", "el motor no está andando");
    const std::string b = clave.substr(0, clave.rfind('@')); // el nombre puede tener «@»; el canal, no
    if (b.rfind("escena:", 0) == 0 && usarEscena(b.substr(7)).empty())
        return llenar(traducir("motor", "no hay una escena «%1»"), {b.substr(7)});
    if (b.rfind("mini:", 0) == 0 && usarEscena(b.substr(5), true).empty())
        return llenar(traducir("motor", "no hay una escena «%1»"), {b.substr(5)});
    const std::string e = vistas_->pedir(clave, ancho, alto, formato);
    actualizarUso();
    return e;
}

void Motor::verSoltarYa(const std::string& clave) {
    BA_CON_CANDADO(mu_);
    if (vistas_) vistas_->soltar(clave);
    const std::string b = clave.substr(0, clave.rfind('@')); // el nombre puede tener «@»; el canal, no
    if (b.rfind("escena:", 0) == 0) soltarEscena(b.substr(7));
    if (b.rfind("mini:", 0) == 0) soltarEscena(b.substr(5), true);
}

void Motor::vistasSinMirar(bool soltar, int sinMirarMs) {
    orden("vistasSinMirar", [this, soltar, sinMirarMs]() {
        BA_CON_CANDADO(mu_);
        if (vistas_) vistas_->soltarSinMirar(soltar, std::int64_t{sinMirarMs} * 1000);
        return std::string();
    });
}

void Motor::verAvisar(const std::string& clave, std::function<void(const Cuadro&)> fn) {
    // Soltar el aviso es YA (quien lo pide puede estar por morir: no se lo puede
    // llamar después) y sin el candado del motor: las vistas tienen el suyo. Y
    // también en la cola, para que no lo pise un aviso que estaba esperando.
    // Ponerlo va a la cola: tiene que llegar después del verPedir que la crea.
    if (!fn && vistas_) vistas_->avisar(clave, nullptr);
    orden("verAvisar", [this, clave, fn = std::move(fn)]() mutable {
        if (vistas_) vistas_->avisar(clave, std::move(fn));
        return std::string();
    });
}

// EL BUZÓN DE CUADROS. Lo que pinta la app (rótulos, gráficos, la pizarra) llega
// del hilo de la interfaz. Empujarlo a la entrada toma el candado de la entrada,
// que se tiene mientras se rearma (cambios de estado): la interfaz esperaba eso.
// Ahora deja el cuadro en el buzón (una copia, el último gana) y vuelve; el hilo
// de cuadros se lo entrega a la entrada, y si alguien espera, es él.
bool Motor::empujarCuadro(const std::string& id, const std::uint8_t* bgra, int ancho, int alto, int stride) {
    if (bgra == nullptr || ancho <= 0 || alto <= 0) return false;
    {
        std::lock_guard<std::mutex> l(buzonesM_);
        // Una que todavía no existe (su agregarEntrada está en la cola) guarda el
        // cuadro: se lo entrega apenas aparece. Un rótulo quieto se pinta una vez.
        if (noDeApp_.count(id) > 0) return false;
        Buzon& b = buzones_[id];
        const std::size_t fila = static_cast<std::size_t>(ancho) * 4;
        b.px.resize(fila * static_cast<std::size_t>(alto));
        for (int y = 0; y < alto; ++y)
            std::memcpy(b.px.data() + fila * static_cast<std::size_t>(y), bgra + static_cast<std::size_t>(stride) * y, fila);
        b.ancho = ancho;
        b.alto = alto;
        b.hay = true;
    }
    buzonesCv_.notify_one();
    return true;
}

void Motor::soltarEntrada(std::shared_ptr<Entrada>&& e) {
    if (!e) return;
    // Sacada del índice, nadie más puede tomarla: si es la única, es la última.
    if (e.use_count() == 1) {
        const std::string id = e->id();
        std::shared_future<void> f = desarmarAparte([x = std::move(e)]() mutable { x.reset(); });
        std::lock_guard<std::mutex> l(desarmandoM_);
        desarmando_[id] = f;
        return;
    }
    e.reset();
}

void Motor::indexarDeApp(const std::string& id, const std::shared_ptr<Entrada>& e) {
    {
        std::lock_guard<std::mutex> l(buzonesM_);
        if (e)
            todas_[id] = e;
        else
            todas_.erase(id);
        if (e && e->deApp()) {
            deApp_[id] = e;
            noDeApp_.erase(id);
        } else {
            deApp_.erase(id);
            buzones_.erase(id);
            if (e)
                noDeApp_.insert(id);
            else
                noDeApp_.erase(id);
        }
    }
    buzonesCv_.notify_one(); // lo que esperaba en el buzón, ahora tiene a quién
}

void Motor::cuadros() {
    std::vector<std::pair<std::shared_ptr<Entrada>, Buzon>> tanda;
    while (seguir_.load()) {
        {
            std::unique_lock<std::mutex> l(buzonesM_);
            buzonesCv_.wait_for(l, std::chrono::milliseconds(200), [this]() {
                if (!seguir_.load()) return true;
                for (const auto& [id, b] : buzones_)
                    if (b.hay && deApp_.count(id) > 0) return true;
                return false;
            });
            for (auto& [id, b] : buzones_) {
                if (!b.hay) continue;
                auto e = deApp_.find(id);
                if (e == deApp_.end()) continue; // todavía no existe: espera en el buzón
                tanda.emplace_back(e->second, b);
                b.hay = false;
            }
        }
        for (auto& [e, b] : tanda) {
            e->empujar(b.px.data(), b.ancho, b.alto, b.ancho * 4);
            soltarEntrada(std::move(e));
        }
        tanda.clear();
    }
}

void Motor::refrescarEntradas() {
    std::vector<std::shared_ptr<Entrada>> todas;
    {
        std::lock_guard<std::mutex> l(buzonesM_);
        todas.reserve(todas_.size());
        for (const auto& [id, e] : todas_) todas.push_back(e);
    }
    for (auto& e : todas) {
        e->refrescarEstado();
        soltarEntrada(std::move(e));
    }
}

void Motor::informe() {
    // Cada entrada es suya (su candado, su trabajador, su bus): su tic no necesita el
    // del motor. Antes iba en la vuelta del motor, con su candado tomado: una entrada que
    // esperaba a GStreamer (el bus, un elemento, una consulta) frenaba todo lo demás.
    std::vector<std::shared_ptr<Entrada>> todas;
    for (unsigned vuelta = 0; seguir_.load(); ++vuelta) {
        {
            std::lock_guard<std::mutex> l(buzonesM_);
            todas.reserve(todas_.size());
            for (const auto& [id, e] : todas_) todas.push_back(e);
        }
        const bool refrescar = vuelta % 6 == 0; // el estado, cada ~300 ms (la foto sale cada ~1 s)
        for (auto& e : todas) {
            {
                const std::string donde = llenar(traducir("motor", "tic de la entrada «%1»"), {e->id()}); // si tarda, cuál
                Tramo t(donde.c_str());
                e->tic();
            }
            if (refrescar) e->refrescarEstado();
            soltarEntrada(std::move(e));
        }
        todas.clear();
        std::unique_lock<std::mutex> l(buzonesM_);
        buzonesCv_.wait_for(l, std::chrono::milliseconds(50), [this]() { return !seguir_.load(); });
    }
}

Lienzo Motor::lienzoDe(const Escena& e, bool mini) const {
    Lienzo l = cfg_.lienzo;
    if (e.lienzoAncho > 0 && e.lienzoAlto > 0) {
        l.ancho = e.lienzoAncho;
        l.alto = e.lienzoAlto;
    }
    // La miniatura de la línea: la misma escena a pocos cuadros por segundo. El mezclador
    // compone kMiniFps veces por segundo (no 30): es lo que ahorra GPU de verdad.
    if (mini) {
        l.fpsN = kMiniFps;
        l.fpsD = 1;
    }
    return l;
}

std::string Motor::usarEscenaYa(const std::string& nombre, bool mini) {
    BA_CON_CANDADO(mu_);
    auto e = escenas_.find(nombre);
    if (e == escenas_.end() || !cfg_.video) return {};
    CompEscena& c = (mini ? vMinis_ : vEscenas_)[nombre];
    if (!c.comp) {
        c.comp = std::make_unique<Composicion>(*reloj_, lienzoDe(e->second, mini), (mini ? "mini:" : "escena:") + nombre,
                                               Interno::opcionesDeEscena(*this, e->second));
        c.comp->mostrar(e->second);
    }
    ++c.pedidos;
    return c.comp->productor();
}

void Motor::soltarEscenaYa(const std::string& nombre, bool mini) {
    BA_CON_CANDADO(mu_);
    auto& comps = mini ? vMinis_ : vEscenas_;
    auto it = comps.find(nombre);
    if (it == comps.end()) return;
    if (--it->second.pedidos > 0) return;
    std::unique_ptr<Composicion> comp = std::move(it->second.comp);
    comps.erase(it);
    desarmarAparte(std::move(comp));
}

// SE DESARMA EN OTRO HILO, sin el candado del motor. Pasarla a NULL espera a que
// el mezclador suelte su hilo, y el mezclador de GL puede estar soltando un
// buffer que le pide algo al contexto de GL; en macOS eso corre en el hilo
// PRINCIPAL. Si quien la desarma es el hilo principal (la interfaz: una pantalla
// que deja de mostrar una escena), se esperan los dos para siempre. Pasó: la app
// colgada hasta que el launcher la mató. Aparte, el hilo principal queda libre
// para contestarle a GL y el desarme termina solo.
void Motor::desarmarAparte(std::unique_ptr<Composicion> c) {
    if (!c) return;
    std::shared_ptr<Composicion> s(std::move(c));
    desarmarAparte([s]() mutable { s.reset(); });
}

void Motor::esperarDesarme(const std::string& clave) {
    // La anterior con esta clave todavía se está desarmando: se la espera (acá,
    // en el hilo del motor), porque sus productores llevan los mismos nombres.
    std::shared_future<void> antes;
    {
        std::lock_guard<std::mutex> l(desarmandoM_);
        auto d = desarmando_.find(clave);
        if (d != desarmando_.end()) {
            antes = d->second;
            desarmando_.erase(d);
        }
    }
    if (antes.valid()) antes.wait();
}

std::shared_future<void> Motor::desarmarAparte(std::function<void()> f) {
    std::lock_guard<std::mutex> l(desarmesM_);
    desarmes_.erase(std::remove_if(desarmes_.begin(), desarmes_.end(),
                                   [](std::shared_future<void>& f) {
                                       return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
                                   }),
                    desarmes_.end());
    auto conNombre = [f = std::move(f)] {
        ba::platform::nombrarHilo("motor-desarmar");
        f();
    };
    std::shared_future<void> sf = std::async(std::launch::async, std::move(conNombre)).share();
    desarmes_.push_back(sf);
    return sf;
}

bool Motor::tbarYa(const std::string& nombre, double t, bool soltar, std::string* error, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) {
        if (error != nullptr) *error = noHaySalida(salida);
        return false;
    }
    auto it = escenas_.find(nombre);
    if (it == escenas_.end() || !s->programa) {
        if (error != nullptr) *error = llenar(traducir("motor", "no hay una escena «%1»"), {nombre});
        return false;
    }
    const bool quedo = s->programa->manual(it->second, t, soltar);
    if (soltar || t >= 1.0) {
        if (quedo) {
            s->alAire = nombre;
            std::vector<std::string> ids;
            for (const auto& c : it->second.capas)
                if (c.visible) ids.push_back(c.entrada);
            s->audioPendiente.activo = false; // lo de un corte anterior que se armaba, ya no
            escenaAlAire(ids, 200, salida);
            actualizarMultiview();
        }
        return quedo;
    }
    return false;
}

std::string Motor::tbarHacia(const std::string& salida) const {
    const auto f = instantanea(); // sin copiar la foto: la interfaz lo pregunta seguido
    const std::string id = salida.empty() ? porOmision_ : salida;
    if (!f || !f->contains("salidas") || !(*f)["salidas"].contains(id)) return {};
    return (*f)["salidas"][id].value("tbar_hacia", std::string());
}

void Motor::masterVolumenYa(double lineal, int ms, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr) return;
    if (s->mezcla) s->mezcla->ponerMaster(lineal, ms);
    // Lo que oyen los invitados sale de otra mezcla (los retornos), sin este máster: con el
    // programa callado, también ellos dejan de oír la sala. Sin fundido: es lo que se tapa.
    s->callada = lineal <= 0.0;
    aplicarCallados(*s);
}

void Motor::oyenCalladoYa(const std::set<int>& invitados) {
    BA_CON_CANDADO(mu_);
    oyenCallado_ = invitados;
    for (auto& [sid, s] : salidas_) aplicarCallados(s);
}

void Motor::aplicarCallados(Salida& s) {
    if (!s.retornos) return;
    std::set<int> callados;
    if (s.callada)
        for (const auto& [n, r] : retornos_)
            if (oyenCallado_.count(n) == 0) callados.insert(n);
    s.retornos->ponerCallados(callados);
}

GstFlowReturn Motor::Interno::alAudio(GstElement* sink, gpointer d) {
    const auto* t = static_cast<const TomaPrograma*>(d);
    Motor* m = t->motor;
    GstSample* s = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (s == nullptr) return GST_FLOW_OK;
    GstBuffer* b = gst_sample_get_buffer(s);
    GstMapInfo map;
    if (b != nullptr && gst_buffer_map(b, &map, GST_MAP_READ)) {
        std::lock_guard<std::mutex> l(m->tomaMu_);
        for (auto& [id, o] : m->oyentes_)
            if (o.salida == t->salida) o.fn(reinterpret_cast<const float*>(map.data), map.size / (2 * sizeof(float)));
        gst_buffer_unmap(b, &map);
    }
    gst_sample_unref(s);
    return GST_FLOW_OK;
}

bool Motor::hayOyentes(const std::string& salida) {
    std::lock_guard<std::mutex> lt(tomaMu_);
    for (const auto& [id, o] : oyentes_)
        if (o.salida == salida) return true;
    return false;
}

int Motor::escucharPrograma(std::function<void(const float*, std::size_t)> fn, const std::string& salida) {
    const std::string sid = salida.empty() ? porOmision_ : salida;
    int id = 0;
    {
        std::lock_guard<std::mutex> lt(tomaMu_);
        id = proximoOyente_++;
        oyentes_[id] = Oyente{sid, std::move(fn)};
    }
    orden("escucharPrograma", [this, sid]() {
        armarTomaAudio(sid);
        return std::string();
    });
    return id;
}

void Motor::armarTomaAudio(const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr || s->toma || !s->mezcla) return; // la que todavía no existe la arma al crearse
    const std::string d = "intersrc producer-name=" + entreComillas(s->mezcla->productor()) +
                          " ! queue max-size-time=" + std::to_string(ajustes::sANs("audio.colaEscuchaS", 2)) + " max-size-buffers=0 max-size-bytes=0 ! "
                          "appsink name=s emit-signals=true sync=true max-buffers=0 drop=false";
    GstElement* p = gst_parse_launch(d.c_str(), nullptr);
    if (p == nullptr) return;
    auto t = std::make_shared<TomaPrograma>();
    t->motor = this;
    t->salida = salida.empty() ? porOmision_ : salida;
    t->pipeline = p;
    GstElement* sk = gst_bin_get_by_name(GST_BIN(p), "s");
    g_signal_connect(sk, "new-sample", G_CALLBACK(&Motor::Interno::alAudio), t.get());
    gst_object_unref(sk);
    reloj_->adoptar(p);
    gst_pipeline_set_latency(GST_PIPELINE(p), static_cast<GstClockTime>(s->mezcla->latenciaSalidaNs() + margenMezclaNs()));
    gst_element_set_state(p, GST_STATE_PLAYING);
    s->toma = std::move(t);
}

void Motor::dejarDeEscuchar(int id) {
    std::string sid;
    {
        std::lock_guard<std::mutex> lt(tomaMu_);
        auto it = oyentes_.find(id);
        if (it == oyentes_.end()) return;
        sid = it->second.salida;
        oyentes_.erase(it); // desde acá no se lo llama más (alAudio llama con tomaMu_)
    }
    if (hayOyentes(sid)) return;
    orden("dejarDeEscuchar", [this, sid]() {
        if (hayOyentes(sid)) return std::string(); // volvió alguien mientras tanto
        Salida* s = laSalida(sid);
        if (s == nullptr || !s->toma) return std::string();
        std::shared_ptr<TomaPrograma> t = std::move(s->toma);
        desarmarAparte([t]() {
            gst_element_set_state(t->pipeline, GST_STATE_NULL);
            gst_object_unref(t->pipeline);
        });
        return std::string();
    });
}

int Motor::escucharEntrada(const std::string& id, std::function<void(const float*, std::size_t)> fn) {
    // El número se da ya (único en el proceso: una toma de un motor anterior
    // nunca es una de este); armarla va a la cola. Si no se puede, nunca queda
    // viva y quien la usa lo ve con tomaViva.
    static std::atomic<int> proxima{1};
    const int n = proxima++;
    {
        // Viva desde ya («en camino»): quien la vigila con tomaViva no la da por
        // muerta en los milisegundos que tarda en armarse.
        std::lock_guard<std::mutex> lv(tomasVivasM_);
        tomasVivas_[n] = nullptr;
    }
    orden("escucharEntrada", [this, n, id, fn = std::move(fn)]() mutable {
        escucharEntradaYa(n, id, std::move(fn));
        return std::string();
    });
    return n;
}

void Motor::escucharEntradaYa(int n, const std::string& id, std::function<void(const float*, std::size_t)> fn) {
    BA_CON_CANDADO(mu_);
    const auto noSePudo = [this, n]() {
        std::lock_guard<std::mutex> lv(tomasVivasM_);
        tomasVivas_.erase(n);
    };
    {
        // La soltaron antes de que se armara: no se arma.
        std::lock_guard<std::mutex> lv(tomasVivasM_);
        if (tomasVivas_.count(n) == 0) return;
    }
    auto it = canales_.find(id);
    if (it == canales_.end() || !it->second.entrada->daAudio()) {
        noSePudo();
        return;
    }
    const std::string d = "intersrc producer-name=" + entreComillas(it->second.entrada->productorAudio()) +
                          " ! audioconvert ! audioresample ! audio/x-raw,format=F32LE,layout=interleaved,rate=48000,"
                          "channels=2 ! appsink name=s emit-signals=true sync=false max-buffers=50 drop=true";
    GstElement* p = gst_parse_launch(d.c_str(), nullptr);
    if (p == nullptr) {
        noSePudo();
        return;
    }
    auto t = std::make_shared<TomaEntrada>();
    t->pipeline = p;
    t->id = id;
    t->mute = mandoPorOmision(id).mute;
    t->fn = std::move(fn);
    GstElement* sk = gst_bin_get_by_name(GST_BIN(p), "s");
    g_signal_connect(sk, "new-sample", G_CALLBACK(+[](GstElement* sink, gpointer dd) -> GstFlowReturn {
                         auto* toma = static_cast<TomaEntrada*>(dd);
                         GstSample* smp = gst_app_sink_pull_sample(GST_APP_SINK(sink));
                         if (smp == nullptr) return GST_FLOW_OK;
                         // Con fnM: cuando dejarDeEscucharEntrada vuelve, ya no se la llama.
                         std::lock_guard<std::mutex> lf(toma->fnM);
                         if (toma->apagada) {
                             gst_sample_unref(smp);
                             return GST_FLOW_OK;
                         }
                         GstBuffer* b = gst_sample_get_buffer(smp);
                         GstMapInfo map;
                         if (b != nullptr && gst_buffer_map(b, &map, GST_MAP_READ)) {
                             const std::size_t cuadros = map.size / (2 * sizeof(float));
                             if (toma->mute.load()) {
                                 thread_local std::vector<float> ceros;
                                 ceros.assign(cuadros * 2, 0.0f);
                                 toma->fn(ceros.data(), cuadros);
                             } else {
                                 toma->fn(reinterpret_cast<const float*>(map.data), cuadros);
                             }
                             gst_buffer_unmap(b, &map);
                         }
                         gst_sample_unref(smp);
                         return GST_FLOW_OK;
                     }),
                     t.get());
    gst_object_unref(sk);
    reloj_->adoptar(p);
    gst_element_set_state(p, GST_STATE_PLAYING);
    {
        std::lock_guard<std::mutex> lv(tomasVivasM_);
        auto v = tomasVivas_.find(n);
        if (v == tomasVivas_.end()) {
            // La soltaron mientras se armaba: no se la resucita (ni se llama a fn).
            {
                std::lock_guard<std::mutex> lf(t->fnM);
                t->apagada = true;
            }
            desarmarAparte([t]() {
                gst_element_set_state(t->pipeline, GST_STATE_NULL);
                gst_object_unref(t->pipeline);
            });
            return;
        }
        v->second = t;
    }
    tomasEntrada_[n] = std::move(t);
}

bool Motor::tomaViva(int toma) const {
    std::lock_guard<std::mutex> lv(tomasVivasM_);
    return tomasVivas_.count(toma) > 0;
}

void Motor::dejarDeEscucharEntrada(int toma) {
    std::shared_ptr<TomaEntrada> viva;
    {
        std::lock_guard<std::mutex> lv(tomasVivasM_);
        auto it = tomasVivas_.find(toma);
        if (it != tomasVivas_.end()) {
            viva = it->second;
            tomasVivas_.erase(it);
        }
    }
    // Al volver, la función de quien escuchaba no se llama más (puede morir
    // tranquilo); desarmar la toma va aparte. (Si estaba «en camino», viva es
    // nulo y escucharEntradaYa ya no la arma.)
    if (viva) {
        std::lock_guard<std::mutex> lf(viva->fnM);
        viva->apagada = true;
    }
    orden("dejarDeEscucharEntrada", [this, toma]() {
        auto it = tomasEntrada_.find(toma);
        if (it == tomasEntrada_.end()) return std::string();
        std::shared_ptr<TomaEntrada> t = std::move(it->second);
        tomasEntrada_.erase(it);
        desarmarAparte([t]() {
            gst_element_set_state(t->pipeline, GST_STATE_NULL);
            gst_object_unref(t->pipeline);
        });
        return std::string();
    });
}

bool Motor::verUltimo(const std::string& clave, Cuadro& out, std::uint64_t& serie) const {
    return vistas_ && vistas_->ultimo(clave, out, serie);
}

json Motor::medio(const std::string& id) const {
    // De la foto: lo pide la interfaz en cada tic (ver Motor::instantanea).
    const auto f = instantanea();
    if (!f || !f->contains("medios")) return nullptr;
    const json& m = (*f)["medios"];
    return m.contains(id) ? m[id] : json(nullptr);
}

json Motor::medioYa(const std::string& id) const {
    auto it = canales_.find(id);
    if (it == canales_.end()) return nullptr;
    Entrada* e = it->second.entrada.get();
    // Solo pregunta si es un medio: armar el estado entero (las propiedades de
    // todos sus filtros) en cada tic de la interfaz la trababa.
    if (!e->esMedio()) return nullptr;
    return {{"estado", e->estadoMedio()}, {"tiempo_ms", e->tiempoMs()}, {"duracion_ms", e->duracionMs()}};
}

std::string Motor::controlMedioYa(const std::string& id, const std::string& accion, std::int64_t ms) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    if (accion == "ir") {
        it->second.entrada->irA(ms);
        return {};
    }
    return it->second.entrada->controlMedio(accion);
}

std::unique_ptr<Mezcla> Motor::busDeOido(const std::string& nombre, std::string anillo) {
    Mezcla::Opciones op;
    op.medidores = false;
    op.latenciaFijaNs = latenciaOidoNs();
    op.anillo = std::move(anillo);
    return std::make_unique<Mezcla>(*reloj_, nombre, op);
}

bool Motor::entraAlOido(const Entrada& e) {
    const double p95 = e.edadAudioP95Ms();
    return std::isnan(p95) || p95 <= static_cast<double>(latenciaOidoNs()) / 1e6;
}

std::int64_t Motor::latenciaPfl(const Entrada& e) const {
    // Lo que tarda su audio (p95) y un poco: una que llega a tiempo al oído, con lo de oído.
    const double p95 = e.edadAudioP95Ms();
    const std::int64_t propia = std::isnan(p95) ? 0 : static_cast<std::int64_t>((p95 + 5.0) * 1e6);
    return std::max(latenciaOidoNs(), std::min(propia, reloj_->latencia() + margenMezclaNs()));
}

int Motor::oyenteDe(const std::string& id) const {
    for (const auto& [n, r] : retornos_)
        if (!r.oye(id)) return n;
    return 0;
}

void Motor::enRetornos(Salida& s, const std::string& id, const Canal& c, const Mando& k, int fundidoMs) {
    if (!s.retornos) return;
    // Cada entrada del programa entra UNA vez; la de un invitado en mix_minus, marcada:
    // su retorno es la suma menos ella.
    enBus(*s.retornos, id, c, k, (c.pistas & 1u) != 0, fundidoMs);
    s.retornos->ponerOyente(id, oyenteDe(id));
}

bool Motor::armarRetornos(Salida& s) {
    std::map<int, std::string> anillos;
    const bool po = s.id == porOmision_;
    for (const auto& [n, r] : retornos_) anillos[n] = anillo(ba::ipc::sufijoRetorno(po ? std::string() : s.id, n));
    if (anillos.empty() || cfg_.prefijoAnillos.empty() || !s.mezcla) {
        s.retornos.reset(); // sin anillos: el gateway le apaga el retorno a cada uno
        return true;
    }
    if (!s.retornos) {
        // Un bus de oído (F2-01): el invitado que conversa oye ya, no junto con el video.
        // Con limitador en cada retorno: lo que oye el invitado tampoco satura.
        Mezcla::Opciones op;
        op.retornos = true;
        op.anticipoLimitadorMs = 1.0;
        op.medidores = false;
        op.latenciaFijaNs = latenciaOidoNs();
        s.retornos = std::make_unique<Mezcla>(*reloj_, "retornos" + (po ? std::string() : ":" + s.id), op);
        if (!s.retornos->anda()) {
            s.retornos.reset();
            return false;
        }
        for (const auto& [id, c] : canales_) {
            auto k = s.mandos.find(id);
            enRetornos(s, id, c, k != s.mandos.end() ? k->second : Mando{}, 0);
        }
    } else {
        for (const auto& [id, c] : canales_) s.retornos->ponerOyente(id, oyenteDe(id));
    }
    s.retornos->ponerAnillos(anillos);
    aplicarCallados(s); // uno que entra con el programa tapado tampoco oye
    return true;
}

std::string Motor::retornoYa(int n, const std::string& modo, const std::string& propia) {
    BA_CON_CANDADO(mu_);
    if (n < 1 || n > ba::ipc::kMaxInvitados)
        return llenar(traducir("motor", "invitado fuera de rango (1…%1)"), {std::to_string(ba::ipc::kMaxInvitados)});
    if (modo != "programa" && modo != "mix_minus" && modo != "apagado") return traducir("motor", "modo: programa, mix_minus o apagado");
    if (modo == "apagado") {
        retornos_.erase(n);
    } else {
        Retorno& r = retornos_[n];
        if (r.modo == modo && r.propia == propia) {
            bool todos = true; // ya está, en todas las salidas que andan
            for (const auto& [sid, s] : salidas_) todos = todos && (!s.mezcla || s.retornos);
            if (todos) return {};
        }
        r.modo = modo;
        r.propia = propia;
    }
    bool anda = true;
    for (auto& [sid, s] : salidas_) anda = armarRetornos(s) && anda;
    return anda ? std::string() : traducir("motor", "el retorno no arrancó");
}

std::string Motor::escucharYa(const std::string& modo, const std::string& id, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    if (!escucha_) return traducir("motor", "el motor no está andando");
    // Los buses de oído de la escucha se arman de nuevo con lo que se pide (otra salida, otra
    // entrada): el que no se usa no queda andando.
    const auto soltarOido = [this](const std::string& salvo) {
        if (salvo != "seleccion") seleccion_.reset();
        if (salvo != "directo") directo_.reset();
        if (salvo != "afl") afl_.reset();
    };
    if (modo == "apagado") {
        escucha_->apagar();
        escuchaModo_ = modo;
        escuchaId_.clear();
        escuchaSalida_.clear();
        soltarOido("");
        return {};
    }
    if (modo == "programa") { // `id`: la salida ("" = la por omisión); espera al estudio (va con el video)
        const Salida* s = laSalida(id);
        if (s == nullptr || !s->mezcla) return noHaySalida(id);
        escuchaModo_ = modo;
        escuchaId_ = id == porOmision_ ? std::string() : id;
        escuchaSalida_.clear();
        soltarOido("");
        escucha_->escuchar(s->mezcla->productor(), s->mezcla->latenciaSalidaNs(), Escucha::Margen::Programa);
        return {};
    }
    if (modo == "pfl") { // antes del fader y del bus: lo que entrega la entrada
        auto it = canales_.find(id);
        if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
        if (!it->second.entrada->daAudio()) return llenar(traducir("motor", "«%1» no tiene audio"), {id});
        escuchaModo_ = modo;
        escuchaId_ = id;
        escuchaSalida_.clear();
        soltarOido("");
        escucha_->escuchar(it->second.entrada->productorAudio(), latenciaPfl(*it->second.entrada), Escucha::Margen::Oido);
        return {};
    }
    if (modo != "directo" && modo != "seleccion" && modo != "afl")
        return traducir("motor", "modo: programa, directo, pfl, afl, seleccion o apagado");
    // Los de oído con el mando de una salida.
    Salida* s = laSalida(salida);
    if (s == nullptr) return noHaySalida(salida);
    const std::string sid = salida == porOmision_ ? std::string() : salida;
    if (modo == "seleccion") {
        seleccionSalida_ = sid;
        bool alguna = false;
        for (const auto& [cid, c] : canales_) alguna = alguna || c.escucha;
        if (!alguna) return escucharYa("apagado", "", "");
    }
    if (modo == "afl") {
        auto it = canales_.find(id);
        if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
        if (!it->second.entrada->daAudio()) return llenar(traducir("motor", "«%1» no tiene audio"), {id});
    }
    const bool rehacer = escuchaModo_ != modo || escuchaSalida_ != sid || (modo == "afl" && escuchaId_ != id);
    escuchaModo_ = modo;
    escuchaId_ = modo == "afl" ? id : std::string();
    escuchaSalida_ = sid;
    soltarOido(modo);
    std::unique_ptr<Mezcla>& bus = modo == "directo" ? directo_ : modo == "seleccion" ? seleccion_ : afl_;
    if (rehacer || !bus) {
        bus = busDeOido(modo);
        for (const auto& [cid, c] : canales_) aplicarEscucha(cid, c, s->mandos[cid]);
    }
    escucha_->escuchar(bus->productor(), bus->latenciaSalidaNs(), Escucha::Margen::Oido);
    return {};
}

void Motor::enSeleccion(const std::string& id, const Canal& c) {
    if (!c.escucha || !c.entrada->daAudio()) {
        seleccion_->quitar(id);
        return;
    }
    // En los auriculares aunque no esté al aire (sin el fundido de escena), con el fader
    // y el mute de la salida que sigue la escucha.
    Mando m;
    if (const Salida* s = salidaDeEscucha())
        if (auto k = s->mandos.find(id); k != s->mandos.end()) m = k->second;
    seleccion_->agregar(id);
    seleccion_->ponerNivel(id, m.nivel);
    seleccion_->ponerMute(id, m.mute);
    seleccion_->ponerEscena(id, 1.0, 0);
}

std::string Motor::ponerEscuchaYa(const std::string& id, bool on) {
    BA_CON_CANDADO(mu_);
    auto it = canales_.find(id);
    if (it == canales_.end()) return llenar(traducir("motor", "no hay una entrada «%1»"), {id});
    it->second.escucha = on;
    bool alguna = false;
    for (const auto& [cid, c] : canales_) alguna = alguna || c.escucha;
    // Un solo (pfl, afl) no se pisa: la selección vuelve cuando lo sueltan.
    if (escuchaModo_ == "pfl" || escuchaModo_ == "afl") return {};
    if (!alguna) return escuchaModo_ == "seleccion" ? escuchar("apagado") : std::string();
    if (escuchaModo_ != "seleccion") return escuchar("seleccion", "", seleccionSalida_);
    enSeleccion(id, it->second);
    return {};
}

void Motor::escuchaDispositivoYa(const std::string& id) {
    BA_CON_CANDADO(mu_);
    if (escucha_) escucha_->ponerDispositivo(id);
}

void Motor::escuchaNivelYa(double lineal) {
    BA_CON_CANDADO(mu_);
    if (escucha_) escucha_->ponerNivel(lineal);
}

bool Motor::ponerLimitadorYa(bool activo, double techoDb, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    return s != nullptr && s->mezcla && s->mezcla->ponerLimitador(activo, techoDb);
}

std::string Motor::ponerLoudnessYa(bool agc, double objetivoLufs, double techoDb, const std::string& salida) {
    BA_CON_CANDADO(mu_);
    Salida* s = laSalida(salida);
    if (s == nullptr || !s->mezcla) return noHaySalida(salida);
    s->agc = agc;
    s->objetivoLufs = objetivoLufs;
    s->techoDb = techoDb;
    if (!s->mezcla->ponerLimitador(true, techoDb) || !s->mezcla->ponerAgc(agc, objetivoLufs))
        return traducir("motor", "el programa no tiene limitador (falta balimitador)");
    // Sus pistas 2-6: el mismo techo (si se publican como alternativa, otro idioma,
    // pasan por el mismo códec). Sin AGC: son mezclas aparte.
    for (auto& [n, p] : s->pistas) p->ponerLimitador(true, techoDb);
    return {};
}

void Motor::ponerTopeEstudio(std::int64_t ms) { reloj_->ponerTope(ms); }

std::string Motor::productorDeBus(const std::string& bus, std::int64_t* latenciaNs, const std::string& salida) {
    BA_CANDADO(mu_);
    Mezcla* m = nullptr;
    if (bus == "programa" || bus.rfind("programa:", 0) == 0) {
        Salida* s = laSalida(bus == "programa" ? salida : bus.substr(9));
        m = s != nullptr ? s->mezcla.get() : nullptr;
    } else if (bus.rfind("pista", 0) == 0 && bus.size() >= 6 && bus[5] >= '2' && bus[5] <= '6' &&
               (bus.size() == 6 || bus[6] == ':')) {
        const std::string sid = bus.size() == 6 ? salida : bus.substr(7);
        Salida* s = laSalida(sid);
        m = s != nullptr ? pista(*s, bus[5] - '0', true) : nullptr;
    }
    if (m == nullptr) return {};
    if (latenciaNs != nullptr) *latenciaNs = m->latenciaSalidaNs();
    return m->productor();
}

std::shared_ptr<const std::vector<Motor::NivelAudio>> Motor::niveles() const {
    std::lock_guard<std::mutex> l(nivelesM_);
    return niveles_;
}

void Motor::publicarNiveles() {
    auto v = std::make_shared<std::vector<NivelAudio>>();
    v->reserve(canales_.size() + 6 * salidas_.size());
    for (const auto& [id, c] : canales_) {
        if (!c.entrada || !c.entrada->daAudio()) continue;
        NivelAudio n;
        n.id = id;
        c.entrada->nivelAudio(n.pico, n.rms);
        v->push_back(std::move(n));
    }
    const auto deBus = [&](const std::string& id, const Mezcla* m) {
        if (m == nullptr) return;
        NivelAudio n;
        n.id = id;
        n.bus = true;
        double p[2], r[2];
        m->nivelMaestro(p, r);
        for (int k = 0; k < 2; ++k) {
            n.pico[k] = static_cast<float>(std::max(-100.0, p[k]));
            n.rms[k] = static_cast<float>(std::max(-100.0, r[k]));
        }
        v->push_back(std::move(n));
    };
    for (const auto& [sid, s] : salidas_) deBus(sid == porOmision_ ? "programa" : "programa:" + sid, s.mezcla.get());
    for (const auto& [sid, s] : salidas_)
        for (const auto& [num, m] : s.pistas) deBus(m->nombre(), m.get());
    for (const auto& [id, b] : matriz_) deBus("matriz:" + id, b.mezcla.get());
    std::shared_ptr<const std::vector<NivelAudio>> listo = std::move(v);
    std::lock_guard<std::mutex> l(nivelesM_);
    niveles_ = listo;
    if (alPublicarNiveles_) alPublicarNiveles_(std::move(listo));
}

void Motor::alPublicarNiveles(std::function<void(std::shared_ptr<const std::vector<NivelAudio>>)> fn) {
    std::lock_guard<std::mutex> l(nivelesM_);
    alPublicarNiveles_ = std::move(fn);
}

std::shared_ptr<const json> Motor::instantanea() const {
    std::lock_guard<std::mutex> l(instantaneaM_);
    return instantanea_;
}

GstElement* Motor::pipelineDeEntrada(const std::string& id) const {
    std::shared_ptr<Entrada> e;
    {
        std::lock_guard<std::mutex> l(const_cast<std::mutex&>(buzonesM_));
        auto it = todas_.find(id);
        if (it != todas_.end()) e = it->second;
    }
    GstElement* p = e ? e->pipelineRef() : nullptr;
    const_cast<Motor*>(this)->soltarEntrada(std::move(e));
    return p;
}

void Motor::publicarInstantanea() {
    auto foto = std::make_shared<const json>(estadoYa()); // del bucle, con el candado
    std::lock_guard<std::mutex> l(instantaneaM_);
    instantanea_ = std::move(foto);
}

std::string Motor::analizarEmpezar(const std::string& entrada) {
    // La composición del programa y la mezcla también: lo que pasa después de las entradas.
    if (entrada == "programa" || entrada == "programa:audio") {
        GstElement* p = nullptr;
        {
            BA_CANDADO(mu_);
            const Salida& po = porOmision(); // por ahora, la salida por omisión
            if (entrada == "programa" && po.programa) p = po.programa->pipelineRef();
            if (entrada == "programa:audio" && po.mezcla) p = po.mezcla->pipelineRef();
        }
        if (p == nullptr) return llenar(traducir("motor", "«%1» no está andando"), {entrada});
        auto s = std::make_unique<Sondas>(p); // se queda con sus elementos
        gst_object_unref(p);
        std::lock_guard<std::mutex> l(sondasM_);
        sondasAparte_[entrada] = std::move(s);
        return {};
    }
    std::shared_ptr<Entrada> e;
    {
        BA_CANDADO(mu_);
        const auto it = canales_.find(entrada);
        if (it == canales_.end() || !it->second.entrada) return llenar(traducir("motor", "no existe la entrada «%1»"), {entrada});
        e = it->second.entrada;
    }
    e->analizarEmpezar();
    return {};
}

json Motor::analizarTerminar(const std::string& entrada) {
    {
        std::unique_ptr<Sondas> s;
        {
            std::lock_guard<std::mutex> l(sondasM_);
            const auto it = sondasAparte_.find(entrada);
            if (it != sondasAparte_.end()) {
                s = std::move(it->second);
                sondasAparte_.erase(it);
            }
        }
        if (s) return s->terminar();
        if (entrada == "programa" || entrada == "programa:audio") return {{"error", llenar(traducir("motor", "no hay un análisis en curso en «%1»"), {entrada})}};
    }
    std::shared_ptr<Entrada> e;
    {
        BA_CANDADO(mu_);
        const auto it = canales_.find(entrada);
        if (it == canales_.end() || !it->second.entrada) return {{"error", llenar(traducir("motor", "no existe la entrada «%1»"), {entrada})}};
        e = it->second.entrada;
    }
    return e->analizarTerminar();
}

json Motor::estado() const {
    // Al día (quien lo pide espera lo que acaba de cambiar), pero lo que toca GStreamer
    // antes del candado: ver Entrada::refrescarEstado.
    const_cast<Motor*>(this)->refrescarEntradas();
    BA_CANDADO(mu_);
    return estadoYa();
}

json Motor::estadoYa() const {
    BA_CON_CANDADO(mu_);
    json entradas = json::object();
    for (const auto& [id, c] : canales_) {
        json e = c.entrada->estado();
        const Mando& k = mandoPorOmision(id); // los de cada salida, en «salidas»
        e["global"] = c.global;
        e["entra_al_oido"] = entraAlOido(*c.entrada);
        e["en_escena"] = k.enEscena;
        e["nivel"] = k.nivel;
        e["mute"] = k.mute;
        json ps = json::array();
        for (int n = 1; n <= 6; ++n)
            if ((c.pistas & (1u << (n - 1))) != 0) ps.push_back(n);
        e["pistas"] = ps;
        entradas[id] = std::move(e);
    }
    // Cada retorno con lo que pidió y cómo anda en cada salida («anda»: el de la por omisión).
    json ret = json::object();
    for (const auto& [n, r] : retornos_) {
        json porSalida = json::object();
        for (const auto& [sid, s] : salidas_) {
            const bool anda = s.retornos && s.retornos->anda();
            porSalida[sid] = {{"anda", anda},
                              {"canal", ba::ipc::sufijoRetorno(sid == porOmision_ ? std::string() : sid, n)},
                              {"latencia_ms", anda ? static_cast<double>(s.retornos->latenciaSalidaNs()) / 1e6 : 0.0}};
        }
        ret[std::to_string(n)] = {{"modo", r.modo}, {"propia", r.propia},
                                  {"anda", porSalida[porOmision_].value("anda", false)}, {"salidas", porSalida}};
    }
    // Los buses de oído: cuánto esperan y qué entradas no llegan a tiempo (no se oyen en
    // los retornos ni en la escucha de oído: F2-01).
    json fuera = json::array();
    for (const auto& [id, c] : canales_)
        if (c.entrada->daAudio() && !entraAlOido(*c.entrada)) fuera.push_back(id);
    const json oido = {{"latencia_ms", static_cast<double>(latenciaOidoNs()) / 1e6}, {"no_entran", fuera}};
    json tarde = json::array();
    for (const auto& [id, c] : canales_)
        if (c.entrada->llegaTarde()) tarde.push_back(id);
    json esc = escucha_ ? escucha_->estado() : json::object();
    esc["modo"] = escuchaModo_;
    if (!escuchaId_.empty()) esc[escuchaModo_ == "programa" ? "salida" : "entrada"] = escuchaId_;
    if (!escuchaSalida_.empty()) esc["salida"] = escuchaSalida_;
    esc["de_oido"] = escuchaModo_ != "programa" && escuchaModo_ != "apagado";
    json medios = json::object();
    for (const auto& [id, c] : canales_)
        if (c.entrada->esMedio()) medios[id] = medioYa(id);
    // Cada salida con lo suyo; la por omisión, además, en los campos de siempre. Una parte que
    // no está (su bus no se pudo armar, el motor sin video o sin arrancar) va como objeto con
    // «anda»: false y el motivo, no null: quien lee estado() hace .value() sobre ella (con null,
    // nlohmann tira type_error.306 y el que leía se caía).
    const auto sinParte = [](const std::string& motivo) { return json{{"anda", false}, {"error", motivo}}; };
    const std::string sinArrancar = andando() ? std::string() : traducir("motor", "el motor no está andando");
    const std::string sinVideo = cfg_.video ? sinArrancar : traducir("motor", "el motor está sin video");
    json salidas = json::object();
    for (const auto& [sid, s] : salidas_) {
        json enEscena = json::array(), mandos = json::object();
        for (const auto& [id, k] : s.mandos) {
            mandos[id] = {{"nivel", k.nivel}, {"mute", k.mute}, {"en_escena", k.enEscena}};
            if (k.enEscena) enEscena.push_back(id);
        }
        json pistasS = json::object();
        for (const auto& [n, p] : s.pistas) pistasS[std::to_string(n)] = p->estado();
        salidas[sid] = {{"nombre", s.nombre},
                        {"por_omision", sid == porOmision_},
                        {"al_aire", s.alAire},
                        {"armada", s.armada},
                        {"tbar_hacia", s.programa ? s.programa->manualHacia() : std::string()},
                        {"dsk", s.dskEscenas},
                        {"cuidado", s.cuidado ? s.cuidado->foto() : json()},
                        {"en_escena", enEscena},
                        {"mandos", mandos},
                        {"programa", s.mezcla ? s.mezcla->estado() : sinParte(s.errorMezcla.empty() ? sinArrancar : s.errorMezcla)},
                        {"pistas", pistasS},
                        {"video", {{"programa", s.programa ? s.programa->estado() : sinParte(sinVideo)},
                                   {"preview", s.preview           ? s.preview->estado()
                                               : s.previewDescansa ? json{{"bus", "preview"}, {"anda", true}, {"descansa", true}, {"error", ""},
                                                                          {"escena", s.armada}, {"capas", json::array()}}
                                                                   : sinParte(sinVideo)}}}};
    }
    const json& po = salidas[porOmision_];
    return {{"andando", andando()},
            {"medios", medios},
            {"salidas", salidas},
            {"tbar_hacia", po["tbar_hacia"]},
            {"estudio",
             {{"latencia_ms", static_cast<double>(reloj_->latencia()) / 1e6},
              {"objetivo_ms", static_cast<double>(reloj_->objetivo()) / 1e6},
              {"la_marca", reloj_->laMarca()},
              {"puede_bajarse", reloj_->puedeBajarse()},
              {"baja_sola", permitirBajar_.load()},
              {"tope_ms", reloj_->topeMs()},
              {"tope_automatico", reloj_->topeAutomatico()},
              {"llegan_tarde", tarde}}},
            {"lienzo",
             {{"ancho", cfg_.lienzo.ancho},
              {"alto", cfg_.lienzo.alto},
              {"fps", static_cast<double>(cfg_.lienzo.fpsN) / std::max(1, cfg_.lienzo.fpsD)},
              // F2-17: la red eléctrica del país del sistema, si el lienzo parpadea con ella y
              // las cadencias que le van (no se cambia nada solo).
              {"red_hz", redElectricaDelSistema()},
              {"avisos", avisosDeLaRed(cfg_.lienzo, redElectricaDelSistema())},
              {"cadencias_de_la_red", [] {
                   json c = json::array();
                   for (const auto& [n, d] : cadenciasDeLaRed(redElectricaDelSistema())) c.push_back(std::to_string(n) + "/" + std::to_string(d));
                   return c;
               }()}}},
            {"programa", po["programa"]},
            // F3-09: con qué GPU va el video y si se perdió (la app rearma el motor).
            {"gpu", estadoGpu()},
            {"video",
             {{"al_aire", po["al_aire"]},
              {"armada", po["armada"]},
              {"escenas", [&]() {
                   json n = json::array();
                   for (const auto& [k, e] : escenas_) n.push_back(k);
                   return n;
               }()},
              {"programa", po["video"]["programa"]},
              {"preview", po["video"]["preview"]},
              // Las composiciones de escena que no andan, con su motivo (la app lo muestra en la
              // tarjeta del compositor o de la Mezcla de GStreamer, no solo en el registro).
              {"errores_escenas", [&]() {
                   json m = json::object();
                   for (const auto& [k, v] : vEscenas_)
                       if (v.comp && !v.comp->error().empty()) m[k] = v.comp->error();
                   return m;
               }()}}},
            {"pistas", po["pistas"]},
            {"retornos", ret},
            {"oido", oido},
            {"escucha", esc},
            {"matriz", [&]() {
                 json m = json::object();
                 for (const auto& [id, b] : matriz_) {
                     json envios = json::object();
                     for (const auto& [ent, g] : b.envios) envios[ent] = {{"izq", g.first}, {"der", g.second}};
                     m[id] = {{"productor", b.mezcla->productor()},
                              {"pico_db", b.mezcla->picoDb()},
                              {"latencia_ms", b.mezcla->latenciaSalidaNs() / 1'000'000},
                              {"envios", envios},
                              {"dispositivo", b.dispositivo},
                              {"salida", b.salida ? b.salida->estado() : json()}};
                 }
                 return m;
             }()},
            {"vistas", vistas_ ? vistas_->estado() : json::object()},
            {"procesador", topologiaCpu()},
            {"recursos", recursosYa(entradas)},
            {"entradas", entradas}};
}

// Lo que cuesta tener las entradas armadas (para medir-sala y las pruebas): un lugar vacío
// no debería tener placa ni andar, y los trabajos van en pocos hilos compartidos.
json Motor::recursosYa(const json& entradas) const {
    int placas = 0, enReposo = 0, sinGente = 0, andando = 0;
    for (const auto& [id, e] : entradas.items()) {
        if (e.value("placa_armada", false)) ++placas;
        if (e.value("en_reposo", false)) ++enReposo;
        if (e.value("sin_gente", false)) ++sinGente;
        if (e.value("anda", false) && !e.value("en_reposo", false)) ++andando;
    }
    const HilosDeTrabajo h = hilosDeTrabajo();
    const std::int64_t privada = memoria::privada();
    return {{"entradas", entradas.size()},
            {"placas_armadas", placas},
            {"en_reposo", enReposo},
            {"sin_gente", sinGente},
            {"andando", andando},
            {"hilos_trabajo", {{"vivos", h.vivos}, {"ocupados", h.ocupados}, {"maximo", h.maximo}, {"filas_esperando", h.filasEsperando}}},
            {"memoria_privada_mb", privada < 0 ? json() : json(privada / 1048576)}};
}


// ============================================================================
// La cola de órdenes (docs/planes/PLAN-MOTOR-SIN-ESPERAS.md, S3)
//
// Lo que cambia el motor y puede tardar se ENCOLA y lo corre el hilo del motor
// en su vuelta siguiente (lo despierta: no espera los 20 ms). Quien llama vuelve
// en el acto: la interfaz nunca espera un cambio de estado de GStreamer. Si la
// orden falla, el error va a alFallar (la app lo muestra) y al registro.
//
// Desde el propio hilo del motor (una orden que llama a otra) y con el motor
// parado (el arranque, antes de iniciar) se corre directo, como siempre, y
// devuelve el resultado de verdad. Quien ya tiene el candado (una orden que llama
// a otra, iniciar armando las salidas) la corre ahí mismo, sin volver a pedirlo: el
// candado es un mutex común (Candado.hpp, F3-14) y este es el único lugar donde se
// anida, a la vista.
// ============================================================================

bool Motor::enHiloDelMotor() const { return hiloId_.load() == std::this_thread::get_id(); }

std::string Motor::orden(const char* que, std::function<std::string()> f) {
    if (mu_.esMio()) return f(); // anidada: ya corre con el candado
    if (!seguir_.load() || enHiloDelMotor()) {
        BA_CANDADO(mu_);
        return f(); // directo: el resultado de verdad
    }
    {
        std::lock_guard<std::mutex> l(colaM_);
        cola_.emplace_back(que, std::move(f));
    }
    colaCv_.notify_one();
    return {};
}

void Motor::encolar(const char* que, std::function<std::string()> f) {
    {
        std::lock_guard<std::mutex> l(colaM_);
        cola_.emplace_back(que, std::move(f));
    }
    colaCv_.notify_one();
}

void Motor::alFallar(std::function<void(const std::string& que, const std::string& error)> fn) {
    std::lock_guard<std::mutex> l(colaM_);
    alFallar_ = std::move(fn);
}

void Motor::esperarCola() {
    if (!seguir_.load() || enHiloDelMotor()) return;
    if (enHiloInterfaz()) registrar(Nivel::Aviso, traducir("motor", "esperarCola desde el hilo de la interfaz: no tendría que esperar"));
    auto listo = std::make_shared<std::promise<void>>();
    std::future<void> f = listo->get_future();
    // Se suelta después de que avisan las fallas de lo anterior (despuesDeLasOrdenes).
    orden("esperarCola", [this, listo]() {
        esperanCola_.push_back(listo);
        return std::string();
    });
    f.wait();
}

Motor::DespuesDeLasOrdenes Motor::correrOrdenes() {
    DespuesDeLasOrdenes d;
    std::deque<std::pair<const char*, std::function<std::string()>>> ordenes;
    {
        std::lock_guard<std::mutex> l(colaM_);
        ordenes.swap(cola_);
    }
    if (ordenes.empty()) return d;
    for (auto& [que, f] : ordenes) {
        Tramo t(que);
        const std::string e = f();
        if (e.empty()) continue;
        registrar(Nivel::Aviso, llenar(traducir("motor", "orden %1: %2"), {que, e}));
        d.fallas.emplace_back(que, e);
    }
    d.esperan.swap(esperanCola_);
    fotoPedida_.store(true); // que la foto muestre lo que cambió
    return d;
}

void Motor::despuesDeLasOrdenes(DespuesDeLasOrdenes& d) {
    if (!d.fallas.empty()) {
        std::function<void(const std::string&, const std::string&)> fn;
        {
            std::lock_guard<std::mutex> l(colaM_);
            fn = alFallar_;
        }
        if (fn)
            for (const auto& [que, e] : d.fallas) fn(que, e);
    }
    for (auto& p : d.esperan) p->set_value();
}

// --- Lo que llama la interfaz: se encola ---------------------------------------

std::string Motor::crearSalida(const std::string& id, const std::string& nombre) {
    return orden("crearSalida", [=, this]() { return crearSalidaYa(id, nombre); });
}
std::string Motor::pistasAlEmisor(const std::string& salida, const std::set<int>& pistas) {
    return orden("pistasAlEmisor", [=, this]() { return pistasAlEmisorYa(salida, pistas); });
}
std::string Motor::borrarSalida(const std::string& id) {
    return orden("borrarSalida", [=, this]() { return borrarSalidaYa(id); });
}

std::string Motor::agregarEntrada(const std::string& id, const json& ajustes, const json& opciones) {
    return orden("agregarEntrada", [=, this]() { return agregarEntradaYa(id, ajustes, opciones); });
}
std::string Motor::actualizarEntrada(const std::string& id, const json& ajustes) {
    return orden("actualizarEntrada", [=, this]() { return actualizarEntradaYa(id, ajustes); });
}
std::string Motor::quitarEntrada(const std::string& id) {
    return orden("quitarEntrada", [=, this]() { return quitarEntradaYa(id); });
}
std::string Motor::propiedadEntrada(const std::string& id, const std::string& elemento, const std::string& prop,
                                    const std::string& valor) {
    return orden("propiedadEntrada", [=, this]() { return propiedadEntradaYa(id, elemento, prop, valor); });
}
std::string Motor::controlEntrada(const std::string& id, const json& campos) {
    return orden("controlEntrada", [=, this]() { return controlEntradaYa(id, campos); });
}
std::string Motor::ponerNivel(const std::string& id, double lineal, const std::string& salida) {
    return orden("ponerNivel", [=, this]() { return ponerNivelYa(id, lineal, salida); });
}
std::string Motor::ponerMute(const std::string& id, bool mute, const std::string& salida) {
    return orden("ponerMute", [=, this]() { return ponerMuteYa(id, mute, salida); });
}
std::string Motor::ponerPistas(const std::string& id, const std::vector<int>& pistas) {
    return orden("ponerPistas", [=, this]() { return ponerPistasYa(id, pistas); });
}
void Motor::escenaAlAire(const std::vector<std::string>& ids, int fundidoMs, const std::string& salida) {
    orden("escenaAlAire", [=, this]() {
        escenaAlAireYa(ids, fundidoMs, salida);
        return std::string();
    });
}
std::string Motor::controlMedio(const std::string& id, const std::string& accion, std::int64_t ms) {
    return orden("controlMedio", [=, this]() { return controlMedioYa(id, accion, ms); });
}
std::string Motor::definirEscena(const json& escena) {
    return orden("definirEscena", [=, this]() { return definirEscenaYa(escena); });
}
std::string Motor::quitarEscena(const std::string& nombre) {
    return orden("quitarEscena", [=, this]() { return quitarEscenaYa(nombre); });
}
std::string Motor::armar(const std::string& nombre, const std::string& salida) {
    return orden("armar", [=, this]() { return armarYa(nombre, salida); });
}
std::string Motor::take(const std::string& transicion, int ms, const std::string& salida) {
    return orden("take", [=, this]() { return takeYa(transicion, ms, salida); });
}
std::string Motor::alAire(const std::string& nombre, const std::string& transicion, int ms, const std::string& salida) {
    return orden("alAire", [=, this]() { return alAireYa(nombre, transicion, ms, salida); });
}
std::string Motor::dsk(const json& capas, int fundidoMs, const std::string& salida) {
    return orden("dsk", [=, this]() { return dskYa(capas, fundidoMs, salida); });
}
bool Motor::tbar(const std::string& nombre, double t, bool soltar, std::string* error, const std::string& salida) {
    // Lo que va a pasar se sabe sin esperar (Composicion::manual): termina con
    // t >= 1 o al soltar, y queda la nueva si se soltó pasada la mitad.
    const std::string e = orden("tbar", [=, this]() {
        std::string err;
        tbarYa(nombre, t, soltar, &err, salida);
        return err;
    });
    if (error != nullptr) *error = e;
    pedirFoto();
    return e.empty() && (t >= 1.0 || (soltar && t >= 0.5));
}
std::string Motor::usarEscena(const std::string& nombre, bool mini) {
    orden("usarEscena", [=, this]() {
        return usarEscenaYa(nombre, mini).empty() ? llenar(traducir("motor", "no hay una escena «%1»"), {nombre}) : std::string();
    });
    return (mini ? "video:mini:" : "video:escena:") + nombre; // Composicion::productor
}
void Motor::soltarEscena(const std::string& nombre, bool mini) {
    orden("soltarEscena", [=, this]() {
        soltarEscenaYa(nombre, mini);
        return std::string();
    });
}
std::string Motor::retorno(int n, const std::string& modo, const std::string& propia) {
    return orden("retorno", [=, this]() { return retornoYa(n, modo, propia); });
}
std::string Motor::escuchar(const std::string& modo, const std::string& id, const std::string& salida) {
    return orden("escuchar", [=, this]() { return escucharYa(modo, id, salida); });
}
std::string Motor::ponerEscucha(const std::string& id, bool on) {
    return orden("ponerEscucha", [=, this]() { return ponerEscuchaYa(id, on); });
}
void Motor::escuchaDispositivo(const std::string& id) {
    orden("escuchaDispositivo", [=, this]() {
        escuchaDispositivoYa(id);
        return std::string();
    });
}
std::string Motor::matrizBus(const std::string& id, const std::vector<EnvioMatriz>& envios, const std::string& dispositivo,
                             const std::string& salida) {
    return orden("matrizBus", [=, this]() { return matrizBusYa(id, envios, dispositivo, salida); });
}
std::string Motor::quitarMatrizBus(const std::string& id) {
    return orden("quitarMatrizBus", [=, this]() { return quitarMatrizBusYa(id); });
}

std::string Motor::matrizBusYa(const std::string& id, const std::vector<EnvioMatriz>& envios, const std::string& dispositivo,
                               const std::string& salida) {
    BA_CON_CANDADO(mu_);
    if (id.empty()) return traducir("motor", "un bus de la Matriz sin id");
    BusMatriz& b = matriz_[id];
    if (!b.mezcla) {
        // Un bus de OÍDO (como los retornos): lo que pasa por la Matriz se oye ya, no espera
        // al video del programa.
        Mezcla::Opciones op;
        op.medidores = false;
        op.latenciaFijaNs = latenciaOidoNs();
        op.panorama = true;
        b.mezcla = std::make_unique<Mezcla>(*reloj_, "matriz-" + id, op);
        if (!b.mezcla->anda()) {
            const std::string e = b.mezcla->error();
            matriz_.erase(id);
            return e;
        }
    }
    // Solo lo que cambió: una rama que se agrega o se va no corta a las demás.
    std::map<std::string, std::pair<double, double>> nuevos;
    for (const auto& e : envios) nuevos[e.entrada] = {e.izq, e.der};
    for (const auto& [ent, g] : b.envios)
        if (nuevos.count(ent) == 0) b.mezcla->quitar(ent);
    for (const auto& [ent, g] : nuevos) {
        const auto it = b.envios.find(ent);
        if (it == b.envios.end()) {
            b.mezcla->agregar(ent);
            // El mute de la entrada (el de la salida que sigue el bus) vale también acá.
            b.mezcla->ponerMute(ent, mandoEn(salida, ent).mute);
        }
        if (it == b.envios.end() || it->second != g) b.mezcla->ponerCanales(ent, g.first, g.second);
    }
    b.envios = std::move(nuevos);
    if (b.deSalida != salida) {
        b.deSalida = salida;
        for (const auto& [ent, g] : b.envios) b.mezcla->ponerMute(ent, mandoEn(salida, ent).mute);
    }
    if (dispositivo.empty()) {
        // Sin placa (una entrada virtual, o una salida sin dispositivo): solo el productor.
        if (b.salida) {
            std::shared_ptr<Escucha> vieja(std::move(b.salida));
            desarmarAparte([vieja]() mutable { vieja.reset(); }); // soltar la placa puede tardar
        }
        b.dispositivo.clear();
        return {};
    }
    if (!b.salida) {
        // Como la escucha: su id estable, la del sistema si no está (y vuelve con el Vigía),
        // se rearma si el sink se cae, sus buffers explícitos (BuffersAudio).
        // Sin respaldo: con la placa ausente, muda hasta que vuelva (no a los parlantes).
        b.salida = std::make_unique<Escucha>(*reloj_, cfg_.sinkEscucha);
        b.salida->sinRespaldo(true);
        b.salida->ponerDispositivo(dispositivo == "default" ? std::string() : dispositivo);
        b.salida->escuchar(b.mezcla->productor(), b.mezcla->latenciaSalidaNs(), Escucha::Margen::Oido);
    } else if (dispositivo != b.dispositivo) {
        b.salida->ponerDispositivo(dispositivo == "default" ? std::string() : dispositivo);
    }
    b.dispositivo = dispositivo;
    return {};
}

void Motor::remutarMatriz(const std::string& salida) {
    for (auto& [bid, b] : matriz_)
        if (salida.empty() || b.deSalida == salida)
            for (const auto& [ent, g] : b.envios) b.mezcla->ponerMute(ent, mandoEn(b.deSalida, ent).mute);
}

std::string Motor::quitarMatrizBusYa(const std::string& id) {
    BA_CON_CANDADO(mu_);
    auto it = matriz_.find(id);
    if (it == matriz_.end()) return {};
    if (it->second.salida) {
        std::shared_ptr<Escucha> vieja(std::move(it->second.salida));
        desarmarAparte([vieja]() mutable { vieja.reset(); });
    }
    matriz_.erase(it);
    return {};
}

void Motor::ponerLugares(const std::map<std::string, bool>& canales) {
    orden("ponerLugares", [=, this]() {
        BA_CON_CANDADO(mu_);
        lugares_ = canales;
        for (auto& [id, c] : canales_) aplicarLugar(*c.entrada);
        revisarCompactar();
        return std::string();
    });
}

// LA MEMORIA QUE NO VOLVÍA (Memoria.hpp): cuando la sala se vacía bastante (quedan la mitad o
// menos de los que llegó a haber, y se fueron al menos kMinIdos), a los 15 s se le pide al
// sistema que recupere lo libre del montón, fuera del motor, y se anota cuánto bajó. Una
// vez por vaciada: la cuenta vuelve a empezar desde los que quedan.
void Motor::revisarCompactar() {
    constexpr int kMinIdos = 10;
    int conGente = 0;
    for (const auto& [canal, hay] : lugares_)
        if (hay) ++conGente;
    conGenteMax_ = std::max(conGenteMax_, conGente);
    if (conGenteMax_ - conGente >= kMinIdos && conGente * 2 <= conGenteMax_) {
        compactarEnUs_ = g_get_monotonic_time() + 15'000'000;
        conGenteMax_ = conGente;
    }
}

void Motor::compactarSiToca() {
    if (compactarEnUs_ == 0 || g_get_monotonic_time() < compactarEnUs_) return;
    compactarEnUs_ = 0;
    static auto* fila = new FilaDeTrabajo; // vive lo que el proceso (como sus hilos)
    if (fila->pendientes() > 0) return;
    fila->encargar([]() {
        const memoria::Compactada c = memoria::compactar();
        const auto mb = [](std::int64_t b) { return b < 0 ? std::string("?") : std::to_string(b / 1048576); };
        registrar(Nivel::Info, llenar(traducir("motor", "memoria: se fue gente, se devolvió lo libre del montón: %1 → %2 MB privados (%3 ms)"),
                                      {mb(c.antes), mb(c.despues), std::to_string(c.us / 1000)}));
    });
}

void Motor::aplicarLugar(Entrada& e) const {
    const std::string canal = e.canalAnillo();
    const auto it = canal.empty() ? lugares_.end() : lugares_.find(canal);
    e.ponerSinGente(it != lugares_.end() && !it->second);
}

void Motor::escuchaNivel(double lineal) {
    orden("escuchaNivel", [=, this]() {
        escuchaNivelYa(lineal);
        return std::string();
    });
}
void Motor::oyenCallado(const std::set<int>& invitados) {
    orden("oyenCallado", [=, this]() {
        oyenCalladoYa(invitados);
        return std::string();
    });
}

void Motor::masterVolumen(double lineal, int ms, const std::string& salida) {
    orden("masterVolumen", [=, this]() {
        masterVolumenYa(lineal, ms, salida);
        return std::string();
    });
}
bool Motor::ponerLimitador(bool activo, double techoDb, const std::string& salida) {
    return orden("ponerLimitador", [=, this]() {
               return ponerLimitadorYa(activo, techoDb, salida) ? std::string() : traducir("motor", "no se pudo poner el limitador");
           }).empty();
}
std::string Motor::ponerLoudness(bool agc, double objetivoLufs, double techoDb, const std::string& salida) {
    return orden("ponerLoudness", [=, this]() { return ponerLoudnessYa(agc, objetivoLufs, techoDb, salida); });
}
std::string Motor::cuidar(const std::string& salida, const json& ajustes) {
    return orden("cuidar", [=, this]() { return cuidarYa(salida, ajustes); });
}
std::string Motor::multiview(bool activo, int ancho, int alto) {
    return orden("multiview", [=, this]() { return multiviewYa(activo, ancho, alto); });
}
std::string Motor::verPedir(const std::string& clave, int ancho, int alto, const std::string& formato) {
    return orden("verPedir", [=, this]() { return verPedirYa(clave, ancho, alto, formato); });
}
void Motor::verSoltar(const std::string& clave) {
    orden("verSoltar", [=, this]() {
        verSoltarYa(clave);
        return std::string();
    });
}
} // namespace ba::motor
