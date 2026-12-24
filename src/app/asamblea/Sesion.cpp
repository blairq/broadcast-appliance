// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Sesion.hpp"
#include "asamblea/Quorum.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "i18n/I18nTexto.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace ba::app::asamblea {

using json = nlohmann::json;
using ba::i18n::llenar;
using ba::i18n::traducir;
using ba::i18n::traducirEvento;

namespace {
const std::set<std::string> kVotos{"afirmativo", "negativo", "abstencion", "no_participa"};

json aJson(const QVariantMap& m) {
    return json::parse(QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact).toStdString(), nullptr, false);
}

json vacia() {
    return {{"estado", "sin_abrir"}, {"desde_ms", 0}, {"abrio_ms", 0}, {"levanto_ms", 0}, {"vuelve_ms", 0},
            {"presentes", json::object()}, {"votacion", nullptr}, {"registro", json::array()}, {"quorum_anotado", -1}};
}

std::string hhmm(std::int64_t ms) { return QDateTime::fromMSecsSinceEpoch(ms).toString("HH:mm").toStdString(); }
} // namespace

Sesion::Sesion(const std::filesystem::path& datos, Ganchos g, QObject* parent)
    : QObject(parent), archivo_(datos / "Config" / "sesion-cuerpo.json"), g_(std::move(g)), datos_(vacia()) {
    datos_.update(config::leerObjeto(archivo_));
}

std::int64_t Sesion::ahora() const { return g_.ahora ? g_.ahora() : QDateTime::currentMSecsSinceEpoch(); }

json Sesion::conBanca() const {
    json out = json::array();
    for (const auto& i : g_.integrantes ? g_.integrantes() : json::array())
        if (!i.value("banca", std::string()).empty()) out.push_back(i);
    return out;
}

int Sesion::bancas() const { return static_cast<int>(conBanca().size()); }

std::string Sesion::nombreDe(const std::string& id) const {
    for (const auto& i : conBanca())
        if (i.value("id", std::string()) == id) return i.value("nombre", id);
    return id;
}

std::vector<std::string> Sesion::presentes() const {
    const std::vector<std::string> conectados = g_.conectados ? g_.conectados() : std::vector<std::string>{};
    std::vector<std::string> out;
    for (const auto& i : conBanca()) {
        const std::string id = i.value("id", std::string());
        if (datos_["presentes"].contains(id) || std::find(conectados.begin(), conectados.end(), id) != conectados.end())
            out.push_back(id);
    }
    return out;
}

void Sesion::anotar(const std::string& que, const std::string& detalle) {
    datos_["registro"].push_back({{"ms", ahora()}, {"que", que}, {"detalle", detalle}, {"presentes", presentes().size()}});
}

void Sesion::cambiado() {
    config::guardar(archivo_, datos_);
    emit cambio();
}

void Sesion::pasarA(const std::string& estado) {
    datos_["estado"] = estado;
    datos_["desde_ms"] = ahora();
    datos_["vuelve_ms"] = 0;
}

void Sesion::refrescar() {
    const std::string s = situacion();
    const int n = static_cast<int>(presentes().size());
    // El quórum de la sesión, cada vez que alguien entra o se va: solo con la sesión empezada.
    if (s != "sin_abrir" && s != "levantada" && datos_.value("quorum_anotado", -1) != n) {
        const json q = g_.quorum ? g_.quorum() : json::object();
        datos_["quorum_anotado"] = n;
        anotar(q.value("hay_quorum", false) ? "con_quorum" : "sin_quorum");
        config::guardar(archivo_, datos_);
    }
    emit cambio();
}

std::string Sesion::presente(const std::string& id, bool si) {
    const json l = conBanca();
    if (std::none_of(l.begin(), l.end(), [&](const json& i) { return i.value("id", std::string()) == id; }))
        return traducir("asamblea", "No es un integrante con banca.");
    if (datos_["presentes"].contains(id) == si) return {};
    if (si) datos_["presentes"][id] = ahora();
    else datos_["presentes"].erase(id);
    // El que se va en plena votación no vota: si no, su voto quedaba contado sin él.
    if (!si && datos_["votacion"].is_object()) datos_["votacion"]["votos"].erase(id);
    if (situacion() != "sin_abrir" && situacion() != "levantada") anotar(si ? "entra" : "sale", nombreDe(id));
    config::guardar(archivo_, datos_);
    refrescar();
    return {};
}

