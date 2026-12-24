// «Deshacer: el precio de la milanesa»: el último cambio de la herramienta de esta versión, con su nombre, para que
// nadie tenga que adivinar qué vuelve. Sin nombre dice «Deshacer».
import QtQuick
import BA

GlassButton {
    id: raiz
    readonly property var pasos: Studio.oficio && Studio.oficio.vista.privado && Studio.oficio.vista.privado.pasos || []
    readonly property var ultimo: pasos.length > 0 ? pasos[0] : null
    /// Cuánto del nombre entra: lo demás se corta.
    property int letras: 28
    readonly property string que: ultimo && ultimo.que ? (ultimo.que.length > letras ? ultimo.que.slice(0, letras - 1).trim() + "…" : ultimo.que) : ""
    text: que !== "" ? qsTr("Deshacer: %1").arg(que) : qsTr("Deshacer")
    enabled: !!Studio.oficio && Studio.oficio.puedeDeshacer === true
    onClicked: { const e = Studio.oficio.deshacer(ultimo ? ultimo.id : 0); if (e) Studio.notify(e, "error") }
}
