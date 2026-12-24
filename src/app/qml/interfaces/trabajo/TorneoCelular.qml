// Pasarle el marcador a alguien al lado de la cancha: lee el código con su celular, acá se lo acepta, y desde
// ahí carga goles, tarjetas y resultados (versiones/deportes/control/planilla/). No puede tocar nada más.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ScrollView {
    id: raiz
    contentWidth: availableWidth
    /// El código que se está mostrando: {url, vence_ms, error}.
    property var codigo: null
    property bool pidiendo: false
    readonly property int faltan: codigo && codigo.url ? Math.max(0, Math.min(5, Math.ceil((codigo.vence_ms - (raiz.visible ? Reloj.ahora : 0)) / 60000))) : 0
    readonly property bool muestra: faltan > 0
    readonly property var celulares: Studio.controlWeb ? Array.from(Studio.controlWeb.aparatos || []).filter(a => a.perfil === "oficio") : []
    /// Entró: el código de un uso ya no sirve.
    onCelularesChanged: codigo = null
    Connections {
        target: Studio.control
        function onPaginaEmparejada(r) {
            if (!raiz.pidiendo || r.pagina !== "planilla") return
            raiz.pidiendo = false
            raiz.codigo = r
            if (r.error) Studio.notify(r.error, "error")
        }
    }
    function pedir() { pidiendo = true; Studio.control.emparejarPaginaUi("planilla", qsTr("Planilla")) }

    RowLayout {
        width: raiz.availableWidth
        spacing: 16
        Rectangle {
            visible: raiz.muestra
            Layout.alignment: Qt.AlignTop
            implicitWidth: 148; implicitHeight: 148; radius: Theme.redondeo(12); color: Theme.papel
            ImagenQr { anchors { fill: parent; margins: 6 } texto: raiz.muestra ? raiz.codigo.url : ""; Accessible.name: qsTr("Código para el celular") }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 10
            TorneoPedido { Layout.fillWidth: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: raiz.muestra ? qsTr("Que lo lea con la cámara, en el mismo wifi que esta computadora. Sirve una vez y vence en %n minuto.", "", raiz.faltan)
                                   : qsTr("Otra persona carga los goles y las tarjetas desde su celular, al lado de la cancha. No puede tocar el vivo, las cámaras ni el sonido.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
            Repeater {
                model: raiz.celulares
                delegate: RowLayout {
                    id: cel
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle { implicitWidth: 10; implicitHeight: 10; radius: 5; color: cel.modelData.conectado ? Theme.ok : Theme.textDim }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                           text: cel.modelData.conectado ? qsTr("%1, conectado").arg(cel.modelData.nombre) : qsTr("%1, sin conexión").arg(cel.modelData.nombre) }
                    GlassButton { compact: true; text: qsTr("Sacar"); onClicked: Studio.controlWeb.quitarUi(cel.modelData.id) }
                }
            }
            GlassButton {
                implicitHeight: 42; letra: 15; aire: 28; active: !raiz.muestra; activeColor: Theme.destacado
                enabled: !raiz.pidiendo
                text: raiz.pidiendo ? qsTr("Preparando el código…") : raiz.muestra ? qsTr("Cancelar") : raiz.celulares.length > 0 ? qsTr("Sumar otro celular") : qsTr("Mostrar el código")
                onClicked: { if (raiz.muestra) raiz.codigo = null; else raiz.pedir() }
            }
        }
    }
}
