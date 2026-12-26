// ============================================================================
// src/core/programa/Programa.cpp — ver Programa.hpp
// ============================================================================
#include "programa/Programa.hpp"

#include "BaPrograma.hpp" // <build>/generado, de cmake/BaVersion.cmake

#include <string_view>

namespace ba::programa {

const char* id() { return BA_PROGRAMA_ID; }
const char* nombre() { return BA_PROGRAMA_NOMBRE; }
const char* identificador() { return BA_PROGRAMA_IDENTIFICADOR; }
const char* repositorio() { return BA_PROGRAMA_REPOSITORIO; }
const char* interfaz() { return BA_PROGRAMA_QML; }
const char* asistente() { return BA_PROGRAMA_ASISTENTE; }

bool esLaCompleta() { return std::string_view(BA_PROGRAMA_ID) == "completa"; }

std::string propio(const std::string& base) { return esLaCompleta() ? base : base + "-" + BA_PROGRAMA_ID; }

std::string conNombre(std::string texto, const std::string& nombre) {
    static const std::string deFabrica = kNombreDeFabrica;
    if (nombre == deFabrica) return texto;
    for (std::size_t i = texto.find(deFabrica); i != std::string::npos;
         i = texto.find(deFabrica, i + nombre.size()))
        texto.replace(i, deFabrica.size(), nombre);
    return texto;
}

std::string conNombre(std::string texto) {
    static const bool igual = std::string_view(BA_PROGRAMA_NOMBRE) == kNombreDeFabrica;
    return igual ? texto : conNombre(std::move(texto), BA_PROGRAMA_NOMBRE);
}

} // namespace ba::programa
