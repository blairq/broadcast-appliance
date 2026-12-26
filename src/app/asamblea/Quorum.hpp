// SPDX-License-Identifier: GPL-2.0-or-later
//
// Quorum: las reglas del cuerpo para sesionar y para aprobar, y el resultado
// OFICIAL de cada votación (el del tablero del recinto o el que lee
// Secretaría), que es el que va al acta. La urna del público es otra cosa
// (consulta, no vinculante).
//
//   quórum: {miembros, minimo: "mitad_mas_uno" | n}
//   mayoría de fábrica: simple | absoluta | absoluta_miembros |
//            dos_tercios_presentes | dos_tercios_miembros | tres_cuartos_presentes |
//            tres_cuartos_miembros
//   resultado oficial: {punto?, asunto, afirmativos, negativos, abstenciones,
//                       presentes, mayoria, aprobado, nominal?: [{nombre, voto}],
//                       metodo?, desempate?, reservada?, anulada?: motivo}
//
// Uno mal cargado no se borra: se ANULA con su motivo, y en el acta quedan los dos.
//
// Config/quorum.json (reglas) y Config/votaciones-oficiales.json (la sesión).
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <functional>
#include <string>
#include "ui/CapturaError.hpp"

namespace ba::app::asamblea {

class Quorum : public QObject {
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
    Q_PROPERTY(QVariantMap estado READ estadoUi NOTIFY cambio)
    Q_PROPERTY(QVariantList oficiales READ oficialesUi NOTIFY cambio)
   public:
    using json = nlohmann::json;
    /// `presentes`: cuántos miembros con voto hay ahora (del padrón o del cuerpo).
    /// `miembrosDelPadron`: cuántos tienen voto en el padrón; son los miembros mientras
    /// no se fije la cantidad a mano (miembros 0).
    Quorum(const std::filesystem::path& datos, std::function<int()> presentes,
           std::function<int()> miembrosDelPadron = {}, QObject* parent = nullptr);

    json regla() const;
    /// {miembros?, minimo?, mayoria?}. "" o el error.
    std::string setRegla(const json& r);
    /// {hay_quorum, presentes, necesarios, miembros, miembros_fijos (0 = los del padrón),
    /// minimo, mayoria}.
    json estado() const;
    /// Cuántos votos afirmativos hacen falta con esta mayoría.
    static int necesarios(const std::string& mayoria, int votantes, int presentes, int miembros);
    static bool existeMayoria(const std::string& mayoria);
    /// ¿Se cuenta sobre todos los miembros del cuerpo? (hace falta saber cuántos son)
    static bool deLosMiembros(const std::string& mayoria);
    /// El nombre de una mayoría, para el acta y los informes (en el idioma del evento).
    static std::string nombreMayoria(const std::string& mayoria);
    /// Carga un resultado oficial: {asunto, afirmativos, negativos, abstenciones, presentes?, mayoria?, punto?, nominal?,
    /// metodo?, desempate? (afirmativo | negativo: el voto de quien preside en un empate), reservada?}
    /// o {csv}: «nombre;voto» por línea (afirmativo|negativo|abstención|ausente). Devuelve el resultado o {error}.
    json cargarOficial(const json& r);
    /// ¿La sesión está reservada? Lo que se carga entonces queda reservado, venga de donde venga.
    void setReservada(std::function<bool()> f) { reservada_ = std::move(f); }
    /// Cuántos había al levantar la sesión (-1 si no está levantada): es lo que dice el acta.
    void setPresentesAlLevantar(std::function<int()> f) { presentesAlLevantar_ = std::move(f); }
    bool enReserva() const { return reservada_ && reservada_(); }
    json oficiales() const { return oficiales_; }
    /// Los que valen y se pueden mostrar: sin los anulados ni los de una sesión reservada.
    json publicos() const;
    /// Todas, para el asistente: de las que se votaron en reserva, solo que las hubo. `cual`: su número para `anular`.
    json sinReservados() const;
    /// La última pública, si vale: {} si no hubo o si se anuló (la de antes parecería la de ahora).
    json ultimaPublica() const;
    /// «Aprobado: 6 a favor, 2 en contra, 1 abstención», en el idioma del evento; con el desempate, si hubo.
    static std::string enPalabras(const json& oficial);
    /// Deja sin efecto el resultado `cual` (1 = el primero), con su motivo. "" o el error.
    std::string anular(int cual, const std::string& motivo);
    void limpiarOficiales();
    /// El anexo del acta: quórum y votaciones oficiales (markdown).
    std::string anexoActa() const;

    QVariantMap estadoUi() const;
    QVariantList oficialesUi() const;
    Q_INVOKABLE void setReglaUi(const QVariantMap& r);
    /// Carga rápida desde la interfaz. El error va por la señal del modelo (y dice si anduvo).
    Q_INVOKABLE bool cargarOficialUi(const QString& asunto, int afirmativos, int negativos, int abstenciones,
                                        const QString& mayoria);
    Q_INVOKABLE bool cargarCsvUi(const QString& asunto, const QString& csv, const QString& mayoria);

    Q_INVOKABLE bool anularUi(int cual, const QString& motivo) { return sinError(anular(cual, motivo.toStdString())); }

   signals:
    /// Para el operador (ya traducido): los errores de las acciones de la interfaz.
    void notify(const QString& texto, const QString& tipo);
    void cambio();
    /// Se cargó, se anuló o se limpió un resultado oficial.
    void oficialesCambio();

   private:
    void guardar() const;
    /// Los fijados a mano o, si no, los del padrón con voto.
    int miembros() const;
    std::filesystem::path archivoRegla_, archivoOficiales_;
    std::function<int()> presentes_, miembrosDelPadron_;
    std::function<bool()> reservada_;
    std::function<int()> presentesAlLevantar_;
    int miembros_ = 0;
    json minimo_ = "mitad_mas_uno";
    std::string mayoria_ = "simple";
    json oficiales_ = json::array();
};

} // namespace ba::app::asamblea
