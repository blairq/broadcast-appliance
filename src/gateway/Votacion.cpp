// ============================================================================
// src/gateway/Votacion.cpp — ver Votacion.hpp
// ============================================================================
#include "Votacion.hpp"
#include "crypto/HmacSha256.hpp"
#include "votos/Votos.hpp"

#include <algorithm>
#include <set>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <random>

// Lo que devuelve votar() lo muestra la página pública del que vota: no se traduce
// acá, se marca para el catálogo de la web (el valor que viaja es el original).
#ifndef QT_TRANSLATE_NOOP
#define QT_TRANSLATE_NOOP(scope, x) x
#endif

namespace ba::gateway {
namespace {
/// Con menos votos que estos en una secreta, el reparto dice quién votó qué: si la regla lo pide, no sale.
constexpr std::size_t kVotosParaRepartir = 5;

using nlohmann::json;

/// Recorta y saca los espacios de los bordes y los saltos de linea: una
/// pregunta es un renglon, no un parrafo con formato.
std::string recortar(const std::string& s, std::size_t tope) {
    std::string out;
    out.reserve(std::min(s.size(), tope));
    bool espacio = false;
    bool corto = false; // true si se llego al tope y quedo texto afuera
    for (char c : s) {
        if (out.size() >= tope) {
            corto = true;
            break;
        }
        const unsigned char u = static_cast<unsigned char>(c);
        if (u == '\n' || u == '\r' || u == '\t' || c == ' ') {
            if (!out.empty()) espacio = true;
            continue;
        }
        if (u < 0x20) continue; // otros caracteres de control, fuera
        if (espacio) {
            out.push_back(' ');
            espacio = false;
        }
        out.push_back(c);
    }
    // SOLO SI SE CORTO. Un corte a la mitad de un caracter multibyte deja
    // basura en pantalla, pero hacer esto siempre se come la ultima letra
    // acentuada de todo texto que termine en una: «Si» quedaba en «S» y «Jose»
    // en «Jos». Se vio proyectando una votacion.
    if (corto) {
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80)
            out.pop_back();
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80) != 0) out.pop_back();
    }
    return out;
}

std::string volcar(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }
bool dice(const json& regla, const char* clave) { return regla.is_object() && regla.contains(clave) && regla[clave] == true; }

/// Un peso para el JSON: entero si es entero. (Pasa por otros lectores de JSON, que escriben
/// 1.0 como 1, y la huella tiene que dar lo mismo a la vuelta.)
json pesoJson(std::int64_t p) {
    if (p % Votacion::kPesoUno == 0) return p / Votacion::kPesoUno;
    return static_cast<double>(p) / static_cast<double>(Votacion::kPesoUno);
}
std::int64_t pesoDeJson(const json& j, const char* clave, std::int64_t si_falta) {
    const auto it = j.find(clave);
    return it != j.end() && it->is_number() ? Votacion::pesoDe(it->get<double>()) : si_falta;
}

std::string huellaDe(const json& e) { return ba::votos::huella(e); }

std::string sal() {
    std::random_device rd;
    static const char* hex = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 24; ++i) s.push_back(hex[rd() & 15U]);
    return s;
}

} // namespace

std::int64_t Votacion::pesoDe(double p) {
    if (!std::isfinite(p) || p <= 0) return 0;
    return std::llround(std::min(p, 1e9) * static_cast<double>(kPesoUno));
}

const char* Votacion::nombreDeModo(Modo m) { return m == Modo::Formal ? "formal" : "encuesta"; }

bool Votacion::modoDeNombre(const std::string& s, Modo& out) {
    if (s == "formal") {
        out = Modo::Formal;
        return true;
    }
    if (s == "encuesta") {
        out = Modo::Encuesta;
        return true;
    }
    return false;
}

bool Votacion::abrir(const std::string& pregunta, const std::vector<std::string>& opciones, Modo modo,
                     bool secreta, const std::map<std::string, std::string>& habilitados, int cuantosPodian,
                     std::int64_t ahoraMs) {
    Apertura a;
    a.pregunta = pregunta;
    a.opciones = opciones;
    a.modo = modo;
    a.secreta = secreta;
    for (const auto& [codigo, nombre] : habilitados) a.habilitados[codigo] = {nombre, {{{}, nombre, kPesoUno}}};
    a.podian = cuantosPodian;
    a.podianPeso = std::int64_t{std::max(0, cuantosPodian)} * kPesoUno;
    a.presentes = static_cast<int>(habilitados.size());
    a.presentesPeso = std::int64_t{a.presentes} * kPesoUno;
    a.ahoraMs = ahoraMs;
    return abrir(a);
}

