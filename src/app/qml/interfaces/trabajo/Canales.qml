// Cada lugar donde sale el programa, con su estado: cuál está en vivo, cuál se cayó y vuelve a
// conectar, cuál no salió. Uno que falla se reintenta o se corta solo, sin tocar los demás.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var vivos: Studio.cuentas.vivos
    readonly property var filas: {
        const l = []
        const por = vivos.porSalida
        for (const s in por) for (const f of por[s]) l.push(f)
        // El que falla va primero: es el que hay que ver, y la lista es corta.
        const mal = f => Studio.aire.transmitiendo && !f.respaldo && f.estado !== "en_vivo"
        return l.filter(mal).concat(l.filter(f => !mal(f)))
    }
    /// El de respaldo espera a que falle el suyo: detenido está bien.
    readonly property var debidos: filas.filter(f => !f.respaldo)
    readonly property int alAire: debidos.filter(f => f.estado === "en_vivo").length
    /// Sale en uno y en otro no: lo que nadie nota mirando solo «En vivo».
    readonly property bool parcial: Studio.aire.transmitiendo && alAire > 0 && alAire < debidos.length
    dato: debidos.length > 1 && Studio.aire.transmitiendo ? qsTr("%1 de %2 en vivo").arg(alAire).arg(debidos.length) : ""

    Rectangle {
        Layout.fillWidth: true
        visible: raiz.parcial
        implicitHeight: avisoTexto.implicitHeight + 18; radius: Theme.redondeo(12)
        color: Theme.warn
        Text {
            id: avisoTexto
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            wrapMode: Text.WordWrap
            text: qsTr("No estás saliendo en todos lados.")
            color: Theme.sobre(Theme.warn); font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
        }
    }
    // Al aire y sin grabar no va a haber recortes, y de eso uno se entera al otro día.
    Rectangle {
        Layout.fillWidth: true
        visible: Studio.aire.transmitiendo && !Studio.aire.recording
        implicitHeight: sinGrabar.implicitHeight + 18; radius: Theme.redondeo(12)
        color: Theme.panel
        border { width: 2; color: Theme.warn }
        ColumnLayout {
            id: sinGrabar
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            spacing: 6
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("No estás grabando: sin eso no hay recortes.")
                color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
            }
            GlassButton { compact: true; active: true; text: qsTr("Grabar ahora"); onClicked: ApplicationWindow.window.pedirGrabar() }
        }
    }
    Vacio {
        visible: raiz.filas.length === 0
        texto: qsTr("Todavía no elegiste dónde sale.")
        accion: qsTr("Elegir dónde sale")
        onPedido: ApplicationWindow.window.openStreamDialog()
    }
    Item { visible: raiz.filas.length === 0; Layout.fillHeight: true }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: contentHeight
        visible: raiz.filas.length > 0
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.filas
        delegate: Rectangle {
            id: canal
            required property var modelData
            readonly property bool enVivo: modelData.estado === "en_vivo"
            readonly property bool mal: modelData.estado === "reintentando" || (Studio.aire.transmitiendo && !modelData.respaldo && modelData.estado === "detenido")
            width: ListView.view.width
            height: cuerpo.implicitHeight + 22
            radius: Theme.redondeo(14)
            color: Theme.panel
            border { width: mal ? 2 : 1; color: mal ? Theme.warn : Theme.glassBorder }
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: canal.enVivo ? Theme.live : canal.mal ? Theme.warn : Theme.textDim }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: canal.modelData.plataformaNombre || canal.modelData.nombre
                        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
                    }
                    Text {
                        visible: canal.enVivo && canal.modelData.kbps > 0
                        text: Theme.velocidad(canal.modelData.kbps, true)
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 12 }
                    }
                    GlassButton {
                        compact: true; active: true; visible: Studio.aire.transmitiendo && !canal.modelData.respaldo && canal.modelData.estado === "detenido"
                        text: qsTr("Salir acá")
                        onClicked: Studio.emision.iniciarDestinoUi(canal.modelData.uid)
                    }
                    GlassButton {
                        compact: true; visible: Studio.aire.transmitiendo && canal.modelData.estado !== "detenido"
                        text: qsTr("Cortar")
                        Accessible.name: qsTr("Cortar solo %1").arg(canal.modelData.plataformaNombre || canal.modelData.nombre)
                        onClicked: ApplicationWindow.window.cortarUno(canal.modelData)
                    }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                    textFormat: Text.PlainText
                    // El título se mira antes de salir; en vivo importa solo cómo va.
                    text: [Studio.aire.transmitiendo ? "" : canal.modelData.vivoTitulo, canal.modelData.estadoTexto].filter(x => x).join("\n")
                    color: canal.mal ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                }
            }
        }
    }
    // El retardo: contra quien mira el vivo para ganarte la partida, y para alcanzar a tapar algo.
    Text {
        Layout.fillWidth: true
        visible: raiz.filas.length > 0 && raiz.ventana.retardo > 0
        wrapMode: Text.WordWrap
        text: qsTr("Te ven %1 segundos después. El chat también te llega tarde.").arg(raiz.ventana.retardo)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.filas.length > 0 && !Studio.aire.transmitiendo
        spacing: 6
        Repeater {
            model: [0, 5, 15, 30]
            delegate: GlassButton {
                required property int modelData
                Layout.fillWidth: modelData === 0
                compact: true; active: raiz.ventana.retardo === modelData
                text: modelData === 0 ? qsTr("Sin retardo") : qsTr("%1 s").arg(modelData)
                Accessible.name: modelData === 0 ? qsTr("Sin retardo") : qsTr("Retardo de %1 segundos").arg(modelData)
                onClicked: raiz.ventana.ponerRetardo(modelData)
            }
        }
    }
    GlassButton {
        visible: raiz.filas.length > 0 && !Studio.aire.transmitiendo
        text: qsTr("Cambiar dónde sale")
        onClicked: ApplicationWindow.window.openStreamDialog()
    }
}
