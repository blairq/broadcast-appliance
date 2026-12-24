// Un botón para sumar música a la lista del acto. Solo sonido: un video taparía la cámara.
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

RowLayout {
    id: raiz
    Layout.fillWidth: true
    spacing: 12
    GlassButton { text: qsTr("Cargar música"); active: true; onClicked: elegir.open() }
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: raiz.width > 420
        text: qsTr("El día del acto se pone desde la pantalla de trabajo, a la izquierda, sin cambiar lo que se ve.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    FileDialog {
        id: elegir
        title: qsTr("El Himno y la música del acto")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Música (*.mp3 *.wav *.m4a *.aac *.flac *.ogg *.opus)")]
        onAccepted: Studio.playlist.agregarVariosUi(selectedFiles.map(u => decodeURIComponent(u.toString().replace(/^file:\/\/(\/(?=[A-Za-z]:))?/, ""))))
    }
}
