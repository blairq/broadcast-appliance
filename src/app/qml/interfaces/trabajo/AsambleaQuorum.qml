// El quórum de la asamblea: cuántos cuentan (presentes y por poder), en qué convocatoria se está y si alcanza.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista || ({})
    readonly property var p: v.privado || ({})
    readonly property bool hay: v.hayQuorum === true
    readonly property color tono: hay ? Theme.ok : Theme.amber
    property string error: ""
    titulo: !(v.total > 0) ? qsTr("Quórum") : hay ? qsTr("Hay quórum") : qsTr("Falta quórum")
    dato: v.enSegunda ? qsTr("2.ª convocatoria") : qsTr("1.ª convocatoria")

    // Acá y no en el centro: se ve también mientras se recibe en la puerta.
    AsambleaAvisos { avisos: raiz.p.ensayo ? [ { que: "ensayo", texto: qsTr("Es un ensayo: al terminar se borra.") } ] : [] }
    RowLayout {
        visible: raiz.v.total > 0
        Layout.fillWidth: true
        spacing: 8
        Text { text: (raiz.v.presentes || 0) + (raiz.v.representados || 0)
               color: raiz.tono; font { family: Theme.letraTitulo; pixelSize: 54; weight: Font.Bold } }
        ColumnLayout {
            Layout.fillWidth: true; spacing: 0
            Text { Layout.fillWidth: true; elide: Text.ElideRight
                   text: (raiz.v.porUnidad ? qsTr("de %1 unidades") : qsTr("de %1 miembros")).arg(raiz.v.total || 0)
                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                   text: qsTr("%1 presentes, %2 por poder").arg(raiz.v.presentes || 0).arg(raiz.v.representados || 0)
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
    }
    Item { // la barra, con la marca de lo que hace falta
        visible: raiz.v.total > 0
        Layout.fillWidth: true
        implicitHeight: 26
        Rectangle { y: 6; width: parent.width; height: 14; radius: Theme.redondeo(7); color: Theme.velo(0.12)
            Rectangle { width: parent.width * Math.min(100, raiz.v.porcentaje || 0) / 100; height: 14; radius: Theme.redondeo(7); color: raiz.tono
                        Behavior on width { NumberAnimation { duration: 250 } } } }
        Rectangle { visible: raiz.v.necesario > 0; x: parent.width * raiz.v.necesario / 100 - 1.5; width: 3; height: 26; radius: Theme.redondeo(1.5); color: Theme.text }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: {
            const v = raiz.v
            if (!(v.total > 0)) return qsTr("Cargá la lista en el paso «Miembros» y se calcula solo.")
            const n = (x) => Number(x || 0).toLocaleString(Qt.locale(), "f", x % 1 ? 2 : 0)
            const pide = v.necesario > 0 ? (raiz.p.masUno ? qsTr("Hace falta más del %1 %.") : qsTr("Hace falta el %1 %.")).arg(n(v.necesario))
                                         : qsTr("Vale con los que estén.")
            return qsTr("Está el %1 %.").arg(n(v.porcentaje)) + " " + pide
        }
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: !!raiz.v.constituida
        text: raiz.v.constituida ? qsTr("Constituida a las %1.").arg(raiz.v.constituida.hora) : ""
        color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: !raiz.v.constituida && !raiz.v.enSegunda && !raiz.hay && !!raiz.v.segundaHora && !raiz.p.tocaSegunda
        text: qsTr("Si no alcanza, la segunda convocatoria es a las %1.").arg(raiz.v.segundaHora || "")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.p.tocaSegunda === true
        active: true; text: qsTr("Pasar a la segunda convocatoria")
        onClicked: raiz.error = Studio.oficio.hacer("convocatoria", { segunda: true })
    }
    AsambleaAvisos { avisos: (raiz.p.avisos || []).filter(a => a.que === "sin_quorum"); error: raiz.error }
}
