// ============================================================================
// src/gst-plugins/rostros/baocultar.cpp — baocultar: que en lo que sale no se vea ninguna cara
//
// Va al final de una cadena que se publica (la transmisión: motor/Cuidado.hpp), no en una entrada:
//
//   … ! videoconvert ! video/x-raw,format=NV12 ! baocultar tapar=true ! …
//
//   entra ─▶ [ espera `demora-ms` ] ─▶ se tapa según lo visto antes Y después ─▶ sale
//                 └─ algunos cuadros por segundo ─▶ el detector, en su hilo
//
// La imagen sale `demora-ms` después: lo que tarda en saberse qué hay en cada cuadro. La hora de
// los cuadros no cambia (el audio va con la suya) y la demora se declara en la latencia.
//
// ANTE LA DUDA, TAPA (core/rostros/Ocultar.hpp): si a la hora de salir el detector no llegó a mirar
// un cuadro —no cargó, se cayó, se trabó, la máquina no da abasto— ese cuadro sale tapado ENTERO.
// El hilo de la imagen no espera nunca al detector.
//
// A QUIÉN: de fábrica, a todos. `quienes=chicos` deja ver a los adultos y `caras` (vectores de SFace) a
// quienes se marcaron; siempre con varias vistas seguidas sin dudas (core/rostros/SeVe.hpp). Esos modelos
// se abren recién cuando hacen falta, y si no abren se tapa a todos. Averiguar quién es va en otro hilo: tarda
// más que encontrar las caras, y si se atrasa quedan tapadas esas, no el cuadro entero.
//
// `tapar=false` deja pasar todo, pero sigue mirando: al ponerlo en true, lo que todavía no salió ya
// está mirado y sale tapado desde el primer cuadro.
//
// Cada segundo, y cuando cambia, un mensaje de elemento «ba-ocultar» al bus con el `json` de
// `estado`: {estado: «apagado» | «tapando» | «entero», caras, a_la_vista, ms, motivo, aviso, enteros, cuadros}.
// ============================================================================
#include <gst/gst.h>
#include <gst/video/video.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "rostros/Ocultar.hpp"
#include "rostros/Rostros.hpp"
#include "rostros/SeVe.hpp"
#include "vision.hpp"

namespace {

using ba::rostros::CajaF;
using ba::rostros::Ocultador;

std::string gModelos; ///< al lado del plugin (la pone ba_registrar_ocultar)

/// El lado más largo de lo que mira el detector (su entrada es de 640).
constexpr int kLado = 640;
/// Lo que puede tardar por vez en averiguar quién puede verse, y lo que descansa como mucho antes de otra.
constexpr int kDudarMs = 100, kDescansoMs = 150;
/// Con más que esto por vez no hay certezas a tiempo: se tapa a todos, y se avisa.
constexpr double kTardeMs = 300;

/// Una cara vista, con sus cinco puntos (en fracciones del cuadro) si los hay.
struct Vio : ba::rostros::Vista {
    double puntos[10] = {};
    bool conPuntos = false;
};

/// Un cuadro con sus caras, para averiguar quién puede verse.
struct Pregunta {
    GstBuffer* cuadro = nullptr;
    GstVideoInfo info{};
    std::int64_t hora = -1;
    std::vector<Vio> caras;
};

struct Estado {
    std::mutex mu;
    std::condition_variable hayTrabajo, hayMirada;
    // Ajustes (bajo mu).
    bool tapar = true;
    std::string estilo = "pixelar"; ///< pixelar | color
    guint color = 0xFF20242C;       ///< ARGB
    int demoraMs = 400;
    double fps = 8;
    int detalle = 1; ///< 1: el cuadro entero; 2: además, en 4 partes (caras lejanas)
    bool esperar = false;
    std::string detector = "auto"; ///< auto | vision | yunet
    std::string modelos, libres, tapadas;
    std::string quienes = "todos"; ///< todos | chicos
    std::string caras;             ///< [[128 números], …]: las que se dejan ver
    int eleccion = 1;              ///< cambia con a quién se tapa: lo averiguado con otra no vale
    std::string aviso;             ///< lo que se eligió no se puede hacer (falta un modelo): se tapa a todos
    int aLaVista = 0;
    Ocultador::Ajustes ajustes;
    int simularFallaMs = 0; ///< para las pruebas: el detector se queda trabado esto
    // Lo que se sabe (bajo mu).
    Ocultador oc;
    std::deque<GstBuffer*> cola; ///< los cuadros que todavía no salieron
    GstBuffer* mirar = nullptr;  ///< el que espera el detector
    std::int64_t mirando = -1;   ///< la hora del que está mirando
    std::int64_t proxima = 0;    ///< desde qué hora toca mirar otro
    std::int64_t entrada = -1;   ///< la hora del último que entró
    GstVideoInfo info{};
    bool hayInfo = false, fin = false;
    std::string error;
    double ms = 0;
    std::uint64_t cuadros = 0, enteros = 0;
    std::string dicho; ///< el último estado contado
    std::int64_t dichoUs = 0;
    Pregunta pregunta; ///< la que espera al hilo que averigua (cuadro == nullptr: ninguna)
    double msQuien = 0;
    std::condition_variable hayPregunta;
    std::thread hilo, hiloQuien;
};

} // namespace

G_BEGIN_DECLS
#define BA_TYPE_OCULTAR (ba_ocultar_get_type())
G_DECLARE_FINAL_TYPE(BaOcultar, ba_ocultar, BA, OCULTAR, GstElement)
struct _BaOcultar {
    GstElement parent;
    GstPad *sink, *src;
    Estado* st;
};
G_END_DECLS
G_DEFINE_TYPE(BaOcultar, ba_ocultar, GST_TYPE_ELEMENT)

