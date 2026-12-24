// El programa del día en una escena, y la franja «ahora y después». Los dibuja el plugin «cartelera»
// con lo que ya tiene la agenda, así que no hay nada para cargar: acá se elige dónde y con qué aspecto.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var agenda: Studio.oficio.vista.privado || ({})
    readonly property var como: agenda.pantalla || ({ tema: "", destacado: "", fondo: "", sala: "" })
    readonly property var salas: [...new Set((agenda.charlas || []).map(c => c.sala))].filter(s => s !== "")
    readonly property string escena: Studio.currentScene
    function poner(datos) { const e = Studio.oficio.hacer("pantalla", datos); if (e) Studio.notify(e, "error") }
    function sumar() { cartelera.pedir("sumar_ahora", { escena: escena, nombre: qsTr("Ahora y después, %1").arg(escena) }) }
    readonly property bool hayEscena: !!como.escena && Array.from(Studio.escenas.nombres).includes(como.escena)

    property string deCual: ""
    function elegirColor(cual) { deCual = cual.k; paleta.selectedColor = como[cual.k] || cual.e; paleta.open() }
    ColorDialog { id: paleta; onAccepted: raiz.poner({ [raiz.deCual]: String(selectedColor).slice(0, 7) }) }
    // Un evento que no la usa no la deja andando de fondo. Con programa o auspiciantes sí la usa: la agenda
    // le manda el programa, «ahora y después» y los logos, y sin ella cada uno da «no está corriendo». La
    // escena del programa puede no estar elegida acá y existir igual (la que se llama «Programa»).
    readonly property bool sobra: cartelera.corriendo && !cartelera.ocupado && !hayEscena && !como.franja
                                  && (agenda.charlas || []).length === 0 && (agenda.auspiciantes || []).length === 0
    onSobraChanged: if (sobra) Qt.callLater(() => { if (raiz.sobra) cartelera.apagar() }) // fuera del cambio: si no, vuelve a «sobra»

    PluginPropio {
        id: cartelera
        plugin: "cartelera"; nombre: qsTr("El programa en la imagen")
        onContesto: (control, texto, ok) => {
            if (!ok) Studio.notify(texto, "error")
            else if (control === "escena_programa") {
                // Con el nombre guardado, la pausa la encuentra aunque no se llame «Programa».
                raiz.poner({ escena: JSON.parse(texto || "{}").escena || qsTr("Programa") })
                Studio.notify(qsTr("Está en «Escenas» y sale sola en las pausas."), "ok")
            } else {
                raiz.poner({ franja: true })
                Studio.notify(qsTr("Sumada abajo de la escena."), "ok")
            }
        }
    }
    Vacio { visible: (raiz.agenda.charlas || []).length === 0; texto: qsTr("Cargá el programa en «Preparar» y desde acá lo ponés en una escena.") }
    Vacio { visible: cartelera.problema !== ""; texto: cartelera.problema }
    ColumnLayout {
        Layout.fillWidth: true
        visible: cartelera.disponible && (raiz.agenda.charlas || []).length > 0
        spacing: 10
        Text {
            visible: !raiz.hayEscena
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Muestra lo que viene con la hora corregida. En una pausa, dice a qué hora se vuelve, y su escena sale sola en lugar de la placa.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        }
        Text { visible: raiz.salas.length > 1; text: qsTr("De qué sala"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        Flow {
            Layout.fillWidth: true
            visible: raiz.salas.length > 1
            spacing: 6
            Repeater {
                model: [""].concat(raiz.salas)
                delegate: GlassButton { required property string modelData; compact: true; text: modelData || qsTr("La que se transmite"); active: raiz.como.sala === modelData; activeColor: Theme.destacado
                                        onClicked: raiz.poner({ sala: modelData }) }
            }
        }
        // Cómo queda, con el tema y los colores que se eligen abajo. No la pone al aire.
        Rectangle {
            id: vista
            visible: raiz.hayEscena
            Layout.fillWidth: true
            Layout.maximumWidth: 300
            Layout.preferredHeight: Math.min(width, 300) * 9 / 16
            radius: Theme.redondeo(12)
            color: Theme.cajaDeVideo
            readonly property string clave: raiz.hayEscena ? "escena:" + raiz.como.escena : ""
            Suscripcion { objetivo: Studio.frames; que: vista.clave; activa: raiz.visible && raiz.hayEscena }
            VideoItem { anchors { fill: parent; margins: 4 } source: vista.clave }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { visible: !raiz.hayEscena; text: qsTr("Crear la escena del programa"); active: enabled; enabled: !cartelera.ocupado
                          onClicked: cartelera.pedir("escena_programa", { nombre: qsTr("Programa") }) }
            GlassButton {
                text: qsTr("Sumar «ahora y después» a «%1»").arg(raiz.escena); enabled: !cartelera.ocupado && raiz.escena !== ""
                onClicked: {
                    if (!Studio.aire.transmitiendo && !Studio.aire.recording) return raiz.sumar()
                    ApplicationWindow.window.confirm({ title: qsTr("¿Sumarla a «%1»?").arg(raiz.escena), text: qsTr("Es la escena que se está viendo: la franja aparece en el acto."),
                                                       accept: qsTr("Sumarla"), reject: qsTr("Cancelar"), action: () => raiz.sumar() })
                }
            }
        }
        Text { text: qsTr("Tema"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [{ id: "", nombre: qsTr("Como la ventana") }].concat(ApplicationWindow.window && ApplicationWindow.window.temas ? ApplicationWindow.window.temas : [])
                delegate: GlassButton { required property var modelData; compact: true; text: modelData.nombre; active: raiz.como.tema === modelData.id; activeColor: Theme.destacado
                                        onClicked: raiz.poner({ tema: modelData.id }) }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [{ k: "destacado", t: qsTr("Color destacado"), e: "#ff8261" }, { k: "fondo", t: qsTr("Color de fondo"), e: "#05262c" }] // color fijo: ejemplos de cómo se escribe
                delegate: ColumnLayout {
                    id: campo
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 4
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: campo.modelData.t; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Rectangle {
                            id: muestra
                            Layout.preferredWidth: 38; Layout.preferredHeight: 38
                            radius: Theme.redondeo(10)
                            color: raiz.como[campo.modelData.k] || "transparent"
                            border { width: activeFocus ? 2 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Elegir: %1").arg(campo.modelData.t)
                            Accessible.onPressAction: raiz.elegirColor(campo.modelData)
                            Keys.onReturnPressed: raiz.elegirColor(campo.modelData)
                            Keys.onSpacePressed: raiz.elegirColor(campo.modelData)
                            Text { anchors.centerIn: parent; visible: !raiz.como[campo.modelData.k]; text: "+"; color: Theme.text; font { family: Theme.font; pixelSize: 18 } }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: raiz.elegirColor(campo.modelData) }
                        }
                        TextField {
                            Layout.fillWidth: true
                            text: raiz.como[campo.modelData.k] || ""
                            placeholderText: campo.modelData.e
                            color: Theme.text; placeholderTextColor: Theme.textDim
                            font { family: Theme.font; pixelSize: 14 }
                            Accessible.name: campo.modelData.t
                            onEditingFinished: if (text.trim() !== raiz.como[campo.modelData.k]) raiz.poner({ [campo.modelData.k]: text.trim() })
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            readonly property int van: raiz.como.cuantas || 7
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Cuántas charlas se ven"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { compact: true; text: "−"; enabled: parent.van > 2; Accessible.name: qsTr("Una menos"); onClicked: raiz.poner({ cuantas: parent.van - 1 }) }
            Text { text: parent.van; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
            GlassButton { compact: true; text: "+"; enabled: parent.van < 10; Accessible.name: qsTr("Una más"); onClicked: raiz.poner({ cuantas: parent.van + 1 }) }
        }
        GlassButton {
            readonly property int conLogo: (raiz.agenda.auspiciantes || []).filter(a => a.logo).length
            compact: true
            enabled: conLogo > 0 || active
            text: conLogo > 0 ? qsTr("Con los logos de los auspiciantes") : qsTr("Con los logos de los auspiciantes (falta cargarlos)")
            active: raiz.como.apoyo === true; activeColor: Theme.destacado
            onClicked: raiz.poner({ apoyo: !raiz.como.apoyo })
        }
    }
    Item { Layout.fillHeight: true }
}
