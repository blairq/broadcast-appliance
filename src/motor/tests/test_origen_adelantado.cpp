// test_origen_adelantado.cpp — una cámara de red que manda sus cuadros con la hora adelantada
//
// En MPEG-TS la hora del cuadro va por delante del reloj del que manda (PCR): ffmpeg, ~0,4-0,7 s.
// El origen los publicaba apenas llegaban y la composición, que guarda los últimos 3 de cada capa,
// tiraba los demás (2026-12-22, tres cámaras SRT 1080p30: 7 de cada 10 cuadros).
//
// Un emisor SRT de esta misma máquina manda cuadros NUMERADOS (el número, en el brillo) con el PCR
// atrasado; se graba el programa y se cuentan los que faltan. Después, horas que saltan varios
// segundos: la cámara no se puede quedar congelada. Con GStreamer (sin él o sin SRT: SKIP).

#include "Motor.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "Salidas.hpp"

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#if defined(_WIN32)
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

using namespace ba::motor;
using json = nlohmann::json;

namespace {
int g_fallos = 0;
#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__); \
            ++g_fallos;                                                   \
        }                                                                 \
    } while (0)

void esperar(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
constexpr int kNiveles = 8, kPaso = 24, kBase = 32;

/// El emisor: 320x180 a 30, cuadros numerados y un tono, MPEG-TS por SRT.
struct Emisor {
    GstElement* p = nullptr;
    std::atomic<int> n{0};
    std::atomic<gint64> atraso{0}; ///< lo que se le resta al PCR (en 1/90000 s)

    bool abrir(int puerto, gint64 ms) {
        atraso = ms * 90;
        const std::string d =
            "videotestsrc is-live=true pattern=black ! video/x-raw,format=I420,width=320,height=180,framerate=30/1 ! "
            "identity name=num ! x264enc tune=zerolatency speed-preset=ultrafast bitrate=2000 key-int-max=15 ! "
            "h264parse config-interval=1 ! queue ! mux. "
            "audiotestsrc is-live=true volume=0.1 ! audio/x-raw,rate=48000,channels=2 ! avenc_aac ! aacparse ! queue ! mux. "
            "mpegtsmux name=mux alignment=7 ! identity name=ts ! srtsink wait-for-connection=false uri=\"srt://127.0.0.1:" +
            std::to_string(puerto) + "?mode=listener\"";
        GError* e = nullptr;
        p = gst_parse_launch(d.c_str(), &e);
        if (e != nullptr) {
            std::printf("emisor: %s\n", e->message);
            g_error_free(e);
        }
        if (p == nullptr) return false;
        sonda("num", &Emisor::numerar);
        sonda("ts", &Emisor::atrasar);
        return gst_element_set_state(p, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE;
    }
    void cerrar() {
        if (p == nullptr) return;
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(p);
        p = nullptr;
    }
    ~Emisor() { cerrar(); }

private:
    void sonda(const char* nombre, GstPadProbeCallback f) {
        GstElement* e = gst_bin_get_by_name(GST_BIN(p), nombre);
        GstPad* pad = gst_element_get_static_pad(e, "src");
        gst_pad_add_probe(pad, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER | GST_PAD_PROBE_TYPE_BUFFER_LIST), f, this, nullptr);
        gst_object_unref(pad);
        gst_object_unref(e);
    }
    static GstPadProbeReturn numerar(GstPad*, GstPadProbeInfo* info, gpointer d) {
        auto* yo = static_cast<Emisor*>(d);
        GstBuffer* b = gst_buffer_make_writable(GST_PAD_PROBE_INFO_BUFFER(info));
        info->data = b;
        gst_buffer_memset(b, 0, static_cast<guint8>(kBase + (yo->n++ % kNiveles) * kPaso), 320 * 180);
        return GST_PAD_PROBE_OK;
    }
    void pcr(GstBuffer* b) {
        GstMapInfo i;
        if (!gst_buffer_map(b, &i, GST_MAP_READWRITE)) return;
        for (gsize o = 0; o + 188 <= i.size; o += 188) {
            guint8* q = i.data + o;
            if (q[0] != 0x47 || (q[3] & 0x20) == 0 || q[4] < 7 || (q[5] & 0x10) == 0) continue;
            guint64 v = (guint64(q[6]) << 25) | (guint64(q[7]) << 17) | (guint64(q[8]) << 9) | (guint64(q[9]) << 1) | (q[10] >> 7);
            v = (v - static_cast<guint64>(atraso.load())) & ((guint64(1) << 33) - 1);
            q[6] = guint8(v >> 25);
            q[7] = guint8(v >> 17);
            q[8] = guint8(v >> 9);
            q[9] = guint8(v >> 1);
            q[10] = guint8((q[10] & 0x7f) | ((v & 1) << 7));
        }
        gst_buffer_unmap(b, &i);
    }
    static GstPadProbeReturn atrasar(GstPad*, GstPadProbeInfo* info, gpointer d) {
        auto* yo = static_cast<Emisor*>(d);
        if ((info->type & GST_PAD_PROBE_TYPE_BUFFER_LIST) != 0) {
            GstBufferList* l = gst_buffer_list_make_writable(GST_PAD_PROBE_INFO_BUFFER_LIST(info));
            info->data = l;
            for (guint k = 0; k < gst_buffer_list_length(l); ++k) yo->pcr(gst_buffer_list_get_writable(l, k));
        } else {
            GstBuffer* b = gst_buffer_make_writable(GST_PAD_PROBE_INFO_BUFFER(info));
            info->data = b;
            yo->pcr(b);
        }
        return GST_PAD_PROBE_OK;
    }
};

/// El número (0-7) de cada cuadro del archivo, por el brillo del medio.
std::vector<int> numeros(const std::string& archivo) {
    std::vector<int> v;
    GstElement* p = gst_parse_launch("filesrc name=f ! matroskademux ! decodebin ! videoconvert ! "
                                     "video/x-raw,format=I420 ! appsink name=s sync=false", nullptr);
    if (p == nullptr) return v;
    GstElement* f = gst_bin_get_by_name(GST_BIN(p), "f");
    g_object_set(f, "location", archivo.c_str(), nullptr);
    gst_object_unref(f);
    GstElement* s = gst_bin_get_by_name(GST_BIN(p), "s");
    gst_element_set_state(p, GST_STATE_PLAYING);
    while (GstSample* m = gst_app_sink_try_pull_sample(GST_APP_SINK(s), 10 * GST_SECOND)) {
        guint8 y = 0;
        gst_buffer_extract(gst_sample_get_buffer(m), 320 * 90 + 160, &y, 1);
        v.push_back(std::clamp((int(y) - kBase + kPaso / 2) / kPaso, 0, kNiveles - 1));
        gst_sample_unref(m);
    }
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(s);
    gst_object_unref(p);
    return v;
}

int cuadros(Motor& m, const char* entrada) {
    const json e = m.estado().value("entradas", json::object()).value(entrada, json());
    return e.is_object() ? e.value("cuadros", 0) : 0;
}

/// Los cuadros que tiró la cola de la capa en el programa (lo que informa el motor).
long tirados(Motor& m) {
    long n = 0;
    const std::function<void(const json&)> buscar = [&](const json& j) {
        if (j.is_object() && j.value("bus", json()) == "programa" && j.contains("capas"))
            for (const auto& c : j["capas"]) n += c.value("tirados", 0L);
        else if (j.is_structured())
            for (const auto& x : j) buscar(x);
    };
    buscar(m.estado());
    return n;
}

/// Los de la cámara en el último minuto, como los ve el operador (cuadros_perdidos_60s).
long perdidos60s(Motor& m) {
    const json programa = m.estado().value("video", json::object()).value("programa", json::object());
    return programa.value("cuadros_perdidos_60s", json::object()).value("cam", 0L);
}

/// Lo más que la entrada estuvo sin un cuadro nuevo durante `ms`.
int peorHueco(Motor& m, const char* entrada, int ms) {
    int antes = cuadros(m, entrada), quieta = 0, peor = 0;
    for (int t = 0; t < ms; t += 100) {
        esperar(100);
        const int c = cuadros(m, entrada);
        quieta = c == antes ? quieta + 100 : 0;
        peor = std::max(peor, quieta);
        antes = c;
    }
    return peor;
}
} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#if defined(BA_TEST_GST_RAIZ)
    g_setenv("BA_GST_RAIZ", BA_TEST_GST_RAIZ, FALSE);
