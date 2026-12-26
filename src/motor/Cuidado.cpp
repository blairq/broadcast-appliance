// ============================================================================
// src/motor/Cuidado.cpp — ver Cuidado.hpp
// ============================================================================
#include "Cuidado.hpp"

#include "GpuPerdida.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "diag/Utf8.hpp"
#include "i18n/I18nTexto.hpp"

#include <algorithm>
#include <cstdio>

namespace ba::motor {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;

namespace {
std::int64_t ahoraNs() { return g_get_monotonic_time() * 1000; }

double numero(const json& j, const char* k, double def, double min, double max) {
    const auto it = j.find(k);
    return it != j.end() && it->is_number() ? std::clamp(it->get<double>(), min, max) : def;
}

/// «#RRGGBB» como ARGB opaco.
guint argb(const std::string& c) {
    guint v = 0;
    return c.size() == 7 && c[0] == '#' && std::sscanf(c.c_str() + 1, "%6x", &v) == 1 ? 0xFF000000U | v : 0xFF20242CU;
}
} // namespace

Cuidado::Cuidado(Reloj& reloj, std::string fuente) : reloj_(reloj), fuente_(std::move(fuente)) {}

Cuidado::~Cuidado() { desarmar(); }

void Cuidado::poner(const json& ajustes) {
    ajustes_ = ajustes.is_object() ? ajustes : json::object();
    if (pipeline_ != nullptr) return aplicar();
    demoraNs_ = static_cast<std::int64_t>(numero(ajustes_, "demora_ms", 400, 100, 3000)) * GST_MSECOND;
    armar();
}

void Cuidado::zonas(const std::string& libres, const std::string& tapadas) {
    if (libres == libres_ && tapadas == tapadas_) return;
    libres_ = libres;
    tapadas_ = tapadas;
    if (filtro_ == nullptr) return;
    // Lo de encima primero: entre una y otra no hay un momento con una zona de más.
    g_object_set(filtro_, "libres", "", nullptr);
    g_object_set(filtro_, "tapadas", tapadas_.c_str(), nullptr);
    g_object_set(filtro_, "libres", libres_.c_str(), nullptr);
}

void Cuidado::aplicar() {
    g_object_set(filtro_, "estilo", ajustes_.value("estilo", std::string("pixelar")).c_str(), "color",
                 argb(ajustes_.value("color", std::string())), "detalle", static_cast<gint>(numero(ajustes_, "detalle", 1, 1, 2)),
                 "confianza", numero(ajustes_, "confianza", 0.5, 0.1, 1), "sostener-ms",
                 static_cast<gint>(numero(ajustes_, "sostener_ms", 1500, 0, 10000)), "margen", numero(ajustes_, "margen", 0.35, 0, 2),
                 "quienes", ajustes_.value("quienes", std::string("todos")).c_str(), "caras", ajustes_.value("caras", json::array()).dump().c_str(),
                 // Lo que no dice que no, tapa.
                 "tapar", static_cast<gboolean>(ajustes_.value("tapar", true)), nullptr);
}

void Cuidado::armar() {
    desarmar();
    error_.clear();
    const std::string d = "intersrc producer-name=" + entreComillas(fuente_) +
                          " ! queue leaky=downstream max-size-time=1000000000 max-size-buffers=0 max-size-bytes=0 ! " + aCodificador("x264enc") +
                          " ! baocultar name=ocultar demora-ms=" + std::to_string(demoraNs_ / static_cast<std::int64_t>(GST_MSECOND)) +
                          " ! intersink producer-name=" + entreComillas(productor()) + " sync=false event-types=\"<>\"";
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(d.c_str(), &e);
    if (e != nullptr) {
        error_ = ba::diag::utf8Valido(e->message);
        g_error_free(e);
        if (p != nullptr) gst_object_unref(p);
        return;
    }
    filtro_ = gst_bin_get_by_name(GST_BIN(p), "ocultar");
    if (const std::string d2 = ajustes_.value("detector", std::string()); !d2.empty()) g_object_set(filtro_, "detector", d2.c_str(), nullptr);
    if (const std::string m = ajustes_.value("modelos", std::string()); !m.empty()) g_object_set(filtro_, "modelos", m.c_str(), nullptr);
    pipeline_ = p;
    aplicar();
    g_object_set(filtro_, "tapadas", tapadas_.c_str(), "libres", libres_.c_str(), nullptr);
    sinRelojPropio(p);
    darContextoGpu(p);
    reloj_.adoptar(p);
    if (gst_element_set_state(p, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        error_ = traducir("motor", "ocultar rostros no arrancó");
        desarmar();
    }
}

void Cuidado::desarmar() {
    if (filtro_ != nullptr) gst_object_unref(filtro_);
    filtro_ = nullptr;
    if (pipeline_ == nullptr) return;
    gst_element_set_state(pipeline_, GST_STATE_NULL);
    gst_object_unref(pipeline_);
    pipeline_ = nullptr;
}

void Cuidado::tic() {
    if (pipeline_ != nullptr) {
        bool cayo = false;
        GstBus* bus = gst_element_get_bus(pipeline_);
        while (GstMessage* m = gst_bus_pop(bus)) {
            if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ELEMENT) {
                const GstStructure* s = gst_message_get_structure(m);
                if (s != nullptr && gst_structure_has_name(s, "ba-ocultar"))
                    if (const gchar* t = gst_structure_get_string(s, "json"); t != nullptr) {
                        json j = json::parse(t, nullptr, false);
                        if (j.is_object()) ultimo_ = std::move(j);
                        intentos_ = 0;
                    }
            } else if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
                revisarErrorDeGpu(m);
                GError* e = nullptr;
                gst_message_parse_error(m, &e, nullptr);
                error_ = e != nullptr ? ba::diag::utf8Valido(e->message) : traducir("motor", "error");
                if (e != nullptr) g_error_free(e);
                cayo = true;
            }
            gst_message_unref(m);
        }
        gst_object_unref(bus);
        if (!cayo) return;
        desarmar();
        registrar(Nivel::Error, llenar(traducir("motor", "ocultar rostros se cayó (%1): no sale imagen hasta que se rearme"), {error_}));
        reintentoNs_ = ahoraNs() + 500 * static_cast<std::int64_t>(GST_MSECOND) * std::min(++intentos_, 10);
        return;
    }
    if (ahoraNs() < reintentoNs_) return;
    armar();
    reintentoNs_ = ahoraNs() + 500 * static_cast<std::int64_t>(GST_MSECOND) * std::min(++intentos_, 10);
}

json Cuidado::foto() const {
    json j = ultimo_;
    if (pipeline_ == nullptr) j["estado"] = "caido", j["motivo"] = error_;
    if (j.value("motivo", std::string()) == "el detector no da abasto") j["motivo"] = traducir("motor", "la computadora no llega a mirar a tiempo");
    if (j.value("aviso", std::string()) == "la computadora no llega a reconocer a tiempo") j["aviso"] = traducir("motor", "la computadora no llega a reconocer a tiempo");
    if (!j.contains("estado")) j["estado"] = "entero", j["motivo"] = traducir("motor", "está arrancando");
    j["tapar"] = ajustes_.value("tapar", true);
    j["productor"] = productor();
    return j;
}

} // namespace ba::motor
