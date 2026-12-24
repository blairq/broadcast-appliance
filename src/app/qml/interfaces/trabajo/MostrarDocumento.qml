// Mostrar un documento de los que se cargaron en «Preparar»: se elige, se ve qué página está y recién después se
// pone a la vista. Lo ven los de la sala y los de afuera, aunque no esté en la página.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var pdf: Studio.pdfEscena
    readonly property var documentos: pdf ? Array.from(pdf.documentos || []) : []
    readonly property var f: pdf && pdf.fuentes.length > 0 ? pdf.fuentes[0] : null
    /// La escena donde está la hoja, y la de antes para volver.
    property string escena: ""
    property string volverA: ""
    /// El que se tocó cuando todavía no había dónde mostrarlo.
    property string pendiente: ""
    readonly property bool aLaVista: escena !== "" && Studio.currentScene === escena

    EnCadaEscena { id: escenas; tipo: "ba_pdf" }
    Timer { id: releyendo; interval: 300; onTriggered: raiz.releer() }
    function releer() {
        const l = escenas.recorrer()
        if (l === null) { releyendo.restart(); return }
        const con = l.filter(x => escenas.esMia(x)).sort((a, b) => b.rect.width - a.rect.width)[0]
        escena = con ? con.escena : ""
    }
    Component.onCompleted: releer()
    onVisibleChanged: if (visible) releer()
    onFChanged: {
        releyendo.restart()
        if (f && pendiente !== "") { const d = pendiente; pendiente = ""; pdf.elegir(f.nombre, d, 1) }
    }
    function elegir(id) {
        if (f) { pdf.elegir(f.nombre, id, 1); return }
        pendiente = id
        pdf.crearEscena(qsTr("El documento"))
    }
    function mostrar() {
        if (aLaVista) { Studio.escenas.takeScene(volverA !== "" ? volverA : Array.from(Studio.escenas.nombres).find(e => e !== escena) || escena); return }
        volverA = Studio.currentScene
        Studio.escenas.takeScene(escena)
    }

    Vacio { visible: raiz.documentos.length === 0; texto: qsTr("Todavía no hay documentos. Se suman en «Preparar», arrastrándolos.") }
    Repeater {
        model: raiz.documentos.length
        delegate: Rectangle {
            id: fila
            required property int index
            readonly property var d: raiz.documentos[index] || ({})
            readonly property bool elegido: !!raiz.f && !!d.id && raiz.f.documento === d.id
            Layout.fillWidth: true
            implicitHeight: Math.max(44, letras.implicitHeight + 16)
            radius: Theme.redondeo(12)
            color: raton.containsMouse ? Theme.velo(0.08) : Theme.panel
            border { width: elegido || activeFocus ? 2 : 1; color: activeFocus ? Theme.text : elegido ? Theme.accent : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button; Accessible.name: qsTr("Elegir «%1»").arg(d.titulo || ""); Accessible.onPressAction: raiz.elegir(d.id)
            Keys.onReturnPressed: raiz.elegir(d.id)
            RowLayout {
                id: letras
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
                spacing: 8
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                       text: fila.d.titulo || ""; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                Text { visible: (fila.d.paginas || 0) > 0; text: fila.d.paginas === 1 ? qsTr("1 página") : qsTr("%1 páginas").arg(fila.d.paginas || 0); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.elegir(fila.d.id) }
        }
    }
    RowLayout {
        visible: !!raiz.f && (raiz.f.paginas || 0) > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { compact: true; text: "←"; Accessible.name: qsTr("Página anterior"); enabled: !!raiz.f && raiz.f.pagina > 1; onClicked: raiz.pdf.paso(raiz.f.nombre, -1) }
        Text { text: raiz.f ? qsTr("Página %1 de %2").arg(raiz.f.pagina).arg(raiz.f.paginas) : ""; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
        GlassButton { compact: true; text: "→"; Accessible.name: qsTr("Página siguiente"); enabled: !!raiz.f && raiz.f.pagina < raiz.f.paginas; onClicked: raiz.pdf.paso(raiz.f.nombre, 1) }
        Item { Layout.fillWidth: true }
        GlassButton { objectName: "documento:mostrar"; active: !raiz.aLaVista; enabled: raiz.escena !== ""; text: raiz.aLaVista ? qsTr("Dejar de mostrarlo") : qsTr("Mostrarlo"); onClicked: raiz.mostrar() }
    }
    Item { Layout.fillHeight: true }
}
