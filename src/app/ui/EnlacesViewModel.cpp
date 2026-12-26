// ============================================================================
// src/app/ui/EnlacesViewModel.cpp — ver EnlacesViewModel.hpp
// ============================================================================
#include "ui/EnlacesViewModel.hpp"

#include <algorithm>
#include <vector>

#include <QCoreApplication>
#include <QPointer>

#include "sala/Direcciones.hpp"
#include "sala/EnlacesSala.hpp"

namespace ba::app {

/// Una fila del catálogo. `sala`: cómo se le pide el enlace a la sala ("" = no
/// se le pide: lo arma el estado de otro servicio o es por persona).
struct ServicioEnlace {
    const char* id;
    const char* grupo;
    const char* nombre;
    const char* para; ///< quién lo usa y para qué
    const char* sala;
    const char* pagina = "";    ///< id del riel donde se maneja en detalle
    bool porPersona = false;    ///< uno por integrante, televisor, invitación
    const char* accion = "";    ///< el texto del botón propio, si tiene
};

namespace {

const std::vector<ServicioEnlace>& catalogo() {
    static const std::vector<ServicioEnlace> c = {
        {"invitados", QT_TRANSLATE_NOOP("enlaces", "Conferencia y público"), QT_TRANSLATE_NOOP("enlaces", "Ingreso de invitados"),
         QT_TRANSLATE_NOOP("enlaces", "Los que entran a la conferencia con cámara y micrófono (pasan por el lobby)."), "ingreso", "sala"},
        {"tablero", QT_TRANSLATE_NOOP("enlaces", "Conferencia y público"), QT_TRANSLATE_NOOP("enlaces", "Tablero de oradores"),
         QT_TRANSLATE_NOOP("enlaces", "Una tablet o un monitor que muestra quién habla y su tiempo (solo mirar)."), "tablero", "sala"},
        {"publico", QT_TRANSLATE_NOOP("enlaces", "Conferencia y público"), QT_TRANSLATE_NOOP("enlaces", "Página del público"),
         QT_TRANSLATE_NOOP("enlaces", "La gente de la sala o de afuera: preguntas, urna y votaciones. Se proyecta o se imprime."), "publico",
         "publico"},
        {"invitaciones", QT_TRANSLATE_NOOP("enlaces", "Conferencia y público"), QT_TRANSLATE_NOOP("enlaces", "Invitaciones personales"),
         QT_TRANSLATE_NOOP("enlaces", "Una por persona del padrón: acredita al entrar. Se dan desde el evento."), "", "guion", true},
        {"registro", QT_TRANSLATE_NOOP("enlaces", "Conferencia y público"), QT_TRANSLATE_NOOP("enlaces", "Registro de personas (tótems)"),
         QT_TRANSLATE_NOOP("enlaces", "Una TV con cámara o el celular de quien escanea el QR: se registra hablando. Uno o varios por evento."), "",
         "personas", true},
        {"prompter-control", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Teleprompter: control"),
         QT_TRANSLATE_NOOP("enlaces", "El celular del operador o del orador: avanzar, pausar, velocidad."), "prompter-control", "prompter"},
        {"prompter-orador", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Teleprompter: lo que lee el orador"),
         QT_TRANSLATE_NOOP("enlaces", "La tablet o el monitor del atril."), "prompter-orador", "prompter"},
        {"rotulos", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Rótulos desde el celular"),
         QT_TRANSLATE_NOOP("enlaces", "Cambiar los textos de la escena al aire (nombres, cargos) desde un celular."), "rotulos", "rotulos"},
        {"correccion", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Puesto de corrección de subtítulos"),
         QT_TRANSLATE_NOOP("enlaces", "Una persona que corrige los subtítulos en vivo desde otra computadora."), "correccion"},
        {"botonera", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Botonera en una tablet"),
         QT_TRANSLATE_NOOP("enlaces", "Una tablet como superficie de control. Se empareja con un código de un solo uso (solo red local)."), "",
         "botonera", false, QT_TRANSLATE_NOOP("enlaces", "Emparejar")},
        {"control", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Control web (dashboard)"),
         QT_TRANSLATE_NOOP("enlaces", "Una tablet, notebook o PC como consola completa en el navegador: escenas, PTZ, mezclador, salidas. "
         "Se empareja con un QR y una persona lo aprueba acá (solo red local)."),
         "", "", false, QT_TRANSLATE_NOOP("enlaces", "Emparejar (QR)")},
        {"companion", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "API para Companion (HTTP)"),
         QT_TRANSLATE_NOOP("enlaces", "Bitfocus Companion u otro programa que aprieta botones de la botonera por HTTP."), "", "botonera"},
        {"satellite", QT_TRANSLATE_NOOP("enlaces", "Producción"), QT_TRANSLATE_NOOP("enlaces", "Companion Satellite"),
         QT_TRANSLATE_NOOP("enlaces", "Un Stream Deck conectado a Companion en otra máquina (TCP, no es una página web)."), "", "botonera"},
        {"sesion", QT_TRANSLATE_NOOP("enlaces", "Asamblea"), QT_TRANSLATE_NOOP("enlaces", "Sesión remota"),
         QT_TRANSLATE_NOOP("enlaces", "Cada integrante entra a su banca virtual con su credencial (una por persona)."), "", "asamblea", true},
        {"presidencia", QT_TRANSLATE_NOOP("enlaces", "Asamblea"), QT_TRANSLATE_NOOP("enlaces", "Consola de presidencia"),
         QT_TRANSLATE_NOOP("enlaces", "La presidencia maneja la sesión desde el navegador (una credencial por consola)."), "", "asamblea", true},
        {"web", QT_TRANSLATE_NOOP("enlaces", "Evento y pantallas"), QT_TRANSLATE_NOOP("enlaces", "Web del evento"),
         QT_TRANSLATE_NOOP("enlaces", "La página pública del evento abierto: portada, una por bloque y el cierre."), "", "guion"},
        {"pantallas", QT_TRANSLATE_NOOP("enlaces", "Evento y pantallas"), QT_TRANSLATE_NOOP("enlaces", "Televisores de la sala"),
         QT_TRANSLATE_NOOP("enlaces", "Cada televisor recibe su propio enlace (con permiso de un solo uso) al mandarle algo."), "", "pantallas",
         true},
        {"tunel", QT_TRANSLATE_NOOP("enlaces", "Internet"), QT_TRANSLATE_NOOP("enlaces", "Salida a internet (túnel)"),
         QT_TRANSLATE_NOOP("enlaces", "Lo que hace que los enlaces «de afuera» anden desde cualquier lugar."), "", "configuracion"},
    };
    return c;
}

const ServicioEnlace* buscar(const QString& id) {
    for (const ServicioEnlace& s : catalogo())
        if (id == QLatin1String(s.id)) return &s;
    return nullptr;
}

/// Cuánto se espera para pedir (o volver a pedir) el enlace con clave de la página del evento.
constexpr int kReintentoWebMs = 2000;
constexpr int kEsperaWebMaxMs = 60000;

QVariantMap estado(const char* led, const QString& texto) { return {{"led", led}, {"estado", texto}}; }

/// Un texto del catálogo (marcado con QT_TRANSLATE_NOOP) en el idioma del operador.
QString te(const char* s) { return *s ? QCoreApplication::translate("enlaces", s) : QString(); }


} // namespace

