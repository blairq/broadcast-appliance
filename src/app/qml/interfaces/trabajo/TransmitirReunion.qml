// Salir en vivo desde una reunión: la excepción. No alcanza con un toque: primero se confirma que los que
// participan lo saben. Cómo se sale (destinos, señal, placa) está en la ventana de siempre.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property string enTablero: (datos.privado.tablero || {}).muestra || "nada"
    readonly property bool enVivo: Studio.aire.transmitiendo
    /// Las tres confirmaciones las guarda la ventana: sin ellas no arranca ninguna transmisión, venga de donde venga.
    readonly property var ventana: ApplicationWindow.window
    readonly property var dichos: ventana ? ventana.dichos : [false, false, false]
    readonly property bool listo: dichos.every(d => d)
    readonly property var puntos: [
        qsTr("Alguien decidió que la vea gente de afuera."),
        qsTr("Los de la sala y los que entraron por el enlace lo saben."),
        qsTr("En la mesa y en la pantalla no hay nada reservado.")
    ]

    ColumnLayout {
        Layout.maximumWidth: 620
        spacing: 12
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.enVivo ? qsTr("La reunión se está viendo en internet.") : qsTr("Ahora la reunión no sale a internet.")
            color: raiz.enVivo ? Theme.live : Theme.text; font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.enVivo ? qsTr("Si nadie lo decidió, terminala ya. La placa tapa la imagen, pero no el sonido.")
                              : qsTr("Para una reunión alcanza con el enlace y la grabación. Si igual querés transmitirla, confirmá estas tres cosas:")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
        }
        Repeater {
            model: raiz.enVivo ? [] : raiz.puntos
            delegate: Rectangle {
                id: punto
                required property int index
                required property string modelData
                readonly property bool dicho: raiz.dichos[index]
                function cambiar() { raiz.ventana.dichos = raiz.dichos.map((d, i) => i === index ? !d : d) }
                Layout.fillWidth: true
                implicitHeight: Math.max(48, texto.implicitHeight + 24)
                radius: Theme.redondeo(12)
                color: raton.containsMouse ? Theme.velo(0.08) : Theme.panel
                border { width: activeFocus ? 2 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
                activeFocusOnTab: true
                Accessible.role: Accessible.CheckBox; Accessible.checked: dicho; Accessible.name: modelData; Accessible.onPressAction: cambiar()
                Keys.onSpacePressed: cambiar()
                Keys.onReturnPressed: cambiar()
                Rectangle {
                    id: tilde
                    anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                    width: 24; height: 24; radius: Theme.redondeo(7)
                    color: punto.dicho ? Theme.accent : "transparent"
                    border { width: 2; color: punto.dicho ? Theme.accent : Theme.textDim }
                    Text { anchors.centerIn: parent; visible: punto.dicho; text: "✓"; color: Theme.sobre(Theme.accent); font { pixelSize: 15; weight: Font.Bold } }
                }
                Text { id: texto; anchors { left: tilde.right; leftMargin: 12; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                       wrapMode: Text.WordWrap; text: punto.modelData; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: punto.cambiar() }
            }
        }
        Text {
            visible: raiz.enTablero !== "nada" && !raiz.enVivo
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.enTablero === "tareas" ? qsTr("El tablero está mostrando quién hace qué, con nombres y fechas. Al salir en vivo pasa solo al tema de ahora.")
                  : raiz.enTablero === "decisiones" ? qsTr("El tablero está mostrando lo que se decidió. Al salir en vivo pasa solo al tema de ahora.")
                  : qsTr("El tablero está en la imagen: los temas de la reunión también van a verse. Se saca en «Mostrar».")
            color: Theme.legible(Theme.amber); font { family: Theme.font; pixelSize: 15 }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { active: raiz.listo || raiz.enVivo; enabled: raiz.listo || raiz.enVivo
                          text: raiz.enVivo ? qsTr("Ver la transmisión") : qsTr("Salir en vivo")
                          onClicked: ApplicationWindow.window.openStreamDialog() }
            GlassButton { visible: raiz.enVivo; text: qsTr("Terminar la transmisión"); onClicked: ApplicationWindow.window.confirmStopStream() }
        }
        Text {
            visible: !raiz.enVivo
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Después elegís dónde se ve y sale primero la placa de espera, con tiempo para arrepentirte.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
    }
    Item { Layout.fillHeight: true }
}
