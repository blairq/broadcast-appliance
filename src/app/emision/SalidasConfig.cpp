// src/app/emision/SalidasConfig.cpp — las salidas guardadas y su aire (ver el .hpp)

#include "emision/SalidasConfig.hpp"

#include "i18n/I18nTexto.hpp"
#include "ipc/CanalesSalida.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace ba::app::salidas {

using json = nlohmann::json;

namespace {
bool colorValido(const std::string& c) {
    if (c.size() != 7 || c[0] != '#') return false;
    return std::all_of(c.begin() + 1, c.end(), [](char x) { return std::isxdigit(static_cast<unsigned char>(x)) != 0; });
}
} // namespace

const Salida* Lista::buscar(const std::string& id) const {
    const std::string& b = id.empty() ? std::string(kPorOmision) : id;
    for (const auto& s : salidas)
        if (s.id == b) return &s;
    return nullptr;
}

std::string colorDeFabrica(int n) {
    // La por omisión en rojo (el tally de siempre); las demás, fáciles de distinguir entre sí.
    static const char* kColores[] = {"#E53935", "#1E88E5", "#43A047", "#FB8C00", "#8E24AA", "#00ACC1", "#FDD835", "#6D4C41"};
    return kColores[static_cast<std::size_t>(std::max(0, n)) % (sizeof kColores / sizeof *kColores)];
}

std::string validarId(const std::string& id) {
    // La regla es la de los canales del gateway (ipc/CanalesSalida.hpp): acá, el porqué.
    if (ba::ipc::idDeSalidaValido(id)) return {};
    if (id.empty()) return ba::i18n::traducir("salidas", "falta el id de la salida");
    if (id.size() > ba::ipc::kLargoIdSalida) return ba::i18n::traducir("salidas", "el id de la salida es muy largo (hasta 32)");
    return ba::i18n::traducir("salidas", "el id de la salida va con letras, números, «-» y «_»");
}

namespace {

int cuanto(const json& cuidado) {
    const std::string modo = cuidado.value("modo", std::string());
    return modo == "tapar" ? 2 : modo == "listo" ? 1 : 0;
}

/// El de todas: el que más tapa. Un archivo de cuando cada salida tenía el suyo, o editado a
/// mano, no deja ninguna destapada.
json elMasEstricto(const std::vector<Salida>& salidas) {
    json c = json::object();
    for (const Salida& s : salidas)
        if (cuanto(s.cuidado) > cuanto(c) || c.empty()) c = s.cuidado;
    // Una cámara o una persona queda a la vista solo si lo está en todas las que tapan.
    for (const char* k : {"ver", "personas"}) {
        if (!c.contains(k)) continue;
        json quedan = json::array();
        for (const json& f : c[k])
            if (std::all_of(salidas.begin(), salidas.end(), [&](const Salida& s) {
                    const json suyas = s.cuidado.value(k, json::array());
                    return cuanto(s.cuidado) == 0 || std::find(suyas.begin(), suyas.end(), f) != suyas.end();
                }))
                quedan.push_back(f);
        if (quedan.empty()) c.erase(k);
        else c[k] = std::move(quedan);
    }
    if (std::any_of(salidas.begin(), salidas.end(), [](const Salida& s) { return cuanto(s.cuidado) > 0 && s.cuidado.value("quienes", std::string("todos")) == "todos"; }))
        c.erase("quienes");
    return c;
}

} // namespace

bool grabacionDestapada(const std::vector<json>& cuidados) {
    return std::any_of(cuidados.begin(), cuidados.end(),
                       [](const json& c) { return c.is_object() && cuanto(c) == 2 && !c.value("grabacion", false); });
}

