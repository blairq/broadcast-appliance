// La letra en la sala: lo que se canta o se lee, a pantalla completa, para el proyector o la tele del
// templo. Lo llena el cancionero (oficio/Cancionero, acción «sala»): el fondo no se mueve nunca y
// solo la letra se funde con la que sigue. Sin texto queda el fondo quieto.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string texto: "Primer verso\nSegundo verso"
    property string titulo: ""
    property string sigue: ""
    property color fondo: "#000000"
    property color letra: "#ffffff"
    property color acento: "#d9ad4f"
    property int tamano: 84
    property string alineacion: "centro"
    property string lugar: "centro"
    property string tipografia: "sans"
    property string mayusculas: "no"

    // Los pone el renderizador cuando cambia al aire (docs/funciones/GRAFICOS.md, «Cambiar al aire»).
    property var anteriores: null
    property bool sinEntrada: false

    readonly property bool cambia: anteriores !== null && anteriores !== undefined
    readonly property bool otroTexto: cambia && (String(anteriores.texto || "") !== texto || String(anteriores.titulo || "") !== titulo)

    Rectangle {
        id: base
        anchors.fill: parent
        color: raiz.fondo
        opacity: raiz.sinEntrada ? 1 : 0
        NumberAnimation on opacity { running: !raiz.sinEntrada; from: 0; to: 1; duration: 400; easing.type: Easing.InOutQuad }
    }

    component Lamina: Item {
        id: lamina
        property string texto
        property string titulo
        property string sigue
        readonly property bool izquierda: raiz.alineacion === "izquierda"
        anchors.fill: parent

        Text {
            id: arriba
            visible: text !== ""
            x: 110; y: 70
            width: parent.width - 220
            horizontalAlignment: lamina.izquierda ? Text.AlignLeft : Text.AlignHCenter
            elide: Text.ElideRight
            text: lamina.titulo
            color: raiz.acento
            font { family: "Rubik"; pixelSize: 40; weight: Font.Medium }
            renderType: Text.QtRendering
        }
        Text {
            x: 110
            y: arriba.visible ? 150 : 90
            width: parent.width - 220
            height: parent.height - y - (abajo.visible ? 170 : 90)
            horizontalAlignment: arriba.horizontalAlignment
            verticalAlignment: raiz.lugar === "abajo" ? Text.AlignBottom : Text.AlignVCenter
            wrapMode: Text.WordWrap
            // Un renglón largo se achica antes que cortarse: nunca falta una palabra.
            fontSizeMode: Text.Fit
            minimumPixelSize: 40
            text: raiz.mayusculas === "si" ? lamina.texto.toUpperCase() : lamina.texto
            color: raiz.letra
            lineHeight: 1.12
            font { family: raiz.tipografia === "serif" ? "Linux Libertine G" : "Rubik"; pixelSize: Math.max(40, raiz.tamano); weight: raiz.tipografia === "serif" ? Font.Normal : Font.Medium }
            renderType: Text.QtRendering
        }
        Text {
            id: abajo
            visible: text !== "" && lamina.texto !== ""
            x: 110; y: parent.height - 120
            width: parent.width - 220
            horizontalAlignment: arriba.horizontalAlignment
            elide: Text.ElideRight
            text: lamina.sigue
            color: raiz.letra
            opacity: 0.6
            font { family: "Rubik"; pixelSize: 40 }
            renderType: Text.QtRendering
        }
    }

    // Primero se va la de antes: dos letras encimadas no se leen.
    Lamina {
        texto: raiz.otroTexto ? String(raiz.anteriores.texto || "") : ""
        titulo: raiz.otroTexto ? String(raiz.anteriores.titulo || "") : ""
        sigue: raiz.otroTexto ? String(raiz.anteriores.sigue || "") : ""
        visible: raiz.otroTexto
        opacity: 0
        NumberAnimation on opacity { running: raiz.otroTexto; from: 1; to: 0; duration: 140; easing.type: Easing.InQuad }
    }
    Lamina {
        texto: raiz.texto
        titulo: raiz.titulo
        sigue: raiz.sigue
        readonly property bool entra: raiz.otroTexto || !raiz.cambia
        opacity: entra ? 0 : 1
        SequentialAnimation on opacity {
            running: raiz.otroTexto || !raiz.cambia
            PauseAnimation { duration: raiz.otroTexto ? 140 : 200 }
            NumberAnimation { from: 0; to: 1; duration: 250; easing.type: Easing.OutQuad }
        }
    }
}
