// Las láminas (letras, lecturas, fotos, diapositivas) o las páginas del PDF: se toca una y es la que
// se ve. «Anterior» y «Siguiente» las recorren.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cc: Studio.modulos.prendidos.carruseles ? Studio.carruseles : null
    readonly property var laminas: cc ? cc.laminas : []
    readonly property var pe: Studio.pdfEscena
    readonly property var pdf: pe && pe.fuentes.length > 0 ? pe.fuentes[0] : null
    readonly property int paginas: laminas.length === 0 && pdf && pdf.paginas ? pdf.paginas : 0
    readonly property bool hay: laminas.length > 0 || !!pdf
    function pasar(d) {
        if (laminas.length > 0) cc.ir(Math.max(0, Math.min(laminas.length - 1, cc.posicion + d)))
        else if (pdf) pe.paso(pdf.nombre, d)
    }
    function seguirEscena() { if (cc && cc.enEscena !== "") cc.actual = cc.enEscena }
    Component.onCompleted: seguirEscena()
    Connections { target: raiz.cc; function onEnEscenaCambio() { raiz.seguirEscena() } }
    dato: laminas.length > 0 ? qsTr("%1 de %2").arg(cc.posicion + 1).arg(laminas.length)
          : pdf && pdf.paginas ? qsTr("%1 de %2").arg(pdf.pagina).arg(pdf.paginas) : ""

    Vacio {
        visible: raiz.laminas.length === 0 && raiz.paginas === 0
        texto: qsTr("Todavía no hay láminas. Sumá un PDF o imágenes en «Preparar», o pedíselas al asistente.")
    }
    // Las páginas del PDF, para ver la que sigue antes de pasarla.
    ListView {
        id: hojas
        visible: raiz.paginas > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.paginas
        currentIndex: raiz.pdf ? raiz.pdf.pagina - 1 : -1
        // La de ahora arriba: abajo queda la que viene.
        onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Beginning)
        delegate: Rectangle {
            id: hoja
            required property int index
            readonly property bool puesta: index === hojas.currentIndex
            readonly property bool sigue: index === hojas.currentIndex + 1
            width: ListView.view.width
            height: 92
            radius: Theme.redondeo(14)
            color: puesta ? Theme.destacado : encima.containsMouse ? Theme.velo(0.08) : Theme.panel
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Página %1").arg(index + 1)
            Accessible.onPressAction: raiz.pe.irA(raiz.pdf.nombre, index + 1)
            RowLayout {
                anchors { fill: parent; margins: 8 }
                spacing: 12
                Image { Layout.preferredWidth: 136; Layout.fillHeight: true; sourceSize.width: 272; asynchronous: true; fillMode: Image.PreserveAspectFit
                        source: raiz.pdf && raiz.pdf.imagenes ? raiz.pdf.imagenes + (hoja.index + 1) : "" }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: hoja.puesta ? qsTr("Se ve: página %1").arg(hoja.index + 1) : hoja.sigue ? qsTr("Sigue: página %1").arg(hoja.index + 1) : qsTr("Página %1").arg(hoja.index + 1)
                       color: hoja.puesta ? Theme.sobre(Theme.destacado) : Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            }
            MouseArea { id: encima; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.pe.irA(raiz.pdf.nombre, hoja.index + 1) }
        }
    }
    ListView {
        id: lista
        visible: raiz.laminas.length > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.laminas
        currentIndex: raiz.cc ? raiz.cc.posicion : -1
        onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: Rectangle {
            id: lamina
            required property var modelData
            readonly property bool puesta: modelData.indice === raiz.cc.posicion
            width: ListView.view.width
            height: 74
            radius: Theme.redondeo(14)
            color: puesta ? Theme.destacado : raton.containsMouse ? Theme.velo(0.08) : Theme.panel
            Accessible.role: Accessible.Button
            Accessible.name: modelData.titulo
            Accessible.onPressAction: raiz.cc.ir(modelData.indice)
            RowLayout {
                anchors { fill: parent; margins: 8 }
                spacing: 10
                Image { Layout.preferredWidth: 102; Layout.fillHeight: true; source: lamina.modelData.url; sourceSize.width: 204; asynchronous: true; fillMode: Image.PreserveAspectCrop }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                       text: lamina.modelData.titulo; textFormat: Text.PlainText
                       color: lamina.puesta ? Theme.sobre(Theme.destacado) : Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            }
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.cc.ir(lamina.modelData.indice) }
        }
    }
    RowLayout {
        visible: raiz.hay
        Layout.fillWidth: true
        GlassButton { Layout.fillWidth: true; text: qsTr("Anterior"); onClicked: raiz.pasar(-1) }
        GlassButton { Layout.fillWidth: true; text: qsTr("Siguiente"); onClicked: raiz.pasar(1) }
    }
}
