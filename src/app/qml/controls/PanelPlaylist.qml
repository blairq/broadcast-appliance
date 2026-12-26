// La playlist de medios (T46): los clips en orden, con in/out, el que suena y
// cuánto le queda, play / siguiente / parar, auto-next, loop y «Dejarla lista para salir».
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Item {
    id: pp
    readonly property var pl: Studio.playlist
    readonly property var est: pl ? pl.estado : ({})

    FileDialog {
        id: elegir
        title: qsTr("Música y videos")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Música y videos (*.mp3 *.wav *.m4a *.aac *.flac *.ogg *.mp4 *.mov *.m4v *.mkv *.webm *.avi)"), qsTr("Todos (*)")]
        onAccepted: pp.pl.agregarVariosUi(selectedFiles.map(u => u.toString()))
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Sumar archivos…"); active: !!pp.pl && pp.pl.items.length === 0; onClicked: elegir.open() }
            GlassButton { text: pp.est.reproduciendo ? qsTr("▶ Desde el elegido") : qsTr("▶ Reproducir"); active: !pp.est.reproduciendo
                          enabled: !!pp.pl && pp.pl.items.length > 0
                          onClicked: { pp.pl.controlUi("play", lista.currentIndex) } }
            GlassButton { text: qsTr("⏭ Siguiente"); enabled: !!pp.est.reproduciendo; onClicked: pp.pl.controlUi("next") }
            GlassButton { text: qsTr("⏹ Parar"); enabled: !!pp.est.reproduciendo; onClicked: pp.pl.controlUi("stop") }
            GlassButton { text: qsTr("Dejarla lista para salir"); onClicked: pp.pl.armarUi()
                          ToolTip.visible: hovered; ToolTip.text: qsTr("La prepara sin mostrarla: sale cuando elijas su escena") }
            CheckBox { text: qsTr("Pasar solo al siguiente"); checked: !!pp.est.auto_next; onToggled: pp.pl.autoNextUi(checked) }
            CheckBox { text: qsTr("Repetir la lista"); checked: !!pp.est.loop; onToggled: pp.pl.loopUi(checked) }
        }
        // El que suena: grande y en rojo los últimos 10 s.
        RowLayout {
            visible: !!pp.est.reproduciendo
            spacing: 12
            Text { text: qsTr("Suena"); color: Theme.live; font.pixelSize: 11; font.weight: Font.Bold }
            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 15
                   text: pp.est.indice >= 0 && pp.pl.items[pp.est.indice] ? (pp.est.indice + 1) + ". " + pp.pl.items[pp.est.indice].nombre : "" }
            Text { text: "−" + Theme.mmss(pp.est.restante_s); color: Theme.colorDeEstado(pp.est.estado_restante, Theme.text)
                   font.pixelSize: 22; font.weight: Font.DemiBold; font.family: Theme.mono }
        }
        Text { visible: !pp.pl || pp.pl.items.length === 0; color: Theme.textFaint; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WordWrap
               text: qsTr("Todavía no hay música ni videos. Sumalos con «Sumar archivos…»: salen en el orden de la lista.") }
        ListView {
            id: lista
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: pp.pl ? pp.pl.items : []
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 40
                radius: Theme.redondeo(8)
                color: index === pp.est.indice && pp.est.reproduciendo ? Qt.alpha(Theme.live, 0.18)
                       : ListView.isCurrentItem ? Theme.velo(0.08) : Theme.velo(0.03)
                MouseArea { anchors.fill: parent; onClicked: lista.currentIndex = index; onDoubleClicked: pp.pl.controlUi("play", index) }
                RowLayout {
                    anchors { fill: parent; leftMargin: 10; rightMargin: 6 }
                    spacing: 8
                    Text { text: (index + 1) + "."; color: Theme.textDim; font.pixelSize: 12; Layout.preferredWidth: 26 }
                    Text { text: modelData.nombre; color: Theme.text; font.pixelSize: 13; Layout.fillWidth: true; elide: Text.ElideRight }
                    Text { text: (modelData.in_s > 0 ? qsTr("desde %1").arg(Theme.mmss(modelData.in_s)) + "  " : "") + (modelData.out_s > 0 ? qsTr("hasta %1").arg(Theme.mmss(modelData.out_s)) : "")
                           color: Theme.textFaint; font.pixelSize: 11 }
                    GlassButton { compact: true; text: "↑"; enabled: index > 0; onClicked: pp.pl.moverUi(index, index - 1) }
                    GlassButton { compact: true; text: "↓"; enabled: index < pp.pl.items.length - 1; onClicked: pp.pl.moverUi(index, index + 1) }
                    GlassButton { compact: true; text: "✕"; onClicked: pp.pl.quitarUi(index) }
                }
            }
        }
    }
}