std::string Sesion::abrir(const std::string& sinQuorum) {
    if (situacion() == "levantada") return traducir("asamblea", "Esta sesión ya se levantó. Empezá una nueva.");
    if (situacion() != "sin_abrir") return traducir("asamblea", "La sesión ya está abierta.");
    const json q = g_.quorum ? g_.quorum() : json::object();
    if (!q.value("hay_quorum", false) && sinQuorum.empty())
        return llenar(traducir("asamblea", "No hay quórum: hay %1 presentes y hacen falta %2."),
                      {std::to_string(q.value("presentes", 0)), std::to_string(q.value("necesarios", 0))});
    pasarA("abierta");
    datos_["abrio_ms"] = ahora();
    datos_["quorum_anotado"] = static_cast<int>(presentes().size());
    anotar("abre", q.value("hay_quorum", false) ? std::string() : sinQuorum);
    cambiado();
    return {};
}

std::string Sesion::intermedio(int minutos) {
    if (situacion() != "abierta") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Hay una votación en curso: proclamala o anulala primero.");
    pasarA("intermedio");
    std::string texto = traducirEvento("asamblea", "Cuarto intermedio");
    if (minutos > 0) {
        datos_["vuelve_ms"] = ahora() + minutos * 60000LL;
        texto += "\n" + llenar(traducirEvento("asamblea", "Volvemos a las %1"), {hhmm(datos_["vuelve_ms"].get<std::int64_t>())});
    }
    anotar("intermedio");
    if (g_.tapar) g_.tapar(true, texto);
    cambiado();
    return {};
}

std::string Sesion::reservar(const std::string& motivo) {
    if (situacion() != "abierta" && situacion() != "intermedio") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Hay una votación en curso: proclamala o anulala primero.");
    if (motivo.empty()) return traducir("asamblea", "Falta el motivo: va al acta.");
    // Primero se tapa y después se cambia: entre las dos cosas no puede salir nada.
    if (g_.tapar) g_.tapar(true, traducirEvento("asamblea", "Sesión reservada") + "\n" +
                                     traducirEvento("asamblea", "La transmisión sigue cuando vuelva a ser pública"));
    if (g_.reservar) g_.reservar(true);
    pasarA("reservada");
    anotar("reservada", motivo);
    cambiado();
    return {};
}

std::string Sesion::reanudar() {
    const std::string s = situacion();
    if (s != "intermedio" && s != "reservada") return traducir("asamblea", "La sesión no está en pausa.");
    const bool eraReservada = s == "reservada";
    pasarA("abierta");
    anotar(eraReservada ? "publica" : "reanuda");
    if (eraReservada && g_.reservar) g_.reservar(false);
    if (g_.tapar) g_.tapar(false, {});
    cambiado();
    return {};
}

std::string Sesion::levantar() {
    const std::string s = situacion();
    if (s == "sin_abrir" || s == "levantada") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Hay una votación en curso: proclamala o anulala primero.");
    // Reservada, se levanta tapada: lo que se dice después tampoco es público.
    pasarA("levantada");
    datos_["levanto_ms"] = ahora();
    anotar("levanta");
    cambiado();
    return {};
}

std::string Sesion::nueva(bool conPendientes) {
    const std::string s = situacion();
    if (s != "sin_abrir" && s != "levantada") return traducir("asamblea", "Primero hay que levantar la sesión en curso.");
    const std::int64_t abrio = datos_.value("abrio_ms", 0LL);
    datos_ = vacia();
    cambiado();
    if (g_.deCero) g_.deCero(abrio, conPendientes);
    return {};
}

// --- La votación ----------------------------------------------------------------------

