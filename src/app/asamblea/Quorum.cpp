// SPDX-License-Identifier: GPL-2.0-or-later
#include "asamblea/Quorum.hpp"
#include "arranque/ArchivoConfig.hpp"
#include "asamblea/Votos.hpp"
#include "i18n/I18nTexto.hpp"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariant>

#include <fstream>
#include <set>
#include <algorithm>
#include <sstream>

namespace ba::app::asamblea {

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
QVariant aQv(const json& j) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(json{{"v", j}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace))).object().value("v").toVariant();
}
const std::set<std::string> kMayorias{"simple", "absoluta", "absoluta_miembros", "dos_tercios_presentes",
                                       "dos_tercios_miembros", "tres_cuartos_presentes", "tres_cuartos_miembros"};

std::string minus(std::string s) {
    // Minúsculas sin tildes (las de los votos: abstención).
    std::string o;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            const unsigned char d = static_cast<unsigned char>(s[++i]);
            o += (d == 0xB3 || d == 0x93) ? 'o' : (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e'
                 : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xBA || d == 0x9A) ? 'u' : '?';
            continue;
        }
        o += static_cast<char>(std::tolower(c));
    }
    return o;
}

} // namespace

// Va al acta: en el idioma del evento.
std::string Quorum::nombreMayoria(const std::string& m) {
    if (m == "absoluta") return ba::i18n::traducirEvento("asamblea", "mayoría absoluta");
    if (m == "absoluta_miembros") return ba::i18n::traducirEvento("asamblea", "mayoría absoluta de los miembros");
    if (m == "tres_cuartos_presentes") return ba::i18n::traducirEvento("asamblea", "tres cuartos de los presentes");
    if (m == "tres_cuartos_miembros") return ba::i18n::traducirEvento("asamblea", "tres cuartos de los miembros");
    if (m == "dos_tercios_presentes") return ba::i18n::traducirEvento("asamblea", "dos tercios de los presentes");
    if (m == "dos_tercios_miembros") return ba::i18n::traducirEvento("asamblea", "dos tercios de los miembros");
    return ba::i18n::traducirEvento("asamblea", "mayoría simple");
}

bool Quorum::existeMayoria(const std::string& m) { return kMayorias.count(m) > 0; }
bool Quorum::deLosMiembros(const std::string& m) { return m.size() > 9 && m.compare(m.size() - 9, 9, "_miembros") == 0; }

Quorum::Quorum(const fs::path& datos, std::function<int()> presentes, std::function<int()> miembrosDelPadron, QObject* parent)
    : QObject(parent),
      archivoRegla_(datos / "Config" / "quorum.json"),
      archivoOficiales_(datos / "Config" / "votaciones-oficiales.json"),
      presentes_(std::move(presentes)),
      miembrosDelPadron_(std::move(miembrosDelPadron)) {
    const json j = config::leerObjeto(archivoRegla_);
    if (!j.empty()) {
        miembros_ = j.value("miembros", 0);
        minimo_ = j.contains("minimo") ? j["minimo"] : json("mitad_mas_uno");
        mayoria_ = j.value("mayoria", std::string("simple"));
    }
    const json o = config::leerObjeto(archivoOficiales_).value("votaciones", json::array());
    if (o.is_array()) oficiales_ = o;
}

void Quorum::guardar() const {
    config::guardar(archivoRegla_, regla());
    config::guardar(archivoOficiales_, {{"votaciones", oficiales_}});
}

json Quorum::regla() const { return {{"miembros", miembros_}, {"minimo", minimo_}, {"mayoria", mayoria_}}; }

std::string Quorum::setRegla(const json& r) {
    if (r.contains("miembros")) {
        const int m = r.value("miembros", 0);
        if (m < 0 || m > 1000) return ba::i18n::traducir("asamblea", "miembros entre 0 y 1000");
        miembros_ = m;
    }
    if (r.contains("minimo")) {
        const json& m = r["minimo"];
        if (!(m.is_string() && m.get<std::string>() == "mitad_mas_uno") && !(m.is_number_integer() && m.get<int>() >= 1))
            return ba::i18n::traducir("asamblea", "mínimo: \"mitad_mas_uno\" o un número");
        minimo_ = m;
    }
    if (r.contains("mayoria")) {
        const std::string m = r.value("mayoria", std::string());
        if (!kMayorias.count(m))
            return ba::i18n::traducir("asamblea", "mayoría: simple, absoluta, absoluta_miembros, dos_tercios_presentes, "
                                                 "dos_tercios_miembros, tres_cuartos_presentes o tres_cuartos_miembros");
        mayoria_ = m;
    }
    guardar();
    emit cambio();
    return {};
}

