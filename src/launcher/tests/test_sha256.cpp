// test_sha256.cpp
//
// Pruebas unitarias del SHA-256 del launcher (Sha256.hpp), el que verifica el
// bundle contra manifest.json. Sin framework externo: es un main() que
// devuelve 0 si todo pasa y 1 si algo falla (lo registra CTest).
//
// Casos: los vectores de prueba de FIPS 180-4 (vacio, "abc", el de 448 bits y
// un millon de 'a', que cruza muchos bloques) y hashFile() sobre un archivo,
// que es como lo usa Integrity. Hasta este test el hash salia distinto al de
// sha256sum y la verificacion de integridad fallaba siempre.

#include "Integrity.hpp"
#include "Sha256.hpp"

#include <atomic>
#include <vector>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using ba::launcher::Sha256;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                                          \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (linea %d)\n", #cond, __LINE__);                                          \
            ++g_failures;                                                                                    \
        }                                                                                                    \
    } while (0)

std::string hex(const std::string& msg) {
    Sha256 sh;
    sh.update(msg.data(), msg.size());
    const auto d = sh.digest();
    static const char* hexd = "0123456789abcdef";
    std::string out;
    for (unsigned char b : d) {
        out.push_back(hexd[b >> 4]);
        out.push_back(hexd[b & 0xF]);
    }
    return out;
}

} // namespace

int main() {
    CHECK(hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(hex(std::string(1000000, 'a')) ==
          "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    // hashFile: el camino que usa la verificacion de integridad.
    const auto path = std::filesystem::temp_directory_path() / "ba_test_sha256.bin";
    {
        std::ofstream out(path, std::ios::binary);
        out << "abc";
    }
    CHECK(Sha256::hashFile(path.wstring()) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::filesystem::remove(path);
    CHECK(Sha256::hashFile(path.wstring()).empty()); // ausente -> vacio

    // Una ruta del manifest con tilde («Sesión»): en Windows se copiaba byte por
    // byte a la forma ancha y el archivo «no existía» (una instalación nueva
    // arrancaba con la pantalla de integridad). Corre también en la batería de
    // Windows, que es donde se notaba.
    {
        const std::u8string u8 = (std::filesystem::temp_directory_path() / "ba_test_integridad").u8string();
        const std::string u8raiz(u8.begin(), u8.end());
        const std::filesystem::path raiz(u8);
        std::filesystem::remove_all(raiz);
        const std::filesystem::path dir = raiz / std::filesystem::path(u8"Sesión-ordinaria");
        std::filesystem::create_directories(dir);
        {
            std::ofstream out(dir / "evento.json", std::ios::binary);
            out << "abc";
        }
        {
            std::ofstream m(raiz / "manifest.json", std::ios::binary);
            m << "{ \"files\": [ { \"path\": \"" << reinterpret_cast<const char*>(u8"Sesión-ordinaria/evento.json")
              << "\", \"sha256\": \"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\" } ] }";
        }
        const ba::launcher::IntegrityReport r = ba::launcher::Integrity::verify(fromUtf8Path(u8raiz));
        CHECK(r.ok);
        CHECK(r.checked >= 1);
        CHECK(r.missing == 0);
        std::filesystem::remove_all(raiz);
    }

    // El caché: lo recién leído no se relee, lo de hace mucho sí (sin tirar el resto) y una
    // verificación cortada no pierde lo que ya estaba.
    {
        using ba::launcher::Integrity;
        namespace fs = std::filesystem;
        const fs::path raiz = fs::temp_directory_path() / "ba_test_integridad_cache";
        fs::remove_all(raiz);
        fs::create_directories(raiz);
        const std::string sha = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        std::string lista;
        for (const char* n : {"a", "b", "c"}) {
            std::ofstream(raiz / n, std::ios::binary) << "abc";
            lista += std::string(lista.empty() ? "" : ",") + "{\"path\":\"" + n + "\",\"sha256\":\"" + sha + "\"}";
        }
        std::ofstream(raiz / "manifest.json", std::ios::binary) << "{\"files\":[" << lista << "]}";
        const fs::path cache = raiz / "Cache" / "integridad.txt";
        const auto completa = [&](const std::atomic<bool>* parar = nullptr) {
            return Integrity::verify(raiz.wstring(), cache, 1, Integrity::Modo::Completa, parar);
        };
        const auto lineas = [&]() {
            std::vector<std::string> v;
            std::ifstream in(cache, std::ios::binary);
            for (std::string l; std::getline(in, l);) v.push_back(l);
            return v;
        };
        CHECK(completa().hashed == 3);
        Integrity::guardarCache(cache);
        CHECK(lineas().size() == 3);
        CHECK(completa().hashed == 0);
        // Dos líneas de las de antes (sin cuándo se leyó): valen para arrancar y se releen en el fondo.
        auto viejas = lineas();
        {
            std::ofstream out(cache, std::ios::binary | std::ios::trunc);
            for (std::size_t i = 0; i < viejas.size(); ++i) {
                std::string l = viejas[i];
                if (i < 2) {
                    const auto ultimo = l.rfind('\t');
                    const auto antes = l.rfind('\t', ultimo - 1);
                    l.erase(antes, ultimo - antes);
                }
                out << l << "\n";
            }
        }
        const auto rapida = Integrity::verify(raiz.wstring(), cache, 1, Integrity::Modo::Rapida);
        CHECK(rapida.ok && rapida.pendientes == 0 && rapida.hashed == 0);
        // Cortada antes de empezar: no lee nada y el caché sigue entero.
        const std::atomic<bool> parar{true};
        CHECK(completa(&parar).checked == 0);
        Integrity::guardarCache(cache);
        CHECK(lineas().size() == 3);
        CHECK(completa().hashed == 2);
        Integrity::guardarCache(cache);
        CHECK(completa().hashed == 0);
        fs::remove_all(raiz);
    }

    if (g_failures == 0) {
        std::printf("test_sha256: OK\n");
        return 0;
    }
    std::printf("test_sha256: %d fallo(s)\n", g_failures);
    return 1;
}
