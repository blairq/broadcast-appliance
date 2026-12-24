// ============================================================================
// src/motor/RetardoSalida.cpp — ver RetardoSalida.hpp
// ============================================================================
#include "RetardoSalida.hpp"

#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Retardo.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace ba::motor {

namespace {
struct SoltarMuestra {
    void operator()(GstSample* s) const { gst_sample_unref(s); }
};
/// Compartida: un cuadro del tramo que se repite está varias veces en la cola.
using Muestra = std::shared_ptr<GstSample>;

/// La hora del estudio de una marca del cuadro (el segmento puede no empezar en 0: x264enc).
std::optional<std::int64_t> horaDe(const GstSegment* seg, GstClockTime t) {
    if (!GST_CLOCK_TIME_IS_VALID(t)) return std::nullopt;
    if (seg == nullptr || seg->format != GST_FORMAT_TIME) return static_cast<std::int64_t>(t);
    guint64 r = 0;
    const int signo = gst_segment_to_running_time_full(seg, GST_FORMAT_TIME, t, &r);
    if (signo == 0) return std::nullopt;
    return signo > 0 ? static_cast<std::int64_t>(r) : -static_cast<std::int64_t>(r);
}
} // namespace

struct RetardoSalida::Interno {
    Reloj& reloj;
    Config cfg;
    mutable std::mutex mu; ///< lo de abajo hasta `hilo`
    std::condition_variable cv;
    Retardo<Muestra> r;
    std::optional<std::int64_t> claveEn; ///< cuándo pedirle un cuadro clave al codificador
    bool seguir = false, tapado = false;
    std::thread hilo;
    std::mutex armadoMu; ///< el pipeline (iniciar, tic)
    GstElement* pipeline = nullptr;
    GstElement *salV = nullptr, *salA = nullptr;
    std::int64_t reintentoNs = 0;

    Interno(Reloj& re, Config c) : reloj(re), cfg(std::move(c)), r(cfg.retardoNs, !cfg.video.empty()) {}

    std::int64_t ahora() const { return static_cast<std::int64_t>(reloj.ahora()); }

    static GstFlowReturn alEntrar(GstAppSink* sink, gpointer d) {
        auto* yo = static_cast<Interno*>(d);
        GstSample* s = gst_app_sink_pull_sample(sink);
        if (s == nullptr) return GST_FLOW_OK; // EOS o parando
        const Muestra m(s, SoltarMuestra{});
        GstBuffer* b = gst_sample_get_buffer(s);
        if (b == nullptr) return GST_FLOW_OK;
        const GstSegment* seg = gst_sample_get_segment(s);
        // El orden es el de decodificar: con cuadros B, la hora de mostrar va y viene.
        auto ts = horaDe(seg, GST_BUFFER_DTS(b));
        if (!ts) ts = horaDe(seg, GST_BUFFER_PTS(b));
        if (!ts) return GST_FLOW_OK;
        Retardo<Muestra>::Cuadro c;
        c.dato = m;
        c.video = g_object_get_data(G_OBJECT(sink), "ba-video") != nullptr;
        c.clave = !GST_BUFFER_FLAG_IS_SET(b, GST_BUFFER_FLAG_DELTA_UNIT);
        c.ts = *ts;
        c.dur = GST_BUFFER_DURATION_IS_VALID(b) ? static_cast<std::int64_t>(GST_BUFFER_DURATION(b)) : 0;
        c.llego = yo->ahora();
        {
            std::lock_guard<std::mutex> l(yo->mu);
            yo->r.entra(std::move(c));
        }
        yo->cv.notify_one();
        return GST_FLOW_OK;
    }

    /// El cuadro con su hora nueva, a su salida (los bytes no se copian).
    void mandar(const Retardo<Muestra>::Sale& s) const {
        GstElement* sal = s.cuadro.video ? salV : salA;
        if (sal == nullptr) return;
        GstSample* m = s.cuadro.dato.get();
        const GstSegment* seg = gst_sample_get_segment(m);
        GstBuffer* b = gst_buffer_copy(gst_sample_get_buffer(m));
        const auto corrida = [&](GstClockTime t) {
            const auto h = horaDe(seg, t);
            return h && *h + s.corre >= 0 ? static_cast<GstClockTime>(*h + s.corre) : GST_CLOCK_TIME_NONE;
        };
        GST_BUFFER_PTS(b) = corrida(GST_BUFFER_PTS(b));
        GST_BUFFER_DTS(b) = corrida(GST_BUFFER_DTS(b));
        GstSample* nueva = gst_sample_new(b, gst_sample_get_caps(m), nullptr, nullptr);
        gst_buffer_unref(b);
        gst_app_src_push_sample(GST_APP_SRC(sal), nueva); // no toma la referencia
        gst_sample_unref(nueva);
    }