bool Votacion::abrir(const Apertura& a) {
    const std::string p = recortar(a.pregunta, kMaxTexto);
    if (p.empty()) return false;
    std::vector<std::string> ops;
    for (const std::string& o : a.opciones) {
        if (ops.size() >= kMaxOpciones) break;
        const std::string t = recortar(o, kMaxTexto);
        if (!t.empty()) ops.push_back(t);
    }
    // Con una sola opcion no hay nada que decidir, y con ninguna tampoco.
    if (ops.size() < 2) return false;

    std::lock_guard<std::mutex> g(m_);
    // Una que se reemplaza sin cerrar IGUAL PASO: para el acta importa que se
    // voto, no que alguien se haya acordado de apretar cerrar.
    if (abierta_) {
        abierta_ = false;
        hastaMs_ = a.ahoraMs;
        archivarSinLock();
    }
    const bool formal = a.modo == Modo::Formal;
    abierta_ = true;
    hubo_ = true;
    modo_ = a.modo;
    secreta_ = formal && a.secreta;
    vinculante_ = formal && a.vinculante;
    ponderada_ = formal && a.ponderada;
    enVivo_ = false;
    pregunta_ = p;
    opciones_ = std::move(ops);
    regla_ = a.regla.is_object() ? a.regla : json::object();
    desdeMs_ = a.ahoraMs;
    hastaMs_ = 0;
    cuantosPodian_ = std::max(0, a.podian);
    podianPeso_ = std::max<std::int64_t>(0, a.podianPeso);
    presentes_ = std::max(0, a.presentes);
    presentesPeso_ = std::max<std::int64_t>(0, a.presentesPeso);
    // Los votos de la anterior NO se arrastran: son de otra pregunta.
    habilitados_.clear();
    boletas_.clear();
    votos_.clear();
    aparatos_.clear();
    sellados_.clear();
    selladosPeso_.clear();
    ilegible_ = false;
    if (formal) ponerHabilitadosSinLock(a.habilitados);
    return true;
}

Votacion::Base Votacion::ponerHabilitadosSinLock(const Votantes& hs) {
    // Lo que ya se votó queda como está: la boleta, de quién es y el código que la votó.
    std::map<std::string, Emitible> boletas;
    std::map<std::string, std::string> habilitados;
    for (const auto& [clave, b] : boletas_)
        if (votos_.count(clave)) {
            boletas[clave] = b;
            if (const auto h = habilitados_.find(b.dueno); h != habilitados_.end()) habilitados.insert(*h);
        }
    std::set<std::string> siguen; // las boletas que trae la lista nueva
    for (const auto& [codigo, v] : hs) {
        const std::string dueno = marca(codigo);
        if (dueno.empty()) continue;
        habilitados[dueno] = v.nombre;
        bool propia = true; // la primera sin id, la del código; las demás se distinguen por su id
        for (const Boleta& b : v.boletas) {
            if (b.id.empty() && !propia) continue;
            const std::string clave = b.id.empty() ? dueno : marcaDe("socio", b.id);
            if (b.id.empty()) propia = false;
            siguen.insert(clave);
            // Un socio, una boleta, la traiga quien la traiga (emplace no pisa).
            boletas.emplace(clave, Emitible{b.nombre, dueno, std::max<std::int64_t>(0, b.peso), b.poder});
        }
    }
    // Quien votó y se fue sigue en la base de ESTA votación, con las boletas que votó por poder:
    // si no, su voto cuenta y él no, y votan más que los presentes (con «Se fue» desde la puerta
    // se daba vuelta un resultado).
    Base fuera;
    for (const auto& [clave, b] : boletas)
        if (votos_.count(clave) && !siguen.count(clave)) ++fuera.cuantos, fuera.peso += b.peso;
    const auto mismas = [](const std::map<std::string, Emitible>& a, const std::map<std::string, Emitible>& b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const auto& x, const auto& y) {
                   return x.first == y.first && x.second.dueno == y.second.dueno && x.second.peso == y.second.peso &&
                          x.second.porPoder == y.second.porPoder;
               });
    };
    if (habilitados != habilitados_ || !mismas(boletas, boletas_)) ++versionLista_;
    boletas_ = std::move(boletas);
    habilitados_ = std::move(habilitados);
    return fuera;
}

bool Votacion::actualizarHabilitados(const Votantes& hs, int podian, std::int64_t podianPeso, int presentes,
                                     std::int64_t presentesPeso) {
    std::lock_guard<std::mutex> g(m_);
    if (!abierta_ || modo_ != Modo::Formal) return false;
    const Base fuera = ponerHabilitadosSinLock(hs);
    cuantosPodian_ = std::max(0, podian);
    podianPeso_ = std::max<std::int64_t>(0, podianPeso);
    presentes_ = std::max(0, presentes) + fuera.cuantos;
    presentesPeso_ = std::max<std::int64_t>(0, presentesPeso) + fuera.peso;
    return true;
}

std::vector<std::string> Votacion::boletasDeSinLock(const std::string& dueno) const {
    std::vector<std::string> propias, ajenas;
    for (const auto& [clave, b] : boletas_)
        if (b.dueno == dueno) (b.porPoder ? ajenas : propias).push_back(clave);
    propias.insert(propias.end(), ajenas.begin(), ajenas.end());
    return propias;
}

