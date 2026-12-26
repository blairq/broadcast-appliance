// La carpeta de respaldo: el acta, la asistencia y las grabaciones con su huella, por si alguien
// discute lo que pasó. La arma el plugin «respaldo-acta» (assets/plugins/respaldo-acta): se instala la
// primera vez que se pide y se apaga al terminar, así que sin usarlo no hay ningún proceso.
// Al comprobar, lo que vale es que el código salga igual al del papel firmado: la lista que está en la
// carpeta la puede haber retocado quien cambió el archivo.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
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
    property bool resumen: true
    /// La que ya se armó, aunque se haya cerrado el programa.
    readonly property var guardado: p.respaldo || null
    readonly property string carpeta: guardado ? guardado.carpeta || "" : ""
    readonly property string logo: (p.mesa || {}).logo || ""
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
        // Quién estuvo y cada votación como la cerró la urna: se hacen de nuevo, por si faltaba alguno.
        if (!Studio.oficio.guardarArchivo("asistencia") || !Studio.oficio.guardarArchivo("votaciones")) { error = qsTr("No se pudo guardar."); return }
        armado = null; comprobado = null
        pedir("armar", { carpeta: de + "respaldo-" + dia, de: de, dia: dia, copiar_grabaciones: copiar, incluir: ["asistencia", "votaciones"].concat(resumen ? ["resumen"] : []),
                         entidad: (p.mesa || {}).entidad || "", tipo: (p.mesa || {}).tipo || "", color: Theme.c ? String(Theme.c.principal) : "", logo: logo })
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
            else if (r.tarea === "armar") { raiz.armado = r; Studio.oficio.hacer("respaldo", { carpeta: r.carpeta, constancia: r.constancia, sinDeshacer: true }) }
            else raiz.comprobado = r
            raiz.pl.prender(raiz.plugin, false)
        }
    }

    Text { visible: !raiz.guardado && !raiz.trabajando; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
           text: qsTr("Junta el acta, quién estuvo, el registro de cada votación y las grabaciones, y le saca una huella a cada archivo. Firmen la constancia junto con el acta: si después alguien cambia algo, se nota.") }
    Text { visible: !raiz.p.cerrada; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 15 }
           text: qsTr("Se arma cuando termina la asamblea y la grabación.") }
    AsambleaAvisos { error: raiz.error; avisos: [] }
    ColumnLayout { // qué entra
        visible: !!raiz.p.cerrada && !raiz.p.ensayo && !raiz.trabajando && !raiz.guardado
        Layout.fillWidth: true
        spacing: 10
        component Opcion: RowLayout {
            id: opcion
            property string texto: ""
            property bool puesta: false
            signal cambio(bool si)
            Layout.fillWidth: true
            spacing: 10
            Toggle { checked: opcion.puesta; onToggled: (si) => opcion.cambio(si); Accessible.role: Accessible.CheckBox; Accessible.name: opcion.texto }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: opcion.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
        }
        Opcion { texto: qsTr("Copiar también las grabaciones a la carpeta (ocupan mucho)"); puesta: raiz.copiar; onCambio: (si) => raiz.copiar = si }
        Opcion { texto: qsTr("Incluir el resumen para los miembros"); puesta: raiz.resumen; onCambio: (si) => raiz.resumen = si }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            GlassButton { implicitHeight: 38; text: raiz.logo ? qsTr("Cambiar el logo") : qsTr("Poner el logo"); onClicked: elegirLogo.open() }
            Text { Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText; text: raiz.logo.split(/[\\/]/).pop(); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        }
        GlassButton { implicitHeight: 48; radius: Theme.redondeo(14); letra: 16; active: true; text: qsTr("Armar la carpeta de respaldo"); onClicked: raiz.armar() }
    }
    FileDialog {
        id: elegirLogo
        title: qsTr("El logo del consorcio, la cooperativa o el club")
        nameFilters: [qsTr("Imágenes") + " (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: Studio.oficio.hacer("mesa", { logo: decodeURIComponent(selectedFile.toString()).replace(Qt.platform.os === "windows" ? /^file:\/\/\// : /^file:\/\//, "") })
    }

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

    // --- Ya está armada.
    ColumnLayout {
        id: hecha
        visible: !!raiz.guardado && !raiz.trabajando
        Layout.fillWidth: true
        spacing: 10
        /// El de la constancia recién hecha, o el que se acaba de sacar de los archivos.
        readonly property string codigo: raiz.comprobado ? raiz.comprobado.codigo : raiz.armado ? raiz.armado.codigo : ""
        function limpio(t) { return t.replace(/[^0-9a-f]/gi, "").toUpperCase() }
        Text { Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("La carpeta está en %1").arg(raiz.carpeta) }
        Text { visible: hecha.codigo !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
               text: raiz.comprobado ? qsTr("Lo que hay ahora en la carpeta da este código. Tiene que ser el del papel firmado:") : qsTr("Código del respaldo. Está en la constancia: impriman esa hoja y fírmenla con el acta.") }
        Text { visible: hecha.codigo !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: hecha.codigo; color: Theme.text; font { family: Theme.mono; pixelSize: 24; weight: Font.Bold } }
        AsambleaCampo { id: papel; visible: !!raiz.comprobado; nombre: qsTr("Escribí el código que está en el papel"); ejemplo: "0000 0000 0000 0000 0000 0000 0000 0000"; onGuardado: (t) => valor = t }
        Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
               readonly property bool igual: hecha.limpio(papel.texto) === hecha.limpio(hecha.codigo)
               text: !raiz.comprobado || hecha.limpio(papel.texto) === "" ? "" : !igual ? qsTr("NO es el del papel: algo cambió después de firmar.") : qsTr("Es el del papel: está todo igual que cuando se firmó.")
               color: igual ? Theme.ok : Theme.live; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
        Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.amber; font { family: Theme.font; pixelSize: 15 }
               text: raiz.comprobado ? [ raiz.comprobado.cambiaron.length ? qsTr("Cambió: %1.").arg(raiz.comprobado.cambiaron.join(", ")) : "",
                                         raiz.comprobado.faltan.length ? qsTr("Falta: %1.").arg(raiz.comprobado.faltan.join(", ")) : "" ].filter(t => t).join(" ")
                     : raiz.armado && raiz.armado.faltaron.length > 0 ? qsTr("No se encontró: %1").arg(raiz.armado.faltaron.join(", ")) : "" }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { implicitHeight: 44; active: !!raiz.armado; text: qsTr("Abrir la constancia"); onClicked: raiz.abrir(raiz.guardado.constancia) }
            GlassButton { implicitHeight: 44; text: qsTr("Abrir la carpeta"); onClicked: raiz.abrir(raiz.carpeta) }
            GlassButton { implicitHeight: 44; active: !raiz.armado; text: qsTr("Comprobar que nada cambió"); onClicked: { papel.valor = ""; raiz.pedir("comprobar", { carpeta: raiz.carpeta }) } }
            GlassButton { implicitHeight: 44; text: qsTr("Armar otra")
                          onClicked: ApplicationWindow.window.confirm({ title: qsTr("Armar otra"), accept: qsTr("Armar otra"), reject: qsTr("Dejar esta"),
                              text: qsTr("La carpeta nueva lleva otro código, y hay que firmar otra constancia. La que ya está no se toca, y su constancia firmada sigue valiendo para ella."), action: () => raiz.armar() }) }
        }
    }
    Item { Layout.fillHeight: true } // lo que sobra de alto, abajo
}
