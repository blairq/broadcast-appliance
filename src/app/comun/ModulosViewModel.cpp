// src/app/comun/ModulosViewModel.cpp — ver el .hpp
#include "comun/ModulosViewModel.hpp"

#include "ajustes/Ajustes.hpp"
#include "modulos/Modulos.hpp"

#include <QCoreApplication>

namespace ba::app {

namespace {
QString tr2(const char* t) { return QCoreApplication::translate("modulos", t); }
QString nombreDe(const std::string& id) {
    const modulos::Modulo* m = modulos::porId(id);
    return m != nullptr ? tr2(m->nombre) : QString::fromStdString(id);
}
} // namespace

ModulosViewModel::ModulosViewModel(QObject* parent) : QObject(parent) { ajustesAplicados(); }

QVariantMap ModulosViewModel::prendidos() const {
    QVariantMap out;
    for (const modulos::Modulo& m : modulos::catalogo()) out.insert(QString::fromUtf8(m.id), modulos::prendido(m.id));
    return out;
}

QVariantList ModulosViewModel::lista() const {
    const modulos::Apagados guardado = modulos::apagadosGuardados();
    QVariantList out;
    for (const modulos::Modulo& m : modulos::catalogo()) {
        QStringList depende;
        for (const std::string& d : m.dependeDe) depende << nombreDe(d);
        out << QVariantMap{{"id", QString::fromUtf8(m.id)},
                           {"nombre", tr2(m.nombre)},
                           {"descripcion", tr2(m.descripcion)},
                           {"arranca", tr2(m.arranca)},
                           {"depende", depende},
                           {"prendido", guardado.count(m.id) == 0},
                           {"ahora", modulos::prendido(m.id)},
                           {"incluido", modulos::excluidos().count(m.id) == 0}};
    }
    return out;
}

QVariantList ModulosViewModel::perfiles() const {
    QVariantList out;
    for (const modulos::Perfil& p : modulos::perfiles())
        out << QVariantMap{{"id", QString::fromUtf8(p.id)}, {"nombre", tr2(p.nombre)}, {"descripcion", tr2(p.descripcion)}};
    return out;
}

QString ModulosViewModel::perfil() const { return QString::fromStdString(modulos::perfilDe(modulos::apagadosGuardados())); }

bool ModulosViewModel::pendiente() const { return modulos::pendienteDeReinicio(); }

QString ModulosViewModel::poner(const QString& id, bool prendido) {
    arrastrados_.clear();
    const std::string cual = id.toStdString();
    if (modulos::porId(cual) == nullptr) return tr("No existe el módulo «%1»").arg(id);
    if (prendido && modulos::excluidos().count(cual) != 0) return tr("«%1» no está incluido en esta versión del programa").arg(nombreDe(cual));
    modulos::Apagados a = modulos::apagadosGuardados();
    const std::vector<std::string> cambiaron = prendido ? modulos::prender(a, cual) : modulos::apagar(a, cual);
    if (cambiaron.empty()) return {};
    if (!modulos::ponerParaDespues(a)) return tr("No se pudo guardar qué módulos se usan (Config/modulos.json)");
    for (const std::string& c : cambiaron)
        if (c != cual) arrastrados_ << nombreDe(c);
    if (!arrastrados_.isEmpty())
        emit notify((prendido ? tr("«%1» necesita también: %2") : tr("Sin «%1» se apaga también: %2"))
                        .arg(nombreDe(cual), arrastrados_.join(", ")),
                    "info");
    emit cambio();
    return {};
}

QString ModulosViewModel::ponerPerfil(const QString& id) {
    arrastrados_.clear();
    const modulos::Perfil* p = modulos::perfilPorId(id.toStdString());
    if (p == nullptr) return tr("No existe el perfil «%1»").arg(id);
    if (!modulos::ponerParaDespues(p->apagados)) return tr("No se pudo guardar qué módulos se usan (Config/modulos.json)");
    emit cambio();
    return {};
}

QString ModulosViewModel::ponerLiviana(bool si) {
    if (!aplicar_) return tr("Todavía no se puede: el programa está abriendo");
    // La vista previa, más chica: a 640 se ve bien en una notebook y son cuatro veces menos
    // píxeles que los de fábrica. Rige al próximo arranque (los otros, ya).
    return aplicar_({{"interfaz.efectos", !si}, {"interfaz.precargarPaginas", !si}, {"video.previewDescansa", si}, {"ui.previewWidth", si ? 640 : 1280}});
}

void ModulosViewModel::ajustesAplicados() {
    const bool e = ajustes::siNo("interfaz.efectos", true), p = ajustes::siNo("interfaz.precargarPaginas", true);
    if (e == efectos_ && p == precargar_) return;
    efectos_ = e;
    precargar_ = p;
    emit interfazCambio();
}

} // namespace ba::app

#include "moc_ModulosViewModel.cpp"
