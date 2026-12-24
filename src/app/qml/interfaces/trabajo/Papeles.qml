// Las credenciales para imprimir y los certificados de quienes entraron, en PDF (plugin
// «credenciales»). La lista es la de la puerta; los PDF quedan en la carpeta del evento.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var agenda: Studio.oficio.vista.privado || ({})
    readonly property var dice: agenda.papeles || ({ evento: "", firma: "", cargo: "", logo: "" })
    readonly property var gente: Array.from(Studio.evento.padronVm.padron)
    readonly property int entraron: gente.filter(p => p.estado === "llego" || p.estado === "se_fue").length
    readonly property string deFabrica: (Array.from(Studio.configuraciones.lista).find(p => p.activa) || { nombre: "" }).nombre
    property string resultado: ""
    property string carpeta: ""
    function anotar(datos) { const e = Studio.oficio.hacer("papeles", datos); if (e) Studio.notify(e, "error") }
    /// Los días del programa: «14 de mayo de 2027» o «14 de mayo de 2027 a 16 de mayo de 2027».
    function fecha() {
        const dias = (agenda.charlas || []).map(c => c.dia).sort()
        if (dias.length === 0) return ""
        const largo = d => new Date(d + "T12:00:00").toLocaleDateString(Qt.locale(), qsTr("d 'de' MMMM 'de' yyyy"))
        return dias[0] === dias[dias.length - 1] ? largo(dias[0]) : qsTr("%1 a %2").arg(largo(dias[0])).arg(largo(dias[dias.length - 1]))
    }
    function armar(cual) {
        resultado = ""
        pedido = Date.now()
        const salio = hacedor.pedir(cual, {
            pedido: pedido,
            evento: dice.evento || deFabrica, firma: dice.firma, cargo: dice.cargo, logo: dice.logo, fecha: fecha(),
            color: ApplicationWindow.window.tema ? ApplicationWindow.window.tema.color.principal : "",
            textos: {
                titulo: qsTr("Certificado de asistencia"), texto: qsTr("asistió a"), textoOrador: qsTr("participó con una charla en"),
                todos: qsTr("Todos los certificados"), carpeta: qsTr("Certificados"), archivo: qsTr("Credenciales"),
                papeles: { orador: qsTr("Ponente"), panelista: qsTr("Panelista"), prensa: qsTr("Prensa"), staff: qsTr("Organización"), publico: "" }
            }
        })
        if (!salio) pedido = 0
    }

    PluginPropio {
        id: hacedor
        plugin: "credenciales"
        // El pedido contesta enseguida; cómo va y cómo terminó llega en `trabajo`.
        onContesto: (control, texto, ok) => { if (!ok) { raiz.pedido = 0; raiz.resultado = qsTr("No salieron: %1").arg(texto) } }
    }
    property double pedido: 0
    readonly property var va: pedido > 0 && hacedor.valores.trabajo && hacedor.valores.trabajo.pedido === pedido ? hacedor.valores.trabajo : null
    readonly property bool armando: pedido > 0
    onVaChanged: {
        if (!va || (va.estado !== "listo" && va.estado !== "error")) return
        const fuera = va.fuera || []
        const por = { nadie: qsTr("no hay nadie en la lista"), nadie_entro: qsTr("todavía no entró nadie"), letras: qsTr("la letra no tiene los caracteres de esos nombres") }
        if (va.estado === "error") resultado = qsTr("No salieron: %1").arg(por[va.error] || va.error)
        else resultado = (va.cual === "credenciales" ? qsTr("%n credencial(es) en la carpeta del evento.", "", va.hechos) : qsTr("%n certificado(s) en la carpeta del evento.", "", va.hechos))
                         + (fuera.length > 0 ? " " + qsTr("Faltan estos, porque la letra no tiene sus caracteres: %1.").arg(fuera.join(", ")) : "")
        const donde = String(va.carpeta || "").split("\\").join("/")
        carpeta = donde === "" ? "" : (donde[0] === "/" ? "file://" : "file:///") + donde.split("/").map(encodeURIComponent).join("/").replace("%3A", ":")
        Qt.callLater(() => { raiz.pedido = 0; hacedor.apagar() })
    }
    FileDialog {
        id: elegir
        title: qsTr("El logo del evento")
        nameFilters: [qsTr("Imágenes (*.png *.jpg *.jpeg)")]
        onAccepted: raiz.anotar({ logo: decodeURIComponent(selectedFile.toString()).replace(Qt.platform.os === "windows" ? /^file:\/\/\// : /^file:\/\//, "") })
    }
    Connections { // no arrancó: el programa ya dijo por qué
        target: hacedor
        function onOcupadoChanged() { if (!hacedor.ocupado && !hacedor.corriendo) raiz.pedido = 0 }
        function onCorriendoChanged() { if (!hacedor.ocupado && !hacedor.corriendo) raiz.pedido = 0 }
    }
    Vacio { visible: !hacedor.disponible; texto: qsTr("Esta instalación no trae las credenciales.") }
    ColumnLayout {
        Layout.fillWidth: true
        visible: hacedor.disponible
        spacing: 8
        Repeater {
            model: [{ k: "evento", t: qsTr("Nombre del evento") }, { k: "firma", t: qsTr("Quién firma los certificados") }, { k: "cargo", t: qsTr("Su cargo") }]
            delegate: TextField {
                required property var modelData
                Layout.fillWidth: true
                text: raiz.dice[modelData.k] || ""
                placeholderText: modelData.k === "evento" && raiz.deFabrica ? raiz.deFabrica : modelData.t
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 14 }
                Accessible.name: modelData.t
                onEditingFinished: if (text.trim() !== raiz.dice[modelData.k]) raiz.anotar({ [modelData.k]: text.trim() })
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { compact: true; text: raiz.dice.logo ? qsTr("Cambiar el logo") : qsTr("Elegir el logo"); onClicked: elegir.open() }
            Text { Layout.fillWidth: true; elide: Text.ElideMiddle; text: String(raiz.dice.logo || "").split(/[\\/]/).pop(); textFormat: Text.PlainText
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            GlassButton { visible: !!raiz.dice.logo; compact: true; icon: "✕"; Accessible.name: qsTr("Quitar el logo"); onClicked: raiz.anotar({ logo: "" }) }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Armar las credenciales (%1)").arg(raiz.gente.length); enabled: !raiz.armando && raiz.gente.length > 0; onClicked: raiz.armar("credenciales") }
            GlassButton { text: qsTr("Armar los certificados (%1)").arg(raiz.entraron); enabled: !raiz.armando && raiz.entraron > 0; onClicked: raiz.armar("certificados") }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
            text: raiz.armando ? (raiz.va && raiz.va.total > 0 ? qsTr("Armando: %1 de %2").arg(raiz.va.hechos).arg(raiz.va.total) : qsTr("Armando…"))
                  : raiz.resultado || qsTr("Las credenciales son para toda la lista; los certificados, para quienes entraron.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
        }
        GlassButton { visible: raiz.carpeta !== "" && !raiz.armando; compact: true; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally(raiz.carpeta) }
    }
    Item { Layout.fillHeight: true }
}
