// Los subtítulos para quien mira el vivo: van dentro del video y cada uno los prende en su
// reproductor (Studio.cc, método 608). En el idioma en que se habla o traducidos, en esta
// computadora y sin internet (Studio.traductor). Uno a la vez: las plataformas muestran un solo idioma.
//
// La usa cualquiera: está en «Salir en vivo» (compacto) y se puede poner en un paso con
// «control:SubtitulosDelVivo». Si una charla es en otro idioma, `habla` lo dice (el código: "en").
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: raiz
    spacing: 8
    property bool compacto: false
    /// En qué idioma se habla ("" = el del evento). La ventana lo puede enlazar a la charla en curso.
    property string habla: ""
    readonly property var voz: Studio.voz
    readonly property var tr: Studio.traductor
    readonly property var cc: Studio.cc ? Studio.cc.estadoCc : ({})
    readonly property bool hayVoz: !!voz && voz.disponible
    readonly property var fuentes: (Studio.audio ? Array.from(Studio.audio.sources) : []).map(f => f.nombre)
    readonly property var escucha: hayVoz ? Array.from(voz.fuentesTexto).find(f => f.modo === "continuo") || null : null
    readonly property var traducida: tr ? Array.from(tr.traducciones).find(t => t.nombre === cc.flujo) || null : null
    readonly property bool prendido: !!cc.activo && cc.metodo !== "youtube_http" && !!escucha
    /// Lo que falta bajar, una sola vez: la voz y el idioma.
    readonly property var faltan: Studio.modelos ? Array.from(Studio.modelos.catalogo).filter(m => (m.tipo === "voz" || m.tipo === "vad") && !m.instalado) : []
    readonly property bool bajando: !!Studio.modelos && Studio.modelos.descargando
    readonly property bool faltaIdioma: !!traducida && Array.from(traducida.faltan || []).length > 0
    readonly property string origen: habla !== "" ? habla : tr ? tr.delEvento.origen || "" : ""
    /// En qué se leen: como se habla ("") o traducidos a uno de estos. En el video solo entra el alfabeto latino.
    readonly property var idiomas: [{ codigo: "", nombre: qsTr("Como se habla") }].concat(
        tr ? Array.from(tr.destinosPor[origen] || []).filter(d => d.enElVideo) : [])
    property string lee: traducida ? traducida.a : ""
    property string elegida: ""
    readonly property string fuente: elegida !== "" ? elegida : escucha ? escucha.fuente
                                     : hayVoz && fuentes.includes(voz.microfono) ? voz.microfono : fuentes[0] || ""
    /// La escucha la prendió esta pieza: al apagar se va con ella (si no, la usa otro).
    property bool escuchaPropia: false

    onOrigenChanged: if (prendido && origen !== "") prender()

    function prender() {
        if (!escucha || escucha.fuente !== fuente) {
            const error = voz.setTexto(fuente, "continuo")
            if (error) { Studio.notify(error, "error"); return }
            escuchaPropia = true
        }
        const f = Array.from(voz.fuentesTexto).find(x => x.fuente === fuente && x.modo === "continuo")
        const dicho = f && f.flujo ? f.flujo : fuente
        let sale = dicho
        if (lee !== "" && lee !== origen) {
            sale = dicho + " · " + lee
            const ya = Array.from(tr.traducciones).find(t => t.nombre === sale)
            if (ya) tr.ajustarUi(ya.id, { idioma_desde: origen, activa: true })
            else tr.agregarUi(dicho, lee, sale, origen)
            if (!Array.from(tr.traducciones).some(t => t.nombre === sale)) return // ya se avisó por qué
        }
        // La traducción que deja de usarse no sigue trabajando.
        if (traducida && traducida.nombre !== sale) tr.ajustarUi(traducida.id, { activa: false })
        Studio.cc.activar({ flujo: sale, metodo: "608" })
    }
    function apagar() {
        Studio.cc.desactivar()
        if (traducida) tr.ajustarUi(traducida.id, { activa: false })
        if (escuchaPropia && escucha) voz.setTexto(escucha.fuente, "")
        escuchaPropia = false
    }
    function bajar() {
        for (const m of faltan) Studio.modelos.descargar(m.repo)
        if (faltaIdioma) tr.bajarUi(traducida.idioma_desde, traducida.a)
    }

    component Nota: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: raiz.compacto ? 12 : 14 } }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            objectName: "prender"
            enabled: raiz.prendido || (raiz.hayVoz && raiz.faltan.length === 0 && raiz.fuente !== "")
            opacity: enabled ? 1 : 0.4
            checked: raiz.prendido
            onToggled: (si) => si ? raiz.prender() : raiz.apagar()
            Accessible.role: Accessible.CheckBox
            Accessible.name: qsTr("Subtítulos para quien mira")
            Accessible.checked: raiz.prendido
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Subtítulos para quien mira"); color: Theme.text
               font { family: Theme.font; pixelSize: raiz.compacto ? 14 : 16; weight: Font.DemiBold } }
    }
    Nota {
        visible: text !== ""
        text: !raiz.hayVoz ? qsTr("Este programa no trae el reconocimiento de voz.")
              : raiz.faltan.length > 0 ? raiz.bajando ? Studio.modelos.textoDescarga : qsTr("La primera vez se baja el reconocimiento de voz. Después anda sin internet: hacelo con tiempo.")
              : raiz.fuente === "" ? qsTr("Todavía no hay ningún micrófono en las escenas.")
              : raiz.faltaIdioma ? raiz.bajando ? Studio.modelos.textoDescarga : qsTr("Falta bajar este idioma, una sola vez.")
              : !raiz.prendido ? raiz.compacto ? "" : qsTr("Lo que se dice sale escrito en el vivo. Quien mira los prende con el botón CC.")
              : Studio.aire.transmitiendo ? qsTr("Quien mira los prende con el botón CC. En YouTube tienen que estar prendidos acá antes de empezar.")
              : qsTr("Van a salir con el vivo. Quien mira los prende con el botón CC.")
    }
    GlassButton {
        visible: raiz.hayVoz && (raiz.faltan.length > 0 || raiz.faltaIdioma) && !raiz.bajando
        compact: true; active: true; text: qsTr("Bajar"); onClicked: raiz.bajar()
    }
    Flow {
        Layout.fillWidth: true
        visible: raiz.hayVoz && raiz.faltan.length === 0 && raiz.fuente !== "" && (raiz.prendido || !raiz.compacto)
        spacing: 8
        ComboBox {
            visible: raiz.fuentes.length > 1
            enabled: !raiz.prendido
            width: 200
            model: raiz.fuentes
            currentIndex: raiz.fuentes.indexOf(raiz.fuente)
            onActivated: (i) => raiz.elegida = raiz.fuentes[i]
            Accessible.name: qsTr("Qué micrófono se escucha")
        }
        ComboBox {
            objectName: "idioma"
            width: 200
            model: raiz.idiomas
            textRole: "nombre"
            currentIndex: Math.max(0, raiz.idiomas.findIndex(d => d.codigo === raiz.lee))
            onActivated: (i) => { raiz.lee = raiz.idiomas[i].codigo; if (raiz.prendido) raiz.prender() }
            Accessible.name: qsTr("En qué idioma se leen")
        }
    }
    Nota {
        visible: raiz.prendido && raiz.lee !== "" && !raiz.faltaIdioma
        text: qsTr("Es una traducción automática: puede errar nombres y números.")
    }
    Nota {
        visible: raiz.prendido && Array.from(raiz.cc.ultimas || []).length > 0
        color: Theme.text; maximumLineCount: 3; elide: Text.ElideRight
        text: qsTr("Lo último: «%1»").arg(Array.from(raiz.cc.ultimas || []).pop() || "")
    }
}