Lista leer(const json& j) {
    Lista l;
    if (j.is_object()) {
        l.tope = std::clamp(j.value("tope", kTopeDeFabrica), 1, kTopeMaximo);
        const json lista = j.value("salidas", json::array()); // con nombre: iterar un temporal es UB
        for (const auto& x : lista) {
            if (!x.is_object()) continue;
            Salida s;
            s.id = x.value("id", std::string());
            if (!validarId(s.id).empty() || l.buscar(s.id) != nullptr) continue; // rota o repetida: afuera
            s.nombre = x.value("nombre", s.id);
            s.color = x.value("color", std::string());
            s.orden = x.value("orden", static_cast<int>(l.salidas.size()));
            s.cuidado = cuidadoDeJson(json::object(), x.value("cuidado", json::object()));
            if (s.id != kPorOmision) {
                s.codificador = x.value("codificador", std::string());
                const json mezcla = x.value("mezcla", json::object());
                if (mezcla.is_object())
                    for (const auto& [f, m] : mezcla.items())
                        if (m.is_object() && m.value("volumen", json()).is_number())
                            s.mezcla[f] = {std::clamp(m["volumen"].get<double>(), 0.0, 4.0), m.value("mute", false)};
                const json grupos = x.value("grupos", json::object());
                if (grupos.is_object())
                    for (const auto& [g, v] : grupos.items())
                        if (v.is_number()) s.grupos[g] = std::clamp(v.get<double>(), 0.0, 4.0);
            }
            l.salidas.push_back(std::move(s));
        }
    }
    // La por omisión existe siempre (un archivo viejo o borrado a mano no la saca).
    if (l.buscar(kPorOmision) == nullptr) {
        Salida p{kPorOmision, kPorOmision, {}, -1, {}, {}, {}, json::object()};
        l.salidas.insert(l.salidas.begin(), std::move(p));
    }
    std::stable_sort(l.salidas.begin(), l.salidas.end(), [](const Salida& a, const Salida& b) {
        // La por omisión primera: es la que ven todos los que no eligen.
        if ((a.id == kPorOmision) != (b.id == kPorOmision)) return a.id == kPorOmision;
        return a.orden < b.orden;
    });
    for (std::size_t i = 0; i < l.salidas.size(); ++i) {
        l.salidas[i].orden = static_cast<int>(i);
        if (!colorValido(l.salidas[i].color)) l.salidas[i].color = colorDeFabrica(static_cast<int>(i));
        if (l.salidas[i].nombre.empty()) l.salidas[i].nombre = l.salidas[i].id;
    }
    const json cuidado = elMasEstricto(l.salidas);
    for (Salida& s : l.salidas) s.cuidado = cuidado;
    return l;
}

json aJson(const Lista& l) {
    json arr = json::array();
    for (const auto& s : l.salidas) {
        json x{{"id", s.id}, {"nombre", s.nombre}, {"color", s.color}, {"orden", s.orden}};
        if (!s.codificador.empty()) x["codificador"] = s.codificador;
        if (!s.mezcla.empty()) {
            json m = json::object();
            for (const auto& [f, k] : s.mezcla) m[f] = {{"volumen", k.volumen}, {"mute", k.mute}};
            x["mezcla"] = m;
        }
        if (!s.grupos.empty()) x["grupos"] = s.grupos;
        if (!s.cuidado.empty()) x["cuidado"] = s.cuidado;
        arr.push_back(std::move(x));
    }
    return {{"tope", l.tope}, {"salidas", arr}};
}

