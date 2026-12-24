// Lo que ve el curso en la pared: la pregunta, los resultados, la consigna o lo que preguntó un alumno. Los datos
// los manda la ventana de la clase (Maestros.qml, «paraElAula»); acá solo se dibujan, grandes, para leer del fondo.
import QtQuick

Rectangle {
    id: raiz
    width: 1920
    height: 1080

    property var datos: ""
    property string tema: ""
    property string letra: "normal"
    property string qr: "no"
    /// La pone el sistema cuando cambia algo que ya está en pantalla: no vuelve a entrar.
    property bool sinEntrada: false

    readonly property var paletas: ({
        recreo: { fondo: "#ffffff", tinta: "#14213d", tenue: "#51607d", acento: "#1d56c9", sobreAcento: "#ffffff", tarjeta: "#eef3fd", linea: "#d3def5" },
        pizarron: { fondo: "#0f221d", tinta: "#f1f7f3", tenue: "#a9c2b7", acento: "#ffd166", sobreAcento: "#1c1a0c", tarjeta: "#17332b", linea: "#2a5145" },
        cuaderno: { fondo: "#fffaf0", tinta: "#2a2320", tenue: "#6b5d55", acento: "#c8452f", sobreAcento: "#fff8ef", tarjeta: "#fbf0df", linea: "#ead9c0" },
        noche: { fondo: "#0e1424", tinta: "#eef2fb", tenue: "#a6b1ca", acento: "#ffc93c", sobreAcento: "#14213d", tarjeta: "#182138", linea: "#2c3a5e" }
    })
    readonly property var dato: {
        if (datos && typeof datos === "object") return datos
        try { return JSON.parse(datos) || {} } catch (e) { return {} }
    }
    readonly property var c: paletas[tema] || paletas[dato.tema] || paletas.recreo
    readonly property string texto: String(dato.texto || "")
    readonly property var opciones: Array.from(dato.opciones || [])
    readonly property bool conVotos: opciones.length > 0 && opciones[0].votos >= 0
    readonly property int masVotos: opciones.reduce((m, o) => Math.max(m, o.votos), 1)
    readonly property real k: letra === "grande" ? 1.2 : 1
    readonly property real ancho: qr === "si" ? 1160 : width - 200

    color: c.fondo

    component Letra: Text { textFormat: Text.PlainText; renderType: Text.QtRendering; wrapMode: Text.Wrap; elide: Text.ElideRight; color: raiz.c.tinta }

    // Sin nada para mostrar queda el tema de la clase.
    Letra {
        visible: raiz.texto === ""
        x: 100; width: raiz.ancho; height: raiz.height
        verticalAlignment: Text.AlignVCenter
        text: raiz.dato.titulo || ""
        maximumLineCount: 4; fontSizeMode: Text.Fit; minimumPixelSize: 60
        font { pixelSize: 130 * raiz.k; weight: Font.Bold }
    }

    Item {
        visible: raiz.texto !== ""
        x: 100; y: 90
        width: raiz.ancho; height: raiz.height - 180
        opacity: raiz.sinEntrada ? 1 : 0
        NumberAnimation on opacity { running: !raiz.sinEntrada; to: 1; duration: 350 }

        Rectangle {
            id: rotulo
            visible: cartel.text !== ""
            width: cartel.implicitWidth + 56; height: visible ? 72 * raiz.k : 0
            radius: 18
            color: raiz.c.acento
            Letra { id: cartel; anchors.centerIn: parent; text: raiz.dato.rotulo || ""; color: raiz.c.sobreAcento; font { pixelSize: 38 * raiz.k; weight: Font.Bold } }
        }
        Letra {
            id: pregunta
            anchors { top: rotulo.bottom; topMargin: 36 }
            width: parent.width
            // Con opciones, la pregunta no se come el lugar de las respuestas.
            height: Math.min(implicitHeight, raiz.opciones.length > 0 ? 300 : 620)
            text: raiz.texto
            maximumLineCount: raiz.opciones.length > 0 ? 3 : 7
            font { pixelSize: (raiz.opciones.length > 0 ? (raiz.texto.length > 70 ? 60 : 80) : raiz.texto.length > 160 ? 62 : raiz.texto.length > 70 ? 80 : 112) * raiz.k; weight: Font.Bold }
        }
        Column {
            id: respuestas
            anchors { top: pregunta.bottom; topMargin: 36 }
            width: parent.width
            spacing: 16
            readonly property real lugar: parent.height - y - (detalle.visible ? detalle.height + 30 : 0)
            readonly property real alto: Math.min(112 * raiz.k, (lugar - spacing * (raiz.opciones.length - 1)) / Math.max(1, raiz.opciones.length))
            Repeater {
                model: raiz.opciones
                Rectangle {
                    id: opcion
                    required property var modelData
                    required property int index
                    width: respuestas.width; height: respuestas.alto
                    radius: 18
                    color: raiz.c.tarjeta
                    border { width: 2; color: raiz.c.linea }
                    Rectangle {
                        visible: raiz.conVotos && opcion.modelData.votos > 0
                        width: Math.max(36, parent.width * opcion.modelData.votos / raiz.masVotos); height: parent.height
                        radius: parent.radius
                        color: Qt.alpha(raiz.c.acento, 0.28)
                    }
                    Letra {
                        anchors { left: parent.left; right: cuantos.left; verticalCenter: parent.verticalCenter; leftMargin: 34; rightMargin: 24 }
                        maximumLineCount: 1
                        text: opcion.modelData.texto || ""
                        font { pixelSize: Math.min(48 * raiz.k, opcion.height * 0.5); weight: Font.DemiBold }
                    }
                    Letra {
                        id: cuantos
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: 34 }
                        text: raiz.conVotos ? opcion.modelData.votos : ""
                        font { pixelSize: Math.min(56 * raiz.k, opcion.height * 0.58); weight: Font.Bold }
                    }
                }
            }
        }
        Letra {
            id: detalle
            visible: text !== ""
            anchors.bottom: parent.bottom
            width: parent.width; maximumLineCount: 2
            text: raiz.dato.detalle || ""
            color: raiz.c.tenue
            font { pixelSize: 60 * raiz.k; weight: Font.DemiBold }
        }
    }

    // El lugar del QR: la fuente «QR de la clase» va encima, en este recuadro.
    Rectangle {
        visible: raiz.qr === "si"
        x: 1370; y: 250; width: 450; height: 450
        radius: 24
        color: "#ffffff"
        border { width: 2; color: raiz.c.linea }
    }
    Letra {
        visible: raiz.qr === "si"
        x: 1330; y: 730; width: 530
        horizontalAlignment: Text.AlignHCenter
        maximumLineCount: 3
        text: raiz.dato.pie || ""
        color: raiz.c.tenue
        font { pixelSize: 38 * raiz.k; weight: Font.DemiBold }
    }
}