enum {
    PROP_0,
    PROP_TAPAR,
    PROP_ESTILO,
    PROP_COLOR,
    PROP_DEMORA,
    PROP_FPS,
    PROP_DETALLE,
    PROP_CONFIANZA,
    PROP_SOSTENER,
    PROP_MARGEN,
    PROP_LIBRES,
    PROP_TAPADAS,
    PROP_DETECTOR,
    PROP_MODELOS,
    PROP_QUIENES,
    PROP_CARAS,
    PROP_ESPERAR,
    PROP_FALLA,
    PROP_ESTADO
};

namespace {

constexpr std::int64_t kMs = 1'000'000;
/// Recién esto después del último cuadro que entró valen las zonas nuevas: lo que todavía viene en
/// camino (la latencia del compositor) puede ser de la escena de antes.
constexpr std::int64_t kTransicionNs = 1'000 * kMs;

std::int64_t horaDe(GstBuffer* b) { return GST_BUFFER_PTS_IS_VALID(b) ? static_cast<std::int64_t>(GST_BUFFER_PTS(b)) : -1; }

// ------------------------------------------------------------------ mirar

/// Una parte del cuadro NV12 como BGRA de `w` x `h` (promediando: una cara chica no se pierde entre dos píxeles).
void aBgra(const GstVideoFrame& f, int x0, int y0, int pw, int ph, int w, int h, std::vector<std::uint8_t>& out) {
    out.resize(static_cast<std::size_t>(w) * h * 4);
    const auto* Y = static_cast<const std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&f, 0));
    const auto* C = static_cast<const std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&f, 1));
    const int sy = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0), sc = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 1);
    const int paso = std::max(1, pw / w);
    for (int j = 0; j < h; ++j) {
        const int yy = y0 + j * ph / h;
        std::uint8_t* o = out.data() + static_cast<std::size_t>(j) * w * 4;
        for (int i = 0; i < w; ++i, o += 4) {
            const int xx = x0 + i * pw / w;
            int s = 0;
            const int filas = std::min(paso, y0 + ph - yy), cols = std::min(paso, x0 + pw - xx);
            for (int b = 0; b < filas; ++b)
                for (int a = 0; a < cols; ++a) s += Y[static_cast<std::ptrdiff_t>(yy + b) * sy + xx + a];
            const int l = 298 * (s / (filas * cols) - 16);
            const std::uint8_t* c = C + static_cast<std::ptrdiff_t>(yy / 2) * sc + (xx & ~1);
            const int u = c[0] - 128, v = c[1] - 128;
            o[0] = static_cast<std::uint8_t>(std::clamp((l + 541 * u + 128) >> 8, 0, 255));
            o[1] = static_cast<std::uint8_t>(std::clamp((l - 55 * u - 136 * v + 128) >> 8, 0, 255));
            o[2] = static_cast<std::uint8_t>(std::clamp((l + 459 * v + 128) >> 8, 0, 255));
            o[3] = 255;
        }
    }
}

struct Detector {
    std::unique_ptr<ba::rostros::Motor> motor;
    bool probado = false;
    std::vector<std::uint8_t> chico, recorte;
    ba::rostros::SeVe seVe;

    void abrir(const std::string& modelos) {
        if (probado) return;
        probado = true;
        motor = std::make_unique<ba::rostros::Motor>();
        if (!motor->abrir(modelos, true)) GST_WARNING("ocultar: %s", motor->error().c_str());
    }

