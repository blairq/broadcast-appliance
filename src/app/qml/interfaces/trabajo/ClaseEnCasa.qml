// Los que siguen la clase desde su casa. Arriba, lo que pide algo del docente: quién espera, quién
// levantó la mano, a quién se le cortó. Abajo, sus caras.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var conf: Studio.conference
    readonly property var ventana: Window.window
    readonly property int adentro: conf.inside.count
    dato: adentro > 0 ? String(adentro) : ""

    component Aviso: Rectangle {
        id: aviso
        property string texto: ""
        property string nota: ""
        property string boton: ""
        property color tono: Theme.accent
        signal tocado()
        width: avisos.width
        height: 44
        radius: Theme.redondeo(12)
        color: Qt.alpha(tono, 0.16)
        RowLayout {
            anchors { fill: parent; leftMargin: 12; rightMargin: 7 }
            spacing: 6
            Column {
                Layout.fillWidth: true
                Text { width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: aviso.texto; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                Text { width: parent.width; visible: text !== ""; elide: Text.ElideRight; text: aviso.nota; color: Theme.textDim; font { family: Theme.font; pixelSize: 12 } }
            }
            GlassButton { compact: true; letra: 13; visible: aviso.boton !== ""; active: true; text: aviso.boton; onClicked: aviso.tocado() }
        }
    }

    // Su alto no depende de lo que tiene adentro: si dependiera, con muchos avisos no terminaría nunca de acomodarse.
    Item {
        id: lugar
        visible: raiz.adentro > 0 || raiz.conf.waiting.count > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 50
        Layout.maximumHeight: raiz.adentro > 0 ? Infinity : avisos.height
        implicitHeight: 160
        /// En un lugar bajo, con avisos, las caras serían una tira: primero va lo que hay que atender.
        readonly property bool entranCaras: height >= 280 || avisos.height < height * 0.4
        // Los avisos se corren adentro de su lugar: con nueve manos levantadas no empujan nada, y quedan las caras.
        Flickable {
            id: lugarAvisos
            width: parent.width
            height: Math.min(avisos.height, lugar.entranCaras ? lugar.height * 0.5 : lugar.height)
            clip: true
            contentHeight: avisos.height
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: avisos.height > parent.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            Column {
                id: avisos
                width: parent.width
                spacing: 6
                    Repeater {
                        model: raiz.conf.waiting
                        delegate: Aviso {
                            required property string uid
                            required property string name
                            texto: qsTr("%1 espera").arg(name); boton: qsTr("Dejar pasar")
                            onTocado: raiz.conf.admit(uid)
                        }
                    }
                    GlassButton { visible: raiz.conf.waiting.count > 1; width: parent.width; height: visible ? implicitHeight : 0; text: qsTr("Dejar pasar a los %1").arg(raiz.conf.waiting.count); onClicked: raiz.conf.admitAll() }
                    Repeater {
                        model: raiz.conf.inside
                        delegate: Aviso {
                            required property string uid
                            required property string name
                            required property bool hand
                            required property bool connected
                            required property bool cam
                            required property var speaker
                            readonly property bool habla: speaker === "onair"
                            visible: hand || habla || !connected
                            tono: !connected ? Theme.amber : habla ? Theme.ok : Theme.accent
                            readonly property bool soloVoz: raiz.ventana.noSeMuestra(name)
                            texto: !connected ? qsTr("A %1 se le cortó").arg(name) : habla ? qsTr("Habla %1").arg(name)
                                 : qsTr("✋ %1").arg(name)
                            nota: !connected || !soloVoz ? "" : raiz.ventana.esperaNombre(name) ? qsTr("sin reconocer") : qsTr("no se muestra")
                            boton: !connected ? "" : habla ? qsTr("Terminó") : soloVoz ? qsTr("Que hable, sin imagen") : qsTr("Dar la palabra")
                            onTocado: habla ? raiz.conf.speakerOnAir(uid, false) : raiz.ventana.darLaPalabra(uid, name, cam)
                        }
                    }
            }
        }
        Flickable {
            visible: raiz.adentro > 0 && lugar.entranCaras
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; top: lugarAvisos.bottom; topMargin: avisos.height > 0 ? 10 : 0 }
            clip: true
            contentHeight: caras.height
            boundsBehavior: Flickable.StopAtBounds
            Flow {
                id: caras
                width: parent.width
                spacing: 8
                Repeater {
                    model: raiz.conf.lugares
                    delegate: Rectangle {
                        id: puesto
                        required property int index
                        required property string nombre
                        required property string pid
                        visible: pid !== ""
                        width: Math.floor((caras.width - 8) / 2)
                        height: Math.round(width * 0.62)
                        radius: Theme.redondeo(12)
                        color: Theme.cajaDeVideo
                        border.color: Theme.glassBorder
                        VideoItem { anchors { fill: parent; margins: 1 } source: "guest:" + (puesto.index + 1); fillMode: VideoItem.Cover; enVista: puesto.visible && raiz.visible }
                        Rectangle {
                            anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                            width: Math.min(quien.implicitWidth + 14, parent.width - 12); height: 22; radius: Theme.redondeo(8)
                            color: Theme.sobreVideo(0.7)
                            Text { id: quien; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12); elide: Text.ElideRight; textFormat: Text.PlainText
                                   text: puesto.nombre; color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold } }
                        }
                    }
                }
            }
        }
    }
    Vacio {
        visible: raiz.adentro === 0
        texto: raiz.ventana.enlaceCurso !== "" ? qsTr("Todavía no entró nadie. Pasales el enlace de la clase: entran desde el navegador, sin instalar nada.")
             : raiz.ventana.internet ? qsTr("Preparando el enlace de la clase…") : qsTr("Todavía no pueden entrar desde su casa. Prendelo y se arma el enlace.")
        accion: raiz.ventana.enlaceCurso !== "" ? qsTr("Copiar el enlace de la clase") : raiz.ventana.internet ? "" : qsTr("Que entren desde su casa")
        onPedido: raiz.ventana.enlaceCurso !== "" ? raiz.ventana.copiarEnlaceCurso() : Studio.enlaces.activar("tunel", true)
    }
    Item { visible: raiz.adentro === 0 && raiz.conf.waiting.count === 0; Layout.fillHeight: true }
    // Para el que se cayó o no encuentra cómo entrar: directo a la clase, con el PIN adentro.
    GlassButton { visible: raiz.adentro > 0 && raiz.ventana.enlaceEntrar !== ""; Layout.fillWidth: true; compact: true; letra: 13; text: qsTr("Copiar el enlace para entrar con cámara"); onClicked: raiz.ventana.copiarEnlaceEntrar() }
}
