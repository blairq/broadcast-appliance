// La lista de miembros: se copia de la planilla y se pega. Se puede volver a pegar corregida: quien ya
// estaba conserva su código, su poder y si llegó.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var miembros: p.miembros || []
    readonly property int poderes: miembros.filter(m => m.apoderado !== "").length
    property string error: ""
    property string hecho: ""
    property bool pegando: false
    property bool viendo: false ///< se muestra lo que se entendió de la planilla, antes de aceptarla
    readonly property var previa: p.previa || null
    readonly property var parecidos: miembros.filter(m => (m.parecido || "") !== "")
    function hacer(que, datos) { error = Studio.oficio.hacer(que, datos); return error === "" }
    readonly property bool cargando: pegando || miembros.length === 0
    spacing: 12
    function guardar(cual) {
        const r = Studio.oficio.guardarArchivo(cual)
        hecho = r ? qsTr("Quedó en la carpeta de la asamblea: %1").arg(r) : ""
        error = r ? "" : qsTr("No se pudo guardar.")
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: raiz.cargando
        text: qsTr("Copiá la lista de tu planilla y pegala acá, una persona por línea. Si trae títulos (Unidad, Nombre, Coeficiente, Correo, Debe), el orden de las columnas no importa.")
        color: Theme.text; font { family: Theme.font; pixelSize: 15 }
    }
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: 200
        visible: raiz.cargando
        TextArea {
            id: texto
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("1.º A; García, Marta; 4,25\n1.º B; Pérez, Juan; 3,80")
            font { family: Theme.font; pixelSize: 15 }
            wrapMode: TextEdit.NoWrap
            leftPadding: 14; topPadding: 12
            onTextChanged: raiz.viendo = false
            Accessible.name: qsTr("La lista")
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: texto.activeFocus ? 2 : 1; color: texto.activeFocus ? Theme.text : Theme.glassBorder } }
        }
    }
    Rectangle { // lo que se entendió: cuántos, qué columna es qué y las primeras filas
        visible: raiz.cargando && raiz.viendo && !!raiz.previa
        Layout.fillWidth: true
        implicitHeight: entendi.implicitHeight + 24; radius: Theme.redondeo(12)
        color: Qt.alpha(Theme.amber, 0.12); border.color: Qt.alpha(Theme.amber, 0.6)
        ColumnLayout {
            id: entendi
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
            spacing: 6
            readonly property var v: raiz.previa || ({})
            readonly property var nombres: ({ unidad: qsTr("unidad"), nombre: qsTr("nombre"), coeficiente: qsTr("coeficiente"), contacto: qsTr("contacto"), debe: qsTr("debe") })
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                   text: qsTr("Entendí %1 personas.").arg(entendi.v.cuantos || 0) + " " + (entendi.v.titulos ? qsTr("La primera fila son los títulos.") : qsTr("No trae títulos: las columnas van por orden.")) }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 14 }
                   text: Array.from(entendi.v.columnas || []).map(c => qsTr("columna %1: %2").arg(c.columna).arg(entendi.nombres[c.que] || c.que)).join(" · ") }
            Repeater {
                model: entendi.v.primeras || []
                Text { required property var modelData; Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                       text: [modelData.unidad, modelData.nombre, modelData.coeficiente > 0 ? Number(modelData.coeficiente).toLocaleString(Qt.locale(), "f", 2) : ""].filter(t => t !== "").join(" · ") }
            }
            Text { visible: entendi.v.sinCoeficiente !== 0; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 14 }
                   text: entendi.v.sinCoeficiente === -1 ? qsTr("No encontré la columna del coeficiente: si no la agregás, se vota uno por persona.") : qsTr("De las primeras, %1 no tienen coeficiente.").arg(entendi.v.sinCoeficiente) }
        }
    }
    RowLayout {
        visible: raiz.cargando
        spacing: 8
        GlassButton {
            implicitHeight: 46; radius: Theme.redondeo(14); letra: 16; active: true; enabled: texto.text.trim() !== ""
            text: raiz.viendo ? qsTr("Sí, cargarla así") : raiz.miembros.length > 0 ? qsTr("Reemplazar la lista") : qsTr("Cargar la lista")
            onClicked: {
                if (!raiz.viendo) { // primero se muestra qué se entendió
                    raiz.error = Studio.oficio.hacer("cargar", { texto: texto.text, probar: true, sinDeshacer: true })
                    raiz.viendo = raiz.error === ""
                    return
                }
                raiz.error = Studio.oficio.hacer("cargar", { texto: texto.text })
                if (raiz.error === "") { texto.clear(); raiz.pegando = false; raiz.viendo = false }
            }
        }
        GlassButton { implicitHeight: 46; radius: Theme.redondeo(14); visible: raiz.miembros.length > 0; text: qsTr("Dejarla como está"); onClicked: { raiz.pegando = false; raiz.error = "" } }
    }
    BotonDeshacer { visible: enabled && !raiz.cargando }
    AsambleaAvisos { error: raiz.error; avisos: (raiz.p.avisos || []).filter(a => a.que !== "repetidos") }
    Rectangle { // un nombre dos veces: una persona con dos unidades, o dos personas. Se pregunta de a uno.
        visible: raiz.parecidos.length > 0 && !raiz.cargando
        Layout.fillWidth: true
        implicitHeight: repite.implicitHeight + 24; radius: Theme.redondeo(12)
        color: Qt.alpha(Theme.amber, 0.12); border.color: Qt.alpha(Theme.amber, 0.6)
        ColumnLayout {
            id: repite
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
            spacing: 8
            readonly property var m: raiz.parecidos[0] || ({})
            readonly property var otra: raiz.miembros.find(x => x.id === m.parecido) || ({})
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                   text: qsTr("%1 figura dos veces: %2 y %3. ¿Es la misma persona?").arg(parent.m.nombre || "").arg(parent.otra.unidad || "—").arg(parent.m.unidad || "—") }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { implicitHeight: 40; text: qsTr("Sí, vota por las dos"); onClicked: raiz.hacer("misma_persona", { id: repite.m.id, de: repite.m.parecido }) }
                GlassButton { implicitHeight: 40; text: qsTr("No, son dos personas"); onClicked: raiz.hacer("misma_persona", { id: repite.m.id, de: "" }) }
                GlassButton { visible: raiz.parecidos.length > 1; implicitHeight: 40; text: qsTr("Todos los repetidos (%1) son la misma persona").arg(raiz.parecidos.length); onClicked: raiz.hacer("misma_persona", { todos: true }) }
            }
        }
    }
    RowLayout {
        visible: !raiz.cargando
        Layout.fillWidth: true
        spacing: 28
        component Numero: ColumnLayout {
            property string cuanto: ""
            property string que: ""
            spacing: 0
            Text { text: parent.cuanto; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 38; weight: Font.Bold } }
            Text { text: parent.que; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        }
        Numero { cuanto: raiz.miembros.length; que: qsTr("en la lista") }
        Numero { cuanto: raiz.poderes; que: qsTr("dieron poder") }
        Numero { visible: raiz.p.coeficientes === true; cuanto: Number(raiz.p.suma || 0).toLocaleString(Qt.locale(), "f", 2); que: qsTr("suman los coeficientes") }
        Item { Layout.fillWidth: true }
    }
    Flow {
        visible: !raiz.cargando
        Layout.fillWidth: true
        spacing: 8
        GlassButton { implicitHeight: 42; text: qsTr("Pegar la lista corregida"); onClicked: raiz.pegando = true }
        GlassButton { implicitHeight: 42; text: qsTr("Planilla para firmar en papel"); onClicked: raiz.guardar("planilla") }
        GlassButton { implicitHeight: 42; text: qsTr("Papelitos con el código"); onClicked: raiz.guardar("codigos") }
        GlassButton {
            implicitHeight: 42; text: qsTr("Estoy ensayando")
            visible: !raiz.p.ensayo && !raiz.p.constituida
            onClicked: raiz.hacer("ensayo", { si: true })
        }
        GlassButton {
            implicitHeight: 42; text: qsTr("Borrar las llegadas del ensayo")
            visible: raiz.p.ensayo === true
            onClicked: ApplicationWindow.window.confirm({ title: qsTr("Borrar las llegadas del ensayo"), accept: qsTr("Borrar"), reject: qsTr("Dejarlas"),
                text: qsTr("Todos vuelven a faltar y se borran los resultados. Quedan la lista, los poderes, las reglas y los asuntos."),
                action: () => { raiz.hacer("todos_afuera", {}) } })
        }
        GlassButton {
            implicitHeight: 42; text: qsTr("No es un ensayo")
            visible: raiz.p.ensayo === true
            // Con votos, lo mejor es borrar el ensayo y empezar limpio; si igual era la asamblea, el acta dice qué se votó y qué se cambió.
            onClicked: ApplicationWindow.window.confirm({ title: qsTr("No es un ensayo"), accept: qsTr("Es la asamblea"), reject: qsTr("Sigo ensayando"),
                text: raiz.p.ensayoConVotos ? qsTr("El ensayo ya tiene votos. Lo mejor es «Borrar las llegadas del ensayo» y empezar limpio. Si igual era la asamblea, todo queda y el acta dice qué se votó y qué se cambió mientras era ensayo.")
                                            : qsTr("Lo que ya se marcó queda, y desde ahora no se puede borrar."),
                action: () => { raiz.hacer("ensayo", { si: false, insistir: raiz.p.ensayoConVotos === true }) } })
        }
    }
    Text { visible: raiz.p.ensayo === true && !raiz.cargando; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
           text: qsTr("Estás ensayando: marcá llegadas y voten para probar. Al terminar se borra, y quedan la lista, los poderes, las reglas y los asuntos.") }
    AsambleaCelular { visible: !raiz.cargando }
    Text { visible: raiz.hecho !== ""; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; text: raiz.hecho; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    Item { Layout.fillHeight: true } // lo que sobra de alto, abajo
}
