// Confirmacion de acciones de riesgo (borrar, cortar, cerrar...). Hay una sola
// instancia, en Main.qml; paginas y tarjetas la piden con
//   ApplicationWindow.window.confirm({ title, text, accept, reject, action, espera })
// `espera` (segundos): para lo que no tiene vuelta atrás fácil, el botón de
// aceptar recién se habilita después de esa cuenta (se ve en el botón).
// `peligro: false`: seguir con lo que toca (abrir, proclamar), sin el botón en rojo.
// `vigente`: una función que dice si la pregunta sigue teniendo sentido (la charla no se terminó
// desde otro lado, por ejemplo). Cuando deja de tenerlo, la pregunta se cierra sola, como un «no».
// `soloConBoton: true`: el «no» también hace algo (empezar igual, sin grabar). Corre solo si se toca su
// botón: cerrar la pregunta con Esc, tocando afuera o saliendo del programa no hace nada.
// Botones propios: los standardButtons salen en ingles (no hay QTranslator).
import QtQuick
import QtQuick.Controls
import BA

Dialog {
    id: dlg
    property string text: ""
    property string acceptText: qsTr("Sí")
    property string rejectText: qsTr("No")
    // Corre una sola vez y solo si el operador acepta. Se suelta al cerrar
    // (aceptando o no) para no retener closures de las paginas.
    property var action: null
    property var cancelar: null ///< si se dice que no (también con Esc, salvo `soloConBoton`)
    property bool soloConBoton: false
    property bool peligro: true
    property var vigente: null
    property int restante: 0 // segundos que faltan para poder aceptar (opción `espera`)

    /// Pregunta. Si ya habia una pregunta abierta, esta la reemplaza y la
    /// accion de la anterior no corre.
    function ask(opts) {
        opts = opts || {}
        const antes = soloConBoton ? null : cancelar // la que reemplaza se queda sin respuesta: es un "no"
        title = opts.title || ""
        text = opts.text || ""
        acceptText = opts.accept || qsTr("Sí")
        rejectText = opts.reject || qsTr("No")
        action = opts.action || null
        cancelar = opts.cancelar || null
        soloConBoton = opts.soloConBoton === true
        peligro = opts.peligro !== false
        restante = Math.max(0, opts.espera || 0)
        vigente = opts.vigente || null
        cuenta.restart()
        open()
        if (antes) antes()
        // El foco arranca en rechazar: un Enter apurado no confirma.
        rejectBtn.forceActiveFocus()
    }
    function finish(ok) {
        const run = ok ? action : cancelar
        action = null; cancelar = null; vigente = null
        close()
        if (run) run()
    }

    anchors.centerIn: parent
    background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: Theme.glassBorder }
    width: 444
    modal: true
    leftPadding: 18; rightPadding: 18
    focus: true
    onOpened: rejectBtn.forceActiveFocus()
    onClosed: { const no = soloConBoton ? null : cancelar; action = null; cancelar = null; vigente = null; cuenta.stop(); if (no) no() } // Esc o clic afuera: es un "no"
    Timer {
        interval: 500; repeat: true; running: dlg.opened && dlg.vigente !== null
        onTriggered: { let sigue = true; try { sigue = !!dlg.vigente() } catch (e) {} if (!sigue) { if (dlg.soloConBoton) dlg.close(); else dlg.finish(false) } }
    }
    Timer { id: cuenta; interval: 1000; repeat: true; running: false; onTriggered: if (--dlg.restante <= 0) stop() }

    // Boton con foco de teclado (GlassButton no lo tiene): Espacio lo maneja
    // Button; Enter se agrega aca.
    component DialogButton: Button {
        id: b
        property bool risky: false ///< el que acepta
        readonly property color tono: dlg.peligro ? Theme.live : Theme.destacado
        implicitHeight: 38
        leftPadding: 18
        rightPadding: 18
        font { family: Theme.font; pixelSize: 13; weight: Font.Medium }
        Keys.onReturnPressed: b.clicked()
        Keys.onEnterPressed: b.clicked()
        contentItem: Text {
            text: b.text
            font: b.font
            color: b.risky ? Theme.sobre(b.tono) : Theme.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: Theme.redondeo(height / 2)
            color: b.risky ? (b.hovered ? Qt.lighter(b.tono, 1.12) : b.tono)
                           : (b.hovered ? Theme.velo(0.14) : Theme.velo(0.07))
            border.color: b.activeFocus ? Theme.text : (b.risky ? Qt.lighter(b.tono, 1.3) : Theme.velo(0.14))
            border.width: b.activeFocus ? 2 : 1
            Behavior on color { ColorAnimation { duration: 140 } }
        }
    }

    // Como el encabezado del estilo Basic, pero la pregunta hace wrap en vez de cortarse.
    header: Text {
        text: dlg.title
        textFormat: Text.PlainText
        visible: dlg.title !== ""
        wrapMode: Text.WordWrap
        color: Theme.text
        font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
        padding: 18; bottomPadding: 6
    }

    Column {
        width: dlg.availableWidth
        spacing: 10

        // En vivo (sale algo de verdad: Studio.app.modoVivo, no el guion corriendo sin
        // transmitir): no se bloquea nada -el operador sabe lo que hace- pero se le
        // recuerda donde esta parado antes de decidir.
        Rectangle {
            visible: Studio.app.modoVivo
            width: parent.width
            height: enVivoTxt.implicitHeight + 16
            radius: Theme.redondeo(10)
            color: Qt.alpha(Theme.live, 0.16)
            border.color: Theme.live
            Text {
                id: enVivoTxt
                anchors { fill: parent; margins: 8 }
                wrapMode: Text.WordWrap
                color: Theme.text
                font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold }
                text: Studio.aire.streaming || !Studio.aire.recording ? qsTr("● EN VIVO. Lo que hagas ahora lo ve el público.")
                                            : qsTr("● Se está grabando. Lo que hagas ahora queda en la grabación.")
            }
        }

        Text {
            width: parent.width
            color: Theme.text
            font { family: Theme.font; pixelSize: 14 }
            text: dlg.text
            textFormat: Text.PlainText // puede traer un nombre de afuera
            wrapMode: Text.WordWrap
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 24
        Row {
            id: buttons
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 10
            DialogButton {
                id: rejectBtn
                text: dlg.rejectText
                KeyNavigation.right: acceptBtn
                onClicked: dlg.finish(false)
            }
            // Accion de riesgo: en rojo y nunca con el foco inicial.
            DialogButton {
                id: acceptBtn
                text: dlg.restante > 0 ? qsTr("%1 (%2)").arg(dlg.acceptText).arg(dlg.restante) : dlg.acceptText
                enabled: dlg.restante <= 0
                opacity: enabled ? 1 : 0.5
                risky: true
                KeyNavigation.left: rejectBtn
                onClicked: if (dlg.restante <= 0) dlg.finish(true)
            }
        }
    }
}
