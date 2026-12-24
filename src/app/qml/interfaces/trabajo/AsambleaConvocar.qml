// La convocatoria en papel: sale de lo que ya está cargado, con la carta poder para recortar.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var m: p.mesa || ({})
    property string hecho: ""
    property string error: ""
    readonly property var falta: [ !m.entidad ? qsTr("de quién es la asamblea") : "", !m.fecha ? qsTr("el día") : "", !(p.primera || {}).hora ? qsTr("la hora") : "", !m.lugar ? qsTr("el lugar") : "",
                                   (p.asuntos || []).length === 0 ? qsTr("los asuntos") : "" ].filter(t => t !== "")
    spacing: 12
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
           text: qsTr("Una hoja con el día, las dos horas, el lugar, lo que se va a tratar y cómo se vota. Abajo, la carta poder para recortar.") }
    AsambleaAvisos { error: raiz.error; avisos: raiz.falta.length === 0 ? [] : [ { que: "falta", texto: qsTr("A la convocatoria le falta: %1. Queda el renglón en blanco para completarlo a mano.").arg(raiz.falta.join(", ")) } ] }
    GlassButton { implicitHeight: 48; radius: Theme.redondeo(14); letra: 16; active: true; text: qsTr("Convocatoria para imprimir")
                  onClicked: { const r = Studio.oficio.guardarArchivo("convocatoria"); raiz.error = r ? "" : qsTr("No se pudo guardar."); raiz.hecho = r ? qsTr("Quedó en la carpeta de la asamblea: %1").arg(r) : "" } }
    Text { visible: raiz.hecho !== ""; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; text: raiz.hecho; color: Theme.ok; font { family: Theme.font; pixelSize: 14 } }
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
           text: qsTr("Al lado, la página de la asamblea. A los que votan de lejos se les manda el enlace: antes, en Configuración, «Acceso desde internet», elegí una dirección que no venza. La provisoria cambia a la hora y los deja afuera.") }
    Item { Layout.fillHeight: true } // lo que sobra de alto, abajo
}
