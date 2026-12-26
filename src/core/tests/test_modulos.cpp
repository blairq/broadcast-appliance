// ============================================================================
// src/core/tests/test_modulos.cpp — el registro de módulos (modulos/Modulos.hpp)
//
//   1. El catálogo cierra: ids únicos, dependencias que existen, nada de dos dueños.
//   2. Apagar arrastra a los que dependen; prender, a lo que hace falta.
//   3. Los perfiles están normalizados y se reconocen; «completa» no apaga nada.
//   4. Sin archivo, roto o con un id desconocido: todo prendido (y con aviso si había algo).
//   5. Ida y vuelta; lo que se cambia queda pendiente y no toca esta corrida.
//   7. Los excluidos al compilar: con sus dependientes; de fábrica, ninguno.
//   6. Cada herramienta declarada existe en docs/mcp.json.
// ============================================================================
#include "RutasPrueba.h"
#include "modulos/Modulos.hpp"
#include "programa/Programa.hpp"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>

namespace {
int g_fallos = 0;
#define CHECK(cond, msg)                                                                                     \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            std::printf("FALLO: %s (%s, linea %d)\n", std::string(msg).c_str(), #cond, __LINE__);            \
            ++g_fallos;                                                                                      \
        }                                                                                                    \
    } while (0)

void escribir(const std::filesystem::path& p, const char* txt) { std::ofstream(p, std::ios::trunc) << txt; }
} // namespace

