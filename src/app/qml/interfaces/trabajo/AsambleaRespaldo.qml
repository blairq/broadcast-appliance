// La carpeta de respaldo: el acta, la asistencia y las grabaciones con su huella, por si alguien
// discute lo que pasó. La arma el plugin «respaldo-acta» (assets/plugins/respaldo-acta): se instala la
// primera vez que se pide y se apaga al terminar, así que sin usarlo no hay ningún proceso.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var pl: Studio.plugins || null
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property string plugin: "respaldo-acta"
    readonly property var valores: pl ? pl.valores[plugin] || ({}) : ({})
    /// Lo que se pidió y todavía no se le pudo pasar: {control, args}. null = nada.
    property var pendiente: null
    property bool trabajando: false
    property bool copiar: false
    property string carpeta: ""
    property string error: ""
    property var armado: null
    property var comprobado: null
    readonly property string idioma: Qt.locale().name.startsWith("es") ? "es" : "en"
    spacing: 12

    function fila() { return Array.from(pl ? pl.lista : []).find(x => x.id === plugin) }
    function pedir(control, args) {
        error = ""; trabajando = true
        pendiente = { control: control, args: Object.assign({ idioma: idioma }, args) }
        if (!fila() && !pl.copiarEjemplo(plugin, plugin)) return fallo(qsTr("No se pudo preparar la carpeta de respaldo."))
        empujar()
        if (pendiente) pl.prender(plugin, true)
    }
    function empujar() {
        const f = fila()
        if (!pendiente || !f) return
        if (f.estado === "corriendo") {
            const que = pendiente
            pendiente = null
            pl.controlUi(plugin, que.control, JSON.stringify(que.args))
        } else if (f.error) fallo(f.error)
    }
    function fallo(texto) { error = texto; pendiente = null; trabajando = false }
    function armar() {
        // El acta no se vuelve a hacer: puede estar corregida en Word. El resumen dice dónde está y de qué día es.
        const ruta = Studio.oficio.guardarArchivo("resumen"), dia = (ruta.match(/\d{4}-\d\d-\d\d(?=[^\/\\]*$)/) || [""])[0]
        if (!ruta) { error = qsTr("No se pudo guardar."); return }
        const de = ruta.slice(0, Math.max(ruta.lastIndexOf("/"), ruta.lastIndexOf("\\")) + 1)
        carpeta = de + "respaldo-" + dia
        armado = null; comprobado = null
        pedir("armar", { carpeta: carpeta, de: de, dia: dia, copiar_grabaciones: copiar })
    }
    function abrir(ruta) { Qt.openUrlExternally(encodeURI("file://" + (ruta.startsWith("/") ? "" : "/") + ruta.replace(/\\/g, "/")).replace(/#/g, "%23").replace(/\?/g, "%3F")) }

    Connections {
        target: raiz.pl
        function onCambio() { raiz.empujar() }
        function onRespuesta(id, control, texto, ok) { if (id === raiz.plugin && !ok && raiz.trabajando) raiz.fallo(texto) }
        function onValoresCambio(id) {
            const r = raiz.valores.resultado
            if (id !== raiz.plugin || !raiz.trabajando || raiz.pendiente || !r || !r.listo) return
            raiz.trabajando = false
            if (r.error) raiz.error = r.error
            else if (r.tarea === "armar") raiz.armado = r
            else raiz.comprobado = r
            raiz.pl.prender(raiz.plugin, false)
        }
    }

    Text { visible: !raiz.armado && !raiz.trabajando; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
           text: qsTr("Junta el acta, la asistencia y las grabaciones, y le saca una huella a cada archivo. Firmen la constancia junto con el acta: si después alguien cambia algo, se nota.") }
    Text { visible: !raiz.p.cerrada; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
           text: qsTr("Se arma cuando termina la asamblea y la grabación.") }
    AsambleaAvisos { error: raiz.error; avisos: [] }
    RowLayout {
        visible: !!raiz.p.cerrada && !raiz.trabajando && !raiz.armado
        Layout.fillWidth: true
        spacing: 10
        Toggle { checked: raiz.copiar; onToggled: (si) => raiz.copiar = si; Accessible.role: Accessible.CheckBox; Accessible.name: copia.text }
        Text { id: copia; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Copiar también las grabaciones a la carpeta (ocupan mucho)"); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
    }
    GlassButton { visible: !!raiz.p.cerrada && !raiz.trabajando && !raiz.armado; implicitHeight: 48; radius: Theme.redondeo(14); letra: 16; active: true
                  text: qsTr("Armar la carpeta de respaldo"); onClicked: raiz.armar() }

    // --- Mientras lee: tres horas de video tardan unos minutos.
    ColumnLayout {
        visible: raiz.trabajando
        Layout.fillWidth: true
        spacing: 6
        Text { Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
               text: raiz.pendiente || !raiz.valores.paso ? qsTr("Preparando…") : qsTr("Leyendo %1").arg(raiz.valores.paso) }
        Rectangle { Layout.fillWidth: true; implicitHeight: 10; radius: Theme.redondeo(5); color: Theme.velo(0.1)
            Rectangle { width: parent.width * (raiz.pendiente ? 0 : Math.min(100, raiz.valores.avance || 0) / 100); height: 10; radius: Theme.redondeo(5); color: Theme.destacado } }
    }

    // --- Listo.
    ColumnLayout {
        visible: !!raiz.armado && !raiz.trabajando
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
               text: qsTr("Código del respaldo. Está en la constancia: que quede escrito en el papel que firman.") }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: raiz.armado ? raiz.armado.codigo : ""; color: Theme.text; font { family: "monospace"; pixelSize: 22; weight: Font.Bold } }
        Text { visible: !!raiz.armado && raiz.armado.faltaron.length > 0; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.amber; font { family: Theme.font; pixelSize: 15 }
               text: raiz.armado ? qsTr("No se encontró: %1").arg(raiz.armado.faltaron.join(", ")) : "" }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { implicitHeight: 44; active: true; text: qsTr("Abrir la constancia"); onClicked: raiz.abrir(raiz.armado.constancia) }
            GlassButton { implicitHeight: 44; text: qsTr("Abrir la carpeta"); onClicked: raiz.abrir(raiz.carpeta) }
            GlassButton { implicitHeight: 44; text: qsTr("Comprobar que nada cambió"); onClicked: raiz.pedir("comprobar", { carpeta: raiz.carpeta }) }
            GlassButton { implicitHeight: 44; text: qsTr("Armarla de nuevo"); onClicked: { raiz.armado = null; raiz.comprobado = null } }
        }
        Text { visible: !!raiz.comprobado; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
               text: !raiz.comprobado ? "" : raiz.comprobado.ok ? qsTr("Todo está igual que cuando se armó.")
                     : [ raiz.comprobado.cambiaron.length ? qsTr("Cambió: %1.").arg(raiz.comprobado.cambiaron.join(", ")) : "",
                         raiz.comprobado.faltan.length ? qsTr("Falta: %1.").arg(raiz.comprobado.faltan.join(", ")) : "" ].filter(t => t).join(" ")
               color: raiz.comprobado && raiz.comprobado.ok ? Theme.ok : Theme.live; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
    }
}
