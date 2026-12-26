// El costado de la asamblea: el quórum arriba, con lo que ocupa, y los asuntos con todo lo que queda.
import QtQuick
import QtQuick.Layouts
import "../../controls"

ColumnLayout {
    spacing: 18
    AsambleaQuorum { Layout.fillHeight: false }
    AsambleaAsuntos { editar: false; Layout.fillHeight: true }
    BotonDeshacer { visible: enabled; Layout.fillWidth: true; letras: 20 } // lo votado no se deshace: ahí no aparece
}
