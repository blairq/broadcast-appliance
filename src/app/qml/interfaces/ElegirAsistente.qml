// Con qué anda el asistente: la cuenta de la persona en Claude o en Antigravity o, en «Avanzado»,
// OpenCode o una clave de API. El programa instala el agente oficial y la sesión se inicia en él.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../controls"

ColumnLayout {
    id: raiz
    required property var agente
    readonly property var simples: [
        { motor: "claude-cuenta", nombre: "Claude", detalle: qsTr("Con tu cuenta de Claude") },
        { motor: "gemini-cuenta", nombre: "Antigravity", detalle: qsTr("Con tu cuenta de Google") }
    ]
    readonly property var conClave: [
        { motor: "claude-api", nombre: "Claude" },
        { motor: "gemini-api", nombre: "Gemini" },
        { motor: "openrouter", nombre: "OpenRouter" }
    ]
    function elegir(motor, clave) {
        error.text = agente.elegir(motor, clave || "")
        if (error.text === "") avanzado.close()
        else if (!avanzado.visible) Studio.notify(error.text, "error")
    }
    spacing: 8

    component Opcion: Rectangle {
        id: op
        property string nombre: ""
        property string detalle: ""
        signal tocado()
        Layout.fillWidth: true
        implicitHeight: 66; radius: Theme.redondeo(16)
        color: zona.containsMouse ? Theme.velo(0.1) : Theme.panel
        border { width: activeFocus ? 3 : 1; color: activeFocus || zona.containsMouse ? Theme.text : Theme.glassBorder }
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: nombre
        Accessible.description: detalle
        Accessible.onPressAction: tocado()
        Keys.onReturnPressed: tocado()
        Keys.onSpacePressed: tocado()
        ColumnLayout {
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 16; rightMargin: 12 }
            spacing: 0
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: op.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: op.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
        MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: op.tocado() }
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("¿Con qué querés que ande tu asistente?")
        color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Repeater {
            model: raiz.simples
            delegate: Opcion {
                required property var modelData
                Layout.preferredWidth: 1
                nombre: modelData.nombre; detalle: modelData.detalle
                onTocado: raiz.elegir(modelData.motor)
            }
        }
    }
    GlassButton { text: qsTr("Avanzado…"); onClicked: avanzado.open() }
    AbrePanel { pieza: raiz; paneles: ({ asistente: avanzado }) }

    Dialog {
        id: avanzado
        property int cual: 0
        readonly property var servicio: raiz.agente.providers.find(p => p.id === raiz.conClave[cual].motor) || ({})
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(520, parent ? parent.width - 60 : 520)
        modal: true
        padding: 24
        background: Rectangle { radius: Theme.redondeo(20); color: Theme.bg; border.color: Theme.glassBorder }
        ColumnLayout {
            width: parent.width
            spacing: 12
            Text { text: qsTr("Asistente: opciones avanzadas"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
            Opcion { nombre: "OpenCode"; detalle: qsTr("Con tu suscripción de OpenCode Go"); onTocado: raiz.elegir("opencode-go") }
            Text { Layout.topMargin: 6; text: qsTr("O con una clave de API, que se paga por uso:"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Row {
                spacing: 6
                Repeater {
                    model: raiz.conClave
                    delegate: GlassButton {
                        required property var modelData
                        required property int index
                        text: modelData.nombre; active: avanzado.cual === index
                        onClicked: avanzado.cual = index
                    }
                }
            }
            TextField {
                id: clave
                Layout.fillWidth: true
                echoMode: TextInput.Password
                placeholderText: qsTr("Pegá la clave de %1").arg(raiz.conClave[avanzado.cual].nombre)
                onAccepted: usar.clicked()
            }
            Text { id: error; Layout.fillWidth: true; visible: text !== ""; wrapMode: Text.WordWrap; color: Theme.live; font { family: Theme.font; pixelSize: 13 } }
            RowLayout {
                Layout.fillWidth: true
                GlassButton { text: qsTr("Conseguir una clave"); onClicked: Qt.openUrlExternally(avanzado.servicio.keyUrl) }
                Item { Layout.fillWidth: true }
                GlassButton { text: qsTr("Cancelar"); onClicked: avanzado.close() }
                GlassButton {
                    id: usar
                    text: qsTr("Usar esta clave"); active: true
                    enabled: clave.text.trim() !== ""
                    onClicked: { raiz.elegir(raiz.conClave[avanzado.cual].motor, clave.text); if (!avanzado.visible) clave.clear() }
                }
            }
        }
    }
}