int main() {
    using namespace ba::modulos;
    namespace fs = std::filesystem;

    std::map<std::string, std::string> duenio;
    std::set<std::string> ids;
    for (const Modulo& m : catalogo()) {
        CHECK(ids.insert(m.id).second, std::string("1: id repetido ") + m.id);
        for (const auto& d : m.dependeDe) CHECK(porId(d) != nullptr && d != m.id, std::string("1: dependencia de ") + m.id);
        for (const auto* v : {&m.paginas, &m.tarjetas, &m.herramientas})
            for (const auto& x : *v) CHECK(!x.empty(), std::string("1: vacío en ") + m.id);
        for (const auto& x : m.paginas) CHECK(duenio.emplace("p:" + x, m.id).second, "1: página con dos dueños " + x);
        for (const auto& x : m.tarjetas) CHECK(duenio.emplace("t:" + x, m.id).second, "1: tarjeta con dos dueños " + x);
    }
    CHECK(dePagina("dashboard").empty() && dePagina("configuracion").empty() && dePagina("salidas").empty(), "1: el núcleo no es de nadie");
    CHECK(dePagina("asamblea") == "asamblea" && deTarjeta("carrusel") == "carruseles" && deTarjeta("mixer").empty(), "1: dueños");
    CHECK(deHerramienta("totem_crear") == "totems" && deHerramienta("record_start").empty() && deHerramienta("superres_plugins").empty(),
          "1: herramientas");

    if (ba::programa::esLaCompleta()) CHECK(excluidos().empty(), "7: a la completa no le falta ninguno");
    CHECK((deLista("asistente,no_existe,pruebas") == Apagados{"agentes", "asistente", "atencion", "pruebas", "totems"}), "7: la lista de CMake");
    CHECK(deLista("").empty(), "7: vacía, ninguno");

    Apagados a;
    CHECK((apagar(a, "asistente") == std::vector<std::string>{"agentes", "asistente", "atencion", "totems"}), "2: arrastra a los que dependen");
    CHECK(apagar(a, "asistente").empty() && apagar(a, "no_existe").empty(), "2: repetido o inexistente, nada");
    CHECK((prender(a, "totems") == std::vector<std::string>{"asistente", "totems"}), "2: prende lo que necesita");
    CHECK((a == Apagados{"agentes", "atencion"}), "2: los demás siguen apagados");

    for (const Perfil& p : perfiles()) {
        CHECK(normalizar(p.apagados) == p.apagados, std::string("3: perfil sin normalizar ") + p.id);
        for (const auto& x : p.apagados) CHECK(porId(x) != nullptr, "3: id de perfil " + x);
        CHECK(perfilDe(p.apagados) == p.id, std::string("3: se reconoce ") + p.id);
    }
    CHECK(perfilPorId("completa")->apagados.empty() && perfilPorId("switcher")->apagados.size() == catalogo().size(), "3: extremos");
    CHECK(perfilDe({"qr"}) == "a_medida", "3: a medida");

    const fs::path dir = fs::temp_directory_path() / ("ba-modulos-" + std::to_string(std::hash<std::string>{}(fs::current_path().string())));
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path f = dir / "Config" / "modulos.json", g = dir / "roto.json";
    std::string aviso = "x";
    CHECK(leer(f, &aviso).empty() && aviso.empty(), "4: ausente, sin aviso");
    for (const char* malo : {"{", "[]", "{}", R"({"apagados": "qr"})", R"({"apagados": ["qr", "inventado"]})", R"({"apagados": [3]})",
                             R"({"perfil": "inventado"})"}) {
        escribir(g, malo);
        CHECK(leer(g, &aviso).empty() && !aviso.empty(), std::string("4: todo prendido y avisa: ") + malo);
    }
    escribir(g, R"({"perfil": "switcher"})");
    CHECK(leer(g, &aviso) == perfilPorId("switcher")->apagados && aviso.empty(), "4: solo el perfil");
    escribir(g, R"({"apagados": ["asistente"], "perfil": "completa"})");
    CHECK(leer(g).count("totems") == 1, "4: manda «apagados», normalizado");

    // Con «qr», «personas» y «totems» adentro; a una versión que excluye módulos le toca lo de abajo.
    if (excluidos().empty()) {
        CHECK(prendido("qr") && !pendienteDeReinicio(), "5: sin iniciar, todo prendido");
        CHECK(guardar(f, {"personas"}) && leer(f) == Apagados({"personas", "totems"}), "5: ida y vuelta");
        CHECK(iniciar(f).empty() && !prendido("totems") && prendido("qr") && prendido("no_existe"), "5: lo de esta corrida");
        CHECK(ponerParaDespues({"qr"}) && pendienteDeReinicio() && prendido("qr") && !prendido("personas"), "5: el cambio espera");
        CHECK(apagadosGuardados() == Apagados{"qr"} && leer(f) == Apagados{"qr"}, "5: y quedó guardado");
        CHECK(ponerParaDespues({"personas"}) && !pendienteDeReinicio(), "5: volver atrás no pide reinicio");
    } else {
        CHECK(guardar(f, {}) && iniciar(f).empty(), "5: nada guardado");
        for (const std::string& x : excluidos()) CHECK(!prendido(x), "7: el que no viene, apagado: " + x);
        CHECK(ponerParaDespues({}) && !prendido(*excluidos().begin()), "7: y no se puede prender");
    }
    fs::remove_all(dir);

    const char* inventario = ba_prueba_fuente("docs/mcp.json");
    CHECK(inventario != nullptr, "6: docs/mcp.json");
    if (inventario != nullptr) {
        std::ifstream in(inventario);
        const auto j = nlohmann::json::parse(in, nullptr, false);
        std::set<std::string> nombres;
        for (const auto& h : j.value("herramientas", nlohmann::json::array())) nombres.insert(h.value("nombre", ""));
        CHECK(nombres.size() > 500, "6: el inventario se leyó");
        for (const Modulo& m : catalogo())
            for (const std::string& fam : m.herramientas) {
                bool hay = false;
                for (const auto& n : nombres) hay = hay || (fam.back() == '_' ? n.rfind(fam, 0) == 0 : n == fam);
                CHECK(hay, std::string("6: ") + m.id + " declara «" + fam + "» y no existe");
            }
    }
    if (g_fallos == 0) std::printf("test_modulos: OK\n");
    return g_fallos == 0 ? 0 : 1;
}
