// El título de hoy, uno solo para todas las plataformas, y la categoría de Twitch. En Twitch se cambia
// el canal en el momento; en YouTube es el título que propone «Salir en vivo» para el vivo nuevo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var tw: Studio.modulos.prendidos.twitch ? Studio.twitch : null
    readonly property bool conTwitch: !!tw && tw.loggedIn
    readonly property var canal: conTwitch ? tw.channel : ({})
    readonly property bool cambio: titulo.text.trim() !== "" && conTwitch
        && (titulo.text.trim() !== canal.title || (categoria.text.trim() !== "" && categoria.text.trim() !== canal.game_name))
    spacing: 14

    component Rotulo: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    component Campo: TextField {
        id: campo
        Layout.fillWidth: true
        implicitHeight: 46; leftPadding: 14
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 16 }
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border { width: campo.activeFocus ? 2 : 1; color: campo.activeFocus ? Theme.text : Theme.glassBorder } }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6
        Campo {
            id: titulo
            text: raiz.ventana.tituloDeHoy
            maximumLength: 140 // el de Twitch; YouTube llega a 100
            placeholderText: qsTr("Título de hoy")
            Accessible.name: placeholderText
            onEditingFinished: raiz.ventana.ponerTitulo(text.trim())
        }
        Rotulo {
            text: titulo.text.length > 100 ? qsTr("YouTube corta el título a los 100 caracteres: van %1.").arg(titulo.text.length)
                : qsTr("Se usa en los vivos que crees desde ahora. El de YouTube que ya creaste no cambia: pedíselo al asistente.")
            color: titulo.text.length > 100 ? Theme.warn : Theme.textDim
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: !!raiz.tw
        spacing: 6
        Campo {
            id: categoria
            enabled: raiz.conTwitch
            text: raiz.canal.game_name || ""
            placeholderText: raiz.conTwitch ? qsTr("Juego o categoría en Twitch") : qsTr("Conectá Twitch para elegir la categoría")
            Accessible.name: qsTr("Juego o categoría en Twitch")
            onTextEdited: buscar.restart()
        }
        Timer { id: buscar; interval: 350; onTriggered: raiz.tw.searchCategories(categoria.text) }
        Flow {
            Layout.fillWidth: true
            visible: categoria.activeFocus && encontradas.count > 0
            spacing: 6
            Repeater {
                id: encontradas
                model: raiz.conTwitch ? raiz.tw.categories : null
                delegate: GlassButton {
                    required property string name
                    compact: true
                    text: name
                    onClicked: { categoria.text = name; raiz.tw.searchCategories("") }
                }
            }
        }
        GlassButton {
            visible: raiz.conTwitch
            enabled: raiz.cambio
            active: raiz.cambio
            text: raiz.cambio ? qsTr("Cambiar en Twitch") : qsTr("Twitch está al día")
            onClicked: { raiz.ventana.ponerTitulo(titulo.text.trim()); raiz.tw.updateChannel(titulo.text.trim(), categoria.text.trim()) }
        }
        GlassButton {
            visible: !raiz.conTwitch
            text: raiz.tw && raiz.tw.loginPending ? qsTr("Esperando que aceptes en el navegador…") : qsTr("Conectar Twitch")
            onClicked: raiz.tw.configured ? Studio.cuentas.vivos.conectarCuenta("twitch", "principal") : raiz.ventana.sacar("pagina:twitch")
        }
    }
    Item { Layout.fillHeight: true }
}
