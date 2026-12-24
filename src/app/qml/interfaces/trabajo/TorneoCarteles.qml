// Los carteles de quienes ponen plata: se eligen y listo. En el entretiempo se turnan con el resultado
// (Deportes.qml). Por debajo son un carrusel que se llama como la escena «Patrocinadores» del proyecto.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    spacing: 12
    TorneoDatos { id: d }
    readonly property var cc: Studio.carruseles
    readonly property string nombre: d.deCarteles
    /// Solo los de los patrocinadores: el carrusel «actual» puede ser otro.
    readonly property var carteles: nombre !== "" && cc.actual === nombre ? Array.from(cc.laminas || []) : []
    function mirar() { if (nombre !== "" && cc.existe(nombre) && cc.actual !== nombre) cc.actual = nombre }
    Component.onCompleted: mirar()
    onNombreChanged: mirar()

    /// «file:///C:/…» en Windows, «file:///Users/…» en Mac y Linux.
    function ruta(url) { return decodeURIComponent(String(url)).replace(/^file:\/\/\/(?=[A-Za-z]:)/, "").replace(/^file:\/\//, "") }
    function sumar(urls) {
        const imagenes = Array.from(urls).filter(u => /\.(png|jpe?g|webp|bmp)$/i.test(decodeURIComponent(String(u))))
        if (imagenes.length === 0) return Studio.notify(qsTr("Los carteles son imágenes. Los videos van en «Música y videos»."), "aviso")
        if (!cc.existe(nombre)) cc.crear(nombre)
        cc.actual = nombre
        for (const u of imagenes) cc.agregar(ruta(u))
        if (cc.fuenteDe(nombre) === "") cc.aplicarAEscena(nombre, nombre)
    }
    FileDialog {
        id: elegir
        title: qsTr("Los carteles de los patrocinadores")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Imágenes (*.png *.jpg *.jpeg *.webp *.bmp)")]
        onAccepted: raiz.sumar(selectedFiles)
    }

    Vacio {
        visible: raiz.nombre === "" || raiz.carteles.length === 0
        Layout.fillHeight: true
        texto: raiz.nombre === "" ? qsTr("Este proyecto no tiene la escena «Patrocinadores». La traen los que se empiezan con «Torneo» o «Partido».")
                                  : qsTr("Arrastrá acá las imágenes de quienes apoyan al club. En el entretiempo salen solas, de a una.")
    }
    GridView {
        id: grilla
        visible: raiz.carteles.length > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: width / Math.max(1, Math.floor(width / 190)); cellHeight: cellWidth * 9 / 16 + 6
        model: raiz.carteles
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: uno
            required property var modelData
            required property int index
            width: grilla.cellWidth; height: grilla.cellHeight
            Rectangle {
                anchors { fill: parent; margins: 5 }
                radius: Theme.redondeo(12); color: Theme.bg; border { width: 1; color: Theme.glassBorder }
                Image { anchors { fill: parent; margins: 6 } source: uno.modelData.url || ""; fillMode: Image.PreserveAspectFit; asynchronous: true; sourceSize.width: 400 }
                GlassButton {
                    anchors { right: parent.right; top: parent.top; margins: 6 }
                    compact: true; text: "✕"
                    Accessible.name: qsTr("Sacar el cartel %1").arg(uno.index + 1)
                    onClicked: raiz.cc.quitar(uno.modelData.indice !== undefined ? uno.modelData.indice : uno.index)
                }
            }
        }
    }
    RowLayout {
        visible: raiz.nombre !== ""
        Layout.fillWidth: true
        spacing: 10
        Toggle { visible: raiz.carteles.length > 0; checked: d.mio.carteles !== false; onToggled: (v) => d.pedir("ajustes", { carteles: v }) }
        Text { visible: raiz.carteles.length > 0; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("En el entretiempo, turnarlos solos con el resultado"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Item { visible: raiz.carteles.length === 0; Layout.fillWidth: true }
        GlassButton { implicitHeight: 44; letra: 15; aire: 28; active: true; activeColor: Theme.destacado; text: qsTr("Sumar carteles"); onClicked: elegir.open() }
    }
    DropArea { parent: raiz; anchors.fill: parent; enabled: raiz.nombre !== ""; onDropped: (e) => { if (e.hasUrls) raiz.sumar(e.urls) } }
}
