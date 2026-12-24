// Cómo se ve el árbol de resultados para el público: sus colores, su forma, desde qué ronda y qué se destaca.
// Se elige una vez y vale para la escena, la página y la imagen que se manda por mensaje. La muestra es el
// mismo dibujo que sale al aire, con el torneo cargado.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Item {
    id: raiz
    TorneoDatos { id: d }
    readonly property var a: d.arbol
    readonly property bool angosta: width < 520
    readonly property bool baja: height < 300
    readonly property string tema: a.tema || ""
    function poner(datos) { return d.pedir("arbol", datos) }
    /// El color de cada muestra: el fondo, la franja y el campeón de ese tema.
    readonly property var temas: [
        { id: "", t: qsTr("El de la ventana"), c: Theme.c ? [String(Theme.c.fondo), String(Theme.c.principal), String(Theme.c.acento)] : [String(Theme.bg), String(Theme.panel), String(Theme.accent)] },
        { id: "cancha", t: qsTr("Cancha"), c: ["#ffffff", "#137a3e", "#ffe14a"] }, // color fijo: la muestra de ese tema
        { id: "ladrillo", t: qsTr("Polvo de ladrillo"), c: ["#fffcfa", "#b5502a", "#ffd84d"] }, // color fijo: la muestra de ese tema
        { id: "azul", t: qsTr("Cancha azul"), c: ["#fbfdff", "#0f62a8", "#ffd23f"] }, // color fijo: la muestra de ese tema
        { id: "estadio", t: qsTr("Estadio de noche"), c: ["#0a1410", "#14402b", "#c8f542"] }, // color fijo: la muestra de ese tema
        { id: "noche", t: qsTr("Noche"), c: ["#0a1a3a", "#2563eb", "#facc15"] }, // color fijo: la muestra de ese tema
        { id: "pizarra", t: qsTr("Pizarra"), c: ["#16181d", "#3a3f4b", "#ff8a3d"] }, // color fijo: la muestra de ese tema
        { id: "propio", t: qsTr("Los del club"), c: [a.fondo || "transparent", a.acento || "transparent", a.acento || "transparent"] }
    ]
    readonly property var destacables: [{ id: "", t: qsTr("Nada") }]
        .concat(d.equipos.map(e => ({ id: e.id, t: qsTr("El camino de %1").arg(e.nombre) })))
        .concat(d.partidos.filter(p => !p.puedeEmpatar && p.local && p.visitante).map(p => ({ id: p.id, t: p.donde + ": " + d.corto(p, "local") + " - " + d.corto(p, "visitante") })))

    component Rotulo: Text { color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    component Opcion: GlassButton { compact: true; activeColor: Theme.destacado }

    ColorDialog {
        id: elegirColor
        property string cual: "fondo"
        title: cual === "fondo" ? qsTr("El color del fondo") : qsTr("El color para destacar")
        onAccepted: { const x = { tema: "propio" }; x[cual] = String(selectedColor).slice(-6).padStart(7, "#"); raiz.poner(x) }
    }
    FileDialog {
        id: guardar
        title: qsTr("Guardar la imagen de la llave")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: [qsTr("Imagen (*.png)")]
        onAccepted: {
            const donde = decodeURIComponent(String(selectedFile)).replace(/^file:\/\/\/(?=[A-Za-z]:)/, "").replace(/^file:\/\//, "")
            const bien = muestra.grabToImage(r => r.saveToFile(donde) ? Studio.notify(qsTr("Imagen guardada. Ya la podés mandar por WhatsApp."), "ok")
                                                                      : Studio.notify(qsTr("No se pudo guardar ahí. Probá en otra carpeta."), "error"), Qt.size(1920, 1080))
            if (!bien) Studio.notify(qsTr("No se pudo guardar ahí. Probá en otra carpeta."), "error")
        }
    }

    GridLayout {
        anchors.fill: parent
        columns: raiz.angosta ? 1 : 2
        columnSpacing: 16; rowSpacing: 10

        // --- La muestra ---------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.alignment: Qt.AlignTop
            spacing: 10
            Item {
                id: marco
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.minimumHeight: 80; Layout.maximumHeight: width * 9 / 16
                readonly property real escala: Math.min(width / 1920, height / 1080)
                clip: true
                ArbolDeResultados {
                    id: muestra
                    x: (marco.width - 1920 * marco.escala) / 2
                    scale: marco.escala; transformOrigin: Item.TopLeft
                    readonly property var valores: d.dibujo
                    function pintar() { for (const k in valores || {}) if (muestra[k] !== undefined && muestra[k] !== valores[k]) muestra[k] = valores[k] }
                    onValoresChanged: pintar()
                    Component.onCompleted: pintar()
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { visible: raiz.baja; Layout.fillWidth: true }
                Rotulo { visible: !raiz.baja; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Así sale en la escena «Llave» y en la página. Se actualiza sola con cada resultado.") }
                GlassButton { text: qsTr("Guardar como imagen"); onClicked: { guardar.selectedFile = guardar.currentFolder + "/" + encodeURIComponent((d.t ? d.t.nombre : "").replace(/[\/\\:*?"<>|]/g, " ").trim() || "OurMatch") + ".png"; guardar.open() } }
            }
        }

        // --- Lo que se elige ------------------------------------------------------------------
        ScrollView {
            id: panel
            Layout.preferredWidth: raiz.angosta ? raiz.width : Math.min(288, raiz.width * 0.4); Layout.fillWidth: raiz.angosta
            Layout.fillHeight: true; Layout.minimumHeight: 80
            contentWidth: availableWidth
            ColumnLayout {
                width: panel.availableWidth
                spacing: 8
                Rotulo { text: qsTr("Colores") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: raiz.temas
                        delegate: Rectangle {
                            id: tapa
                            required property var modelData
                            readonly property bool elegido: raiz.tema === modelData.id
                            function elegir() { raiz.poner({ tema: modelData.id }) }
                            width: 60; height: 40; radius: Theme.redondeo(10)
                            color: modelData.c[0]; border { width: elegido || activeFocus ? 3 : 1; color: elegido || activeFocus ? Theme.text : Theme.glassBorder }
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton; Accessible.name: modelData.t; Accessible.checked: elegido
                            Accessible.onPressAction: elegir(); Keys.onReturnPressed: elegir(); Keys.onSpacePressed: elegir()
                            Rectangle { x: 6; y: 6; width: parent.width - 12; height: 10; radius: Theme.redondeo(3); color: tapa.modelData.c[1] }
                            Rectangle { x: parent.width - 22; y: 22; width: 16; height: 11; radius: Theme.redondeo(3); color: tapa.modelData.c[2] }
                            MouseArea { id: sobre; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: tapa.elegir() }
                            ToolTip.visible: sobre.containsMouse; ToolTip.text: modelData.t
                        }
                    }
                }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: (raiz.temas.find(t => t.id === raiz.tema) || raiz.temas[0]).t; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                RowLayout {
                    visible: raiz.tema === "propio"
                    spacing: 8
                    Opcion { text: qsTr("Fondo"); onClicked: { elegirColor.cual = "fondo"; elegirColor.selectedColor = raiz.a.fondo; elegirColor.open() } }
                    Opcion { text: qsTr("Para destacar"); onClicked: { elegirColor.cual = "acento"; elegirColor.selectedColor = raiz.a.acento; elegirColor.open() } }
                }

                Rotulo { Layout.topMargin: 6; text: qsTr("Forma") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [{ id: "auto", t: qsTr("La que entre mejor") }, { id: "derecha", t: qsTr("De corrido") }, { id: "centro", t: qsTr("Final en el medio") }]
                        delegate: Opcion { required property var modelData; text: modelData.t; active: raiz.a.forma === modelData.id; onClicked: raiz.poner({ forma: modelData.id }) }
                    }
                }

                Rotulo { visible: d.rondas.length > 2; Layout.topMargin: 6; text: qsTr("Empieza en") }
                Flow {
                    visible: d.rondas.length > 2
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: d.rondas.length - 1
                        delegate: Opcion { required property int index; text: (d.rondas[index] || {}).nombre || ""; active: (d.t.arbol || {}).desde === index; onClicked: raiz.poner({ desde: index }) }
                    }
                }

                Rotulo { Layout.topMargin: 6; text: qsTr("Destacar") }
                ComboBox {
                    Layout.fillWidth: true
                    model: raiz.destacables; textRole: "t"; valueRole: "id"
                    currentIndex: Math.max(0, raiz.destacables.findIndex(x => x.id === (raiz.a.resaltar || "")))
                    Accessible.name: qsTr("Qué se destaca en la llave")
                    onActivated: (i) => raiz.poner({ resaltar: raiz.destacables[i].id })
                }

                component Interruptor: RowLayout {
                    id: it
                    property string que: ""
                    property alias texto: t.text
                    Layout.fillWidth: true; Layout.topMargin: 2
                    Rotulo { id: t; Layout.fillWidth: true; color: Theme.text }
                    Toggle { checked: raiz.a[it.que] !== false; Accessible.name: it.texto; onToggled: (v) => { const x = {}; x[it.que] = v; raiz.poner(x) } }
                }
                Interruptor { Layout.topMargin: 8; que: "escudos"; texto: qsTr("Escudos") }
                Interruptor { que: "horarios"; texto: qsTr("Horarios") }
                Interruptor { visible: !!d.t && !!d.t.tercero; que: "tercero"; texto: qsTr("Tercer puesto") }
                Rotulo { visible: d.equipos.length > 0 && !d.equipos.some(e => e.escudo); Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Los escudos se ponen en «Preparar», tocando el color del equipo.") }
            }
        }
    }
}