    /// De cada cara, la duda de que pueda verse. Con el tiempo contado: a las que no llegan les toca la próxima.
    void dudar(const GstVideoFrame& f, const std::vector<std::size_t>& orden, std::vector<Vio>& caras) {
        const auto t0 = std::chrono::steady_clock::now();
        const int W = GST_VIDEO_FRAME_WIDTH(&f), H = GST_VIDEO_FRAME_HEIGHT(&f);
        for (const std::size_t i : orden) {
            Vio& v = caras[i];
            if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(kDudarMs)) return;
            v.duda = 1;
            if (!v.conPuntos) continue;
            // Del cuadro de verdad, no del achicado: la cara y su alrededor.
            const int x0 = std::clamp(static_cast<int>((v.caja.x - v.caja.ancho * 0.5) * W), 0, W - 2) & ~1;
            const int y0 = std::clamp(static_cast<int>((v.caja.y - v.caja.alto * 0.5) * H), 0, H - 2) & ~1;
            const int pw = std::min(W - x0, static_cast<int>(v.caja.ancho * 2 * W)) & ~1, ph = std::min(H - y0, static_cast<int>(v.caja.alto * 2 * H)) & ~1;
            if (pw < 32 || ph < 32) continue;
            const double e = std::min(1.0, 400.0 / std::max(pw, ph));
            const int w = static_cast<int>(pw * e), h = static_cast<int>(ph * e);
            aBgra(f, x0, y0, pw, ph, w, h, recorte);
            const auto x = [&](double q) { return (q * W - x0) * w / pw; };
            const auto y = [&](double q) { return (q * H - y0) * h / ph; };
            ba::rostros::Cara c;
            c.x = static_cast<int>(x(v.caja.x)), c.y = static_cast<int>(y(v.caja.y));
            c.ancho = static_cast<int>(v.caja.ancho * W * w / pw), c.alto = static_cast<int>(v.caja.alto * H * h / ph);
            // En el borde del cuadro está cortada, aunque el recorte la muestre entera.
            if (v.caja.x <= 0 || v.caja.y <= 0 || v.caja.x + v.caja.ancho >= 1 || v.caja.y + v.caja.alto >= 1) continue;
            c.confianza = static_cast<float>(v.confianza);
            for (int k = 0; k < 5; ++k) c.puntos[k * 2] = static_cast<float>(x(v.puntos[k * 2])), c.puntos[k * 2 + 1] = static_cast<float>(y(v.puntos[k * 2 + 1]));
            v.duda = seVe.duda(*motor, recorte.data(), w, h, c, v.caja.alto * H);
        }
    }

    /// Las caras de una parte del cuadro, en fracciones del cuadro. false: no se pudo mirar.
    bool parte(const GstVideoFrame& f, int x0, int y0, int pw, int ph, bool conVision, double conf,
               std::vector<Vio>& out, std::string& error) {
        const int W = GST_VIDEO_FRAME_WIDTH(&f), H = GST_VIDEO_FRAME_HEIGHT(&f);
        const double e = std::min(1.0, static_cast<double>(kLado) / std::max(pw, ph));
        const int w = std::max(16, static_cast<int>(pw * e)), h = std::max(16, static_cast<int>(ph * e));
        aBgra(f, x0, y0, pw, ph, w, h, chico);
        const auto sumar = [&](double x, double y, double an, double al, double c, const float* puntos) {
            const CajaF n{(x0 + x * pw) / W, (y0 + y * ph) / H, an * pw / W, al * ph / H};
            const auto poner = [&](Vio& v) {
                if (puntos == nullptr) return;
                v.conPuntos = true;
                for (int k = 0; k < 5; ++k) {
                    v.puntos[k * 2] = (x0 + static_cast<double>(puntos[k * 2]) / w * pw) / W;
                    v.puntos[k * 2 + 1] = (y0 + static_cast<double>(puntos[k * 2 + 1]) / h * ph) / H;
                }
            };
            for (auto& v : out) { // la misma, vista en otra parte: queda la más grande. En la duda son dos
                const double cw = std::min(v.caja.x + v.caja.ancho, n.x + n.ancho) - std::max(v.caja.x, n.x);
                const double ch = std::min(v.caja.y + v.caja.alto, n.y + n.alto) - std::max(v.caja.y, n.y);
                if (cw > 0 && ch > 0 && cw * ch > 0.5 * std::max(v.caja.ancho * v.caja.alto, n.ancho * n.alto)) {
                    if (n.ancho * n.alto > v.caja.ancho * v.caja.alto) v.caja = n;
                    if (!v.conPuntos || c > v.confianza) poner(v);
                    v.confianza = std::max(v.confianza, c);
                    return;
                }
            }
            Vio nueva;
            nueva.caja = n;
            nueva.confianza = c;
            poner(nueva);
            out.push_back(nueva);
        };
        if (conVision) {
            std::vector<ba::rostros::CajaVision> v;
            if (!ba::rostros::detectarConVision(chico.data(), w, h, v)) {
                error = "Vision no pudo mirar el cuadro";
                return false;
            }
            for (const auto& c : v) sumar(c.x, c.y, c.ancho, c.alto, c.confianza, nullptr);
            return true;
        }
        const auto caras = motor->detectar(chico.data(), w, h, static_cast<float>(conf));
        if (motor->falloAlDetectar()) {
            error = motor->error();
            return false;
        }
        for (const auto& c : caras)
            sumar(static_cast<double>(c.x) / w, static_cast<double>(c.y) / h, static_cast<double>(c.ancho) / w,
                  static_cast<double>(c.alto) / h, c.confianza, c.puntos);
        return true;
    }
};

/// [[128 números], …]. Lo que no se entiende se saltea.
std::vector<std::vector<float>> leerVectores(const std::string& texto) {
    std::vector<std::vector<float>> out;
    const nlohmann::json j = nlohmann::json::parse(texto, nullptr, false);
    if (j.is_array())
        for (const auto& v : j)
            if (v.is_array() && !v.empty() && std::all_of(v.begin(), v.end(), [](const auto& x) { return x.is_number(); })) out.push_back(v.get<std::vector<float>>());
    return out;
}

/// Averigua quién puede verse en un cuadro ya mirado, y lo anota. `l` entra y sale tomado.
void averiguar(Estado* st, Detector& det, int& conCual, Pregunta p, std::unique_lock<std::mutex>& l) {
    const GstVideoInfo info = p.info;
    const std::string modelos = st->modelos.empty() ? gModelos : st->modelos;
    const double conf = std::min(st->ajustes.confianza, st->ajustes.confianzaSeguir);
    const bool cambio = conCual != st->eleccion;
    if (cambio) det.seVe.poner(st->quienes == "chicos", leerVectores(st->caras));
    conCual = st->eleccion;
    std::vector<std::size_t> orden = st->oc.orden(p.hora, {p.caras.begin(), p.caras.end()});
    l.unlock();
    const auto t0 = std::chrono::steady_clock::now();
    det.abrir(modelos);
    if (cambio) det.seVe.abrir(*det.motor, modelos);
    GstVideoFrame f;
    std::vector<CajaF> cajas;
    for (const Vio& v : p.caras) cajas.push_back(v.caja);
    if (det.motor->abierto() && gst_video_frame_map(&f, &info, p.cuadro, GST_MAP_READ)) {
        // Vision no da los puntos con los que se mira quién es: se le suman los de YuNet.
        std::string sinEso;
        if (std::any_of(p.caras.begin(), p.caras.end(), [](const Vio& v) { return !v.conPuntos; }))
            det.parte(f, 0, 0, GST_VIDEO_INFO_WIDTH(&info), GST_VIDEO_INFO_HEIGHT(&info), false, conf, p.caras, sinEso);
        det.dudar(f, orden, p.caras);
        gst_video_frame_unmap(&f);
    }
    gst_buffer_unref(p.cuadro);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    p.caras.resize(cajas.size()); // con las cajas de antes: es como se las encuentra
    for (std::size_t i = 0; i < cajas.size(); ++i) p.caras[i].caja = cajas[i];
    l.lock();
    if (!cambio) st->msQuien = st->msQuien <= 0 ? ms : st->msQuien * 0.8 + ms * 0.2; // la primera carga los modelos
    st->aviso = !det.motor->abierto() ? det.motor->error() : det.seVe.error();
    if (st->aviso.empty() && st->msQuien > kTardeMs) st->aviso = "la computadora no llega a reconocer a tiempo";
    if (conCual == st->eleccion) st->oc.averiguado(p.hora, {p.caras.begin(), p.caras.end()});
}