void Votacion::archivarSinLock() {
    if (!hubo_ || pregunta_.empty()) return;
    json e = estadoSinLock(true);
    e["n"] = static_cast<int>(historial_.size()) + 1;
    e["anterior"] = historial_.empty() ? std::string() : historial_.back().value("huella", std::string());
    if (modo_ == Modo::Formal) {
        // En orden alfabético: el orden en que se votó no va a ningún lado.
        std::vector<std::string> cs;
        for (const auto& [clave, opcion] : votos_) cs.push_back(comprobanteSinLock(clave));
        std::sort(cs.begin(), cs.end());
        e["comprobantes"] = cs;
    }
    e["huella"] = huellaDe(e);
    historial_.push_back(std::move(e));
}

bool Votacion::cadenaIntacta(const json& historial) {
    if (!historial.is_array()) return false;
    std::string anterior;
    for (const json& e : historial) {
        if (!e.is_object()) return false;
        const std::string h = e.value("huella", std::string());
        // Las de antes de que hubiera huellas no prueban nada, pero tampoco están cambiadas.
        if (h.empty() && anterior.empty()) continue;
        if (h != huellaDe(e) || e.value("anterior", std::string()) != anterior) return false;
        anterior = h;
    }
    return true;
}

bool Votacion::cadenaCompleta(const json& historial, int n, const std::string& ultimaHuella) {
    if (!cadenaIntacta(historial)) return false;
    if (n <= 0) return true;
    // La n-ésima tiene que estar, con esa huella; después puede haber más, nunca menos.
    for (const json& e : historial)
        if (e.value("n", 0) == n) return ultimaHuella.empty() || e.value("huella", std::string()) == ultimaHuella;
    return false;
}

bool Votacion::cerrar(std::int64_t ahoraMs) {
    std::lock_guard<std::mutex> g(m_);
    if (!abierta_) return false;
    abierta_ = false;
    hastaMs_ = ahoraMs;
    archivarSinLock();
    return true;
}

json Votacion::historial() const {
    std::lock_guard<std::mutex> g(m_);
    json out = json::array();
    for (const json& v : historial_)
        out.push_back(v);
    return out;
}

void Votacion::olvidarHistorial() {
    std::lock_guard<std::mutex> g(m_);
    historial_.clear();
}

bool Votacion::hayAbierta() const {
    std::lock_guard<std::mutex> g(m_);
    return abierta_;
}

bool Votacion::formalAbierta() const {
    std::lock_guard<std::mutex> g(m_);
    return abierta_ && modo_ == Modo::Formal;
}

void Votacion::setMostrarEnVivo(bool si) {
    std::lock_guard<std::mutex> g(m_);
    enVivo_ = si;
}

std::string Votacion::votar(const std::string& quien, const std::string& codigo, int opcion, int boleta,
                            const std::string& boletaId) {
    std::lock_guard<std::mutex> g(m_);
    if (!abierta_) return QT_TRANSLATE_NOOP("web/comun", "la votación no está abierta");
    if (opcion < 0 || static_cast<std::size_t>(opcion) >= opciones_.size())
        return QT_TRANSLATE_NOOP("web/comun", "esa opción no existe");

    if (modo_ != Modo::Formal) {
        // Volver a votar CAMBIA el voto: alguien que se equivoco de boton tiene que
        // poder arreglarlo, y cerrar la urna es lo que lo vuelve definitivo.
        if (quien.empty()) return QT_TRANSLATE_NOOP("web/comun", "no sé de qué teléfono viene");
        votos_[quien] = opcion;
        return {};
    }
    // El navegador NO alcanza: se borra el sitio y se vota de nuevo. Lo que
    // identifica es el codigo, y solo valen los que mando A desde el
    // padron.
    if (codigo.empty()) return QT_TRANSLATE_NOOP("web/comun", "falta el código: en una votación formal hay que identificarse");
    const std::string dueno = marca(codigo);
    if (habilitados_.find(dueno) == habilitados_.end())
        return QT_TRANSLATE_NOOP("web/comun", "ese código no figura entre los que pueden votar");
    std::vector<std::string> cuales = boletasDeSinLock(dueno);
    // Llegó después de que votara por él quien traía su poder.
    if (cuales.empty()) return QT_TRANSLATE_NOOP("web/comun", "por este código ya votó quien lo representa");
    if (!boletaId.empty()) {
        if (std::find(cuales.begin(), cuales.end(), boletaId) == cuales.end()) {
            // La traía y ya no: quien había dado su poder llegó y vota por su cuenta.
            if (const auto b = boletas_.find(boletaId); b != boletas_.end() && b->second.dueno != dueno)
                return QT_TRANSLATE_NOOP("web/comun", "esa persona llegó y vota por su cuenta");
            return QT_TRANSLATE_NOOP("web/comun", "esa boleta no existe");
        }
        cuales = {boletaId};
    } else if (boleta >= 0) {
        if (static_cast<std::size_t>(boleta) >= cuales.size()) return QT_TRANSLATE_NOOP("web/comun", "esa boleta no existe");
        cuales = {cuales[static_cast<std::size_t>(boleta)]};
    }
    // Se puede cambiar, pero desde el mismo teléfono: el código lo conoce también quien lo
    // entregó, y con eso solo no se le puede cambiar el voto a nadie. Uno sellado (ver
    // restaurar) cuenta, pero no se sabe cuál era para sacarlo.
    const std::string aparato = quien.empty() ? std::string() : marcaDe("aparato", quien);
    std::string motivo;
    int hechas = 0;
    for (const std::string& clave : cuales) {
        if (const auto it = votos_.find(clave); it != votos_.end()) {
            if (it->second < 0) {
                motivo = QT_TRANSLATE_NOOP("web/comun", "tu voto ya entró en la cuenta y no se puede cambiar");
                continue;
            }
            const auto a = aparatos_.find(clave);
            if (a != aparatos_.end() && a->second != aparato) {
                motivo = QT_TRANSLATE_NOOP("web/comun", "con este código ya se votó desde otro teléfono");
                continue;
            }
        }
        votos_[clave] = opcion;
        if (!aparato.empty()) aparatos_[clave] = aparato;
        ++hechas;
    }
    return hechas > 0 ? std::string() : motivo;
}

