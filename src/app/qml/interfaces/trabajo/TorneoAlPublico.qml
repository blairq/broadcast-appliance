// «Mostrar al público» para una escena del torneo: la llave, las posiciones, los goleadores o el fixture. Si
// la plantilla no la trae (la de un partido suelto no trae ninguna de esas), ofrece agregarla con su gráfico;
// el oficio le escribe los datos y el aspecto elegido, y después se muestra desde el mismo botón.
import QtQuick
import QtQuick.Controls
import BA
import "../../controls"

GlassButton {
    id: boton
    required property TorneoDatos datos
    /// llave, posiciones, goleadores o fixture: la escena y el gráfico que la llena.
    required property string cual
    readonly property string escena: datos.escena(cual)
    readonly property string nueva: datos.nombreDeEscena(cual)
    active: escena !== "" && Studio.currentScene === escena; activeColor: Theme.live
    text: escena === "" ? qsTr("Agregar la escena «%1»").arg(nueva) : active ? qsTr("La ve el público") : qsTr("Mostrar al público")
    ToolTip.visible: hovered && escena === ""
    ToolTip.text: qsTr("Esta plantilla no la trae. Se agrega con los datos del torneo, y después se muestra desde acá.")
    onClicked: {
        if (escena !== "") return Studio.escenas.takeScene(escena)
        Studio.escenas.crearConGrafico(nueva, cual)
        Studio.notify(qsTr("Se agregó la escena «%1». Ya se puede mostrar al público.").arg(nueva), "ok")
    }
}