std::string Sesion::votacionAbrir(const json& v) {
    if (situacion() != "abierta" && situacion() != "reservada") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Ya hay una votación en curso.");
    const std::string asunto = v.value("asunto", std::string()), metodo = v.value("metodo", std::string("nominal"));
    if (asunto.empty()) return traducir("asamblea", "Falta qué se vota.");
    if (metodo != "nominal" && metodo != "mano" && metodo != "secreta")
        return traducir("asamblea", "método: nominal, mano o secreta");
    if (const std::string m = v.value("mayoria", std::string()); !m.empty() && !Quorum::existeMayoria(m))
        return traducir("asamblea", "mayoría desconocida");
    const json q = g_.quorum ? g_.quorum() : json::object();
    const std::string sinQuorum = v.value("sin_quorum", std::string());
    if (!q.value("hay_quorum", false) && sinQuorum.empty())
        return llenar(traducir("asamblea", "No hay quórum: hay %1 presentes y hacen falta %2."),
                      {std::to_string(q.value("presentes", 0)), std::to_string(q.value("necesarios", 0))});
    datos_["votacion"] = {{"asunto", asunto}, {"punto", v.value("punto", 0)}, {"metodo", metodo},
                          {"mayoria", v.value("mayoria", std::string())}, {"abrio_ms", ahora()},
                          {"votos", json::object()}, {"cuenta", json::object()}};
    anotar("votacion_abre", asunto + (sinQuorum.empty() ? "" : " (" + sinQuorum + ")"));
    // Reservada, no: el tema se vería en los celulares.
    if (metodo == "nominal" && !reservada() && g_.celulares) g_.celulares(asunto);
    cambiado();
    return {};
}

std::string Sesion::votar(const std::string& id, const std::string& voto, const std::string& por) {
    json& v = datos_["votacion"];
    if (!v.is_object()) return traducir("asamblea", "No hay una votación en curso.");
    if (v.value("metodo", std::string()) != "nominal") return traducir("asamblea", "En esta votación se cargan los totales.");
    if (!voto.empty() && !kVotos.count(voto)) return traducir("asamblea", "voto: afirmativo, negativo, abstencion o no_participa");
    const auto pr = presentes();
    if (std::find(pr.begin(), pr.end(), id) == pr.end())
        return llenar(traducir("asamblea", "%1 no está presente: no puede votar."), {nombreDe(id)});
    const json nuevo{{"voto", voto}, {"por", por}};
    if (v["votos"].value(id, json::object()) == nuevo) return {};
    if (voto.empty()) v["votos"].erase(id);
    else v["votos"][id] = nuevo;
    cambiado();
    return {};
}

std::string Sesion::contar(const json& votos) {
    json& v = datos_["votacion"];
    if (!v.is_object()) return traducir("asamblea", "No hay una votación en curso.");
    if (v.value("metodo", std::string()) == "nominal") return traducir("asamblea", "Esta votación es nominal.");
    for (const char* k : {"afirmativos", "negativos", "abstenciones", "no_participan"}) {
        if (!votos.contains(k)) continue;
        const int n = votos[k].is_number() ? static_cast<int>(votos[k].get<double>()) : -1;
        if (n < 0) return traducir("asamblea", "los votos no pueden ser negativos");
        v["cuenta"][k] = n;
    }
    cambiado();
    return {};
}

