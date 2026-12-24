// ============================================================================
// src/motor/Vistas.cpp — ver Vistas.hpp
// ============================================================================
#include "Vistas.hpp"
#include "TimbreVistas.hpp"
#include "GpuPerdida.hpp"

#include <cstdlib>

#include "Piezas.hpp"
#include "Reloj.hpp"
#include "TrazaPad.hpp"
#include "i18n/I18nTexto.hpp"
#include "ipc/HealthBlock.hpp"
#include "ipc/HoraQpc.hpp"

#include <gst/app/gstappsink.h>
#include <gst/video/video.h>

#include <algorithm>
#include <cstring>

namespace ba::motor {

using json = nlohmann::json;

namespace {
constexpr std::int64_t kMargenNs = 40 * GST_MSECOND;
struct Llamada {
    void* vistas;
    std::string clave;
};
} // namespace

Vistas::Vistas(Reloj& reloj, Resolver resolver) : reloj_(reloj), resolver_(std::move(resolver)) {}

Vistas::~Vistas() {
    std::lock_guard<std::mutex> l(mu_);
    desarmador_ = nullptr; // al morir, acá: el motor ya esperó sus desarmes
    for (auto& [k, u] : vistas_) {
        desarmar(*u);
        delete u;
    }
    vistas_.clear();
}

struct Pixeles::Mapa {
    GstBuffer* buffer = nullptr;
    GstMapInfo info{};
    ~Mapa() {
        if (buffer == nullptr) return;
        gst_buffer_unmap(buffer, &info);
        gst_buffer_unref(buffer);
    }
};

Pixeles::Pixeles(GstBuffer* b, std::size_t desde, std::size_t bytes) {
    if (b == nullptr) return;
    auto m = std::make_shared<Mapa>();
    m->buffer = gst_buffer_ref(b);
    if (!gst_buffer_map(m->buffer, &m->info, GST_MAP_READ)) {
        gst_buffer_unref(m->buffer);
        m->buffer = nullptr;
        return;
    }
    if (desde >= m->info.size) return;
    datos_ = m->info.data + desde;
    bytes_ = bytes == 0 ? m->info.size - desde : std::min(bytes, m->info.size - desde);
    mapa_ = std::move(m);
}

namespace {
/// La hora de lo que muestra el buffer `b` de `sink`, en el reloj de los sellos (F2-11):
/// su hora de ejecución más la base del pipeline (el reloj del estudio, el mismo para
/// todos: Reloj::adoptar), pasada a QPC. 0 si no se sabe.
std::uint64_t contenidoQpc(GstElement* sink, GstSample* s, GstBuffer* b) {
    const GstSegment* seg = gst_sample_get_segment(s);
    if (seg == nullptr || !GST_BUFFER_PTS_IS_VALID(b)) return 0;
    const GstClockTime rt = gst_segment_to_running_time(seg, GST_FORMAT_TIME, GST_BUFFER_PTS(b));
    if (!GST_CLOCK_TIME_IS_VALID(rt)) return 0;
    GstClock* reloj = gst_element_get_clock(sink);
    if (reloj == nullptr) return 0;
    const std::uint64_t q = ba::ipc::HealthBlock::nowQpc();
    const GstClockTime ahora = gst_clock_get_time(reloj);
    gst_object_unref(reloj);
    return ba::ipc::qpcDeOtroReloj(gst_element_get_base_time(sink) + rt, ahora, q);
}
} // namespace

GstFlowReturn Vistas::alCuadro(GstElement* sink, gpointer d) {
    auto* ll = static_cast<Llamada*>(d);
    auto* self = static_cast<Vistas*>(ll->vistas);
    BA_SONDA(const std::int64_t llegoUs = ba::diag::TrazaCuadros::ahoraUs();)
    GstSample* s = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (s == nullptr) return GST_FLOW_OK;
    GstVideoInfo info;
    GstBuffer* b = gst_sample_get_buffer(s);
    if (b != nullptr && gst_video_info_from_caps(&info, gst_sample_get_caps(s))) {
        // El cuadro: el buffer mismo (una referencia, sin copiar). Con la meta de video,
        // su stride y su comienzo; si no, los de las caps.
        Cuadro c;
        c.ancho = GST_VIDEO_INFO_WIDTH(&info);
        c.alto = GST_VIDEO_INFO_HEIGHT(&info);
        std::size_t desde = GST_VIDEO_INFO_PLANE_OFFSET(&info, 0);
        c.stride = GST_VIDEO_INFO_PLANE_STRIDE(&info, 0);
        c.nv12 = GST_VIDEO_INFO_FORMAT(&info) == GST_VIDEO_FORMAT_NV12;
        std::size_t uv = GST_VIDEO_INFO_PLANE_OFFSET(&info, 1);
        c.strideUv = c.nv12 ? GST_VIDEO_INFO_PLANE_STRIDE(&info, 1) : 0;
        if (const GstVideoMeta* vm = gst_buffer_get_video_meta(b)) {
            desde = vm->offset[0];
            c.stride = vm->stride[0];
            if (c.nv12) {
                uv = vm->offset[1];
                c.strideUv = vm->stride[1];
            }
        }
        // NV12: los dos planos (el UV, alto/2 filas, después del Y).
        c.desdeUv = c.nv12 && uv > desde ? uv - desde : 0;
        const std::size_t bytes = c.nv12 ? c.desdeUv + static_cast<std::size_t>(c.strideUv) * static_cast<std::size_t>((c.alto + 1) / 2)
                                         : static_cast<std::size_t>(c.stride) * c.alto;
        c.bgra = Pixeles(b, desde, bytes);
        if (c.nv12 && (c.desdeUv == 0 || c.bgra.size() < bytes)) c.bgra = Pixeles(); // planos que no son los esperados
        c.contenidoQpc = contenidoQpc(sink, s, b);
        std::function<void(const Cuadro&)> aviso;
        bool leida = false; // alguien la lee con `ultimo` (la interfaz): se le toca el timbre
        if (!c.bgra.empty()) {
            std::lock_guard<std::mutex> l(self->mu_);
            auto it = self->vistas_.find(ll->clave);
            if (it != self->vistas_.end()) {
                c.serie = ++self->serie_;
                // SONDA: el número de este cuadro en esta vista y su paso por el tramo «sale».
                BA_SONDA(Una& un = *it->second; c.numero = ++un.numero;
                         if (!un.trSale) un.trSale = ba::diag::traza("vista:" + ll->clave + ":sale");
                         un.trSale->anotar(llegoUs, static_cast<std::int64_t>(c.contenidoQpc / 1000), static_cast<std::int64_t>(c.numero));)
                it->second->cuadro = c; // el anterior se suelta acá (o cuando lo suelte quien lo tenga)
                aviso = it->second->aviso;
                leida = g_get_monotonic_time() - it->second->leidoUs < 500'000;
                static const bool medir = [] {
                    const char* v = std::getenv("BA_MEDIR_VISTAS");
                    return v != nullptr && std::string(v) == "1";
                }();
                if (medir) {
                    Una& u = *it->second;
                    const std::int64_t ahora = g_get_monotonic_time();
                    if (u.medirDesde == 0) u.medirDesde = ahora;
                    if (u.ultimoUs != 0) u.huecoMaxUs = std::max(u.huecoMaxUs, ahora - u.ultimoUs);
                    u.ultimoUs = ahora;
                    ++u.medidos;
                    if (ahora - u.medirDesde >= 2'000'000) {
                        const double cps = u.medidos * 1e6 / static_cast<double>(ahora - u.medirDesde);
                        registrar(Nivel::Info,
                                  ba::i18n::llenar(ba::i18n::traducir("motor", "vista %1: %2 cuadros/s, hueco máx %3 ms"),
                                                   {ll->clave, std::to_string(static_cast<int>(cps + 0.5)),
                                                    std::to_string(u.huecoMaxUs / 1000)}));
                        u.medirDesde = ahora;
                        u.medidos = 0;
                        u.huecoMaxUs = 0;
                    }
                }
            }
        }
        if (aviso) aviso(c); // fuera del candado, con los mismos bytes
        if (leida) tocarTimbreVistas(); // la interfaz lo toma ya, no en su próxima vuelta (TimbreVistas.hpp)
    }
    gst_sample_unref(s);
    return GST_FLOW_OK;
}

namespace {
// «<qué>@<canal>»: el canal lo pone la app (sin «@»); el nombre de la entrada o escena sí puede tenerlo.
std::string base(const std::string& clave) {
    const auto a = clave.rfind('@');
    return a == std::string::npos ? clave : clave.substr(0, a);
}
} // namespace

std::set<std::string> Vistas::entradasEnUso() const {
    std::lock_guard<std::mutex> l(mu_);
    std::set<std::string> out;
    for (const auto& [clave, u] : vistas_) {
        if (u->dormida) continue;
        const std::string b = base(clave);
        if (b.rfind("entrada:", 0) == 0) out.insert(b.substr(8));
        else if (b.rfind("entrada-entera:", 0) == 0) out.insert(b.substr(15));
    }
    return out;
}

std::set<std::string> Vistas::productoresEnUso() const {
    std::lock_guard<std::mutex> l(mu_);
    std::set<std::string> out;
    for (const auto& [clave, u] : vistas_)
        if (!u->productor.empty() && !u->dormida) out.insert(u->productor);
    return out;
}

void Vistas::avisar(const std::string& clave, std::function<void(const Cuadro&)> fn) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = vistas_.find(clave);
    if (it != vistas_.end()) it->second->aviso = std::move(fn);
}

