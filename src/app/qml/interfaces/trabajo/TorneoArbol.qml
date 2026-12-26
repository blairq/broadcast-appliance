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
    /// El color que sale de verdad: si el elegido no se lee sobre ese fondo, el programa usa uno parecido.
    readonly property string usado: String((d.mio.coloresDelArbol || {}).acento || "")
    readonly property bool corregido: tema === "propio" && usado !== "" && usado.toLowerCase() !== String(a.acento || "").toLowerCase()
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
            raiz.sacar(donde, 0)
        }
    }

    /// Con muchos equipos la llave va en partes: una imagen de cada una, «Copa 1.png», «Copa 2.png».
    function sacar(donde, n) {
        const partes = muestra.partes, no = () => { muestra.pasa = true; Studio.notify(qsTr("No se pudo guardar ahí. Probá en otra carpeta."), "error") }
        muestra.pasa = false
        muestra.parte = n
        const bien = muestra.grabToImage(r => {
            if (!r.saveToFile(partes > 1 ? donde.replace(/(\.png)?$/i, " " + (n + 1) + ".png") : donde)) return no()
            if (n + 1 < partes) return raiz.sacar(donde, n + 1)
            muestra.pasa = true
            Studio.notify(partes > 1 ? qsTr("Guardadas %1 imágenes. Ya las podés mandar por WhatsApp.").arg(partes) : qsTr("Imagen guardada. Ya la podés mandar por WhatsApp."), "ok")
        }, Qt.size(1920, 1080))
        if (!bien) no()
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
                Rotulo { visible: !raiz.baja; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: muestra.partes > 1 ? qsTr("Así sale en la escena «Llave»: con tantos equipos pasa sola por %1 partes. La página usa los mismos colores.").arg(muestra.partes)
                                                       : qsTr("Así sale en la escena «Llave». La página usa los mismos colores. Se actualiza sola con cada resultado.") }
                GlassButton { text: qsTr("Guardar como imagen"); onClicked: { guardar.selectedFile = guardar.currentFolder + "/" + encodeURIComponent((d.t ? d.t.nombre : "").replace(/[\/\\:*?"<>|]/g, " ").trim() || "OurMatch") + ".png"; guardar.open() } }
            }
        }

        // --- Lo que se elige ------------------------------------------------------------------
        ScrollView {
            id: panel
            Layout.preferredWidth: raiz.angosta ? raiz.width : Math.min(300, raiz.width * 0.42); Layout.fillWidth: raiz.angosta
            Layout.fillHeight: true; Layout.minimumHeight: 80
            contentWidth: availableWidth
            ColumnLayout {
                width: panel.availableWidth
                spacing: 6
                // Cada tema con su nombre: la muestra sola no dice cuál es.
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2; columnSpacing: 6; rowSpacing: 6
                    Repeater {
                        model: raiz.temas
                        delegate: Rectangle {
                            id: tapa
                            required property var modelData
                            readonly property bool elegido: raiz.tema === modelData.id
                            function elegir() { raiz.poner({ tema: modelData.id }) }
                            Layout.fillWidth: true; implicitWidth: 10; implicitHeight: 34; radius: Theme.redondeo(10)
                            color: elegido ? Theme.velo(0.08) : "transparent"; border { width: elegido || activeFocus ? 2 : 1; color: elegido || activeFocus ? Theme.text : Theme.glassBorder }
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton; Accessible.name: modelData.t; Accessible.checked: elegido
                            Accessible.onPressAction: elegir(); Keys.onReturnPressed: elegir(); Keys.onSpacePressed: elegir()
                            Rectangle {
                                id: chica
                                x: 6; anchors.verticalCenter: parent.verticalCenter; width: 32; height: 22; radius: Theme.redondeo(5)
                                color: tapa.modelData.c[0]; border { width: 1; color: Theme.glassBorder }
                                Rectangle { x: 4; y: 4; width: 24; height: 5; radius: 2; color: tapa.modelData.c[1] }
                                Rectangle { x: 18; y: 12; width: 10; height: 6; radius: 2; color: tapa.modelData.c[2] }
                            }
                            Text { anchors { left: chica.right; leftMargin: 6; right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                                   text: tapa.modelData.t; color: Theme.text; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; lineHeight: 0.9
                                   font { family: Theme.font; pixelSize: 12; weight: tapa.elegido ? Font.DemiBold : Font.Normal } }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tapa.elegir() }
                        }
                    }
                }
                RowLayout {
                    visible: raiz.tema === "propio"
                    spacing: 6
                    Opcion { text: qsTr("Fondo"); onClicked: { elegirColor.cual = "fondo"; elegirColor.selectedColor = raiz.a.fondo; elegirColor.open() } }
                    Opcion { text: qsTr("Para destacar"); onClicked: { elegirColor.cual = "acento"; elegirColor.selectedColor = raiz.a.acento; elegirColor.open() } }
                    Rectangle { visible: raiz.corregido; implicitWidth: 24; implicitHeight: 24; radius: 12; color: raiz.usado; border { width: 1; color: Theme.textDim } }
                }
                Rotulo { visible: raiz.corregido; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.warn
                         text: qsTr("Con esos dos colores no se lee. Se usa este, que es parecido.") }

                component Lista: RowLayout {
                    id: li
                    property string rotulo: ""
                    property var opciones: []
                    property var valor
                    signal elegida(var id)
                    Layout.fillWidth: true
                    spacing: 6
                    Rotulo { Layout.preferredWidth: 80; text: li.rotulo; font.pixelSize: 13; wrapMode: Text.WordWrap }
                    ComboBox {
                        Layout.fillWidth: true; implicitHeight: 34
                        model: li.opciones; textRole: "t"; valueRole: "id"
                        currentIndex: Math.max(0, li.opciones.findIndex(x => x.id === li.valor))
                        Accessible.name: li.rotulo
                        onActivated: (i) => li.elegida(li.opciones[i].id)
                    }
                }
                Lista { rotulo: qsTr("Forma"); valor: raiz.a.forma; onElegida: (v) => raiz.poner({ forma: v })
                        opciones: [{ id: "auto", t: qsTr("La que entre mejor") }, { id: "derecha", t: qsTr("De corrido") }, { id: "centro", t: qsTr("Final en el medio") }] }
                Lista { visible: d.rondas.length > 2; rotulo: qsTr("Empieza en"); valor: d.t && d.t.arbol ? d.t.arbol.desde : 0; onElegida: (v) => raiz.poner({ desde: v })
                        opciones: d.rondas.slice(0, -1).map((r, i) => ({ id: i, t: r.nombre })) }
                Lista { rotulo: qsTr("Destacar"); valor: raiz.a.resaltar || ""; opciones: raiz.destacables; onElegida: (v) => raiz.poner({ resaltar: v }) }

                component Interruptor: RowLayout {
                    id: it
                    property string que: ""
                    property alias texto: t.text
                    property bool puesto: raiz.a[que] !== false
                    signal tocado(bool v)
                    onTocado: (v) => { if (que) { const x = {}; x[que] = v; raiz.poner(x) } }
                    Layout.fillWidth: true
                    spacing: 6
                    Toggle { checked: it.puesto; Accessible.name: it.texto; onToggled: (v) => it.tocado(v) }
                    Rotulo { id: t; Layout.fillWidth: true; Layout.preferredWidth: 10; color: Theme.text; wrapMode: Text.WordWrap; font.pixelSize: 13 }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2; columnSpacing: 8; rowSpacing: 6
                    Interruptor { que: "escudos"; texto: qsTr("Escudos") }
                    Interruptor { que: "horarios"; texto: qsTr("Horarios") }
                    Interruptor { visible: !!d.t && !!d.t.tercero; que: "tercero"; texto: qsTr("Tercer puesto") }
                    Interruptor { texto: qsTr("Nombres cortos"); puesto: raiz.a.nombres === "siglas"; onTocado: (v) => raiz.poner({ nombres: v ? "siglas" : "auto" }) }
                }
                Rotulo { visible: d.equipos.length > 0 && !d.equipos.some(e => e.escudo); Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Los escudos se ponen en «Preparar», tocando el color del equipo.") }
            }
        }
    }
}
