// Lo que se acuerda, anotado en el momento: tareas con quién y para cuándo, decisiones, lo que quedó
// abierto y notas sueltas. Se escribe una línea y Enter; queda en el tema que se está tratando. Lo que no tiene
// responsable o fecha se ve marcado hasta que alguien lo complete. Lo anotado se ve en la página de la reunión, salvo
// lo marcado «Solo para nosotros»: eso no sale de esta ventana (ni la página, ni la minuta, ni el tablero).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    property string clase: "tarea"
    property string vence: ""
    /// Lo que se está anotando es «solo para nosotros».
    property bool reservado: false
    /// La tarea que se está completando ("" = una nueva).
    property string editando: ""
    /// Lo último que se quitó, para volver atrás: un toque de más no puede perder un acuerdo.
    property string quitado: ""
    readonly property var ultimoQuitado: datos.privado.quitado || null
    Timer { id: olvidar; interval: 15000; onTriggered: raiz.quitado = "" }
    function quitar(f) {
        if (editando === f.id) limpiar()
        if (datos.hacer("quitar", { id: f.id })) { quitado = f.id; olvidar.restart() }
    }
    /// Sin escribir nada, el formulario es un renglón: el lugar es para lo anotado.
    readonly property bool escribiendo: editando !== "" || texto.text !== "" || foco.activeFocus
    readonly property bool conPersona: clase === "tarea" || clase === "abierto"
    readonly property var clases: [ { id: "tarea", texto: qsTr("Tarea") }, { id: "decision", texto: qsTr("Decisión") },
                                    { id: "abierto", texto: qsTr("Sin resolver") }, { id: "nota", texto: qsTr("Nota") } ]
    /// Todo junto, lo último arriba.
    readonly property var filas: datos.tareas.map(t => Object.assign({ clase: "tarea" }, t))
        .concat(datos.decisiones.map(x => Object.assign({ clase: "decision" }, x)))
        .concat(datos.abiertos.map(x => Object.assign({ clase: "abierto" }, x)))
        .concat(datos.notas.map(x => Object.assign({ clase: "nota" }, x)))
        .sort((a, b) => (b.creadoMs || 0) - (a.creadoMs || 0))
    dato: datos.incompletas.length > 0 ? qsTr("%1 sin completar").arg(datos.incompletas.length) : filas.length > 0 ? String(filas.length) : ""

    function limpiar() { editando = ""; vence = ""; reservado = false; texto.clear(); quien.text = ""; otroDia.clear() }
    function anotar() {
        const t = texto.text.trim()
        if (t === "") return
        const x = { texto: t }
        // Lo que se había escrito y no es una fecha no se pierde callado.
        if (clase === "tarea" && otroDia.text.trim() !== "" && vence === "") { Studio.notify(datos.fechaMal, "error"); otroDia.forceActiveFocus(); return }
        if (conPersona) x.quien = quien.text.trim()
        if (clase === "tarea") x.vence = vence
        x.reservado = reservado
        if (editando !== "") x.id = editando
        if (datos.hacer(clase, x)) { quitado = ""; limpiar(); texto.forceActiveFocus() }
    }
    function completar(f) {
        clase = f.clase; editando = f.id; texto.text = f.texto
        quien.text = f.quien || ""; vence = f.vence || ""; reservado = f.reservado === true; otroDia.clear()
        if (f.clase === "tarea" && !f.quien) quien.forceActiveFocus(); else texto.forceActiveFocus()
    }

    // --- Anotar ------------------------------------------------------------------------------
    FocusScope {
        id: foco
        Layout.fillWidth: true
        implicitHeight: marco.implicitHeight
        Rectangle {
            id: marco
            width: parent.width
            implicitHeight: hoja.implicitHeight + 20
            radius: Theme.redondeo(14)
            color: Theme.panel
            border.color: raiz.editando !== "" ? Theme.accent : Theme.glassBorder
            ColumnLayout {
                id: hoja
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 8
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: raiz.clases
                        delegate: GlassButton {
                            required property var modelData
                            compact: true
                            enabled: raiz.editando === "" || raiz.clase === modelData.id
                            active: raiz.clase === modelData.id
                            text: modelData.texto
                            onClicked: raiz.clase = modelData.id
                        }
                    }
                }
                TextField {
                    id: texto
                    Layout.fillWidth: true
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    placeholderText: raiz.clase === "tarea" ? qsTr("Qué hay que hacer") : raiz.clase === "decision" ? qsTr("Qué se decidió") : raiz.clase === "nota" ? qsTr("Algo para dejar escrito") : qsTr("Qué quedó sin resolver")
                    font { family: Theme.font; pixelSize: 15 }
                    background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: texto.activeFocus ? 2 : 0; color: Theme.text } }
                    onAccepted: raiz.anotar()
                }
                TextField {
                    id: quien
                    visible: raiz.conPersona && raiz.escribiendo
                    Layout.fillWidth: true
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    placeholderText: raiz.clase === "tarea" ? qsTr("Quién lo hace") : qsTr("Quién lo trae la próxima (si alguien)")
                    font { family: Theme.font; pixelSize: 15 }
                    background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: quien.activeFocus ? 2 : 0; color: Theme.text } }
                    Accessible.name: placeholderText
                    onAccepted: raiz.anotar()
                }
                // Los que están: se toca el nombre, o se escriben las primeras letras y se toca.
                Flow {
                    visible: raiz.conPersona && raiz.escribiendo && nombres.count > 0
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        id: nombres
                        model: {
                            const q = quien.text.trim().toLowerCase()
                            const l = datos.gente.filter(n => n.toLowerCase().startsWith(q))
                            return l.length === 1 && l[0].toLowerCase() === q ? [] : l.slice(0, 4)
                        }
                        delegate: GlassButton {
                            required property string modelData
                            compact: true
                            text: modelData
                            onClicked: quien.text = modelData
                        }
                    }
                }
                Flow {
                    visible: raiz.clase === "tarea" && raiz.escribiendo
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [ { texto: qsTr("Hoy"), dia: () => datos.enDias(0) }, { texto: qsTr("Mañana"), dia: () => datos.enDias(1) },
                                 { texto: qsTr("El viernes"), dia: () => datos.viernes() }, { texto: qsTr("En una semana"), dia: () => datos.enDias(7) } ]
                        delegate: GlassButton {
                            required property var modelData
                            compact: true
                            active: raiz.vence !== "" && raiz.vence === modelData.dia()
                            text: modelData.texto
                            onClicked: { otroDia.clear(); raiz.vence = active ? "" : modelData.dia() }
                        }
                    }
                    TextField {
                        id: otroDia
                        width: 92; height: 30
                        color: Theme.text; placeholderTextColor: Theme.textDim
                        placeholderText: qsTr("día/mes")
                        font { family: Theme.font; pixelSize: 13 }
                        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: otroDia.activeFocus ? 2 : 0; color: Theme.text } }
                        Accessible.name: qsTr("Para cuándo, día y mes")
                        onTextEdited: raiz.vence = datos.leerDia(text)
                        onAccepted: raiz.anotar()
                    }
                }
                RowLayout {
                    visible: raiz.escribiendo
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        text: raiz.clase !== "tarea" || raiz.vence === "" ? (datos.actual ? qsTr("En «%1»").arg(datos.actual.titulo) : "")
                              : qsTr("Para el %1").arg(datos.dia(raiz.vence))
                        textFormat: Text.PlainText
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                    GlassButton {
                        objectName: "acuerdos:reservado"
                        compact: true; active: raiz.reservado
                        text: qsTr("Solo para nosotros")
                        Accessible.role: Accessible.CheckBox; Accessible.checked: raiz.reservado
                        onClicked: raiz.reservado = !raiz.reservado
                    }
                    GlassButton { visible: raiz.editando !== ""; compact: true; text: qsTr("Cancelar"); onClicked: raiz.limpiar() }
                    GlassButton { active: true; text: raiz.editando !== "" ? qsTr("Guardar") : qsTr("Anotar"); enabled: texto.text.trim() !== ""; onClicked: raiz.anotar() }
                }
                Text {
                    visible: raiz.escribiendo
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: raiz.reservado ? qsTr("Queda solo en esta ventana: no sale en la página, ni en la minuta que se manda, ni en el tablero.")
                                         : qsTr("Lo que anotes se ve en la página de la reunión, la que tienen los invitados. Lo que no tiene que salir, marcalo «Solo para nosotros».")
                    color: raiz.reservado ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                }
            }
        }
    }

    // --- Lo anotado --------------------------------------------------------------------------
    // Vuelve esa línea, aunque en el medio se haya pasado de tema o anotado otra cosa.
    RowLayout {
        visible: raiz.quitado !== "" && !!raiz.ultimoQuitado && raiz.ultimoQuitado.id === raiz.quitado
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("Se quitó «%1»").arg(raiz.ultimoQuitado ? raiz.ultimoQuitado.texto : "")
               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        GlassButton { compact: true; text: qsTr("Deshacer"); onClicked: { raiz.quitado = ""; datos.hacer("devolver") } }
    }
    Vacio { visible: raiz.filas.length === 0; texto: qsTr("Todavía no hay nada anotado. Lo que anotes acá arma la minuta.") }
    Item { visible: raiz.filas.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        visible: count > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: lista.contentHeight > lista.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        model: raiz.filas
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property bool tarea: modelData.clase === "tarea"
            readonly property var falta: !tarea || modelData.hecha ? [] : [modelData.quien ? "" : qsTr("falta quién"), modelData.vence ? "" : qsTr("falta fecha")].filter(x => x !== "")
            readonly property bool vencio: tarea && datos.vencidas.includes(modelData.id)
            width: ListView.view.width
            height: renglones.implicitHeight + 16
            radius: Theme.redondeo(10)
            color: raton.containsMouse ? Theme.velo(0.08) : Theme.panel
            border { width: activeFocus || raiz.editando === modelData.id ? 2 : 1; color: activeFocus ? Theme.text : raiz.editando === modelData.id ? Theme.accent : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: [modelData.texto].concat(falta).concat(modelData.reservado === true ? [qsTr("solo para nosotros")] : []).join(", ")
            Accessible.onPressAction: raiz.completar(modelData)
            Keys.onReturnPressed: raiz.completar(modelData)
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: raiz.completar(fila.modelData) }
            RowLayout {
                id: renglones
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 6 }
                spacing: 8
                Rectangle {
                    id: tilde
                    visible: fila.tarea
                    readonly property bool hecha: fila.modelData.hecha === true
                    function cambiar() { datos.hacer("tarea", { id: fila.modelData.id, hecha: !hecha }) }
                    implicitWidth: 24; implicitHeight: 24; radius: Theme.redondeo(7)
                    color: hecha ? Theme.accent : "transparent"
                    border { width: activeFocus ? 3 : 2; color: hecha && !activeFocus ? Theme.accent : Theme.textDim }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox; Accessible.checked: hecha
                    Accessible.name: qsTr("Hecha: %1").arg(fila.modelData.texto); Accessible.onPressAction: cambiar()
                    Keys.onSpacePressed: cambiar()
                    Text { anchors.centerIn: parent; visible: tilde.hecha; text: "✓"; color: Theme.sobre(Theme.accent); font { pixelSize: 15; weight: Font.Bold } }
                    MouseArea { anchors { fill: parent; margins: -8 } cursorShape: Qt.PointingHandCursor; onClicked: tilde.cambiar() }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: fila.modelData.texto; textFormat: Text.PlainText
                        color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold; strikeout: fila.modelData.hecha === true }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: (fila.tarea ? [fila.modelData.quien || "", datos.dia(fila.modelData.vence)].filter(x => x !== "")
                                          : [fila.modelData.clase === "decision" ? qsTr("Decisión") : fila.modelData.clase === "nota" ? qsTr("Nota") : qsTr("Sin resolver"),
                                             fila.modelData.quien ? qsTr("lo trae %1").arg(fila.modelData.quien) : ""].filter(x => x !== ""))
                              .concat(datos.deAntes.includes(fila.modelData.id) ? qsTr("de antes") : fila.modelData.temaTitulo || [])
                              .concat(fila.modelData.reservado === true ? qsTr("Solo para nosotros") : []).join(" · ")
                        visible: text !== ""; textFormat: Text.PlainText
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                    Text { visible: fila.vencio; text: qsTr("Ya venció"); color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                    Text { visible: fila.falta.length > 0; text: "⚠ " + fila.falta.join(", "); color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                }
                GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Quitar «%1»").arg(fila.modelData.texto)
                              onClicked: raiz.quitar(fila.modelData) }
            }
        }
    }
}
