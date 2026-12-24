// SPDX-License-Identifier: GPL-2.0-or-later
//
// Notificador: avisos FUERA del programa cuando salta un disparador («se cayó
// la transmisión», «sin quórum», «el disco se llena»), para el responsable que
// no está mirando la pantalla.
//
//   webhook:  POST JSON {titulo, texto, ms, origen} a una URL (sirve para
//             Slack, Discord, n8n, un servidor propio…)
//   telegram: un bot (token) y un chat (chat_id)
//   smtp:     un mail por SMTP con TLS (SMTPS en el 465 o STARTTLS en el 587)
//
// Config/notificadores.json guarda lo que no es secreto; el token del bot, la
// URL del webhook (puede llevar una clave adentro) y la contraseña del mail
// van cifrados en Credenciales/ (CredentialStore) como «notificador-<id>».
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include "ui/CapturaError.hpp"

namespace ba::app::agent {

class Notificador : public QObject {
    Q_OBJECT
    /// El error de una acción de la interfaz (las Q_INVOKABLE void): a quien mira.
    void avisarError(const QString& e) {
        if (!e.isEmpty() && !::ba::app::CapturaError::tomar(e)) emit notify(e, "error");
    }
    void avisarError(const std::string& e) { avisarError(QString::fromStdString(e)); }
    /// Para las acciones que dicen si se hicieron: el error a quien mira y true si no hubo.
    bool sinError(const QString& e) {
        avisarError(e);
        return e.isEmpty();
    }
    bool sinError(const std::string& e) { return sinError(QString::fromStdString(e)); }
    Q_PROPERTY(QVariantList lista READ listaUi NOTIFY cambio)
   public:
    using json = nlohmann::json;
    using Listo = std::function<void(bool ok, const std::string& detalle)>;
    Notificador(const std::filesystem::path& datos, QObject* parent = nullptr);

    /// [{id, tipo, nombre, …sin secretos, tiene_secreto}].
    json lista() const; ///< desde cualquier hilo
    /// Suma (o pisa por `id`) un notificador. `secreto`: token, URL o contraseña. Devuelve el id o {error}.
    json agregar(const json& def, const std::string& secreto);
    bool borrar(const std::string& id);
    /// Manda un aviso. `listo` dice si llegó (o por qué no).
    void enviar(const std::string& id, const std::string& titulo, const std::string& texto, Listo listo);
    /// Igual, pero si no llegó lo vuelve a intentar con espera creciente (`esperasMs`, de fábrica
    /// 5 s, 20 s y 1 min): sin internet un rato, el aviso sale igual. `listo` se llama UNA vez, con
    /// el envío confirmado o con el último error («no llegó tras 4 intentos: …»). Lo que no se puede
    /// arreglar insistiendo (no existe, sin secreto, URL inválida) no se reintenta.
    void enviarInsistiendo(const std::string& id, const std::string& titulo, const std::string& texto, Listo listo,
                           std::vector<int> esperasMs = {5000, 20000, 60000});

    QVariantList listaUi() const;
    Q_INVOKABLE bool agregarUi(const QVariantMap& def, const QString& secreto);
    Q_INVOKABLE bool borrarUi(const QString& id) { return borrar(id.toStdString()); }
    /// Manda uno de prueba; el resultado llega por `probado`.
    Q_INVOKABLE void probarUi(const QString& id);

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    void probado(const QString& id, bool ok, const QString& detalle);

   private:
    void guardar() const;
    const json* buscar(const std::string& id) const;
    std::string secreto(const std::string& id) const;
    void enviarSmtp(const json& n, const std::string& clave, const std::string& titulo, const std::string& texto, Listo listo);
    std::filesystem::path archivo_, credenciales_;
    /// La cambia solo su hilo (agregar, borrar), con mu_; lista() la lee desde cualquiera
    /// (el MCP en el pool, F3-03) con mu_. Los demás la leen en su hilo, sin candado.
    json lista_ = json::array();
    mutable std::mutex mu_;
    QNetworkAccessManager nam_;
};

} // namespace ba::app::agent