void bucleQuien(BaOcultar* self) {
    Estado* st = self->st;
    Detector det;
    int conCual = 0;
    std::unique_lock<std::mutex> l(st->mu);
    while (true) {
        st->hayPregunta.wait(l, [&] { return st->fin || st->pregunta.cuadro != nullptr; });
        if (st->fin) return;
        const auto t0 = std::chrono::steady_clock::now();
        averiguar(st, det, conCual, std::exchange(st->pregunta, {}), l);
        // Nunca más de medio núcleo.
        const auto descanso = std::min<std::chrono::steady_clock::duration>(std::chrono::steady_clock::now() - t0, std::chrono::milliseconds(kDescansoMs));
        st->hayPregunta.wait_for(l, descanso, [&] { return st->fin; });
    }
}

bool aTodos(const Estado* st) { return st->quienes != "chicos" && st->caras.size() < 5; } // «[]» es nadie

void bucle(BaOcultar* self) {
    Estado* st = self->st;
    Detector det, quien;
    int conCual = 0;
    std::unique_lock<std::mutex> l(st->mu);
    while (true) {
        st->hayTrabajo.wait(l, [&] { return st->fin || st->mirar != nullptr; });
        if (st->fin) return;
        GstBuffer* b = st->mirar;
        st->mirar = nullptr;
        const std::int64_t hora = st->mirando = horaDe(b);
        const GstVideoInfo info = st->info;
        const std::string modelos = st->modelos.empty() ? gModelos : st->modelos, cual = st->detector;
        const int detalle = st->detalle, falla = st->simularFallaMs;
        const double conf = std::min(st->ajustes.confianza, st->ajustes.confianzaSeguir);
        l.unlock();

        const auto t0 = std::chrono::steady_clock::now();
        std::string error;
        std::vector<Vio> caras;
        bool bien = false;
        const bool conVision = cual != "yunet" && ba::rostros::hayVision();
        if (!conVision) det.abrir(modelos);
        if (falla > 0) std::this_thread::sleep_for(std::chrono::milliseconds(falla));
        GstVideoFrame f;
        if (!conVision && !det.motor->abierto())
            error = det.motor->error();
        else if (!gst_video_frame_map(&f, &info, b, GST_MAP_READ))
            error = "no se pudo leer el cuadro";
        else {
            const int W = GST_VIDEO_INFO_WIDTH(&info), H = GST_VIDEO_INFO_HEIGHT(&info);
            bien = det.parte(f, 0, 0, W, H, conVision, conf, caras, error);
            // En cuatro partes que se pisan: una cara en el borde de una está entera en otra.
            const int pw = (W * 3 / 5) & ~1, ph = (H * 3 / 5) & ~1;
            for (int k = 0; bien && detalle > 1 && k < 4; ++k)
                bien = det.parte(f, (k % 2) * (W - pw), (k / 2) * (H - ph), pw, ph, conVision, conf, caras, error);
            gst_video_frame_unmap(&f);
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

        l.lock();
        st->mirando = -1;
        st->ms = st->ms <= 0 ? ms : st->ms * 0.8 + ms * 0.2;
        st->error = error;
        const bool todos = aTodos(st);
        if (todos) st->aviso.clear(), st->msQuien = 0;
        else
            for (Vio& v : caras) v.duda = ba::rostros::kSinMirar;
        if (bien) st->oc.visto(hora, {caras.begin(), caras.end()});
        if (bien && !todos && !caras.empty()) {
            Pregunta p{gst_buffer_ref(b), info, hora, std::move(caras)};
            if (st->esperar) averiguar(st, quien, conCual, std::move(p), l); // un archivo: se averiguan todas
            else {
                if (st->pregunta.cuadro != nullptr) gst_buffer_unref(st->pregunta.cuadro); // vale más la nueva
                st->pregunta = std::move(p);
                st->hayPregunta.notify_one();
            }
        }
        gst_buffer_unref(b);
        st->hayMirada.notify_all();
    }
}

// ------------------------------------------------------------------ tapar

/// Un plano de NV12 en bloques: cada bloque con su promedio (`n` valores intercalados por punto).
void bloques(std::uint8_t* p, int stride, int x0, int y0, int x1, int y1, int lado, int n) {
    for (int by = y0; by < y1; by += lado)
        for (int bx = x0; bx < x1; bx += lado) {
            const int ex = std::min(x1, bx + lado), ey = std::min(y1, by + lado);
            for (int k = 0; k < n; ++k) {
                std::uint32_t s = 0;
                for (int y = by; y < ey; ++y)
                    for (int x = bx; x < ex; ++x) s += p[static_cast<std::ptrdiff_t>(y) * stride + x * n + k];
                const auto m = static_cast<std::uint8_t>(s / static_cast<std::uint32_t>((ey - by) * (ex - bx)));
                for (int y = by; y < ey; ++y)
                    for (int x = bx; x < ex; ++x) p[static_cast<std::ptrdiff_t>(y) * stride + x * n + k] = m;
            }
        }
}

void pintar(GstVideoFrame& f, const std::vector<CajaF>& cajas, bool pixelar, guint argb) {
    const int W = GST_VIDEO_FRAME_WIDTH(&f), H = GST_VIDEO_FRAME_HEIGHT(&f);
    auto* Y = static_cast<std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&f, 0));
    auto* C = static_cast<std::uint8_t*>(GST_VIDEO_FRAME_PLANE_DATA(&f, 1));
    const int sy = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 0), sc = GST_VIDEO_FRAME_PLANE_STRIDE(&f, 1);
    const int r = (argb >> 16) & 0xFF, g = (argb >> 8) & 0xFF, b = argb & 0xFF;
    const int cy = ((47 * r + 157 * g + 16 * b + 128) >> 8) + 16;
    const int cu = ((-26 * r - 87 * g + 112 * b + 128) >> 8) + 128, cv = ((112 * r - 102 * g - 10 * b + 128) >> 8) + 128;
    for (const CajaF& c : cajas) {
        const int x0 = std::clamp(static_cast<int>(c.x * W), 0, W) & ~1, y0 = std::clamp(static_cast<int>(c.y * H), 0, H) & ~1;
        const int x1 = std::min(W, (static_cast<int>(std::ceil((c.x + c.ancho) * W)) + 1) & ~1);
        const int y1 = std::min(H, (static_cast<int>(std::ceil((c.y + c.alto) * H)) + 1) & ~1);
        if (x1 <= x0 || y1 <= y0) continue;
        if (pixelar) {
            // Seis bloques a lo ancho de la caja, que ya es casi el doble de la cara: quedan tres o cuatro por
            // cara. Con más, a una cara conocida se la reconoce igual.
            const int lado = std::max(8, ((x1 - x0) / 6 + 1) & ~1);
            bloques(Y, sy, x0, y0, x1, y1, lado, 1);
            bloques(C, sc, x0 / 2, y0 / 2, x1 / 2, y1 / 2, lado / 2, 2);
            continue;
        }
        for (int y = y0; y < y1; ++y) std::memset(Y + static_cast<std::ptrdiff_t>(y) * sy + x0, cy, static_cast<std::size_t>(x1 - x0));
        for (int y = y0 / 2; y < y1 / 2; ++y)
            for (int x = x0 / 2; x < x1 / 2; ++x) {
                std::uint8_t* p = C + static_cast<std::ptrdiff_t>(y) * sc + x * 2;
                p[0] = static_cast<std::uint8_t>(cu);
                p[1] = static_cast<std::uint8_t>(cv);
            }
    }
}

