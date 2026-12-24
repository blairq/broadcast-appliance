// Las teclas que andan con el juego adelante, y si avisan con un sonido que anduvieron.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var nombres: ({ tapar: qsTr("Tapar todo"), destapar: qsTr("Mostrar"), oficio_microfono: qsTr("Micrófono"),
                                      oficio_pausa: qsTr("Pausa"), oficio_repetir: qsTr("Repetir"), oficio_marcar: qsTr("Marcar momento") })
    component Nota: Text {
        Layout.fillWidth: true; Layout.preferredWidth: 10
        wrapMode: Text.WordWrap
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Nota { visible: !raiz.ventana.hayTeclas; text: qsTr("En esta computadora las teclas andan solo con esta ventana adelante. Usá el celular para manejarlo.") }
    GridLayout {
        Layout.fillWidth: true
        visible: raiz.ventana.hayTeclas
        columns: raiz.width > 420 ? 2 : 1
        columnSpacing: 18; rowSpacing: 6
        Repeater {
            model: Object.keys(raiz.nombres)
            delegate: RowLayout {
                required property string modelData
                Layout.fillWidth: true; Layout.preferredWidth: 1
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: raiz.nombres[parent.modelData]; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                Text { text: raiz.ventana.teclas[parent.modelData] || qsTr("sin tecla"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
        }
    }
    GlassButton { visible: raiz.ventana.faltanTeclas; active: true; text: qsTr("Poner las que faltan"); onClicked: raiz.ventana.ponerTeclas() }
    CheckBox {
        id: sonido
        visible: raiz.ventana.hayTeclas
        checked: raiz.ventana.conSonido
        text: qsTr("Que suene cuando una tecla anduvo")
        font { family: Theme.font; pixelSize: 14 }
        indicator: Rectangle {
            y: (parent.height - height) / 2; implicitWidth: 20; implicitHeight: 20
            radius: Theme.redondeo(5); color: sonido.checked ? Theme.accent : Theme.panel
            border { width: sonido.activeFocus ? 2 : 1; color: sonido.activeFocus ? Theme.text : Theme.textDim }
            Text { anchors.centerIn: parent; visible: sonido.checked; text: "✓"; color: Theme.sobre(Theme.accent); font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
        }
        contentItem: Text { leftPadding: sonido.indicator.width + 8; verticalAlignment: Text.AlignVCenter; text: sonido.text; font: sonido.font; color: Theme.text }
        onToggled: raiz.ventana.ponerSonido(checked)
    }
    Nota {
        visible: raiz.ventana.conSonido && raiz.ventana.seOyeAlAire
        text: qsTr("Estás transmitiendo lo que suena en la computadora: si el sonido sale por ese mismo lugar, el público también lo oye. Elegí los auriculares.")
        color: Theme.text
    }
    Flow {
        Layout.fillWidth: true
        visible: raiz.ventana.conSonido
        /// Se piden al abrir y al prenderlo: enchufar unos auriculares cambia la lista.
        property var salidas: []
        readonly property bool pide: raiz.ventana.conSonido
        onPideChanged: salidas = Array.from(Studio.alarmas.sonido.dispositivosUi())
        Component.onCompleted: salidas = Array.from(Studio.alarmas.sonido.dispositivosUi())
        spacing: 6
        Repeater {
            model: parent.salidas.length > 0 ? [""].concat(parent.salidas) : []
            delegate: GlassButton {
                required property string modelData
                compact: true
                text: modelData === "" ? qsTr("Donde suena todo") : modelData.length > 34 ? modelData.slice(0, 33) + "…" : modelData
                active: (Studio.alarmas.sonido.ajustes.dispositivo || "") === modelData
                onClicked: {
                    const e = Studio.alarmas.sonido.ponerAjustesUi({ dispositivo: modelData })
                    if (e) raiz.ventana.toast(e, "error")
                    else Studio.alarmas.sonido.probar("aviso")
                }
            }
        }
    }
    Item { Layout.fillHeight: true }
}
