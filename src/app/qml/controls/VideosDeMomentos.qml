// El video de un momento, para la familia: se separa de la grabación donde quedó anotado que empezó
// (oficio/Cancionero, `cortes`; corta Studio.cortador, sin tocar la grabación). El minuto es el del toque
// de quien pasa las letras, que puede llegar tarde: por eso se corrige antes de separar, y también se
// puede escribir uno que nadie marcó. Los minutos se cuentan desde que empezó la grabación.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: vm
    readonly property Rutas rutas: Rutas { }
    readonly property var cortador: Studio.cortador
    readonly property var vista: Studio.oficio && Studio.oficio.vista ? Studio.oficio.vista.privado || ({}) : ({})
    readonly property var todos: Array.from(vista.cortes || [])
    /// Los cantos casi nunca se piden: se ven aparte.
    property bool conCantos: false
    readonly property var cortes: conCantos ? todos : todos.filter(c => c.tipo !== "canto")
    property string error: ""
    function hacer(accion, datos) { error = String(Studio.oficio.hacer(accion, Object.assign({ sinDeshacer: true }, datos)) || ""); return error === "" }

    /// «12:30» o «1:02:30» en segundos; -1 si no se entiende.
    function segundos(texto) {
        const m = /^\s*(?:(\d+):)?(\d+):([0-5]?\d)\s*$/.exec(texto)
        return m ? (+(m[1] || 0) * 60 + +m[2]) * 60 + +m[3] : -1
    }
    function poner(c, desde, hasta) {
        desde = Math.max(0, desde)
        if (hasta > 0 && hasta <= desde) { error = qsTr("El final va después del principio."); return }
        hacer("ajustar", { id: c.id, desde: desde, hasta: hasta })
    }
    /// El nombre lleva la fecha.
    function separar(c) {
        const titulo = (c.titulo || qsTr("Momento")) + " " + Qt.formatDate(new Date(c.graba), "yyyy-MM-dd")
        error = String(cortador.cortar(idDe(c), c.archivo, c.desde, c.hasta, titulo, qsTr("Para la familia")) || "")
    }
    // Los números de los momentos vuelven a empezar en cada celebración.
    function idDe(c) { return c.id + "-" + c.graba }
    /// Lo que ya se separó otro día.
    readonly property string firma: visible ? todos.map(c => idDe(c) + c.archivo).join("|") : ""
    onFirmaChanged: if (firma !== "") cortador.recordar(todos.map(c => ({ id: idDe(c), archivo: c.archivo })))
    spacing: 8

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; textFormat: Text.PlainText; font { family: Theme.font; pixelSize: 14 } }
    component Minuto: TextField {
        Layout.preferredWidth: 88; implicitHeight: 34
        horizontalAlignment: Text.AlignHCenter
        font { family: Theme.font; pixelSize: 15 }
    }
    /// Una punta del video: se escribe el minuto o se corre de a poco.
    component Punta: RowLayout {
        id: pu
        property string texto
        property int valor: 0      ///< en segundos; 0 en el final = hasta que termina la grabación
        property bool alFinal: false
        signal puesto(int seg)
        spacing: 4
        Text { Layout.preferredWidth: 62; text: pu.texto; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Repeater {
            model: [-15, -1]
            GlassButton { required property int modelData; compact: true; enabled: pu.valor > 0; text: String(modelData).replace("-", "−") + " s"; Accessible.name: pu.texto + ": " + text; onClicked: pu.puesto(pu.valor + modelData) }
        }
        Minuto {
            text: pu.alFinal && pu.valor === 0 ? "" : Theme.mmss(pu.valor)
            placeholderText: pu.alFinal ? qsTr("el final") : "00:00"
            Accessible.name: pu.texto
            onEditingFinished: {
                const s = text.trim() === "" && pu.alFinal ? 0 : vm.segundos(text)
                if (s >= 0 && s !== pu.valor) pu.puesto(s)
                text = Qt.binding(() => pu.alFinal && pu.valor === 0 ? "" : Theme.mmss(pu.valor))
            }
        }
        Repeater {
            model: [1, 15]
            GlassButton { required property int modelData; compact: true; enabled: !pu.alFinal || pu.valor > 0; text: "+" + modelData + " s"; Accessible.name: pu.texto + ": " + text; onClicked: pu.puesto(pu.valor + modelData) }
        }
    }

    Text {
        visible: vm.error !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: vm.error; color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
        Accessible.role: Accessible.AlertMessage; Accessible.name: text
    }
    Rotulo {
        visible: vm.cortes.length === 0
        text: qsTr("Nadie marcó un momento. Buscalo en la grabación y escribí acá abajo en qué minuto empieza y en cuál termina.")
    }
    Repeater {
        // La cantidad: al corregir un minuto no se rearma la lista y no se pierde el campo.
        model: vm.cortes.length
        delegate: Rectangle {
            id: una
            required property int index
            readonly property var c: vm.cortes[index] || ({ id: "", titulo: "", desde: 0, hasta: 0, archivo: "", graba: 0 })
            readonly property var t: vm.cortador.trabajos[vm.idDe(c)] || ({ estado: "", ruta: "", error: "" })
            readonly property bool haciendo: t.estado === "espera" || t.estado === "cortando"
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 24; radius: Theme.redondeo(12)
            color: Theme.velo(0.05)
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 6
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: una.c.titulo || qsTr("Momento"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                Flow {
                    Layout.fillWidth: true; spacing: 8
                    GlassButton { visible: una.t.estado === "listo"; text: qsTr("Mostrar el video"); onClicked: Qt.openUrlExternally(vm.rutas.url(una.t.ruta)) }
                    GlassButton { visible: una.t.estado === "listo"; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally(vm.rutas.url(vm.cortador.carpetaDe(vm.idDe(una.c)))) }
                    GlassButton { text: una.t.estado === "listo" ? qsTr("Separar de nuevo") : qsTr("Separar"); active: una.t.estado === ""; enabled: !una.haciendo; onClicked: vm.separar(una.c) }
                }
                Rotulo {
                    visible: text !== ""
                    text: una.t.estado === "error" ? una.t.error
                          : una.haciendo ? qsTr("Separando…")
                          : una.t.estado === "listo" ? qsTr("Listo. Está en la carpeta «Para la familia», al lado de la grabación.") : ""
                    color: una.t.estado === "error" ? Theme.warn : una.t.estado === "listo" ? Theme.legible(Theme.ok) : Theme.textDim
                }
                Rotulo {
                    visible: una.c.tapado === true
                    text: qsTr("Una parte se tapó y así quedó grabada: en el video se ve la placa y no se oye nada.")
                    color: Theme.warn
                }
                Flow {
                    visible: !una.haciendo
                    Layout.fillWidth: true; spacing: 16
                    Punta { texto: qsTr("Empieza"); valor: una.c.desde; onPuesto: (s) => vm.poner(una.c, s, una.c.hasta) }
                    Punta { texto: qsTr("Termina"); alFinal: true; valor: una.c.hasta; onPuesto: (s) => vm.poner(una.c, una.c.desde, s) }
                }
            }
        }
    }
    GlassButton {
        visible: vm.todos.some(c => c.tipo === "canto")
        text: vm.conCantos ? qsTr("Sin los cantos") : qsTr("Ver también los cantos")
        onClicked: vm.conCantos = !vm.conCantos
    }

    // --- Uno que nadie marcó -------------------------------------------------------------------------
    Text { Layout.topMargin: 6; text: qsTr("Otro momento"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
    RowLayout {
        Layout.fillWidth: true; spacing: 8
        TextField { id: nuevo; Layout.fillWidth: true; implicitHeight: 34; font { family: Theme.font; pixelSize: 15 } placeholderText: qsTr("Cómo se llama"); Accessible.name: placeholderText }
        Minuto { id: desde; placeholderText: "12:30"; Accessible.name: qsTr("Empieza") }
        Text { text: qsTr("a"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Minuto { id: hasta; placeholderText: "15:00"; Accessible.name: qsTr("Termina") }
        GlassButton {
            text: qsTr("Sumar")
            enabled: nuevo.text.trim() !== "" && vm.segundos(desde.text) >= 0 && vm.segundos(hasta.text) > vm.segundos(desde.text)
            onClicked: if (vm.hacer("marcar", { titulo: nuevo.text.trim(), desde: vm.segundos(desde.text), hasta: vm.segundos(hasta.text) })) { nuevo.clear(); desde.clear(); hasta.clear() }
        }
    }
    Rotulo { text: qsTr("El minuto se cuenta desde que empezó la grabación. Antes de mandarlo, mirá que no se vea a nadie que pidió no salir. Si el video no entra en un mensaje, pasalo en un pendrive o subilo a YouTube como «No listado».") }
    Rotulo {
        readonly property var cuidado: (Array.from(Studio.salidas.filasLista || []).find(s => s.id === "principal") || {}).cuidado || ({})
        visible: cuidado.modo === "tapar" && cuidado.grabacion !== true
        text: qsTr("En la transmisión las caras salieron tapadas, pero en este video se ven: sale de la grabación, que quedó sin tapar.")
    }
}