json cuidadoDeJson(const json& antes, const json& cambios, std::string* error) {
    json c = antes.is_object() ? antes : json::object();
    const auto mal = [&](std::string e) {
        if (error != nullptr && error->empty()) *error = std::move(e);
    };
    if (!cambios.is_object()) {
        mal(ba::i18n::traducir("salidas", "`cuidado` va como objeto"));
        return c;
    }
    const auto unaDe = [&](const char* k, std::initializer_list<const char*> valen, const std::string& queVa) {
        const auto it = cambios.find(k);
        if (it == cambios.end()) return;
        const std::string v = it->is_string() ? it->get<std::string>() : std::string();
        if (std::any_of(valen.begin(), valen.end(), [&](const char* x) { return v == x; })) c[k] = v;
        else mal(queVa);
    };
    unaDe("modo", {"apagado", "listo", "tapar"}, ba::i18n::traducir("salidas", "`modo`: apagado, listo o tapar"));
    unaDe("quienes", {"todos", "chicos"}, ba::i18n::traducir("salidas", "`quienes`: todos o chicos"));
    unaDe("estilo", {"pixelar", "color"}, ba::i18n::traducir("salidas", "`estilo`: pixelar o color"));
    if (const auto it = cambios.find("color"); it != cambios.end()) {
        if (it->is_string() && colorValido(it->get<std::string>())) c["color"] = *it;
        else mal(ba::i18n::traducir("salidas", "`color`: #RRGGBB"));
    }
    if (const auto it = cambios.find("grabacion"); it != cambios.end()) {
        if (it->is_boolean()) c["grabacion"] = *it;
        else mal(ba::i18n::traducir("salidas", "`grabacion`: true o false"));
    }
    if (const auto it = cambios.find("detalle"); it != cambios.end()) {
        if (it->is_number_integer() && (*it == 1 || *it == 2)) c["detalle"] = *it;
        else mal(ba::i18n::traducir("salidas", "`detalle`: 1 o 2"));
    }
    const auto lista = [&](const char* k, const std::string& queVa) {
        const auto it = cambios.find(k);
        if (it == cambios.end()) return;
        if (!it->is_array()) return mal(queVa);
        std::set<std::string> v;
        for (const json& x : *it)
            if (x.is_string() && !x.get<std::string>().empty()) v.insert(x.get<std::string>());
        c[k] = v;
    };
    lista("ver", ba::i18n::traducir("salidas", "`ver`: la lista de las fuentes que no se tapan"));
    lista("personas", ba::i18n::traducir("salidas", "`personas`: la lista de las personas que no se tapan"));
    // Lo de fábrica no se anota.
    for (const auto& [k, v] : {std::pair<const char*, json>{"modo", "apagado"}, {"quienes", "todos"}, {"estilo", "pixelar"}, {"grabacion", false},
                              {"detalle", 1}, {"ver", json::array()}, {"personas", json::array()}})
        if (c.contains(k) && c[k] == v) c.erase(k);
    return c;
}

std::string agregar(Lista& l, Salida s) {
    if (std::string e = validarId(s.id); !e.empty()) return e;
    if (l.buscar(s.id) != nullptr) return ba::i18n::llenar(ba::i18n::traducir("salidas", "ya hay una salida «%1»"), {s.id});
    if (static_cast<int>(l.salidas.size()) >= l.tope)
        return ba::i18n::llenar(ba::i18n::traducir("salidas", "ya hay %1 salidas, que es el tope (se cambia en Config/salidas.json)"),
                                {std::to_string(l.tope)});
    if (s.color.empty() || !colorValido(s.color)) s.color = colorDeFabrica(static_cast<int>(l.salidas.size()));
    if (s.nombre.empty()) s.nombre = s.id;
    s.orden = static_cast<int>(l.salidas.size());
    if (!l.salidas.empty()) s.cuidado = l.salidas.front().cuidado; // nace tapada como las demás
    l.salidas.push_back(std::move(s));
    return {};
}

std::string quitar(Lista& l, const std::string& id) {
    if (id.empty() || id == kPorOmision) return ba::i18n::traducir("salidas", "la salida por omisión no se puede borrar");
    const auto it = std::find_if(l.salidas.begin(), l.salidas.end(), [&](const Salida& s) { return s.id == id; });
    if (it == l.salidas.end()) return ba::i18n::llenar(ba::i18n::traducir("salidas", "no hay una salida «%1»"), {id});
    l.salidas.erase(it);
    for (std::size_t i = 0; i < l.salidas.size(); ++i) l.salidas[i].orden = static_cast<int>(i);
    return {};
}