    void bucle() {
        std::unique_lock<std::mutex> l(mu);
        while (seguir) {
            const std::int64_t t = ahora();
            if (claveEn && *claveEn <= t) {
                claveEn.reset();
                l.unlock();
                if (cfg.pedirClave) cfg.pedirClave();
                l.lock();
                continue;
            }
            const auto salen = r.toca(t);
            if (!salen.empty()) {
                l.unlock();
                for (const auto& s : salen) mandar(s);
                l.lock();
                continue;
            }
            std::int64_t espera = 200'000'000;
            if (const auto p = r.proximo()) espera = std::min(espera, *p - t);
            if (claveEn) espera = std::min(espera, *claveEn - t);
            cv.wait_for(l, std::chrono::nanoseconds(std::max<std::int64_t>(espera, 500'000)));
        }
    }

    std::string armar() {
        const std::string sinCola = " max-size-time=2000000000 max-size-buffers=0 max-size-bytes=0 ! ";
        std::string d;
        const auto carril = [&](const std::string& de, const char* n, const std::string& a) {
            d += "intersrc producer-name=" + entreComillas(de) + " ! queue" + sinCola + "appsink name=e" + n +
                 " sync=false async=false max-buffers=0 appsrc name=s" + n +
                 " format=time is-live=true max-bytes=0 ! intersink producer-name=" + entreComillas(a) +
                 " sync=false event-types=\"<>\" ";
        };
        if (!cfg.video.empty()) carril(cfg.video, "v", cfg.nombre + ".v");
        if (!cfg.audio.empty()) carril(cfg.audio, "a", cfg.nombre + ".a");
        GError* e = nullptr;
        GstElement* p = gst_parse_launch(d.c_str(), &e);
        if (e != nullptr) {
            std::string m = ba::diag::utf8Valido(e->message);
            g_error_free(e);
            if (p != nullptr) gst_object_unref(p);
            return m;
        }
        for (const char* n : {"ev", "ea"})
            if (GstElement* s = gst_bin_get_by_name(GST_BIN(p), n)) {
                if (std::string(n) == "ev") g_object_set_data(G_OBJECT(s), "ba-video", s);
                GstAppSinkCallbacks cb{};
                cb.new_sample = &Interno::alEntrar;
                gst_app_sink_set_callbacks(GST_APP_SINK(s), &cb, this, nullptr);
                gst_object_unref(s);
            }
        salV = gst_bin_get_by_name(GST_BIN(p), "sv");
        salA = gst_bin_get_by_name(GST_BIN(p), "sa");
        sinRelojPropio(p);
        reloj.adoptar(p);
        pipeline = p;
        if (gst_element_set_state(p, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
            desarmar();
            return ba::i18n::traducir("motor", "no arrancó el retardo de la transmisión");
        }
        {
            std::lock_guard<std::mutex> l(mu);
            r = Retardo<Muestra>(cfg.retardoNs, !cfg.video.empty());
            if (tapado) r.tapar(ahora());
            claveEn = ahora() + (tapado ? Retardo<Muestra>::kMargenNs : 0) + 50'000'000;
            seguir = true;
        }
        hilo = std::thread([this]() { bucle(); });
        return {};
    }
    void desarmar() {
        {
            std::lock_guard<std::mutex> l(mu);
            seguir = false;
        }
        cv.notify_all();
        if (hilo.joinable()) hilo.join();
        if (pipeline != nullptr) gst_element_set_state(pipeline, GST_STATE_NULL);
        for (GstElement** e : {&salV, &salA, &pipeline}) {
            if (*e != nullptr) gst_object_unref(*e);
            *e = nullptr;
        }
    }
};

RetardoSalida::RetardoSalida(Reloj& reloj, Config cfg) : i_(std::make_unique<Interno>(reloj, std::move(cfg))) {}

RetardoSalida::~RetardoSalida() {
    std::lock_guard<std::mutex> l(i_->armadoMu);
    i_->desarmar();
}

std::string RetardoSalida::iniciar() {
    std::lock_guard<std::mutex> l(i_->armadoMu);
    return i_->armar();
}

std::string RetardoSalida::productorVideo() const { return i_->cfg.nombre + ".v"; }
std::string RetardoSalida::productorAudio() const { return i_->cfg.nombre + ".a"; }

void RetardoSalida::tapar(std::int64_t fundidoNs) {
    {
        std::lock_guard<std::mutex> l(i_->mu);
        if (i_->tapado) return;
        i_->tapado = true;
        const std::int64_t t = i_->ahora();
        i_->r.tapar(t, fundidoNs);
        i_->claveEn = t + fundidoNs + Retardo<Muestra>::kMargenNs + 50'000'000;
    }
    i_->cv.notify_one();
}

void RetardoSalida::destapar() {
    {
        std::lock_guard<std::mutex> l(i_->mu);
        if (!i_->tapado) return;
        i_->tapado = false;
        const std::int64_t t = i_->ahora();
        i_->r.destapar(t);
        i_->claveEn = t + 50'000'000;
    }
    i_->cv.notify_one();
}

void RetardoSalida::tic() {
    std::lock_guard<std::mutex> l(i_->armadoMu);
    const std::int64_t t = i_->ahora();
    if (i_->pipeline == nullptr) {
        if (t < i_->reintentoNs) return;
        if (const std::string e = i_->armar(); !e.empty()) i_->reintentoNs = t + 2'000'000'000;
        return;
    }
    GstBus* bus = gst_element_get_bus(i_->pipeline);
    std::string error;
    while (GstMessage* m = gst_bus_pop(bus)) {
        if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
            GError* e = nullptr;
            gst_message_parse_error(m, &e, nullptr);
            error = e != nullptr ? ba::diag::utf8Valido(e->message) : "?";
            if (e != nullptr) g_error_free(e);
        }
        gst_message_unref(m);
    }
    gst_object_unref(bus);
    if (error.empty()) return;
    registrar(Nivel::Aviso, ba::i18n::llenar(ba::i18n::traducir("motor", "retardo de la transmisión: %1 (se rearma)"), {error}));
    i_->desarmar();
    i_->reintentoNs = t + 1'000'000'000;
}

std::int64_t RetardoSalida::retardoNs() const {
    std::lock_guard<std::mutex> l(i_->mu);
    return i_->r.retardoAhora();
}

} // namespace ba::motor
