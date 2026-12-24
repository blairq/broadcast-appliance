// La escena que tiene un gráfico del acto (el mural, la lámina), en chico y tal como está, para mirarla mientras se la
// prepara; y el botón que la pone en la pantalla del salón. Si el acto no tiene esa escena, lo dice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    required property string grafico
    property string nombre
    property string falta
    readonly property string escena: { const f = Array.from(Studio.rotulador.fuentes || []).find(x => x.grafico === raiz.grafico); return f ? f.escena || "" : "" }
    Layout.fillWidth: true
    spacing: 8
    Suscripcion { objetivo: Studio.linea; activa: raiz.visible && raiz.escena !== "" }
    MiniaturaPaso {
        visible: raiz.escena !== ""
        Layout.fillWidth: true; Layout.maximumWidth: 520
        Layout.preferredHeight: Math.min(width, 520) * 9 / 16
        radius: Theme.redondeo(8)
        conEdad: false
        mini: ({ fuente: "foto", clave: "", escena: raiz.escena })
        Accessible.role: Accessible.Graphic
        Accessible.name: raiz.nombre
    }
    AlSalon { Layout.fillWidth: true; escena: raiz.escena }
    Text {
        visible: raiz.escena === ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: raiz.falta
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
}
