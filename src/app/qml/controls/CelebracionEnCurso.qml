// Lo que la ventana de las celebraciones hace sin que nadie lo pida. No se ve nada.
//  - Una celebración repetida de otra semana, al abrirse, toma su nombre, su fecha y vuelve al principio
//    del orden (la pide PanelCelebraciones, que la deja anotada en equipo.iglesias.repetida).
//  - La imagen y el sonido que se taparon para terminar vuelven solos cuando ya no sale ni se graba nada:
//    si no, la semana que viene arrancaría en negro (los tapa PanelCierre, celebracion.tapada).
import QtQuick
import BA

Item {
    id: ce
    visible: false
    readonly property var guion: Studio.evento.guionVm
    readonly property string abierto: guion.abierto
    readonly property bool saleAlgo: Studio.aire.transmitiendo || Studio.aire.recording || Studio.aire.reconnecting

    function estrenar() {
        const nota = String(Studio.uiValor("equipo.iglesias.repetida", ""))
        if (nota === "" || abierto === "") return
        let n = null
        try { n = JSON.parse(nota) } catch (e) { }
        if (n && n.proyecto !== Studio.configuraciones.activa) return
        // Primero se borra la nota: cambiar el nombre puede avisar otra vez que se abrió.
        Studio.uiGuardar("equipo.iglesias.repetida", "")
        if (!n) return
        guion.setNombre(n.nombre)
        if (n.fecha) guion.setFecha(n.fecha)
        if (n.inicio) guion.setInicio(n.inicio)
        guion.guardar()
        if (Studio.oficio) Studio.oficio.hacer("reiniciar", {})
        Studio.notify(qsTr("Quedó como la anterior, desde el principio. Cambiá las lecturas y los cantos en «Música»."), "ok")
    }
    function destapar() {
        if (saleAlgo || Studio.uiValor("celebracion.tapada", false) !== true) return
        Studio.uiGuardar("celebracion.tapada", false)
        Studio.salidas.ftbUi(false, 200, "bajar")
    }
    // Después de que todos se enteren de que se abrió: estrenar le cambia el nombre.
    onAbiertoChanged: Qt.callLater(estrenar)
    onSaleAlgoChanged: destapar()
    Component.onCompleted: { Qt.callLater(estrenar); destapar() }
}