#endif
#if defined(BA_TEST_GST_PLUGINS)
    g_setenv("BA_GST_PLUGINS_EXTRA", BA_TEST_GST_PLUGINS, FALSE);
#endif
    std::string err;
    if (!iniciarGStreamer(&err)) {
        std::printf("SKIP: sin GStreamer (%s)\n", err.c_str());
        return 77;
    }
    for (const char* e : {"intersink", "intersrc", "srtsink", "srtsrc", "x264enc", "avenc_aac", "mpegtsmux", "tsdemux", "uridecodebin3"})
        if (!hayFabrica(e)) {
            std::printf("SKIP: falta %s\n", e);
            return 77;
        }
    const auto dir = std::filesystem::temp_directory_path() / ("ba_test_adelantado_" + std::to_string(g_get_real_time()));
    const int puerto = 20000 + int(getpid()) % 20000;
    const auto uri = [&](int k) { return "srt://127.0.0.1:" + std::to_string(puerto + k) + "?mode=caller"; };
    Motor::Config cfg;
    cfg.lienzo.ancho = 320;
    cfg.lienzo.alto = 180;
    cfg.prefijoAnillos = "BA.Audio.PruebaOA" + std::to_string(getpid()) + ".";
    cfg.sinkEscucha = "fakesink sync=true"; // nada por los parlantes
    {
        Motor m(cfg);
        CHECK(m.iniciar().empty(), "el motor arranca");

        // 1) Horas adelantadas 400 ms: al programa llegan todos los cuadros.
        Emisor uno;
        CHECK(uno.abrir(puerto, 400), "el emisor");
        esperar(500);
        CHECK(m.agregarEntrada("cam", {{"uri", uri(0)}}).empty(), "la entrada");
        m.definirEscena({{"nombre", "Una"}, {"capas", {{{"entrada", "cam"}}}}});
        m.alAire("Una");
        for (int k = 0; k < 100 && cuadros(m, "cam") < 60; ++k) esperar(100);
        CHECK(cuadros(m, "cam") >= 60, "la cámara da video");
        {
            Grabacion::Config gc;
            gc.carpeta = dir.string();
            gc.nombre = "uno";
            gc.tramoSeg = 0;
            gc.kbps = 3000;
            Grabacion g(m.reloj(), gc);
            Fuentes f;
            f.video = m.productorDeVideo("programa", &f.latVideoNs);
            f.audios.push_back(m.productorDeBus("programa", &f.latAudioNs));
            CHECK(g.iniciar(f).empty(), "grabar");
            // Lo que falla en cualquier sistema sin el arreglo (-450 ms). Que además se pierdan cuadros
            // depende del mezclador: con el de Windows, 7 de cada 10; con el de la Mac, ninguno.
            const json edad = m.estado().value("entradas", json::object()).value("cam", json::object()).value("edad_video", json::object());
            std::printf("edad del video: %s\n", edad.dump().c_str());
            CHECK(edad.value("p50_ms", -1000.0) > -100.0, "cada cuadro se publica a su hora, no antes");
            const long antes = tirados(m);
            esperar(8000);
            const long t = tirados(m) - antes;
            std::printf("cuadros tirados por la composición, según el motor: %ld\n", t);
            CHECK(t <= 6, "la composición no tira cuadros");
            esperar(700); // se anotan cada medio segundo
            const long minuto = perdidos60s(m);
            std::printf("perdidos en el último minuto, según el motor: %ld\n", minuto);
            CHECK(minuto >= t, "los perdidos del último minuto incluyen los de la grabación");
            CHECK(minuto <= tirados(m), "y no cuentan de más");
            g.parar();
        }
        std::string archivo;
        for (const auto& a : std::filesystem::directory_iterator(dir)) archivo = a.path().string();
        const std::vector<int> v = numeros(archivo);
        int faltan = 0, repetidos = 0;
        for (std::size_t k = 1; k < v.size(); ++k) {
            const int d = (v[k] - v[k - 1] + kNiveles) % kNiveles;
            if (d == 0) ++repetidos;
            else faltan += d - 1;
        }
        std::printf("adelantada 400 ms: %zu cuadros grabados, faltan %d, repetidos %d\n", v.size(), faltan, repetidos);
        CHECK(v.size() > 150, "se grabó");
        CHECK(faltan <= 6 && repetidos <= 6, "todos los cuadros de la cámara llegan al programa"); // 2 % de margen: la máquina cargada

        // 2) La hora salta con la cámara andando (6 s adelante y de vuelta): no se congela.
        uno.atraso = 6000 * 90;
        const int adelante = peorHueco(m, "cam", 8000);
        uno.atraso = 400 * 90;
        const int atras = peorHueco(m, "cam", 8000);
        std::printf("salto de 6 s: lo más que estuvo quieta, %d ms; al volver, %d ms\n", adelante, atras);
        CHECK(adelante <= 2500, "un salto de hora no congela la cámara");
        CHECK(atras <= 7000, "al volver la hora, la cámara sigue"); // hoy tarda ~3 s (tsdemux y el realineo de la entrada)

        // 3) Desde el arranque con 5 s de adelanto: el video no espera esos 5 s.
        Emisor dos;
        CHECK(dos.abrir(puerto + 1, 5000), "el segundo emisor");
        esperar(500);
        CHECK(m.agregarEntrada("lejos", {{"uri", uri(1)}}, {{"global", true}}).empty(), "la segunda entrada");
        int ms = 0;
        while (cuadros(m, "lejos") < 3 && ms < 12000) {
            esperar(100);
            ms += 100;
        }
        std::printf("con 5 s de adelanto: 3 cuadros a los %d ms\n", ms);
        CHECK(ms < 4500, "una hora lejana no deja la cámara en negro");
        m.detener();
    }
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    if (g_fallos == 0) std::printf("test_origen_adelantado: OK\n");
    std::fflush(stdout);
    // Sin los destructores de salida: un origen SRT se desarma 5 s después de soltarlo, y libsrt se
    // cae si el proceso termina con sus hilos andando (la caída al cerrar, que se arregla aparte).
    std::_Exit(g_fallos == 0 ? 0 : 1);
}
