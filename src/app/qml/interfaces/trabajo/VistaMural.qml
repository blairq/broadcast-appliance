// El mural en chico, tal como está en la escena que lo tiene, para mirarlo mientras se lo prepara; y el camino para
// ponerlo en la pantalla del salón. Si el acto no tiene esa escena, lo dice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property string escena: { const f = Array.from(Studio.rotulador.fuentes || []).find(x => x.grafico === "mural-egresados"); return f ? f.escena || "" : "" }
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
        Accessible.name: qsTr("El mural, como se ve ahora")
    }
    GlassButton {
        visible: raiz.escena !== ""
        text: qsTr("Ponerlo en la pantalla del salón")
        onClicked: raiz.ApplicationWindow.window.irA("4")
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: raiz.escena === "" ? qsTr("Este acto no tiene la escena «Mural»: el mural se ve solo en la página. Para sumarla, pedísela al asistente.")
                                 : qsTr("Elegí el monitor del salón, «Elegir qué mostrar…» y la escena «%1».").arg(raiz.escena)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
}
