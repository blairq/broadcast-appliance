// El tablero de la reunión en la imagen: el tema de ahora, los temas, quién hace qué o lo que se decidió. Se
// llena solo con lo que se carga en la reunión (gráfico «tablero-reunion»); acá se elige qué muestra y cómo.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property string grafico: "tablero-reunion"
    property var puesto: null
    readonly property var v: puesto ? puesto.valores : ({})
    readonly property bool esta: Array.from(Studio.rotulador ? Studio.rotulador.graficos || [] : []).includes(grafico)
    /// Lo elegido antes de que la fuente exista: se aplica apenas aparece.
    property var pendiente: null

    function buscar() {
        puesto = Studio.rotulador ? Array.from(Studio.rotulador.fuentes).find(f => f.grafico === grafico) || null : null
        if (puesto && pendiente) { const p = pendiente; pendiente = null; poner(p) }
    }
    Component.onCompleted: buscar()
    Connections { target: Studio.rotulador; function onCambio() { raiz.buscar() } }
    EnCadaEscena { id: escenas; tipo: "ba_grafico"; prefijo: qsTr("Tablero de la reunión") }

    function poner(cambios) {
        if (!puesto) {
            pendiente = Object.assign({}, pendiente || { tema: Theme.tema ? Theme.tema.id : "coral" }, cambios)
            escenas.poner(qsTr("Tablero de la reunión"), { grafico: grafico, ancho: 1920, alto: 1080 }, Qt.rect(0, 0, 1, 1))
            return
        }
        for (const c in cambios) Studio.rotulador.fijarValor(puesto.id, c, cambios[c])
        Studio.rotulador.disparar(puesto.id, false)
        buscar()
    }

    component Opciones: Flow {
        id: op
        property string clave
        property var lista: []
        property string deFabrica
        readonly property string elegida: raiz.puesto ? String(raiz.v[clave] || deFabrica) : clave === "muestra" ? "nada" : deFabrica
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: op.lista
            delegate: GlassButton {
                required property var modelData
                compact: true
                enabled: !escenas.ocupado && (raiz.puesto || op.clave === "muestra")
                active: op.elegida === modelData[0]
                text: modelData[1]
                onClicked: { const c = {}; c[op.clave] = modelData[0]; raiz.poner(c) }
            }
        }
    }
    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: !raiz.esta ? qsTr("Este proyecto todavía no tiene el tablero. Cerrá el programa y volvé a abrirlo.")
              : qsTr("Los que están lejos ven de qué se habla y hasta qué hora. Se llena solo con los temas y las tareas que cargás.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Rotulo { text: qsTr("Qué se ve") }
    Opciones {
        clave: "muestra"; deFabrica: "ahora"; visible: raiz.esta
        lista: [["nada", qsTr("Nada")], ["ahora", qsTr("El tema de ahora")], ["temas", qsTr("Los temas")], ["tareas", qsTr("Quién hace qué")], ["decisiones", qsTr("Lo decidido")]]
    }
    Text {
        visible: raiz.v.muestra === "tareas" || raiz.v.muestra === "decisiones"
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Lo ven todos, también quien está de visita, y queda en la grabación.")
        color: Theme.legible(Theme.amber); font { family: Theme.font; pixelSize: 13 }
    }
    Rotulo { text: qsTr("Dónde") }
    Opciones { clave: "lugar"; deFabrica: "derecha"; lista: [["izquierda", qsTr("Izquierda")], ["derecha", qsTr("Derecha")], ["completo", qsTr("Todo el ancho")]] }
    Rotulo { text: qsTr("Letra") }
    Opciones { clave: "letra"; deFabrica: "normal"; lista: [["chica", qsTr("Chica")], ["normal", qsTr("Normal")], ["grande", qsTr("Grande")]] }
    Rotulo { text: qsTr("Renglones, como mucho") }
    Opciones { clave: "renglones"; deFabrica: "6"; lista: [["4", "4"], ["6", "6"], ["10", "10"]] }
    Rotulo { text: qsTr("Tema del tablero") }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        GlassButton {
            compact: true; text: qsTr("El de la ventana"); enabled: !!raiz.puesto
            active: raiz.v.sigue !== "no"
            onClicked: raiz.poner({ sigue: "si", tema: Theme.tema ? Theme.tema.id : "coral" })
        }
        Repeater {
            model: [["coral", qsTr("Coral")], ["bosque", qsTr("Bosque")], ["ciruela", qsTr("Ciruela")], ["noche", qsTr("Noche")]]
            delegate: GlassButton {
                required property var modelData
                compact: true; text: modelData[1]; enabled: !!raiz.puesto
                active: raiz.v.sigue === "no" && raiz.v.tema === modelData[0]
                onClicked: raiz.poner({ sigue: "no", tema: modelData[0] })
            }
        }
    }
    Item { Layout.fillHeight: true }
}
