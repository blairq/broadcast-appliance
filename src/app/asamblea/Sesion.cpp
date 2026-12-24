// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Sesion.hpp"
#include "asamblea/Cuerpo.hpp"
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
            {"presentes", json::object()}, {"estuvieron", json::object()}, {"votacion", nullptr}, {"registro", json::array()}, {"quorum_anotado", -1},
            {"ensayo", false}, {"tapada", ""}, {"falta_motivo", false}};
}

std::string hhmm(std::int64_t ms) { return QDateTime::fromMSecsSinceEpoch(ms).toString("HH:mm").toStdString(); }

/// Lo que va en una celda de una tabla del acta: sin «|» ni saltos, que la partirían.
std::string celda(std::string t) {
    for (auto p = t.find('|'); p != std::string::npos; p = t.find('|', p + 2)) t.replace(p, 1, "\\|");
    for (char& c : t)
        if (c == '\n' || c == '\r') c = ' ';
    return t;
}
} // namespace

Sesion::Sesion(const std::filesystem::path& datos, Ganchos g, QObject* parent)
    : QObject(parent), archivo_(datos / "Config" / "sesion-cuerpo.json"), g_(std::move(g)), datos_(vacia()) {
    datos_.update(config::leerObjeto(archivo_));
}

std::int64_t Sesion::ahora() const { return g_.ahora ? g_.ahora() : QDateTime::currentMSecsSinceEpoch(); }

