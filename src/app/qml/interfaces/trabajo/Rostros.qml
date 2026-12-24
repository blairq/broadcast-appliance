// Ocultar rostros en lo que se transmite: verlo como lo ven afuera, prenderlo y decir qué cámara no se tapa.
// La usa cualquier versión: «trabajo:Rostros» en un paso, o `Rostros { compacto: true }` adentro de otra pieza
// (un renglón con el interruptor y cómo va). Vale para todas las salidas a la vez. Qué tapa y qué no: docs/funciones/OCULTAR-ROSTROS.md.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool compacto: false
    property string salida: "principal" ///< la que se mira en «Así se ve afuera»
    readonly property var ventana: ApplicationWindow.window
    readonly property var filas: Array.from(Studio.salidas.filasLista || [])
    readonly property var fila: filas.find(s => s.id === salida) || filas[0] || ({})
    readonly property var cuidado: fila.cuidado || ({})
    readonly property var deCadaUna: filas.map(s => (s.cuidado || {}).ahora || ({}))
    readonly property var mala: deCadaUna.find(a => a.estado === "entero" || a.estado === "caido") || null
    readonly property var ahora: mala || cuidado.ahora || ({})
    readonly property bool tapa: cuidado.modo === "tapar"
    readonly property var sinTapar: Array.from(cuidado.ver || [])
    /// El detector no está mirando: sale todo tapado, y hay que saberlo.
    readonly property bool ciego: tapa && mala !== null
    readonly property string como: !tapa ? qsTr("Las caras se ven en la transmisión.")
        : ciego ? qsTr("No se puede mirar la imagen, así que sale todo tapado. %1").arg(ahora.motivo || "")
        : (ahora.caras > 0 ? qsTr("Tapando %n cara.", "", ahora.caras) : qsTr("Prendido. Ahora no se encuentra ninguna cara."))
          + (filas.length > 1 ? " " + qsTr("Vale para las %1 salidas.").arg(filas.length) : "")

    function cambiar(c) { Studio.salidas.cuidar(fila.id || salida, c) } // las cambia a todas
    function prender(si) {
        const vivo = filas.some(s => s.transmitiendo === true)
        if (si && vivo && (cuidado.modo || "apagado") === "apagado")
            ventana.confirm({ title: qsTr("¿Tapar las caras ahora?"), text: qsTr("La transmisión se corta unos segundos y vuelve con las caras tapadas."),
                                 accept: qsTr("Tapar"), reject: qsTr("Cancelar"), action: () => cambiar({ modo: "tapar" }) })
        else if (!si && vivo)
            ventana.confirm({ title: qsTr("¿Mostrar las caras?"), text: qsTr("Los que miran la transmisión van a ver las caras de todos."),
                                 accept: qsTr("Mostrar"), reject: qsTr("Cancelar"), action: () => cambiar({ modo: "listo" }) }) // «listo»: se vuelve a tapar sin cortar
        else cambiar({ modo: si ? "tapar" : "apagado" })
    }
    function dejarVer(camara, si) { cambiar({ ver: sinTapar.filter(n => n !== camara).concat(si ? [camara] : []) }) }

    component Opcion: RowLayout {
        id: op
        property string texto: ""
        property string detalle: ""
        property bool puesta: false
        signal pedida(bool si)
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            checked: op.puesta
            onToggled: (si) => op.pedida(si)
            Accessible.role: Accessible.CheckBox
            Accessible.name: op.texto
            Accessible.checked: op.puesta
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { Layout.fillWidth: true; visible: text !== ""; wrapMode: Text.WordWrap; text: op.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
    }

    Opcion {
        texto: qsTr("Tapar las caras en la transmisión"); detalle: raiz.como
        puesta: raiz.tapa
        onPedida: (si) => raiz.prender(si)
    }
    Rectangle {
        Layout.fillWidth: true
        visible: raiz.ciego
        implicitHeight: aviso.implicitHeight + 18; radius: Theme.redondeo(12)
        color: Theme.warn
        Text {
            id: aviso
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            wrapMode: Text.WordWrap
            text: qsTr("Afuera se ve todo tapado hasta que vuelva a mirar.")
            color: Theme.sobre(Theme.warn); font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
        }
    }
    Flickable {
        visible: !raiz.compacto
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 220
        clip: true
        contentHeight: cuerpo.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout {
            id: cuerpo
            width: parent.width
            spacing: 12
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(width * 9 / 16, 320)
                Layout.maximumWidth: 320 * 16 / 9
                Layout.alignment: Qt.AlignHCenter
                color: Theme.cajaDeVideo
                radius: Theme.redondeo(12)
                clip: true
                VideoItem { anchors.fill: parent; visible: !raiz.compacto; source: raiz.compacto ? "" : "publico:" + (raiz.fila.id || raiz.salida) }
                Rectangle {
                    anchors { left: parent.left; top: parent.top; margins: 8 }
                    width: rotulo.implicitWidth + 16; height: rotulo.implicitHeight + 8; radius: Theme.redondeo(8)
                    color: Theme.sobreVideo(0.7)
                    Text { id: rotulo; anchors.centerIn: parent; text: qsTr("Así se ve afuera"); color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                }
            }
            Flow {
                visible: raiz.filas.length > 1
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: raiz.filas.length > 1 ? raiz.filas : []
                    GlassButton { required property var modelData; compact: true; letra: 13; active: raiz.fila.id === modelData.id
                                  text: modelData.nombre; onClicked: raiz.salida = modelData.id }
                }
            }
            ColumnLayout {
                visible: Studio.inputs.videoInputs.length > 0
                Layout.fillWidth: true
                spacing: 6
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Cámaras que no se tapan"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Tocá solo las que nunca muestran a alguien sin permiso."); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: Array.from(Studio.inputs.videoInputs)
                        GlassButton {
                            required property var modelData
                            readonly property bool seVe: raiz.sinTapar.includes(modelData.name)
                            compact: true; letra: 13; active: seVe; activeColor: Theme.destacado
                            text: seVe ? qsTr("%1: no se tapa").arg(modelData.name) : modelData.name
                            onClicked: raiz.dejarVer(modelData.name, !seVe)
                        }
                    }
                }
            }
            Opcion {
                texto: qsTr("Taparlas también en la grabación")
                detalle: Studio.aire.recording ? qsTr("Vale desde la próxima grabación.") : qsTr("Si no, el video guardado en esta computadora queda sin tapar.")
                puesta: raiz.cuidado.grabacion === true
                onPedida: (si) => raiz.cambiar({ grabacion: si })
            }
            Opcion {
                texto: qsTr("Buscar también caras lejanas")
                detalle: qsTr("Para un salón visto desde el fondo. Le da más trabajo a la computadora.")
                puesta: raiz.cuidado.detalle === 2
                onPedida: (si) => raiz.cambiar({ detalle: si ? 2 : 1 })
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Ayuda, pero no es infalible: se le puede escapar una cara lejana, de costado o con poca luz. Miralo acá antes de salir y no dejes de pedir los permisos. Las pantallas de la sala y los que entran por el enlace ven todo sin tapar.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
            }
        }
    }
}