std::string editar(Lista& l, const std::string& id, const json& cambios) {
    const auto it = std::find_if(l.salidas.begin(), l.salidas.end(), [&](const Salida& x) { return x.id == (id.empty() ? kPorOmision : id); });
    Salida* s = it == l.salidas.end() ? nullptr : &*it;
    if (s == nullptr) return ba::i18n::llenar(ba::i18n::traducir("salidas", "no hay una salida «%1»"), {id});
    if (cambios.contains("color")) {
        const std::string c = cambios.value("color", std::string());
        if (!colorValido(c)) return ba::i18n::traducir("salidas", "`color`: #RRGGBB");
        s->color = c;
    }
    if (cambios.contains("codificador")) {
        const std::string c = cambios.value("codificador", std::string());
        static const std::set<std::string> kAlias{"", "auto", "nvenc", "qsv", "amf", "vaapi", "videotoolbox", "x264"};
        if (!kAlias.count(c))
            return ba::i18n::traducir("salidas", "`codificador`: auto, nvenc, qsv, amf, vaapi, videotoolbox o x264 (vacío: el de la configuración)");
        if (s->id == kPorOmision && !c.empty())
            return ba::i18n::traducir("salidas", "el codificador de la salida por omisión es el de la configuración");
        s->codificador = c;
    }
    if (cambios.contains("nombre")) {
        const std::string n = cambios.value("nombre", std::string());
        s->nombre = n.empty() ? s->id : n;
    }
    if (cambios.contains("cuidado")) {
        std::string e;
        json c = cuidadoDeJson(s->cuidado, cambios["cuidado"], &e);
        if (!e.empty()) return e;
        for (Salida& x : l.salidas) x.cuidado = c;
    }
    return {};
}

bool ponerMando(Lista& l, const std::string& id, const std::string& fuente, const Mando& m) {
    if (id.empty() || id == kPorOmision || fuente.empty()) return false;
    for (auto& s : l.salidas)
        if (s.id == id) {
            const auto it = s.mezcla.find(fuente);
            if (it != s.mezcla.end() && it->second == m) return false;
            s.mezcla[fuente] = m;
            return true;
        }
    return false;
}

bool ponerGrupo(Lista& l, const std::string& id, const std::string& grupo, double ganancia) {
    if (id.empty() || id == kPorOmision || grupo.empty()) return false;
    for (auto& s : l.salidas)
        if (s.id == id) {
            const auto it = s.grupos.find(grupo);
            const bool uno = std::abs(ganancia - 1.0) < 1e-6;
            if (uno ? it == s.grupos.end() : it != s.grupos.end() && std::abs(it->second - ganancia) < 1e-6) return false;
            if (uno) s.grupos.erase(grupo);
            else s.grupos[grupo] = ganancia;
            return true;
        }
    return false;
}

std::string salidaDeDestino(const json& destino) {
    const std::string s = destino.is_object() ? destino.value("salida", std::string()) : std::string();
    return s.empty() ? std::string(kPorOmision) : s;
}

int destinosDe(const json& destinos, const std::string& salida) {
    int n = 0;
    if (destinos.is_array())
        for (const auto& d : destinos)
            if (salidaDeDestino(d) == salida) ++n;
    return n;
}

std::string destinosDeBorrada(json& destinos, const Lista& l, const std::string& salida, const std::string& aDonde,
                              std::vector<std::string>* borrados) {
    const int n = destinosDe(destinos, salida);
    if (n == 0) return {};
    if (aDonde.empty())
        return ba::i18n::llenar(ba::i18n::traducir("salidas", "«%1» tiene %2 destinos guardados: decí si pasan a otra salida "
                                                              "(su id) o se borran («borrar»)"),
                                {salida, std::to_string(n)});
    const bool borrar = aDonde == "borrar";
    if (!borrar && (aDonde == salida || l.buscar(aDonde) == nullptr))
        return ba::i18n::llenar(ba::i18n::traducir("salidas", "los destinos no pueden pasar a «%1»: tiene que ser otra salida"),
                                {aDonde});
    json quedan = json::array();
    for (auto d : destinos) {
        if (salidaDeDestino(d) != salida) {
            quedan.push_back(std::move(d));
        } else if (borrar) {
            if (borrados != nullptr) borrados->push_back(d.value("id", std::string()));
        } else {
            if (aDonde == kPorOmision) d.erase("salida");
            else d["salida"] = aDonde;
            quedan.push_back(std::move(d));
        }
    }
    destinos = std::move(quedan);
    return {};
}

