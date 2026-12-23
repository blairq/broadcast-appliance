// El costado de la asamblea: el quórum arriba, con lo que ocupa, y los asuntos con todo lo que queda.
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    spacing: 18
    AsambleaQuorum { Layout.fillHeight: false }
    AsambleaAsuntos { editar: false; Layout.fillHeight: true }
}
