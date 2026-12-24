// Who chipped in, as the program sends it: one at a time, a few seconds each. With nothing, it is hidden.
import QtQuick

Item {
    id: raiz
    width: 720
    height: 150

    /// Lo que se muestra, en JSON (oficio/ProgramaChat.hpp, `alerta`). Vacío no se ve nada: un ejemplo podría salir al aire.
    property string datos: ""
    property color acento: "#ff4d8d"
    property color fondo: "#101218"
    property color tinta: "#ffffff"
    property real redondeo: 14

    readonly property var v: {
        try { return JSON.parse(datos) } catch (e) { return {} }
    }
    readonly property bool hay: !!v.tipo
    readonly property int n: v.cantidad || 1
    readonly property string que: v.tipo === "regalo" ? (n > 1 ? "gifted %1 subscriptions".replace("%1", n) : "gifted a subscription")
        : v.tipo === "raid" ? (n > 1 ? "is raiding with %1 people".replace("%1", n) : "is raiding")
        : v.tipo === "superchat" ? (v.monto ? "sent %1".replace("%1", v.monto) : "sent a Super Chat")
        : v.tipo === "miembro" ? "is now a channel member" : n > 1 ? "has been subscribed for %1 months".replace("%1", n) : "subscribed"

    visible: hay

    Rectangle {
        anchors.fill: parent
        radius: raiz.redondeo
        color: raiz.fondo
        opacity: 0.94
    }
    Rectangle {
        x: 20; y: 22
        width: 10; height: raiz.height - 44
        radius: Math.min(5, raiz.redondeo)
        color: raiz.acento
    }
    Text {
        x: 50; y: 16
        width: raiz.width - 74; height: 66
        verticalAlignment: Text.AlignVCenter
        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 26
        elide: Text.ElideRight
        textFormat: Text.PlainText // el nombre lo elige cualquiera
        text: raiz.v.prueba ? "Test" : raiz.v.nombre || ""
        color: raiz.tinta
        font { family: "Rubik"; pixelSize: 50; weight: Font.Bold }
        renderType: Text.QtRendering
    }
    Text {
        x: 50; y: 84
        width: raiz.width - 74; height: 48
        verticalAlignment: Text.AlignVCenter
        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 20
        elide: Text.ElideRight
        textFormat: Text.PlainText
        text: raiz.que
        color: raiz.tinta
        font { family: "Rubik"; pixelSize: 32; weight: Font.DemiBold }
        renderType: Text.QtRendering
    }
}
