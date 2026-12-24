// El chat juega: una votación o un sorteo por vez. La gente escribe en el chat de donde mira y acá se
// suman todas las plataformas; lo mismo sale en la escena (gráfico «votacion») y en la página web.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var juego: Studio.oficio && Studio.oficio.vista.juego ? Studio.oficio.vista.juego : null
    readonly property bool sorteo: !!juego && juego.tipo === "sorteo"
    readonly property bool abierto: !!juego && juego.estado === "abierto"
    readonly property bool armandoSorteo: que.actual === 1
    property int segundos: 0

    function abrir() {
        const bien = armandoSorteo ? ventana.anotar("sorteo", { titulo: titulo.text, palabra: palabra.text, segundos: segundos })
                                   : ventana.anotar("votacion", { titulo: titulo.text, opciones: opciones.text, segundos: segundos })
        if (!bien) return
        titulo.text = ""
        opciones.text = ""
    }

    component Campo: TextField {
        Layout.fillWidth: true
        implicitHeight: 42; leftPadding: 12
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: parent.activeFocus ? Theme.text : Theme.glassBorder }
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 15 }
        Accessible.name: placeholderText
    }
    component Nota: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    component Elegir: RowLayout {
        id: elegir
        property var nombres: []
        property int actual: 0
        signal elegido(int i)
        spacing: 6
        Repeater {
            model: elegir.nombres
            delegate: GlassButton {
                required property string modelData
                required property int index
                compact: true
                text: modelData
                active: elegir.actual === index
                onClicked: { elegir.actual = index; elegir.elegido(index) }
            }
        }
    }

    // --- Armar ----------------------------------------------------------------------------------
    ColumnLayout {
        visible: !raiz.juego
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: 10
        Elegir { id: que; nombres: [qsTr("Votación"), qsTr("Sorteo")] }
        Campo { id: titulo; maximumLength: 80; placeholderText: raiz.armandoSorteo ? qsTr("Qué se sortea") : qsTr("Qué se vota: ¿qué jugamos ahora?") }
        Campo { id: palabra; visible: raiz.armandoSorteo; maximumLength: 30; text: qsTr("yo quiero"); placeholderText: qsTr("Qué hay que escribir para participar") }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.maximumHeight: 190
            visible: !raiz.armandoSorteo
            TextArea {
                id: opciones
                wrapMode: TextEdit.Wrap
                color: Theme.text; placeholderTextColor: Theme.textDim
                placeholderText: qsTr("Carreras\nTerror\nLa revancha")
                font { family: Theme.font; pixelSize: 15 }
                background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: opciones.activeFocus ? Theme.text : Theme.glassBorder }
                Accessible.name: qsTr("Las opciones, una por línea")
            }
        }
        Elegir {
            readonly property var valores: [0, 60, 120, 300]
            nombres: [qsTr("Sin límite"), qsTr("1 min"), qsTr("2 min"), qsTr("5 min")]
            onElegido: i => raiz.segundos = valores[i]
        }
        GlassButton {
            active: true
            enabled: raiz.armandoSorteo ? palabra.text.trim() !== "" : titulo.text.trim() !== "" && opciones.text.trim().indexOf("\n") > 0
            text: raiz.armandoSorteo ? qsTr("Abrir el sorteo") : qsTr("Abrir la votación")
            onClicked: raiz.abrir()
        }
        Nota {
            text: raiz.armandoSorteo ? qsTr("Se anota quien escriba eso en cualquiera de los chats. Vos no entrás. Fijate qué pide cada plataforma para hacer sorteos.")
                                     : qsTr("Votan escribiendo el número o la opción en cualquiera de los chats. Si alguien vota dos veces, vale la última.")
        }
        Nota {
            visible: raiz.ventana.retardo > 0
            text: qsTr("Con %1 segundos de retardo, las respuestas empiezan a llegar después de ese tiempo.").arg(raiz.ventana.retardo)
        }
        Item { Layout.fillHeight: true }
    }

    // --- Lo que está abierto o ya terminó -----------------------------------------------------------
    ColumnLayout {
        visible: !!raiz.juego
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                textFormat: Text.PlainText
                text: raiz.juego ? raiz.juego.titulo : ""
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
            }
            Text {
                id: falta
                property int seg: 0
                visible: raiz.abierto && raiz.juego.hastaMs > 0
                text: Theme.mmss(seg)
                color: Theme.text; font { family: Theme.font; pixelSize: 21; weight: Font.Bold }
                Timer {
                    interval: 250; repeat: true; triggeredOnStart: true
                    running: falta.visible
                    onTriggered: falta.seg = Math.max(0, Math.ceil((raiz.juego.hastaMs - Date.now()) / 1000))
                }
            }
        }
        Repeater {
            // La cantidad, no la lista: las barras se mueven en vez de armarse de nuevo.
            model: raiz.juego && raiz.juego.opciones ? raiz.juego.opciones.length : 0
            delegate: Rectangle {
                id: opcion
                required property int index
                readonly property var o: raiz.juego && raiz.juego.opciones ? raiz.juego.opciones[index] || ({}) : ({})
                readonly property bool gano: !raiz.abierto && o.gana === true
                Layout.fillWidth: true
                implicitHeight: 42
                radius: Theme.redondeo(10)
                color: Theme.panel
                border { width: gano ? 2 : 1; color: gano ? Theme.text : Theme.glassBorder }
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("%1: %2 votos").arg(o.titulo || "").arg(o.votos || 0)
                Rectangle {
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 2 }
                    width: (parent.width - 4) * (opcion.o.parte || 0) / 100
                    radius: Math.min(width / 2, Theme.redondeo(8))
                    color: Theme.accent
                    opacity: 0.35
                    Behavior on width { NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }
                }
                RowLayout {
                    anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                    spacing: 10
                    Text { text: opcion.index + 1; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: opcion.o.titulo || ""
                        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: opcion.gano ? Font.Bold : Font.DemiBold }
                    }
                    Text { text: opcion.o.votos || 0; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                    Text { Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight; text: (opcion.o.parte || 0) + "%"; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: raiz.sorteo
            elide: Text.ElideRight; textFormat: Text.PlainText
            text: !raiz.sorteo ? "" : raiz.juego.ganador || raiz.juego.palabra
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 34; weight: Font.Bold }
        }
        Nota {
            text: !raiz.juego ? ""
                : raiz.sorteo && raiz.juego.ganador ? qsTr("Ganó entre %1 anotados. Si no contesta, sorteá otra vez: no vuelve a salir.").arg(raiz.juego.total)
                : raiz.sorteo ? (raiz.abierto ? qsTr("Anotados: %1. Se anotan escribiendo eso en el chat.").arg(raiz.juego.total) : qsTr("Anotados: %1. Ya no entra nadie más.").arg(raiz.juego.total))
                : raiz.abierto ? qsTr("Votaron %1. Se vota escribiendo el número o la opción.").arg(raiz.juego.total) : qsTr("Cerrada. Votaron %1.").arg(raiz.juego.total)
        }
        Nota { visible: text !== ""; text: Studio.oficio ? Studio.oficio.aviso : "" }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            GlassButton {
                visible: raiz.sorteo
                active: true
                enabled: !!raiz.juego && raiz.juego.quedan > 0
                text: raiz.sorteo && raiz.juego.ganador ? qsTr("Sortear otra vez") : qsTr("Sortear")
                onClicked: raiz.ventana.anotar("sortear", {})
            }
            GlassButton {
                visible: raiz.abierto
                active: !raiz.sorteo
                text: raiz.sorteo ? qsTr("Cerrar la lista") : qsTr("Cerrar la votación")
                onClicked: raiz.ventana.anotar("cerrar_juego", {})
            }
            Item { Layout.fillWidth: true }
            GlassButton { text: qsTr("Sacarlo de la pantalla"); active: !raiz.abierto && !raiz.sorteo; onClicked: raiz.ventana.anotar("quitar_juego", {}) }
        }
    }

    // --- Cómo se ve en la escena -----------------------------------------------------------------------
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Text { height: 34; verticalAlignment: Text.AlignVCenter; text: qsTr("Colores en pantalla"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        Repeater {
            model: [{ id: "", nombre: qsTr("Los de la ventana") }].concat(raiz.ventana.temas)
            delegate: GlassButton {
                required property var modelData
                compact: true
                text: modelData.nombre
                active: raiz.ventana.temaEnPantalla === modelData.id
                onClicked: raiz.ventana.pintarGraficos(modelData.id)
            }
        }
    }
}
