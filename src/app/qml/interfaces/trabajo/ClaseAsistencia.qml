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
    /// Los «‹Alumno 1›» que trae una plantilla no son alumnos.
    readonly property var deMuestra: todos.filter(p => /^[‹<]/.test(p.nombre))
    readonly property var gente: Array.from(ventana.alumnos).sort((a, b) => a.nombre.localeCompare(b.nombre))
    readonly property var presentes: gente.filter(p => p.estado === "llego")
    readonly property var enCasa: presentes.filter(p => deCasa(p))
    property bool pegando: false
    /// El alumno que se está corrigiendo (su id).
    property string corrigiendo: ""
    /// Los que marcó «Los demás están en el aula», para deshacerlo.
    property var recienMarcados: []
    dato: gente.length === 0 ? "" : enCasa.length > 0 ? qsTr("%1 de %2 · %3 en su casa").arg(presentes.length).arg(gente.length).arg(enCasa.length)
                                                     : qsTr("%1 de %2").arg(presentes.length).arg(gente.length)

    function deCasa(p) { return p.canal === "online" || (p.canal === "sin_definir" && p.porDonde === "lobby") }
    function marcar(p, enCasa) {
        padronVm.cambiarAsistente(p.id, { canal: enCasa ? "online" : "presencial" })
        padronVm.acreditar(p.id, enCasa ? "lobby" : "mostrador")
    }
    function desmarcar(p) { padronVm.cambiarAsistente(p.id, { estado: "invitado", canal: "sin_definir" }) }
    function marcarLosDemas() {
        const faltan = gente.filter(p => p.estado !== "llego")
        faltan.forEach(p => marcar(p, false))
        recienMarcados = faltan.map(p => p.id)
    }
    function deshacerMarcados() {
        gente.filter(p => recienMarcados.includes(p.id)).forEach(p => desmarcar(p))
        recienMarcados = []
    }

    /// Los nombres que hay en un texto pegado: {nombres, repetidos}. Sirve lo copiado de una planilla: con
    /// encabezado se busca la columna del nombre y la del apellido; sin él, las primeras que parecen un nombre.
    function leerLista(texto) {
        // Letras de cualquier alfabeto («李雷», «Мария», «محمد», «Łukasz»): el motor de QML no conoce \p{L}.
        const letra = (c) => c.toLowerCase() !== c.toUpperCase()
                             || /[\u0590-\u05ff\u0600-\u06ff\u0750-\u077f\u0900-\u0dff\u0e00-\u0eff\u1100-\u11ff\u3040-\u30ff\u3400-\u4dbf\u4e00-\u9fff\uac00-\ud7af\uf900-\ufaff]/.test(c)
        const plano = (t) => Array.from(t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()).map(c => letra(c) ? c : " ").join("").replace(/ +/g, " ").trim()
        const filas = texto.split(/\r?\n/).map(r => r.split(/\t|;/).map(c => c.replace(/\s+/g, " ").trim())).filter(f => f.some(c => c !== ""))
        const esApellido = (c) => /^(apellidos?|surname|last name|family name)$/.test(plano(c))
        const esNombre = (c) => /^(nombres?|first name|given name|name)$/.test(plano(c))
        const esCompleto = (c) => /^(apellidos? y nombres?|nombres? y apellidos?|alumnos?|alumnas?|estudiantes?|alumnos? as?|nombre completo|full name|students?|student name)$/.test(plano(c))
        const titulos = filas.findIndex(f => f.some(c => esApellido(c) || esCompleto(c)) || ((f.length > 1 || filas.length > 1 && f === filas[0]) && f.some(esNombre)))
        let columnas = null
        if (titulos >= 0 && titulos < 6) {
            const f = filas[titulos], completo = f.findIndex(esCompleto), ap = f.findIndex(esApellido), nom = f.findIndex(esNombre)
            columnas = completo >= 0 && ap < 0 ? [completo] : [ap, nom].filter(i => i >= 0)
        }
        // Un nombre: tiene letras, no tiene números (saca «3ro B», el DNI y las fechas) ni es un correo.
        const parece = (c) => /[^\d\s.,()\-]/.test(c) && !/\d/.test(c) && c.indexOf("@") < 0 && plano(c).length > 1 && !/^[MFX]$/i.test(c)
        const sinOrden = (c) => c.replace(/^\d+(?:\s*[.)º°\-]+\s*|\s+)/, "").trim()
        const nombres = [], repetidos = [], descartados = []
        filas.forEach((f, i) => {
            if (titulos >= 0 && i <= titulos) return
            let partes = columnas ? columnas.map(c => sinOrden(f[c] || "")) : f.map(sinOrden).filter(parece).slice(0, 2)
            partes = partes.filter(c => c !== "" && parece(c))
            // «Acosta, Lucía» ya está completo: lo que sigue es otra cosa (el curso, la división).
            if (!columnas && partes.length > 1 && partes[0].indexOf(",") > 0) partes = partes.slice(0, 1)
            const nombre = partes.join(", ")
            const fila = f.filter(c => c !== "").join(" ")
            if (/^(total|cantidad|presentes|ausentes|firma)\b/.test(plano(nombre || fila))) return
            // Lo que no se entendió como nombre se dice: que nadie desaparezca de la lista sin aviso.
            if (nombre === "") { if (plano(fila) !== "") descartados.push(fila); return }
            if (nombres.includes(nombre)) repetidos.push(nombre); else nombres.push(nombre)
        })
        return { nombres: nombres, repetidos: repetidos, descartados: descartados }
    }
    function usarLista(texto) {
        const ya = gente.map(p => p.nombre), nuevos = leerLista(texto).nombres.filter(n => !ya.includes(n))
        pegando = false
        if (nuevos.length === 0) { Studio.notify(qsTr("Esos alumnos ya estaban en la lista"), "info"); return }
        for (const p of deMuestra) padronVm.quitarAsistente(p.id)
        const habia = gente.length > 0
        for (const n of nuevos) padronVm.anotar({ nombre: n, papel: "publico", canal: "sin_definir" })
        // Las familias que confirmaron eran las del curso de antes: con alumnos nuevos, el permiso se vuelve a pedir.
        if (habia && (ventana.conPermiso || ventana.seGraba)) {
            ventana.enLaClase("permiso", { si: false }); ventana.enLaClase("permiso_grabar", { si: false })
            Studio.notify(qsTr("Se sumaron %n alumno a la lista. Volvé a confirmar los permisos en «Si transmitís».", "", nuevos.length), "warn")
        } else Studio.notify(qsTr("Se sumaron %n alumno a la lista", "", nuevos.length), "ok")
        ventana.marcarConectados()
    }
    function corregir(p, nombre) {
        corrigiendo = ""
        if (nombre === "" || nombre === p.nombre) return
        if (padronVm.cambiarAsistente(p.id, { nombre: nombre })) ventana.enLaClase("renombrar_alumno", { de: p.nombre, a: nombre })
    }
    /// Para preceptoría: columnas separadas con tabulador, que se pegan en una planilla o en un mensaje. El día
    /// es el de la asistencia, no el de hoy.
    function planilla() {
        const dia = Qt.formatDate(new Date(ventana.diaAsistencia > 0 ? ventana.diaAsistencia : Date.now()), "yyyy-MM-dd")
        const filas = [[qsTr("Clase"), Studio.evento.guionVm.guion.nombre || ""].join("\t"), [qsTr("Día"), dia].join("\t"), "",
                       [qsTr("Alumno"), qsTr("Asistencia"), qsTr("Hora")].join("\t")]
        for (const p of gente)
            filas.push([p.nombre, p.estado !== "llego" ? qsTr("Ausente") : deCasa(p) ? qsTr("Presente (en su casa)") : qsTr("Presente"),
                        p.estado === "llego" && p.llegoMs > 0 ? Qt.formatTime(new Date(p.llegoMs), "HH:mm") : ""].join("\t"))
        return filas.join("\n")
    }
    function copiarPlanilla() { Studio.copiar(planilla()); Studio.notify(qsTr("Asistencia copiada: pegala en la planilla o en un mensaje"), "ok") }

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
            id: hoja
            anchors { left: parent.left; right: leidos.visible ? parent.horizontalCenter : parent.right; rightMargin: leidos.visible ? 6 : 0; top: explica.bottom; bottom: acepta.top; topMargin: 10; bottomMargin: 10 }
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
        // Lo que se entendió, antes de aceptarlo.
        ListView {
            id: leidos
            readonly property var lista: raiz.leerLista(pegado.text)
            visible: pegado.text.trim() !== ""
            anchors { left: parent.horizontalCenter; leftMargin: 6; right: parent.right; top: hoja.top; bottom: hoja.bottom }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            model: lista.nombres
            header: Text { width: ListView.view.width; bottomPadding: 6; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                           text: leidos.lista.nombres.length === 0 ? qsTr("No se encontró ningún nombre.") : qsTr("Mirá que estén todos y bien escritos:") }
            delegate: Text { required property string modelData; required property int index
                             width: ListView.view.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: (index + 1) + ". " + modelData; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            footer: Text { width: ListView.view.width; topPadding: 6; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                           visible: text !== ""; color: Theme.text; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                           text: [leidos.lista.repetidos.length > 0 ? qsTr("Está dos veces: %1. Si son dos alumnos, escribile el segundo nombre a uno.").arg(leidos.lista.repetidos.join("; ")) : "",
                                  leidos.lista.descartados.length > 0 ? qsTr("No se leyó como nombre: %1. Si es un alumno, escribilo sin números.").arg(leidos.lista.descartados.join("; ")) : ""].filter(t => t !== "").join("\n") }
        }
        RowLayout {
            id: acepta
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            readonly property int cuantos: leidos.lista.nombres.length
            GlassButton { active: true; enabled: parent.cuantos > 0
                          text: parent.cuantos > 0 ? qsTr("Usar esta lista (%1)").arg(parent.cuantos) : qsTr("Usar esta lista")
                          onClicked: { raiz.usarLista(pegado.text); pegado.clear() } }
            GlassButton { visible: raiz.gente.length > 0; text: qsTr("Cancelar"); onClicked: raiz.pegando = false }
            Item { Layout.fillWidth: true }
        }
    }

    // En un paso, el título lo pone la ventana y la cuenta va acá.
    Text { visible: raiz.titulo === "" && raiz.dato !== ""; text: raiz.dato; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
    // La de la otra clase no se pisa ni se copia como si fuera la de hoy: se avisa y se elige.
    Rectangle {
        visible: raiz.ventana.asistenciaVieja && !raiz.pegando
        Layout.fillWidth: true
        implicitHeight: vieja.implicitHeight + 20
        radius: Theme.redondeo(12)
        color: Qt.alpha(Theme.amber, 0.16)
        border { width: 1; color: Theme.amber }
        ColumnLayout {
            id: vieja
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            spacing: 8
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Esta asistencia es del %1.").arg(raiz.ventana.diaDe(raiz.ventana.diaAsistencia)); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { active: true; text: qsTr("Tomar la de hoy"); onClicked: raiz.ventana.tomarDeNuevo() }
                GlassButton { text: qsTr("Copiar la del %1").arg(raiz.ventana.diaDe(raiz.ventana.diaAsistencia)); onClicked: raiz.copiarPlanilla() }
            }
        }
    }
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
                    model: [qsTr("Elegir de la lista"), qsTr("No es un alumno")].concat(faltan.map(p => p.nombre))
                    onActivated: (i) => {
                        if (i === 1) raiz.ventana.esAlumno(suelto.modelData, "")
                        else if (i > 1) { const quien = faltan[i - 2]; raiz.ventana.esAlumno(suelto.modelData, quien.nombre); raiz.marcar(quien, true) }
                    }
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
            readonly property bool corrige: raiz.corrigiendo === modelData.id
            readonly property var marca: raiz.ventana.marcaDe(modelData.nombre)
            readonly property bool soloVoz: marca !== undefined
            width: ListView.view.width
            height: 48
            radius: Theme.redondeo(12)
            color: vino ? Qt.alpha(Theme.ok, 0.14) : Theme.velo(0.04)
            RowLayout {
                anchors { fill: parent; leftMargin: 14; rightMargin: 12 }
                spacing: 8
                Text { text: fila.index + 1; color: Theme.textFaint; font { family: Theme.font; pixelSize: 13 } Layout.preferredWidth: 22 }
                Text { visible: !fila.corrige; Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.modelData.nombre
                       color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                TextField { visible: fila.corrige; Layout.fillWidth: true; implicitHeight: 34; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                            background: Rectangle { radius: Theme.redondeo(8); color: Theme.hueco(0.3); border.color: Theme.accent }
                            Accessible.name: qsTr("El nombre del alumno")
                            onVisibleChanged: if (visible) { text = fila.modelData.nombre; forceActiveFocus() }
                            onAccepted: raiz.corregir(fila.modelData, text.trim())
                            Keys.onEscapePressed: raiz.corrigiendo = "" }
                Text { visible: fila.soloVoz && !fila.corrige; text: qsTr("no se muestra"); color: Theme.text; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold } }
                GlassButton { text: qsTr("En el aula"); compact: true; letra: 13; active: fila.vino && !fila.casa; activeColor: Theme.ok
                              onClicked: active ? raiz.desmarcar(fila.modelData) : raiz.marcar(fila.modelData, false) }
                GlassButton { text: qsTr("En su casa"); compact: true; letra: 13; active: fila.casa; activeColor: Theme.ok
                              onClicked: active ? raiz.desmarcar(fila.modelData) : raiz.marcar(fila.modelData, true) }
                GlassButton {
                    implicitWidth: 32; compact: true; letra: 16; text: "⋯"
                    Accessible.name: qsTr("Más sobre %1").arg(fila.modelData.nombre)
                    onClicked: mas.popup()
                    Menu {
                        id: mas
                        MenuItem { text: qsTr("Corregir el nombre"); onTriggered: raiz.corrigiendo = fila.modelData.id }
                        MenuItem { text: fila.soloVoz ? qsTr("Se puede mostrar") : qsTr("No mostrarlo: solo su voz"); onTriggered: raiz.ventana.enLaClase("solo_voz", { alumno: fila.soloVoz ? fila.marca : fila.modelData.nombre, si: !fila.soloVoz }) }
                        MenuItem { text: qsTr("Quitar de la lista"); onTriggered: raiz.ventana.confirm({
                            title: qsTr("¿Quitar a %1 de la lista?").arg(fila.modelData.nombre), text: qsTr("También se pierde su asistencia de esta clase."),
                            accept: qsTr("Quitar"), reject: qsTr("Cancelar"), action: () => raiz.padronVm.quitarAsistente(fila.modelData.id) }) }
                    }
                }
            }
        }
    }
    Flow {
        visible: !raiz.pegando && raiz.gente.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Los demás están en el aula"); active: true; enabled: raiz.presentes.length < raiz.gente.length && !raiz.ventana.asistenciaVieja; onClicked: raiz.marcarLosDemas() }
        GlassButton { visible: raiz.recienMarcados.length > 0; text: qsTr("Deshacer"); onClicked: raiz.deshacerMarcados() }
        GlassButton { text: qsTr("Copiar para preceptoría"); onClicked: raiz.copiarPlanilla() }
        GlassButton { text: qsTr("Sumar alumnos"); onClicked: raiz.pegando = true }
        GlassButton { visible: !raiz.ventana.asistenciaVieja; text: qsTr("Empezar de cero"); enabled: raiz.presentes.length > 0
                      onClicked: raiz.ventana.confirm({ title: qsTr("¿Tomar la asistencia de nuevo?"),
                          text: qsTr("La lista queda igual y todos vuelven a figurar ausentes. Si necesitás la asistencia de hoy, copiala antes."),
                          accept: qsTr("Empezar de cero"), reject: qsTr("Cancelar"), action: () => raiz.ventana.tomarDeNuevo() }) }
    }
}