void Vistas::armar(const std::string& clave, Una& u) {
    desarmar(u);
    u.dormida = false;
    u.armadaUs = g_get_monotonic_time();
    u.productor = resolver_(base(clave), &u.latencia);
    if (u.productor.empty()) return;
    // En la toma entera se apunta (el recuadro del PTZ se ubica por fracciones de la imagen): sin bandas.
    const bool apunta = base(clave).rfind("entrada-entera:", 0) == 0;
    const std::string d = "intersrc name=entra producer-name=" + entreComillas(u.productor) +
                          " max-buffers=2 max-time=0 ! " +
                          aSistemaEscalado(u.formato, u.ancho, u.alto, apunta) + " ! appsink name=s max-buffers=1 drop=true sync=false";
    GstElement* p = gst_parse_launch(d.c_str(), nullptr);
    if (p == nullptr) return;
    GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s");
    g_object_set(s, "emit-signals", TRUE, nullptr);
    g_signal_connect_data(s, "new-sample", G_CALLBACK(&Vistas::alCuadro), new Llamada{this, clave},
                          [](gpointer d, GClosure*) { delete static_cast<Llamada*>(d); }, static_cast<GConnectFlags>(0));
    gst_object_unref(s);
    // SONDA: lo que entra a la vista (antes de achicarla en la GPU), con su hora.
    BA_SONDA(if (GstElement* en = gst_bin_get_by_name(GST_BIN(p), "entra")) {
        if (GstPad* pad = gst_element_get_static_pad(en, "src")) {
            trazarPad(pad, "vista:" + clave + ":entra");
            gst_object_unref(pad);
        }
        gst_object_unref(en);
    })
    // BA_MEDIR_VISTAS=1: lo que ENTRA a la vista (para separar «no llega» de «no da abasto»).
    if (const char* m = std::getenv("BA_MEDIR_VISTAS"); m != nullptr && std::string(m) == "1")
        if (GstElement* en = gst_bin_get_by_name(GST_BIN(p), "entra")) {
            struct Cuenta {
                std::string clave;
                std::int64_t desde = 0;
                int n = 0;
            };
            GstPad* pad = gst_element_get_static_pad(en, "src");
            gst_pad_add_probe(
                pad, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad*, GstPadProbeInfo*, gpointer d) -> GstPadProbeReturn {
                    auto* c = static_cast<Cuenta*>(d);
                    const std::int64_t ahora = g_get_monotonic_time();
                    if (c->desde == 0) c->desde = ahora;
                    ++c->n;
                    if (ahora - c->desde >= 2'000'000) {
                        registrar(Nivel::Info,
                                  ba::i18n::llenar(ba::i18n::traducir("motor", "entra a vista %1: %2 cuadros/s"),
                                                   {c->clave, std::to_string(static_cast<int>(c->n * 1e6 / (ahora - c->desde) + 0.5))}));
                        c->desde = ahora;
                        c->n = 0;
                    }
                    return GST_PAD_PROBE_OK;
                },
                new Cuenta{clave}, [](gpointer d) { delete static_cast<Cuenta*>(d); });
            gst_object_unref(pad);
            gst_object_unref(en);
        }
    reloj_.adoptar(p);
    gst_pipeline_set_latency(GST_PIPELINE(p), static_cast<GstClockTime>(u.latencia + kMargenNs));
    gst_element_set_state(p, GST_STATE_PLAYING);
    u.pipeline = p;
}

