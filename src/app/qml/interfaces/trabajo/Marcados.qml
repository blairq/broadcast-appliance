// Los momentos marcados mientras se transmite y, cuando se deja de grabar, los recortes verticales.
// Cada uno se puede nombrar en el momento o después; lo que se corta lo hace el plugin «recortes».
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var momentos: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.momentos : []
    readonly property string capitulos: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.capitulos : ""
    /// Las horas en que el vivo se cortó y volvió solo: los minutos pueden no coincidir con el video.
    readonly property var cortes: Studio.oficio && Studio.oficio.vista.privado ? Array.from(Studio.oficio.vista.privado.vivoCortes || []) : []
    function hora(ms) { return ms > 0 ? Qt.formatTime(new Date(ms), "HH:mm") : "" }
    /// Lo tapado que no cae en ningún momento: nada más lo avisa, y quien edita la grabación entera lo encuentra ahí.
    readonly property var tapados: Studio.oficio && Studio.oficio.vista.privado ? Array.from(Studio.oficio.vista.privado.tapados || []).filter(t => t.suelto) : []
    // En el paso «Terminar» hay lugar para acomodar cada recorte; al costado de la imagen, no.
    readonly property bool ancha: width > 460
    readonly property bool angosta: width < 200
    /// Con algo saliendo no se mira nada: el sonido se metería en el programa.
    readonly property bool sePuedeVer: ventana.hayRecortes && !Studio.aire.recording && !Studio.aire.transmitiendo
    function ver(id) {
        if (!sePuedeVer) { ventana.toast(qsTr("Vas a poder mirarlo cuando termines de grabar."), "info"); return }
        visor.active = true
        visor.item.abrir(id)
    }
    Loader { id: visor; active: false; visible: false; sourceComponent: Component { VerMomento { ventana: raiz.ventana } } }
    dato: momentos.length > 0 ? String(momentos.length) : ""

    Vacio {
        visible: raiz.momentos.length === 0
        texto: qsTr("Marcá lo que valga la pena y al terminar tenés un recorte vertical de cada uno.")
        accion: qsTr("Marcar momento")
        onPedido: raiz.ventana.marcar("")
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.momentos.length === 0 && raiz.ventana.teclaMarcar !== ""
        wrapMode: Text.WordWrap
        text: qsTr("Con el juego adelante: %1").arg(raiz.ventana.teclaMarcar)
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { visible: raiz.momentos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: raiz.momentos.length > 0
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        // La cantidad, no la lista: al cambiar un nombre no se pierde el cursor.
        model: raiz.momentos.length
        onCountChanged: positionViewAtEnd()
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        delegate: RowLayout {
            id: fila
            required property int index
            readonly property var m: raiz.momentos[index] || ({})
            width: ListView.view.width
            spacing: 8
            Text {
                visible: !raiz.angosta
                Layout.preferredWidth: 52
                horizontalAlignment: Text.AlignRight
                text: fila.m.desdeSeg >= 0 ? Theme.mmss(fila.m.desdeSeg) : qsTr("sin grabar")
                color: Theme.textDim; font { family: Theme.font; pixelSize: fila.m.desdeSeg >= 0 ? 13 : 11 }
            }
            TextField {
                Layout.fillWidth: true
                implicitHeight: 38
                leftPadding: 10
                text: fila.m.titulo || ""
                placeholderText: qsTr("Qué pasó")
                background: Rectangle { radius: Theme.redondeo(10); color: Theme.panel; border.color: parent.activeFocus ? Theme.text : Theme.glassBorder }
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 14 }
                Accessible.name: qsTr("Nombre del momento")
                Component.onCompleted: cursorPosition = 0 // el principio a la vista, no el final
                onEditingFinished: if (text.trim() !== "" && text !== fila.m.titulo) raiz.ventana.anotar("momento", { id: fila.m.id, titulo: text })
            }
            Text {
                visible: raiz.ancha && fila.m.desdeSeg >= 0
                text: qsTr("%1 s").arg(fila.m.dura || 0)
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
            }
            GlassButton {
                visible: !raiz.angosta && fila.m.desdeSeg >= 0 && raiz.sePuedeVer && !(fila.m.cuidado === true && fila.m.revisado !== true)
                compact: true; text: qsTr("Ver")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: qsTr("Mirarlo, correr el principio o el final, y subirlo")
                onClicked: raiz.ver(fila.m.id)
            }
            Text {
                visible: raiz.ancha && (!!fila.m.subido || (!!raiz.ventana.subida && raiz.ventana.subida.path === raiz.ventana.recorteDe(fila.m)))
                text: fila.m.subido ? qsTr("Subido") : qsTr("Subiendo: %1%").arg(raiz.ventana.subidaParte)
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
            }
            // Ahí se tapó algo: la grabación lo tiene, y el recorte también lo tendría. Se dice que sí mirándolo.
            GlassButton {
                visible: fila.m.cuidado === true && fila.m.revisado !== true
                compact: true; active: true; activeColor: Theme.warn; text: raiz.angosta ? "!" : qsTr("Revisar")
                Accessible.name: qsTr("Revisar")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: fila.m.caras ? qsTr("En la grabación se ven las caras") : qsTr("Ahí tapaste algo, y la grabación lo tiene")
                onClicked: raiz.ver(fila.m.id)
            }
            // En la página sale con el enlace a ese segundo del video: lo que pide «Revisar» primero se mira.
            GlassButton {
                readonly property bool falta: fila.m.cuidado === true && fila.m.revisado !== true && fila.m.publico !== true
                visible: !raiz.angosta
                compact: true; text: "◉"; active: fila.m.publico === true
                opacity: falta ? 0.45 : 1
                Accessible.name: falta ? qsTr("Para mostrarlo en la página, primero miralo con «Revisar»")
                               : fila.m.publico ? qsTr("Sacarlo de la página web") : qsTr("Mostrarlo en la página web")
                ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                onClicked: {
                    if (falta) { raiz.ventana.toast(qsTr("Ahí tapaste algo y la página lleva el enlace a ese segundo del video: primero miralo con «Revisar»."), "warn"); return }
                    raiz.ventana.anotar("momento", { id: fila.m.id, publico: !fila.m.publico })
                }
            }
            GlassButton {
                visible: !raiz.angosta
                compact: true; text: "✕"; Accessible.name: qsTr("Quitar el momento")
                onClicked: raiz.quitar(fila.m.id)
            }
        }
    }
    // Desde acá y no desde la fila: al quitarlo, la lista cambia y la fila se destruye antes de seguir.
    function quitar(id) { if (ventana.anotar("quitar", { id: id })) seQuito.restart() }
    Timer { id: seQuito; interval: 12000 }
    GlassButton { Layout.fillWidth: true; visible: seQuito.running; active: true; text: qsTr("Deshacer: volver a ponerlo"); onClicked: { raiz.ventana.reponer("quitar"); seQuito.stop() } }
    Text {
        Layout.fillWidth: true
        visible: text !== ""
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: raiz.ventana.recorteTexto !== "" ? raiz.ventana.recorteTexto
            : raiz.momentos.length > 0 && !raiz.ventana.hayRecortes ? qsTr("Falta el complemento «Recortes verticales»: prendelo en Avanzado, Complementos.")
            : raiz.ventana.sinRevisar > 0 && !Studio.aire.transmitiendo ? qsTr("Los marcados con «Revisar» no se cortan hasta que los mires.") : ""
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    // Al destapar uno se da cuenta de que estaba a la vista desde antes: lo tapado empieza más atrás, y los
    // momentos de ese rato piden «Revisar».
    Timer { id: recien; interval: 180000 }
    Connections { target: raiz.ventana; ignoreUnknownSignals: true; function onDestapadoDesdeChanged() { recien.restart() } }
    GlassButton {
        Layout.fillWidth: true
        visible: recien.running && !raiz.ventana.tapado && Studio.aire.recording
        text: qsTr("Estaba a la vista desde antes")
        ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: qsTr("Lo último que tapaste empieza un minuto antes. Tocalo otra vez para correrlo más.")
        onClicked: if (raiz.ventana.anotar("tapado_antes", { segundos: 60 })) raiz.ventana.toast(qsTr("Corrido un minuto para atrás. Los momentos de ese rato piden «Revisar»."), "ok")
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.tapados.length > 0 && !Studio.aire.recording && !Studio.aire.transmitiendo
        wrapMode: Text.WordWrap
        // El tramo entero, no solo dónde empieza: empieza un rato antes de tapar (por si ya se veía), y
        // tapando a los 20 s de empezar a grabar decía «en 0:00», que parecía un error.
        text: qsTr("Lo que tapaste queda en la grabación: %1. Es desde un poco antes de tapar, por si ya se veía. Cortalo antes de subirla entera.")
                  .arg(raiz.tapados.map(t => Theme.mmss(t.desdeSeg) + "–" + Theme.mmss(t.hastaSeg)).join(", "))
        color: Theme.text; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.hayRecortes && !raiz.ventana.alDia && !Studio.aire.recording && !Studio.aire.transmitiendo && raiz.momentos.some(m => m.desdeSeg >= 0)
        active: !raiz.ventana.recortando && raiz.ventana.carpetaRecortes === ""
        enabled: !raiz.ventana.recortando
        text: raiz.ventana.recortando ? qsTr("Cortando…") : qsTr("Hacer los recortes verticales")
        onClicked: raiz.ventana.recortar()
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.carpetaRecortes !== "" && !raiz.ventana.recortando
        active: raiz.ventana.alDia
        text: qsTr("Abrir la carpeta de recortes")
        onClicked: Qt.openUrlExternally(raiz.ventana.carpetaRecortes)
    }
    Text {
        Layout.fillWidth: true
        visible: raiz.cortes.length > 0 && raiz.capitulos !== "" && !Studio.aire.transmitiendo
        wrapMode: Text.WordWrap
        text: qsTr("El vivo se cortó y volvió solo (%1). Los minutos cuentan desde el comienzo: comparalos con el video antes de pegarlos.").arg(raiz.cortes.map(c => raiz.hora(c.desdeMs)).join(", "))
        color: Theme.text; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
    }
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.capitulos !== "" && !Studio.aire.transmitiendo
        text: qsTr("Copiar los capítulos")
        onClicked: {
            Studio.copiar(raiz.capitulos)
            if (raiz.cortes.length > 0) raiz.ventana.toast(qsTr("Copiados. El vivo se cortó: revisá los minutos con el video antes de publicarlos."), "warn")
            else raiz.ventana.toast(qsTr("Pegalos en la descripción del video."), "ok")
        }
    }
}
