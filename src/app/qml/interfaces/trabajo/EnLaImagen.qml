// El programa del día en una escena, y la franja «ahora y después». Los dibuja el plugin «cartelera»
// con lo que ya tiene la agenda, así que no hay nada para cargar: acá se elige dónde y con qué aspecto.
import QtQuick
import QtQuick.Controls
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

    PluginPropio {
        id: cartelera
        plugin: "cartelera"
        onContesto: (control, texto, ok) => {
            if (!ok) Studio.notify(texto, "error")
            else Studio.notify(control === "escena_programa" ? qsTr("Está en «Escenas», con el nombre «Programa».") : qsTr("Sumada abajo de la escena."), "ok")
        }
    }
    Vacio { visible: (raiz.agenda.charlas || []).length === 0; texto: qsTr("Cargá el programa en «Preparar» y desde acá lo ponés en una escena.") }
    Vacio { visible: !cartelera.disponible; texto: qsTr("Esta instalación no trae la cartelera.") }
    ColumnLayout {
        Layout.fillWidth: true
        visible: cartelera.disponible && (raiz.agenda.charlas || []).length > 0
        spacing: 10
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Muestra lo que viene con la hora corregida. En una pausa, dice a qué hora se vuelve, y su escena sale sola en lugar de la placa.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Crear la escena del programa"); active: enabled; enabled: !cartelera.ocupado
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
    }
    Item { Layout.fillHeight: true }
}