EnlacesViewModel::EnlacesViewModel(Fuentes f, QObject* parent) : QObject(parent), f_(std::move(f)) {
    pedirWeb_.setSingleShot(true);
    connect(&pedirWeb_, &QTimer::timeout, this, &EnlacesViewModel::pedirWeb);
    releerAprobaciones();
    // Lo que lee la vista desde el principio, antes del primer aviso.
    avisados_ = servicios();
    avisadoTunel_ = delTunel();
}

QVariantList EnlacesViewModel::catalogoUi() const {
    QVariantList out;
    int i = 0;
    for (const ServicioEnlace& s : catalogo())
        out << QVariantMap{{"id", QString::fromLatin1(s.id)}, {"grupo", te(s.grupo)}, {"indice", i++}};
    return out;
}

QStringList EnlacesViewModel::grupos() const {
    QStringList out;
    for (const ServicioEnlace& s : catalogo())
        if (!out.contains(te(s.grupo))) out << te(s.grupo);
    return out;
}

void EnlacesViewModel::releerAprobaciones() {
    QVariantMap nuevo;
    for (const auto& [id, a] : f_.aprobaciones)
        nuevo[QString::fromStdString(id)] =
            QVariantMap{{"solicitudes", a.pendientes ? a.pendientes() : QVariantList()},
                        {"perfilModo", a.perfilModo},
                        {"perfiles", a.perfilModo == "lista" && a.perfiles ? a.perfiles() : QVariantList()},
                        {"perfilAyuda", a.perfilAyuda},
                        {"textoAprobar", a.textoAprobar}};
    if (nuevo == aprobaciones_) return;
    aprobaciones_ = nuevo;
    emit aprobacionesCambio();
}

