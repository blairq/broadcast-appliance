// src/app/ui/OficioViewModel.cpp — ver OficioViewModel.hpp
#include "ui/OficioViewModel.hpp"

#include "arranque/ArchivoConfig.hpp"
#include "evento/TemaEvento.hpp"
#include "i18n/I18nTexto.hpp"
#include "ui/RotuladorViewModel.hpp"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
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
std::filesystem::path archivoDelEquipo(const std::filesystem::path& raiz) {
    return raiz / "Config" / "oficio-equipo.json";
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
    delEvento_ = config::leerObjeto(archivoDelEvento(p_.datos));
    delEquipo_ = config::leerObjeto(archivoDelEquipo(p_.equipo));
    tipo_ = p_.tipo;
    if (tipo_.empty()) tipo_ = oficio::texto(delEvento_, "elegido");
    if (tipo_.empty()) tipo_ = "torneo";
    cargar();
}

OficioViewModel::~OficioViewModel() = default;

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
    puestos_.clear(), arranco_ = false;
    if (const oficio::Oficio* o = oficio::buscar(tipo_)) {
        json d = delEvento_.value(tipo_, json());
        if (*o->compartido != '\0') {
            const json c = delEquipo_.value(tipo_, json());
            if (!d.is_object()) d = json::object();
            if (!c.is_null()) d[o->compartido] = c;
        }
        mesa_ = std::make_unique<oficio::Mesa>(*o, std::move(d));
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

std::string OficioViewModel::aplicar(const std::string& accion, const json& datos) {
    if (!mesa_) return tr("Eso no se maneja desde acá.").toStdString();
    const json antes = mesa_->datos();
    const std::string e = mesa_->hacer(accion, datos, momento());
    if (!e.empty() || antes == mesa_->datos()) return e;
    guardar();
    calcular();
    emit cambioDatos(QString::fromStdString(accion));
    return {};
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
    for (const json& r : rotulos_) {
        if (!r.is_object()) continue;
        if (r.contains("prompter") || r.contains("escena")) {
            const bool esEscena = r.contains("escena");
            const std::string que = oficio::texto(r, esEscena ? "escena" : "prompter");
            std::string& ultimo = esEscena ? escena_ : prompter_;
            if (que == ultimo) continue;
            ultimo = que;
            // Al abrir el programa, lo que está al aire y el atril quedan como estaban, salvo que lo pida.
            if ((!arranco_ && !oficio::logico(r, "alAbrir")) || que.empty()) continue;
            if (esEscena && p_.escena) p_.escena(que);
            if (!esEscena && p_.prompter) p_.prompter(oficio::texto(r, "titulo"), que);
            continue;
        }
        const bool ocultar = r.contains("ocultar");
        const QString grafico = QString::fromStdString(oficio::texto(r, ocultar ? "ocultar" : "grafico"));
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
            const json ahora = ocultar ? json("oculto") : r.value("valores", json::object());
            if (const auto it = puestos_.find(id); it != puestos_.end() && it->second == ahora) continue;
            puestos_[id] = ahora;
            if (ocultar) {
                p_.rotulador->ocultar(id);
                continue;
            }
            for (const auto& [clave, valor] : ahora.items())
                p_.rotulador->setValor(id, QString::fromStdString(clave), valorDeCampo(valor));
            p_.rotulador->disparar(id, false);
        }
        if (!esta && !ocultar && oficio::logico(r, "avisar"))
            aviso = tr("La escena que se ve no tiene el gráfico «%1»: sumalo en «Escenas» o pedíselo al "
                       "asistente.")
                        .arg(grafico);
    }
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

QVariantMap OficioViewModel::subirImagen(const QString& origen) {
    namespace fs = std::filesystem;
    const auto fallo = [](const QString& e) { return QVariantMap{{"archivo", ""}, {"error", e}}; };
    const fs::path evento = p_.carpetaEvento ? p_.carpetaEvento() : fs::path{};
    if (evento.empty()) return fallo(tr("No hay ningún evento abierto."));
    const QString ruta = origen.startsWith("file:") ? QUrl(origen).toLocalFile() : origen;
    const evento::RecursoCopiado r = evento::copiarImagenWeb(evento, fs::path(ruta.toStdWString()));
    if (!r.error.empty()) return fallo(QString::fromStdString(ba::i18n::traducir("evento", r.error.c_str())));
    return {{"archivo", QString::fromStdString(r.archivo)}, {"error", ""}};
}

} // namespace ba::app

#include "moc_OficioViewModel.cpp"
