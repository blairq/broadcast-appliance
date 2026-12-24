// El zócalo para hablarle al asistente, abajo de todo y en todas las páginas.
//
// POR QUÉ ES GLOBAL Y NO UNO POR PÁGINA. Empezó siendo un panel adentro del
// editor de gráficos, y después otro igual en Rótulos. Dos copias de lo mismo
// que había que mantener, y en el resto de las páginas no había ninguno: para
// pedir algo mientras se opera había que irse a la pestaña Asistente, perder
// de vista lo que se estaba mirando y explicarle desde cero dónde estabas.
//
// EL CONTEXTO ES LA MITAD DEL ASUNTO. Lo que se manda no es lo que se escribe:
// es lo que se escribe con una frase adelante que dice dónde está parado el
// operador y qué está mirando. Sin eso el asistente pregunta —o, peor,
// adivina—. Con eso, «achicalo un poco» se entiende.
//
// NO MUESTRA LA RESPUESTA, y es a propósito: el asistente es una sesión de
// terminal, no una lista de mensajes, y meter media terminal en una franja de
// 70 px sería ilegible. Lo dice y ofrece el botón que la saca a otra ventana,
// para tener las dos cosas a la vez.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Panel {
    id: barra

    /// La frase que se le antepone al pedido. La arma quien la usa, que es el
    /// único que sabe qué página está a la vista.
    property string contexto: ""
    /// Pedidos ya escritos para esta página: [{ t: "rótulo", p: "el pedido" }].
    property var sugerencias: []
    /// Para el botón que saca al asistente a su propia ventana.
    property int paginaAsistente: 7

    readonly property var ag: Studio.agent
    readonly property bool listo: ag.running
    readonly property var voz: Studio.voz

    // Lo dictado entra como lo escrito: con el contexto de la página y por
    // el mismo camino (agent/Voz.hpp). Si el asistente no corre, queda en el
    // campo para que no se pierda.
    Connections {
        target: barra.voz
        function onDictado(texto) {
            if (barra.listo) barra.mandar(texto)
            else campo.text = texto
        }
    }

    // El alto SALE DEL CONTENIDO, no de un numero escrito a mano. Estaba en 64
    // y no cerraba: Panel ya mete su contenido 16 px, esta barra le sumaba 10
    // mas, y quedaban 26 px arriba de la fila y ninguno abajo —el cuadro de
    // texto terminaba pegado al borde de abajo—. Dos margenes y un alto fijo
    // que hay que mantener de acuerdo a mano se desacomodan a la primera.
    padding: 10
    implicitHeight: cuerpo.implicitHeight + 2 * padding

    signal mandado(string texto)

    function mandar(texto) {
        const t = String(texto).trim()
        if (t === "" || !listo) return
        //: el contexto de la página (%1) y lo que pidió el operador (%2), para el asistente
        ag.send(barra.contexto === "" ? t : qsTr("%1 %2").arg(barra.contexto).arg(t))
        campo.text = ""
        barra.mandado(t)
    }

    ColumnLayout {
        id: cuerpo
        anchors.fill: parent // el margen ya lo puso Panel (`padding`)
        spacing: 6

        // Lo que el modelo local propone con lo dictado: nada sale al aire sin
        // un click, salvo lo que el operador dejó «sin volver a preguntar»
        // (Configuración → Voz del sistema).
        Rectangle {
            id: propuesta
            readonly property var p: barra.voz.propuesta || ({})
            // La propuesta del dictado es de quien habló en la app: en el tablero web no se muestra.
            visible: !!p.herramienta && !Theme.web
            Layout.fillWidth: true
            implicitHeight: filaPropuesta.implicitHeight + 16
            radius: Theme.redondeo(10)
            color: Qt.alpha(Theme.accent, 0.10)
            border.color: Qt.alpha(Theme.accent, 0.45)
            ColumnLayout {
                id: filaPropuesta
                anchors { fill: parent; margins: 8 }
                spacing: 6
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.text; font.pixelSize: 13
                    text: qsTr("«%1» → ¿<b>%2</b>?").arg(propuesta.p.frase || "").arg(propuesta.p.titulo || "")
                    textFormat: Text.StyledText
                }
                // Exactamente lo que se va a hacer (los datos los completó el modelo local).
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    wrapMode: Text.WordWrap
                    color: Theme.text; font { pixelSize: 12; family: Theme.mono }
                    text: propuesta.p.resumen || ""
                }
                Text {
                    Layout.fillWidth: true
                    visible: !!propuesta.p.notas
                    wrapMode: Text.WordWrap
                    color: Theme.textDim; font.pixelSize: 11
                    text: qsTr("Ajustado: %1").arg(propuesta.p.notas || "")
                }
                Text {
                    Layout.fillWidth: true
                    visible: !!propuesta.p.bloqueos
                    wrapMode: Text.WordWrap
                    color: Theme.warn; font.pixelSize: 11
                    text: qsTr("No se puede hacer así: %1. Decilo de nuevo o pasalo al asistente.").arg(propuesta.p.bloqueos || "")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { compact: true; text: qsTr("Hacer"); active: true; enabled: !!propuesta.p.puedeHacer; onClicked: barra.voz.confirmar(false) }
                    GlassButton {
                        compact: true; text: qsTr("Hacer y no volver a preguntar"); enabled: !!propuesta.p.puedeHacer
                        ToolTip.visible: hovered; ToolTip.delay: 400
                        ToolTip.text: qsTr("«%1» se va a hacer sola la próxima vez. Se puede quitar en Configuración → Voz del sistema.").arg(propuesta.p.titulo || "")
                        onClicked: barra.voz.confirmar(true)
                    }
                    GlassButton { compact: true; text: qsTr("Al asistente"); onClicked: barra.voz.alAsistente() }
                    GlassButton { compact: true; text: qsTr("No"); onClicked: barra.voz.descartar() }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "✦"
                color: barra.listo ? Theme.accent : Theme.textFaint
                font.pixelSize: 16
            }

            TextField {
                id: campo
                Layout.fillWidth: true
                enabled: barra.listo
                placeholderText: barra.listo
                    ? qsTr("Pedile algo al asistente sobre lo que estás viendo…")
                    : qsTr("El asistente no está corriendo (pestaña Asistente)")
                color: Theme.text
                font.pixelSize: 13
                onAccepted: barra.mandar(text)
            }

            // Mantener apretado para hablar (o la tecla, en cualquier página).
            GlassButton {
                // En el tablero web no: el dictado usa el micrófono de la máquina de la app.
                visible: barra.voz.disponible && !Theme.web
                compact: true
                icon: barra.voz.grabando ? "●" : barra.voz.transcribiendo ? "…" : "🎙"
                active: barra.voz.grabando
                activeColor: Theme.live
                enabled: barra.voz.lista || barra.voz.grabando
                ToolTip.visible: hovered
                ToolTip.text: barra.voz.lista
                    ? qsTr("Mantené apretado (o %1) y hablá. Mientras tanto el lobby no te oye.").arg(barra.voz.tecla)
                    : barra.voz.estado
                MouseArea {
                    anchors.fill: parent
                    enabled: parent.enabled
                    onPressed: barra.voz.apretar()
                    onReleased: barra.voz.soltar()
                    onCanceled: barra.voz.cancelar()
                }
            }
            GlassButton {
                text: qsTr("Pedir"); compact: true
                enabled: barra.listo && campo.text.trim() !== ""
                onClicked: barra.mandar(campo.text)
            }
            GlassButton {
                visible: !Theme.web // la ventana del asistente se abriría en la máquina de la app
                icon: "⧉"; compact: true
                onClicked: ApplicationWindow.window.sacarAVentana(barra.paginaAsistente, "Asistente")
                ToolTip.visible: hovered
                ToolTip.text: qsTr("La respuesta aparece en el Asistente.\nEsto lo abre en otra ventana, "
                                   + "para tener las dos cosas a la vez.")
            }
        }

        // En el tablero web no está la terminal del asistente al lado: lo que se ve en ella (sus
        // últimas líneas), desplegable. En la app no hace falta (la respuesta está en el Asistente).
        ColumnLayout {
            visible: Theme.web && barra.listo
            Layout.fillWidth: true
            spacing: 4
            property bool abierta: false
            Text {
                text: (parent.abierta ? "▾ " : "▸ ") + qsTr("Lo que responde el asistente")
                color: Theme.textDim; font.pixelSize: 12
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.parent.abierta = !parent.parent.abierta }
            }
            Rectangle {
                visible: parent.abierta
                Layout.fillWidth: true
                implicitHeight: respuesta.implicitHeight + 12
                radius: Theme.redondeo(6)
                color: Theme.hueco(0.45)
                Text {
                    id: respuesta
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 6 }
                    // Las últimas líneas de la pantalla de la terminal (lo de arriba es lo de antes).
                    text: {
                        const l = String(barra.ag.pantalla || "").split("\n")
                        return l.slice(Math.max(0, l.length - 16)).join("\n")
                    }
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 11 }
                    wrapMode: Text.WrapAnywhere
                }
            }
        }

        // Los pedidos ya escritos de esta página. Envuelven: son distintos en
        // cada una y no se sabe cuántos entran.
        Item {
            Layout.fillWidth: true
            visible: barra.sugerencias.length > 0 && barra.listo
            implicitHeight: chips.implicitHeight
            Flow {
                id: chips
                width: parent.width
                spacing: 5
                Repeater {
                    model: barra.sugerencias
                    delegate: GlassButton {
                        required property var modelData
                        compact: true
                        text: modelData.t
                        onClicked: barra.mandar(modelData.p)
                        ToolTip.visible: hovered
                        ToolTip.text: modelData.p
                        ToolTip.delay: 500
                    }
                }
            }
        }
    }
}
