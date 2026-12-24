// Tarjeta "Fuentes": capas de la escena al aire con su visibilidad.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../controls"

// CON EL TECLADO (un clic en la tarjeta y ya):
//   ↑ ↓          elegir capa
//   Espacio      mostrarla u ocultarla
//
// Ocultar una capa es de las cosas que se piden en voz alta y con apuro —«saca
// el rotulo»— y hacerlo con el mouse es apuntarle a un interruptor de 30 px.
Item {
    id: tarjeta
    focus: true
    property int elegido: -1
    // La elegida se trae a la vista: así su fila existe y el teclado sabe cuál es (por su rol).
    onElegidoChanged: if (elegido >= 0) capas.positionViewAtIndex(elegido, ListView.Contain)

    function mover(paso) {
        const n = Studio.sources.rowCount()
        if (n === 0) return
        tarjeta.elegido = tarjeta.elegido < 0 ? 0 : Math.max(0, Math.min(n - 1, tarjeta.elegido + paso))
    }
    // Cuál es, lo dice su fila (el rol `name`); mostrarla u ocultarla lo decide el modelo.
    function alternar() {
        const fila = tarjeta.elegido >= 0 ? capas.itemAtIndex(tarjeta.elegido) : null
        if (fila) mostrar(fila.name, !fila.shown)
    }
    /// Lo que tapa una parte de la imagen («Tapado», trabajo/Tapar.qml): esconderlo la deja a la vista.
    function esTapado(nombre) { return [qsTr("Tapado"), "Tapado", "Covered"].some(n => nombre.startsWith(n)) }
    function mostrar(nombre, si) {
        const conf = Studio.conference, aire = Studio.aire
        const loVen = aire.recording || aire.transmitiendo || (!!conf && conf.maxGuests - conf.slotsFree > 0)
        if (si || !loVen || !esTapado(nombre)) { Studio.sources.setVisible(nombre, si); return }
        ApplicationWindow.window.confirm({
            title: qsTr("¿Destapar esa parte de la imagen?"),
            text: aire.recording ? qsTr("Se está grabando: lo que se destape queda en la grabación.") : qsTr("Los que están mirando lo van a ver enseguida."),
            accept: qsTr("Destapar"), reject: qsTr("Cancelar"),
            action: () => Studio.sources.setVisible(nombre, false)
        })
    }

    Keys.onPressed: (e) => {
        switch (e.key) {
            case Qt.Key_Up:    tarjeta.mover(-1); e.accepted = true; break
            case Qt.Key_Down:  tarjeta.mover(1);  e.accepted = true; break
            case Qt.Key_Home:  tarjeta.elegido = 0; e.accepted = true; break
            case Qt.Key_End:   tarjeta.elegido = Studio.sources.rowCount() - 1; e.accepted = true; break
            case Qt.Key_Space: tarjeta.alternar(); e.accepted = true; break
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6
        Text { text: Studio.currentScene; color: Theme.textFaint; font.pixelSize: 11 }
        ListView {
            id: capas
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: Studio.sources
            delegate: Rectangle {
                required property int index
                required property string name
                required property string typeName
                required property bool shown
                width: ListView.view.width
                height: 36
                radius: Theme.redondeo(10)
                color: Theme.velo(shown ? 0.07 : 0.03)
                // La elegida por el teclado se marca: mover un interruptor a
                // ciegas en una escena al aire no es una opcion.
                border.width: tarjeta.activeFocus && index === tarjeta.elegido ? 2 : 0
                border.color: Theme.accent
                RowLayout {
                    anchors { fill: parent; leftMargin: 10; rightMargin: 6 }
                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true
                        Text { text: (Studio.conference.nombresVistos[name] || name); color: shown ? Theme.text : Theme.textFaint; elide: Text.ElideRight; Layout.fillWidth: true; font.pixelSize: 12 }
                        Text { text: typeName; color: Theme.textFaint; elide: Text.ElideRight; Layout.fillWidth: true; font.pixelSize: 9 }
                    }
                    Toggle { checked: shown; onToggled: (wanted) => tarjeta.mostrar(name, wanted) }
                }
            }
        }
    }
}