QString EnlacesViewModel::remotoAhora() const {
    const sala::Direcciones* d = f_.direcciones ? f_.direcciones() : nullptr;
    return d != nullptr ? d->remoto() : QString();
}
bool EnlacesViewModel::hayTunel() const { return !remotoAhora().isEmpty(); }

QVariantMap EnlacesViewModel::delTunel() const {
    const QVariantMap t = f_.tunel ? f_.tunel() : QVariantMap();
    return {{"provisorio", t.value("provisorio").toBool()}, {"aviso", t.value("aviso").toString()}, {"fija", t.value("fija").toBool()}};
}
bool EnlacesViewModel::provisorio() const { return avisadoTunel_.value("provisorio").toBool(); }
QString EnlacesViewModel::avisoTunel() const { return avisadoTunel_.value("aviso").toString(); }
bool EnlacesViewModel::direccionFija() const { return avisadoTunel_.value("fija").toBool(); }

QVariantList EnlacesViewModel::servicios() const {
    QVariantList out;
    const QVariantMap t = f_.tunel ? f_.tunel() : QVariantMap();
    for (const ServicioEnlace& s : catalogo()) out << fila(s, t);
    return out;
}

QVariantMap EnlacesViewModel::fila(const ServicioEnlace& s, const QVariantMap& t) const {
    const QString id = QString::fromLatin1(s.id);
    const bool enLinea = f_.salaEnLinea && f_.salaEnLinea();
    // Los enlaces salen de las direcciones (el gateway): la red local y, aparte, afuera.
    const sala::Direcciones* d = f_.direcciones ? f_.direcciones() : nullptr;
    const auto dir = [d](const char* servicio, bool afuera) -> QVariant {
        const std::string u = d != nullptr ? d->url(servicio, afuera) : std::string();
        return u.empty() ? QVariant() : QVariant(QString::fromStdString(u));
    };
    const auto porQue = [d, enLinea](const char* servicio) {
        if (!enLinea || d == nullptr) return tr("El servidor no responde");
        return QString::fromStdString(d->motivo(servicio, false));
    };
    const auto it = urls_.find(s.id);
    const QVariantMap pedido = it != urls_.end() ? it->second : QVariantMap();

    QVariantMap m{{"id", id},
                  {"grupo", te(s.grupo)},
                  {"nombre", te(s.nombre)},
                  {"para", te(s.para)},
                  {"pagina", QString::fromLatin1(s.pagina)},
                  {"porPersona", s.porPersona},
                  {"accion", te(s.accion)},
                  {"activable", false},
                  {"activo", false},
                  {"local", pedido.value("local")},
                  {"remoto", pedido.value("remoto")},
                  {"nota", pedido.value("nota")}};
    const auto poner = [&m](const QVariantMap& e) {
        for (auto i = e.begin(); i != e.end(); ++i) m[i.key()] = i.value();
    };
    // El estado según qué enlaces hay: el local de verdad (no 127.0.0.1) y el de afuera.
    // Sin la sala no anda nada.
    const auto segunEnlaces = [&]() {
        if (!enLinea) return estado("error", tr("El servidor no responde"));
        const QString local = m.value("local").toString();
        const QString nota = m.value("nota").toString();
        const bool hayAfuera = !m.value("remoto").toString().isEmpty();
        if (!local.isEmpty()) return estado("ok", hayAfuera ? tr("Andando, en la red local y desde afuera") : tr("Andando en la red local"));
        // Por qué no hay enlace en la red local: lo que dijo la sala.
        if (*s.sala != '\0') m["nota"] = QVariant(); // ya queda dicho en el estado: no se repite abajo
        if (nota.isEmpty()) return estado("aviso", tr("Pidiendo el enlace…"));
        if (hayAfuera) return estado("aviso", tr("Anda desde afuera; en la red local no: %1").arg(nota));
        return estado("aviso", nota);
    };
    const auto deLaSala = segunEnlaces;

    if (id == "invitados") {
        const bool cerrada = f_.salaCerrada && f_.salaCerrada();
        m["activable"] = true;
        m["activo"] = enLinea && !cerrada;
        poner(enLinea && cerrada ? estado("apagado", tr("Cerrada con llave: nadie nuevo puede entrar")) : deLaSala());
    } else if (std::string(s.sala).size() > 0) {
        poner(deLaSala());
    } else if (id == "botonera") {
        m["local"] = dir("botonera", false);
        m["nota"] = tr("Se abre con el QR de emparejar (Botonera → Generar QR); sin el código no entra.");
        poner(!enLinea                   ? estado("error", tr("El servidor no responde"))
              : m.value("local").isNull() ? estado("aviso", tr("Ninguna tablet llega: %1").arg(porQue("botonera")))
                                          : estado("ok", tr("Lista para emparejar (solo red local)")));
    } else if (id == "control") {
        const QVariantMap c = f_.controlWeb ? f_.controlWeb() : QVariantMap();
        const int conectados = c.value("conectados").toInt();
        m["local"] = dir("control", false);
        m["remoto"] = dir("control", true); // solo si está habilitado desde afuera (lo decide el gateway)
        m["nota"] = (c.value("tunel").toBool() ? tr("Sin emparejar no entra nadie. Aparatos emparejados: %1 · desde afuera, con PIN")
                                               : tr("Sin emparejar no entra nadie. Aparatos emparejados: %1"))
                        .arg(c.value("aparatos").toInt());
        // El LED: verde si hay algún aparato conectado ahora.
        // (Los que esperan aprobación los pone abajo, como en todos los que aprueban.)
        poner(!enLinea                ? estado("error", tr("El servidor no responde"))
              : m.value("local").isNull() ? estado("aviso", tr("Ningún aparato llega: %1").arg(porQue("control")))
              : conectados > 0        ? estado("ok", tr("%n aparato conectado", "", conectados))
                                      : estado("apagado", tr("Ningún aparato conectado ahora")));
    } else if (id == "companion") {
        const QVariantMap a = f_.apiRemota ? f_.apiRemota() : QVariantMap();
        m["activable"] = true;
        m["activo"] = a.value("activo").toBool();
        m["local"] = a.value("url");
        m["nota"] = a.value("aviso").toString().isEmpty() ? tr("Cada programa usa su token (Botonera → API remota).")
                                                          : a.value("aviso").toString();
        poner(!a.value("activo").toBool()       ? estado("apagado", tr("Apagada"))
              : !a.value("aviso").toString().isEmpty() ? estado("aviso", a.value("aviso").toString())
                                                       : estado("ok", tr("Escuchando en la red local")));
    } else if (id == "satellite") {
        const QVariantMap a = f_.satellite ? f_.satellite() : QVariantMap();
        m["activable"] = true;
        m["activo"] = a.value("activo").toBool();
        const QString host = d != nullptr ? d->ip() : QString();
        m["nota"] = tr("En Companion: Satellite → %1, puerto %2 (TCP).")
                        .arg(host.isEmpty() ? tr("esta máquina") : host)
                        .arg(a.value("puerto").toInt());
        poner(!a.value("error").toString().isEmpty() ? estado("error", a.value("error").toString())
              : a.value("activo").toBool()           ? estado("ok", tr("Escuchando en el puerto %1").arg(a.value("puerto").toInt()))
                                                     : estado("apagado", tr("Apagado")));
    } else if (id == "sesion" || id == "presidencia") {
        const char* sv = id == "sesion" ? "sesion" : "presidencia";
        m["local"] = dir(sv, false);
        m["remoto"] = dir(sv, true);
        m["nota"] = m.value("local").isNull() ? QVariant(porQue(sv))
                                              : QVariant(tr("Sin credencial no entra nadie: se dan en Asamblea → Conexiones remotas."));
        poner(segunEnlaces());
    } else if (id == "web") {
        const QVariantMap w = f_.webEvento ? f_.webEvento() : QVariantMap();
        // Si la página reserva algo, el enlace lleva la clave (lo da la sala): con la dirección
        // pelada el invitado vería solo que es privada.
        if (!w.value("conClave").toBool()) {
            m["local"] = w.value("hay").toBool() ? dir("evento", false) : QVariant();
            m["remoto"] = w.value("hay").toBool() ? dir("evento", true) : QVariant();
            // La página es de todos y la clave le suma una parte: ese enlace va aparte, para que
            // nadie reparta la clave sin querer.
            if (w.value("parteConClave").toBool()) {
                m["conClaveLocal"] = pedido.value("local");
                m["conClaveRemoto"] = pedido.value("remoto");
            }
        }
        if (m.value("local").isNull() && m.value("nota").toString().isEmpty() && dir("evento", false).isNull()) m["nota"] = porQue("evento");
        // ba-web es quien la sirve: si se cae una y otra vez o es de otra versión, no está bien.
        const QVariantMap bw = f_.baWeb ? f_.baWeb() : QVariantMap();
        if (!w.value("hay").toBool())
            poner(estado("apagado", w.value("evento").toString().isEmpty()
                                        ? tr("No hay un evento abierto")
                                        : tr("Sin generar: Evento → Web del evento")));
        else if (bw.value("problema").toString() == "version")
            poner(estado("error", tr("El servidor de la página es de otra versión (%1)").arg(bw.value("version").toString())));
        else if (bw.value("cortado").toBool())
            poner(estado("error", tr("El servidor de la página se cae una y otra vez")));
        else if (!bw.isEmpty() && !bw.value("vivo").toBool())
            poner(estado("error", tr("El servidor de la página no responde: se lo está relanzando")));
        else
            poner(segunEnlaces());
    } else if (id == "pantallas") {
        poner(enLinea ? estado("ok", tr("Cada televisor, desde Pantallas")) : estado("error", tr("El servidor no responde")));
    } else if (id == "registro") {
        // Sin enlace acá: el de cada tótem lleva su token y se da desde Personas.
        poner(enLinea ? estado("ok", tr("Uno por tótem, desde Personas → Registro")) : estado("error", tr("El servidor no responde")));
    } else if (id == "invitaciones") {
        poner(enLinea ? estado("ok", tr("Una por persona, desde el evento")) : estado("error", tr("El servidor no responde")));
    } else if (id == "tunel") {
        const QString e = t.value("estado").toString();
        m["activable"] = true;
        m["activo"] = t.value("activo").toBool() || e == "listo" || e == "conectando";
        m["remoto"] = t.value("url").toString().isEmpty() ? QVariant() : t.value("url");
        const QString aviso = t.value("aviso").toString();
        m["nota"] = aviso.isEmpty() ? t.value("texto").toString() : t.value("texto").toString() + "\n" + aviso;
        poner(e == "listo"        ? estado("ok", tr("Conectado por %1").arg(t.value("via").toString()))
              : e == "conectando" ? estado("aviso", tr("Conectando…"))
              : e == "error"      ? estado("error", t.value("texto").toString().isEmpty() ? tr("No se pudo conectar")
                                                                                          : t.value("texto").toString())
                                  : estado("apagado", tr("Apagado: los enlaces de afuera no andan")));
    }

    // Los pedidos que esperan a una persona: en la fila, para aprobarlos acá. Mientras
    // haya alguno, el LED queda en ámbar y el estado lo dice (salvo que no ande).
    m["aprueba"] = false;
    m["pendientes"] = 0;
    m["solicitudes"] = QVariantList();
    if (const auto ap = f_.aprobaciones.find(s.id); ap != f_.aprobaciones.end()) {
        const Aprobaciones& a = ap->second;
        const QVariantList sol = a.pendientes ? a.pendientes() : QVariantList();
        m["aprueba"] = true;
        m["pendientes"] = static_cast<int>(sol.size());
        m["solicitudes"] = sol;
        if (!sol.isEmpty() && m.value("led").toString() != "error")
            poner(estado("aviso", sol.size() == 1 ? a.unoEspera : a.variosEsperan.arg(sol.size())));
    }
    return m;
}