int Quorum::miembros() const {
    if (miembros_ > 0) return miembros_;
    return miembrosDelPadron_ ? std::max(0, miembrosDelPadron_()) : 0;
}

json Quorum::estado() const {
    const int presentes = presentes_ ? presentes_() : 0;
    const int m = miembros();
    int necesarios = 0;
    if (minimo_.is_number_integer()) necesarios = minimo_.get<int>();
    else if (m > 0) necesarios = m / 2 + 1;
    return {{"hay_quorum", necesarios > 0 && presentes >= necesarios},
            {"presentes", presentes},
            {"necesarios", necesarios},
            {"miembros", m},
            {"miembros_fijos", miembros_},
            // Fijados a mano y distintos de los integrantes con banca: el quórum y las mayorías van con los fijados.
            {"miembros_con_banca", miembrosDelPadron_ ? miembrosDelPadron_() : 0},
            {"miembros_distintos", miembros_ > 0 && miembrosDelPadron_ && miembrosDelPadron_() > 0 && miembrosDelPadron_() != miembros_},
            {"minimo", minimo_},
            {"mayoria", mayoria_},
            {"configurado", necesarios > 0}};
}

int Quorum::necesarios(const std::string& m, int votantes, int presentes, int miembros) {
    // Simple: más afirmativos que negativos (las abstenciones no cuentan) -> se
    // expresa como «más de la mitad de los votos emitidos por sí o por no».
    if (m == "absoluta") return presentes / 2 + 1;
    if (m == "absoluta_miembros") return miembros / 2 + 1;
    // Para arriba y en enteros: dos tercios de 25 son 17.
    if (m == "dos_tercios_presentes") return (presentes * 2 + 2) / 3;
    if (m == "dos_tercios_miembros") return (miembros * 2 + 2) / 3;
    if (m == "tres_cuartos_presentes") return (presentes * 3 + 3) / 4;
    if (m == "tres_cuartos_miembros") return (miembros * 3 + 3) / 4;
    return votantes / 2 + 1;
}

