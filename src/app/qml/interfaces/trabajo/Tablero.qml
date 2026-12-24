// El tablero de la reunión en la imagen: el tema de ahora, los temas, quién hace qué o lo que se decidió. Se
// llena solo con lo que se carga en la reunión (gráfico «tablero-reunion»). Lo que se elige acá se guarda con la
// reunión (acción «tablero» del oficio, la misma que usa el asistente); en qué escenas va, en cada escena.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property string grafico: "tablero-reunion"
    readonly property var v: datos.privado.tablero || ({})
    readonly property bool esta: Array.from(Studio.rotulador ? Studio.rotulador.graficos || [] : []).includes(grafico)
    /// En qué escenas está puesto, y cuáles muestran a la gente.
    property var puestasEn: []
    property var deCamara: []
    property string nombre: ""
    readonly property var listas: ({ temas: datos.temas.length, tareas: (datos.d.tareas || []).filter(t => !t.hecha).length, decisiones: (datos.d.decisiones || []).length }) // sin lo reservado, que no sale

    EnCadaEscena { id: escenas; tipo: "ba_grafico"; prefijos: [qsTr("Tablero de la reunión"), "Tablero de la reunión", "Meeting board"]; onListo: raiz.releer() }
    Timer { id: releyendo; interval: 300; onTriggered: raiz.releer() }
    function releer() {
        const l = escenas.recorrer()
        if (l === null) { releyendo.restart(); return }
        const mias = l.filter(f => escenas.esMia(f))
        puestasEn = mias.map(f => f.escena)
        nombre = mias.length > 0 ? mias[0].name : ""
        // Donde hay caras. El documento, la pantalla de alguien, la espera y el cierre se leen enteros.
        deCamara = Array.from(Studio.escenas.nombres).filter(e => {
            const f = l.filter(x => x.escena === e && x.rect.width >= 0.4)
            return f.some(x => x.typeId === "ba_gst_fuente" && !escenas.esCompartida(x)) && !f.some(x => x.typeId === "ba_pdf" || escenas.esCompartida(x))
        })
    }
    onVisibleChanged: if (visible) releer()
    Component.onCompleted: releer()
    Connections { target: Studio.escenas; ignoreUnknownSignals: true; function onListaCambio() { releyendo.restart() } }

    function sumarEn(l) { escenas.poner(qsTr("Tablero de la reunión"), { grafico: grafico, ancho: 1920, alto: 1080 }, Qt.rect(0, 0, 1, 1), l, false, nombre) }
    function poner(cambios) {
        const c = Object.assign({ sinDeshacer: true }, cambios)
        if (!v.tema || v.sigue !== "no") c.tema = cambios.tema || (Theme.tema ? Theme.tema.id : "coral")
        if (!datos.hacer("tablero", c)) return
        if (puestasEn.length === 0 && (cambios.muestra || "nada") !== "nada") sumarEn(deCamara.length > 0 ? deCamara : [Studio.currentScene])
    }
    function alternar(escena) {
        if (!puestasEn.includes(escena)) { sumarEn([escena]); return }
        escenas.en(escena, () => Studio.sources.remove(nombre))
        puestasEn = puestasEn.filter(e => e !== escena)
        releyendo.restart()
    }

    component Opciones: Flow {
        id: op
        property string clave
        property var lista: []
        Layout.fillWidth: true
        visible: raiz.esta
        spacing: 6
        Repeater {
            model: op.lista
            delegate: GlassButton {
                required property var modelData
                compact: true
                enabled: !escenas.ocupado
                active: String(raiz.v[op.clave] || "") === modelData[0]
                text: modelData[1]
                onClicked: { const c = {}; c[op.clave] = modelData[0]; raiz.poner(c) }
            }
        }
    }
    component Rotulo: Text { Layout.fillWidth: true; visible: raiz.esta; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: !raiz.esta ? qsTr("Este proyecto todavía no tiene el tablero. Cerrá el programa y volvé a abrirlo.")
              : qsTr("Los que están lejos ven de qué se habla y hasta qué hora. Se llena solo con los temas y las tareas que cargás.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Rotulo { text: qsTr("Qué se ve") }
    Opciones {
        clave: "muestra"
        lista: [["nada", qsTr("Nada")], ["ahora", qsTr("El tema de ahora")], ["temas", qsTr("Los temas")], ["tareas", qsTr("Quién hace qué")], ["decisiones", qsTr("Lo decidido")]]
    }
    Text {
        visible: raiz.v.muestra === "tareas" || raiz.v.muestra === "decisiones"
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Lo ven todos, también quien está de visita, y queda en la grabación.")
        color: Theme.legible(Theme.amber); font { family: Theme.font; pixelSize: 13 }
    }
    GlassButton {
        visible: raiz.esta && (raiz.listas[raiz.v.muestra] || 0) > (raiz.v.letra === "telefono" ? 3 : raiz.v.letra === "grande" ? 4 : 5)
        compact: true; text: qsTr("Ver las que siguen")
        onClicked: raiz.poner({ tanda: (raiz.v.tanda || 0) + 1 })
    }
    Rotulo { text: qsTr("En qué escenas") }
    Flow {
        Layout.fillWidth: true
        visible: raiz.esta
        spacing: 6
        Repeater {
            model: Array.from(Studio.escenas.nombres)
            delegate: GlassButton {
                required property string modelData
                compact: true; text: modelData; enabled: !escenas.ocupado
                active: raiz.puestasEn.includes(modelData)
                Accessible.role: Accessible.CheckBox; Accessible.checked: active
                onClicked: raiz.alternar(modelData)
            }
        }
    }
    Rotulo { text: qsTr("Dónde") }
    Opciones { clave: "lugar"; lista: [["izquierda", qsTr("Izquierda")], ["derecha", qsTr("Derecha")], ["completo", qsTr("Todo el ancho")]] }
    Rotulo { text: qsTr("Letra") }
    Opciones { clave: "letra"; lista: [["chica", qsTr("Chica")], ["normal", qsTr("Normal")], ["grande", qsTr("Grande")], ["telefono", qsTr("Para teléfonos")]] }
    Rotulo { text: qsTr("Renglones, como mucho") }
    Opciones { clave: "renglones"; lista: [["4", "4"], ["6", "6"], ["10", "10"]] }
    Rotulo { text: qsTr("Tema del tablero") }
    Flow {
        Layout.fillWidth: true
        visible: raiz.esta
        spacing: 6
        GlassButton {
            compact: true; text: qsTr("El de la ventana")
            active: raiz.v.sigue !== "no"
            onClicked: raiz.poner({ sigue: "si", tema: Theme.tema ? Theme.tema.id : "coral" })
        }
        Repeater {
            model: [["coral", qsTr("Coral")], ["bosque", qsTr("Bosque")], ["ciruela", qsTr("Ciruela")], ["noche", qsTr("Noche")]]
            delegate: GlassButton {
                required property var modelData
                compact: true; text: modelData[1]
                active: raiz.v.sigue === "no" && raiz.v.tema === modelData[0]
                onClicked: raiz.poner({ sigue: "no", tema: modelData[0] })
            }
        }
    }
    Item { Layout.fillHeight: true }
}