void EnlacesViewModel::pedir(const std::string& id, bool remoto) {
    sala::EnlacesSala* e = f_.enlaces ? f_.enlaces() : nullptr;
    if (e == nullptr) return;
    QPointer<EnlacesViewModel> yo(this);
    const auto listo = [yo, id, remoto](const sala::Enlace& r) {
        if (!yo) return;
        QVariantMap& u = yo->urls_[id];
        const char* campo = remoto ? "remoto" : "local";
        // La página del evento, siempre con su clave: si la sala todavía no recibió lo reservado
        // contesta la dirección pelada, que no sirve para invitar. Se vuelve a pedir, cada vez
        // más espaciado (puede que no haya nada reservado hasta que alguien lo cargue).
        if (id == "web" && r.ok && r.url.find("#k=") == std::string::npos) {
            u[campo] = QVariant();
            if (!yo->pedirWeb_.isActive()) {
                yo->pedirWeb_.start(yo->esperaWebMs_);
                yo->esperaWebMs_ = std::min(yo->esperaWebMs_ * 2, kEsperaWebMaxMs);
            }
            return;
        }
        u[campo] = r.ok ? QVariant(QString::fromStdString(r.url)) : QVariant();
        if (!remoto) u["nota"] = QString::fromStdString(r.mensaje);
        yo->avisar();
    };
    if (id == "invitados") e->ingreso(remoto, false, listo);
    else if (id == "tablero") e->tablero(remoto, listo);
    else if (id == "publico") e->publico(remoto, listo);
    else if (id == "prompter-control") e->prompter(remoto, "control", true, listo);
    else if (id == "prompter-orador") e->prompter(remoto, "orador", false, listo);
    else if (id == "rotulos") e->rotulos(remoto, true, listo);
    else if (id == "correccion") e->correccion(remoto, listo);
    else if (id == "web") e->evento(remoto, listo);
}

