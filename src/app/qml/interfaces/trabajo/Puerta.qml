// La recepción: buscar a quien llega, marcar que entró y anotar al que vino sin inscribirse. La
// lista es el padrón del evento; no se publica.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var vm: Studio.evento.padronVm
    readonly property var resumen: vm.resumenPadron
    readonly property var gente: Array.from(vm.padron)
    readonly property string busca: plano(buscador.text.trim())
    // Primero los que faltan; al buscar, todos los que coinciden en el nombre o el correo.
    readonly property var lista: gente.filter(a => busca === "" || plano(a.nombre + " " + a.contacto).includes(busca))
        .sort((a, b) => (a.estado === "llego") - (b.estado === "llego") || a.nombre.localeCompare(b.nombre))
    /// Sin acentos ni mayúsculas: en la puerta se escribe apurado.
    function plano(t) { return String(t || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function entrar(id) { if (vm.acreditar(id, "mostrador")) { buscador.text = ""; buscador.forceActiveFocus() } }
    function anotarYEntrar() {
        const id = vm.anotar({ nombre: buscador.text.trim(), papel: "publico", canal: "presencial" })
        if (id !== "") entrar(id)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: false
        spacing: 10
        Text { visible: raiz.gente.length > 0; text: qsTr("%1 de %2 adentro").arg(raiz.resumen.presentes || 0).arg(raiz.resumen.total || 0)
               color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold } }
        TextField {
            id: buscador
            Layout.fillWidth: true
            placeholderText: qsTr("Nombre o correo de quien llega")
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 16 }
            implicitHeight: 44
            Accessible.name: placeholderText
            // Enter hace pasar a la única que queda en la lista.
            onAccepted: if (raiz.lista.length === 1 && raiz.lista[0].estado !== "llego") raiz.entrar(raiz.lista[0].id)
        }
        GlassButton { text: qsTr("Anotar y que pase"); enabled: raiz.busca !== "" && raiz.lista.length === 0; active: enabled; onClicked: raiz.anotarYEntrar() }
    }
    // Los teléfonos de la puerta: se piden con un código y se aprueban acá mismo.
    readonly property var telefonos: Studio.controlWeb ? Array.from(Studio.controlWeb.aparatos).filter(a => a.perfil === "padron") : []
    readonly property var piden: Studio.controlWeb ? Array.from(Studio.controlWeb.solicitudes).filter(s => s.perfil === "padron") : []
    Connections {
        target: Studio.control
        ignoreUnknownSignals: true
        function onPaginaEmparejada(r) {
            if (r.pagina !== "puerta" || !raiz.visible) return
            if (r.url) Studio.mostrarQr(r.url, qsTr("La puerta en un teléfono"), "", "verde")
            else Studio.notify(r.error || qsTr("No se pudo armar el código"), "error")
        }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        GlassButton { text: qsTr("Usar un teléfono en la puerta"); onClicked: Studio.control.emparejarPaginaUi("puerta", qsTr("Teléfono de la puerta"), false, "padron") }
        Repeater {
            model: raiz.telefonos
            delegate: GlassButton {
                required property var modelData
                text: modelData.conectado ? qsTr("%1, conectado").arg(modelData.nombre) : qsTr("%1, sin conexión").arg(modelData.nombre)
                Accessible.name: qsTr("Quitar %1").arg(modelData.nombre)
                onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Quitar «%1»?").arg(modelData.nombre), text: qsTr("Ese teléfono deja de ver la lista en el acto."),
                                                              accept: qsTr("Quitar"), reject: qsTr("Dejarlo"), action: () => Studio.controlWeb.quitarUi(modelData.id) })
            }
        }
    }
    SolicitudesPendientes {
        Layout.fillWidth: true
        solicitudes: raiz.piden
        onResolver: (id, aprobar) => Studio.controlWeb.aprobarUi(id, aprobar, "")
    }
    Vacio {
        visible: raiz.lista.length === 0
        texto: raiz.busca !== "" ? qsTr("No está en la lista. Si puede pasar, tocá «Anotar y que pase».")
                                 : qsTr("Todavía no hay nadie en la lista. Los que se inscriben en la página aparecen acá; al que llega sin inscribirse, escribilo arriba.")
    }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        model: raiz.lista
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property bool adentro: modelData.estado === "llego"
            width: ListView.view.width
            height: 56
            radius: 12
            color: Theme.velo(0.04)
            border.color: Theme.glassBorder
            RowLayout {
                anchors { fill: parent; leftMargin: 14; rightMargin: 10 }
                spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: una.modelData.nombre; textFormat: Text.PlainText
                           color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                           text: una.adentro && una.modelData.llegoMs > 0 ? qsTr("Entró a las %1").arg(Qt.formatTime(new Date(una.modelData.llegoMs), "HH:mm")) : una.modelData.contacto
                           visible: text !== ""; color: una.adentro ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                }
                GlassButton { visible: !una.adentro; active: true; text: qsTr("Entró"); Accessible.name: qsTr("Entró %1").arg(una.modelData.nombre); onClicked: raiz.entrar(una.modelData.id) }
                GlassButton { visible: una.adentro; compact: true; text: qsTr("Todavía no"); onClicked: raiz.vm.cambiarAsistente(una.modelData.id, { estado: "confirmo" }) }
            }
        }
    }
}