const char* Votacion::codigoDeMotivo(const std::string& m) {
    static const std::pair<const char*, const char*> tabla[] = {
        {"la votación no está abierta", "cerrada"},
        {"esa opción no existe", "opcion"},
        {"falta el código: en una votación formal hay que identificarse", "sin_codigo"},
        {"ese código no figura entre los que pueden votar", "codigo_invalido"},
        {"no sé de qué teléfono viene", "sin_telefono"},
        {"tu voto ya entró en la cuenta y no se puede cambiar", "sellado"},
        {"por este código ya votó quien lo representa", "representado"},
        {"esa boleta no existe", "boleta"},
        {"esa persona llegó y vota por su cuenta", "llego"},
        {"con este código ya se votó desde otro teléfono", "otro_telefono"}};
    for (const auto& [motivo, codigo] : tabla)
        if (m == motivo) return codigo;
    return m.empty() ? "" : "otro";
}

void Votacion::contarSinLock(std::vector<int>& votos, std::vector<std::int64_t>& pesos) const {
    votos.assign(opciones_.size(), 0);
    pesos.assign(opciones_.size(), 0);
    for (std::size_t i = 0; i < opciones_.size(); ++i) {
        if (i < sellados_.size()) votos[i] = sellados_[i];
        if (i < selladosPeso_.size()) pesos[i] = selladosPeso_[i];
    }
    for (const auto& [k, v] : votos_) {
        if (v < 0 || static_cast<std::size_t>(v) >= opciones_.size()) continue;
        ++votos[static_cast<std::size_t>(v)];
        const auto b = boletas_.find(k);
        pesos[static_cast<std::size_t>(v)] += b == boletas_.end() ? kPesoUno : b->second.peso;
    }
}

std::int64_t Votacion::pesoVotadoSinLock() const {
    std::int64_t t = 0;
    for (const auto& [k, v] : votos_) {
        const auto b = boletas_.find(k);
        t += b == boletas_.end() ? kPesoUno : b->second.peso;
    }
    return t;
}

json Votacion::recuentoSinLock() const {
    std::vector<int> votos;
    std::vector<std::int64_t> pesos;
    contarSinLock(votos, pesos);
    json conteo = json::array();
    for (std::size_t i = 0; i < opciones_.size(); ++i) {
        json o{{"opcion", opciones_[i]}, {"votos", votos[i]}};
        if (ponderada_) o["peso"] = pesoJson(pesos[i]);
        conteo.push_back(std::move(o));
    }
    return conteo;
}

bool Votacion::sinSumasSinLock() const { return secreta_ && ponderada_ && !dice(regla_, "sumas"); }
// Se cuentan personas, no boletas: una que trae cuatro poderes y otra que vota sola son dos, y con el
// reparto de cinco boletas se sabría qué votó cada una.
bool Votacion::sinRepartoSinLock() const {
    if (!secreta_ || !dice(regla_, "reservarPocos")) return false;
    std::set<std::string> personas;
    for (const auto& [clave, opcion] : votos_) {
        const auto b = boletas_.find(clave);
        personas.insert(b == boletas_.end() ? clave : b->second.dueno);
    }
    return personas.size() < kVotosParaRepartir;
}

json Votacion::recuentoVisibleSinLock() const {
    json r = recuentoSinLock();
    for (json& o : r) {
        if (sinSumasSinLock()) o.erase("peso");
        if (sinRepartoSinLock()) o.erase("votos");
    }
    return r;
}

