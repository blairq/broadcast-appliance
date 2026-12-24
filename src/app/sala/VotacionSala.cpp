// src/app/sala/VotacionSala.cpp — la votación de la sala (ver el .hpp)

#include "sala/VotacionSala.hpp"

#include "i18n/I18nTexto.hpp"


namespace ba::app::sala {

VotacionSala::VotacionSala(ConferenceClient& sala, Votantes votantes, Evento evento)
    : sala_(sala), votantes_(std::move(votantes)), evento_(std::move(evento)) {}

std::string VotacionSala::abrir(const std::string& pregunta, const std::vector<std::string>& opcionesPedidas,
                                const std::string& modo, bool secreta, bool enVivo, Listo listo,
                                const nlohmann::json& regla) {
    nlohmann::json opciones = nlohmann::json::array();
    for (const std::string& o : opcionesPedidas) {
        std::string t = o;
        t.erase(0, t.find_first_not_of(" \t"));
        t.erase(t.find_last_not_of(" \t") + 1);
        if (!t.empty()) opciones.push_back(t);
    }
    if (opciones.size() < 2)
        return ba::i18n::traducir("sala", "Hacen falta al menos dos opciones: con una sola no hay nada que decidir.");
    if (opciones.size() > kMaxOpciones)
        return ba::i18n::llenar(ba::i18n::traducir("sala", "Van hasta diez opciones y hay %1: sacá %2."),
                                {std::to_string(opciones.size()), std::to_string(opciones.size() - kMaxOpciones)});
    // Abrir otra encima de una formal la archivaba sin que la asamblea se enterara: sus votos no
    // llegaban al acta y quedaba «votando» sin urna. Primero se cierra, la pida quien la pida.
    if (*formalAbierta_)
        return ba::i18n::llenar(ba::i18n::traducir("sala", "Está abierta la votación «%1»: cerrala antes de abrir otra."),
                                {*preguntaFormal_});
    if (modo != "encuesta" && modo != "formal") return ba::i18n::traducir("sala", "modo: encuesta o formal");
    nlohmann::json cuerpo{{"accion", "abrir"}, {"pregunta", pregunta}, {"opciones", opciones},
                          {"modo", modo},      {"secreta", secreta},   {"enVivo", enVivo}};
    if (evento_) cuerpo["evento"] = evento_();
    if (modo == "formal") {
        const auto v = votantes();
        if (!v) return ba::i18n::traducir("sala", "Una votación formal necesita el padrón, y el padrón vive en el evento: abrí uno.");
        if (v->value("habilitados", nlohmann::json::array()).empty())
            return ba::i18n::traducir("sala", "No hay nadie con derecho a voto y presente en el padrón (hace falta «vota» y "
                                              "estado «llegó»). Una votación formal donde nadie puede votar da un resultado "
                                              "que parece válido.");
        cuerpo.update(*v);
        cuerpo["vinculante"] = !regla.is_object() || regla.value("vinculante", true);
        cuerpo["regla"] = regla.is_object() ? regla : nlohmann::json::object();
    }
    pedir(sala_, "POST", "/api/v1/votacion", cuerpo, mirando(std::move(listo)));
    return {};
}

std::optional<nlohmann::json> VotacionSala::votantes() const {
    if (miembros_)
        if (auto m = miembros_()) return m;
    return votantes_ ? votantes_() : std::nullopt;
}

VotacionSala::Listo VotacionSala::mirando(Listo listo) {
    return [formal = formalAbierta_, pregunta = preguntaFormal_, alCerrar = alCerrar_, alVotar = alVotar_,
            listo = std::move(listo)](const std::string& err, const nlohmann::json& r) {
        if (err.empty() && r.is_object() && r.contains("votacion") && r["votacion"].is_object()) {
            const nlohmann::json& v = r["votacion"];
            *formal = v.value("abierta", false) && v.value("modo", std::string()) == "formal";
            *pregunta = *formal && v.contains("pregunta") && v["pregunta"].is_string() ? v["pregunta"].get<std::string>() : std::string();
            if (v.value("hubo", false) && v.value("modo", std::string()) == "formal" && v.value("vinculante", false))
                if (const auto& f = v.value("abierta", false) ? *alVotar : *alCerrar; f) f(v);
        }
        if (listo) listo(err, r);
    };
}

void VotacionSala::padronCambio(Listo listo) {
    if (!*formalAbierta_) return;
    const auto v = votantes();
    if (!v) return;
    nlohmann::json cuerpo = *v;
    cuerpo["accion"] = "habilitados";
    if (evento_) cuerpo["evento"] = evento_();
    pedir(sala_, "POST", "/api/v1/votacion", cuerpo, mirando(std::move(listo)));
}

void VotacionSala::cerrar(Listo listo) { pedir(sala_, "POST", "/api/v1/votacion", {{"accion", "cerrar"}}, mirando(std::move(listo))); }

void VotacionSala::setEnVivo(bool si, Listo listo) {
    pedir(sala_, "POST", "/api/v1/votacion", {{"accion", "en_vivo"}, {"si", si}}, mirando(std::move(listo)));
}

void VotacionSala::ver(bool historial, Listo listo) {
    pedir(sala_, "GET", historial ? "/api/v1/votacion?historial=1" : "/api/v1/votacion", {}, mirando(std::move(listo)));
}

} // namespace ba::app::sala
