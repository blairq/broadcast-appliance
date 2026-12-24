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
    property bool elegir: false ///< compacto, y además a quién tapar (la ventana «Salir en vivo»)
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
    readonly property bool soloChicos: cuidado.quienes === "chicos"
    readonly property var pv: Studio.personas || ({})
    readonly property var conCara: Array.from(pv.personas || []).filter(p => p.nombre !== "" && p.caras > 0)
    readonly property var marcadas: Array.from(cuidado.personas || [])
    readonly property var marcadasQueHay: conCara.filter(p => marcadas.includes(p.id))
    /// El detector no está mirando: sale todo tapado, y hay que saberlo.
    readonly property bool ciego: tapa && mala !== null
    readonly property string como: !tapa ? qsTr("Las caras se ven en la transmisión.")
        : ciego ? qsTr("No se puede mirar la imagen, así que sale todo tapado. %1").arg(ahora.motivo || "")
        : (ahora.caras > 0 ? qsTr("Tapando %n cara.", "", Math.max(0, ahora.caras - (ahora.a_la_vista || 0))) : qsTr("Prendido. Ahora no se encuentra ninguna cara."))
          + (ahora.a_la_vista > 0 ? " " + qsTr("Sin tapar: %1.").arg(ahora.a_la_vista) : "")
          + (sinTapar.length > 0 ? " " + qsTr("No se tapa: %1.").arg(sinTapar.join(", ")) : "")
          + (soloChicos ? " " + qsTr("Está en «Solo a los chicos», que a veces deja ver a uno.") : "")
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
    function marcar(id, si) { cambiar({ personas: marcadas.filter(p => p !== id).concat(si ? [id] : []) }) }
    function sumarPersona(nombre, fuente) {
        const ya = Array.from(pv.personas || []).find(p => p.nombre.toLowerCase() === nombre.trim().toLowerCase())
        const id = ya ? ya.id : pv.guardar("", nombre, "", "")
        if (id === "") return false
        pv.sumarCara(id, fuente)
        marcar(id, true)
        return true
    }
    function borrarMarcadas() {
        const ids = marcadas.slice()
        ventana.confirm({ title: qsTr("¿Borrar estas caras?"),
                             text: qsTr("Se borran de esta computadora la ficha, la foto y la cara de: %1. También dejan de reconocerse en Personas.").arg(marcadasQueHay.map(p => p.nombre).join(", ")),
                             accept: qsTr("Borrar"), reject: qsTr("Cancelar"),
                             action: () => { cambiar({ personas: [] }); ids.forEach(id => pv.borrar(id)) } })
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

    component Titulo: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
    component Nota: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    component Cartel: Rectangle {
        property alias texto: letrero.text
        Layout.fillWidth: true
        implicitHeight: letrero.implicitHeight + 18; radius: Theme.redondeo(12)
        color: Theme.warn
        Text {
            id: letrero
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            wrapMode: Text.WordWrap
            color: Theme.sobre(Theme.warn); font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
        }
    }

    component AQuien: ColumnLayout {
        Layout.fillWidth: true
        spacing: 6
        Titulo { text: qsTr("A quién tapar") }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            GlassButton { compact: true; letra: 13; active: !raiz.soloChicos; text: qsTr("A todos"); onClicked: raiz.cambiar({ quienes: "todos" }) }
            GlassButton { compact: true; letra: 13; active: raiz.soloChicos; activeColor: Theme.warn; text: qsTr("Solo a los chicos"); onClicked: raiz.cambiar({ quienes: "chicos" }) }
        }
        Cartel {
            visible: raiz.soloChicos
            texto: qsTr("No es confiable para proteger a un chico: la edad se calcula por la cara y a veces deja ver a uno. También tapa a muchos adultos. Si alguno no tiene permiso, elegí «A todos».")
        }
    }

    component Conocidas: Flow {
        visible: raiz.conCara.length > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.conCara
            GlassButton {
                required property var modelData
                readonly property bool seVe: raiz.marcadas.includes(modelData.id)
                compact: true; letra: 13; active: seVe; activeColor: Theme.destacado
                text: seVe ? qsTr("%1: no se tapa").arg(modelData.nombre) : modelData.nombre
                onClicked: raiz.marcar(modelData.id, !seVe)
            }
        }
    }

    Opcion {
        texto: qsTr("Tapar las caras en la transmisión"); detalle: raiz.como
        puesta: raiz.tapa
        onPedida: (si) => raiz.prender(si)
    }
    Cartel { visible: raiz.ciego; texto: qsTr("Afuera se ve todo tapado hasta que vuelva a mirar.") }
    Cartel { visible: raiz.tapa && !raiz.ciego && (raiz.ahora.aviso || "") !== ""; texto: qsTr("Se tapa a todos: %1").arg(raiz.ahora.aviso || "") }
    // Al configurar la transmisión se elige a quién se tapa. Sumar una cara nueva se hace en la pieza entera.
    ColumnLayout {
        visible: raiz.compacto && raiz.elegir && raiz.tapa
        Layout.fillWidth: true
        spacing: 6
        AQuien {}
        Titulo { visible: raiz.conCara.length > 0; text: qsTr("Personas que no se tapan") }
        Conocidas {}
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
            AQuien {}
            ColumnLayout {
                visible: raiz.pv.disponible === true
                Layout.fillWidth: true
                spacing: 6
                Titulo { text: qsTr("Personas que no se tapan") }
                Nota { text: qsTr("Se las deja ver cuando se las reconoce de frente, cerca y sin dudas. Si no, se tapan.") }
                Conocidas {}
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: nombre
                        width: 180
                        color: Theme.text; placeholderText: qsTr("Nombre"); placeholderTextColor: Theme.textDim
                        font { family: Theme.font; pixelSize: 14 }
                        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: nombre.activeFocus ? 2 : 0; color: Theme.text } }
                        Accessible.name: qsTr("Nombre de la persona que no se tapa")
                    }
                    ComboBox {
                        id: fuente
                        width: 200
                        font { family: Theme.font; pixelSize: 14 }
                        model: Array.from(raiz.pv.fuentes || [])
                        textRole: "etiqueta"; valueRole: "clave"
                        Accessible.name: qsTr("Cámara donde está sola")
                    }
                    GlassButton {
                        compact: true; letra: 13; text: qsTr("Tomar su cara")
                        enabled: nombre.text.trim() !== "" && fuente.currentIndex >= 0
                        onClicked: if (raiz.sumarPersona(nombre.text, fuente.currentValue)) nombre.clear()
                    }
                }
                Nota { text: qsTr("Tiene que estar sola en esa cámara. Tomala dos o tres veces, con la cara un poco girada. Las caras quedan solo en esta computadora.") }
                GlassButton {
                    visible: raiz.marcadas.length > 0
                    compact: true; letra: 13; text: qsTr("Borrar estas caras de la computadora")
                    onClicked: raiz.borrarMarcadas()
                }
            }
            ColumnLayout {
                visible: Studio.inputs.videoInputs.length > 0
                Layout.fillWidth: true
                spacing: 6
                Titulo { text: qsTr("Cámaras que no se tapan") }
                Nota { text: qsTr("Tocá solo las que nunca muestran a alguien sin permiso.") }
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
            Nota { text: qsTr("Ayuda, pero no es infalible: se le puede escapar una cara lejana, de costado o con poca luz. Miralo acá antes de salir y no dejes de pedir los permisos. Las pantallas de la sala y los que entran por el enlace ven todo sin tapar.") }
        }
    }
}
