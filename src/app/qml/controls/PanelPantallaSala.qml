// La letra en la sala: en qué proyector o tele sale y cómo se ve. Son los gráficos letra-sala y
// orden-celebracion, que llena el cancionero (oficio/Cancionero, acción «sala») con lo mismo que va a la
// transmisión y a la página: nada se carga dos veces.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Flickable {
    id: ps
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property var sala: vista.sala || ({})
    readonly property bool enSerif: sala.tipografia === "serif"
    property string error: ""
    function poner(cambios) { if (oficio) error = String(oficio.hacer("sala", cambios) || "") }

    // --- Las escenas que llevan los gráficos ----------------------------------------------------
    /// {grafico: nombre de la escena}
    property var escenas: ({})
    readonly property string escenaLetra: escenas["letra-sala"] || ""
    readonly property string escenaOrden: escenas["orden-celebracion"] || ""
    function buscar() {
        const e = {}
        for (const f of Array.from(Studio.rotulador.fuentes || []))
            if ((f.grafico === "letra-sala" || f.grafico === "orden-celebracion") && !e[f.grafico]) e[f.grafico] = f.escena
        escenas = e
    }
    Connections { target: Studio.rotulador; function onCambio() { ps.buscar() } }
    Component.onCompleted: buscar()
    function mostrarEn(monitor, escena) {
        const cosa = Studio.catalogo.item("escena:" + escena)
        Studio.pantallasConectadas.asignar(monitor, [cosa.itemId || "escena:" + escena], true)
    }

    // --- La muestra: lo que se ve ahora, o el comienzo de lo de hoy --------------------------------
    readonly property var muestra: {
        const orden = vista.orden || [], a = vista.actual
        const de = (it, i) => ({ titulo: [it.titulo, it.cita].filter(x => !!x).join(" · "), texto: it.partes[i].texto,
                                 sigue: it.partes[i + 1] ? it.partes[i + 1].texto.split("\n")[0] : "" })
        const it = a ? orden.find(x => x.id === a.item) : null, i = it ? it.partes.findIndex(p => p.id === a.parte) : -1
        if (i >= 0) return de(it, i)
        const uno = orden.find(x => (x.partes || []).length > 0)
        return uno ? de(uno, 0) : { titulo: qsTr("El nombre del canto"), texto: qsTr("Acá va la letra,\nun renglón por verso,\npara cantar todos"), sigue: qsTr("El renglón que viene") }
    }

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 13 } }
    component Subtitulo: Text { Layout.fillWidth: true; Layout.topMargin: 6; color: Theme.text; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
    /// Una elección entre pocas: [[valor, nombre], …].
    component Opciones: ColumnLayout {
        id: op
        property string clave
        property string titulo
        property var valores: []
        Layout.fillWidth: true; spacing: 4
        Rotulo { text: op.titulo }
        Flow {
            Layout.fillWidth: true; spacing: 8
            Repeater {
                model: op.valores
                GlassButton {
                    required property var modelData
                    text: modelData[1]; active: ps.sala[op.clave] === modelData[0]
                    Accessible.name: op.titulo + ": " + text
                    onClicked: ps.poner({ [op.clave]: modelData[0] })
                }
            }
        }
    }
    component Llave: RowLayout {
        id: ll
        property string clave
        property string texto
        property string ayuda
        Layout.fillWidth: true; spacing: 12
        ColumnLayout {
            Layout.fillWidth: true; spacing: 0
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: ll.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
            Rotulo { visible: text !== ""; text: ll.ayuda }
        }
        Toggle { checked: ps.sala[ll.clave] === true; Accessible.name: ll.texto; onToggled: (si) => ps.poner({ [ll.clave]: si }) }
    }

    ColorDialog {
        id: paleta
        property string clave: "fondo"
        onAccepted: ps.poner({ [clave]: selectedColor.toString().slice(0, 7), tema: "propio" })
    }

    RowLayout {
        id: hoja
        x: 14; y: 14
        width: ps.width - 28
        spacing: 24

        // --- Dónde se ve ------------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
            spacing: 10

            Rectangle {
                id: tela
                Layout.fillWidth: true
                implicitHeight: width * 9 / 16
                radius: Theme.redondeo(8)
                clip: true
                color: ps.sala.fondo || "transparent"
                border { width: 1; color: Theme.velo(0.18) }
                readonly property real esc: width / 1920
                readonly property int lado: ps.sala.alineacion === "izquierda" ? Text.AlignLeft : Text.AlignHCenter
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Así se ve en la sala")
                Text {
                    id: deQue
                    visible: ps.sala.titulo === true
                    x: 110 * tela.esc; y: 70 * tela.esc; width: tela.width - 2 * x
                    horizontalAlignment: tela.lado; elide: Text.ElideRight
                    text: ps.muestra.titulo; color: ps.sala.acento || "transparent"
                    font { family: Theme.font; pixelSize: Math.max(8, 40 * tela.esc) }
                }
                Text {
                    x: 110 * tela.esc; y: 150 * tela.esc
                    width: tela.width - 2 * x; height: tela.height - y - 170 * tela.esc
                    horizontalAlignment: tela.lado
                    verticalAlignment: ps.sala.lugar === "abajo" ? Text.AlignBottom : Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    fontSizeMode: Text.Fit; minimumPixelSize: 8
                    text: ps.sala.mayusculas ? ps.muestra.texto.toUpperCase() : ps.muestra.texto
                    color: ps.sala.letra || "transparent"
                    font { family: ps.enSerif ? "Linux Libertine G" : Theme.font; pixelSize: Math.max(9, (ps.sala.tamano || 84) * tela.esc); weight: ps.enSerif ? Font.Normal : Font.Medium }
                }
                Text {
                    visible: ps.sala.sigue === true
                    x: 110 * tela.esc; y: tela.height - 120 * tela.esc; width: tela.width - 2 * x
                    horizontalAlignment: tela.lado; elide: Text.ElideRight
                    text: ps.muestra.sigue; color: ps.sala.letra || "transparent"; opacity: 0.6
                    font { family: Theme.font; pixelSize: Math.max(8, 40 * tela.esc) }
                }
            }
            Rotulo { text: qsTr("Cuando no se canta queda el fondo quieto, también en un silencio.") }

            Subtitulo { text: qsTr("En qué pantalla") }
            RowLayout {
                visible: ps.escenaLetra === ""
                Layout.fillWidth: true; spacing: 10
                Rotulo { text: qsTr("Esta celebración todavía no tiene una pantalla para la sala.") }
                GlassButton { text: qsTr("Agregarla"); active: true; onClicked: Studio.escenas.crearConGrafico(qsTr("Para la sala"), "letra-sala") }
            }
            Rotulo {
                visible: ps.escenaLetra !== "" && otras.count < 2
                text: qsTr("Conectá el proyector o la tele con su cable y poné la computadora en «Extender», no en «Duplicar». Aparece acá solo.")
            }
            Repeater {
                id: otras
                model: Studio.pantallasConectadas.presentes
                delegate: Rectangle {
                    id: monitor
                    required property string monitorId
                    required property string nombre
                    required property string titulo
                    required property bool principal
                    readonly property bool conLetra: ps.escenaLetra !== "" && titulo === ps.escenaLetra
                    readonly property bool conOrden: ps.escenaOrden !== "" && titulo === ps.escenaOrden
                    // La principal es donde se trabaja: taparla dejaría a la persona sin los botones.
                    visible: !principal && ps.escenaLetra !== ""
                    Layout.fillWidth: true
                    implicitHeight: filas.implicitHeight + 24; radius: Theme.redondeo(12)
                    color: conLetra || conOrden ? Theme.tenida(Theme.accent, 0.16) : Theme.velo(0.05)
                    ColumnLayout {
                        id: filas
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 8
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: monitor.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Rotulo { text: monitor.titulo !== "" ? qsTr("Muestra: %1").arg(monitor.titulo) : qsTr("No muestra nada del programa") }
                        Flow {
                            Layout.fillWidth: true; spacing: 8
                            GlassButton { text: qsTr("La letra"); active: monitor.conLetra; onClicked: ps.mostrarEn(monitor.monitorId, ps.escenaLetra) }
                            GlassButton { visible: ps.escenaOrden !== ""; text: qsTr("El orden de hoy"); active: monitor.conOrden; onClicked: ps.mostrarEn(monitor.monitorId, ps.escenaOrden) }
                            GlassButton { visible: monitor.titulo !== ""; text: qsTr("Sacarla"); onClicked: Studio.pantallasConectadas.quitar(monitor.monitorId) }
                        }
                    }
                }
            }
            RowLayout {
                visible: ps.escenaLetra !== "" && ps.escenaOrden === ""
                Layout.fillWidth: true; spacing: 10
                Rotulo { text: qsTr("Mientras esperan se puede mostrar qué se va a cantar y a leer, y por dónde van.") }
                GlassButton { text: qsTr("Sumar el orden de hoy"); onClicked: Studio.escenas.crearConGrafico(qsTr("El orden de hoy"), "orden-celebracion") }
            }
        }

        // --- Cómo se ve ---------------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
            spacing: 10
            Text {
                Layout.fillWidth: true; visible: ps.error !== ""; wrapMode: Text.WordWrap
                text: ps.error; color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
            }
            Opciones {
                clave: "tema"; titulo: qsTr("Colores")
                valores: [["programa", qsTr("Como el programa")], ["oscuro", qsTr("Blanco sobre negro")], ["claro", qsTr("Negro sobre blanco")], ["propio", qsTr("Los elijo yo")]]
            }
            Flow {
                visible: ps.sala.tema === "propio"
                Layout.fillWidth: true; spacing: 16
                Repeater {
                    model: [["fondo", qsTr("Fondo")], ["letra", qsTr("Letra")], ["acento", qsTr("Título")]]
                    Row {
                        id: color
                        required property var modelData
                        spacing: 8
                        Rectangle {
                            width: 36; height: 36; radius: Theme.redondeo(8)
                            color: ps.sala[color.modelData[0]] || "transparent"
                            border { width: activeFocus ? 3 : 1; color: activeFocus ? Theme.text : Theme.velo(0.3) }
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Color: %1").arg(color.modelData[1])
                            Accessible.onPressAction: elegir()
                            Keys.onSpacePressed: elegir()
                            function elegir() { paleta.clave = color.modelData[0]; paleta.selectedColor = ps.sala[paleta.clave]; paleta.open() }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.elegir() }
                        }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: color.modelData[1]; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                    }
                }
            }
            Rotulo { text: qsTr("Tamaño de la letra. Si un renglón no entra, se achica solo.") }
            Slider {
                Layout.fillWidth: true
                from: 48; to: 140; stepSize: 4; snapMode: Slider.SnapAlways
                value: ps.sala.tamano || 84
                Accessible.name: qsTr("Tamaño de la letra")
                // Al soltar: cada cambio se guarda y se puede deshacer.
                onPressedChanged: if (!pressed && value !== ps.sala.tamano) ps.poner({ tamano: value })
                Keys.onReleased: if (value !== ps.sala.tamano) ps.poner({ tamano: value })
            }
            Opciones { clave: "tipografia"; titulo: qsTr("Tipo de letra"); valores: [["sans", qsTr("Simple")], ["serif", qsTr("De libro")]] }
            Opciones { clave: "alineacion"; titulo: qsTr("Cómo se acomoda"); valores: [["centro", qsTr("Al centro")], ["izquierda", qsTr("A la izquierda")]] }
            Opciones { clave: "lugar"; titulo: qsTr("A qué altura"); valores: [["centro", qsTr("En el medio")], ["abajo", qsTr("Abajo")]] }
            Llave { clave: "titulo"; texto: qsTr("El nombre del canto o de la lectura, arriba") }
            Llave { clave: "sigue"; texto: qsTr("El renglón que viene, abajo"); ayuda: qsTr("Ayuda a quien no conoce el canto.") }
            Llave { clave: "mayusculas"; texto: qsTr("Todo en mayúsculas") }
            Llave {
                clave: "transmision"; texto: qsTr("La letra también sale en la transmisión")
                ayuda: qsTr("Mostrar una letra en la sala y transmitirla son dos permisos distintos. Apagado, se ve solo acá.")
            }
        }
    }
}
