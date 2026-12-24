// El orden de hoy: qué se canta y qué se lee, por dónde van y qué sigue. Para la espera, el proyector o
// la tele de la entrada. Lo llena el cancionero con los mismos datos que muestra la página.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string titulo: "El orden de hoy"
    /// Uno por línea: «título | detalle». «> » adelante marca el de ahora y «- » los que ya pasaron.
    property string renglones: "- Canto de entrada\n> Primera lectura | Isaías 9\nCanto\nMensaje"
    property color fondo: "#000000"
    property color letra: "#ffffff"
    property color acento: "#d9ad4f"
    property string tipografia: "sans"
    property int tamano: 84
    property string negro: "no"

    property var anteriores: null
    property bool sinEntrada: false

    readonly property var todos: renglones.split("\n").filter(r => r.trim() !== "").map(r => {
        const marca = r.startsWith("> ") ? "ahora" : r.startsWith("- ") ? "paso" : ""
        const limpio = marca ? r.slice(2) : r, corte = limpio.indexOf("|")
        return { marca: marca, titulo: (corte < 0 ? limpio : limpio.slice(0, corte)).trim(), detalle: corte < 0 ? "" : limpio.slice(corte + 1).trim() }
    })
    /// Crece con el tamaño elegido para la letra; más grande, entran menos.
    readonly property real esc: Math.max(0.8, Math.min(1.5, tamano / 84))
    // Entran ocho del tamaño de fábrica. Si hay más, se ve de uno antes del de ahora en adelante.
    readonly property int caben: Math.max(3, Math.floor((1080 - 100 - 126 * esc - 60) / (92 * esc)))
    readonly property int ahora: todos.findIndex(r => r.marca === "ahora")
    readonly property int desde: Math.max(0, Math.min(todos.length - caben, (ahora < 0 ? todos.filter(r => r.marca === "paso").length : ahora) - 1))
    readonly property var visibles: todos.slice(desde, desde + caben)
    readonly property string familia: tipografia === "serif" ? "Linux Libertine G" : "Rubik"

    Rectangle { anchors.fill: parent; color: raiz.fondo }

    Text {
        id: cabeza
        visible: raiz.todos.length > 0
        x: 130; y: 84
        width: parent.width - 260
        elide: Text.ElideRight
        text: raiz.titulo
        color: raiz.letra
        font { family: raiz.familia; pixelSize: 76 * raiz.esc; weight: raiz.tipografia === "serif" ? Font.Normal : Font.DemiBold }
        renderType: Text.QtRendering
    }

    Column {
        x: 130; y: 100 + 126 * raiz.esc
        width: parent.width - 260
        Repeater {
            model: raiz.visibles
            Item {
                id: fila
                required property var modelData
                readonly property bool es: modelData.marca === "ahora"
                width: parent.width; height: 92 * raiz.esc
                opacity: modelData.marca === "paso" ? 0.5 : 1
                Rectangle { visible: fila.es; anchors { fill: parent; leftMargin: -30; rightMargin: -30; topMargin: 4; bottomMargin: 4 } radius: 12; color: raiz.acento; opacity: 0.18 }
                Text {
                    anchors { left: parent.left; right: detalle.left; rightMargin: 40; verticalCenter: parent.verticalCenter }
                    elide: Text.ElideRight
                    text: fila.modelData.titulo
                    color: raiz.letra
                    font { family: raiz.familia; pixelSize: 48 * raiz.esc; weight: fila.es ? Font.DemiBold : Font.Normal }
                    renderType: Text.QtRendering
                }
                Text {
                    id: detalle
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    width: Math.min(implicitWidth, fila.width * 0.45)
                    elide: Text.ElideRight
                    text: fila.modelData.detalle
                    color: raiz.letra
                    font { family: raiz.familia; pixelSize: 38 * raiz.esc }
                    renderType: Text.QtRendering
                }
            }
        }
    }

    Rectangle { anchors.fill: parent; color: "#000000"; visible: raiz.negro === "si" }

    // Solo la primera vez: después cambia en su lugar, sin volver a entrar.
    opacity: sinEntrada ? 1 : 0
    NumberAnimation on opacity { running: !raiz.sinEntrada; from: 0; to: 1; duration: 400; easing.type: Easing.InOutQuad }
}
