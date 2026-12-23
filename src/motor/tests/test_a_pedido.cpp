// test_a_pedido.cpp — los plugins de GStreamer que se cargan recién cuando algo los pide
//
// Arma una raíz de GStreamer con unos pocos plugins del vendoreado y goom aparte, en la
// carpeta de los de a pedido: al iniciar no está en el registro, nombrarlo lo carga, el
// pipeline entrega cuadros, y los procesos hijos quedan apuntados a esa carpeta.

#include "APedido.hpp"
#include "Piezas.hpp"
#include "Reloj.hpp"
#include "platform/GstEntorno.hpp"
#include "platform/Paths.hpp"

#include <gst/gst.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {
int fallos = 0;
#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FALLO: %s (%s, linea %d)\n", msg, #cond, __LINE__);     \
            ++fallos;                                                            \
        }                                                                        \
    } while (0)

bool enElRegistro(const char* elemento) {
    GstElementFactory* f = gst_element_factory_find(elemento);
    if (f != nullptr) gst_object_unref(f);
    return f != nullptr;
}

bool copiar(const std::string& plugin, const fs::path& de, const fs::path& a) {
#if defined(_WIN32)
    const std::string archivo = "gst" + plugin + ".dll";
#elif defined(__APPLE__)
    const std::string archivo = "libgst" + plugin + ".dylib";
#else
    const std::string archivo = "libgst" + plugin + ".so";
#endif
    std::error_code ec;
    return fs::copy_file(de / archivo, a / archivo, ec);
}
} // namespace

int main() {
    const fs::path vendoreado = fs::path(BA_TEST_GST_RAIZ) / "lib" / "gstreamer-1.0";
    const fs::path dir = fs::temp_directory_path() /
                         ("ba-a-pedido-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path deSiempre = dir / "gst" / "lib" / "gstreamer-1.0", aPedido = dir / "gst" / "lib" / "gstreamer-1.0-a-pedido";
    fs::create_directories(deSiempre);
    fs::create_directories(aPedido);
    bool hay = copiar("goom", vendoreado, aPedido);
    for (const char* p : {"coreelements", "audiotestsrc", "audioconvert"}) hay = copiar(p, vendoreado, deSiempre) && hay;
    if (!hay) {
        std::printf("SKIP: sin GStreamer en %s\n", BA_TEST_GST_RAIZ);
        fs::remove_all(dir);
        return 77;
    }
    fs::copy_file(BA_TEST_A_PEDIDO, aPedido / "gst-a-pedido.json");
    ba::platform::ponerEntorno("BA_GST_RAIZ", dir / "gst");
    ba::platform::ponerEntorno(ba::platform::kDataRootEnv, dir / "datos");
    fs::create_directories(dir / "datos");

    std::string error;
    CHECK(ba::motor::iniciarGStreamer(&error), "GStreamer inicia");
    CHECK(enElRegistro("fakesink"), "los de siempre están en el registro");
    CHECK(!enElRegistro("goom"), "al iniciar, goom no se revisó");
    const auto& lista = ba::motor::elementosAPedido();
    CHECK(lista.size() == 1 && lista.count("goom") == 1 && lista.at("goom").clase == "Visualization",
          "a pedido: solo los que tienen su biblioteca, con su ficha");

    CHECK(ba::platform::leerEntorno("GST_PLUGIN_PATH_1_0") == aPedido.string(), "los hijos ven la carpeta");
    CHECK(fs::exists(fs::path(ba::platform::leerEntorno("GST_REGISTRY_1_0"))) &&
              ba::platform::leerEntorno("GST_REGISTRY_1_0").find("hijos") != std::string::npos,
          "los hijos usan otro registro, que parte del de la app");

    ba::motor::asegurarCadena("audiotestsrc goom=1 ! fakesink");
    CHECK(!enElRegistro("goom"), "una propiedad que se llama igual no lo carga");
    CHECK(!ba::motor::asegurarElemento("no-existe"), "uno que no existe");

    const std::string cadena = "audiotestsrc num-buffers=20 ! audioconvert ! goom ! fakesink name=s sync=false";
    ba::motor::asegurarCadena(cadena);
    CHECK(enElRegistro("goom"), "nombrarlo en una cadena lo carga");
    CHECK(ba::motor::hayFabrica("goom"), "hayFabrica lo ve");
    GError* e = nullptr;
    GstElement* p = gst_parse_launch(cadena.c_str(), &e);
    CHECK(e == nullptr, "la cadena se arma");
    g_clear_error(&e);
    if (p != nullptr) {
        gst_element_set_state(p, GST_STATE_PLAYING);
        GstBus* bus = gst_element_get_bus(p);
        GstMessage* m = gst_bus_timed_pop_filtered(bus, 10 * GST_SECOND, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));
        CHECK(m != nullptr && GST_MESSAGE_TYPE(m) == GST_MESSAGE_EOS, "la cadena entrega hasta el final");
        if (m != nullptr) gst_message_unref(m);
        gst_object_unref(bus);
        gst_element_set_state(p, GST_STATE_NULL);
        gst_object_unref(p);
    }
    std::error_code ec;
    fs::remove_all(dir, ec); // en Windows las DLL cargadas quedan (carpeta temporal)
    std::printf(fallos == 0 ? "OK\n" : "%d fallos\n", fallos);
    return fallos == 0 ? 0 : 1;
}