std::string estadoJson(const Estado* st, const std::string& cual) {
    return nlohmann::json{{"estado", cual},
                          {"caras", st->oc.cantidad()},
                          {"a_la_vista", st->aLaVista},
                          {"aviso", st->aviso},
                          {"ms", std::round(st->ms * 10) / 10},
                          {"motivo", cual == "entero" ? (st->error.empty() ? "el detector no da abasto" : st->error) : ""},
                          {"cuadros", st->cuadros},
                          {"enteros", st->enteros}}
        .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

/// Saca el primero de la cola, tapado (bajo mu; empuja sin el candado).
GstFlowReturn sacar(BaOcultar* self, std::unique_lock<std::mutex>& l) {
    Estado* st = self->st;
    GstBuffer* b = st->cola.front();
    st->cola.pop_front();
    const std::int64_t hora = horaDe(b);
    if (st->esperar) // las pruebas con un archivo: no va al ritmo de la imagen
        st->hayMirada.wait_for(l, std::chrono::seconds(5), [&] { return st->fin || st->oc.ultima() >= hora || (st->mirar == nullptr && st->mirando < 0); });
    std::string cual = "apagado";
    Ocultador::Decision d;
    if (st->tapar) {
        d = st->oc.decidir(hora);
        cual = d.entero ? "entero" : "tapando";
        st->aLaVista = d.aLaVista;
    }
    ++st->cuadros;
    st->enteros += d.entero ? 1 : 0;
    const bool pixelar = st->estilo != "color";
    const guint color = st->color;
    const GstVideoInfo info = st->info;
    std::string contar;
    const std::int64_t ahora = g_get_monotonic_time();
    if (cual != st->dicho || ahora - st->dichoUs > 1'000'000) {
        st->dicho = cual;
        st->dichoUs = ahora;
        contar = estadoJson(st, cual);
    }
    l.unlock();
    if (d.entero || !d.cajas.empty()) {
        b = gst_buffer_make_writable(b);
        GstVideoFrame f;
        // Entero va siempre en un color: en bloques grandes todavía se adivina quién es de cerca.
        if (gst_video_frame_map(&f, &info, b, GST_MAP_READWRITE)) {
            if (d.entero) pintar(f, {{0, 0, 1, 1}}, false, color);
            else pintar(f, d.cajas, pixelar, color);
            gst_video_frame_unmap(&f);
        } else { // no se puede escribir encima: no sale
            gst_buffer_unref(b);
            b = nullptr;
        }
    }
    if (!contar.empty())
        gst_element_post_message(GST_ELEMENT(self),
                                 gst_message_new_element(GST_OBJECT(self), gst_structure_new("ba-ocultar", "json", G_TYPE_STRING, contar.c_str(), nullptr)));
    const GstFlowReturn r = b != nullptr ? gst_pad_push(self->src, b) : GST_FLOW_OK;
    l.lock();
    return r;
}

void soltarCola(Estado* st) { // bajo mu
    for (GstBuffer* b : st->cola) gst_buffer_unref(b);
    st->cola.clear();
    if (st->mirar != nullptr) gst_buffer_unref(st->mirar);
    st->mirar = nullptr;
    if (st->pregunta.cuadro != nullptr) gst_buffer_unref(st->pregunta.cuadro);
    st->pregunta = {};
    st->proxima = 0;
    st->oc.olvidar();
}

GstFlowReturn alCuadro(GstPad*, GstObject* padre, GstBuffer* b) {
    BaOcultar* self = BA_OCULTAR(padre);
    Estado* st = self->st;
    std::unique_lock<std::mutex> l(st->mu);
    const std::int64_t hora = horaDe(b);
    if (!st->hayInfo || hora < 0) { // sin saber qué es o de cuándo no se puede cuidar: no sale
        gst_buffer_unref(b);
        return st->hayInfo ? GST_FLOW_OK : GST_FLOW_NOT_NEGOTIATED;
    }
    if (hora < st->entrada) soltarCola(st); // un salto atrás
    st->entrada = hora;
    st->cola.push_back(b);
    if (hora >= st->proxima && st->mirar == nullptr && (st->mirando < 0 || st->fps > 0)) {
        st->mirar = gst_buffer_ref(b);
        st->proxima = hora + static_cast<std::int64_t>(1e9 / std::max(1.0, st->fps));
        st->hayTrabajo.notify_one();
    }
    GstFlowReturn r = GST_FLOW_OK;
    while (r == GST_FLOW_OK && !st->cola.empty() && horaDe(st->cola.front()) + st->demoraMs * kMs <= st->entrada) r = sacar(self, l);
    return r;
}

gboolean alEvento(GstPad* pad, GstObject* padre, GstEvent* e) {
    BaOcultar* self = BA_OCULTAR(padre);
    Estado* st = self->st;
    switch (GST_EVENT_TYPE(e)) {
        case GST_EVENT_CAPS:
        case GST_EVENT_EOS:
        case GST_EVENT_SEGMENT: {
            // Lo que esperaba sale antes, con las reglas de siempre (lo no mirado, entero).
            std::unique_lock<std::mutex> l(st->mu);
            if (GST_EVENT_TYPE(e) == GST_EVENT_EOS && st->esperar && !st->cola.empty() && st->mirar == nullptr) {
                st->mirar = gst_buffer_ref(st->cola.back()); // que el final también quede mirado
                st->hayTrabajo.notify_one();
            }
            while (!st->cola.empty())
                if (sacar(self, l) != GST_FLOW_OK) break;
            soltarCola(st);
            if (GST_EVENT_TYPE(e) == GST_EVENT_CAPS) {
                // Con el detector quieto: está leyendo un cuadro con el tamaño de antes.
                st->hayMirada.wait_for(l, std::chrono::seconds(2), [&] { return st->fin || st->mirando < 0; });
                GstCaps* c = nullptr;
                gst_event_parse_caps(e, &c);
                st->hayInfo = c != nullptr && gst_video_info_from_caps(&st->info, c);
                st->oc.olvidar();
            }
            break;
        }
        case GST_EVENT_FLUSH_STOP: {
            std::lock_guard<std::mutex> l(st->mu);
            soltarCola(st);
            st->entrada = -1;
            break;
        }
        default: break;
    }
    return gst_pad_event_default(pad, padre, e);
}

gboolean alConsultar(GstPad* pad, GstObject* padre, GstQuery* q) {
    if (GST_QUERY_TYPE(q) != GST_QUERY_LATENCY) return gst_pad_query_default(pad, padre, q);
    BaOcultar* self = BA_OCULTAR(padre);
    if (!gst_pad_peer_query(self->sink, q)) return FALSE;
    gboolean vivo;
    GstClockTime min, max;
    gst_query_parse_latency(q, &vivo, &min, &max);
    std::lock_guard<std::mutex> l(self->st->mu);
    const GstClockTime d = static_cast<GstClockTime>(self->st->demoraMs) * GST_MSECOND;
    gst_query_set_latency(q, vivo, min + d, GST_CLOCK_TIME_IS_VALID(max) ? max + d : max);
    return TRUE;
}

} // namespace

