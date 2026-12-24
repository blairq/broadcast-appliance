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
    /// Sin los lugares por llenar de una plantilla: «‹Orador 1›» no viene.
    readonly property var gente: Array.from(vm.padron).filter(a => !/[‹›]/.test(a.nombre))
    /// El día del evento cambia a las cinco: la cena que sigue pasada la medianoche es del mismo día.
    function diaDe(ms) { return Qt.formatDate(new Date(ms - 5 * 3600000), "yyyy-MM-dd") }
    readonly property string hoy: diaDe(Reloj.ahora)
    /// La hora en que entró hoy, o 0: en un congreso de tres días, cada mañana se cuenta de nuevo.
    function entroHoy(a) {
        if (a.estado !== "llego") return 0
        const e = (a.datos || {}).entradas || {}
        return e[hoy] || (a.llegoMs > 0 && diaDe(a.llegoMs) === hoy ? a.llegoMs : 0)
    }
    readonly property int adentro: gente.filter(a => entroHoy(a) > 0).length
    readonly property int cupo: ((((Studio.evento.webVm || {}).web || {}).sitio || {}).cupo) || 0
    readonly property bool lleno: cupo > 0 && adentro >= cupo
    /// Los que se llaman igual: solo a ellos se les muestra el correo.
    readonly property var repetidos: {
        const v = {}
        for (const a of gente) { const n = plano(a.nombre); v[n] = (v[n] || 0) + 1 }
        return v
    }
    // Los del programa que faltan en la lista. En un panel, cada uno.
    readonly property var oradores: [...new Set(((Studio.oficio.vista.privado || {}).charlas || []).filter(c => c.tipo !== "pausa" && c.estado !== "cancelada")
                                                .reduce((v, c) => v.concat(c.nombres), []))].filter(n => !/[‹›]/.test(n) && !repetidos[plano(n)])
    readonly property string busca: plano(buscador.text.trim())
    // Primero los que faltan; al buscar, todos los que coinciden en el nombre o el correo.
    readonly property var lista: gente.filter(a => busca === "" || plano(a.nombre + " " + a.contacto).includes(busca))
        .sort((a, b) => (entroHoy(a) > 0) - (entroHoy(b) > 0) || a.nombre.localeCompare(b.nombre))
    readonly property var papeles: ({ orador: qsTr("Ponente"), panelista: qsTr("Panelista"), prensa: qsTr("Prensa"), staff: qsTr("Organización") })
    /// Sin acentos ni mayúsculas: en la puerta se escribe apurado.
    function plano(t) { return String(t || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function entrar(id) {
        const antes = Array.from(vm.padron).find(a => a.id === id) || {}
        if (!vm.acreditar(id, "mostrador")) return
        vm.cambiarAsistente(id, { datos: { entradas: Object.assign({}, (antes.datos || {}).entradas || {}, { [hoy]: Date.now() }) } })
        buscador.text = ""
        buscador.forceActiveFocus()
        if (cupo > 0 && adentro === cupo) Studio.notify(qsTr("Se llenó: entraron %1 de %1.").arg(cupo), "warn")
    }
    /// Se tocó por error. Si vino otro día, sigue contando como que asistió.
    function salir(a) {
        const e = Object.assign({}, (a.datos || {}).entradas || {})
        delete e[hoy]
        const otroDia = Object.keys(e).length > 0 || (a.llegoMs > 0 && diaDe(a.llegoMs) !== hoy)
        vm.cambiarAsistente(a.id, otroDia ? { datos: { entradas: e } } : { estado: "confirmo", datos: { entradas: e } })
    }
    function anotarYEntrar() {
        if (!repetidos[busca]) return anotarNuevo()
        ApplicationWindow.window.confirm({ title: qsTr("¿Es otra persona?"), text: qsTr("«%1» ya está en la lista. Si es la misma, tocá «Entró» en su nombre.").arg(buscador.text.trim()),
                                           accept: qsTr("Es otra, que pase"), reject: qsTr("Cancelar"), peligro: false, action: () => raiz.anotarNuevo() })
    }
    function anotarNuevo() {
        const id = vm.anotar({ nombre: buscador.text.trim(), papel: "publico", canal: "presencial" })
        if (id !== "") entrar(id)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: false
        spacing: 10
        Text { visible: raiz.gente.length > 0; text: raiz.cupo > 0 ? qsTr("%1 de %2 lugares").arg(raiz.adentro).arg(raiz.cupo) : qsTr("%1 de %2 adentro").arg(raiz.adentro).arg(raiz.gente.length)
               color: raiz.lleno ? Theme.warn : Theme.text; font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold } }
        TextField {
            id: buscador
            Layout.fillWidth: true
            placeholderText: qsTr("Nombre o correo de quien llega")
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 16 }
            implicitHeight: 44
            Accessible.name: placeholderText
            // Enter hace pasar a la única que queda en la lista.
            onAccepted: if (raiz.lista.length === 1 && raiz.entroHoy(raiz.lista[0]) === 0) raiz.entrar(raiz.lista[0].id)
        }
        GlassButton { text: qsTr("Anotar y que pase"); enabled: raiz.busca !== ""; active: enabled && raiz.lista.length === 0; onClicked: raiz.anotarYEntrar() }
    }
    Text { visible: raiz.lleno; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("No quedan lugares. Si alguien se fue, tocá «Todavía no» en su nombre.")
           color: Theme.warn; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
    GlassButton {
        visible: raiz.oradores.length > 0
        text: qsTr("Sumar a los oradores del programa (%1)").arg(raiz.oradores.length)
        onClicked: { for (const n of raiz.oradores.slice()) raiz.vm.anotar({ nombre: n, papel: "orador", canal: "presencial" }) }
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
            readonly property bool adentro: raiz.entroHoy(modelData) > 0
            width: ListView.view.width
            height: 56
            radius: Theme.redondeo(12)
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
                           text: [una.adentro ? qsTr("Entró a las %1").arg(Qt.formatTime(new Date(raiz.entroHoy(una.modelData)), "HH:mm")) : "", raiz.papeles[una.modelData.papel] || "",
                                  raiz.repetidos[raiz.plano(una.modelData.nombre)] > 1 ? una.modelData.contacto : ""].filter(x => x).join(", ")
                           visible: text !== ""; color: una.adentro ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                }
                GlassButton { visible: !una.adentro; active: true; text: qsTr("Entró"); Accessible.name: qsTr("Entró %1").arg(una.modelData.nombre); onClicked: raiz.entrar(una.modelData.id) }
                GlassButton { visible: una.adentro; compact: true; text: qsTr("Todavía no"); onClicked: raiz.salir(una.modelData) }
            }
        }
    }
}
