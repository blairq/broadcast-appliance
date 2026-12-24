// src/app/emision/SeguridadAire.cpp — ver el .hpp

#include "emision/SeguridadAire.hpp"

#include "arranque/RuntimeMotor.hpp"
#include "i18n/I18nTexto.hpp"

namespace ba::app::emision {

SeguridadAire::SeguridadAire(AppRuntime& rt) : rt_(rt) {}

void SeguridadAire::guardar() {
    // Es estado de aire: la sección de las salidas del documento de aire (F3-04). El
    // runtime la vuelve a poner con lo que dice el motor; la escribe el dueño del documento.
    // Y la foto del motor (lo que muestra la interfaz) se rearma.
    rt_.aireCambio();
}

std::string SeguridadAire::ftb(bool activar, int ms, const std::string& audio, const std::string& salida) {
    if (audio != "bajar" && audio != "mantener") return ba::i18n::traducir("emision", "audio: bajar o mantener");
    const TurnoMotor::Guarda turno(rt_.engine().turno()); // el negro y su lugar en el documento, juntos
    if (!rt_.engine().ftb(activar, ms, audio == "bajar", salida)) return rt_.engine().lastError();
    guardar();
    return {};
}

std::string SeguridadAire::placa(bool activar, const std::string& texto, const std::string& imagen, int ms,
                                 const std::string& salida, const std::string& audio,
                                 const salidas::ReglasAire::Dueno& dueno) {
    if (audio != "bajar" && audio != "mantener") return ba::i18n::traducir("emision", "audio: bajar o mantener");
    const TurnoMotor::Guarda turno(rt_.engine().turno());
    const std::string id = rt_.engine().idDeSalida(salida);
    if (std::string porque = rt_.reglasAire().placaTomada(id, dueno.quien); !porque.empty()) return porque;
    if (!rt_.engine().placa(activar, texto, imagen, ms, salida, audio == "bajar")) return rt_.engine().lastError();
    salidas::ReglasAire::Dueno d = activar ? dueno : salidas::ReglasAire::Dueno{};
    d.calla = audio == "bajar";
    rt_.reglasAire().tomarPlaca(id, std::move(d));
    guardar();
    return {};
}

void SeguridadAire::soltarPlaca(const std::string& quien, const std::string& salida) {
    const TurnoMotor::Guarda turno(rt_.engine().turno());
    const std::string id = rt_.engine().idDeSalida(salida);
    if (rt_.reglasAire().duenoDePlaca(id).quien != quien) return;
    rt_.reglasAire().tomarPlaca(id, {});
    guardar();
}

std::string SeguridadAire::heredarPlaca(const std::string& salida) {
    const std::string tapada = rt_.reglasAire().salidaTapada();
    if (tapada.empty()) return {};
    const nlohmann::json p = rt_.engine().estadoPlaca(tapada);
    return placa(true, p.value("placa_texto", std::string()), p.value("placa_imagen", std::string()), 0, salida,
                 p.value("placa_audio", false) ? "bajar" : "mantener", rt_.reglasAire().duenoDePlaca(tapada));
}

nlohmann::json SeguridadAire::estado(const std::string& salida) const {
    nlohmann::json e = rt_.engine().estadoPlaca(salida);
    e["placa_porque"] = rt_.reglasAire().duenoDePlaca(rt_.engine().idDeSalida(salida)).porque;
    return e;
}

} // namespace ba::app::emision