const Aire& AlAire::de(const std::string& id) const {
    static const Aire kNada;
    const auto it = salidas.find(id.empty() ? std::string(kPorOmision) : id);
    return it == salidas.end() ? kNada : it->second;
}

Placa placaDeJson(const json& j) {
    Placa p;
    if (!j.is_object()) return p;
    // Un campo de otro tipo no tira: cuenta como apagado (es un archivo que vuelve de un corte).
    const auto si = [&j](const char* k) {
        const auto c = j.find(k);
        return c != j.end() && c->is_boolean() && c->get<bool>();
    };
    const auto texto = [&j](const char* k) {
        const auto c = j.find(k);
        return c != j.end() && c->is_string() ? c->get<std::string>() : std::string();
    };
    p.ftb = si("ftb");
    p.ftbAudio = si("ftb_audio");
    p.placa = si("placa");
    p.placaAudio = si("placa_audio");
    p.texto = texto("placa_texto");
    p.imagen = texto("placa_imagen");
    return p;
}

json aJson(const Placa& p) {
    return {{"ftb", p.ftb}, {"ftb_audio", p.ftbAudio}, {"placa", p.placa}, {"placa_texto", p.texto}, {"placa_imagen", p.imagen},
            {"placa_audio", p.placaAudio}};
}

AlAire leerAlAire(const json& j) {
    AlAire a;
    if (!j.is_object()) return a;
    a.version = j.value("version", 1);
    // Un archivo de antes de «cerrado» cuenta como cierre ordenado.
    a.cerrado = j.value("cerrado", true);
    if (const auto l = j.find("linea"); l != j.end() && l->is_object()) a.linea = *l;
    Aire& p = a.salidas[kPorOmision];
    p.escena = j.value("escena", std::string());
    p.escenaId = j.value("escena_id", std::string());
    p.transmitiendo = j.value("streaming", false);
    p.grabando = j.value("recording", false);
    const json todas = j.value("salidas", json::object());
    for (const auto& [id, x] : todas.items()) {
        if (!x.is_object() || !validarId(id).empty()) continue;
        Aire& s = a.salidas[id];
        s.escena = x.value("escena", s.escena);
        s.escenaId = x.value("escena_id", s.escenaId);
        s.transmitiendo = x.value("streaming", s.transmitiendo);
        s.grabando = x.value("recording", s.grabando);
        if (const json d = x.value("destinos", json::array()); d.is_array())
            for (const json& id : d)
                if (id.is_string()) s.destinos.push_back(id.get<std::string>());
        if (const auto pl = x.find("placa"); pl != x.end()) s.placa = placaDeJson(*pl);
    }
    return a;
}

json aJson(const AlAire& a) {
    const Aire& p = a.de(kPorOmision);
    json todas = json::object();
    for (const auto& [id, s] : a.salidas) {
        todas[id] = {{"escena", s.escena}, {"streaming", s.transmitiendo}, {"recording", s.grabando}, {"destinos", s.destinos},
                     {"placa", aJson(s.placa)}};
        if (!s.escenaId.empty()) todas[id]["escena_id"] = s.escenaId;
    }
    json j{{"version", kVersionAire}, {"streaming", p.transmitiendo}, {"recording", p.grabando}, {"escena", p.escena},
           {"cerrado", a.cerrado}, {"salidas", todas}};
    if (!p.escenaId.empty()) j["escena_id"] = p.escenaId;
    if (a.linea.is_object()) j["linea"] = a.linea;
    return j;
}

void sumarSeccionesViejas(AlAire& a, const json& placa, const json& linea) {
    if (placa.is_object()) {
        // La por omisión en los campos sueltos; las demás, en `salidas` (si son ids válidos).
        a.salidas[kPorOmision].placa = placaDeJson(placa);
        const json otras = placa.value("salidas", json::object());
        if (otras.is_object())
            for (const auto& [id, x] : otras.items())
                if (validarId(id).empty()) a.salidas[id].placa = placaDeJson(x);
    }
    if (linea.is_object() && !a.linea.is_object()) a.linea = linea;
}

} // namespace ba::app::salidas
