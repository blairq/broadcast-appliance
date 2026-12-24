// La carpeta de cada egresado, para su familia: su video en MP4 y sus mejores fotos, separados de la grabación donde
// quedó anotado su nombre (Studio.oficio, `cortes`). Lo hace el plugin «fotos-egresados», que se prende recién cuando se
// pide y se apaga al terminar; lo hecho queda anotado en la lista del acto.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property var cortes: Array.from(v.cortes || [])
    readonly property var sinGrabar: Array.from(v.sinGrabar || [])
    readonly property var separables: cortes.filter(c => c.imagen !== "no")
    readonly property var pendientes: separables.filter(c => !bien(c))
    readonly property var conFalla: separables.filter(c => c.hecho && c.hecho.problema)
    readonly property int listos: separables.length - pendientes.length
    readonly property int ajuste: (v.video || {}).ajuste || 0
    readonly property bool grabando: Studio.aire.recording === true
    readonly property var dice: plugin.valores
    readonly property bool sacando: plugin.ocupado || (plugin.corriendo && dice.fase === "sacando")
    property bool pedido: false
    property string error: ""
    function bien(c) { return !!c.hecho && c.hecho.video !== "" && c.hecho.fotos > 0 }

    PluginPropio {
        id: plugin
        plugin: "fotos-egresados"
        enVivo: false
        onContesto: (control, texto, ok) => { if (!ok) raiz.error = qsTr("No se pudo empezar. Cerrá el programa, abrilo y probá otra vez.") }
        onFichaChanged: if (raiz.pedido && ficha && (ficha.estado === "caido" || ficha.estado === "bloqueado")) {
            raiz.pedido = false
            raiz.error = ficha.estado === "bloqueado" ? qsTr("Cortá la transmisión: mientras se está en vivo no se separa nada.") : qsTr("No arrancó. %1").arg(ficha.error || "")
        }
    }
    // Terminó: el plugin no queda andando para el próximo acto.
    readonly property bool sobra: plugin.corriendo && !plugin.ocupado && dice.fase !== "sacando"
    onSobraChanged: if (sobra) apagar.restart()
    Timer { id: apagar; interval: 3000; running: raiz.sobra; onTriggered: if (raiz.sobra) { raiz.pedido = false; plugin.apagar() } }

    function separar(cuales) {
        error = ""
        pedido = plugin.pedir("sacar", { carpeta: qsTr("Egresados"), mirar: qsTr("Para mirar"), ids: cuales.map(c => c.id) })
        if (!pedido) error = qsTr("En esta computadora está apagado el módulo de plugins, que es el que separa los videos.")
    }
    /// Uno del principio, uno del medio y uno del final.
    function tres() {
        const l = separables
        return l.length <= 3 ? l : [l[0], l[Math.floor(l.length / 2)], l[l.length - 1]]
    }
    function porQue(problema) {
        return problema === "rapido" ? qsTr("pasó muy rápido para separarlo sin mostrar a otra persona")
             : problema === "oscuro" ? qsTr("su momento está oscuro, no hay foto")
             : problema === "placa" ? qsTr("en su momento se veía una placa y no una cámara, no hay foto")
             : problema === "no_esta" ? qsTr("no está la grabación: fijate si se movió o si falta un disco")
             : problema === "disco" ? qsTr("no se pudo escribir en la carpeta: fijate si hay lugar en el disco")
             : qsTr("no se pudo")
    }
    function abrir(ruta) { Qt.openUrlExternally("file://" + (ruta[0] === "/" ? "" : "/") + encodeURI(ruta.replace(/\\/g, "/")).replace(/#/g, "%23")) }
    function carpetaDe(ruta) { return ruta.replace(/[\/\\][^\/\\]*$/, "") }
    dato: separables.length > 0 ? qsTr("%1 de %2").arg(listos).arg(separables.length) : ""

    Vacio {
        visible: raiz.cortes.length === 0 && raiz.sinGrabar.length === 0
        texto: qsTr("Grabá el acto y nombrá a cada uno con el botón grande: acá vas a poder armar la carpeta de cada familia.")
    }
    SinDato { Layout.bottomMargin: 4 }
    Flow {
        visible: raiz.cortes.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { visible: !raiz.sacando && raiz.listos === 0 && raiz.separables.length > 3; text: qsTr("Probar con tres"); active: true; enabled: !raiz.grabando
                      onClicked: raiz.separar(raiz.tres()) }
        GlassButton { visible: !raiz.sacando; active: raiz.listos > 0 || raiz.separables.length <= 3; enabled: !raiz.grabando && raiz.pendientes.length > 0
                      text: raiz.listos > 0 ? qsTr("Separar los %1 que faltan").arg(raiz.pendientes.length) : qsTr("Separar a todos")
                      onClicked: raiz.separar(raiz.pendientes) }
        GlassButton { visible: raiz.sacando && !plugin.ocupado; text: qsTr("Cancelar"); onClicked: plugin.vm.controlUi(plugin.plugin, "cancelar", "{}") }
        GlassButton { visible: !!raiz.v.carpetaVideos; text: qsTr("Abrir la carpeta"); onClicked: raiz.abrir(raiz.v.carpetaVideos) }
        GlassButton { visible: raiz.cortes.length > 0 && !raiz.grabando; text: qsTr("Ver la grabación"); onClicked: raiz.abrir(raiz.cortes[0].archivo) }
    }
    Text {
        visible: raiz.cortes.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        readonly property bool mal: raiz.error !== "" || raiz.grabando
        text: raiz.error !== "" ? raiz.error
              : raiz.grabando ? qsTr("Dejá de grabar para separar los videos.")
              : plugin.ocupado ? qsTr("Preparando…")
              : raiz.sacando ? qsTr("Van %1 de %2").arg(raiz.dice.hechas || 0).arg(raiz.dice.total || 0)
              : raiz.listos === 0 ? qsTr("Una carpeta por persona, con su video y hasta tres fotos. Las fotos son cuadros de lo que salió al aire, con el nombre si estaba puesto. Elegilas vos: el programa no mira si alguien cerró los ojos.")
              : raiz.conFalla.length > 0 ? qsTr("Falta algo de: %1").arg(raiz.conFalla.map(c => c.nombre).join(", "))
              : raiz.pendientes.length > 0 ? qsTr("Mirá estos antes de seguir. Si empiezan tarde o temprano, corré los segundos y probá otra vez.")
              : qsTr("Están todas. Mirá primero las de la carpeta «Para mirar».")
        color: mal ? Theme.live : Theme.textDim
        font { family: Theme.font; pixelSize: 14; weight: mal ? Font.DemiBold : Font.Normal }
    }
    RowLayout {
        visible: raiz.cortes.length > 0 && !raiz.sacando
        Layout.fillWidth: true
        spacing: 8
        Text { text: qsTr("Empiezan"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
        GlassButton { text: "−"; Accessible.name: qsTr("Un segundo antes"); onClicked: Studio.oficio.hacer("video", { ajuste: raiz.ajuste - 1 }) }
        Text { Layout.preferredWidth: 170; horizontalAlignment: Text.AlignHCenter
               text: raiz.ajuste === 0 ? qsTr("cuando se nombró") : raiz.ajuste > 0 ? qsTr("%1 s después").arg(raiz.ajuste) : qsTr("%1 s antes").arg(-raiz.ajuste)
               color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
        GlassButton { text: "+"; Accessible.name: qsTr("Un segundo después"); onClicked: Studio.oficio.hacer("video", { ajuste: raiz.ajuste + 1 }) }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Vale para los videos, las fotos y la página."); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    }
    ListView {
        id: lista
        visible: count > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: 200
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        model: raiz.cortes.concat(raiz.sinGrabar)
        delegate: RowLayout {
            id: una
            required property var modelData
            readonly property var h: modelData.hecho || null
            width: ListView.view.width - 12
            height: Math.max(52, implicitHeight + 8)
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.modelData.nombre
                       color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.modelData.grupo
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
            ColumnLayout {
                Layout.maximumWidth: una.width * 0.55
                spacing: 0
                Text {
                    Layout.alignment: Qt.AlignRight
                    Layout.maximumWidth: una.width * 0.55; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: una.modelData.archivo === undefined ? qsTr("No se grabó")
                          : una.modelData.imagen === "no" && una.modelData.quedo ? qsTr("Sin permiso de imagen, y ya tiene carpeta")
                          : una.modelData.imagen === "no" ? qsTr("Sin permiso de imagen: no se separa")
                          : una.h ? [una.h.video ? qsTr("Video listo") : qsTr("Sin video"), una.h.fotos > 0 ? qsTr("%n foto", "", una.h.fotos) : qsTr("sin fotos")].join(", ")
                          : qsTr("De %1 a %2").arg(Theme.mmss(una.modelData.desde)).arg(Theme.mmss(una.modelData.hasta))
                    color: una.modelData.archivo === undefined || una.modelData.quedo && una.modelData.imagen === "no" || (una.h && !raiz.bien(una.modelData)) ? Theme.live : una.h ? Theme.ok : Theme.textDim
                    font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                Text {
                    Layout.alignment: Qt.AlignRight
                    Layout.maximumWidth: una.width * 0.55; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignRight
                    visible: text !== ""
                    text: una.modelData.quedo && una.modelData.imagen === "no" ? qsTr("Se separó antes de que retiraran el permiso: borrá su video y sus fotos")
                          : una.h && una.h.problema ? raiz.porQue(una.h.problema)
                          : una.modelData.vecino && una.modelData.imagen !== "no" ? qsTr("Miralo antes de mandarlo: pasó al lado de alguien sin permiso") : ""
                    color: Theme.text; font { family: Theme.font; pixelSize: 13 }
                }
            }
            GlassButton { visible: !!una.h && !!una.h.video && una.modelData.imagen !== "no"; compact: true; letra: 13; text: qsTr("Abrir"); onClicked: raiz.abrir(raiz.carpetaDe(una.h.video)) }
            // Retiró el permiso con la carpeta ya hecha: se ofrece borrarla, con su nombre a la vista.
            GlassButton { visible: una.modelData.quedo === true && una.modelData.imagen === "no"; compact: true; letra: 13; active: true; activeColor: Theme.live
                          text: qsTr("Borrar su carpeta"); enabled: !raiz.sacando && !raiz.grabando
                          onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Borrar la carpeta de %1?").arg(una.modelData.nombre),
                                                                        text: qsTr("Se borran su video y sus fotos de esta computadora. Lo que ya se mandó a la familia no vuelve."),
                                                                        accept: qsTr("Borrar"), reject: qsTr("Cancelar"),
                                                                        action: () => { raiz.error = ""; if (!plugin.pedir("borrar", { ids: [una.modelData.id], carpeta: qsTr("Egresados"), mirar: qsTr("Para mirar") })) raiz.error = qsTr("En esta computadora está apagado el módulo de plugins.") } }) }
        }
    }
    Item { visible: lista.count === 0; Layout.fillHeight: true }
}