bool Votacion::baseDelCuerpoSinLock() const {
    const std::string may = regla_.contains("mayoria") && regla_["mayoria"].is_string() ? regla_["mayoria"].get<std::string>() : std::string();
    static const std::string fin = "_miembros";
    return may.size() > fin.size() && may.compare(may.size() - fin.size(), fin.size(), fin) == 0;
}

json Votacion::decisionSinLock() const {
    if (ilegible_) return {{"veredicto", "ilegible"}, {"ilegible", true}, {"primeros", json::array()}};
    std::vector<int> votos;
    std::vector<std::int64_t> pesos, cabezas;
    contarSinLock(votos, pesos);
    for (const int n : votos) cabezas.push_back(n * kPesoUno);
    const auto de = [this](const char* clave, std::int64_t otro) { return pesoDeJson(regla_, clave, otro); };
    const auto dicho = [this](const char* clave) { return regla_.contains(clave) && regla_[clave].is_string() ? regla_[clave].get<std::string>() : std::string(); };
    std::vector<ba::votos::Medida> medidas;
    if (!ponderada_ || dicho("voto") == "doble") medidas.push_back({cabezas, presentes_ * kPesoUno, de("miembros", cuantosPodian_ * kPesoUno)});
    if (ponderada_) medidas.push_back({pesos, presentesPeso_, de("miembrosPeso", podianPeso_)});
    const int blanco = regla_.contains("blanco") && regla_["blanco"].is_number() ? regla_["blanco"].get<int>() : -1;
    if (blanco < 0 && dicho("tipo") != "eleccion") {
        const std::string may = dicho("mayoria").empty() ? "simple" : dicho("mayoria");
        return {{"mayoria", may}, {"veredicto", ba::votos::decidir(may, medidas)}};
    }
    json d{{"primeros", json::array()}};
    for (const std::size_t i : ba::votos::primeros(medidas.back().cuanto, blanco)) d["primeros"].push_back(opciones_[i]);
    return d;
}

json Votacion::estado() const {
    std::lock_guard<std::mutex> g(m_);
    return estadoSinLock();
}

json Votacion::estadoSinLock(bool archivando) const {
    if (!hubo_) return json{{"hubo", false}};
    // Cerrada, lo que quedó en el historial y nada más: así su huella se puede volver a calcular.
    if (!abierta_ && !archivando && !historial_.empty() && historial_.back().value("desdeMs", std::int64_t{0}) == desdeMs_) return historial_.back();
    json e{{"hubo", true},
           {"abierta", abierta_},
           {"modo", nombreDeModo(modo_)},
           {"secreta", secreta_},
           {"enVivo", enVivo_},
           {"pregunta", pregunta_},
           {"desdeMs", desdeMs_},
           {"votaron", static_cast<int>(votos_.size())},
           {"podian", cuantosPodian_},
           {"vinculante", vinculante_},
           {"opciones", opciones_},
           {"hastaMs", hastaMs_},
           {"resultado", recuentoALaVistaSinLock() && !ilegible_ ? recuentoVisibleSinLock() : json::array()}};
    // El quorum, dicho: «votaron 12 de 40» y no solo «12». Sin el
    // denominador, dos a favor y cero en contra parece unanime cuando en
    // realidad no vino nadie.
    if (modo_ == Modo::Formal) {
        e["ponderada"] = ponderada_;
        e["regla"] = regla_;
        e["presentes"] = presentes_;
        if (ponderada_) {
            e["podianPeso"] = pesoJson(podianPeso_);
            e["presentesPeso"] = pesoJson(presentesPeso_);
            e["votaronPeso"] = pesoJson(pesoVotadoSinLock());
        }
        // En una secreta los coeficientes los conocen todos por la liquidación: decir cuánto sumó cada
        // opción es decir quién la votó, y qué mayorías se alcanzaron también. Se dice lo que se decidió.
        if (ilegible_) e["ilegible"] = true;
        if (secreta_ && !abierta_) {
            e["decision"] = decisionSinLock();
            if (sinSumasSinLock()) e["pesoReservado"] = true;
            if (sinRepartoSinLock()) e["repartoReservado"] = true;
        }
        json quienes = json::array();
        for (const auto& [clave, opcion] : votos_) {
            const auto it = boletas_.find(clave);
            json q{{"nombre", it == boletas_.end() ? std::string() : it->second.nombre}};
            if (it != boletas_.end() && it->second.porPoder) {
                const auto h = habilitados_.find(it->second.dueno);
                q["por"] = h == habilitados_.end() ? std::string() : h->second;
            }
            if (ponderada_ && it != boletas_.end()) q["peso"] = pesoJson(it->second.peso);
            // SECRETA no es anonima: para el acta hace falta saber QUE FULANO
            // VOTO —si no, no hay como probar el quorum— y puede no
            // corresponder saber QUE voto.
            if (!secreta_ && opcion >= 0) q["opcion"] = opciones_[static_cast<std::size_t>(opcion)];
            quienes.push_back(q);
        }
        e["quienes"] = quienes;
        json faltan = json::array();
        for (const auto& [clave, b] : boletas_)
            if (votos_.find(clave) == votos_.end()) faltan.push_back(b.nombre);
        e["faltanVotar"] = faltan;
    }
    return e;
}

