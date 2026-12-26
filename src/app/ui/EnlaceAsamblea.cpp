// src/app/ui/EnlaceAsamblea.cpp — ver EnlaceAsamblea.hpp
#include "ui/EnlaceAsamblea.hpp"

#include <QPointer>
#include <QScopedValueRollback>

#include <optional>

#include "evento/Padron.hpp"
#include "sala/VotacionSala.hpp"
#include "ui/EventoAbierto.hpp"
#include "ui/EventoViewModel.hpp"
#include "ui/OficioViewModel.hpp"
#include "ui/PadronViewModel.hpp"

namespace ba::app {
using json = nlohmann::json;

EnlaceAsamblea::EnlaceAsamblea(OficioViewModel& oficio, EventoViewModel& evento, sala::VotacionSala& urna, QObject* parent)
    : QObject(parent), oficio_(oficio), evento_(evento), urna_(urna) {
    connect(&oficio_, &OficioViewModel::cambioDatos, this, [this](const QString& accion) {
        if (accion != QLatin1String("padron") && accion != QLatin1String("votando") && accion != QLatin1String("conectados") && accion != QLatin1String("cadena")) deLaAsamblea();
        if (accion == QLatin1String("constituir") || accion == QLatin1String("cerrar")) revisarUrna();
    });
    connect(&evento_.padronVm(), &PadronViewModel::padronChanged, this, &EnlaceAsamblea::delPadron);
    urna_.setMiembros([this]() -> std::optional<json> {
        if (!hayMiembros()) return std::nullopt;
        return oficio_.vistaJson().value(json::json_pointer("/privado/urna"), json::object());
    });
    urna_.setAlCerrar([this](const json& votacion) {
        if (oficio_.tipo() != QLatin1String("acreditacion")) return;
        // Si la asamblea no la acepta, no se pierde en silencio: queda guardada con el motivo, la ventana
        // lo muestra y se puede reintentar.
        if (const std::string e = oficio_.aplicar("votacion", {{"votacion", votacion}}); !e.empty())
            oficio_.aplicar("no_entro", {{"votacion", votacion}, {"error", e}, {"sinDeshacer", true}});
    });
    // Cuántos van, para la escena y la página: sale de la misma urna que mira la ventana.
    urna_.setAlVotar([this](const json& votacion) {
        if (oficio_.tipo() != QLatin1String("acreditacion")) return;
        const json regla = votacion.value("regla", json::object());
        oficio_.aplicar("votando", {{"asunto", regla.is_object() ? regla.value("asunto", std::string()) : std::string()},
                                    {"votaron", votacion.value("votaron", 0)},
                                    {"presentes", votacion.value("presentes", 0)},
                                    {"sinDeshacer", true}});
    });
    delPadron();
}

EnlaceAsamblea::~EnlaceAsamblea() {
    urna_.setMiembros({});
    urna_.setAlCerrar({});
    urna_.setAlVotar({});
}

bool EnlaceAsamblea::hayMiembros() const {
    return oficio_.tipo() == QLatin1String("acreditacion") && !oficio_.datos().value("miembros", json::array()).empty();
}

void EnlaceAsamblea::deLaAsamblea() {
    if (copiando_ || oficio_.tipo() != QLatin1String("acreditacion")) return;
    const QScopedValueRollback<bool> no(copiando_, true);
    const json miembros = oficio_.datos().value("miembros", json::array());
    de_ = evento_.eventoAbierto().dir();
    // Los códigos los da el padrón. Sin un evento abierto, uno de paso.
    json gente;
    if (evento_.eventoAbierto().hay()) {
        evento_.padronVm().tomarMiembros(miembros);
        gente = evento_.padronVm().modelo().aJson()["gente"];
    } else {
        evento::Padron p;
        p.tomarMiembros(miembros, 0);
        gente = p.aJson()["gente"];
    }
    oficio_.aplicar("padron", {{"gente", gente}});
    urna_.padronCambio({});
}

void EnlaceAsamblea::delPadron() {
    if (copiando_ || oficio_.tipo() != QLatin1String("acreditacion")) return;
    // Otro evento (o recién se abre): manda la lista de la asamblea, si la hay. Y sin evento no hay
    // padrón: una lista vacía no quiere decir que no haya nadie.
    if (!evento_.eventoAbierto().hay() || evento_.eventoAbierto().dir() != de_) {
        if (hayMiembros()) {
            deLaAsamblea();
            return revisarUrna();
        }
        if (!evento_.eventoAbierto().hay()) return;
        de_ = evento_.eventoAbierto().dir();
        revisarUrna();
    }
    {
        const QScopedValueRollback<bool> no(copiando_, true);
        oficio_.aplicar("padron", {{"gente", evento_.padronVm().modelo().aJson()["gente"]}});
    }
    for (const json& x : oficio_.datos().value("miembros", json::array()))
        if (!x.value("presente", false) && x.value("diceMs", std::int64_t{0}) > 0) return deLaAsamblea();
    urna_.padronCambio({});
}

void EnlaceAsamblea::revisarUrna() {
    if (!evento_.eventoAbierto().hay()) return;
    urna_.ver(true, [yo = QPointer<EnlaceAsamblea>(this)](const std::string& err, const json& r) {
        if (!yo || !err.empty() || !r.is_object() || !r.contains("cadena") || yo->oficio_.tipo() != QLatin1String("acreditacion")) return;
        // Además de intacta, completa: la última que se vio la vez anterior tiene que seguir ahí, con su
        // huella (un final borrado deja la cadena intacta). Es Votacion::cadenaCompleta, que acá no se enlaza.
        // Solo se compara con la misma cadena (la misma primera): recién abierto otro evento, la urna puede
        // traer todavía la del anterior, o ninguna, y eso no es un final borrado.
        const json historial = r.value("historial", json::array());
        const json fin = yo->oficio_.datos().value("cadenaFin", json());
        const auto huella = [](const json& e) { return e.is_object() ? e.value("huella", std::string()) : std::string(); };
        const bool misma = historial.is_array() && !historial.empty() &&
                           (!fin.is_object() || fin.value("primera", std::string()).empty() || huella(historial.front()) == fin.value("primera", std::string()));
        bool completa = true;
        if (misma && fin.is_object() && fin.value("n", 0) > 0) {
            completa = false;
            for (const json& h : historial)
                if (h.is_object() && h.value("n", 0) == fin.value("n", 0)) completa = huella(h) == fin.value("huella", std::string());
        }
        json cadena{{"intacta", r["cadena"]}, {"completa", completa}, {"sinDeshacer", true}};
        if (misma && historial.back().is_object())
            cadena["n"] = historial.back().value("n", 0), cadena["huella"] = huella(historial.back()), cadena["primera"] = huella(historial.front());
        yo->oficio_.aplicar("cadena", cadena);
        // La asamblea figura votando y la urna ya no tiene esa formal abierta (otra la reemplazó, o se cerró
        // sin que llegara el aviso): se busca en el historial y se anota; si no entra, queda el cartel. Y se
        // destraba, para poder seguir.
        const json votando = yo->oficio_.datos().value("votando", json());
        const json ahora = r.value("votacion", json::object());
        if (!votando.is_object() || (ahora.value("abierta", false) && ahora.value("modo", std::string()) == "formal")) return;
        const std::string asunto = votando.value("asunto", std::string());
        json archivada;
        for (const json& h : r.value("historial", json::array()))
            if (h.is_object() && h.value("modo", std::string()) == "formal" && h.value("regla", json::object()).is_object() &&
                h.value("regla", json::object()).value("asunto", std::string()) == asunto)
                archivada = h;
        if (archivada.is_object())
            if (const std::string e = yo->oficio_.aplicar("votacion", {{"votacion", archivada}}); !e.empty())
                yo->oficio_.aplicar("no_entro", {{"votacion", archivada}, {"error", e}, {"sinDeshacer", true}});
        yo->oficio_.aplicar("votando", {{"asunto", ""}, {"sinDeshacer", true}});
    });
}

} // namespace ba::app

#include "moc_EnlaceAsamblea.cpp"