void Vistas::ponerDesarmador(std::function<void(std::function<void()>)> d) {
    std::lock_guard<std::mutex> l(mu_);
    desarmador_ = std::move(d);
}

void Vistas::desarmar(Una& u) {
    if (u.pipeline == nullptr) return;
    GstElement* p = u.pipeline;
    u.pipeline = nullptr;
    // El último cuadro es un buffer de ese pipeline (en GL, memoria de la placa que se
    // suelta en el hilo de GL): se va con él, no acá con el candado tomado. La serie queda
    // (nadie lo vuelve a pedir como nuevo).
    Pixeles ultimo = std::move(u.cuadro.bgra);
    u.cuadro.bgra = Pixeles();
    if (desarmador_) {
        // Que no avise más (su Llamada busca la clave: ya puede ser otra vista).
        if (GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s")) {
            g_object_set(s, "emit-signals", FALSE, nullptr);
            gst_object_unref(s);
        }
        desarmador_([p, ultimo = std::move(ultimo)]() mutable {
            gst_element_set_state(p, GST_STATE_NULL);
            ultimo = Pixeles();
            gst_object_unref(p);
        });
        return;
    }
    // Sin el lock: el callback del cuadro lo toma (set_state espera a que termine).
    mu_.unlock();
    gst_element_set_state(p, GST_STATE_NULL);
    ultimo = Pixeles();
    mu_.lock();
    gst_object_unref(p);
}