json Votacion::foto() const {
    std::lock_guard<std::mutex> g(m_);
    json hs = json::object();
    for (const auto& [c, n] : habilitados_) hs[c] = n;
    json f{{"hubo", hubo_},          {"abierta", abierta_},   {"modo", nombreDeModo(modo_)},
           {"secreta", secreta_},    {"enVivo", enVivo_},     {"pregunta", pregunta_},
           {"opciones", opciones_},  {"desdeMs", desdeMs_},   {"hastaMs", hastaMs_},
           {"podian", cuantosPodian_}, {"habilitados", hs},   {"historial", historial_},
           {"vinculante", vinculante_}, {"ponderada", ponderada_}, {"regla", regla_},
           {"podianPeso", pesoJson(podianPeso_)}, {"presentes", presentes_},
           {"presentesPeso", pesoJson(presentesPeso_)}, {"aparatos", aparatos_}};
    json bs = json::object();
    for (const auto& [clave, b] : boletas_)
        bs[clave] = {{"nombre", b.nombre}, {"dueno", b.dueno}, {"peso", pesoJson(b.peso)}, {"poder", b.porPoder}};
    f["boletas"] = bs;
    if (secreta_) {
        // Quiénes votaron y, cifrado, cuántos votos tiene cada opción; nunca quién votó qué. (En
        // claro tampoco alcanza: comparando dos fotos seguidas se ve qué sumó cada uno.)
        json quienes = json::array();
        for (const auto& [k, v] : votos_) quienes.push_back(k);
        std::vector<int> votos;
        std::vector<std::int64_t> pesos;
        contarSinLock(votos, pesos);
        const std::string s = sal();
        // Siempre del mismo largo: si creciera con los números, se vería cómo va cada voto.
        std::string claro = volcar(json{{"votos", votos}, {"pesos", pesos}});
        claro.resize(std::max(claro.size(), 32 + opciones_.size() * 32), ' ');
        const std::string cifrado = cifrar(claro, s);
        f["votaron"] = quienes;
        if (ilegible_) f["ilegible"] = true; // se vuelve a cifrar con la clave nueva: que no parezca leído
        f["recuento"] = {{"sal", s}, {"cifrado", cifrado}, {"firma", marcaDe("recuento", s + cifrado)}};
    } else {
        json vs = json::object();
        for (const auto& [k, v] : votos_) vs[k] = v;
        f["votos"] = vs;
    }
    return f;
}

