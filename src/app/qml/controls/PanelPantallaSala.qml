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

    readonly property Rutas rutas: Rutas { }
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property var sala: vista.sala || ({})
    readonly property bool enSerif: sala.tipografia === "serif"
    property string error: ""
    function poner(cambios) { if (oficio) error = String(oficio.hacer("sala", Object.assign({ sinDeshacer: true }, cambios)) || "") }

    // --- Las escenas que llevan los gráficos ----------------------------------------------------
    PantallasDeSala { id: pantallas }
    readonly property string escenaLetra: pantallas.escenas["letra-sala"] || ""
    readonly property string escenaOrden: pantallas.escenas["orden-celebracion"] || ""
    readonly property string escenaCoro: pantallas.escenas["letra-coro"] || ""

    /// El color del título, si se lee sobre ese fondo; si no, el de la letra (lo mismo que hace el oficio).
    readonly property color acento: {
        const luz = (c) => { const x = [c.r, c.g, c.b].map(v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)); return 0.2126 * x[0] + 0.7152 * x[1] + 0.0722 * x[2] }
        const f = luz(Qt.color(sala.fondo || "transparent")), a = luz(Qt.color(sala.acento || "transparent"))
        return (Math.max(f, a) + 0.05) / (Math.min(f, a) + 0.05) < 4.5 ? sala.letra || "transparent" : sala.acento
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
    /// Un texto de la sala: se guarda al salir de él.
    component Escrito: TextField {
        property string clave
        Layout.fillWidth: true
        font { family: Theme.font; pixelSize: 15 }
        Accessible.name: placeholderText
        text: ps.sala[clave] || ""
        onEditingFinished: if (text.trim() !== (ps.sala[clave] || "")) ps.poner({ [clave]: text.trim() })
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

    FileDialog {
        id: elegirImagen
        title: qsTr("La imagen de descanso")
        nameFilters: [qsTr("Imágenes") + " (*.png *.jpg *.jpeg)"]
        onAccepted: ps.poner({ imagen: ps.rutas.ruta(selectedFile) })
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
                /// El título, el renglón que viene y el crédito, que crecen con la letra.
                readonly property real chica: (ps.sala.tamano || 84) * 0.52 * esc
                // Las letras del gráfico, no las del tema: es la muestra de lo que sale en la pared.
                readonly property string familiaTitulo: "Rubik"
                readonly property string familia: ps.enSerif ? "Linux Libertine G" : familiaTitulo
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Así se ve en la sala")
                Text {
                    id: deQue
                    visible: ps.sala.titulo === true
                    x: 110 * tela.esc; y: 70 * tela.esc; width: tela.width - 2 * x
                    horizontalAlignment: tela.lado; elide: Text.ElideRight
                    text: ps.muestra.titulo; color: ps.acento
                    font { family: tela.familiaTitulo; pixelSize: Math.max(8, tela.chica) }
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
                    font { family: tela.familia; pixelSize: Math.max(9, (ps.sala.tamano || 84) * tela.esc); weight: ps.enSerif ? Font.Normal : Font.Medium }
                }
                Text {
                    visible: ps.sala.sigue === true
                    x: 110 * tela.esc; y: tela.height - 70 * tela.esc - height; width: tela.width - 2 * x
                    horizontalAlignment: tela.lado; elide: Text.ElideRight
                    text: ps.muestra.sigue; color: ps.sala.letra || "transparent"; opacity: 0.75
                    font { family: tela.familiaTitulo; pixelSize: Math.max(8, tela.chica) }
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
                    readonly property bool conCoro: ps.escenaCoro !== "" && titulo === ps.escenaCoro
                    // La principal es donde se trabaja: taparla dejaría a la persona sin los botones.
                    visible: !principal && ps.escenaLetra !== ""
                    Layout.fillWidth: true
                    implicitHeight: filas.implicitHeight + 24; radius: Theme.redondeo(12)
                    color: conLetra || conOrden || conCoro ? Theme.tenida(Theme.accent, 0.16) : Theme.velo(0.05)
                    ColumnLayout {
                        id: filas
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 8
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: monitor.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Rotulo { text: monitor.titulo !== "" ? qsTr("Muestra: %1").arg(monitor.titulo) : qsTr("No muestra nada del programa") }
                        Flow {
                            Layout.fillWidth: true; spacing: 8
                            GlassButton { text: qsTr("La letra"); active: monitor.conLetra; onClicked: pantallas.mostrarEn(monitor.monitorId, "letra-sala") }
                            GlassButton { visible: ps.escenaOrden !== ""; text: qsTr("El orden de hoy"); active: monitor.conOrden; onClicked: pantallas.mostrarEn(monitor.monitorId, "orden-celebracion") }
                            GlassButton { visible: ps.escenaCoro !== ""; text: qsTr("Para el coro"); active: monitor.conCoro; onClicked: pantallas.mostrarEn(monitor.monitorId, "letra-coro") }
                            GlassButton { visible: monitor.titulo !== ""; text: qsTr("Sacarla"); onClicked: pantallas.sacarDe(monitor.monitorId) }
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
            RowLayout {
                visible: ps.escenaLetra !== "" && ps.escenaCoro === ""
                Layout.fillWidth: true; spacing: 10
                Rotulo { text: qsTr("Quienes cantan pueden ver en su propio monitor la estrofa de ahora, la que viene entera y la hora.") }
                GlassButton { text: qsTr("Sumar la del coro"); onClicked: Studio.escenas.crearConGrafico(qsTr("Para el coro"), "letra-coro") }
            }

            Subtitulo { text: qsTr("Cuando no se canta") }
            Rotulo { text: qsTr("Un cartel corto, para ponerlo desde la pantalla de trabajo") }
            Escrito { clave: "cartel"; placeholderText: qsTr("Apaguen los celulares, por favor") }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Rotulo { text: ps.sala.imagen ? qsTr("De fondo queda tu imagen: %1").arg(String(ps.sala.imagen).split(/[\\/]/).pop()) : qsTr("Queda el fondo liso. También puede quedar una imagen: el nombre o el escudo de la comunidad.") }
                GlassButton { text: ps.sala.imagen ? qsTr("Cambiarla") : qsTr("Elegir una imagen"); onClicked: elegirImagen.open() }
                GlassButton { visible: !!ps.sala.imagen; text: qsTr("Quitarla"); onClicked: ps.poner({ imagen: "" }) }
            }
            Subtitulo { text: qsTr("De quién es cada canto") }
            Llave { clave: "credito"; texto: qsTr("El autor y la licencia, en la primera estrofa"); ayuda: qsTr("Algunas licencias lo piden en lo que se proyecta.") }
            Escrito { visible: ps.sala.credito === true; clave: "licencia"; placeholderText: qsTr("El número de licencia de la comunidad") }
        }

        // --- Cómo se ve ---------------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
            spacing: 10
            Text {
                Layout.fillWidth: true; visible: ps.error !== ""; wrapMode: Text.WordWrap
                text: ps.error; color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
            }
            Llave {
                clave: "transmision"; texto: qsTr("La letra también sale en la transmisión")
                ayuda: qsTr("Mostrar una letra en la sala y transmitirla son dos permisos distintos. Apagado, ninguna sale. Para que una sola se vea nada más que en la sala, marcala en ese canto, en «Música».")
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
            Rotulo { text: qsTr("Tamaño de la letra: %1. Si un renglón no entra, se achica solo. «El orden de hoy» crece igual.").arg(tamano.value) }
            Slider {
                id: tamano
                Layout.fillWidth: true
                background: Rectangle {
                    x: tamano.leftPadding; y: tamano.topPadding + (tamano.availableHeight - height) / 2
                    implicitWidth: 200; implicitHeight: 6; width: tamano.availableWidth; height: 6; radius: 3
                    color: Theme.velo(0.25)
                    Rectangle { width: tamano.visualPosition * parent.width; height: 6; radius: 3; color: Theme.accent }
                }
                from: 48; to: 140; stepSize: 4; snapMode: Slider.SnapAlways
                handle: Rectangle {
                    x: tamano.leftPadding + tamano.visualPosition * (tamano.availableWidth - width)
                    y: tamano.topPadding + (tamano.availableHeight - height) / 2
                    implicitWidth: 24; implicitHeight: 24; radius: 12
                    color: Theme.accent
                    border { width: 2; color: tamano.activeFocus ? Theme.text : Theme.panel }
                }
                value: ps.sala.tamano || 84
                Accessible.name: qsTr("Tamaño de la letra")
                // Al soltar: cada cambio se guarda.
                onPressedChanged: if (!pressed && value !== ps.sala.tamano) ps.poner({ tamano: value })
                Keys.onReleased: if (value !== ps.sala.tamano) ps.poner({ tamano: value })
            }
            Opciones { clave: "tipografia"; titulo: qsTr("Tipo de letra"); valores: [["sans", qsTr("Simple")], ["serif", qsTr("De libro")]] }
            Opciones { clave: "alineacion"; titulo: qsTr("Cómo se acomoda"); valores: [["centro", qsTr("Al centro")], ["izquierda", qsTr("A la izquierda")]] }
            Opciones { clave: "lugar"; titulo: qsTr("A qué altura"); valores: [["centro", qsTr("En el medio")], ["abajo", qsTr("Abajo")]] }
            Llave { clave: "titulo"; texto: qsTr("El nombre del canto o de la lectura, arriba") }
            Llave { clave: "sigue"; texto: qsTr("El renglón que viene, abajo"); ayuda: qsTr("Ayuda a quien no conoce el canto.") }
            Llave { clave: "mayusculas"; texto: qsTr("Todo en mayúsculas") }
        }
    }
}