json Sesion::conBanca() const {
    json out = json::array();
    for (const auto& i : g_.integrantes ? g_.integrantes() : json::array())
        if (!i.value("banca", std::string()).empty() && !Cuerpo::esDeMicrofono(i)) out.push_back(i);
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

void Sesion::anotarPresentes() {
    if (situacion() == "sin_abrir" || situacion() == "levantada") return;
    for (const auto& id : presentes()) datos_["estuvieron"][id] = true;
}

void Sesion::pasarA(const std::string& estado) {
    datos_["estado"] = estado;
    datos_["desde_ms"] = ahora();
    datos_["vuelve_ms"] = 0;
}

void Sesion::refrescar() {
    const std::string s = situacion();
    const int n = static_cast<int>(presentes().size());
    anotarPresentes();
    // El quórum de la sesión, cada vez que alguien entra o se va: solo con la sesión empezada.
    if (s != "sin_abrir" && s != "levantada" && datos_.value("quorum_anotado", -1) != n) {
        const json q = g_.quorum ? g_.quorum() : json::object();
        datos_["quorum_anotado"] = n;
        const std::string que = q.value("hay_quorum", false) ? "con_quorum" : "sin_quorum";
        json& reg = datos_["registro"];
        const json ultimo = reg.empty() ? json::object() : reg.back();
        const std::string antes = ultimo.value("que", std::string());
        // Una conexión que va y viene justo en el número: el cambio que duró menos de medio minuto no se cuenta.
        if ((antes == "con_quorum" || antes == "sin_quorum") && antes != que && ahora() - ultimo.value("ms", 0LL) < 30000)
            reg.erase(reg.size() - 1);
        else
            anotar(que);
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
    datos_["levanto_ms"] = 0;
    datos_["quorum_anotado"] = static_cast<int>(presentes().size());
    anotarPresentes();
    anotar("abre", q.value("hay_quorum", false) ? std::string() : sinQuorum);
    cambiado();
    return {};
}

std::string Sesion::placa() const {
    const std::string s = situacion();
    if (s == "reservada")
        return traducirEvento("asamblea", "Sesión reservada") + "\n" + traducirEvento("asamblea", "La transmisión sigue cuando vuelva a ser pública");
    if (s == "levantada") return traducirEvento("asamblea", "La sesión terminó");
    std::string texto = traducirEvento("asamblea", "Cuarto intermedio");
    if (const std::int64_t vuelve = datos_.value("vuelve_ms", 0LL); vuelve > 0)
        texto += "\n" + llenar(traducirEvento("asamblea", "Volvemos a las %1"), {hhmm(vuelve)});
    return texto;
}

std::string Sesion::intermedio(int minutos) {
    const bool yaEstaba = situacion() == "intermedio";
    if (!yaEstaba && situacion() != "abierta") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Hay una votación en curso: proclamala o anulala primero.");
    if (!yaEstaba) {
        pasarA("intermedio");
        anotar("intermedio");
    }
    datos_["vuelve_ms"] = minutos > 0 ? ahora() + minutos * 60000LL : 0LL;
    if (g_.tapar) g_.tapar(true, placa());
    if (!yaEstaba && g_.pausar) g_.pausar(true);
    cambiado();
    return {};
}

std::string Sesion::reservar(const std::string& motivo) {
    if (situacion() != "abierta" && situacion() != "intermedio") return traducir("asamblea", "La sesión no está abierta.");
    pasarA("reservada");
    // Lo primero es cerrar, también con una votación en curso: sigue, y su resultado ya es reservado.
    // El motivo se escribe después, con la sala ya tapada.
    if (g_.tapar) g_.tapar(true, placa());
    if (g_.reservar) g_.reservar(true);
    // En reserva la votación no va a los celulares (el tema y la cuenta se verían): los votos ya tomados quedan.
    if (datos_["votacion"].is_object() && datos_["votacion"].value("metodo", std::string()) == "nominal" && g_.celulares) g_.celulares({});
    anotar("reservada", motivo);
    datos_["falta_motivo"] = motivo.empty();
    cambiado();
    return {};
}

std::string Sesion::motivoReserva(const std::string& motivo) {
    if (motivo.empty()) return traducir("asamblea", "Falta el motivo: va al acta.");
    json& reg = datos_["registro"];
    for (auto it = reg.rbegin(); it != reg.rend(); ++it) {
        if (it->value("que", std::string()) != "reservada") continue;
        (*it)["detalle"] = motivo;
        datos_["falta_motivo"] = false;
        cambiado();
        return {};
    }
    return traducir("asamblea", "La sesión no pasó a reservada.");
}

std::string Sesion::reanudar() {
    const std::string s = situacion();
    if (s != "intermedio" && s != "reservada") return traducir("asamblea", "La sesión no está en pausa.");
    const bool eraReservada = s == "reservada";
    pasarA("abierta");
    anotar(eraReservada ? "publica" : "reanuda");
    if (eraReservada && g_.reservar) g_.reservar(false);
    if (!eraReservada && g_.pausar) g_.pausar(false);
    abiertos_ = 0;
    if (g_.tapar) g_.tapar(false, {});
    cambiado();
    return {};
}

std::string Sesion::levantar() {
    const std::string s = situacion();
    if (s == "sin_abrir" || s == "levantada") return traducir("asamblea", "La sesión no está abierta.");
    if (datos_["votacion"].is_object()) return traducir("asamblea", "Hay una votación en curso: proclamala o anulala primero.");
    // Tapada, se levanta tapada: lo que se dice después tampoco es público.
    datos_["tapada"] = s == "abierta" ? "" : s;
    pasarA("levantada");
    datos_["levanto_ms"] = ahora();
    // El acta dice cuántos había al levantar: lo que pase después (los remotos que cierran) no lo cambia.
    datos_["presentes_al_levantar"] = static_cast<int>(presentes().size());
    anotar("levanta");
    if (g_.levantado) g_.levantado(true);
    if (s != "abierta" && g_.tapar) g_.tapar(true, placa());
    cambiado();
    return {};
}

std::string Sesion::reabrir() {
    if (situacion() != "levantada") return traducir("asamblea", "La sesión no está levantada.");
    const std::string vuelveA = datos_.value("tapada", std::string());
    pasarA(vuelveA.empty() ? "abierta" : vuelveA);
    datos_["tapada"] = "";
    datos_["levanto_ms"] = 0;
    datos_.erase("presentes_al_levantar");
    anotar("reabre");
    if (g_.levantado) g_.levantado(false);
    if (!vuelveA.empty() && g_.tapar) g_.tapar(true, placa());
    cambiado();
    return {};
}

std::string Sesion::destapar() {
    const std::string s = datos_.value("tapada", std::string());
    if (situacion() != "levantada" || s.empty()) return traducir("asamblea", "La sesión no tiene la placa puesta.");
    datos_["tapada"] = "";
    // Sin la placa, lo que sigue (una nota, o reabrir) ya es a la vista de todos: el acta lo cuenta.
    if (s == "reservada") anotar("publica");
    if (s == "reservada" && g_.reservar) g_.reservar(false);
    if (s == "intermedio" && g_.pausar) g_.pausar(false);
    if (g_.tapar) g_.tapar(false, {});
    cambiado();
    return {};
}

std::string Sesion::ponerEnsayo(bool si) {
    if (situacion() != "sin_abrir") return traducir("asamblea", "El ensayo se elige antes de abrir la sesión.");
    datos_["ensayo"] = si;
    cambiado();
    return {};
}

std::string Sesion::nota(const json& n) {
    if (situacion() == "sin_abrir") return traducir("asamblea", "La sesión no está abierta.");
    const std::string texto = n.value("texto", std::string());
    if (texto.empty()) return traducir("asamblea", "Falta el texto de la nota.");
    anotar("nota", texto);
    json& r = datos_["registro"].back();
    if (const int p = n.value("punto", 0); p > 0) r["punto"] = p;
    if (const std::string o = n.value("orador", std::string()); !o.empty()) r["orador"] = o;
    cambiado();
    return {};
}

void Sesion::retomar() {
    const std::string s = situacion() == "levantada" ? datos_.value("tapada", std::string()) : situacion();
    if (s != "intermedio" && s != "reservada") return;
    if (g_.tapar) g_.tapar(true, placa());
    if (s == "reservada" ? !!g_.reservar : !!g_.pausar) (s == "reservada" ? g_.reservar : g_.pausar)(true);
}

std::string Sesion::nueva(bool conPendientes) {
    const std::string s = situacion();
    if (s != "sin_abrir" && s != "levantada") return traducir("asamblea", "Primero hay que levantar la sesión en curso.");
    // Un ensayo no se archiva.
    const std::int64_t abrio = ensayo() ? 0 : datos_.value("abrio_ms", 0LL);
    if (!datos_.value("tapada", std::string()).empty()) destapar();
    // Antes de borrar: la sesión entera se guarda aparte, con su asistencia, sus horas y sus notas.
    if (abrio > 0 && g_.archivar) g_.archivar(abrio);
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
    // Votar de nuevo con lo ya cargado: solo los de quienes siguen presentes.
    if (metodo == "nominal" && v.contains("votos") && v["votos"].is_object()) {
        const auto pr = presentes();
        for (const auto& id : pr)
            if (const std::string x = v["votos"].value(id, std::string()); kVotos.count(x)) datos_["votacion"]["votos"][id] = {{"voto", x}, {"por", "mesa"}};
    }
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
    json faltan = json::array(), sinDecidir = json::array();
    std::string motivo;
    std::size_t votantes = pr.size();
    if (v.value("metodo", std::string()) == "nominal") {
        const auto sumar = [&](const std::string& x) {
            if (x == "afirmativo") ++af;
            else if (x == "negativo") ++ne;
            else if (x == "abstencion") ++ab;
            else if (x == "no_participa") ++no;
            return kVotos.count(x) > 0;
        };
        for (const auto& id : pr)
            if (!sumar(v["votos"].value(id, json::object()).value("voto", std::string()))) faltan.push_back(nombreDe(id));
        // El que votó y se desconectó (se le cortó internet, cayó la central) no pierde el voto solo: la mesa
        // decide si cuenta o si queda ausente. Al que se retira a mano ya se le sacó el voto (`presente`).
        const json decidido = v.value("desconectados", json::object());
        for (const auto& [id, x] : v["votos"].items()) {
            if (std::find(pr.begin(), pr.end(), id) != pr.end()) continue;
            if (decidido.value(id, std::string()) == "contar") {
                sumar(x.value("voto", std::string()));
                ++votantes;
            } else {
                sinDecidir.push_back({{"id", id}, {"nombre", nombreDe(id)}, {"voto", x.value("voto", std::string())}});
            }
        }
        if (!sinDecidir.empty()) {
            std::string quienes;
            for (const auto& d : sinDecidir) quienes += (quienes.empty() ? "" : ", ") + d.value("nombre", std::string());
            motivo = llenar(traducir("asamblea", "Votó y se desconectó: %1. Elegí si su voto cuenta o si queda ausente."), {quienes});
        } else if (!faltan.empty()) {
            motivo = llenar(traducir("asamblea", "Faltan %1 votos."), {std::to_string(faltan.size())});
        }
    } else {
        const json& c = v["cuenta"];
        af = c.value("afirmativos", 0), ne = c.value("negativos", 0), ab = c.value("abstenciones", 0), no = c.value("no_participan", 0);
        const int suma = af + ne + ab + no;
        if (suma != static_cast<int>(pr.size()))
            motivo = llenar(traducir("asamblea", "Contaste %1 y hay %2 presentes."), {std::to_string(suma), std::to_string(pr.size())});
    }
    if (motivo.empty() && af + ne + ab == 0) motivo = traducir("asamblea", "No hay ningún voto.");
    r.update({{"afirmativos", af}, {"negativos", ne}, {"abstenciones", ab}, {"no_participan", no}, {"presentes", votantes},
              {"faltan", faltan}, {"desconectados", sinDecidir}, {"listo", motivo.empty()}, {"motivo", motivo}});
    const json q = g_.quorum ? g_.quorum() : json::object();
    if (r.value("mayoria", std::string()).empty()) r["mayoria"] = q.value("mayoria", std::string("simple"));
    // El empate se desempata solo donde se cuentan los votos entre sí (y si alguien votó por sí o por no).
    const std::string may = r["mayoria"];
    r["empate"] = motivo.empty() && may == "simple" && af == ne && af > 0;
    // Cuántos a favor hacen falta. En las que cuentan los votos emitidos cambia con cada uno.
    r["necesarios"] = Quorum::necesarios(may, af + ne, static_cast<int>(votantes), q.value("miembros", bancas()));
    r["alcanza"] = af >= r["necesarios"].get<int>() && (may != "simple" || af > ne);
    // Los que se desconectaron y la mesa cuenta, cuentan también para el quórum de esta votación.
    r["hay_quorum"] = q.value("hay_quorum", false) || (votantes > pr.size() && static_cast<int>(votantes) >= q.value("necesarios", 1 << 30));
    return r;
}

std::string Sesion::proclamar(const std::string& desempate, const std::string& sinQuorum) {
    const json v = votacionResuelta();
    if (!v.is_object()) return traducir("asamblea", "No hay una votación en curso.");
    if (!v.value("listo", false)) return v.value("motivo", std::string());
    const bool empate = v.value("empate", false);
    if (empate && desempate != "afirmativo" && desempate != "negativo")
        return traducir("asamblea", "Empate: falta el voto de desempate de la presidencia.");
    if (!v.value("hay_quorum", false) && sinQuorum.empty()) {
        const json q = g_.quorum ? g_.quorum() : json::object();
        return llenar(traducir("asamblea", "Se perdió el quórum: hay %1 presentes y hacen falta %2. Para proclamar igual hace falta el motivo."),
                      {std::to_string(q.value("presentes", 0)), std::to_string(q.value("necesarios", 0))});
    }
    json r{{"asunto", v["asunto"]}, {"punto", v["punto"]}, {"mayoria", v["mayoria"]}, {"metodo", v["metodo"]},
           {"afirmativos", v["afirmativos"]}, {"negativos", v["negativos"]}, {"abstenciones", v["abstenciones"]},
           {"presentes", v["presentes"]}, {"abrio_ms", v["abrio_ms"]}, {"reservada", reservada()}};
    if (empate) r["desempate"] = desempate;
    if (v["metodo"] == "nominal") {
        json nominal = json::array();
        const auto pr = presentes();
        const json decidido = datos_["votacion"].value("desconectados", json::object());
        for (const auto& i : conBanca()) {
            const std::string id = i.value("id", std::string());
            const bool esta = std::find(pr.begin(), pr.end(), id) != pr.end() || decidido.value(id, std::string()) == "contar";
            nominal.push_back({{"id", id}, {"nombre", i.value("nombre", std::string())}, {"banca", i.value("banca", std::string())},
                               {"bloque", i.value("bloque", std::string())},
                               {"voto", esta ? v["votos"][id].value("voto", std::string()) : std::string("ausente")}});
        }
        r["nominal"] = nominal;
    }
    const json hecho = g_.cargarOficial ? g_.cargarOficial(r) : r;
    if (hecho.contains("error")) return hecho.value("error", std::string());
    datos_["votacion"] = nullptr;
    anotar(hecho.value("aprobado", false) ? "aprobado" : "rechazado",
           v.value("asunto", std::string()) + (sinQuorum.empty() ? "" : " (" + sinQuorum + ")"));
    if (v["metodo"] == "nominal" && g_.celulares) g_.celulares({});
    cambiado();
    return {};
}

std::string Sesion::votoDesconectado(const std::string& id, bool cuenta) {
    json& v = datos_["votacion"];
    if (!v.is_object()) return traducir("asamblea", "No hay una votación en curso.");
    const json r = votacionResuelta();
    bool alguno = false;
    for (const auto& d : r.value("desconectados", json::array())) {
        const std::string quien = d.value("id", std::string());
        if (!id.empty() && quien != id) continue;
        alguno = true;
        v["desconectados"][quien] = cuenta ? "contar" : "ausente";
        if (!cuenta) v["votos"].erase(quien);
        anotar(cuenta ? "desconectado_cuenta" : "desconectado_ausente", nombreDe(quien));
    }
    if (!alguno) return traducir("asamblea", "No hay nadie que haya votado y se haya desconectado.");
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
    const std::string s = situacion();
    if ((s != "reservada" && s != "intermedio") || !g_.algoAbierto) return false;
    const int antes = abiertos_;
    abiertos_ = g_.algoAbierto(s == "reservada") ? abiertos_ + 1 : 0;
    // La mesa lo muestra en rojo desde la segunda: la primera, casi siempre, se cierra acá mismo.
    if ((antes > 1) != (abiertos_ > 1)) emit cambio();
    if (abiertos_ == 0) return false;
    if (g_.tapar) g_.tapar(true, placa());
    if (s == "reservada" ? !!g_.reservar : !!g_.pausar) (s == "reservada" ? g_.reservar : g_.pausar)(true);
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
    e["destapada"] = abiertos_ > 1;
    return e;
}

json Sesion::registroPublico() const {
    json out = json::array();
    bool cerrada = false;
    std::string quorum; // el último que se anotó
    for (json r : datos_["registro"]) {
        const std::string que = r.value("que", std::string());
        if (que == "reservada") cerrada = true;
        else if (que == "publica" || que == "reanuda" || que == "intermedio") cerrada = false;
        if (que == "abre") quorum = r.value("detalle", std::string()).empty() ? "con_quorum" : "sin_quorum";
        if (que == "con_quorum" || que == "sin_quorum") {
            if (que == quorum) continue;
            quorum = que;
        }
        if (cerrada) {
            // De lo que se vota en reserva se dice que se votó, y nada más.
            if (que == "aprobado" || que == "rechazado" || que == "votacion_anulada" || que == "nota" || que == "desconectado_cuenta" ||
                que == "desconectado_ausente")
                continue;
            if (que == "votacion_abre") r["que"] = "votacion_reservada", r["detalle"] = "";
        }
        out.push_back(std::move(r));
    }
    return out;
}

json Sesion::estadoSinReservados() const {
    json e = estado();
    e["registro"] = registroPublico();
    if (!reservada() && datos_.value("tapada", std::string()) != "reservada") return e;
    if (const json v = e["votacion"]; v.is_object())
        e["votacion"] = {{"reservada", true}, {"metodo", v["metodo"]}, {"faltan", v["faltan"]}, {"listo", v["listo"]}, {"empate", v["empate"]}, {"motivo", v["motivo"]}};
    for (auto& i : e["integrantes"]) i["voto"] = "";
    return e;
}

std::string Sesion::anexoActa() const {
    const json reg = registroPublico();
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
        if (que == "reabre") return traducirEvento("asamblea", "Se reabre la sesión");
        if (que == "votacion_reservada") return traducirEvento("asamblea", "Votación en sesión reservada");
        if (que == "reservada" && d.empty()) return traducirEvento("asamblea", "Pasa a sesión reservada");
        if (que == "reservada") return llenar(traducirEvento("asamblea", "Pasa a sesión reservada: %1"), {d});
        if (que == "publica") return traducirEvento("asamblea", "Vuelve a ser pública");
        if (que == "votacion_abre") return llenar(traducirEvento("asamblea", "Se abre la votación: %1"), {d});
        if (que == "votacion_anulada") return llenar(traducirEvento("asamblea", "Votación sin efecto: %1"), {d});
        if (que == "aprobado") return llenar(traducirEvento("asamblea", "Aprobado: %1"), {d});
        if (que == "rechazado") return llenar(traducirEvento("asamblea", "Rechazado: %1"), {d});
        if (que == "levanta") return traducirEvento("asamblea", "Se levanta la sesión");
        if (que == "desconectado_cuenta") return llenar(traducirEvento("asamblea", "%1 votó y se desconectó: la presidencia cuenta su voto"), {d});
        if (que == "desconectado_ausente") return llenar(traducirEvento("asamblea", "%1 votó y se desconectó: la presidencia lo da por ausente"), {d});
        return que;
    };
    std::string t, si, no;
    for (const auto& i : conBanca()) {
        std::string& l = datos_["estuvieron"].contains(i.value("id", std::string())) ? si : no;
        const std::string bloque = i.value("bloque", std::string());
        l += (l.empty() ? "" : ", ") + i.value("nombre", std::string()) + (bloque.empty() ? "" : " (" + bloque + ")");
    }
    if (!si.empty() || !no.empty()) {
        t += "## " + traducirEvento("asamblea", "Asistencia") + "\n\n";
        if (!si.empty()) t += llenar(traducirEvento("asamblea", "**Presentes:** %1."), {si}) + "\n\n";
        if (!no.empty()) t += llenar(traducirEvento("asamblea", "**Ausentes:** %1."), {no}) + "\n\n";
    }
    t += "## " + traducirEvento("asamblea", "Desarrollo de la sesión") + "\n\n| " + traducirEvento("asamblea", "Hora") + " | " +
                    traducirEvento("asamblea", "Qué pasó") + " | " + traducirEvento("asamblea", "Presentes") + " |\n|---|---|---|\n";
    const auto nota = [](const json& r) {
        std::string de;
        if (r.contains("punto")) de = llenar(traducirEvento("asamblea", "punto %1"), {std::to_string(r.value("punto", 0))});
        if (r.contains("orador")) de += (de.empty() ? "" : ", ") + r.value("orador", std::string());
        const std::string texto = r.value("detalle", std::string());
        return de.empty() ? llenar(traducirEvento("asamblea", "Nota: %1"), {texto}) : llenar(traducirEvento("asamblea", "Nota (%1): %2"), {de, texto});
    };
    // Una sesión que pasa la medianoche (o sigue otro día) lleva la fecha en cada hora.
    const auto dia = [](std::int64_t ms) { return QDateTime::fromMSecsSinceEpoch(ms).date(); };
    const bool variosDias = std::any_of(reg.begin(), reg.end(), [&](const json& r) { return dia(r.value("ms", 0LL)) != dia(reg.front().value("ms", 0LL)); });
    for (const auto& r : reg) {
        const std::int64_t ms = r.value("ms", 0LL);
        t += "| " + (variosDias ? QDateTime::fromMSecsSinceEpoch(ms).toString("dd/MM HH:mm").toStdString() : hhmm(ms)) + " | " +
             celda(r.value("que", std::string()) == "nota" ? nota(r) : frase(r.value("que", std::string()), r.value("detalle", std::string()))) + " | " +
             std::to_string(r.value("presentes", 0)) + " |\n";
    }
    return t + "\n";
}

QVariantMap Sesion::estadoUi() const {
    return QJsonDocument::fromJson(QByteArray::fromStdString(estado().dump(-1, ' ', false, json::error_handler_t::replace)))
        .object()
        .toVariantMap();
}
bool Sesion::votacionAbrirUi(const QVariantMap& v) { return sinError(votacionAbrir(aJson(v))); }
bool Sesion::notaUi(const QVariantMap& n) { return sinError(nota(aJson(n))); }
bool Sesion::contarUi(const QVariantMap& votos) { return sinError(contar(aJson(votos))); }

} // namespace ba::app::asamblea

#include "moc_Sesion.cpp"