void Votacion::restaurar(const json& f) {
    std::lock_guard<std::mutex> g(m_);
    abierta_ = hubo_ = secreta_ = enVivo_ = vinculante_ = ponderada_ = false;
    modo_ = Modo::Encuesta;
    pregunta_.clear();
    opciones_.clear();
    desdeMs_ = hastaMs_ = 0;
    cuantosPodian_ = 0;
    habilitados_.clear();
    boletas_.clear();
    votos_.clear();
    aparatos_.clear();
    sellados_.clear();
    selladosPeso_.clear();
    ilegible_ = false;
    regla_ = json::object();
    podianPeso_ = presentesPeso_ = 0;
    presentes_ = 0;
    historial_.clear();
    if (!f.is_object()) return;
    hubo_ = f.value("hubo", false);
    abierta_ = hubo_ && f.value("abierta", false);
    modoDeNombre(f.value("modo", std::string("encuesta")), modo_);
    secreta_ = f.value("secreta", false);
    enVivo_ = f.value("enVivo", false);
    pregunta_ = recortar(f.value("pregunta", std::string()), kMaxTexto);
    for (const json& o : f.value("opciones", json::array()))
        if (o.is_string() && opciones_.size() < kMaxOpciones) opciones_.push_back(recortar(o.get<std::string>(), kMaxTexto));
    desdeMs_ = f.value("desdeMs", std::int64_t{0});
    hastaMs_ = f.value("hastaMs", std::int64_t{0});
    cuantosPodian_ = std::max(0, f.value("podian", 0));
    // (Copias con nombre: iterar los items() de un temporal deja colgada la referencia.)
    // Una foto de antes trae los códigos en claro: pasan a marcas (ver Votacion.hpp).
    const auto deFoto = [this](const std::string& k) { return k.rfind("c:", 0) == 0 ? k : marca(k); };
    const json hs = f.value("habilitados", json::object());
    for (const auto& [c, n] : hs.items())
        if (n.is_string()) habilitados_[deFoto(c)] = n.get<std::string>();
    vinculante_ = f.value("vinculante", false);
    ponderada_ = f.value("ponderada", false);
    if (f.contains("regla") && f["regla"].is_object()) regla_ = f["regla"];
    podianPeso_ = pesoDeJson(f, "podianPeso", std::int64_t{cuantosPodian_} * kPesoUno);
    presentes_ = std::max(0, f.value("presentes", static_cast<int>(habilitados_.size())));
    presentesPeso_ = pesoDeJson(f, "presentesPeso", std::int64_t{presentes_} * kPesoUno);
    const json bs = f.value("boletas", json::object());
    for (const auto& [clave, b] : bs.items())
        if (b.is_object())
            boletas_[clave] = {b.value("nombre", std::string()), b.value("dueno", std::string()),
                               pesoDeJson(b, "peso", kPesoUno), b.value("poder", false)};
    // Una foto de antes de las boletas: una por código.
    if (!f.contains("boletas") && modo_ == Modo::Formal)
        for (const auto& [c, n] : habilitados_) boletas_[c] = {n, c, kPesoUno, false};
    const json as = f.value("aparatos", json::object());
    for (const auto& [clave, a] : as.items())
        if (a.is_string()) aparatos_[clave] = a.get<std::string>();
    const auto opcionValida = [this](const json& v) {
        return v.is_number_integer() && v.get<int>() >= 0 && static_cast<std::size_t>(v.get<int>()) < opciones_.size();
    };
    const json vs = f.value("votos", json::object());
    const bool formal = modo_ == Modo::Formal;
    for (const auto& [k, v] : vs.items())
        if (opcionValida(v)) votos_[formal && !boletas_.count(k) ? deFoto(k) : k] = v.get<int>();
    for (const json& k : f.value("votaron", json::array()))
        if (k.is_string()) votos_[formal && !boletas_.count(k.get<std::string>()) ? deFoto(k.get<std::string>()) : k.get<std::string>()] = -1;
    for (const json& n : f.value("conteo", json::array()))
        sellados_.push_back(n.is_number_integer() ? std::max(0, n.get<int>()) : 0);
    if (const json rc = f.value("recuento", json::object()); rc.is_object() && rc.contains("cifrado")) {
        const std::string s = rc.value("sal", std::string()), cifrado = rc.value("cifrado", std::string());
        const json c = rc.value("firma", std::string()) == marcaDe("recuento", s + cifrado)
                           ? json::parse(cifrar(cifrado, s), nullptr, false)
                           : json();
        if (c.is_object()) {
            sellados_ = c.value("votos", std::vector<int>{});
            selladosPeso_ = c.value("pesos", std::vector<std::int64_t>{});
        } else {
            // Otra clave (otra computadora, el almacén perdido) o el archivo tocado: los votos están,
            // pero no se sabe qué dijeron. Antes se contaban como si nadie hubiera votado nada.
            ilegible_ = std::any_of(votos_.begin(), votos_.end(), [](const auto& v) { return v.second < 0; });
        }
    }
    if (f.value("ilegible", false) == true) ilegible_ = true;
    if (selladosPeso_.empty())
        for (int n : sellados_) selladosPeso_.push_back(std::int64_t{n} * kPesoUno);
    for (const json& h : f.value("historial", json::array()))
        if (h.is_object()) historial_.push_back(h);
}

void Votacion::setClaveCodigos(const std::string& clave) {
    std::lock_guard<std::mutex> g(m_);
    claveCodigos_ = clave;
}

std::string Votacion::marca(const std::string& codigo) const {
    // (Sin candado: la clave se pone una vez, antes de abrir o restaurar.)
    if (codigo.empty()) return {};
    return "c:" + ba::crypto::hmacSha256Hex(claveCodigos_, "votante:" + codigo).substr(0, 32);
}

std::string Votacion::marcaDe(const char* que, const std::string& valor) const {
    return std::string(1, que[0]) + ":" + ba::crypto::hmacSha256Hex(claveCodigos_, std::string(que) + ":" + valor).substr(0, 32);
}

std::string Votacion::comprobanteSinLock(const std::string& boleta) const {
    // Ocho símbolos, en mayúsculas: se copia a mano del teléfono al acta impresa.
    std::string h = ba::crypto::hmacSha256Hex(claveCodigos_, "comprobante:" + std::to_string(desdeMs_) + ":" + boleta).substr(0, 8);
    for (char& c : h) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return h.substr(0, 4) + "-" + h.substr(4);
}

std::string Votacion::cifrar(const std::string& texto, const std::string& s) const {
    // De texto a hexadecimal y al revés (el JSON del recuento empieza siempre con «{»).
    const bool cifra = !texto.empty() && texto[0] == '{';
    std::string bytes;
    if (cifra) bytes = texto;
    else
        for (std::size_t i = 0; i + 1 < texto.size(); i += 2)
            bytes.push_back(static_cast<char>(std::strtol(texto.substr(i, 2).c_str(), nullptr, 16)));
    std::string tira;
    for (std::size_t i = 0; tira.size() < bytes.size(); ++i) {
        const std::string b = ba::crypto::hmacSha256Hex(claveCodigos_, "tira:" + s + ":" + std::to_string(i));
        for (std::size_t k = 0; k + 1 < b.size(); k += 2)
            tira.push_back(static_cast<char>(std::strtol(b.substr(k, 2).c_str(), nullptr, 16)));
    }
    for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<char>(bytes[i] ^ tira[i]);
    if (!cifra) return bytes;
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (const char c : bytes) {
        out.push_back(hex[(static_cast<unsigned char>(c) >> 4) & 15]);
        out.push_back(hex[static_cast<unsigned char>(c) & 15]);
    }
    return out;
}

