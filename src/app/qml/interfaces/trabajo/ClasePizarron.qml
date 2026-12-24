// La foto del pizarrón para el que faltó: se saca con la cámara de la clase, se mira y recién ahí se suma al
// tema. La hace el plugin «pizarron», que corre solo mientras esta hoja está abierta.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

HojaCartelera {
    id: raiz
    titulo: qsTr("Foto del pizarrón")
    soloLee: true
    aceptar: qsTr("Cerrar")
    width: Math.min(820, (parent ? parent.width : 820) - 40)
    readonly property var camaras: Array.from(Studio.inputs.videoInputs || []).map(c => c.name)
    readonly property var foto: pz.valores.foto || ({})
    readonly property var ajustes: pz.valores.ajustes || ({})
    readonly property string camara: ajustes.camara && camaras.includes(ajustes.camara) ? ajustes.camara : camaras.length === 1 ? camaras[0] : ""
    readonly property bool lista: (foto.estado === "lista" || foto.estado === "sumada") && !!foto.archivo
    readonly property bool sacando: foto.estado === "sacando"
    property bool acomodando: false ///< moviendo las esquinas sobre la foto sin arreglar
    property var esquinas: [[0, 0], [1, 0], [1, 1], [0, 1]]
    readonly property var errores: ({ camara: qsTr("Elegí la cámara que mira el pizarrón."), imagen: qsTr("Esa cámara no da imagen. Fijate que esté enchufada."),
                                      foto: qsTr("Primero sacá la foto."), esquinas: qsTr("Las esquinas quedaron cruzadas. Llevá cada punto a la suya.") })

    function url(ruta) { return ruta ? "file://" + (ruta[0] === "/" ? "" : "/") + encodeURI(ruta.replace(/\\/g, "/")).replace(/#/g, "%23").replace(/\?/g, "%3F") : "" }
    function sacar(deCual) { acomodando = false; pz.pedir("sacar", { camara: deCual }) }
    function acomodar() { esquinas = JSON.parse(JSON.stringify(ajustes.esquinas || esquinas)); acomodando = true }
    onClosed: pz.apagar()

    PluginPropio {
        id: pz
        plugin: "pizarron"
        onContesto: (control, texto, ok) => { if (!ok) Studio.notify(texto, "error") }
    }

    component Nota: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }

    Nota { visible: !pz.disponible; text: qsTr("Esta computadora no tiene la foto del pizarrón. Actualizá el programa.") }
    Nota { visible: raiz.camaras.length === 0; text: qsTr("No hay ninguna cámara. Enchufá una y sumala en «Probar».") }
    ColumnLayout {
        visible: raiz.camaras.length > 1
        Layout.fillWidth: true
        spacing: 6
        Nota { text: qsTr("¿Cuál mira el pizarrón?") }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: raiz.camaras
                GlassButton { required property string modelData
                              compact: true; letra: 13; active: raiz.camara === modelData; activeColor: Theme.destacado; enabled: !raiz.sacando && !pz.ocupado
                              text: modelData; onClicked: raiz.sacar(modelData) }
            }
        }
    }

    // --- La foto ---------------------------------------------------------------------------------
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(width * 9 / 16, 400)
        radius: Theme.redondeo(12)
        color: Theme.cajaDeVideo
        clip: true
        Image {
            id: imagen
            anchors.fill: parent
            asynchronous: true
            fillMode: Image.PreserveAspectFit
            source: raiz.lista ? raiz.url(raiz.acomodando ? raiz.foto.cruda : raiz.foto.archivo) : ""
            Accessible.role: Accessible.Graphic
            Accessible.name: raiz.titulo
        }
        Text {
            anchors.centerIn: parent
            width: parent.width - 60
            visible: !raiz.lista
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            text: raiz.sacando || pz.ocupado ? qsTr("Sacando la foto… Tarda unos cinco segundos. Si pasás por delante, no salís.")
                  : raiz.foto.estado === "error" ? raiz.errores[raiz.foto.error] || qsTr("No se pudo sacar la foto. Probá otra vez.")
                  : qsTr("Escribí en el pizarrón y sacá la foto. La mirás acá antes de que la vea el curso.")
            color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 16 }
        }
        // Las cuatro esquinas, arriba de la foto como la vio la cámara.
        Item {
            id: marco
            visible: raiz.acomodando && imagen.status === Image.Ready
            anchors.centerIn: parent
            width: imagen.paintedWidth; height: imagen.paintedHeight
            Canvas {
                id: borde
                anchors.fill: parent
                readonly property var puntos: raiz.esquinas
                onPuntosChanged: requestPaint()
                onWidthChanged: requestPaint()
                onVisibleChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset(); c.lineWidth = 3; c.strokeStyle = Theme.accent
                    c.beginPath()
                    puntos.forEach((p, i) => i === 0 ? c.moveTo(p[0] * width, p[1] * height) : c.lineTo(p[0] * width, p[1] * height))
                    c.closePath(); c.stroke()
                }
            }
            Repeater {
                model: 4
                Rectangle {
                    id: punto
                    required property int index
                    width: 32; height: 32; radius: 16
                    x: raiz.esquinas[index][0] * marco.width - 16; y: raiz.esquinas[index][1] * marco.height - 16
                    color: Qt.alpha(Theme.accent, 0.5); border { width: 3; color: Theme.textoEnVideo }
                    MouseArea {
                        objectName: "pizarron:esquina" + punto.index
                        anchors { fill: parent; margins: -8 }
                        cursorShape: Qt.SizeAllCursor
                        preventStealing: true
                        onPositionChanged: (m) => {
                            const p = mapToItem(marco, m.x, m.y), e = JSON.parse(JSON.stringify(raiz.esquinas))
                            e[punto.index] = [Math.max(0, Math.min(1, p.x / marco.width)), Math.max(0, Math.min(1, p.y / marco.height))]
                            raiz.esquinas = e
                        }
                    }
                }
            }
        }
    }
    Nota { visible: raiz.acomodando; text: qsTr("Llevá cada punto a una esquina del pizarrón. Queda para las próximas fotos, mientras no muevas la cámara.") }
    Nota { visible: raiz.lista && raiz.foto.estado === "error"; text: raiz.errores[raiz.foto.error] || "" }

    Flow {
        Layout.fillWidth: true
        visible: raiz.lista && !raiz.acomodando
        spacing: 6
        Repeater {
            model: [["claro", qsTr("Luz pareja")], ["papel", qsTr("Fondo blanco, para imprimir")], ["original", qsTr("Como está")]]
            GlassButton { required property var modelData
                          compact: true; letra: 13; active: (raiz.ajustes.modo || "claro") === modelData[0]; activeColor: Theme.destacado
                          enabled: !pz.ocupado; text: modelData[1]; onClicked: pz.pedir("ajustar", { modo: modelData[0] }) }
        }
        GlassButton { compact: true; letra: 13; text: qsTr("Marcar las esquinas"); onClicked: raiz.acomodar() }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { visible: raiz.acomodando; implicitHeight: 44; letra: 15; active: true; text: qsTr("Listo, enderezala"); enabled: !pz.ocupado
                      onClicked: { pz.pedir("ajustar", { esquinas: raiz.esquinas }); raiz.acomodando = false } }
        GlassButton { visible: raiz.acomodando; implicitHeight: 44; letra: 15; text: qsTr("Dejarla como estaba"); onClicked: raiz.acomodando = false }
        GlassButton { visible: !raiz.acomodando && raiz.lista && raiz.foto.estado !== "sumada"; implicitHeight: 44; letra: 15; active: true
                      text: qsTr("Sumarla a la clase"); enabled: !pz.ocupado
                      onClicked: pz.pedir("sumar", { titulo: qsTr("Pizarrón") }) }
        GlassButton { visible: !raiz.acomodando; implicitHeight: 44; letra: 15; active: !raiz.lista
                      enabled: pz.disponible && raiz.camara !== "" && !raiz.sacando && !pz.ocupado
                      text: raiz.lista ? qsTr("Sacar otra") : qsTr("Sacar la foto"); onClicked: raiz.sacar(raiz.camara) }
    }
    Nota {
        visible: raiz.foto.estado === "sumada"
        color: Theme.text
        text: raiz.foto.tema ? qsTr("✓ El curso ya la ve en la página, en «%1». Se quita desde «Materiales».").arg(raiz.foto.tema)
                             : qsTr("✓ El curso ya la ve en la página. Se quita desde «Materiales».")
    }
    Nota { visible: raiz.lista && raiz.foto.estado === "lista" && !raiz.acomodando
           text: qsTr("Todavía no la ve nadie. Fijate que no se vea ningún alumno antes de sumarla.") }
}
