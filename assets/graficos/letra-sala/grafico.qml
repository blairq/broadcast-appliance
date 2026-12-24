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
    property string credito: ""
    property string imagen: ""
    property string negro: "no"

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

    // Mientras no hay letra: el escudo, una foto del lugar. Con la letra no compite.
    Image {
        anchors.fill: parent
        visible: raiz.texto === "" && raiz.imagen !== ""
        source: raiz.imagen === "" ? "" : "file://" + (raiz.imagen.startsWith("/") ? "" : "/") + encodeURI(raiz.imagen.replace(/\\/g, "/")).replace(/#/g, "%23").replace(/\?/g, "%3F")
        fillMode: Image.PreserveAspectFit
        sourceSize: Qt.size(1920, 1080)
    }

    /// El título, lo que viene y el crédito crecen con la letra: también se leen desde el fondo.
    readonly property int chica: Math.round(Math.max(40, tamano * 0.52))

    component Lamina: Item {
        id: lamina
        property string texto
        property string titulo
        property string sigue
        property string credito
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
            font { family: "Rubik"; pixelSize: raiz.chica; weight: Font.Medium }
            renderType: Text.QtRendering
        }
        Text {
            x: 110
            y: arriba.visible ? 100 + raiz.chica * 1.3 : 90
            width: parent.width - 220
            height: parent.height - y - (abajo.visible || pie.visible ? 100 + raiz.chica * 1.5 : 90)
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
            visible: text !== "" && lamina.texto !== "" && !pie.visible
            x: 110; y: parent.height - 70 - height
            width: parent.width - 220
            horizontalAlignment: arriba.horizontalAlignment
            elide: Text.ElideRight
            text: lamina.sigue
            color: raiz.letra
            opacity: 0.75
            font { family: "Rubik"; pixelSize: raiz.chica }
            renderType: Text.QtRendering
        }
        // En la primera estrofa va el crédito y no lo que sigue: los dos no entran.
        Text {
            id: pie
            visible: text !== "" && lamina.texto !== ""
            x: 110; y: parent.height - 70 - height
            width: parent.width - 220
            horizontalAlignment: arriba.horizontalAlignment
            elide: Text.ElideRight
            text: lamina.credito
            color: raiz.letra
            opacity: 0.75
            font { family: "Rubik"; pixelSize: Math.round(raiz.chica * 0.75) }
            renderType: Text.QtRendering
        }
    }

    // Primero se va la de antes: dos letras encimadas no se leen.
    Lamina {
        texto: raiz.otroTexto ? String(raiz.anteriores.texto || "") : ""
        titulo: raiz.otroTexto ? String(raiz.anteriores.titulo || "") : ""
        sigue: raiz.otroTexto ? String(raiz.anteriores.sigue || "") : ""
        credito: raiz.otroTexto ? String(raiz.anteriores.credito || "") : ""
        visible: raiz.otroTexto
        opacity: 0
        NumberAnimation on opacity { running: raiz.otroTexto; from: 1; to: 0; duration: 140; easing.type: Easing.InQuad }
    }
    Lamina {
        texto: raiz.texto
        titulo: raiz.titulo
        sigue: raiz.sigue
        credito: raiz.credito
        readonly property bool entra: raiz.otroTexto || !raiz.cambia
        opacity: entra ? 0 : 1
        SequentialAnimation on opacity {
            running: raiz.otroTexto || !raiz.cambia
            PauseAnimation { duration: raiz.otroTexto ? 140 : 200 }
            NumberAnimation { from: 0; to: 1; duration: 250; easing.type: Easing.OutQuad }
        }
    }

    // Encima de todo: en negro no se ve ni el fondo.
    Rectangle { anchors.fill: parent; color: "#000000"; visible: raiz.negro === "si" }
}