void EnlacesViewModel::pedirWeb() {
    const QVariantMap w = f_.webEvento ? f_.webEvento() : QVariantMap();
    if (!w.value("hay").toBool() || !(w.value("conClave").toBool() || w.value("parteConClave").toBool()) || !(f_.salaEnLinea && f_.salaEnLinea())) return;
    pedir("web", false);
    if (hayTunel()) pedir("web", true);
    else urls_["web"].remove("remoto");
}

void EnlacesViewModel::refrescar() {
    const bool tunel = hayTunel();
    pedirWeb();
    for (const ServicioEnlace& s : catalogo()) {
        if (std::string(s.sala).empty()) continue;
        pedir(s.id, false);
        if (tunel)
            pedir(s.id, true);
        else
            urls_[s.id].remove("remoto");
    }
    tuvoTunel_ = remotoAhora();
    tuvoSala_ = f_.salaEnLinea && f_.salaEnLinea();
    releerAprobaciones();
    avisar();
}

void EnlacesViewModel::avisar() {
    avisados_ = servicios();
    avisadoTunel_ = delTunel();
    emit cambio();
}

void EnlacesViewModel::avisarCambio() {
    // Si recién llegó la sala o el túnel, los enlaces cambian: se vuelven a pedir.
    // Una dirección provisoria que se cortó y volvió es otra: los de antes ya no andan.
    const bool sala = f_.salaEnLinea && f_.salaEnLinea();
    if (sala != tuvoSala_ || remotoAhora() != tuvoTunel_) {
        refrescar();
        return;
    }
    // Otro evento: el enlace con clave de antes no sirve. Se pide el nuevo cuando la sala ya
    // recibió la página y las claves de este.
    if (const QVariantMap w = f_.webEvento ? f_.webEvento() : QVariantMap(); w != webDe_) {
        webDe_ = w;
        urls_.erase("web");
        esperaWebMs_ = kReintentoWebMs;
        pedirWeb_.start(esperaWebMs_);
    }
    releerAprobaciones();
    // La foto de la sala llega varias veces por segundo y casi nunca cambia un enlace: solo
    // si cambió (cada aviso rehacía la lista de la vista).
    if (servicios() == avisados_ && delTunel() == avisadoTunel_) return;
    avisar();
}