static void ba_ocultar_set_property(GObject* o, guint id, const GValue* v, GParamSpec* ps) {
    Estado* st = BA_OCULTAR(o)->st;
    std::lock_guard<std::mutex> l(st->mu);
    const auto texto = [v] { const gchar* t = g_value_get_string(v); return std::string(t != nullptr ? t : ""); };
    const auto zonas = [st] {
        // Lo que ya entró salió de la escena de antes: para eso no vale ninguna zona.
        st->oc.zonas(ba::rostros::leerCajas(st->libres), ba::rostros::leerCajas(st->tapadas), st->entrada < 0 ? 0 : st->entrada + kTransicionNs);
    };
    switch (id) {
        case PROP_TAPAR: st->tapar = g_value_get_boolean(v); break;
        case PROP_ESTILO: st->estilo = texto(); break;
        case PROP_COLOR: st->color = g_value_get_uint(v); break;
        case PROP_DEMORA: st->demoraMs = g_value_get_int(v); break;
        case PROP_FPS: st->fps = g_value_get_double(v); break;
        case PROP_DETALLE: st->detalle = g_value_get_int(v); break;
        case PROP_CONFIANZA:
            st->ajustes.confianza = g_value_get_double(v);
            st->ajustes.confianzaSeguir = 0.6 * st->ajustes.confianza;
            st->oc.poner(st->ajustes);
            break;
        case PROP_SOSTENER:
            st->ajustes.sostenerNs = static_cast<std::int64_t>(g_value_get_int(v)) * kMs;
            st->oc.poner(st->ajustes);
            break;
        case PROP_MARGEN:
            st->ajustes.margen = g_value_get_double(v);
            st->oc.poner(st->ajustes);
            break;
        case PROP_LIBRES:
            if (texto() == st->libres) break;
            st->libres = texto();
            zonas();
            break;
        case PROP_TAPADAS:
            if (texto() == st->tapadas) break;
            st->tapadas = texto();
            zonas();
            break;
        case PROP_QUIENES:
        case PROP_CARAS: {
            std::string& cual = id == PROP_QUIENES ? st->quienes : st->caras;
            if (texto() == cual) break;
            cual = texto();
            ++st->eleccion;
            st->oc.dudarDeTodas(); // lo que se sabía era con la elección de antes
            break;
        }
        case PROP_DETECTOR: st->detector = texto(); break;
        case PROP_MODELOS: st->modelos = texto(); break;
        case PROP_ESPERAR: st->esperar = g_value_get_boolean(v); break;
        case PROP_FALLA: st->simularFallaMs = g_value_get_int(v); break;
        default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, ps);
    }
}

