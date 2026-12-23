// Invitar a una reunión: cuándo es, a quiénes y un mensaje listo para mandar con un solo enlace. El que lo
// recibe toca y entra desde el navegador; el mensaje le dice qué se va a tratar y que puede grabarse.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property var conf: Studio.conference
    readonly property var guionVm: Studio.evento.guionVm
    readonly property var padronVm: Studio.evento.padronVm
    readonly property bool hayReunion: guionVm.abierto !== ""
    readonly property var guion: guionVm.guion || ({})
    readonly property string nombre: String(guion.nombre || "").replace(/[‹›]/g, "")
    readonly property var invitados: Array.from(padronVm.padron).filter(a => !String(a.nombre).startsWith("‹"))
    readonly property var correos: invitados.map(a => datos.correoDe(a.nombre)).filter(c => c !== "")

    // --- El enlace para entrar: el de afuera si hay acceso por internet; si no, el de esta red. Con el PIN adentro.
    readonly property bool internet: !!Studio.enlaces && Studio.enlaces.hayTunel
    readonly property string donde: internet ? "remote" : "local"
    property string enlace: ""
    property string problema: ""
    property bool conectando: false
    function pedirEnlace() { enlace = ""; problema = ""; conf.requestQr(donde, true) }
    onDondeChanged: { conectando = false; pedirEnlace() }
    Component.onCompleted: pedirEnlace()
    Connections {
        target: raiz.conf
        function onQrReady(t, url, modules, message) {
            // Otra pantalla puede pedir el mismo enlace sin el PIN: ese no sirve para invitar.
            if (t !== raiz.donde || (url !== "" && url.indexOf("pin=") < 0)) return
            raiz.enlace = url; raiz.problema = url === "" ? message : ""
        }
        function onSalaChanged() { if (raiz.enlace === "") raiz.pedirEnlace() }
    }
    /// La página de la reunión (temas y acuerdos), si tiene su clave: sin ella no muestra nada.
    readonly property string pagina: {
        const w = Studio.enlaces ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") : null
        const u = w ? String(w[internet ? "remoto" : "local"] || "") : ""
        return u.indexOf("#k=") > 0 ? u : ""
    }

    readonly property string cuando: [guion.fecha ? datos.fecha(guion.fecha).toLocaleDateString(Qt.locale(), Locale.LongFormat) : "", guion.inicio || ""].filter(x => x !== "").join(", ")
    readonly property string mensaje: {
        const l = [nombre !== "" ? nombre : qsTr("Reunión")]
        if (cuando !== "") l.push(cuando)
        l.push("", qsTr("Para entrar, tocá este enlace. Se abre en el navegador, no hay que instalar nada:"), enlace)
        if (datos.temas.length > 0) l.push("", qsTr("Los temas:"), ...datos.temas.map(t => "- " + t.titulo + (t.minutos > 0 ? " (" + qsTr("%1 min").arg(t.minutos) + ")" : "") + (t.quien ? ", " + t.quien : "")))
        if (pagina !== "") l.push("", qsTr("Los temas, los documentos y lo que se acuerde quedan acá:"), pagina)
        l.push("", qsTr("La reunión puede grabarse. Si se graba, lo vas a ver arriba de la pantalla."))
        return l.join("\n")
    }

    component Campo: TextField {
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 15 }
        background: Rectangle { color: Theme.field; radius: 10; border { width: parent.activeFocus ? 2 : 0; color: Theme.text } }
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
            text: raiz.guion.fecha ? Qt.formatDate(datos.fecha(raiz.guion.fecha), "d/M/yyyy") : ""; placeholderText: qsTr("día/mes")
            Accessible.name: qsTr("Día de la reunión")
            onEditingFinished: {
                const f = datos.leerDia(text)
                if (f === "" && text.trim() !== "") { Studio.notify(qsTr("Esa fecha no se entiende. Escribila así: 26/12."), "error"); return }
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
                width: Math.min(parent.width, fichaFila.implicitWidth + 18); height: 36; radius: 18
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
            // El que ya estaba sin correo se completa, no se repite.
            const ya = raiz.invitados.find(a => a.nombre.toLowerCase() === n.toLowerCase())
            if (ya ? raiz.padronVm.cambiarAsistente(ya.id, { contacto: c }) : raiz.padronVm.anotar({ nombre: n, contacto: c, canal: "remoto" }) !== "") {
                quien.clear(); correo.clear(); quien.forceActiveFocus()
            }
        }
        id: alta
        Campo { id: quien; Layout.fillWidth: true; placeholderText: qsTr("Nombre"); Accessible.name: placeholderText; onAccepted: correo.forceActiveFocus() }
        Campo { id: correo; Layout.fillWidth: true; placeholderText: qsTr("Correo (si lo tenés)"); Accessible.name: placeholderText
                inputMethodHints: Qt.ImhEmailCharactersOnly; onAccepted: alta.sumar() }
        GlassButton { text: qsTr("Sumar"); enabled: quien.text.trim() !== ""; onClicked: alta.sumar() }
    }

    // --- El mensaje ----------------------------------------------------------------------------------
    Rotulo { Layout.topMargin: 8; text: qsTr("La invitación") }
    // Un enlace que no sirve afuera se dice antes de mandarlo, no cuando el cliente no puede entrar.
    Rectangle {
        visible: !raiz.internet
        Layout.fillWidth: true
        implicitHeight: avisoFila.implicitHeight + 20
        radius: 12
        color: Theme.panel; border { width: 1; color: Theme.warn }
        RowLayout {
            id: avisoFila
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 14; rightMargin: 10 }
            spacing: 12
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Por ahora este enlace anda solo para los que están en tu misma red.")
                color: Theme.text; font { family: Theme.font; pixelSize: 14 }
            }
            GlassButton { visible: !!Studio.enlaces; text: raiz.conectando ? qsTr("Conectando…") : qsTr("Que entren desde afuera"); enabled: !raiz.conectando
                          onClicked: { raiz.conectando = true; esperaRed.restart(); Studio.enlaces.activar("tunel", true) } }
        }
    }
    // Si no conectó, se puede volver a intentar (el motivo lo avisa el programa).
    Timer { id: esperaRed; interval: 30000; onTriggered: raiz.conectando = false }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: carta.implicitHeight + 28
        radius: 12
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
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { active: true; text: qsTr("Copiar la invitación"); enabled: raiz.enlace !== ""
                      onClicked: { Studio.copiar(raiz.mensaje); Studio.notify(qsTr("Invitación copiada: pegala en un correo o en un chat."), "ok") } }
        GlassButton { text: raiz.correos.length > 0 ? qsTr("Escribir el correo a %1").arg(raiz.correos.length) : qsTr("Escribir el correo"); enabled: raiz.enlace !== ""
                      onClicked: datos.escribirCorreo(raiz.correos, [raiz.nombre, raiz.cuando].filter(x => x !== "").join(" – "), raiz.mensaje) }
        GlassButton { text: qsTr("Copiar solo el enlace"); enabled: raiz.enlace !== ""
                      onClicked: { Studio.copiar(raiz.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") } }
        GlassButton { visible: raiz.problema !== ""; text: qsTr("Probar de nuevo"); onClicked: raiz.pedirEnlace() }
    }
    Item { Layout.fillHeight: true }
}
