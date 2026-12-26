// Invitar a una reunión: cuándo es, a quiénes y un mensaje listo para mandar con un solo enlace. El que lo
// recibe toca y entra desde el navegador; el mensaje le dice qué se va a tratar y que puede grabarse. El enlace es
// el de SalaReunion.qml, el mismo de los demás botones.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property var guionVm: Studio.evento.guionVm
    readonly property var padronVm: Studio.evento.padronVm
    readonly property bool hayReunion: guionVm.abierto !== ""
    readonly property var guion: guionVm.guion || ({})
    readonly property string nombre: datos.nombre
    readonly property var sala: ApplicationWindow.window ? ApplicationWindow.window.laSala : null
    readonly property var invitados: Array.from(padronVm.padron).filter(a => !String(a.nombre).startsWith("‹"))
    readonly property var correos: invitados.map(a => datos.correoDe(a.nombre)).filter(c => c !== "")

    readonly property string enlace: sala ? sala.enlace : ""
    readonly property string problema: sala ? sala.problema : ""
    readonly property string pagina: datos.pagina
    readonly property string cuando: datos.cuando
    /// El día cargado ya pasó: una invitación así llega con la fecha de otra reunión.
    readonly property bool yaPaso: !!guion.fecha && guion.fecha < datos.enDias(0)
    Component.onCompleted: { datos.asegurarPagina(); if (sala && sala.enlace === "") sala.pedir() }
    /// Los invitados sin correo: a ellos la invitación les tiene que llegar por otro lado.
    readonly property var sinCorreo: invitados.filter(a => datos.correoDe(a.nombre) === "").map(a => a.nombre)

    readonly property string mensaje: {
        const l = [nombre !== "" ? nombre : qsTr("Reunión")]
        if (cuando !== "") l.push(cuando)
        l.push("", qsTr("Para entrar, tocá este enlace. Se abre en el navegador, no hay que instalar nada:"), enlace)
        if (datos.temas.length > 0) l.push("", qsTr("Los temas:"), ...datos.temas.map(t => "- " + t.titulo + (t.minutos > 0 ? " (" + qsTr("%1 min").arg(t.minutos) + ")" : "") + (t.quien ? ", " + t.quien : "")))
        if (pagina !== "") l.push("", qsTr("Los temas, los documentos y lo que se acuerde quedan acá:"), pagina)
        l.push("", qsTr("La reunión puede grabarse. Si se graba, lo vas a ver arriba de la pantalla."))
        return l.join("\n")
    }

    /// Los que hay en un texto pegado del correo: [{nombre, correo}]. Vacío si no es una lista ni trae un correo.
    function leerLista(texto) {
        // Entre comillas la coma es del nombre: Outlook copia «"Pérez, Ana" <ana@x.com>».
        const partes = []
        let parte = "", comillas = false
        for (const c of Array.from(texto)) {
            if (c === '"') comillas = !comillas
            if (!comillas && /[,;\r\n\t\u2028]/.test(c)) { partes.push(parte); parte = "" } else parte += c
        }
        partes.push(parte)
        for (let i = partes.length - 1; i >= 0; --i) { partes[i] = partes[i].trim(); if (partes[i] === "") partes.splice(i, 1) }
        if (partes.length < 2 && texto.indexOf("@") < 0) return []
        return partes.map(p => {
            const m = /^(.*?)<?([^\s<>@]+@[^\s<>@]+\.[^\s<>@]+)>?$/.exec(p)
            if (!m) return { nombre: p, correo: "" }
            const n = m[1].replace(/["']/g, "").trim()
            return { nombre: n !== "" ? n : m[2].split("@")[0], correo: m[2] }
        })
    }

    component Campo: TextField {
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 15 }
        background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: parent.activeFocus ? 2 : 0; color: Theme.text } }
    }
    component Rotulo: Text {
        Layout.fillWidth: true
        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
    }

    // --- Cuándo ------------------------------------------------------------------------------------
    Rotulo { visible: raiz.hayReunion; text: qsTr("Qué reunión y cuándo") }
    RowLayout {
        visible: raiz.hayReunion
        Layout.fillWidth: true
        spacing: 8
        Campo {
            Layout.fillWidth: true
            text: raiz.nombre; placeholderText: qsTr("Nombre de la reunión")
            Accessible.name: placeholderText
            onEditingFinished: if (text.trim() !== "" && text.trim() !== raiz.nombre) { raiz.guionVm.setNombre(text.trim()); raiz.guionVm.guardar() }
        }
        Campo {
            id: diaCampo
            Layout.preferredWidth: 100
            text: datos.diaEntero(raiz.guion.fecha || ""); placeholderText: qsTr("día/mes")
            Accessible.name: qsTr("Día de la reunión")
            onEditingFinished: {
                const f = datos.leerDia(text)
                if (f === "" && text.trim() !== "") { Studio.notify(datos.fechaMal, "error"); return }
                if (f !== (raiz.guion.fecha || "")) { raiz.guionVm.setFecha(f); raiz.guionVm.guardar() }
            }
        }
        Campo {
            Layout.preferredWidth: 76
            text: raiz.guion.inicio || ""; placeholderText: "10:00"
            Accessible.name: qsTr("Hora de la reunión")
            onEditingFinished: {
                const m = /^\s*(\d{1,2})(?:[:.](\d{2}))?\s*$/.exec(text)
                if (text.trim() !== "" && (!m || +m[1] > 23 || +(m[2] || 0) > 59)) { Studio.notify(qsTr("Esa hora no se entiende. Escribila así: 10:30."), "error"); return }
                const h = m ? m[1].padStart(2, "0") + ":" + (m[2] || "00") : ""
                if (h !== (raiz.guion.inicio || "")) { raiz.guionVm.setInicio(h); raiz.guionVm.guardar() }
            }
        }
    }

    Text {
        visible: raiz.hayReunion && raiz.yaPaso
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Ese día ya pasó. Cargá el de la próxima antes de mandar la invitación.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
    }

    // --- A quiénes ----------------------------------------------------------------------------------
    Rotulo { visible: raiz.hayReunion; Layout.topMargin: 8; text: raiz.invitados.length > 0 ? qsTr("A quiénes (%1)").arg(raiz.invitados.length) : qsTr("A quiénes") }
    Flow {
        visible: raiz.hayReunion && raiz.invitados.length > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.invitados
            delegate: Rectangle {
                id: ficha
                required property var modelData
                width: Math.min(parent.width, fichaFila.implicitWidth + 18); height: 36; radius: Theme.redondeo(18)
                color: Theme.panel; border { width: 1; color: Theme.glassBorder }
                RowLayout {
                    id: fichaFila
                    anchors { fill: parent; leftMargin: 14; rightMargin: 4 }
                    spacing: 6
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                           text: ficha.modelData.nombre + (datos.correoDe(ficha.modelData.nombre) === "" ? " · " + qsTr("sin correo") : "")
                           color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    GlassButton { implicitWidth: 28; implicitHeight: 28; compact: true; text: "✕"; Accessible.name: qsTr("Quitar a %1").arg(ficha.modelData.nombre)
                                  onClicked: raiz.padronVm.quitarAsistente(ficha.modelData.id) }
                }
            }
        }
    }
    RowLayout {
        visible: raiz.hayReunion
        Layout.fillWidth: true
        spacing: 8
        function sumar() {
            const n = quien.text.trim(), c = correo.text.trim()
            if (n === "") { quien.forceActiveFocus(); return }
            // Una lista pegada: «Sofía <sofia@…>, martin@…», separada por comas, punto y coma o renglones.
            const varios = raiz.leerLista(n)
            if (varios.length > 0) { for (const v of varios) guardar(v.nombre, v.correo); quien.clear(); quien.forceActiveFocus(); return }
            if (guardar(n, c)) { quien.clear(); correo.clear(); quien.forceActiveFocus() }
        }
        function guardar(n, c) {
            // El que ya estaba sin correo se completa, no se repite.
            const ya = raiz.invitados.find(a => a.nombre.toLowerCase() === n.toLowerCase())
            return ya ? c === "" || raiz.padronVm.cambiarAsistente(ya.id, { contacto: c }) : raiz.padronVm.anotar({ nombre: n, contacto: c, canal: "remoto" }) !== ""
        }
        id: alta
        Campo { id: quien; Layout.fillWidth: true; placeholderText: qsTr("Nombre, o pegá la lista"); Accessible.name: placeholderText
                onAccepted: raiz.leerLista(text).length > 0 ? alta.sumar() : correo.forceActiveFocus() }
        Campo { id: correo; Layout.fillWidth: true; placeholderText: qsTr("Correo (si lo tenés)"); Accessible.name: placeholderText
                inputMethodHints: Qt.ImhEmailCharactersOnly; onAccepted: alta.sumar() }
        GlassButton { text: qsTr("Sumar"); enabled: quien.text.trim() !== ""; onClicked: alta.sumar() }
    }

    // --- El mensaje ----------------------------------------------------------------------------------
    Rotulo { Layout.topMargin: 8; text: qsTr("La invitación") }
    // Un enlace que no sirve afuera se dice antes de mandarlo, no cuando el cliente no puede entrar.
    Rectangle {
        visible: !datos.internet || datos.provisorio
        Layout.fillWidth: true
        implicitHeight: avisoFila.implicitHeight + 20
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.warn }
        RowLayout {
            id: avisoFila
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 10 }
            spacing: 12
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: !datos.internet ? qsTr("Por ahora este enlace anda solo para los que están en tu misma red.")
                      : qsTr("Este enlace sirve para entrar hoy, no para una invitación: en un rato cambia y el que lo tenga no entra. Con tu cuenta queda siempre el mismo.")
                color: Theme.text; font { family: Theme.font; pixelSize: 14 }
            }
            GlassButton { visible: !datos.internet && !!Studio.enlaces && !!raiz.sala; text: raiz.sala && raiz.sala.conectando ? qsTr("Conectando…") : qsTr("Que entren desde afuera")
                          enabled: !!raiz.sala && !raiz.sala.conectando; onClicked: raiz.sala.conectar() }
            GlassButton { objectName: "invitar:fijo"; visible: datos.provisorio; text: qsTr("Dejarlo fijo"); onClicked: raiz.sala.dejarloFijo() }
        }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { active: true; text: qsTr("Copiar la invitación"); enabled: raiz.enlace !== ""
                      onClicked: { Studio.copiar(raiz.mensaje)
                                   Studio.notify(raiz.yaPaso ? qsTr("Invitación copiada, pero el día de la reunión ya pasó: corregilo antes de mandarla.") : qsTr("Invitación copiada: pegala en un correo o en un chat."), raiz.yaPaso ? "warn" : "ok") } }
        GlassButton { text: raiz.correos.length > 0 ? qsTr("Escribir el correo a %1").arg(raiz.correos.length) : qsTr("Escribir el correo"); enabled: raiz.enlace !== ""
                      onClicked: datos.escribirCorreo(raiz.correos, [raiz.nombre, raiz.cuando].filter(x => x !== "").join(" – "), raiz.mensaje) }
        GlassButton { text: qsTr("Copiar solo el enlace"); enabled: raiz.enlace !== ""
                      onClicked: raiz.sala.copiarEnlace() }
        GlassButton { visible: !!raiz.sala && raiz.sala.cita !== ""; text: qsTr("Guardar para el calendario")
                      onClicked: { const r = Studio.oficio.guardarArchivo("cita"); if (r) Studio.notify(qsTr("Guardada en %1. Adjuntala al correo y queda en el calendario de cada uno.").arg(r), "ok") } }
        GlassButton { visible: raiz.problema !== ""; text: qsTr("Probar de nuevo"); onClicked: raiz.sala.pedir() }
        // El PIN no cambia solo: el que ya tiene la invitación sigue entrando. Cambiarlo es a propósito, y se dice qué pasa.
        GlassButton { objectName: "invitar:otroPin"; visible: raiz.enlace !== "" && !!raiz.sala; text: qsTr("Cambiar el PIN")
                      onClicked: ApplicationWindow.window.confirm({
                          title: qsTr("¿Cambiar el PIN?"),
                          text: qsTr("Las invitaciones que ya mandaste dejan de servir: el que toque el enlace viejo no entra. Después mandá la nueva a todos."),
                          accept: qsTr("Cambiar el PIN"), reject: qsTr("Cancelar"),
                          action: function() { Studio.conference.newPin(""); raiz.sala.pedir() } }) }
    }
    Text {
        visible: raiz.correos.length > 0 && raiz.sinCorreo.length > 0
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: qsTr("Sin correo, avisales por otro lado: %1.").arg(raiz.sinCorreo.join(", "))
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: carta.implicitHeight + 28
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.glassBorder }
        TextEdit {
            id: carta
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            readOnly: true; selectByMouse: true
            wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText
            text: raiz.enlace !== "" ? raiz.mensaje : raiz.problema !== "" ? raiz.problema : qsTr("Preparando el enlace…")
            color: raiz.enlace !== "" ? Theme.text : Theme.textDim
            selectionColor: Theme.accent; selectedTextColor: Theme.sobre(Theme.accent)
            font { family: Theme.font; pixelSize: 14 }
        }
    }
    AvisoReunion { visible: raiz.hayReunion; Layout.topMargin: 8 }
    Item { Layout.fillHeight: true }
}