static void ba_ocultar_get_property(GObject* o, guint id, GValue* v, GParamSpec* ps) {
    Estado* st = BA_OCULTAR(o)->st;
    std::lock_guard<std::mutex> l(st->mu);
    switch (id) {
        case PROP_TAPAR: g_value_set_boolean(v, st->tapar); break;
        case PROP_ESTILO: g_value_set_string(v, st->estilo.c_str()); break;
        case PROP_COLOR: g_value_set_uint(v, st->color); break;
        case PROP_DEMORA: g_value_set_int(v, st->demoraMs); break;
        case PROP_FPS: g_value_set_double(v, st->fps); break;
        case PROP_DETALLE: g_value_set_int(v, st->detalle); break;
        case PROP_CONFIANZA: g_value_set_double(v, st->ajustes.confianza); break;
        case PROP_SOSTENER: g_value_set_int(v, static_cast<int>(st->ajustes.sostenerNs / kMs)); break;
        case PROP_MARGEN: g_value_set_double(v, st->ajustes.margen); break;
        case PROP_LIBRES: g_value_set_string(v, st->libres.c_str()); break;
        case PROP_TAPADAS: g_value_set_string(v, st->tapadas.c_str()); break;
        case PROP_QUIENES: g_value_set_string(v, st->quienes.c_str()); break;
        case PROP_CARAS: g_value_set_string(v, st->caras.c_str()); break;
        case PROP_DETECTOR: g_value_set_string(v, st->detector.c_str()); break;
        case PROP_MODELOS: g_value_set_string(v, st->modelos.c_str()); break;
        case PROP_ESPERAR: g_value_set_boolean(v, st->esperar); break;
        case PROP_FALLA: g_value_set_int(v, st->simularFallaMs); break;
        case PROP_ESTADO: g_value_set_string(v, estadoJson(st, st->dicho).c_str()); break;
        default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, ps);
    }
}

static GstStateChangeReturn ba_ocultar_change_state(GstElement* e, GstStateChange t) {
    BaOcultar* self = BA_OCULTAR(e);
    Estado* st = self->st;
    if (t == GST_STATE_CHANGE_READY_TO_PAUSED) {
        std::lock_guard<std::mutex> l(st->mu);
        st->fin = false;
        st->entrada = -1;
        st->hilo = std::thread(bucle, self);
        st->hiloQuien = std::thread(bucleQuien, self);
    }
    if (t == GST_STATE_CHANGE_PAUSED_TO_READY) {
        std::lock_guard<std::mutex> l(st->mu);
        st->fin = true;
        st->hayTrabajo.notify_all();
        st->hayPregunta.notify_all();
        st->hayMirada.notify_all();
    }
    const GstStateChangeReturn r = GST_ELEMENT_CLASS(ba_ocultar_parent_class)->change_state(e, t);
    if (t == GST_STATE_CHANGE_PAUSED_TO_READY) {
        if (st->hilo.joinable()) st->hilo.join();
        if (st->hiloQuien.joinable()) st->hiloQuien.join();
        std::lock_guard<std::mutex> l(st->mu);
        soltarCola(st);
        st->hayInfo = false;
    }
    return r;
}

static void ba_ocultar_finalize(GObject* o) {
    delete BA_OCULTAR(o)->st;
    G_OBJECT_CLASS(ba_ocultar_parent_class)->finalize(o);
}

#define BA_CAPS "video/x-raw,format=NV12"
static GstStaticPadTemplate tSink = GST_STATIC_PAD_TEMPLATE("sink", GST_PAD_SINK, GST_PAD_ALWAYS, GST_STATIC_CAPS(BA_CAPS));
static GstStaticPadTemplate tSrc = GST_STATIC_PAD_TEMPLATE("src", GST_PAD_SRC, GST_PAD_ALWAYS, GST_STATIC_CAPS(BA_CAPS));

