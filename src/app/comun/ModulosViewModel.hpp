// ============================================================================
// src/app/comun/ModulosViewModel.hpp — prender y apagar secciones, a la vista (Studio.modulos)
//
// La lista y las reglas (de quién depende cada uno, los perfiles, el archivo) son de
// core/modulos/Modulos; acá solo se traducen, se muestran y se piden. Dos tiempos:
//   prendidos   lo que anda EN ESTA CORRIDA (no cambia: por eso la vista lo puede leer
//               al crearse, y Main.qml decide con eso qué páginas existen)
//   lista       lo guardado, que rige al próximo arranque; `pendiente` si no coinciden
//
// Lleva también lo que hace liviana a la interfaz (el vidrio de las tarjetas, precargar
// las páginas): es la misma pregunta —qué puede esta máquina— y esos sí rigen en el acto.
// ============================================================================
#pragma once

#include <functional>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace ba::app {

class ModulosViewModel : public QObject {
    Q_OBJECT
    /// {id: true/false} de esta corrida.
    Q_PROPERTY(QVariantMap prendidos READ prendidos CONSTANT)
    /// [{id, nombre, descripcion, arranca, depende (nombres), prendido, ahora, incluido}]
    Q_PROPERTY(QVariantList lista READ lista NOTIFY cambio)
    /// [{id, nombre, descripcion}]
    Q_PROPERTY(QVariantList perfiles READ perfiles CONSTANT)
    /// El que coincide con lo guardado, o «a_medida».
    Q_PROPERTY(QString perfil READ perfil NOTIFY cambio)
    /// Lo guardado no es lo que anda: hace falta reiniciar el programa.
    Q_PROPERTY(bool pendiente READ pendiente NOTIFY cambio)
    /// El vidrio (desenfoque y sombra) de las tarjetas (ajuste interfaz.efectos).
    Q_PROPERTY(bool efectos READ efectos NOTIFY interfazCambio)
    /// Crear las páginas en segundo plano al abrir (ajuste interfaz.precargarPaginas).
    Q_PROPERTY(bool precargar READ precargar NOTIFY interfazCambio)
    /// Los dos apagados (lo que pone «Poner liviana»).
    Q_PROPERTY(bool liviana READ liviana NOTIFY interfazCambio)

   public:
    explicit ModulosViewModel(QObject* parent = nullptr);

    QVariantMap prendidos() const;
    QVariantList lista() const;
    QVariantList perfiles() const;
    QString perfil() const;
    bool pendiente() const;
    bool efectos() const { return efectos_; }
    bool precargar() const { return precargar_; }
    bool liviana() const { return !efectos_ && !precargar_; }

    /// Prende o apaga uno (con los que arrastra) para el próximo arranque.
    /// :returns: "" o por qué no.
    Q_INVOKABLE QString poner(const QString& id, bool prendido);
    /// El perfil entero. :returns: "" o por qué no.
    Q_INVOKABLE QString ponerPerfil(const QString& id);
    /// La interfaz liviana, o la de fábrica: cambia y aplica sus ajustes (los mismos de
    /// Configuración → Apariencia). :returns: "" o por qué no.
    Q_INVOKABLE QString ponerLiviana(bool si);
    /// Quien aplica ajustes ({clave: valor} → "" o por qué no): lo pone el dueño de todo.
    void setAplicar(std::function<QString(const QVariantMap&)> f) { aplicar_ = std::move(f); }

    /// Los nombres de los que cambiaron en el último `poner` además del pedido (para decirlo).
    QStringList arrastrados() const { return arrastrados_; }

    /// Se aplicaron ajustes: relee los de la interfaz.
    void ajustesAplicados();

   signals:
    void cambio();
    void interfazCambio();
    void notify(const QString& texto, const QString& nivel);

   private:
    bool efectos_ = true, precargar_ = true;
    QStringList arrastrados_;
    std::function<QString(const QVariantMap&)> aplicar_;
};

} // namespace ba::app
