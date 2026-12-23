// La agenda del día en una sala: quién habla, cuánto le queda y a qué hora va a ser lo que sigue. Lo
// calcula oficio/Agenda.cpp; acá se ve y se toca. La sala que se elige es la que se transmite.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var p: Studio.oficio.vista.privado || ({})
    readonly property var charlas: p.charlas || []
    readonly property var fila: p.enCurso || null
    readonly property var lista: fila ? charlas.filter(c => c.dia === fila.dia && c.sala === fila.sala) : []
    readonly property var actual: fila && fila.actual ? lista.find(c => c.id === fila.actual) || null : null
    readonly property var salas: [...new Set(charlas.filter(c => !fila || c.dia === fila.dia).map(c => c.sala))]
    readonly property int quedan: actual ? Math.round((actual.terminaMs - Reloj.ahora) / 1000) : 0
    readonly property string aviso: raiz.fila ? (p.avisos || {})[raiz.fila.sala] || "" : ""
    property bool escribiendo: false
    readonly property bool preguntando: !!actual && actual.preguntasMs > 0 && Reloj.ahora >= actual.preguntasMs
    dato: fila && fila.atrasoMin > 0 ? qsTr("%n min tarde", "", fila.atrasoMin) : ""

    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
        else if (Studio.oficio.vista.privado.nota) Studio.notify(Studio.oficio.vista.privado.nota, "ok")
    }

    Vacio {
        visible: !raiz.fila
        texto: raiz.charlas.length === 0 ? qsTr("Todavía no hay programa. Pegalo en «Preparar» o pedíselo al asistente.")
                                         : qsTr("No queda ninguna charla por delante.")
        accion: raiz.charlas.length === 0 ? qsTr("Cargar el programa") : ""
        onPedido: ApplicationWindow.window.irA("1")
    }
    Item { visible: !raiz.fila; Layout.fillHeight: true }

    Flow {
        visible: raiz.salas.length > 1
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.salas
            delegate: GlassButton {
                required property string modelData
                compact: true
                text: modelData || qsTr("Sin sala")
                active: !!raiz.fila && raiz.fila.sala === modelData; activeColor: Theme.destacado
                onClicked: raiz.hacer("al_aire", { sala: modelData })
            }
        }
    }

    // Quién habla y cuánto le queda.
    Rectangle {
        id: ahora
        visible: !!raiz.actual
        readonly property color fondo: raiz.quedan < 0 ? Theme.live : raiz.quedan <= 300 || raiz.preguntando ? Theme.amber : Theme.destacado
        readonly property color letra: Theme.sobre(fondo)
        Layout.fillWidth: true
        implicitHeight: cuerpo.implicitHeight + 24
        radius: 16
        color: fondo
        ColumnLayout {
            id: cuerpo
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
            spacing: 2
            Text { text: raiz.quedan < 0 ? qsTr("Se pasó") : raiz.preguntando ? qsTr("Preguntas, le quedan") : qsTr("Le quedan")
                   color: ahora.letra; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
            Text { text: Theme.mmss(Math.abs(raiz.quedan)); color: ahora.letra
                   font { family: Theme.letraTitulo; pixelSize: 44; weight: Font.Bold } }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                text: raiz.actual ? raiz.actual.titulo : ""; textFormat: Text.PlainText
                color: ahora.letra; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight
                visible: text !== ""
                text: raiz.actual ? raiz.actual.quien : ""; textFormat: Text.PlainText
                color: ahora.letra; font { family: Theme.font; pixelSize: 13 }
            }
        }
    }
    RowLayout {
        visible: !!raiz.actual
        Layout.fillWidth: true
        spacing: 6
        GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("+5 min"); onClicked: raiz.hacer("sumar", { id: raiz.actual.id, minutos: 5 }) }
        GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("Tocada por error"); onClicked: raiz.hacer("volver", { id: raiz.actual.id }) }
    }
    // El mensaje en el reloj del orador, sin que lo oiga el público.
    GlassButton {
        visible: !!raiz.actual && raiz.actual.tipo !== "pausa"
        Layout.fillWidth: true; compact: true
        text: raiz.aviso !== "" ? qsTr("En su reloj: %1").arg(raiz.aviso) : qsTr("Mensaje en su reloj")
        active: raiz.aviso !== ""; activeColor: Theme.destacado
        onClicked: raiz.escribiendo = !raiz.escribiendo
    }
    ColumnLayout {
        visible: !!raiz.actual && raiz.escribiendo
        Layout.fillWidth: true
        spacing: 6
        function mandar(texto) { raiz.hacer("avisar", { sala: raiz.fila.sala, texto: texto }); raiz.escribiendo = false; propio.text = "" }
        id: mensajes
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [qsTr("Más cerca del micrófono"), qsTr("Más despacio"), qsTr("Pasemos a las preguntas"), qsTr("Hay que cerrar")]
                delegate: GlassButton { required property string modelData; compact: true; text: modelData; onClicked: mensajes.mandar(modelData) }
            }
            GlassButton { visible: raiz.aviso !== ""; compact: true; text: qsTr("Sacarlo"); onClicked: mensajes.mandar("") }
        }
        TextField {
            id: propio
            Layout.fillWidth: true
            maximumLength: 60
            placeholderText: qsTr("Otro mensaje, y Enter")
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 14 }
            background: Rectangle { implicitHeight: 34; radius: 10; color: Theme.field; border.color: propio.activeFocus ? Theme.text : Theme.glassBorder }
            Accessible.name: qsTr("Mensaje en su reloj")
            onAccepted: if (text.trim() !== "") mensajes.mandar(text.trim())
        }
    }
    GlassButton {
        // Si la pausa alcanza para absorber el atraso, no hay nada que recuperar.
        visible: raiz.lista.some(c => c.estado === "pendiente" && c.tipo !== "pausa" && c.atrasoMin > 0)
        Layout.fillWidth: true
        text: qsTr("Recuperar con las preguntas")
        onClicked: raiz.hacer("recuperar", { sala: raiz.fila.sala, dia: raiz.fila.dia })
    }

    ListView {
        id: hoja
        visible: !!raiz.fila
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.lista
        readonly property int donde: raiz.lista.findIndex(c => raiz.fila && c.id === (raiz.fila.actual || raiz.fila.sigue))
        onDondeChanged: Qt.callLater(() => { if (donde >= 0) positionViewAtIndex(donde, ListView.Beginning) })
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property bool esActual: modelData.estado === "actual"
            readonly property bool falta: modelData.estado === "pendiente"
            width: ListView.view.width
            height: Math.max(textos.implicitHeight, horas.implicitHeight) + 16
            radius: 12
            color: Theme.panel
            opacity: falta || esActual ? 1 : 0.55
            border { width: esActual ? 2 : 1; color: esActual ? Theme.destacado : Theme.glassBorder }
            RowLayout {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                spacing: 10
                ColumnLayout {
                    id: horas
                    Layout.preferredWidth: 46
                    Layout.alignment: Qt.AlignTop
                    spacing: 0
                    Text { text: una.modelData.horaEstimada; color: una.falta && una.modelData.atrasoMin > 0 ? Theme.warn : Theme.text
                           font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                    Text { visible: una.falta && una.modelData.atrasoMin > 0; text: una.modelData.hora
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 12; strikeout: true } }
                }
                ColumnLayout {
                    id: textos
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                        text: una.modelData.titulo; textFormat: Text.PlainText
                        color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold; strikeout: una.modelData.estado === "cancelada" }
                    }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        visible: text !== ""
                        text: una.modelData.quien; textFormat: Text.PlainText
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: text !== ""
                        // Lo que hay que resolver antes de que le toque.
                        text: !una.falta ? "" : una.modelData.faltanMin > 0 ? qsTr("No se puede correr y faltan %n min", "", una.modelData.faltanMin)
                              : una.modelData.quien === "" ? "" : una.modelData.prueba === "problema" ? qsTr("Falló la prueba")
                              : una.modelData.laminas === "falta" ? qsTr("Faltan las láminas") : ""
                        color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                    }
                }
            }
        }
    }
}
