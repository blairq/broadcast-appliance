// src/app/ui/OficioViewModel.cpp — ver OficioViewModel.hpp
#include "ui/OficioViewModel.hpp"

#include "arranque/ArchivoConfig.hpp"
#include "diag/Registro.hpp"
#include "i18n/I18nTexto.hpp"
#include "ui/RotuladorViewModel.hpp"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>

namespace ba::app {
namespace {
using json = nlohmann::json;

QVariantMap aMapa(const json& j) {
    return QJsonDocument::fromJson(
               QByteArray::fromStdString(j.dump(-1, ' ', false, json::error_handler_t::replace)))
        .object()
        .toVariantMap();
}
json deMapa(const QVariantMap& m) {
    json j = json::parse(
        QJsonDocument(QJsonObject::fromVariantMap(m)).toJson(QJsonDocument::Compact).toStdString(), nullptr,
        false);
    return j.is_object() ? j : json::object();
}
/// El valor de un campo de un gráfico: siempre texto.
QString valorDeCampo(const json& v) {
    return v.is_string() ? QString::fromStdString(v.get<std::string>())
           : v.is_null() ? QString()
                         : QString::fromStdString(v.dump());
}

std::filesystem::path archivoDelEvento(const std::filesystem::path& raiz) {
    return raiz / "Config" / "oficio.json";
}
std::filesystem::path archivoCopia(const std::filesystem::path& raiz) {
    return raiz / "Config" / "oficio.copia.json";
}
std::filesystem::path archivoDelEquipo(const std::filesystem::path& raiz) {
    return raiz / "Config" / "oficio-equipo.json";
}
std::filesystem::path archivoDePasos(const std::filesystem::path& raiz) {
    return raiz / "Config" / "oficio-pasos.json";
}
std::string idDelEvento(const std::filesystem::path& datos) {
    const auto u = datos.generic_u8string();
    return {u.begin(), u.end()};
}
} // namespace

std::string OficioViewModel::tipoDe(const std::string& programa) {
    static const std::map<std::string, std::string> tipos{
        {"deportes", "torneo"},      {"maestros", "clase"},      {"reuniones", "acuerdos"},
        {"gobierno", "expedientes"}, {"iglesias", "cancionero"}, {"asambleas", "acreditacion"},
        {"conferencias", "agenda"},  {"creadores", "programa"},  {"senaletica", "cartelera"},
        {"actos", "nombres"}};
    const auto it = tipos.find(programa);
    return it != tipos.end() ? it->second : std::string();
}

OficioViewModel::OficioViewModel(Partes partes, QObject* parent) : QObject(parent), p_(std::move(partes)) {
    // Los gráficos se revisan juntando los avisos: uno solo por vuelta, y nunca adentro de otro.
    graficos_.setSingleShot(true);
    graficos_.setInterval(0);
    connect(&graficos_, &QTimer::timeout, this, &OficioViewModel::aplicarRotulos);
    if (p_.rotulador != nullptr)
        connect(p_.rotulador, &RotuladorViewModel::cambio, this, &OficioViewModel::revisarGraficos);
    reloj_.setInterval(1000);
    connect(&reloj_, &QTimer::timeout, this, &OficioViewModel::calcular);
    bool habia = false;
    delEvento_ = config::leerObjeto(archivoDelEvento(p_.datos), habia);
    delEquipo_ = config::leerObjeto(archivoDelEquipo(p_.equipo));
    revisarDatos(habia);
    tipo_ = p_.tipo;
    if (tipo_.empty()) tipo_ = oficio::texto(delEvento_, "elegido");
    if (tipo_.empty()) tipo_ = "torneo";
    cargar();
}

OficioViewModel::~OficioViewModel() = default;

// Un proyecto ya usado se reconoce por la copia que deja cada guardado, o por los pasos de este
// evento en la instalación. Sin eso es nuevo: no se avisa nada.
void OficioViewModel::revisarDatos(bool habia) {
    const bool roto = habia && delEvento_.empty();
    const bool usado = hayCopia() ||
                       oficio::texto(config::leerObjeto(archivoDePasos(p_.equipo)), "evento") == idDelEvento(p_.datos);
    if (!(roto || (!habia && usado))) return;
    datosPerdidos_ = roto ? tr("Los datos de este proyecto (Config/oficio.json) están dañados: no se pudieron leer.")
                          : tr("No encontramos los datos de este proyecto (Config/oficio.json): se ve como si fuera nuevo.");
    ba::diag::registro().linea(ba::diag::Nivel::Aviso, "oficio", 0,
                               ba::i18n::llenar(ba::i18n::traducir("oficio", "faltan los datos del proyecto %1: %2, %3"),
                                                {idDelEvento(p_.datos), std::string(roto ? "dañado" : "falta"),
                                                 std::string(hayCopia() ? "con copia" : "sin copia")}));
}

bool OficioViewModel::hayCopia() const {
    return !config::leerObjeto(archivoCopia(p_.datos)).empty();
}

bool OficioViewModel::recuperarDatos() {
    const json c = config::leerObjeto(archivoCopia(p_.datos));
    if (c.empty()) return false;
    delEvento_ = c;
    delEvento_.erase("esquema");
    if (p_.tipo.empty() && !oficio::texto(delEvento_, "elegido").empty()) tipo_ = oficio::texto(delEvento_, "elegido");
    config::guardar(archivoDelEvento(p_.datos), delEvento_);
    datosPerdidos_.clear();
    emit datosPerdidosCambio();
    cargar();
    emit cambio();
    emit cambioPublico();
    return true;
}

void OficioViewModel::seguirSinDatos() {
    datosPerdidos_.clear();
    emit datosPerdidosCambio();
}

QStringList OficioViewModel::disponibles() const {
    if (!p_.tipo.empty()) return {QString::fromStdString(p_.tipo)};
    QStringList l;
    for (const oficio::Oficio& o : oficio::oficios())
        l << QString::fromLatin1(o.tipo);
    return l;
}

QVariantMap OficioViewModel::vista() const { return aMapa(vista_); }

oficio::Momento OficioViewModel::momento() const { return p_.momento ? p_.momento() : oficio::Momento{}; }

void OficioViewModel::cargar() {
    mesa_.reset();
    vista_ = json::object(), publico_ = nullptr, rotulos_ = json::array();
    puestos_.clear(), escena_.olvidar(), arranco_ = false;
    if (const oficio::Oficio* o = oficio::buscar(tipo_)) {
        json d = delEvento_.value(tipo_, json());
        if (*o->compartido != '\0') {
            const json c = delEquipo_.value(tipo_, json());
            if (!d.is_object()) d = json::object();
            if (!c.is_null()) d[o->compartido] = c;
        }
        mesa_ = std::make_unique<oficio::Mesa>(*o, std::move(d));
        if (const json p = config::leerObjeto(archivoDePasos(p_.equipo)); oficio::texto(p, "evento") == idDelEvento(p_.datos))
            mesa_->retomar(p, momento().ahoraMs);
    }
    calcular();
    reloj_.start();
}

void OficioViewModel::guardar() {
    if (!mesa_) return;
    const oficio::Oficio& o = mesa_->oficio();
    json d = mesa_->datos();
    if (*o.compartido != '\0') {
        if (delEquipo_.value(tipo_, json()) != d[o.compartido]) {
            delEquipo_[tipo_] = d[o.compartido];
            config::guardar(archivoDelEquipo(p_.equipo), delEquipo_);
        }
        d.erase(o.compartido);
    }
    delEvento_[tipo_] = std::move(d);
    if (p_.tipo.empty()) delEvento_["elegido"] = tipo_;
    config::guardar(archivoDelEvento(p_.datos), delEvento_);
    // La copia de al lado: si el archivo se pierde o se rompe, de acá se recupera (ver revisarDatos).
    config::guardar(archivoCopia(p_.datos), delEvento_);
    json pasos = mesa_->paraGuardar();
    pasos["evento"] = idDelEvento(p_.datos);
    config::guardar(archivoDePasos(p_.equipo), pasos);
}

void OficioViewModel::elegir(const QString& tipo) {
    if (!p_.tipo.empty() || !disponibles().contains(tipo) || tipo == this->tipo()) return;
    tipo_ = tipo.toStdString();
    cargar();
    guardar();
    emit cambio();
    emit cambioPublico();
}

void OficioViewModel::ponerExterno(const std::string& tipo, std::function<json()> leer) {
    externos_[tipo] = std::move(leer);
    if (tipo == tipo_) calcular();
}

const json& OficioViewModel::datos() const {
    static const json nada = json::object();
    return mesa_ ? mesa_->datos() : nada;
}

json OficioViewModel::teclas() const {
    return mesa_ && mesa_->oficio().teclas != nullptr ? mesa_->oficio().teclas() : json::array();
}

json OficioViewModel::acciones() const {
    if (!mesa_) return json::object();
    json a = mesa_->oficio().acciones();
    a["deshacer"] = "";
    return a;
}

json OficioViewModel::paraLaWeb() const {
    // Sin nada cargado, la página no muestra una sección vacía.
    if (publico_.is_null() || (mesa_ && mesa_->datos() == mesa_->oficio().vacio())) return nullptr;
    return {{"tipo", tipo_}, {"v", 1}, {"datos", publico_}};
}

QString OficioViewModel::hacer(const QString& accion, const QVariantMap& datos) {
    return QString::fromStdString(aplicar(accion.toStdString(), deMapa(datos)));
}

std::string OficioViewModel::aplicar(const std::string& accion, const json& datos, bool deAfuera, bool porTelefono) {
    if (!mesa_) return tr("Eso no se maneja desde acá.").toStdString();
    const json antes = mesa_->datos();
    oficio::Momento m = momento();
    m.deAfuera = deAfuera, m.porTelefono = porTelefono;
    const std::string e = mesa_->hacer(accion, datos, m);
    if (!e.empty() || antes == mesa_->datos()) return e;
    guardar();
    calcular();
    emit cambioDatos(QString::fromStdString(accion));
    return {};
}

json OficioViewModel::vistaDeAfuera() const {
    return mesa_ && mesa_->oficio().paraAfuera != nullptr ? mesa_->oficio().paraAfuera(vista_) : vista_;
}

void OficioViewModel::calcular() {
    const oficio::Momento m = momento();
    json v, pub, rot = json::array();
    if (mesa_) {
        v = mesa_->vista(m);
        pub = oficio::publico(v);
        rot = mesa_->oficio().rotulos(v);
        // La programación horaria de la cartelera también manda al abrir el programa.
        if (tipo_ == "cartelera")
            rot.push_back({{"escena", oficio::escenaProgramada(mesa_->datos(), m)}, {"alAbrir", true}});
    } else if (const auto it = externos_.find(tipo_); it != externos_.end()) {
        v = it->second();
        // Lo que va a los gráficos de las escenas, aparte: la página no lo lleva.
        if (v.is_object() && v.contains("rotulos")) {
            rot = std::move(v["rotulos"]);
            v.erase("rotulos");
        }
        pub = v;
    }
    if (!v.is_object()) return;
    if (rot != rotulos_ || !arranco_) {
        rotulos_ = std::move(rot);
        graficos_.start();
    }
    if (v == vista_) return;
    vista_ = std::move(v);
    const bool cambioLoPublico = pub != publico_;
    publico_ = std::move(pub);
    emit cambio();
    if (cambioLoPublico) emit cambioPublico();
}

void OficioViewModel::revisarGraficos() {
    if (!rotulos_.empty()) graficos_.start();
}

void OficioViewModel::aplicarRotulos() {
    const QVariantList fuentes = p_.rotulador != nullptr ? p_.rotulador->fuentes() : QVariantList{};
    QString aviso;
    // Al abrir el programa, lo que está al aire y el atril quedan como estaban, salvo que lo pida.
    const std::string alAire = momento().escena;
    if (const std::string escena = escena_.tomar(rotulos_, alAire, !arranco_, !p_.seVeGente || p_.seVeGente(alAire));
        !escena.empty() && p_.escena && (!p_.hayEscena || p_.hayEscena(escena)))
        p_.escena(escena);
    std::set<qulonglong> suyas; // las fuentes que llena ahora
    for (const json& r : rotulos_) {
        if (!r.is_object() || r.contains("escena")) continue;
        if (r.contains("prompter")) {
            const std::string que = oficio::texto(r, "prompter");
            if (que == prompter_) continue;
            prompter_ = que;
            if ((arranco_ || oficio::logico(r, "alAbrir")) && !que.empty() && p_.prompter) p_.prompter(oficio::texto(r, "titulo"), que);
            continue;
        }
        const bool vaciar = r.contains("vaciar"), ocultar = vaciar || r.contains("ocultar");
        const QString grafico = QString::fromStdString(oficio::texto(r, vaciar ? "vaciar" : ocultar ? "ocultar" : "grafico"));
        const QString soloFuente = QString::fromStdString(oficio::texto(r, "fuente"));
        const bool soloAlAire = oficio::logico(r, "soloAlAire");
        if (grafico.isEmpty()) continue;
        bool esta = false;
        for (const QVariant& x : fuentes) {
            const QVariantMap f = x.toMap();
            if (f.value("grafico").toString() != grafico) continue;
            if (!soloFuente.isEmpty() && f.value("fuente").toString() != soloFuente) continue;
            if (soloAlAire && !f.value("escenaAlAire").toBool()) continue;
            esta = true;
            const qulonglong id = f.value("id").toULongLong();
            json ahora = ocultar ? json(vaciar ? "vacio" : "oculto") : r.value("valores", json::object());
            const auto it = puestos_.find(id);
            // «deEjemplo»: solo en lugar de un «‹…›» de la plantilla (o de lo que ya puso acá); lo que escribió la persona queda.
            const bool soloEjemplo = !ocultar && ahora.empty() && r.contains("deEjemplo");
            if (!ocultar && r.contains("deEjemplo")) {
                const QVariantMap vistos = f.value("valores").toMap();
                for (const auto& [clave, valor] : r["deEjemplo"].items()) {
                    if (ahora.contains(clave)) continue;
                    const QString visto = vistos.value(QString::fromStdString(clave)).toString();
                    const bool suyo = it != puestos_.end() && it->second.is_object() && it->second.contains(clave) &&
                                      visto == valorDeCampo(it->second[clave]).toString();
                    if (suyo || visto.contains(QStringLiteral("‹"))) ahora[clave] = valor;
                }
                if (ahora.empty() && it == puestos_.end()) continue; // nada para cambiarle
            }
            if (!ocultar) suyas.insert(id);
            if (it != puestos_.end() && it->second == ahora) continue;
            // Sin datos: lo que le había puesto (o lo que trajo de antes) no vuelve la próxima vez.
            if (vaciar)
                for (const QVariant& c : f.value("campos").toList())
                    if (const QString clave = c.toMap().value("clave").toString();
                        it == puestos_.end() || !it->second.is_object() || it->second.contains(clave.toStdString()))
                        p_.rotulador->setValor(id, clave, QString());
            puestos_[id] = ahora;
            if (ocultar) {
                p_.rotulador->delOficio(id, {}, {});
                p_.rotulador->ocultar(id);
                continue;
            }
            QVariantMap valores;
            for (const auto& [clave, valor] : ahora.items())
                valores[QString::fromStdString(clave)] = valorDeCampo(valor);
            // Si después lo saca otro (el asistente, el guion) sin estos datos, no sale en blanco.
            p_.rotulador->delOficio(id, grafico, valores);
            for (auto v = valores.cbegin(); v != valores.cend(); ++v)
                p_.rotulador->setValor(id, v.key(), v.value().toString());
            // Sacar un texto de ejemplo no pone al aire un gráfico que estaba guardado.
            if (!soloEjemplo || f.value("reproduciendo").toBool()) p_.rotulador->disparar(id, false);
        }
        if (!esta && !ocultar && oficio::logico(r, "avisar"))
            aviso = tr("La escena que se ve no tiene el gráfico «%1»: sumalo en «Escenas» o pedíselo al "
                       "asistente.")
                        .arg(grafico);
    }
    // Un gráfico que dejó de llenar ya no lleva sus datos si lo usa otro.
    if (p_.rotulador != nullptr)
        for (const qulonglong id : llenas_)
            if (suyas.count(id) == 0) p_.rotulador->delOficio(id, {}, {});
    llenas_ = std::move(suyas);
    arranco_ = true;
    if (aviso == aviso_) return;
    aviso_ = aviso;
    emit avisoCambio();
}

QString OficioViewModel::guardarArchivo(const QString& cual) {
    if (!mesa_) return {};
    std::filesystem::path carpeta = p_.carpetaEvento ? p_.carpetaEvento() : std::filesystem::path{};
    if (carpeta.empty()) carpeta = p_.datos;
    return QDir::toNativeSeparators(
        QString::fromStdWString(mesa_->guardarArchivo(carpeta, cual.toStdString(), momento()).wstring()));
}

} // namespace ba::app

#include "moc_OficioViewModel.cpp"
