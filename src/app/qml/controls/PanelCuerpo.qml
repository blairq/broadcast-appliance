// El cuerpo deliberativo (asamblea/CuerpoViewModel): la fuente única de
// nombre, cargo, bloque y banca para los zócalos, las bancas de la fila de
// oradores y el PTZ por banca. Tabla editable, importar planilla, validar.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Popup {
    id: pop
    readonly property var cu: Studio.cuerpo
    anchors.centerIn: Overlay.overlay
    width: Math.min((Overlay.overlay ? Overlay.overlay.width : 1100) - 60, conTomas ? 1440 : 1100)
    height: Math.min((Overlay.overlay ? Overlay.overlay.height : 760) - 60, 760)
    /// La cámara, el micrófono y la prioridad de cada banca. En las versiones de una sola ventana se
    /// piden aparte: quien carga la lista no los necesita.
    property bool conTomas: !(ApplicationWindow.window && ApplicationWindow.window.pasos)
    readonly property var pendientes: cu.integrantes.filter(x => !x.validado_por)
    readonly property var columnas: [ { t: qsTr("Foto"), w: 36 }, { t: qsTr("Banca"), w: 60 }, { t: qsTr("Nombre"), w: 170, llena: true }, { t: qsTr("Cargo"), w: 140 },
        { t: qsTr("Bloque"), w: 130 }, { t: qsTr("Distrito"), w: 110 } ].concat(conTomas ? [ { t: qsTr("Cámara"), w: 110 }, { t: qsTr("Posición"), w: 110 },
        { t: qsTr("Micrófono"), w: 110 }, { t: qsTr("Prioridad"), w: 70 } ] : [], [ { t: "", w: anchoFin } ])
    readonly property int anchoFin: 238
    modal: true
    padding: 18
    background: Rectangle { color: Theme.panel; radius: Theme.redondeo(16); border.color: Theme.glassBorder }

    // La foto de un integrante (la cara de su botón en la botonera).
    property string fotoDe: ""
    FileDialog {
        id: abrirFoto
        nameFilters: [qsTr("Imágenes (*.jpg *.jpeg *.png *.webp *.heic)")]
        onAccepted: { const e = pop.cu.subirFoto(pop.fotoDe, selectedFile); Studio.notify(e !== "" ? e : qsTr("Foto cargada"), e !== "" ? "error" : "info") }
    }
    Connections {
        target: pop.cu
        function onFotoLista(id, ok, texto) { Studio.notify(texto, ok ? "info" : "error") }
    }
    FileDialog {
        id: abrirPlanilla
        nameFilters: [qsTr("Planillas (*.csv *.txt)")]
        onAccepted: Studio.notify(pop.cu.importar(selectedFile, false), "info")
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text { text: qsTr("Integrantes"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            TextField {
                Layout.fillWidth: true; Layout.minimumWidth: 190; Layout.maximumWidth: 280
                text: pop.cu.nombre
                placeholderText: qsTr("Nombre (p. ej. Asamblea 2025-2029)")
                onEditingFinished: if (text !== pop.cu.nombre) pop.cu.setNombre(text)
            }
            StatusPill {
                text: qsTr("%n integrante", "", pop.cu.integrantes.length) + " · " + qsTr("%n sin validar", "", pop.pendientes.length)
                dot: pop.pendientes.length > 0 ? Theme.warn : Theme.ok
            }
            Item { Layout.fillWidth: true }
            GlassButton { compact: true; visible: pop.pendientes.length > 1; text: qsTr("Validar todos")
                          onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Los nombres están bien?"), text: qsTr("Así salen en los rótulos, en la página y en el acta."),
                                                                        accept: qsTr("Validar todos"), reject: qsTr("Los reviso"), peligro: false,
                                                                        action: () => pop.pendientes.map(x => x.id).forEach(id => pop.cu.validar(id)) }) }
            GlassButton { compact: true; visible: !!ApplicationWindow.window && !!ApplicationWindow.window.pasos; active: pop.conTomas; text: qsTr("Cámaras y micrófonos"); onClicked: pop.conTomas = !pop.conTomas }
            GlassButton { compact: true; text: qsTr("Importar planilla…"); onClicked: abrirPlanilla.open() }
            GlassButton { compact: true; visible: pop.cu.integrantes.length === 0; text: qsTr("Planilla de ejemplo")
                          onClicked: { const r = pop.cu.plantilla(); Studio.notify(r !== "" ? qsTr("Escrita en %1").arg(r) : qsTr("No se pudo escribir"), r !== "" ? "info" : "error") } }
            GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: pop.close() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            color: Theme.textDim; font.pixelSize: 13
            text: qsTr("De acá salen los rótulos, la página y el acta. «Sin validar»: es nuevo o le cambiaron el nombre o el cargo, y falta que alguien lo revise.")
                  + (pop.conTomas ? " " + qsTr("Cámara y posición: a dónde apunta la cámara de su banca. Micrófono: el sonido de su banca.") : "")
        }
        // Encabezado
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: pop.columnas
                delegate: Text { required property var modelData; text: modelData.t; color: Theme.textDim
                                 font { pixelSize: 12; weight: Font.Bold }
                                 Layout.preferredWidth: modelData.w; Layout.fillWidth: !!modelData.llena }
            }
        }
        ListView {
            id: lista
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            ScrollBar.vertical: ScrollBar {}
            model: pop.cu.integrantes.concat([{ id: "", nuevo: true }])
            delegate: RowLayout {
                id: fila
                required property var modelData
                readonly property var ptz: modelData.preset_ptz || ({})
                readonly property var mic: modelData.microfono || ({})
                width: ListView.view.width
                spacing: 6
                function poner(campo, valor) {
                    const c = {}
                    if (fila.modelData.id) c.id = fila.modelData.id
                    c[campo] = valor
                    if (campo === "camara") c.posicion = ptz.posicion || ""
                    if (campo === "posicion") c.camara = ptz.camara || ""
                    pop.cu.guardar(c)
                }
                component Celda: TextField {
                    property string campo
                    property string valor
                    text: valor
                    font.pixelSize: 14
                    placeholderText: fila.modelData.nuevo ? (campo === "nombre" ? qsTr("+ nuevo integrante") : "") : ""
                    onEditingFinished: if (text !== valor && (fila.modelData.id || (campo === "nombre" && text !== ""))) fila.poner(campo, text)
                }
                Rectangle {
                    Layout.preferredWidth: 36; Layout.preferredHeight: 36; radius: 6; clip: true
                    color: Theme.velo(0.06)
                    visible: !fila.modelData.nuevo
                    Image { anchors.fill: parent; fillMode: Image.PreserveAspectCrop; asynchronous: true
                            source: fila.modelData.foto_url || "" }
                    Text { anchors.centerIn: parent; visible: !fila.modelData.foto_url; color: Theme.textFaint; font.pixelSize: 10
                           text: (fila.modelData.nombre || "?").split(" ").map(p => p.charAt(0)).join("").slice(0, 2).toUpperCase() }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: menuFoto.popup() }
                    Menu {
                        id: menuFoto
                        MenuItem { text: qsTr("Subir una imagen…"); onTriggered: { pop.fotoDe = fila.modelData.id; abrirFoto.open() } }
                        MenuItem { text: qsTr("Capturar con la cámara de su banca"); enabled: !!fila.ptz.camara
                                   onTriggered: { Studio.notify(qsTr("Llevando la cámara a la banca %1…").arg(fila.modelData.banca || ""), "info")
                                                  pop.cu.capturarFoto(fila.modelData.id) } }
                        MenuItem { text: qsTr("Quitar la foto"); enabled: !!fila.modelData.foto_url; onTriggered: pop.cu.borrarFoto(fila.modelData.id) }
                    }
                }
                Item { visible: !!fila.modelData.nuevo; Layout.preferredWidth: 36 }
                Celda { campo: "banca"; valor: fila.modelData.banca || ""; Layout.preferredWidth: 60 }
                Celda { campo: "nombre"; valor: fila.modelData.nombre || ""; Layout.preferredWidth: 170; Layout.fillWidth: true }
                Celda { campo: "cargo_oficial"; valor: fila.modelData.cargo_oficial || ""; Layout.preferredWidth: 140 }
                Celda { campo: "bloque"; valor: fila.modelData.bloque || ""; Layout.preferredWidth: 130 }
                Celda { campo: "distrito"; valor: fila.modelData.distrito || ""; Layout.preferredWidth: 110 }
                // La toma es de SU BANCA (cámara y posición, de listas): queda en la banca aunque cambie la persona.
                SelectorToma {
                    visible: pop.conTomas
                    enabled: !fila.modelData.nuevo && (fila.modelData.banca || "") !== ""
                    camara: fila.ptz.camara || ""
                    posicion: fila.ptz.posicion || ""
                    anchoCamara: 110; anchoPosicion: 110
                    onElegido: (c, p) => {
                        pop.cu.guardar({ id: fila.modelData.id, camara: c, posicion: p })
                    }
                    ToolTip.visible: hovered && (fila.modelData.banca || "") === ""; ToolTip.text: qsTr("Primero su banca: la toma es de la banca")
                    property bool hovered: false
                    HoverHandler { onHoveredChanged: parent.hovered = hovered }
                }
                Celda { visible: pop.conTomas; campo: "microfono"; valor: fila.mic.fuente || ""; Layout.preferredWidth: 110 }
                // Mayor = antes en una grilla de personas ordenada por prioridad (vacío = sin prioridad).
                Celda { visible: pop.conTomas; campo: "prioridad"; valor: fila.modelData.prioridad !== undefined ? String(fila.modelData.prioridad) : ""
                        Layout.preferredWidth: 70; inputMethodHints: Qt.ImhFormattedNumbersOnly }
                RowLayout {
                    Layout.preferredWidth: pop.anchoFin; Layout.maximumWidth: pop.anchoFin
                    spacing: 6
                    StatusPill {
                        visible: !fila.modelData.nuevo
                        text: fila.modelData.validado_por ? qsTr("validado") : qsTr("sin validar")
                        dot: fila.modelData.validado_por ? Theme.ok : Theme.warn
                    }
                    GlassButton { compact: true; visible: !fila.modelData.nuevo && !fila.modelData.validado_por; text: qsTr("Validar")
                                  onClicked: pop.cu.validar(fila.modelData.id) }
                    GlassButton { compact: true; visible: !fila.modelData.nuevo; text: "✕"; Accessible.name: qsTr("Sacar a %1").arg(fila.modelData.nombre || "")
                                  onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Sacar a %1 de la lista?").arg(fila.modelData.nombre || ""), text: qsTr("Se pierden su banca y su foto. El acta de las sesiones anteriores no cambia."),
                                                                                accept: qsTr("Sacar"), reject: qsTr("Cancelar"), action: () => pop.cu.borrar(fila.modelData.id) }) }
                    Item { Layout.fillWidth: true }
                }
            }
        }
    }
}