json Sesion::votacionResuelta() const {
    const json& v = datos_["votacion"];
    if (!v.is_object()) return nullptr;
    json r = v;
    const auto pr = presentes();
    int af = 0, ne = 0, ab = 0, no = 0;
    json faltan = json::array();
    std::string motivo;
    if (v.value("metodo", std::string()) == "nominal") {
        for (const auto& id : pr) {
            const std::string x = v["votos"].value(id, json::object()).value("voto", std::string());
            if (x == "afirmativo") ++af;
            else if (x == "negativo") ++ne;
            else if (x == "abstencion") ++ab;
            else if (x == "no_participa") ++no;
            else faltan.push_back(nombreDe(id));
        }
        if (!faltan.empty()) motivo = llenar(traducir("asamblea", "Faltan %1 votos."), {std::to_string(faltan.size())});
    } else {
        const json& c = v["cuenta"];
        af = c.value("afirmativos", 0), ne = c.value("negativos", 0), ab = c.value("abstenciones", 0), no = c.value("no_participan", 0);
        const int suma = af + ne + ab + no;
        if (suma != static_cast<int>(pr.size()))
            motivo = llenar(traducir("asamblea", "Contaste %1 y hay %2 presentes."), {std::to_string(suma), std::to_string(pr.size())});
    }
    if (motivo.empty() && af + ne + ab == 0) motivo = traducir("asamblea", "No hay ningún voto.");
    r.update({{"afirmativos", af}, {"negativos", ne}, {"abstenciones", ab}, {"no_participan", no}, {"presentes", pr.size()},
              {"faltan", faltan}, {"listo", motivo.empty()}, {"motivo", motivo}});
    const json q = g_.quorum ? g_.quorum() : json::object();
    if (r.value("mayoria", std::string()).empty()) r["mayoria"] = q.value("mayoria", std::string("simple"));
    // El empate se desempata solo donde se cuentan los votos entre sí.
    r["empate"] = motivo.empty() && r["mayoria"] == "simple" && af == ne;
    return r;
}

std::string Sesion::proclamar(const std::string& desempate) {
    const json v = votacionResuelta();
    if (!v.is_object()) return traducir("asamblea", "No hay una votación en curso.");
    if (!v.value("listo", false)) return v.value("motivo", std::string());
    const bool empate = v.value("empate", false);
    if (empate && desempate != "afirmativo" && desempate != "negativo")
        return traducir("asamblea", "Empate: falta el voto de desempate de la presidencia.");
    json r{{"asunto", v["asunto"]}, {"punto", v["punto"]}, {"mayoria", v["mayoria"]}, {"metodo", v["metodo"]},
           {"afirmativos", v["afirmativos"]}, {"negativos", v["negativos"]}, {"abstenciones", v["abstenciones"]},
           {"presentes", v["presentes"]}, {"abrio_ms", v["abrio_ms"]}, {"reservada", reservada()}};
    if (empate) r["desempate"] = desempate;
    if (v["metodo"] == "nominal") {
        json nominal = json::array();
        const auto pr = presentes();
        for (const auto& i : conBanca()) {
            const std::string id = i.value("id", std::string());
            const bool esta = std::find(pr.begin(), pr.end(), id) != pr.end();
            nominal.push_back({{"id", id}, {"nombre", i.value("nombre", std::string())}, {"banca", i.value("banca", std::string())},
                               {"bloque", i.value("bloque", std::string())},
                               {"voto", esta ? v["votos"][id].value("voto", std::string()) : std::string("ausente")}});
        }
        r["nominal"] = nominal;
    }
    const json hecho = g_.cargarOficial ? g_.cargarOficial(r) : r;
    if (hecho.contains("error")) return hecho.value("error", std::string());
    datos_["votacion"] = nullptr;
    anotar(hecho.value("aprobado", false) ? "aprobado" : "rechazado", v.value("asunto", std::string()));
    if (v["metodo"] == "nominal" && g_.celulares) g_.celulares({});
    cambiado();
    return {};
}

std::string Sesion::votacionAnular(const std::string& motivo) {
    if (!datos_["votacion"].is_object()) return traducir("asamblea", "No hay una votación en curso.");
    if (motivo.empty()) return traducir("asamblea", "Falta el motivo: va al acta.");
    const std::string asunto = datos_["votacion"].value("asunto", std::string());
    const bool nominal = datos_["votacion"].value("metodo", std::string()) == "nominal";
    datos_["votacion"] = nullptr;
    anotar("votacion_anulada", asunto + ": " + motivo);
    if (nominal && g_.celulares) g_.celulares({});
    cambiado();
    return {};
}

bool Sesion::vigilar() {
    if (!reservada() || !g_.algoAbierto || !g_.algoAbierto()) return false;
    if (g_.tapar) g_.tapar(true, traducirEvento("asamblea", "Sesión reservada"));
    if (g_.reservar) g_.reservar(true);
    return true;
}

