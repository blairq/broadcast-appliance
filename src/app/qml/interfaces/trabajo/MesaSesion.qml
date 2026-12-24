// La mesa de la sesión: en qué está, si hay quórum y lo que ordena la presidencia (abrir, cuarto
// intermedio, reservada, levantar). Cada orden pregunta antes. Studio.asamblea.sesion (asamblea/Sesion).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var sesion: Studio.asamblea.sesion
    readonly property var s: sesion.estado
    readonly property var q: Studio.quorum.estado
    readonly property bool enCurso: s.estado === "abierta" || s.estado === "intermedio" || s.estado === "reservada"
    readonly property bool enPausa: s.estado === "intermedio" || s.estado === "reservada"
    /// Tendría que estar tapada y callada, y no lo está.
    readonly property bool seVe: enPausa && !!s.destapada
    readonly property alias invitadosEsperan: invitados.count
    peso: 2.6
    readonly property var esperan: Studio.sesionRemota ? Array.from(Studio.sesionRemota.participantes).filter(p => p.estado === "esperando" && raiz.s.estado !== "levantada") : []
    readonly property int faltan: Math.max(0, (q.necesarios || 0) - (q.presentes || 0))
    dato: s.estado === "abierta" || s.estado === "reservada" ? Theme.cronometro(s.abrio_ms, Reloj.ahora) : ""

    function ordenar(titulo, texto, aceptar, hace, peligro) {
        ApplicationWindow.window.confirm({ title: titulo, text: texto, accept: aceptar, reject: qsTr("Todavía no"), action: hace, peligro: !!peligro })
    }

    // Con poco alto se recorre: nada se pisa.
    Flickable {
        id: hoja
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.preferredHeight: todo.implicitHeight
        clip: true
        contentHeight: todo.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: todo
            width: hoja.width - (hoja.contentHeight > hoja.height ? 12 : 0)
            spacing: 10

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: cartel.implicitHeight + 24
                radius: Theme.redondeo(14)
                color: raiz.seVe ? Theme.live : raiz.enPausa ? Theme.amber : raiz.enCurso ? Theme.destacado : Theme.panel
                border { width: raiz.enCurso ? 0 : 1; color: Theme.glassBorder }
                readonly property color letra: raiz.seVe ? Theme.sobre(Theme.live) : raiz.enPausa ? Theme.sobre(Theme.amber) : raiz.enCurso ? Theme.sobre(Theme.destacado) : Theme.text
                ColumnLayout {
                    id: cartel
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                    spacing: 2
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: raiz.s.estado === "abierta" ? qsTr("Sesión abierta") : raiz.s.estado === "intermedio" ? qsTr("Cuarto intermedio")
                              : raiz.s.estado === "reservada" ? qsTr("Sesión reservada") : raiz.s.estado === "levantada" ? qsTr("Sesión levantada") : qsTr("Sin abrir")
                        color: parent.parent.letra; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: text !== ""
                        text: raiz.seVe ? qsTr("Atención: alguna salida quedó destapada o con sonido. Avisale a prensa ahora.")
                              : raiz.s.estado === "reservada" ? qsTr("No sale nada: ni imagen, ni sonido, ni grabación.")
                              : raiz.s.estado === "intermedio" ? (raiz.s.vuelve_ms > 0 ? qsTr("Placa puesta, sin sonido. Vuelve a las %1.").arg(new Date(raiz.s.vuelve_ms).toLocaleTimeString(Qt.locale(), "HH:mm"))
                                                                                       : qsTr("Placa puesta, sin sonido."))
                              : raiz.s.estado === "levantada" && raiz.s.tapada ? qsTr("Quedó puesta la placa «La sesión terminó», sin sonido.") : ""
                        color: parent.parent.letra; font { family: Theme.font; pixelSize: 14 }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: !!raiz.s.ensayo
                        text: qsTr("Ensayo: la página no cuenta nada de esto.")
                        color: parent.parent.letra; font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
                    }
                }
            }
            GlassButton { visible: raiz.s.estado === "levantada" && !!raiz.s.tapada; Layout.fillWidth: true; text: qsTr("Sacar la placa")
                          onClicked: raiz.ordenar(qsTr("¿Sacar la placa?"), qsTr("Vuelven la imagen y el sonido de la sala a la transmisión, si sigue."), qsTr("Sacarla"), () => raiz.sesion.destaparUi()) }
            GlassButton { visible: !!raiz.s.falta_motivo; Layout.fillWidth: true; active: true; activeColor: Theme.destacado
                          text: qsTr("Escribir el motivo"); onClicked: raiz.pedirMotivoDeReserva() }

            // El quórum, con sus dos números.
            RowLayout {
                Layout.fillWidth: true
                visible: raiz.s.estado !== "levantada"
                spacing: 10
                Text { text: raiz.q.presentes || 0; color: raiz.q.hay_quorum ? Theme.ok : Theme.live
                       font { family: Theme.letraTitulo; pixelSize: 38; weight: Font.Bold } }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                           text: !raiz.q.configurado ? qsTr("Faltan los integrantes") : raiz.q.hay_quorum ? qsTr("Hay quórum") : qsTr("Falta quórum")
                           color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                           text: !raiz.q.configurado ? qsTr("Cargalos en «Integrantes», con su banca.")
                                 : raiz.faltan > 0 ? qsTr("Están %1 de %2. Faltan %3.").arg(raiz.q.presentes).arg(raiz.q.miembros).arg(raiz.faltan)
                                 : qsTr("Están %1 de %2. Hacen falta %3.").arg(raiz.q.presentes).arg(raiz.q.miembros).arg(raiz.q.necesarios)
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                    // La cantidad de miembros fijada a mano no sigue a los integrantes: que se vea si ya no coincide.
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: !!raiz.q.miembros_distintos
                           text: qsTr("Los miembros están fijados en %1 y hay %2 con banca: el quórum y las mayorías se calculan con %1.").arg(raiz.q.miembros_fijos).arg(raiz.q.miembros_con_banca)
                           color: Theme.amber; font { family: Theme.font; pixelSize: 14 } }
                }
            }

            // Una sola lista: los integrantes que entran por su banca y los invitados de la sala.
            Text { visible: raiz.esperan.length > 0 || raiz.invitadosEsperan > 0; text: qsTr("Esperan para entrar"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            Repeater {
                model: raiz.esperan
                delegate: Espera { required property var modelData; quien: modelData.nombre; que: qsTr("Integrante"); onPasa: Studio.sesionRemota.habilitarUi(modelData.id, true) }
            }
            Repeater {
                id: invitados
                // En reserva no entra nadie de afuera; terminada, tampoco.
                model: raiz.s.estado !== "reservada" && raiz.s.estado !== "levantada" ? Studio.conference.waiting : null
                delegate: Espera { required property string uid; required property string name; quien: name; que: qsTr("Invitado"); onPasa: Studio.conference.admit(uid) }
            }

            Flow {
                Layout.fillWidth: true
                visible: raiz.enCurso
                spacing: 8
                // Con una votación abierta solo se puede pasar a reservada: tapa en el acto y la votación sigue, reservada.
                GlassButton { visible: raiz.s.estado === "abierta" && !raiz.s.votacion; text: qsTr("Cuarto intermedio"); onClicked: pausa.open() }
                GlassButton { visible: raiz.s.estado === "intermedio" && !raiz.s.votacion; text: qsTr("Cambiar la hora de vuelta"); onClicked: pausa.open() }
                GlassButton { visible: raiz.s.estado !== "reservada"; text: qsTr("Pasar a reservada"); onClicked: raiz.reservar() }
                GlassButton {
                    visible: !raiz.s.votacion
                    text: raiz.enPausa ? qsTr("Levantar sin reanudar") : qsTr("Levantar la sesión")
                    onClicked: raiz.ordenar(qsTr("¿La presidencia levantó la sesión?"),
                        (raiz.enPausa ? qsTr("Queda la hora en el acta y la placa pasa a decir que la sesión terminó. El sonido sigue cortado.")
                                      : qsTr("Queda la hora en el acta. La transmisión y la grabación siguen hasta que las cortes."))
                        + " " + qsTr("Si fue sin querer, se puede reabrir."), qsTr("Sí, la levantó"), () => raiz.sesion.levantarUi(), true)
                }
                GlassButton { visible: !raiz.s.votacion; text: qsTr("Anotar…"); onClicked: { nota.open(); escrito.forceActiveFocus() } }
            }
            // Votando, Taquigrafía también anota.
            GlassButton { visible: raiz.enCurso && !!raiz.s.votacion; text: qsTr("Anotar…"); onClicked: { nota.open(); escrito.forceActiveFocus() } }
            GlassButton {
                visible: raiz.s.estado === "sin_abrir" && !!raiz.q.configurado && !raiz.q.hay_quorum
                text: qsTr("Abrir en minoría")
                onClicked: motivo.pedir(qsTr("Abrir sin quórum"), qsTr("Hay %1 presentes y hacen falta %2. El motivo va al acta.").arg(raiz.q.presentes).arg(raiz.q.necesarios),
                                        qsTr("Abrir la sesión"), t => raiz.sesion.abrirUi(t))
            }
            GlassButton { visible: raiz.s.estado === "sin_abrir"; text: raiz.s.ensayo ? qsTr("Es la sesión de verdad") : qsTr("Es un ensayo")
                          onClicked: raiz.sesion.ponerEnsayoUi(!raiz.s.ensayo) }
            GlassButton { visible: raiz.s.estado === "sin_abrir"; text: qsTr("Actas de sesiones anteriores…"); onClicked: anteriores.open() }
            // Lo decidido entra al buscador de la página cuando Secretaría lo dice: un ensayo no se publica.
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: raiz.s.estado === "levantada" && !raiz.s.ensayo
                text: Studio.asamblea.decisionesPublicadas ? qsTr("Lo decidido está en la página y se puede buscar por calle, tema o expediente.")
                                                           : qsTr("Revisá los resultados con el acta. Después publicá lo decidido: queda en la página para buscarlo por calle, tema o expediente.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
            Flow {
                Layout.fillWidth: true
                visible: raiz.s.estado === "levantada"
                spacing: 8
                GlassButton {
                    visible: !raiz.s.ensayo
                    active: !Studio.asamblea.decisionesPublicadas
                    text: Studio.asamblea.decisionesPublicadas ? qsTr("Sacar de la página") : qsTr("Publicar lo decidido")
                    onClicked: {
                        const ya = Studio.asamblea.decisionesPublicadas
                        raiz.ordenar(ya ? qsTr("¿Sacar lo decidido de la página?") : qsTr("¿Publicar lo decidido en esta sesión?"),
                            ya ? qsTr("Deja de aparecer en el buscador de la página. El acta y los documentos no cambian.")
                               : qsTr("Quedan en la página el resultado de cada expediente y, en las votaciones nominales, cómo votó cada banca."),
                            ya ? qsTr("Sacarlo") : qsTr("Publicar"), () => Studio.asamblea.publicarDecisionesUi(!ya))
                    }
                }
                GlassButton { visible: !raiz.s.ensayo; text: qsTr("Preparar otra sesión"); onClicked: otra.open() }
                GlassButton { visible: !!raiz.s.ensayo; active: true; activeColor: Theme.destacado; text: qsTr("Terminar el ensayo")
                              onClicked: raiz.ordenar(qsTr("¿Terminar el ensayo?"), qsTr("La asistencia y las votaciones vuelven a cero, y quedan los mismos temas, sin tratar."), qsTr("Terminar"), () => raiz.sesion.nuevaUi(false)) }
                GlassButton { visible: !raiz.s.ensayo; text: qsTr("Actas de sesiones anteriores…"); onClicked: anteriores.open() }
                GlassButton { text: qsTr("Reabrir la sesión")
                              onClicked: raiz.ordenar(qsTr("¿Reabrir la sesión?"), qsTr("Sigue como estaba antes de levantarla, con la misma asistencia y los mismos votos. Queda la hora en el acta."), qsTr("Reabrir"), () => raiz.sesion.reabrirUi()) }
            }
            Item { Layout.preferredHeight: 1 }
        }
    }
    component Espera: RowLayout {
        id: fila
        property string quien: ""
        property string que: ""
        signal pasa()
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: fila.quien; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { text: fila.que; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
        GlassButton { compact: true; active: true; text: qsTr("Dejar pasar"); Accessible.name: qsTr("Dejar pasar a %1").arg(fila.quien); onClicked: fila.pasa() }
    }
    // Primero se tapa y se calla; el motivo se escribe después, ya sin nadie mirando.
    function reservar() { if (sesion.reservarUi("")) pedirMotivoDeReserva() }
    function pedirMotivoDeReserva() {
        motivo.pedir(s.estado === "reservada" ? qsTr("La sesión ya es reservada") : qsTr("Por qué se pasó a reservada"), qsTr("Escribí el motivo para el acta, o hacelo después: el botón queda en la mesa."),
                     qsTr("Guardar"), t => sesion.motivoReservaUi(t), qsTr("Después"))
    }
    PedirMotivo { id: motivo }
    Popup {
        id: otra
        readonly property int pendientes: Array.from(Studio.ordenDelDia.puntos).filter(p => p.estado === "pendiente" || p.estado === "en_tratamiento" || (p.estado === "tratado" && p.al_levantar)).length
        function empezar(conPendientes) { if (raiz.sesion.nuevaUi(conPendientes)) close() }
        modal: true
        padding: 20
        width: 460
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        contentItem: ColumnLayout {
            spacing: 14
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("¿Empezar otra sesión?")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("La asistencia y las votaciones vuelven a cero. Esta sesión queda guardada: su acta se puede rehacer desde «Actas de sesiones anteriores».")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 48
                active: true; activeColor: Theme.destacado
                text: otra.pendientes > 0 ? qsTr("La próxima, con lo que quedó sin tratar (%1)").arg(otra.pendientes) : qsTr("La próxima, sin temas")
                onClicked: otra.empezar(true)
            }
            GlassButton { Layout.fillWidth: true; implicitHeight: 48; text: qsTr("Los mismos temas, sin tratar (fue un ensayo)"); onClicked: otra.empezar(false) }
            GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Todavía no"); onClicked: otra.close() }
        }
    }
    // Las sesiones que se guardaron al preparar otra: su acta, como estaba, a la carpeta del evento.
    Popup {
        id: anteriores
        property var lista: []
        property string hecha: ""
        onAboutToShow: { lista = Studio.asamblea.sesionesGuardadas(); hecha = "" }
        modal: true
        padding: 20
        width: 480
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        contentItem: ColumnLayout {
            spacing: 12
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Actas de sesiones anteriores")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                   text: anteriores.lista.length === 0 ? qsTr("Todavía no hay sesiones guardadas. Se guardan al preparar la siguiente.")
                         : qsTr("El acta sale como estaba al terminar esa sesión, y se guarda con su huella en la carpeta del evento.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            ListView {
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(contentHeight, 260); clip: true; spacing: 6
                model: anteriores.lista
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                           text: modelData.fecha + (modelData.nombre ? " · " + modelData.nombre : "")
                           color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                    GlassButton { compact: true; enabled: modelData.conActa; text: modelData.conActa ? qsTr("Guardar su acta") : qsTr("Sin acta")
                                  onClicked: { const f = Studio.asamblea.rehacerActa(modelData.abrio); if (f !== "") anteriores.hecha = f } }
                }
            }
            Text { Layout.fillWidth: true; visible: anteriores.hecha !== ""; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText
                   text: qsTr("Guardada en %1").arg(anteriores.hecha); color: Theme.ok; font { family: Theme.font; pixelSize: 13 } }
            GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Cerrar"); onClicked: anteriores.close() }
        }
    }
    Popup {
        id: pausa
        modal: true
        padding: 20
        width: 400
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        contentItem: ColumnLayout {
            spacing: 14
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.s.estado === "intermedio" ? qsTr("¿Cuánto falta para volver?") : qsTr("¿Cuánto dura el cuarto intermedio?")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.s.estado === "intermedio" ? qsTr("Cambia la hora de la placa, contando desde ahora.") : qsTr("Sale una placa con la hora de vuelta y se corta el sonido. La transmisión sigue.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: [10, 15, 30, 60]
                    delegate: GlassButton {
                        required property int modelData
                        implicitHeight: 44; text: qsTr("%1 minutos").arg(modelData)
                        onClicked: { pausa.close(); raiz.sesion.intermedioUi(modelData) }
                    }
                }
                GlassButton { implicitHeight: 44; text: qsTr("Sin hora"); onClicked: { pausa.close(); raiz.sesion.intermedioUi(0) } }
            }
            GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Cancelar"); onClicked: pausa.close() }
        }
    }
    // Lo que anota Taquigrafía o Secretaría: con su hora, su punto y quien hablaba, va al acta.
    Popup {
        id: nota
        modal: true
        padding: 20
        width: 460
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        readonly property var punto: Array.from(Studio.ordenDelDia.puntos).find(p => p.estado === "en_tratamiento") || null
        readonly property string orador: Studio.bancas.estado.al_aire ? Studio.bancas.estado.al_aire.nombre : ""
        function guardar() {
            if (escrito.text.trim() === "" || !raiz.sesion.notaUi({ texto: escrito.text.trim(), punto: punto ? punto.n : 0, orador: orador })) return
            escrito.clear(); close()
        }
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: qsTr("Anotar para el acta"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                   text: raiz.s.estado === "reservada" ? qsTr("Estás en reserva: la nota queda en la computadora y no va al acta pública.")
                         : [qsTr("Queda con la hora"), nota.punto ? qsTr("el punto %1").arg(nota.punto.n) : "", nota.orador ? qsTr("y quien habla: %1").arg(nota.orador) : ""].filter(x => x).join(", ") + "."
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            TextField { id: escrito; Layout.fillWidth: true; placeholderText: qsTr("Pidió insertar su discurso"); placeholderTextColor: Theme.textDim; color: Theme.text
                        font { family: Theme.font; pixelSize: 16 } Accessible.name: qsTr("Nota"); onAccepted: nota.guardar() }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                GlassButton { text: qsTr("Cancelar"); onClicked: nota.close() }
                GlassButton { text: qsTr("Anotar"); active: true; activeColor: Theme.destacado; enabled: escrito.text.trim() !== ""; onClicked: nota.guardar() }
            }
        }
    }
}
