// Un bloque de la pantalla de trabajo: su título (con la letra del oficio), un dato al lado y lo suyo.
import QtQuick
import QtQuick.Layouts
import BA

ColumnLayout {
    id: bloque
    property string titulo: ""
    property string dato: ""
    /// Cuánto alto le toca en la columna, contra los demás.
    property real peso: 1
    spacing: 10
    Layout.fillWidth: true
    RowLayout {
        Layout.fillWidth: true
        visible: bloque.titulo !== ""
        spacing: 8
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight
            text: bloque.titulo
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
        }
        Text { text: bloque.dato; visible: text !== ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    }
}