// --- Para afuera ----------------------------------------------------------------------

json Sesion::estado() const {
    json e = datos_;
    e.erase("quorum_anotado");
    const auto pr = presentes();
    const json v = votacionResuelta();
    json l = json::array();
    for (const auto& i : conBanca()) {
        const std::string id = i.value("id", std::string());
        const bool aMano = datos_["presentes"].contains(id);
        const bool esta = std::find(pr.begin(), pr.end(), id) != pr.end();
        const std::string voto = v.is_object() ? v["votos"].value(id, json::object()).value("voto", std::string()) : std::string();
        l.push_back({{"id", id}, {"nombre", i.value("nombre", std::string())}, {"banca", i.value("banca", std::string())},
                     {"bloque", i.value("bloque", std::string())}, {"presente", esta},
                     {"por", !esta ? "" : aMano ? "mesa" : "conexion"}, {"voto", voto}});
    }
    e["integrantes"] = l;
    e["presentes"] = pr.size();
    e["votacion"] = v;
    return e;
}

std::string Sesion::anexoActa() const {
    const json& reg = datos_["registro"];
    if (reg.empty()) return {};
    // El acta es del evento: va en su idioma (se arma cada vez que se pide).
    const auto frase = [](const std::string& que, const std::string& d) -> std::string {
        if (que == "abre") return traducirEvento("asamblea", "Se abre la sesión") + (d.empty() ? "" : " " + llenar(traducirEvento("asamblea", "sin quórum: %1"), {d}));
        if (que == "con_quorum") return traducirEvento("asamblea", "Hay quórum");
        if (que == "sin_quorum") return traducirEvento("asamblea", "Sin quórum");
        if (que == "entra") return llenar(traducirEvento("asamblea", "Se incorpora %1"), {d});
        if (que == "sale") return llenar(traducirEvento("asamblea", "Se retira %1"), {d});
        if (que == "intermedio") return traducirEvento("asamblea", "Cuarto intermedio");
        if (que == "reanuda") return traducirEvento("asamblea", "Se reanuda la sesión");
        if (que == "reservada") return llenar(traducirEvento("asamblea", "Pasa a sesión reservada: %1"), {d});
        if (que == "publica") return traducirEvento("asamblea", "Vuelve a ser pública");
        if (que == "votacion_abre") return llenar(traducirEvento("asamblea", "Se abre la votación: %1"), {d});
        if (que == "votacion_anulada") return llenar(traducirEvento("asamblea", "Votación sin efecto: %1"), {d});
        if (que == "aprobado") return llenar(traducirEvento("asamblea", "Aprobado: %1"), {d});
        if (que == "rechazado") return llenar(traducirEvento("asamblea", "Rechazado: %1"), {d});
        if (que == "levanta") return traducirEvento("asamblea", "Se levanta la sesión");
        return que;
    };
    std::string t = "## " + traducirEvento("asamblea", "Desarrollo de la sesión") + "\n\n| " + traducirEvento("asamblea", "Hora") + " | " +
                    traducirEvento("asamblea", "Qué pasó") + " | " + traducirEvento("asamblea", "Presentes") + " |\n|---|---|---|\n";
    for (const auto& r : reg)
        t += "| " + hhmm(r.value("ms", 0LL)) + " | " + frase(r.value("que", std::string()), r.value("detalle", std::string())) + " | " +
             std::to_string(r.value("presentes", 0)) + " |\n";
    return t + "\n";
}

QVariantMap Sesion::estadoUi() const {
    return QJsonDocument::fromJson(QByteArray::fromStdString(estado().dump(-1, ' ', false, json::error_handler_t::replace)))
        .object()
        .toVariantMap();
}
bool Sesion::votacionAbrirUi(const QVariantMap& v) { return sinError(votacionAbrir(aJson(v))); }
bool Sesion::contarUi(const QVariantMap& votos) { return sinError(contar(aJson(votos))); }

} // namespace ba::app::asamblea

#include "moc_Sesion.cpp"