std::string Vistas::pedir(const std::string& clave, int ancho, int alto, const std::string& formato) {
    std::lock_guard<std::mutex> l(mu_);
    Una*& u = vistas_[clave];
    if (u == nullptr) u = new Una();
    ++u->pedidos;
    ancho = std::clamp(ancho, 16, 3840) & ~1;
    alto = std::clamp(alto, 16, 2160) & ~1;
    if (u->pipeline == nullptr || u->ancho != ancho || u->alto != alto || u->formato != formato) {
        u->ancho = ancho;
        u->alto = alto;
        u->formato = formato;
        armar(clave, *u);
    }
    return u->pipeline != nullptr ? std::string()
                                  : ba::i18n::llenar(ba::i18n::traducir("motor", "no hay nada para ver en «%1»"), {clave});
}

void Vistas::soltar(const std::string& clave) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = vistas_.find(clave);
    if (it == vistas_.end()) return;
    if (--it->second->pedidos > 0) return;
    Una* u = it->second;
    desarmar(*u);
    vistas_.erase(clave);
    delete u;
}

bool Vistas::ultimo(const std::string& clave, Cuadro& out, std::uint64_t& serie) const {
    std::lock_guard<std::mutex> l(mu_);
    auto it = vistas_.find(clave);
    if (it == vistas_.end()) return false;
    it->second->leidoUs = g_get_monotonic_time(); // alguien la mira (aunque no haya uno nuevo)
    if (it->second->cuadro.serie <= serie || it->second->cuadro.bgra.empty()) return false; // dormida: sin bytes
    out = it->second->cuadro;
    serie = out.serie;
    return true;
}

void Vistas::soltarSinMirar(bool on, std::int64_t sinMirarUs) {
    std::lock_guard<std::mutex> l(mu_);
    sinMirar_ = on;
    sinMirarUs_ = std::max<std::int64_t>(0, sinMirarUs);
}

bool Vistas::tic() {
    std::lock_guard<std::mutex> l(mu_);
    bool cambio = false;
    const std::int64_t ahora = g_get_monotonic_time();
    for (auto& [clave, u] : vistas_) {
        // Las que nadie mira: dormida hasta que alguien la lea (o se apague el ahorro).
        if (u->dormida) {
            if (!sinMirar_ || ahora - u->leidoUs < sinMirarUs_) {
                armar(clave, *u);
                cambio = true;
            }
            continue;
        }
        if (sinMirar_ && u->pipeline != nullptr && !u->aviso && ahora - std::max(u->leidoUs, u->armadaUs) >= sinMirarUs_) {
            desarmar(*u);
            u->dormida = true;
            cambio = true;
            continue;
        }
        // Lo que mira cambió de latencia, o todavía no existía (se pidió antes de armarse).
        std::int64_t lat = 0;
        const std::string prod = resolver_(base(clave), &lat);
        // (o lo que mira pasó a ser otro productor: la toma entera aparece o se va con el filtro PTZ)
        if ((u->pipeline == nullptr && !prod.empty()) || (u->pipeline != nullptr && !prod.empty() && prod != u->productor)) {
            armar(clave, *u);
            continue;
        }
        if (u->pipeline != nullptr && (lat > u->latencia + static_cast<std::int64_t>(5 * GST_MSECOND) ||
                                       lat < u->latencia - static_cast<std::int64_t>(60 * GST_MSECOND))) {
            u->latencia = lat;
            gst_pipeline_set_latency(GST_PIPELINE(u->pipeline), static_cast<GstClockTime>(lat + kMargenNs));
            recalcularLatenciaAparte(u->pipeline);
        }
        if (u->pipeline != nullptr) {
            GstBus* bus = gst_element_get_bus(u->pipeline);
            while (GstMessage* m = gst_bus_pop(bus)) {
                revisarErrorDeGpu(m); // la bajada de la GPU también avisa si se perdió (F3-09)
                gst_message_unref(m);
            }
            gst_object_unref(bus);
        }
    }
    return cambio;
}

json Vistas::estado() const {
    std::lock_guard<std::mutex> l(mu_);
    json o = json::object();
    for (const auto& [k, u] : vistas_)
        o[k] = {{"pedidos", u->pedidos}, {"ancho", u->ancho}, {"alto", u->alto}, {"anda", u->pipeline != nullptr},
                {"serie", u->cuadro.serie}, {"dormida", u->dormida}};
    return o;
}

} // namespace ba::motor