void EnlacesViewModel::activar(const QString& id, bool activo) {
    QString err;
    if (id == "invitados" && f_.cerrarSala) f_.cerrarSala(!activo);
    else if (id == "companion" && f_.activarApiRemota) f_.activarApiRemota(activo);
    else if (id == "satellite" && f_.activarSatellite) err = f_.activarSatellite(activo);
    else if (id == "tunel" && f_.activarTunel) err = f_.activarTunel(activo);
    else {
        const ServicioEnlace* s = buscar(id);
        err = s == nullptr ? tr("No hay un servicio «%1».").arg(id)
                           : tr("«%1» no se prende ni se apaga desde acá.").arg(te(s->nombre));
    }
    avisar();
    avisarError(err);
}

void EnlacesViewModel::accion(const QString& id) {
    if (id == "control" && f_.emparejarControlWeb) f_.emparejarControlWeb();
}

void EnlacesViewModel::resolver(const QString& servicio, const QString& solicitud, bool aprobar,
                                   const QString& perfil) {
    const auto ap = f_.aprobaciones.find(servicio.toStdString());
    if (ap == f_.aprobaciones.end() || !ap->second.resolver) return avisarError(tr("«%1» no pide aprobaciones.").arg(servicio));
    const QString err = ap->second.resolver(solicitud, aprobar, perfil);
    avisarCambio(); // la fuente también avisa; por si el pedido ya no estaba
    avisarError(err);
}

} // namespace ba::app

#include "moc_EnlacesViewModel.cpp"
