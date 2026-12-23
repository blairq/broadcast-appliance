// Los diálogos de una pieza que se pueden abrir sin tocar la pantalla (el asistente, con
// ui_abrir_panel y ui_ir; las capturas de los manuales). `paneles`: {nombre: el diálogo}.
// «cerrar» los cierra. Va adentro de la pieza que se ve: si está escondida, no abre nada.
import QtQuick
import BA

Item {
    id: ap
    property string pagina: "ventana"
    required property var paneles
    /// La pieza que tiene que estar a la vista para abrirlos.
    property Item pieza: null
    visible: false

    Connections {
        target: Studio
        function onAbrirPanel(pagina, panel) {
            if (pagina !== ap.pagina) return
            for (const k of Object.keys(ap.paneles)) {
                if (panel === "cerrar") ap.paneles[k].close()
                else if (panel === k && (!ap.pieza || ap.pieza.visible)) ap.paneles[k].open()
            }
        }
    }
}
