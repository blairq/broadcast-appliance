// Las láminas de quien habla: al empezar su charla se ponen solas (Conferencias.qml). Acá se ve cuáles
// son y de quién, se pasan y se eligen otras. Con un carrusel de imágenes en la escena, las de Laminas.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var cc: Studio.modulos.prendidos.carruseles ? Studio.carruseles : null
    readonly property bool conCarrusel: !!cc && cc.enEscena !== "" && cc.laminas.length > 0
    readonly property var pe: Studio.pdfEscena
    readonly property var pdf: pe && pe.fuentes.length > 0 ? pe.fuentes[0] : null
    readonly property var documentos: pe ? Array.from(pe.documentos) : []
    readonly property var charlas: (Studio.oficio.vista.privado || {}).charlas || []
    /// De quién son: de la charla en curso si es la suya, o de la primera que las usa.
    readonly property var duena: {
        if (!pdf || !pdf.documento) return null
        const suyas = charlas.filter(c => c.documento === pdf.documento)
        return suyas.find(c => c.estado === "actual") || suyas[0] || null
    }
    readonly property var actual: charlas.find(c => c.estado === "actual" && c.tipo !== "pausa") || null
    readonly property var ventana: ApplicationWindow.window
    /// Quien habla no tiene láminas cargadas y las puestas son de otra charla.
    readonly property bool ajenas: !!pdf && !!actual && actual.documento === "" && !!duena && duena.id !== actual.id
    /// Habla alguien con láminas cargadas y se ven las de otro.
    readonly property bool deOtro: !!pdf && !!actual && actual.documento !== "" && pdf.documento !== actual.documento
    dato: !conCarrusel && pdf && pdf.paginas > 0 ? qsTr("%1 de %2").arg(pdf.pagina).arg(pdf.paginas) : ""

    Loader { active: raiz.conCarrusel; visible: active; Layout.fillWidth: true; Layout.fillHeight: true; source: Qt.resolvedUrl("Laminas.qml") }
    Vacio {
        visible: !raiz.conCarrusel && !raiz.pdf
        texto: raiz.documentos.length > 0 ? qsTr("Falta una escena que muestre las láminas.") : qsTr("Todavía no hay láminas. Sumá un PDF en «Preparar» y elegilo en la ficha de su charla.")
        accion: raiz.documentos.length > 0 ? qsTr("Crear la escena de láminas") : ""
        onPedido: raiz.pe.crearEscena(qsTr("Láminas"))
    }
    ColumnLayout {
        visible: !raiz.conCarrusel && !!raiz.pdf
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: 8
        Rectangle {
            id: caja
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.maximumHeight: width * 9 / 16
            Layout.minimumHeight: 60
            radius: Theme.redondeo(12)
            color: Theme.cajaDeVideo
            readonly property string clave: raiz.pdf ? "entrada:" + raiz.pdf.nombre : ""
            // Por id: la suscripción no es un ítem y no tiene `parent`.
            Suscripcion { objetivo: Studio.frames; que: caja.clave; activa: raiz.visible && !!raiz.pdf }
            VideoItem { anchors { fill: parent; margins: 4 } source: caja.clave }
        }
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
            text: raiz.duena ? raiz.duena.quien || raiz.duena.titulo : raiz.pdf ? raiz.pdf.titulo || "" : ""
            color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
        }
        Text {
            visible: raiz.ajenas
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("No son de esta charla, que no tiene láminas cargadas.")
            color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
        }
        GlassButton {
            visible: raiz.deOtro
            Layout.fillWidth: true; compact: true; active: true; activeColor: Theme.warn
            text: raiz.actual ? qsTr("Poner las de %1").arg(raiz.actual.quien || raiz.actual.titulo) : ""
            onClicked: raiz.pe.elegir(raiz.pdf.nombre, raiz.actual.documento, 1)
        }
        // La que sigue, sin tocar la que ve el público.
        RowLayout {
            visible: !!raiz.pdf && !!raiz.pdf.imagenes && raiz.pdf.pagina < raiz.pdf.paginas && raiz.height > 300
            Layout.fillWidth: true
            spacing: 8
            Rectangle {
                Layout.preferredWidth: 96; Layout.preferredHeight: 54
                radius: Theme.redondeo(6)
                color: Theme.cajaDeVideo
                Image {
                    anchors { fill: parent; margins: 2 }
                    fillMode: Image.PreserveAspectFit; asynchronous: true
                    sourceSize.width: 192
                    source: parent.parent.visible ? raiz.pdf.imagenes + (raiz.pdf.pagina + 1) : ""
                }
            }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("La que sigue"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { Layout.fillWidth: true; text: qsTr("Anterior"); enabled: !!raiz.pdf && raiz.pdf.pagina > 1; onClicked: raiz.pe.paso(raiz.pdf.nombre, -1) }
            GlassButton { Layout.fillWidth: true; text: qsTr("Siguiente"); enabled: !!raiz.pdf && raiz.pdf.pagina < raiz.pdf.paginas; onClicked: raiz.pe.paso(raiz.pdf.nombre, 1) }
        }
        ComboBox {
            id: otras
            visible: raiz.documentos.length > 1
            Layout.fillWidth: true
            model: raiz.documentos.map(d => d.titulo)
            currentIndex: raiz.pdf ? raiz.documentos.findIndex(d => d.id === raiz.pdf.documento) : -1
            displayText: currentIndex >= 0 ? currentText : qsTr("Elegir otra presentación")
            Accessible.name: qsTr("Elegir otra presentación")
            // La que ya está puesta queda en la página en la que va.
            onActivated: (i) => { if (raiz.documentos[i].id !== raiz.pdf.documento) raiz.pe.elegir(raiz.pdf.nombre, raiz.documentos[i].id, 1) }
            // Se elige con el mouse: abierto o cerrado, no toma el foco y las teclas siguen pasando láminas.
            // Si igual le llega una, ni abre ni elige (el Enter de la lista actúa al soltarlo).
            focusPolicy: Qt.NoFocus
            activeFocusOnTab: false
            Keys.onPressed: (e) => {
                if (raiz.ventana && raiz.ventana.teclaDelPasador) raiz.ventana.teclaDelPasador(e)
                e.accepted = ![Qt.Key_Tab, Qt.Key_Backtab].includes(e.key)
            }
            Keys.onReleased: (e) => e.accepted = true
            Connections {
                target: raiz.ventana
                ignoreUnknownSignals: true
                function onEscapar() { otras.popup.close() }
            }
            Connections {
                target: otras.popup
                function onClosed() { if (raiz.ventana && raiz.ventana.volverAlPasador) Qt.callLater(raiz.ventana.volverAlPasador) }
            }
        }
        Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }
    }
}
