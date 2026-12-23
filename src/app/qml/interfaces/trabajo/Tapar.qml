// Tapar una parte de lo que se ve: el correo que avisa, un número que no tiene que salir. Se marca arriba de
// la imagen y queda un rectángulo liso en la escena, para los de afuera y para la grabación. Es liso y no
// borroso a propósito: de un borroso a veces se puede leer lo que había.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property string base: qsTr("Tapado")
    readonly property var tapados: capas.puestas

    EnCadaEscena { id: capas; tipo: "color_source_v3"; prefijo: raiz.base }
    // La lista de fuentes tiene que ser la de la escena que se ve.
    function mirarLaQueSeVe() { if (visible && !capas.ocupado) Studio.sources.scene = Studio.currentScene }
    onVisibleChanged: mirarLaQueSeVe()
    Component.onCompleted: mirarLaQueSeVe()
    Connections { target: Studio; function onCurrentSceneChanged() { raiz.mirarLaQueSeVe() } }

    function tapar(x, y, ancho, alto) {
        capas.poner(base, { color: 0xFF2A2A2A, width: 640, height: 360 }, Qt.rect(x, y, ancho, alto), [Studio.currentScene], true)
    }
    function destapar(cuales) {
        Studio.sources.scene = Studio.currentScene
        for (const n of cuales) Studio.sources.remove(n)
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Arrastrá sobre la imagen para tapar una parte. Vale para la escena «%1»: si tu pantalla está también en otra, tapala ahí.").arg(Studio.currentScene)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Item {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 180
        Rectangle {
            id: cuadro
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height * 16 / 9); height: width * 9 / 16
            color: Theme.cajaDeVideo
            clip: true
            VideoItem { anchors.fill: parent; source: Studio.salidas.claveProgramaActiva || "program" }
            Rectangle {
                id: marca
                visible: dedo.pressed
                x: Math.min(dedo.x0, dedo.x1); y: Math.min(dedo.y0, dedo.y1)
                width: Math.abs(dedo.x1 - dedo.x0); height: Math.abs(dedo.y1 - dedo.y0)
                color: Theme.sobreVideo(0.35); border { width: 2; color: Theme.textoEnVideo }
            }
            MouseArea {
                id: dedo
                objectName: "tapar:imagen"
                anchors.fill: parent
                enabled: !capas.ocupado
                cursorShape: Qt.CrossCursor
                preventStealing: true
                property real x0; property real y0; property real x1; property real y1
                onPressed: (m) => { x0 = x1 = m.x; y0 = y1 = m.y }
                onPositionChanged: (m) => { x1 = Math.max(0, Math.min(width, m.x)); y1 = Math.max(0, Math.min(height, m.y)) }
                onReleased: {
                    if (Math.abs(x1 - x0) < 12 || Math.abs(y1 - y0) < 12) return // un toque sin querer
                    raiz.tapar(Math.min(x0, x1) / width, Math.min(y0, y1) / height, Math.abs(x1 - x0) / width, Math.abs(y1 - y0) / height)
                }
            }
        }
    }
    Text {
        Layout.fillWidth: true; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        text: qsTr("Los avisos de la computadora, si compartís la pantalla entera")
        wrapMode: Text.WordWrap
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        GlassButton { compact: true; enabled: !capas.ocupado; text: qsTr("Arriba a la derecha (Mac)"); onClicked: raiz.tapar(0.78, 0, 0.22, 0.2) }
        GlassButton { compact: true; enabled: !capas.ocupado; text: qsTr("Abajo a la derecha (Windows)"); onClicked: raiz.tapar(0.78, 0.72, 0.22, 0.28) }
    }
    RowLayout {
        visible: raiz.tapados.length > 0
        Layout.fillWidth: true
        spacing: 6
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: raiz.tapados.length === 1 ? qsTr("Hay una parte tapada.") : qsTr("Hay %1 partes tapadas.").arg(raiz.tapados.length)
            color: Theme.text; font { family: Theme.font; pixelSize: 14 }
        }
        GlassButton { compact: true; text: qsTr("Sacar la última"); onClicked: raiz.destapar([raiz.tapados[raiz.tapados.length - 1]]) }
        GlassButton { compact: true; visible: raiz.tapados.length > 1; text: qsTr("Sacar todas"); onClicked: raiz.destapar(raiz.tapados) }
    }
}
