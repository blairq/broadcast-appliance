// El quórum, de un vistazo: cuántos vinieron, cuántos hacen falta y si alcanza.
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import BA

Bloque {
    id: raiz
    readonly property var q: Studio.quorum.estado
    readonly property real total: Math.max(1, q.miembros || 0)
    titulo: !q.configurado ? qsTr("Quórum") : q.hay_quorum ? qsTr("Hay quórum") : qsTr("Falta quórum")

    Item {
        id: reloj
        Layout.fillWidth: true
        implicitHeight: Math.min(150, width * 0.56)
        readonly property real radio: Math.min(width / 2, height) - 14
        component Arco: ShapePath {
            property real hasta: 1
            fillColor: "transparent"; strokeWidth: 20; capStyle: ShapePath.FlatCap
            PathAngleArc { centerX: reloj.width / 2; centerY: reloj.height - 4; radiusX: reloj.radio; radiusY: reloj.radio; startAngle: 180; sweepAngle: 180 * hasta }
        }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            Arco { strokeColor: Theme.velo(0.12) }
            Arco { strokeColor: raiz.q.hay_quorum ? Theme.destacado : Theme.amber; hasta: Math.min(1, (raiz.q.presentes || 0) / raiz.total) }
        }
        Rectangle { // la marca de los que hacen falta
            visible: !!raiz.q.configurado
            readonly property real ang: Math.PI * (1 - Math.min(1, (raiz.q.necesarios || 0) / raiz.total))
            width: 4; height: 30; radius: 2; color: Theme.text
            x: reloj.width / 2 + reloj.radio * Math.cos(ang) - width / 2
            y: reloj.height - 4 - reloj.radio * Math.sin(ang) - height / 2
            rotation: 90 - ang * 180 / Math.PI
        }
        Column {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: raiz.q.presentes || 0
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 42; weight: Font.Bold } }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("de %1").arg(raiz.q.miembros || 0)
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
    }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        readonly property int sobran: (raiz.q.presentes || 0) - (raiz.q.necesarios || 0)
        text: !raiz.q.configurado ? qsTr("Cargá el padrón en «Preparar» para calcularlo.")
              : sobran >= 0 ? qsTr("Hacen falta %1. Sobran %2.").arg(raiz.q.necesarios).arg(sobran)
              : qsTr("Hacen falta %1. Faltan %2.").arg(raiz.q.necesarios).arg(-sobran)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
}
