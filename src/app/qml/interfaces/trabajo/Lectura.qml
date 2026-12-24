// Los subtítulos de la sala, para quien necesita leer lo que se dice. Un botón: el micrófono elegido pasa a
// texto en esta computadora y el cuadro «Subtítulos» queda abajo, en todas las escenas. Si se pide, lo dicho queda
// también en un archivo, avisando antes.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var voz: Studio.voz
    readonly property var motores: voz ? voz.reconocedores.motores || [] : []
    readonly property bool bajado: motores.some(m => m.instalado)
    readonly property var fuentes: Studio.audio ? Array.from(Studio.audio.sources).map(f => f.nombre) : []
    property string elegida: ""
    readonly property string fuente: elegida !== "" ? elegida : prendida ? prendida.fuente
                                     : voz && fuentes.includes(voz.microfono) ? voz.microfono : fuentes[0] || ""
    /// La que ya pasa a texto sin parar: {fuente, modo, flujo}.
    readonly property var prendida: voz ? Array.from(voz.fuentesTexto).find(f => f.modo === "continuo") || null : null
    readonly property var ultima: voz && prendida ? Array.from(voz.transcripcion).filter(t => t.fuente === prendida.flujo || t.fuente === prendida.fuente).pop() || null : null

    // --- Lo que hay que bajar una sola vez --------------------------------------------------------
    readonly property var faltan: Studio.modelos && Studio.modelos.catalogo
                                  ? Array.from(Studio.modelos.catalogo).filter(m => (m.tipo === "voz" || m.tipo === "vad") && !m.instalado) : []
    readonly property bool bajando: faltan.some(m => Array.from(Studio.modelos.enCola).indexOf(m.repo) >= 0)
    function bajar() { for (const m of faltan) Studio.modelos.descargar(m.repo) } // cómo va, en la cola de descargas

    EnCadaEscena { id: cuadro; tipo: "ba_subtitulos" }

    /// Lo que se dijo queda escrito en la carpeta de la reunión. Los de la sala lo tienen que saber, como con la grabación.
    readonly property var sala: ApplicationWindow.window ? ApplicationWindow.window.laSala : null
    readonly property bool guardar: !!sala && sala.guardaTexto
    function nodoDe(fuente) {
        const au = Studio.audio
        if (!au || typeof au.selectSource !== "function") return null
        au.selectSource(fuente)
        return Array.from((au.graph || {}).nodos || []).find(n => n.tipo === "texto") || null
    }
    function guardarTexto() {
        const nodo = nodoDe(fuente)
        const error = nodo ? Studio.audio.setTextoOpciones(nodo.id, { salidas: { archivo: guardar } }) : guardar ? qsTr("No se pudo guardar lo que se dice.") : ""
        if (error) { sala.guardaTexto = false; Studio.notify(error, "error") }
    }
    // Si quedó guardando desde antes, se ve prendido.
    Component.onCompleted: {
        const nodo = prendida ? nodoDe(prendida.fuente) : null
        if (nodo && sala) sala.guardaTexto = !!(nodo.salidas && nodo.salidas.archivo)
    }
    function cambiarGuardar(si) {
        if (!si) { sala.guardaTexto = false; if (prendida) guardarTexto(); return }
        ApplicationWindow.window.confirm({
            title: qsTr("¿Ya les avisaste que queda escrito lo que se dice?"),
            text: qsTr("Se guarda en la carpeta de la reunión, en esta computadora. Sirve para buscar después qué se dijo."),
            accept: qsTr("Sí, guardarlo"), reject: qsTr("Todavía no"),
            action: function() { raiz.sala.guardaTexto = true; if (raiz.prendida) raiz.guardarTexto() }
        })
    }

    function prender() {
        const error = voz.setTexto(fuente, "continuo")
        if (error) { Studio.notify(error, "error"); return }
        guardarTexto()
        const f = Array.from(voz.fuentesTexto).find(x => x.fuente === fuente && x.modo === "continuo")
        cuadro.poner(qsTr("Subtítulos"), { flujo: f ? f.flujo : fuente, caracteres: 42, lineas: 2 }, Qt.rect(0.1, 0.8, 0.8, 0.16))
    }
    function apagar() { if (prendida) voz.setTexto(prendida.fuente, "") }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: !raiz.voz || !raiz.voz.disponible ? qsTr("Este programa no trae el reconocimiento de voz.")
              : !raiz.bajado ? raiz.bajando ? qsTr("Bajando el reconocimiento de voz. Podés seguir con lo demás.")
                                            : qsTr("Para quien necesita leer lo que se dice. La primera vez se baja el reconocimiento de voz, y después anda sin internet.")
              : raiz.prendida ? qsTr("Lo que se dice en la sala sale escrito abajo, para todos. Puede errar nombres y números.")
                              : qsTr("Para quien necesita leer lo que se dice en la sala. El sonido no sale de esta computadora.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    // Qué micrófono, solo si hay para elegir.
    Flow {
        visible: raiz.bajado && !raiz.prendida && raiz.fuentes.length > 1
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.fuentes.slice(0, 6)
            delegate: GlassButton { required property string modelData; compact: true; text: modelData; active: raiz.fuente === modelData; onClicked: raiz.elegida = modelData }
        }
    }
    Text {
        visible: !!raiz.prendida
        Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
        text: raiz.ultima ? qsTr("Lo último: «%1»").arg(raiz.ultima.texto) : qsTr("Decí una frase para probar.")
        textFormat: Text.PlainText
        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
    }
    RowLayout {
        visible: raiz.bajado && !!raiz.voz && raiz.voz.disponible
        Layout.fillWidth: true
        spacing: 10
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.guardar ? qsTr("Queda escrito en la carpeta de la reunión") : qsTr("Guardar también lo que se dice"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
        Toggle { checked: raiz.guardar; onToggled: (si) => raiz.cambiarGuardar(si)
                 Accessible.role: Accessible.CheckBox; Accessible.checked: checked; Accessible.name: qsTr("Guardar también lo que se dice") }
    }
    GlassButton {
        visible: !!raiz.voz && raiz.voz.disponible
        active: !raiz.prendida
        enabled: raiz.prendida ? true : raiz.bajado ? raiz.fuente !== "" : !raiz.bajando
        text: raiz.prendida ? qsTr("Sacar los subtítulos") : raiz.bajado ? qsTr("Poner subtítulos") : raiz.bajando ? qsTr("Bajando…") : qsTr("Bajar")
        onClicked: raiz.prendida ? raiz.apagar() : raiz.bajado ? raiz.prender() : raiz.bajar()
    }
    Item { Layout.fillHeight: true }
}
