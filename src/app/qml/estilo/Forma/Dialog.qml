import QtQuick
import QtQuick.Controls.Basic as Basico
import BA

Basico.Dialog {
    id: control
    // Los colores, del tema y no de la ventana: un diálogo que nace antes que su ventana no hereda su paleta.
    palette {
        window: Theme.panel; windowText: Theme.text; base: Theme.paletaBase; alternateBase: Theme.paletaAlterna; text: Theme.text
        button: Theme.paletaBoton; buttonText: Theme.text; highlight: Theme.accent; highlightedText: Theme.sobre(Theme.accent)
        mid: Theme.paletaMedio; dark: Theme.paletaOscura; light: Theme.paletaClara; midlight: Theme.paletaResaltada
        placeholderText: Theme.textFaint; toolTipBase: Theme.paletaBoton; toolTipText: Theme.text
    }
    background: Rectangle { radius: Theme.redondeo(18); color: control.palette.window; border.color: control.palette.mid }
    header: Text {
        visible: control.title !== ""
        text: control.title
        elide: Text.ElideRight
        padding: 16; bottomPadding: 4
        color: control.palette.windowText
        font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold }
    }
    footer: DialogButtonBox { visible: count > 0 }
}
