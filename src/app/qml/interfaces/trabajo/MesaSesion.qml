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
    readonly property var esperan: Studio.sesionRemota ? Array.from(Studio.sesionRemota.participantes).filter(p => p.estado === "esperando" && raiz.s.estado !== "levantada") : []
    readonly property int faltan: Math.max(0, (q.necesarios || 0) - (q.presentes || 0))
    dato: s.estado === "abierta" || s.estado === "reservada" ? Theme.cronometro(s.abrio_ms, Reloj.ahora) : ""

    function ordenar(titulo, texto, aceptar, hace, peligro) {
        ApplicationWindow.window.confirm({ title: titulo, text: texto, accept: aceptar, reject: qsTr("Todavía no"), action: hace, peligro: !!peligro })
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: cartel.implicitHeight + 24
        radius: Theme.redondeo(14)
        color: raiz.enPausa ? Theme.amber : raiz.enCurso ? Theme.destacado : Theme.panel
        border { width: raiz.enCurso ? 0 : 1; color: Theme.glassBorder }
        readonly property color letra: raiz.enPausa ? Theme.sobre(Theme.amber) : raiz.enCurso ? Theme.sobre(Theme.destacado) : Theme.text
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
                text: raiz.s.estado === "reservada" ? qsTr("No sale nada: ni imagen, ni sonido, ni grabación.")
                      : raiz.s.estado === "intermedio" ? (raiz.s.vuelve_ms > 0 ? qsTr("Placa puesta, sin sonido. Vuelve a las %1.").arg(new Date(raiz.s.vuelve_ms).toLocaleTimeString(Qt.locale(), "HH:mm"))
                                                                               : qsTr("Placa puesta, sin sonido."))
                      : ""
                color: parent.parent.letra; font { family: Theme.font; pixelSize: 14 }
            }
        }
    }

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
                   text: !raiz.q.configurado ? qsTr("Cargalos en «Preparar», con su banca.")
                         : raiz.faltan > 0 ? qsTr("Están %1 de %2. Faltan %3.").arg(raiz.q.presentes).arg(raiz.q.miembros).arg(raiz.faltan)
                         : qsTr("Están %1 de %2. Hacen falta %3.").arg(raiz.q.presentes).arg(raiz.q.miembros).arg(raiz.q.necesarios)
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        }
    }

    // El que entró por la banca virtual y espera que lo dejen pasar.
    Repeater {
        model: raiz.esperan
        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("%1 espera").arg(modelData.nombre); textFormat: Text.PlainText
                   color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            GlassButton { compact: true; active: true; text: qsTr("Dejar pasar"); onClicked: Studio.sesionRemota.habilitarUi(modelData.id, true) }
        }
    }

    Flow {
        Layout.fillWidth: true
        visible: raiz.s.estado === "abierta" && !raiz.s.votacion
        spacing: 8
        GlassButton { text: qsTr("Cuarto intermedio"); onClicked: pausa.open() }
        GlassButton {
            text: qsTr("Pasar a reservada")
            onClicked: motivo.pedir(qsTr("Pasar a sesión reservada"),
                qsTr("Sale una placa, se corta el sonido y se frenan la grabación y la transcripción. El motivo va al acta."),
                qsTr("Pasar a reservada"), t => raiz.sesion.reservarUi(t))
        }
        GlassButton {
            text: qsTr("Levantar la sesión")
            onClicked: raiz.ordenar(qsTr("¿La presidencia levantó la sesión?"),
                qsTr("Queda la hora en el acta. La transmisión y la grabación siguen hasta que las cortes."), qsTr("Sí, la levantó"), () => raiz.sesion.levantarUi(), true)
        }
    }
    GlassButton {
        visible: raiz.s.estado === "sin_abrir" && !!raiz.q.configurado && !raiz.q.hay_quorum
        text: qsTr("Abrir en minoría")
        onClicked: motivo.pedir(qsTr("Abrir sin quórum"), qsTr("Hay %1 presentes y hacen falta %2. El motivo va al acta.").arg(raiz.q.presentes).arg(raiz.q.necesarios),
                                qsTr("Abrir la sesión"), t => raiz.sesion.abrirUi(t))
    }
    // Lo decidido entra al buscador de la página cuando Secretaría lo dice: un ensayo no se publica solo.
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: raiz.s.estado === "levantada"
        text: Studio.asamblea.decisionesPublicadas ? qsTr("Lo decidido está en la página y se puede buscar por calle, tema o expediente.")
                                                   : qsTr("Revisá los resultados con el acta. Después publicá lo decidido: queda en la página para buscarlo por calle, tema o expediente.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton {
        visible: raiz.s.estado === "levantada"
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
    GlassButton {
        visible: raiz.s.estado === "levantada"
        text: qsTr("Preparar otra sesión")
        onClicked: otra.open()
    }
    PedirMotivo { id: motivo }
    Popup {
        id: otra
        readonly property int pendientes: Array.from(Studio.ordenDelDia.puntos).filter(p => p.estado === "pendiente" || p.estado === "en_tratamiento").length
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
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("La asistencia y las votaciones vuelven a cero. Generá antes el acta de esta.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 48
                active: true; activeColor: Theme.destacado
                text: otra.pendientes > 0 ? qsTr("La próxima, con lo que quedó sin tratar (%1)").arg(otra.pendientes) : qsTr("La próxima, sin temas")
                onClicked: otra.empezar(true)
            }
            GlassButton { Layout.fillWidth: true; implicitHeight: 48; text: qsTr("Fue un ensayo: los mismos temas, sin tratar"); onClicked: otra.empezar(false) }
            GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Todavía no"); onClicked: otra.close() }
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
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("¿Cuánto dura el cuarto intermedio?")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Sale una placa con la hora de vuelta y se corta el sonido. La transmisión sigue.")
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
    Item { Layout.fillHeight: true }
}
