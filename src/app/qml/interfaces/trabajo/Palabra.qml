// La palabra: quién habla, con su reloj, y quién la pidió. Los de las bancas (si la versión las trae),
// los que se anotan a mano y los que están conectados.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var conf: Studio.conference
    readonly property var bancas: Studio.modulos.prendidos.asamblea ? Studio.bancas : null
    readonly property var b: bancas ? bancas.estado : ({})
    readonly property var cola: b.cola || []

    /// Con `trabajo.palabra: "directo"`, darla lo pone al aire de una vez; si no, deja lista la escena.
    readonly property string modo: (ApplicationWindow.window.trabajo || {}).palabra || "armar"
    function darla(id) { if (id === "") bancas.siguiente(modo); else bancas.alAire(id, modo) }

    component Renglon: RowLayout {
        property string quien: ""
        property string detalle: ""
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: quien; textFormat: Text.PlainText
               color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        Text { text: detalle; visible: text !== ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    }
    /// El que habla: el nombre entero arriba; abajo, su reloj y lo que se puede hacer.
    component Hablando: ColumnLayout {
        id: habla
        property string quien: ""
        property string reloj: ""
        property string estado: ""
        property bool alarga: false
        signal termina()
        signal suma()
        Layout.fillWidth: true
        spacing: 4
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; text: habla.quien; textFormat: Text.PlainText
               color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { Layout.fillWidth: true; text: habla.reloj; color: Theme.colorDeEstado(habla.estado, Theme.text); font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold } }
            GlassButton { compact: true; visible: habla.alarga; text: qsTr("+1 min"); Accessible.name: qsTr("Darle un minuto más"); onClicked: habla.suma() }
            GlassButton { compact: true; text: qsTr("Terminar"); Accessible.name: qsTr("%1 termina de hablar").arg(habla.quien); onClicked: habla.termina() }
        }
    }

    Hablando {
        visible: !!raiz.b.al_aire
        readonly property var r: visible ? raiz.bancas.reloj : ({})
        quien: raiz.b.al_aire ? raiz.b.al_aire.nombre : ""
        reloj: r.texto || ""; estado: r.estado || ""
        alarga: true
        onSuma: raiz.bancas.sumarTiempo(60)
        onTermina: raiz.bancas.terminar()
    }
    Repeater {
        model: raiz.conf.onAir
        delegate: Hablando {
            required property var modelData
            quien: modelData.name; reloj: modelData.textoTiempo; estado: modelData.estadoTiempo
            onTermina: raiz.conf.speakerOnAir(modelData.uid, false)
        }
    }
    // La fila, sin empujar los botones fuera de la pantalla.
    Flickable {
        id: fila
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: Math.min(contentHeight, 72)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: renglones.implicitHeight
        ColumnLayout {
            id: renglones
            width: fila.width
            spacing: 6
            Repeater {
                model: raiz.cola
                delegate: Renglon {
                    required property var modelData
                    required property int index
                    quien: modelData.nombre; detalle: modelData.banca ? qsTr("Banca %1").arg(modelData.banca) : ""
                    // El orden lo decide la presidencia: cualquiera puede ser el próximo.
                    GlassButton { compact: true; visible: index > 0; text: qsTr("Hablar"); Accessible.name: qsTr("Darle la palabra a %1").arg(modelData.nombre)
                                  ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: Accessible.name; onClicked: raiz.darla(modelData.id) }
                    GlassButton { compact: true; visible: index > 0; text: "▲"; Accessible.name: qsTr("Subir a %1 en la lista").arg(modelData.nombre); onClicked: raiz.bancas.subir(modelData.id) }
                    GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Sacar a %1 de la lista").arg(modelData.nombre); onClicked: raiz.bancas.quitar(modelData.id) }
                }
            }
            Repeater {
                model: raiz.conf.speakers
                delegate: Renglon {
                    required property string uid
                    required property string name
                    required property string speaker
                    visible: speaker === "queued"
                    quien: name
                    GlassButton { compact: true; text: qsTr("Darle la palabra"); onClicked: raiz.conf.speakerOnAir(uid, true) }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: !raiz.b.al_aire && raiz.cola.length === 0 && raiz.conf.onAir.length === 0 && !raiz.conf.speakerMode
                text: qsTr("Nadie pidió la palabra.")
                wrapMode: Text.WordWrap
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
        }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.cola.length > 0
        text: qsTr("Darle la palabra a %1").arg(raiz.cola.length > 0 ? raiz.cola[0].nombre : "")
        onClicked: raiz.darla("")
    }
    GlassButton {
        Layout.fillWidth: true
        visible: !!raiz.bancas
        text: qsTr("Anotar a alguien…")
        onClicked: anotar.item.abrir()
        Loader { id: anotar; active: !!raiz.bancas; source: "AnotarOrador.qml" }
    }
}
