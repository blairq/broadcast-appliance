// Quién aportó, tal como lo manda el programa: de a una, unos segundos cada una. Sin nada no se ve.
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
    readonly property string que: v.tipo === "regalo" ? (n > 1 ? "regaló %1 suscripciones".replace("%1", n) : "regaló una suscripción")
        : v.tipo === "raid" ? (n > 1 ? "llegó con %1 personas".replace("%1", n) : "llegó con un raid")
        : v.tipo === "superchat" ? (v.monto ? "mandó %1".replace("%1", v.monto) : "mandó un Super Chat")
        : v.tipo === "miembro" ? "ahora es miembro del canal" : n > 1 ? "se suscribió: van %1 meses".replace("%1", n) : "se suscribió"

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
        text: raiz.v.prueba ? "Prueba" : raiz.v.nombre || ""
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
