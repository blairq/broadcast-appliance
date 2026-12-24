// De qué se habla hoy: los temas, en el orden que salga la charla, y la meta del día. El tema de ahora
// es el que ve el público en la página, y la hora en que empezó cada uno arma los capítulos del video.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var v: Studio.oficio ? Studio.oficio.vista : ({})
    /// Con las sorpresas, que la página no muestra hasta que se habla de ellas.
    readonly property var temas: v.privado && v.privado.temas ? v.privado.temas : v.temas || []
    readonly property var meta: v.meta || null
    property bool editando: false

    function guardarTemas() {
        if (escrito.text.trim() === "" || ventana.anotar("temas", { texto: escrito.text })) editando = false
    }

    Vacio {
        visible: raiz.temas.length === 0 && !raiz.editando
        texto: qsTr("Escribí de qué vas a hablar, un tema por línea. Con eso se arman solos los capítulos del video.")
        accion: qsTr("Escribir los temas")
        onPedido: { raiz.editando = true; escrito.forceActiveFocus() }
    }
    Item { visible: raiz.temas.length === 0 && !raiz.editando; Layout.fillHeight: true }
    ScrollView {
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: raiz.editando
        TextArea {
            id: escrito
            wrapMode: TextEdit.Wrap
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("Saludos\nLa partida de hoy\nPreguntas del chat")
            font { family: Theme.font; pixelSize: 15 }
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: escrito.activeFocus ? Theme.text : Theme.glassBorder }
            Accessible.name: qsTr("Los temas, uno por línea")
        }
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.editando
        wrapMode: Text.WordWrap
        text: qsTr("Con * adelante es una sorpresa: no sale en la página web hasta que hables de eso. Con $ adelante es una mención paga: mientras hablás de eso se ve «Auspicia», y queda marcada entera, para mandársela a la marca.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: count > 0 && !raiz.editando
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.temas
        readonly property int actual: raiz.temas.findIndex(t => t.estado === "actual")
        onActualChanged: if (actual >= 0) positionViewAtIndex(actual, ListView.Contain)
        delegate: Rectangle {
            id: tema
            required property var modelData
            readonly property bool ahora: modelData.estado === "actual"
            width: ListView.view.width
            height: Math.max(48, nombre.implicitHeight + 20)
            radius: Theme.redondeo(12)
            color: ahora ? Theme.destacado : raton.containsMouse ? Theme.velo(0.12) : Theme.panel
            border { width: activeFocus ? 2 : ahora ? 0 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: ahora ? qsTr("Ahora: %1").arg(modelData.titulo) : qsTr("Pasar a «%1»").arg(modelData.titulo)
            Accessible.onPressAction: raiz.ventana.anotar("hablar", { id: modelData.id })
            Keys.onReturnPressed: raiz.ventana.anotar("hablar", { id: modelData.id })
            Text {
                id: nombre
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                textFormat: Text.PlainText
                text: tema.modelData.sorpresa && tema.modelData.estado === "pendiente" ? qsTr("%1 (sorpresa)").arg(tema.modelData.titulo)
                      : tema.modelData.mencion ? qsTr("%1 (mención paga)").arg(tema.modelData.titulo) : tema.modelData.titulo
                color: tema.ahora ? Theme.sobre(Theme.destacado) : tema.modelData.estado === "hecho" ? Theme.textDim : Theme.text
                font { family: Theme.font; pixelSize: 15; weight: tema.ahora ? Font.Bold : Font.DemiBold; strikeout: tema.modelData.estado === "hecho" }
            }
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: raiz.ventana.anotar("hablar", { id: tema.modelData.id }) }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.editando || raiz.temas.length > 0
        spacing: 8
        GlassButton {
            visible: raiz.editando; active: true
            text: qsTr("Guardar los temas")
            onClicked: raiz.guardarTemas()
        }
        GlassButton {
            text: raiz.editando ? qsTr("Cancelar") : qsTr("Cambiar los temas")
            onClicked: {
                if (raiz.editando) { raiz.editando = false; return }
                escrito.text = raiz.temas.map(t => (t.sorpresa ? "* " : "") + (t.mencion ? "$ " : "") + t.titulo).join("\n")
                raiz.editando = true
            }
        }
        GlassButton {
            visible: !raiz.editando && lista.actual >= 0
            text: qsTr("Terminar este tema")
            onClicked: raiz.ventana.anotar("terminar_tema", {})
        }
        Item { Layout.fillWidth: true }
        Timer { id: seVacio; interval: 20000 }
        GlassButton { visible: seVacio.running && !raiz.editando; active: true; text: qsTr("Deshacer"); onClicked: { raiz.ventana.deshacer(); seVacio.stop() } }
        GlassButton {
            visible: !raiz.editando
            text: qsTr("Otra noche")
            onClicked: raiz.ventana.confirm({
                title: qsTr("¿Empezar otra noche?"),
                text: qsTr("Los temas vuelven a quedar pendientes. Se van %1 momentos marcados y también salen de la página web, en «Lo mejor de la noche». La grabación y los recortes ya hechos no se tocan.")
                      .arg(raiz.v.privado ? raiz.v.privado.momentos.length : 0),
                accept: qsTr("Empezar otra"), reject: qsTr("Cancelar"),
                action: function() { if (raiz.ventana.anotar("nuevo", {})) seVacio.restart() } })
        }
    }
    // --- La meta ------------------------------------------------------------------------------
    RowLayout {
        Layout.fillWidth: true
        visible: !raiz.editando
        spacing: 8
        TextField {
            id: metaTitulo
            Layout.fillWidth: true
            implicitHeight: 40; leftPadding: 12
            text: raiz.meta ? raiz.meta.titulo : ""
            placeholderText: qsTr("Meta de hoy: suscriptores nuevos")
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: metaTitulo.activeFocus ? Theme.text : Theme.glassBorder }
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 14 }
            Accessible.name: qsTr("Meta del día")
            onEditingFinished: if (text.trim() !== (raiz.meta ? raiz.meta.titulo : ""))
                raiz.ventana.anotar("meta", { titulo: text, van: raiz.meta ? raiz.meta.van : 0, objetivo: raiz.meta ? raiz.meta.objetivo : 50 })
        }
        Text { visible: !!raiz.meta; text: raiz.meta ? raiz.meta.van + " / " : ""; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
        TextField {
            id: objetivo
            visible: !!raiz.meta
            implicitWidth: 72; implicitHeight: 40
            horizontalAlignment: Text.AlignHCenter
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1; top: 1000000 }
            text: raiz.meta ? raiz.meta.objetivo : ""
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: objetivo.activeFocus ? Theme.text : Theme.glassBorder }
            color: Theme.text; font { family: Theme.font; pixelSize: 15 }
            Accessible.name: qsTr("A cuánto querés llegar")
            onEditingFinished: if (raiz.meta && Number(text) !== raiz.meta.objetivo)
                raiz.ventana.anotar("meta", { titulo: raiz.meta.titulo, van: raiz.meta.van, objetivo: Number(text) })
        }
        GlassButton { visible: !!raiz.meta; text: "+1"; Accessible.name: qsTr("Sumar uno a la meta"); onClicked: raiz.ventana.anotar("sumar_meta", { cuanto: 1 }) }
    }
}
