// La lámina de quien recibe su diploma: su foto, su nombre, su curso y una frase suya. Entre uno y otro queda el título.
// Los datos los manda la lista del acto (src/app/oficio/Nombres.cpp, «lamina»): no se escriben a mano, y de quien no
// tiene permiso de imagen no llega la foto. Si la foto no está o no se puede abrir, se arma igual sin ella.
import QtQuick

Item {
    id: raiz
    property string titulo: ""             // lo que se ve entre uno y otro
    property string tema: "patio"          // patio, otono, primavera o gala
    property string forma: "completa"      // completa: toda la pantalla; costado: a la derecha, sobre la cámara
    property string nombre: ""
    property string curso: ""
    property string mencion: ""
    property string frase: ""
    property string foto: ""               // la ruta de la imagen
    property bool sinEntrada: false

    // Los de la interfaz (versiones/actos/web/tema.css): los cuida tests/test_lamina_egresado.py.
    readonly property var temas: ({
        patio: { fondo: "#ffffff", tinta: "#12304a", tenue: "#4b657b", acento: "#f3b61f", sobreAcento: "#12304a", fuerte: "#12304a" },
        otono: { fondo: "#fffbf6", tinta: "#33200f", tenue: "#6f5a49", acento: "#2f5d50", sobreAcento: "#f7fdfa", fuerte: "#2f5d50" },
        primavera: { fondo: "#fdfefb", tinta: "#1d3320", tenue: "#55694f", acento: "#d9518a", sobreAcento: "#1f0511", fuerte: "#1d3320" },
        gala: { fondo: "#101a2b", tinta: "#f2f5fa", tenue: "#a9b6ca", acento: "#e7c56a", sobreAcento: "#201804", fuerte: "#e7c56a" }
    })
    readonly property var t: temas[tema] || temas.patio
    readonly property bool costado: forma === "costado"
    readonly property bool conFoto: retrato.status === Image.Ready
    readonly property bool hay: nombre !== ""

    /// El tamaño sale del largo: un nombre de cinco palabras entra entero, y una frase larga no empuja nada afuera.
    function letra(texto, tamanos) { const n = texto.length; return tamanos.find(x => n <= x[0])[1] }

    /// De la ruta del disco a la dirección de la imagen, también con espacios, «#» o una unidad de Windows.
    function direccion(ruta) {
        if (!ruta) return ""
        const c = ruta.replace(/\\/g, "/")
        return (c.startsWith("//") ? "file:" : c.startsWith("/") ? "file://" : "file:///") + encodeURI(c).replace(/#/g, "%23").replace(/\?/g, "%3F")
    }

    width: 1920; height: 1080
    // Un cambio al aire (otro nombre con la lámina puesta) llega con «sinEntrada», y llega DESPUÉS de los valores: el
    // nombre nuevo ya arrancó la entrada. Si se cortara ahí, la lámina quedaría en el primer cuadro, transparente.
    // Con «sinEntrada» queda entera y en su lugar, como pantalla-aula y tablero-reunion.
    onNombreChanged: if (hay && !sinEntrada) entrar.restart()
    onSinEntradaChanged: if (sinEntrada) { entrar.stop(); lamina.opacity = 1; lamina.corre = 0 }
    ParallelAnimation {
        id: entrar
        running: raiz.hay && !raiz.sinEntrada
        NumberAnimation { target: lamina; property: "opacity"; from: 0; to: 1; duration: 450 }
        NumberAnimation { target: lamina; property: "corre"; from: 60; to: 0; duration: 650; easing.type: Easing.OutCubic }
    }

    FontLoader { id: titular; source: "letras/Lora-Bold.ttf" }
    FontLoader { id: normal; source: "letras/Mulish-Bold.ttf" }
    component Letra: Text {
        textFormat: Text.PlainText; renderType: Text.QtRendering; wrapMode: Text.WordWrap; elide: Text.ElideRight
        fontSizeMode: Text.Fit; color: raiz.t.tinta
        font { family: normal.name; weight: Font.Bold }
    }

    Rectangle { visible: !raiz.costado; anchors.fill: parent; color: raiz.t.fondo }
    Rectangle { visible: !raiz.costado; width: parent.width; height: 14; color: raiz.t.acento }

    // Entre uno y otro.
    Letra {
        visible: !raiz.costado && !raiz.hay && text !== ""
        anchors.centerIn: parent; width: 1500; height: 500
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        text: raiz.titulo; color: raiz.t.fuerte; maximumLineCount: 3; minimumPixelSize: 60
        font { family: titular.name; pixelSize: 130 }
    }

    Item {
        id: lamina
        property real corre: 0
        visible: raiz.hay
        x: corre
        width: parent.width; height: parent.height

        // Sobre la cámara, un cartón a la derecha: el resto queda libre para ver a la persona.
        Rectangle {
            visible: raiz.costado
            x: 1330; width: 500
            y: raiz.conFoto ? 90 : 1080 - 90 - height
            height: raiz.conFoto ? 900 : pie.implicitHeight + 60
            color: raiz.t.fondo
            Rectangle { width: parent.width; height: 10; color: raiz.t.acento }
        }
        Rectangle {
            id: marco
            visible: raiz.conFoto
            x: raiz.costado ? 1330 : 110; y: raiz.costado ? 100 : 120
            width: raiz.costado ? 500 : 680; height: raiz.costado ? 520 : 850
            color: raiz.costado ? "transparent" : raiz.t.acento
            Image {
                id: retrato
                anchors { fill: parent; margins: raiz.costado ? 0 : 12 }
                source: raiz.direccion(raiz.foto)
                sourceSize: Qt.size(1400, 1400)
                autoTransform: true          // la foto del celular, derecha
                fillMode: Image.PreserveAspectCrop
                verticalAlignment: Image.AlignTop   // si hay que cortar, nunca la cabeza
                clip: true; cache: false; smooth: true; mipmap: true
            }
        }

        Column {
            visible: !raiz.costado
            readonly property int lugar: raiz.conFoto ? 940 : 1500
            x: raiz.conFoto ? 880 : 210
            y: Math.max(120, (1094 - height) / 2)
            spacing: 26
            Letra {
                width: parent.lugar; visible: text !== ""; maximumLineCount: 1; fontSizeMode: Text.FixedSize
                horizontalAlignment: raiz.conFoto ? Text.AlignLeft : Text.AlignHCenter
                text: raiz.curso; color: raiz.t.tenue; font.pixelSize: 46
            }
            Letra {
                width: parent.lugar; height: Math.min(implicitHeight, 420); maximumLineCount: 4; minimumPixelSize: 56
                horizontalAlignment: raiz.conFoto ? Text.AlignLeft : Text.AlignHCenter
                text: raiz.nombre; color: raiz.t.fuerte; lineHeight: 1.02
                font { family: titular.name; pixelSize: raiz.letra(raiz.nombre, [[18, 122], [32, 100], [1e9, 80]]) }
            }
            Rectangle {
                visible: raiz.mencion !== ""
                x: raiz.conFoto ? 0 : (parent.lugar - width) / 2
                width: Math.min(parent.lugar, mencion.implicitWidth + 56); height: 84; color: raiz.t.acento
                Letra { id: mencion; anchors { fill: parent; leftMargin: 28; rightMargin: 28 } verticalAlignment: Text.AlignVCenter; wrapMode: Text.NoWrap
                        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 30; maximumLineCount: 1; text: raiz.mencion; color: raiz.t.sobreAcento; font.pixelSize: 46 }
            }
            Letra {
                visible: raiz.frase !== ""
                width: parent.lugar; height: Math.min(implicitHeight, 330); topPadding: 14; minimumPixelSize: 38; maximumLineCount: 6; lineHeight: 1.15
                horizontalAlignment: raiz.conFoto ? Text.AlignLeft : Text.AlignHCenter
                text: "“" + raiz.frase + "”"; font.pixelSize: raiz.letra(raiz.frase, [[90, 56], [160, 46], [1e9, 38]])
            }
        }

        Column {
            id: pie
            visible: raiz.costado
            x: 1360; width: 440; spacing: 12
            y: raiz.conFoto ? 644 : 1080 - 90 - 24 - height
            Letra { width: parent.width; height: Math.min(implicitHeight, 144); maximumLineCount: 3; minimumPixelSize: 34; text: raiz.nombre; color: raiz.t.fuerte
                    font { family: titular.name; pixelSize: raiz.letra(raiz.nombre, [[32, 50], [1e9, 38]]) } }
            Letra { width: parent.width; visible: text !== ""; maximumLineCount: 1; fontSizeMode: Text.HorizontalFit; wrapMode: Text.NoWrap; minimumPixelSize: 26
                    text: raiz.mencion || raiz.curso; color: raiz.t.tenue; font.pixelSize: 32 }
            Letra { width: parent.width; visible: raiz.frase !== ""; height: Math.min(implicitHeight, 150); maximumLineCount: 5; minimumPixelSize: 26; text: "“" + raiz.frase + "”"; font.pixelSize: raiz.letra(raiz.frase, [[80, 34], [1e9, 27]]) }
        }
    }
}