static void ba_ocultar_class_init(BaOcultarClass* k) {
    GObjectClass* g = G_OBJECT_CLASS(k);
    g->set_property = ba_ocultar_set_property;
    g->get_property = ba_ocultar_get_property;
    g->finalize = ba_ocultar_finalize;
    GST_ELEMENT_CLASS(k)->change_state = ba_ocultar_change_state;
    const auto rw = static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
    const auto prop = [g](guint id, GParamSpec* p) { g_object_class_install_property(g, id, p); };
    prop(PROP_TAPAR, g_param_spec_boolean("tapar", "Tapar", "Tapar las caras (en false pasa todo, pero sigue mirando)", TRUE, rw));
    prop(PROP_ESTILO, g_param_spec_string("estilo", "Estilo", "pixelar | color", "pixelar", rw));
    prop(PROP_COLOR, g_param_spec_uint("color", "Color", "ARGB: el del estilo «color» y el del cuadro entero", 0, G_MAXUINT, 0xFF20242C, rw));
    prop(PROP_DEMORA, g_param_spec_int("demora-ms", "Demora", "Cuánto después sale la imagen (lo que se mira para adelante)", 100, 3000, 400, rw));
    prop(PROP_FPS, g_param_spec_double("fps", "Miradas por segundo", "Cuántas veces por segundo mira el detector", 2, 30, 8, rw));
    prop(PROP_DETALLE, g_param_spec_int("detalle", "Detalle", "1: el cuadro entero. 2: además en cuatro partes, para caras lejanas (cuesta cinco veces más)", 1, 2, 1, rw));
    prop(PROP_CONFIANZA, g_param_spec_double("confianza", "Confianza", "Desde qué seguridad se da por cara (menos: tapa más, también lo que no es)", 0.1, 1, 0.5, rw));
    prop(PROP_SOSTENER, g_param_spec_int("sostener-ms", "Sostener", "Cuánto se sigue tapando una cara que se perdió", 0, 10000, 1500, rw));
    prop(PROP_MARGEN, g_param_spec_double("margen", "Margen", "Cuánto se agranda cada lado, en caras", 0, 2, 0.35, rw));
    prop(PROP_LIBRES, g_param_spec_string("libres", "Zonas que se ven", "x,y,ancho,alto;… en fracciones: ahí no se tapa", "", rw));
    prop(PROP_TAPADAS, g_param_spec_string("tapadas", "Zonas que se tapan igual", "Lo que está encima de una zona que se ve", "", rw));
    prop(PROP_QUIENES, g_param_spec_string("quienes", "A quiénes", "todos | chicos (los adultos se ven: se equivoca seguido)", "todos", rw));
    prop(PROP_CARAS, g_param_spec_string("caras", "Caras que se ven", "[[128 números], …] (los vectores de SFace de Personas)", "", rw));
    prop(PROP_DETECTOR, g_param_spec_string("detector", "Detector", "auto | vision (Mac) | yunet", "auto", rw));
    prop(PROP_MODELOS, g_param_spec_string("modelos", "Modelos", "La carpeta de yunet.onnx, sface.onnx y edad.onnx (vacío: la del programa)", "", rw));
    prop(PROP_ESPERAR, g_param_spec_boolean("esperar", "Esperar", "Espera al detector (para un archivo; en vivo, no)", FALSE, rw));
    prop(PROP_FALLA, g_param_spec_int("simular-falla-ms", "Simular una falla", "Para las pruebas: cada mirada tarda esto de más", 0, 60000, 0, rw));
    prop(PROP_ESTADO, g_param_spec_string("estado", "Estado", "JSON", "", static_cast<GParamFlags>(G_PARAM_READABLE | G_PARAM_STATIC_STRINGS)));
    gst_element_class_add_static_pad_template(GST_ELEMENT_CLASS(k), &tSink);
    gst_element_class_add_static_pad_template(GST_ELEMENT_CLASS(k), &tSrc);
    gst_element_class_set_static_metadata(GST_ELEMENT_CLASS(k), "Ocultar rostros", "Filter/Effect/Video",
                                          "Tapa las caras de lo que se publica; ante una falla, tapa el cuadro entero", "Broadcast Appliance");
}

static void ba_ocultar_init(BaOcultar* self) {
    self->st = new Estado();
    self->st->oc.poner(self->st->ajustes);
    self->sink = gst_pad_new_from_static_template(&tSink, "sink");
    gst_pad_set_chain_function(self->sink, alCuadro);
    gst_pad_set_event_function(self->sink, alEvento);
    GST_PAD_SET_PROXY_CAPS(self->sink);
    gst_element_add_pad(GST_ELEMENT(self), self->sink);
    self->src = gst_pad_new_from_static_template(&tSrc, "src");
    gst_pad_set_query_function(self->src, alConsultar);
    GST_PAD_SET_PROXY_CAPS(self->src);
    gst_element_add_pad(GST_ELEMENT(self), self->src);
}

extern "C" gboolean ba_registrar_ocultar(GstPlugin* p) {
    if (const gchar* f = gst_plugin_get_filename(p)) {
        gchar* d = g_path_get_dirname(f);
        gchar* m = g_build_filename(d, "..", "data", "rostros", nullptr);
        gModelos = m;
        g_free(m);
        g_free(d);
    }
    return gst_element_register(p, "baocultar", GST_RANK_NONE, BA_TYPE_OCULTAR);
}