bool Votacion::conoce(const std::string& codigo) const {
    std::lock_guard<std::mutex> g(m_);
    return !codigo.empty() && habilitados_.count(marca(codigo)) > 0;
}

json Votacion::estadoPublico(const std::string& quien, const std::string& codigo) const {
    std::lock_guard<std::mutex> g(m_);
    if (!hubo_) return json{{"hay", false}};
    json e{{"hay", true},
           {"abierta", abierta_},
           {"modo", nombreDeModo(modo_)},
           {"secreta", secreta_},
           {"vinculante", vinculante_},
           {"pregunta", pregunta_},
           {"opciones", opciones_},
           {"miVoto", -1},
           {"votaron", static_cast<int>(votos_.size())},
           {"desdeMs", desdeMs_}}; // cuál votación es: el teléfono recuerda su voto por esto
    if (modo_ != Modo::Formal) {
        if (const auto mio = votos_.find(quien); mio != votos_.end()) e["miVoto"] = mio->second;
    } else {
        if (ponderada_) {
            e["podianPeso"] = pesoJson(podianPeso_);
            // Sobre cuánto es cada porcentaje: la base de la mayoría del asunto, como la ventana y el
            // acta (los presentes; todo el cuerpo si la mayoría es «…_miembros»). No siempre suman 100.
            const bool delCuerpo = baseDelCuerpoSinLock();
            e["basePeso"] = pesoJson(delCuerpo ? pesoDeJson(regla_, "miembrosPeso", podianPeso_) : presentesPeso_);
            e["base"] = delCuerpo ? "miembros" : "presentes";
        }
        e["presentes"] = presentes_;
        e["lista"] = versionLista_; // si cambia, llegó o se fue alguien: cada teléfono vuelve a preguntar qué puede votar
        const std::string dueno = marca(codigo);
        const std::vector<std::string> mias = codigo.empty() ? std::vector<std::string>{} : boletasDeSinLock(dueno);
        e["puedeVotar"] = !mias.empty();
        const std::string aparato = quien.empty() ? std::string() : marcaDe("aparato", quien);
        json bs = json::array(), cs = json::array();
        int comun = -2; // lo que votó en todas, si es lo mismo
        std::size_t selladas = 0;
        for (std::size_t i = 0; i < mias.size(); ++i) {
            const Emitible& b = boletas_.at(mias[i]);
            const auto v = votos_.find(mias[i]);
            const auto a = aparatos_.find(mias[i]);
            // Qué votó, solo al teléfono que votó (ver Votacion.hpp).
            const bool suyo = a != aparatos_.end() ? a->second == aparato : !secreta_;
            // En una secreta ni a ése: el teléfono de la mesa pasa de mano en mano.
            const int que = v != votos_.end() && suyo && !secreta_ ? v->second : -1;
            json x{{"n", static_cast<int>(i)}, {"id", mias[i]}, {"nombre", b.nombre}, {"poder", b.porPoder}, {"voto", v != votos_.end()}, {"miVoto", que}};
            if (ponderada_) x["peso"] = pesoJson(b.peso);
            if (v != votos_.end() && v->second < 0) x["sellado"] = true, ++selladas; // ver restaurar
            bs.push_back(std::move(x));
            if (v != votos_.end() && suyo) cs.push_back(comprobanteSinLock(mias[i]));
            comun = comun == -2 || comun == que ? que : -1;
        }
        if (comun >= 0) e["miVoto"] = comun;
        if (mias.size() > 1) e["boletas"] = bs;
        e["yaVoto"] = !mias.empty() && std::all_of(mias.begin(), mias.end(), [this](const std::string& k) { return votos_.count(k) > 0; });
        if (!cs.empty()) e["comprobantes"] = cs;
        // Ya entró en la cuenta (se siguió después de un corte): el teléfono no dice «podés cambiarlo».
        if (!mias.empty() && selladas == mias.size()) e["sellado"] = true;
    }
    // El resultado mientras esta abierta solo si se dejo. En una votacion
    // formal suele NO quererse: ver que va perdiendo cambia lo que vota el que
    // todavia no voto. En una secreta, nunca.
    if (ilegible_) {
        e["ilegible"] = true; // sin resultado: no se sabe qué votaron los de antes del corte
    } else if (!abierta_ || (enVivo_ && recuentoALaVistaSinLock())) {
        e["resultado"] = recuentoVisibleSinLock();
        if (sinSumasSinLock()) e["pesoReservado"] = true;
        if (sinRepartoSinLock()) e["repartoReservado"] = true;
    }
    return e;
}

} // namespace ba::gateway
