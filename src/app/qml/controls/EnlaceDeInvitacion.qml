// El enlace para invitar a la conferencia: el de afuera si hay acceso por internet, si no el de esta
// red, siempre con el PIN adentro (quien lo recibe toca y entra; sin el PIN la página se lo pide).
// `Studio.conference.guestUrl` no sirve para eso: es la dirección pelada, sin PIN.
import QtQuick
import BA

Item {
    id: raiz
    readonly property var conf: Studio.conference
    /// El enlace para copiar; "" mientras se arma o si no hay (`problema` dice por qué).
    property string enlace: ""
    property string problema: ""
    /// Entra gente de afuera; si no, el enlace anda solo en esta red.
    readonly property bool internet: !!Studio.enlaces && Studio.enlaces.hayTunel
    readonly property string donde: internet ? "remote" : "local"
    visible: false

    function pedir() { enlace = ""; problema = ""; conf.requestQr(donde, true) }
    /// Lo copia y avisa. `aviso`: qué hacer con él («pegalo en el grupo del curso»).
    function copiar(aviso) {
        if (enlace === "") { Studio.notify(problema !== "" ? problema : qsTr("El enlace todavía se está armando. Probá en un momento."), "warn"); pedir(); return }
        Studio.copiar(enlace)
        Studio.notify(!internet ? qsTr("Enlace copiado. Anda solo para los que están en esta red.") : aviso || qsTr("Enlace copiado"), internet ? "ok" : "warn")
    }
    onDondeChanged: pedir()
    Component.onCompleted: pedir()
    Connections {
        target: raiz.conf
        function onQrReady(t, url, modules, message) {
            // Otra pantalla puede pedir el mismo enlace sin el PIN: ese no sirve para invitar.
            if (t !== raiz.donde || (url !== "" && url.indexOf("pin=") < 0)) return
            raiz.enlace = url; raiz.problema = url === "" ? message : ""
        }
        // Pudo cambiar la sala, el PIN o la dirección: se pide de nuevo, sin sacar el que se ve.
        function onSalaChanged() { raiz.conf.requestQr(raiz.donde, true) }
    }
}
