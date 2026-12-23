// Las posiciones, por grupo, y los goleadores. Se calculan solas con los resultados cargados.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    TorneoDatos { id: d }
    readonly property string escena: qsTr("Posiciones", "escena")
    readonly property var goleadores: d.t ? Array.from(d.mio.goleadores || []).slice(0, 10) : []
    readonly property var columnas: [[qsTr("PJ", "partidos jugados"), "pj"], [qsTr("G", "ganados"), "g"], [qsTr("E", "empatados"), "e"], [qsTr("P", "perdidos"), "p"],
                                     [qsTr("GF", "goles a favor"), "gf"], [qsTr("GC", "goles en contra"), "gc"], [qsTr("Dif"), "dif"], [qsTr("Pts"), "pts"]]

    Vacio {
        visible: d.grupos.length === 0 && raiz.goleadores.length === 0
        texto: d.t ? qsTr("Este torneo se define por la llave: no tiene tabla.") : qsTr("Todavía no hay partidos. Cargá los equipos en «Preparar» y el programa arma el fixture.")
    }
    RowLayout {
        visible: d.grupos.length > 0
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: d.t ? d.t.nombre : ""; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
        GlassButton {
            visible: Array.from(Studio.escenas.nombres).includes(raiz.escena)
            active: Studio.currentScene === raiz.escena; activeColor: Theme.live
            text: active ? qsTr("La ve el público") : qsTr("Mostrar al público")
            onClicked: Studio.escenas.takeScene(raiz.escena)
        }
    }
    ScrollView {
        id: hoja
        Layout.fillWidth: true; Layout.fillHeight: true
        contentWidth: availableWidth
        ColumnLayout {
            width: hoja.availableWidth
            spacing: 18
            Repeater {
                model: d.grupos
                delegate: ColumnLayout {
                    id: grupo
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 0
                    RowLayout {
                        Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 14; Layout.bottomMargin: 6
                        spacing: 0
                        Text { Layout.fillWidth: true; text: d.grupos.length > 1 ? grupo.modelData.nombre : ""; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                        Repeater { model: raiz.columnas
                            delegate: Text { required property var modelData; Layout.preferredWidth: 46; horizontalAlignment: Text.AlignRight; text: modelData[0]; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } } }
                    }
                    Repeater {
                        model: grupo.modelData.tabla
                        delegate: Rectangle {
                            id: fila
                            required property var modelData
                            required property int index
                            readonly property var e: d.equipo(modelData.equipo) || ({ nombre: "", color: "" })
                            Layout.fillWidth: true
                            implicitHeight: 42; radius: 10
                            color: index % 2 === 0 ? Theme.panel : "transparent"
                            RowLayout {
                                anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                                spacing: 0
                                // Los que clasifican llevan su puesto en un círculo lleno: no depende solo del color.
                                Rectangle {
                                    implicitWidth: 26; implicitHeight: 26; radius: 13
                                    color: fila.modelData.clasifica ? Theme.destacado : "transparent"
                                    Text { anchors.centerIn: parent; text: fila.modelData.pos; color: fila.modelData.clasifica ? Theme.sobre(Theme.destacado) : Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                                }
                                Rectangle { Layout.leftMargin: 12; implicitWidth: 12; implicitHeight: 12; radius: 6; color: fila.e.color || "transparent"; border { width: 1; color: Theme.glassBorder } }
                                Text { Layout.fillWidth: true; Layout.leftMargin: 10; elide: Text.ElideRight; text: fila.e.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                                Repeater {
                                    model: raiz.columnas
                                    delegate: Text {
                                        required property var modelData
                                        readonly property var v: fila.modelData[modelData[1]]
                                        Layout.preferredWidth: 46; horizontalAlignment: Text.AlignRight
                                        text: modelData[1] === "dif" && v > 0 ? "+" + v : v
                                        color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: modelData[1] === "pts" ? Font.Bold : Font.Normal }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            ColumnLayout {
                visible: raiz.goleadores.length > 0
                Layout.fillWidth: true
                spacing: 6
                Text { text: qsTr("Goleadores"); color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                Repeater {
                    model: raiz.goleadores
                    delegate: RowLayout {
                        id: gol
                        required property var modelData
                        readonly property var e: d.equipo(modelData.equipo) || ({ nombre: "" })
                        Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 14
                        Text { Layout.preferredWidth: 30; text: gol.modelData.goles; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: (isNaN(Number(gol.modelData.nombre)) ? gol.modelData.nombre : qsTr("Nº %1").arg(gol.modelData.nombre)) + " · " + gol.e.nombre
                               color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                    }
                }
            }
        }
    }
}
