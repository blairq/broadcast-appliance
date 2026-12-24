// Un botón chico arriba de una tarjeta de color: toma la letra de la tarjeta (`tinta`), así se lee en
// cualquier tema.
import QtQuick
import BA

Rectangle {
    id: boton
    property string texto: ""
    property color tinta: Theme.text
    signal tocado()
    implicitWidth: letra.implicitWidth + 24; implicitHeight: 32; radius: Theme.redondeo(16)
    color: Qt.alpha(tinta, raton.containsMouse ? 0.28 : 0.16)
    activeFocusOnTab: true
    border { width: activeFocus ? 2 : 0; color: tinta }
    Accessible.role: Accessible.Button; Accessible.name: texto; Accessible.onPressAction: tocado()
    Keys.onReturnPressed: tocado()
    Keys.onSpacePressed: tocado()
    Text { id: letra; anchors.centerIn: parent; text: boton.texto; color: boton.tinta; font { family: Theme.font; pixelSize: 13; weight: Font.Bold } }
    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: boton.tocado() }
}