json Quorum::cargarOficial(const json& r) {
    json res{{"asunto", r.value("asunto", std::string())}, {"punto", r.value("punto", 0)}};
    int af = r.value("afirmativos", 0), ne = r.value("negativos", 0), ab = r.value("abstenciones", 0);
    json nominal = r.value("nominal", json::array());
    if (r.contains("csv")) {
        af = ne = ab = 0;
        nominal = json::array();
        std::istringstream is(r.value("csv", std::string()));
        std::string l;
        while (std::getline(is, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            const auto sep = l.find_first_of(";,\t");
            if (sep == std::string::npos) continue;
            const std::string nombre = l.substr(0, sep);
            const std::string voto = minus(l.substr(sep + 1));
            std::string v;
            if (voto.find("afirm") != std::string::npos || voto == "si" || voto == "sí" || voto == "a favor") v = "afirmativo";
            else if (voto.find("negat") != std::string::npos || voto == "no" || voto == "en contra") v = "negativo";
            else if (voto.find("absten") != std::string::npos) v = "abstencion";
            else if (voto.find("ausen") != std::string::npos) v = "ausente";
            else continue; // encabezado u otra cosa
            if (v == "afirmativo") ++af;
            if (v == "negativo") ++ne;
            if (v == "abstencion") ++ab;
            nominal.push_back({{"nombre", nombre}, {"voto", v}});
        }
        if (nominal.empty())
            return {{"error", ba::i18n::traducir("asamblea", "el CSV no tiene votos («nombre;afirmativo|negativo|abstención|ausente»)")}};
    }
    if (af < 0 || ne < 0 || ab < 0) return {{"error", ba::i18n::traducir("asamblea", "los votos no pueden ser negativos")}};
    const std::string may = r.value("mayoria", mayoria_);
    if (!kMayorias.count(may)) return {{"error", ba::i18n::traducir("asamblea", "mayoría desconocida")}};
    const int presentes = r.value("presentes", std::max(af + ne + ab, presentes_ ? presentes_() : 0));
    const int nec = necesarios(may, af + ne, presentes, miembros());
    // El voto de quien preside solo decide un empate a mayoría simple.
    const std::string desempate = r.value("desempate", std::string());
    const bool porDesempate = may == "simple" && af == ne && af > 0 && (desempate == "afirmativo" || desempate == "negativo");
    res.update({{"afirmativos", af},
                {"negativos", ne},
                {"abstenciones", ab},
                {"presentes", presentes},
                {"mayoria", may},
                {"necesarios", nec},
                {"aprobado", porDesempate ? desempate == "afirmativo" : af >= nec && (may != "simple" || af > ne)},
                {"nominal", nominal},
                {"ms", QDateTime::currentMSecsSinceEpoch()}});
    if (porDesempate) res["desempate"] = desempate;
    for (const char* k : {"metodo", "abrio_ms", "reservada", "origen"})
        if (r.contains(k)) res[k] = r[k];
    if (enReserva()) res["reservada"] = true;
    if (deLosMiembros(may) && miembros() <= 0)
        res["aviso"] = ba::i18n::traducir("asamblea", "falta la cantidad de miembros del cuerpo (quorum_regla): esta mayoría se "
                                                      "cuenta sobre todos");
    oficiales_.push_back(res);
    guardar();
    emit cambio();
    emit oficialesCambio();
    return res;
}

json Quorum::publicos() const {
    json out = json::array();
    for (const auto& o : oficiales_)
        if (!o.contains("anulada") && !o.value("reservada", false)) out.push_back(o);
    return out;
}

json Quorum::ultimaPublica() const {
    json u = json::object();
    for (const auto& o : oficiales_)
        if (!o.value("reservada", false)) u = o;
    return u.contains("anulada") ? json::object() : u;
}

std::string Quorum::enPalabras(const json& o) {
    using ba::i18n::llenar;
    using ba::i18n::traducirEvento;
    const int af = o.value("afirmativos", 0), ne = o.value("negativos", 0), ab = o.value("abstenciones", 0);
    const bool si = o.value("aprobado", false);
    const std::string abst = ab == 1 ? traducirEvento("asamblea", "1 abstención") : llenar(traducirEvento("asamblea", "%1 abstenciones"), {std::to_string(ab)});
    if (o.contains("desempate"))
        return llenar(si ? traducirEvento("asamblea", "Aprobado: empate %1 a %2, %3. Desempató la presidencia")
                         : traducirEvento("asamblea", "Rechazado: empate %1 a %2, %3. Desempató la presidencia"),
                      {std::to_string(af), std::to_string(ne), abst});
    return llenar(si ? traducirEvento("asamblea", "Aprobado: %1 a favor, %2 en contra, %3") : traducirEvento("asamblea", "Rechazado: %1 a favor, %2 en contra, %3"),
                  {std::to_string(af), std::to_string(ne), abst});
}

json Quorum::sinReservados() const {
    json out = json::array();
    int n = 0;
    for (const auto& o : oficiales_) {
        ++n;
        out.push_back(o.value("reservada", false) ? json{{"reservada", true}, {"asunto", ba::i18n::traducir("asamblea", "(votación en sesión reservada)")}} : o);
        out.back()["cual"] = n;
    }
    return out;
}

std::string Quorum::anular(int cual, const std::string& motivo) {
    if (cual < 1 || cual > static_cast<int>(oficiales_.size()))
        return ba::i18n::llenar(ba::i18n::traducir("asamblea", "no hay una votación %1"), {std::to_string(cual)});
    if (motivo.empty()) return ba::i18n::traducir("asamblea", "Falta el motivo: va al acta.");
    json& o = oficiales_[static_cast<std::size_t>(cual - 1)];
    if (o.contains("anulada")) return ba::i18n::traducir("asamblea", "Esa votación ya estaba anulada.");
    o["anulada"] = motivo;
    guardar();
    emit cambio();
    emit oficialesCambio();
    return {};
}

void Quorum::limpiarOficiales() {
    oficiales_ = json::array();
    guardar();
    emit cambio();
    emit oficialesCambio();
}

std::string Quorum::anexoActa() const {
    // El acta es del evento: va en su idioma (se arma cada vez que se pide).
    using ba::i18n::llenar;
    using ba::i18n::traducirEvento;
    std::string t;
    const json e = estado();
    if (e.value("configurado", false)) {
        // Levantada, los que había al levantar: los que se van después (un remoto que cierra el celular) no cambian el acta.
        const int alLevantar = presentesAlLevantar_ ? presentesAlLevantar_() : -1;
        const int n = alLevantar >= 0 ? alLevantar : e.value("presentes", 0);
        const bool hay = alLevantar >= 0 ? n >= e.value("necesarios", 0) : e.value("hay_quorum", false);
        const std::string pres = std::to_string(n);
        t += "## " + traducirEvento("asamblea", "Quórum") + "\n\n- " +
             llenar(traducirEvento("asamblea", "Miembros: %1"), {std::to_string(e.value("miembros", 0))}) + "\n- " +
             llenar(traducirEvento("asamblea", "Necesarios para sesionar: %1"), {std::to_string(e.value("necesarios", 0))}) +
             "\n- " +
             (alLevantar >= 0 ? (hay ? llenar(traducirEvento("asamblea", "Presentes al levantar la sesión: %1 (hay quórum)"), {pres})
                                     : llenar(traducirEvento("asamblea", "Presentes al levantar la sesión: %1 (SIN quórum)"), {pres}))
              : hay ? llenar(traducirEvento("asamblea", "Presentes al cerrar el acta: %1 (hay quórum)"), {pres})
                    : llenar(traducirEvento("asamblea", "Presentes al cerrar el acta: %1 (SIN quórum)"), {pres})) +
             "\n\n";
    }
    // Lo votado en sesión reservada no va: el acta es pública y ya dice que se votó en reserva.
    if (std::any_of(oficiales_.begin(), oficiales_.end(), [](const json& o) { return !o.value("reservada", false); })) {
        t += "## " + traducirEvento("asamblea", "Votaciones oficiales") + "\n\n";
        int n = 0;
        for (const auto& v : oficiales_) {
            if (v.value("reservada", false)) continue;
            ++n;
            const std::string asunto = v.value("asunto", std::string());
            t += "### " + std::to_string(n) + ". " + (asunto.empty() ? traducirEvento("asamblea", "(sin asunto)") : asunto) + "\n\n";
            if (v.contains("anulada"))
                t += "**" + llenar(traducirEvento("asamblea", "SIN EFECTO: %1"), {v.value("anulada", std::string())}) + "**\n\n";
            t += llenar(traducirEvento("asamblea", "Afirmativos **%1**, negativos **%2**, abstenciones **%3** (presentes %4). "
                                                   "Requería %5 (%6 votos): **%7**."),
                        {std::to_string(v.value("afirmativos", 0)), std::to_string(v.value("negativos", 0)),
                         std::to_string(v.value("abstenciones", 0)), std::to_string(v.value("presentes", 0)),
                         nombreMayoria(v.value("mayoria", std::string())), std::to_string(v.value("necesarios", 0)),
                         v.value("aprobado", false) ? traducirEvento("asamblea", "APROBADO")
                                                    : traducirEvento("asamblea", "RECHAZADO")}) +
                 "\n\n";
            if (v.contains("desempate"))
                t += llenar(traducirEvento("asamblea", "Hubo empate: decidió el voto de la presidencia (%1)."),
                            {etiquetaDeVoto(v.value("desempate", std::string()))}) + "\n\n";
            const std::string metodo = v.value("metodo", std::string());
            if (metodo == "mano") t += traducirEvento("asamblea", "Votación a mano alzada.") + "\n\n";
            if (metodo == "secreta") t += traducirEvento("asamblea", "Votación secreta: se registran solo los totales.") + "\n\n";
            const json nom = v.value("nominal", json::array());
            if (!nom.empty()) {
                t += "| " + traducirEvento("asamblea", "Integrante") + " | " + traducirEvento("asamblea", "Voto") +
                     " |\n|---|---|\n";
                for (const auto& x : nom)
                    t += "| " + x.value("nombre", std::string()) + " | " + etiquetaDeVoto(x.value("voto", std::string())) + " |\n";
                t += "\n";
            }
        }
    }
    return t;
}

QVariantMap Quorum::estadoUi() const { return aQv(estado()).toMap(); }
QVariantList Quorum::oficialesUi() const { return aQv(oficiales_).toList(); }
void Quorum::setReglaUi(const QVariantMap& r) {
    const json j = json::parse(QJsonDocument(QJsonObject::fromVariantMap(r)).toJson(QJsonDocument::Compact).toStdString(),
                               nullptr, false);
    avisarError(QString::fromStdString(setRegla(j)));
}
bool Quorum::cargarOficialUi(const QString& asunto, int af, int ne, int ab, const QString& mayoria) {
    json r{{"asunto", asunto.toStdString()}, {"afirmativos", af}, {"negativos", ne}, {"abstenciones", ab}};
    if (!mayoria.isEmpty()) r["mayoria"] = mayoria.toStdString();
    const json res = cargarOficial(r);
    return sinError(QString::fromStdString(res.value("error", std::string())));
}
bool Quorum::cargarCsvUi(const QString& asunto, const QString& csv, const QString& mayoria) {
    json r{{"asunto", asunto.toStdString()}, {"csv", csv.toStdString()}};
    if (!mayoria.isEmpty()) r["mayoria"] = mayoria.toStdString();
    const json res = cargarOficial(r);
    return sinError(QString::fromStdString(res.value("error", std::string())));
}

} // namespace ba::app::asamblea

#include "moc_Quorum.cpp"
