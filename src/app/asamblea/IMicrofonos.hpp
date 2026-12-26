// SPDX-License-Identifier: GPL-2.0-or-later
//
// Lo que el asistente puede hacer con los micrófonos de mesa, sin conocer a quien lo hace
// (asamblea/MicrofonosSala) ni nada de Qt: lo usan las herramientas microfonos_* (mcp/McpMicrofonosTools.cpp).
// Las acciones devuelven "" o por qué no, para mostrar.
#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace ba::app::asamblea {

class IMicrofonos {
   public:
    using json = nlohmann::json;
    virtual ~IMicrofonos() = default;
    /// El estado recién calculado (ver MicrofonosSala::estado): el plugin lo pide apenas cambia un asiento.
    virtual json alDia() = 0;
    /// {como: red | cable | ejemplo | siempre, donde?, velocidad?, protocolo?}. Un equipo de verdad se
    /// conecta escuchando; `manejar` lo deja abrir y cerrar. `persona`: ver ConferenciaDcn::conectar.
    virtual std::string conectar(const json& c, bool persona = false) = 0;
    virtual std::string desconectar() = 0;
    /// ¿El programa puede abrir y cerrar micrófonos?
    virtual std::string manejar(bool si) = 0;
    /// De quién es un micrófono: {unidad, banca} o, sin bancas, {unidad, nombre, cargo?}. Sin nadie, lo suelta.
    virtual std::string asignar(const json& a) = 0;
    /// El próximo botón que se apriete en el salón es el de {banca} o {nombre, cargo?}; {todas: true}, el de
    /// cada banca sin micrófono, una por una. {} deja de esperar.
    virtual std::string esperar(const json& a) = 0;
    /// El asiento de {banca | nombre | unidad}, o "" si no tiene micrófono.
    virtual std::string lugarDe(const json& a) const = 0;
    virtual std::string camara(const std::string& banca, const std::string& camara, const std::string& posicion) = 0;
    /// {modo: mano | avisa | solo, rotulo?, camara?}.
    virtual std::string configurar(const json& c) = 0;
    /// Mientras se prueba, un micrófono que se abre se marca y dice qué haría; nada cambia en lo que sale.
    virtual std::string probar(bool si) = 0;
    /// Con el equipo de ejemplo, aprieta el botón de ese micrófono.
    virtual std::string apretar(int unidad) = 0;
    virtual std::string darPalabra(const std::string& banca) = 0;
    virtual void descartar() = 0;
};

} // namespace ba::app::asamblea
