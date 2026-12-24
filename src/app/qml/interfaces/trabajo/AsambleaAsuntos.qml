// Los asuntos: qué se trata, con qué mayoría y cómo salió. Se arma antes; durante la asamblea, tocar uno
// lo pone a tratar. Con `editar`, los campos de cada uno.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista || ({})
    readonly property var p: v.privado || ({})
    readonly property var asuntos: p.asuntos || []
    /// En «Preparar» se editan; en la pantalla de trabajo, no (hay que poder tocarlos sin miedo).
    property bool editar: true
    property string abierto: ""
    property string error: ""
    readonly property var mayorias: [ { t: qsTr("Más a favor que en contra"), v: "simple" }, { t: qsTr("Más de la mitad de los presentes"), v: "absoluta" }, { t: qsTr("Más de la mitad de todos"), v: "absoluta_miembros" },
        { t: qsTr("Dos tercios de los presentes"), v: "dos_tercios_presentes" }, { t: qsTr("Dos tercios de todos"), v: "dos_tercios_miembros" },
        { t: qsTr("Tres cuartos de los presentes"), v: "tres_cuartos_presentes" }, { t: qsTr("Tres cuartos de todos"), v: "tres_cuartos_miembros" },
        { t: qsTr("Todos los presentes"), v: "unanimidad_presentes" }, { t: qsTr("Todos los miembros"), v: "unanimidad_miembros" } ]
    /// Al que se está tratando le falta la votación: pasar a otro lo deja sin resolver.
    readonly property var actual: asuntos.find(a => a.estado === "actual") || null
    function tratar(a) {
        if (!actual || actual.id === a.id || actual.tipo === "informe") { if (!actual || actual.id !== a.id) hacer("tratar", { id: a.id }); return }
        ApplicationWindow.window.confirm({ title: qsTr("«%1» todavía no se votó").arg(actual.titulo), accept: qsTr("Dejarlo para después"), reject: qsTr("Seguir con ese"),
            text: qsTr("Vuelve a quedar pendiente y se pasa a «%1».").arg(a.titulo), action: () => { hacer("tratar", { id: a.id, dejar: true }) } })
    }
    function hacer(que, datos) { error = Studio.oficio.hacer(que, datos); return error === "" }
    function comoSale(a) { return a.tipo === "informe" ? qsTr("Se informa, no se vota") : (a.tipo === "eleccion" ? qsTr("Elección") : (mayorias.find(m => m.v === a.mayoria) || mayorias[0]).t) + (a.secreta ? ", " + qsTr("secreta") : "") }
    titulo: qsTr("Asuntos")
    dato: asuntos.length > 0 ? qsTr("%1 de %2").arg(asuntos.filter(a => a.estado === "votado" || a.estado === "tratado").length).arg(asuntos.length) : ""

    RowLayout {
        visible: raiz.editar
        Layout.fillWidth: true
        spacing: 8
        TextField {
            id: nuevo
            Layout.fillWidth: true
            implicitHeight: 46; leftPadding: 14
            color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("¿Se aprueba el balance?")
            font { family: Theme.font; pixelSize: 16 }
            Accessible.name: qsTr("Un asunto nuevo")
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: nuevo.activeFocus ? 2 : 1; color: nuevo.activeFocus ? Theme.text : Theme.glassBorder } }
            onAccepted: agregar.clicked()
        }
        GlassButton { id: agregar; implicitHeight: 46; radius: Theme.redondeo(12); letra: 15; active: true; enabled: nuevo.text.trim() !== ""; text: qsTr("Agregar")
                      onClicked: if (nuevo.text.trim() !== "" && raiz.hacer("asunto", { titulo: nuevo.text })) nuevo.clear() }
    }
    AsambleaAvisos { error: raiz.error }
    Vacio { visible: raiz.asuntos.length === 0; texto: raiz.editar ? qsTr("Escribí cada asunto como se va a leer en el teléfono de los que votan.") : qsTr("No hay asuntos. Se cargan en el paso «Asuntos».") }
    Item { visible: raiz.asuntos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: raiz.editar ? 260 : 120
        visible: count > 0
        clip: true; spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        model: raiz.asuntos
        delegate: Rectangle {
            id: fila
            required property var modelData
            required property int index
            readonly property var a: modelData
            readonly property bool ahora: a.estado === "actual"
            readonly property bool detalle: raiz.editar && raiz.abierto === a.id
            readonly property color letra: ahora ? Theme.sobre(Theme.destacado) : Theme.text
            width: ListView.view.width - (raiz.editar ? 10 : 0)
            height: cuerpo.implicitHeight + 20
            radius: Theme.redondeo(12)
            color: ahora ? Theme.destacado : Theme.panel
            border { width: activeFocus ? 2 : ahora ? 0 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button; Accessible.name: a.titulo
            Accessible.onPressAction: tocar()
            Keys.onReturnPressed: tocar()
            function tocar() {
                if (raiz.editar) raiz.abierto = detalle ? "" : a.id
                else if (a.estado !== "votado") raiz.tratar(a)
            }
            MouseArea { width: parent.width; height: cabeza.height + 20; cursorShape: Qt.PointingHandCursor; onClicked: fila.tocar() }
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10; leftMargin: 14; rightMargin: 14 }
                spacing: 10
                RowLayout {
                    id: cabeza
                    Layout.fillWidth: true
                    spacing: 10
                    Text { text: fila.index + 1; color: fila.letra; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold } }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 1
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: raiz.editar ? 4 : 2; elide: Text.ElideRight; textFormat: Text.PlainText
                               text: fila.a.titulo; color: fila.letra; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                               text: fila.ahora ? qsTr("Ahora") : fila.a.resultado || raiz.comoSale(fila.a)
                               color: fila.ahora ? fila.letra : fila.a.veredicto === "aprobado" || fila.a.veredicto === "elegido" ? Theme.ok : fila.a.veredicto === "rechazado" ? Theme.live : Theme.textDim
                               font { family: Theme.font; pixelSize: 13; weight: fila.a.resultado ? Font.DemiBold : Font.Normal } }
                    }
                }
                Loader { Layout.fillWidth: true; active: fila.detalle; visible: active; sourceComponent: detalles; onLoaded: item.a = Qt.binding(() => fila.a) }
            }
        }
    }
    Component {
        id: detalles
        ColumnLayout {
            id: d
            property var a: ({})
            spacing: 14
            /// Lo votado no se cambia: se anula y se vota de nuevo. Lo que se dijo se puede seguir escribiendo.
            readonly property bool cerrado: !!a.votacion
            function poner(x) { raiz.hacer("asunto", Object.assign({ id: a.id }, x)) }
            Text { visible: d.cerrado; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                   text: qsTr("Ya se votó y quedó cerrado. Si algo estuvo mal, anulá la votación con un motivo en la pantalla de la asamblea y voten de nuevo.") }
            AsambleaCampo { visible: d.cerrado; nombre: qsTr("Lo que se dijo, para el acta"); valor: d.a.notas || ""; onGuardado: (t) => d.poner({ notas: t }) }
            AsambleaCampo { visible: !d.cerrado; nombre: qsTr("Lo que se vota, como lo van a leer"); valor: d.a.titulo || ""; onGuardado: (t) => { if (t.trim() !== "") d.poner({ titulo: t }) } }
            AsambleaCampo { visible: !d.cerrado; nombre: qsTr("Explicación para el acta"); valor: d.a.texto || ""; onGuardado: (t) => d.poner({ texto: t }) }
            AsambleaElegir { visible: !d.cerrado; pregunta: qsTr("¿Qué se hace con esto?"); valor: d.a.tipo
                             opciones: [ { t: qsTr("Se aprueba o no"), v: "propuesta" }, { t: qsTr("Se elige a alguien"), v: "eleccion" }, { t: qsTr("Solo se informa"), v: "informe" } ]
                             onElegido: (v) => d.poner({ tipo: v }) }
            AsambleaCampo { visible: !d.cerrado && d.a.tipo === "eleccion"; nombre: qsTr("Candidatos, separados por punto y coma (;). Hasta nueve: «En blanco» se agrega solo."); valor: d.a.tipo === "eleccion" ? Array.from(d.a.candidatos || []).join("; ") : ""
                            // Con punto y coma, «García, Marta» queda entera; sin ninguno, vale la coma.
                            onGuardado: (t) => d.poner({ opciones: t.split(t.indexOf(";") >= 0 ? ";" : ",").map(x => x.trim()).filter(x => x !== "") }) }
            AsambleaElegir { visible: !d.cerrado && d.a.tipo === "propuesta"; pregunta: qsTr("¿Con qué se aprueba?"); valor: d.a.mayoria; opciones: raiz.mayorias; onElegido: (v) => d.poner({ mayoria: v }) }
            AsambleaElegir { visible: !d.cerrado && d.a.tipo !== "informe"; pregunta: qsTr("¿Se sabe qué votó cada uno?"); valor: d.a.secreta === true
                             opciones: [ { t: qsTr("Sí, va al acta"), v: false }, { t: qsTr("No, es secreta"), v: true } ]
                             nota: d.a.secreta ? qsTr("En el acta queda quién votó, pero no qué.") : ""
                             onElegido: (v) => d.poner({ secreta: v }) }
            RowLayout {
                spacing: 6
                GlassButton { implicitHeight: 38; text: qsTr("Subir"); onClicked: raiz.hacer("mover", { id: d.a.id, lugares: -1 }) }
                GlassButton { implicitHeight: 38; text: qsTr("Bajar"); onClicked: raiz.hacer("mover", { id: d.a.id, lugares: 1 }) }
                GlassButton { implicitHeight: 38; visible: !d.cerrado; text: qsTr("Quitar"); onClicked: raiz.hacer("quitar", { id: d.a.id }) }
            }
        }
    }
}
