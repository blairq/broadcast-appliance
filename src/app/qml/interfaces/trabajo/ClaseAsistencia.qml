// La asistencia: la lista del curso se pega una vez y se marca con un toque. A los que entran desde su
// casa los marca la ventana (Maestros.qml, presenteDesdeCasa); acá quedan los que entraron con otro nombre.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var padronVm: Studio.evento.padronVm
    readonly property var ventana: Window.window
    readonly property var todos: Array.from(padronVm.padron)
    /// Los «‹Alumno 1›» que trae la plantilla no son alumnos.
    readonly property var deMuestra: todos.filter(p => /^[‹<]/.test(p.nombre))
    readonly property var gente: todos.filter(p => !/^[‹<]/.test(p.nombre)).sort((a, b) => a.nombre.localeCompare(b.nombre))
    readonly property var presentes: gente.filter(p => p.estado === "llego")
    readonly property var enCasa: presentes.filter(p => deCasa(p))
    property bool pegando: false
    dato: gente.length === 0 ? "" : enCasa.length > 0 ? qsTr("%1 de %2 · %3 en su casa").arg(presentes.length).arg(gente.length).arg(enCasa.length)
                                                     : qsTr("%1 de %2").arg(presentes.length).arg(gente.length)

    function deCasa(p) { return p.canal === "online" || (p.canal === "sin_definir" && p.porDonde === "lobby") }
    function marcar(p, enCasa) {
        padronVm.cambiarAsistente(p.id, { canal: enCasa ? "online" : "presencial" })
        padronVm.acreditar(p.id, enCasa ? "lobby" : "mostrador")
    }
    function desmarcar(p) { padronVm.cambiarAsistente(p.id, { estado: "invitado", canal: "sin_definir" }) }
    /// Un nombre por renglón. Sirve lo copiado de una planilla: se toma la primera columna con letras, sin el número de orden.
    function leerLista(texto) {
        const nombres = []
        for (const renglon of texto.split(/\r?\n/)) {
            const celda = renglon.split(/\t|;/).map(c => c.trim()).find(c => /[^\d\s.,)\-]/.test(c)) || ""
            const nombre = celda.replace(/^\d+\s*[.)\-]?\s*/, "").replace(/\s+/g, " ").trim()
            if (nombre !== "" && !nombres.includes(nombre)) nombres.push(nombre)
        }
        return nombres
    }
    function usarLista(texto) {
        const ya = gente.map(p => p.nombre), nuevos = leerLista(texto).filter(n => !ya.includes(n))
        if (nuevos.length === 0) return
        for (const p of deMuestra) padronVm.quitarAsistente(p.id)
        for (const n of nuevos) padronVm.anotar({ nombre: n, papel: "publico", canal: "sin_definir" })
        pegando = false
        Studio.notify(qsTr("Se sumaron %n alumno a la lista", "", nuevos.length), "ok")
        ventana.marcarConectados()
    }
    /// Los mismos alumnos, sin lo de la clase anterior (la hora de llegada solo se borra anotándolos de nuevo).
    function empezarDeCero() {
        const antes = gente
        for (const p of antes) {
            padronVm.quitarAsistente(p.id)
            padronVm.anotar({ nombre: p.nombre, papel: p.papel, contacto: p.contacto, nota: p.nota, canal: "sin_definir" })
        }
        if (ventana.oficio) ventana.enLaClase("reiniciar")
        ventana.marcarConectados()
    }
    /// Para preceptoría: columnas separadas con tabulador, que se pegan en una planilla o en un mensaje.
    function planilla() {
        const filas = [[Qt.formatDate(new Date(), "yyyy-MM-dd"), Studio.evento.guionVm.guion.nombre || ""].join("\t")]
        for (const p of gente)
            filas.push([p.nombre, p.estado !== "llego" ? qsTr("Ausente") : deCasa(p) ? qsTr("Presente (en su casa)") : qsTr("Presente"),
                        p.estado === "llego" && p.llegoMs > 0 ? Qt.formatTime(new Date(p.llegoMs), "HH:mm") : ""].join("\t"))
        return filas.join("\n")
    }

    // Pegar la lista: lo primero que se ve si todavía no hay ninguna.
    Item {
        visible: raiz.pegando || raiz.gente.length === 0
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 230
        Text {
            id: explica
            anchors { left: parent.left; right: parent.right; top: parent.top }
            wrapMode: Text.WordWrap
            text: qsTr("Pegá la lista del curso, un nombre por renglón. Sirve copiada de una planilla. Los nombres quedan en esta computadora: no salen en la página.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        ScrollView {
            anchors { left: parent.left; right: parent.right; top: explica.bottom; bottom: acepta.top; topMargin: 10; bottomMargin: 10 }
            TextArea {
                id: pegado
                objectName: "listaDelCurso"
                color: Theme.text; placeholderTextColor: Theme.textFaint
                placeholderText: qsTr("Acosta, Lucía\nBenítez, Tomás\n…")
                font { family: Theme.font; pixelSize: 15 }
                background: Rectangle { radius: Theme.redondeo(12); color: Theme.hueco(0.3); border.color: pegado.activeFocus ? Theme.accent : Theme.glassBorder }
                Accessible.name: qsTr("La lista del curso")
            }
        }
        RowLayout {
            id: acepta
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            readonly property int cuantos: raiz.leerLista(pegado.text).length
            GlassButton { active: true; enabled: parent.cuantos > 0
                          text: parent.cuantos > 0 ? qsTr("Usar esta lista (%1)").arg(parent.cuantos) : qsTr("Usar esta lista")
                          onClicked: { raiz.usarLista(pegado.text); pegado.clear() } }
            GlassButton { visible: raiz.gente.length > 0; text: qsTr("Cancelar"); onClicked: raiz.pegando = false }
            Item { Layout.fillWidth: true }
        }
    }

    // En un paso, el título lo pone la ventana y la cuenta va acá.
    Text { visible: raiz.titulo === "" && raiz.dato !== ""; text: raiz.dato; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
    // Quién entró con un nombre que no está en la lista: se elige quién es.
    Repeater {
        model: raiz.pegando || raiz.gente.length === 0 ? [] : raiz.ventana.sinReconocer
        delegate: Rectangle {
            id: suelto
            required property string modelData
            Layout.fillWidth: true
            implicitHeight: 50
            radius: Theme.redondeo(12)
            color: Qt.alpha(Theme.amber, 0.16)
            RowLayout {
                anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                spacing: 8
                Text { Layout.fillWidth: true; elide: Text.ElideRight; wrapMode: Text.Wrap; maximumLineCount: 2; textFormat: Text.PlainText
                       text: qsTr("«%1» entró desde su casa. ¿Quién es?").arg(suelto.modelData); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                ComboBox {
                    Layout.preferredWidth: 180
                    readonly property var faltan: raiz.gente.filter(p => p.estado !== "llego")
                    model: [qsTr("Elegir de la lista")].concat(faltan.map(p => p.nombre))
                    onActivated: (i) => { if (i > 0) { raiz.ventana.esAlumno(suelto.modelData, faltan[i - 1].nombre); raiz.marcar(faltan[i - 1], true) } }
                }
            }
        }
    }
    ListView {
        visible: !raiz.pegando && raiz.gente.length > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 4
        model: raiz.gente
        ScrollBar.vertical: ScrollBar {}
        // La lista se rearma con cada marca: que no salte al principio.
        property real estaba: 0
        onContentYChanged: if (moving || count > 0 && contentY > 0) estaba = contentY
        onModelChanged: Qt.callLater(() => contentY = Math.max(0, Math.min(estaba, contentHeight - height)))
        delegate: Rectangle {
            id: fila
            required property var modelData
            required property int index
            readonly property bool vino: modelData.estado === "llego"
            readonly property bool casa: vino && raiz.deCasa(modelData)
            width: ListView.view.width
            height: 48
            radius: Theme.redondeo(12)
            color: vino ? Qt.alpha(Theme.ok, 0.14) : Theme.velo(0.04)
            RowLayout {
                anchors { fill: parent; leftMargin: 14; rightMargin: 12 }
                spacing: 8
                Text { text: fila.index + 1; color: Theme.textFaint; font { family: Theme.font; pixelSize: 13 } Layout.preferredWidth: 22 }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.modelData.nombre
                       color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                GlassButton { text: qsTr("En el aula"); compact: true; letra: 13; active: fila.vino && !fila.casa; activeColor: Theme.ok
                              onClicked: active ? raiz.desmarcar(fila.modelData) : raiz.marcar(fila.modelData, false) }
                GlassButton { text: qsTr("En su casa"); compact: true; letra: 13; active: fila.casa; activeColor: Theme.ok
                              onClicked: active ? raiz.desmarcar(fila.modelData) : raiz.marcar(fila.modelData, true) }
            }
        }
    }
    Flow {
        visible: !raiz.pegando && raiz.gente.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Los demás están en el aula"); active: true; enabled: raiz.presentes.length < raiz.gente.length
                      onClicked: raiz.gente.filter(p => p.estado !== "llego").forEach(p => raiz.marcar(p, false)) }
        GlassButton { text: qsTr("Copiar para preceptoría"); onClicked: { Studio.copiar(raiz.planilla()); Studio.notify(qsTr("Asistencia copiada: pegala en la planilla o en un mensaje"), "ok") } }
        GlassButton { text: qsTr("Sumar alumnos"); onClicked: raiz.pegando = true }
        GlassButton { text: qsTr("Empezar de cero"); enabled: raiz.presentes.length > 0
                      onClicked: raiz.ventana.confirm({ title: qsTr("¿Tomar la asistencia de nuevo?"),
                          text: qsTr("La lista queda igual, todos vuelven a figurar ausentes y los temas empiezan desde el primero. Si necesitás la asistencia de hoy, copiala antes."),
                          accept: qsTr("Empezar de cero"), reject: qsTr("Cancelar"), action: () => raiz.empezarDeCero() }) }
    }
}
