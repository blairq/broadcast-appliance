// Las credenciales para imprimir y los certificados, en PDF (plugin
// «credenciales»). La lista es la de la puerta; los PDF quedan en la carpeta del evento.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var agenda: Studio.oficio.vista.privado || ({})
    readonly property var dice: agenda.papeles || ({ evento: "", firma: "", cargo: "", logo: "" })
    readonly property var gente: Array.from(Studio.evento.padronVm.padron).filter(p => !/[‹›]/.test(p.nombre))
    readonly property var sinHacer: gente.filter(p => !(p.datos || {}).credencial)
    // Para el certificado: a quiénes. Los oradores salen del programa, estén o no en la lista.
    property var grupos: ["entraron"]
    readonly property var oradores: [...new Set((agenda.charlas || []).filter(c => c.tipo !== "pausa" && c.estado !== "cancelada").reduce((v, c) => v.concat(c.nombres), []))].filter(n => !/[‹›]/.test(n))
    readonly property var cuantos: ({ entraron: gente.filter(p => (p.estado === "llego" || p.estado === "se_fue") && p.canal !== "online").length,
                                      distancia: gente.filter(p => p.canal === "online").length, oradores: oradores.length })
    /// Una sola persona, para el que llegó sin inscribirse.
    readonly property var una: {
        const plano = t => t.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim(), busca = plano(soloA.text)
        const hay = busca === "" ? [] : gente.filter(p => plano(p.nombre).includes(busca)), igual = hay.filter(p => plano(p.nombre) === busca)
        return igual[0] || (hay.length === 1 ? hay[0] : null)
    }
    readonly property string deFabrica: (Array.from(Studio.configuraciones.lista).find(p => p.activa) || { nombre: "" }).nombre
    property string resultado: ""
    property string carpeta: ""
    function anotar(datos) { const e = Studio.oficio.hacer("papeles", datos); if (e) Studio.notify(e, "error") }
    readonly property int conLogo: (agenda.auspiciantes || []).filter(a => a.logo).length
    function largo(d) { return new Date(d + "T12:00:00").toLocaleDateString(Qt.locale(), qsTr("d 'de' MMMM 'de' yyyy")) }
    /// Cada día escrito, para que el certificado diga solo los días en que vino cada uno.
    function diasLargos() { const r = {}; for (const c of agenda.charlas || []) r[c.dia] = largo(c.dia); return r }
    /// Los días del programa: «14 de mayo de 2027» o «14 de mayo de 2027 a 16 de mayo de 2027».
    function fecha() {
        const dias = (agenda.charlas || []).map(c => c.dia).sort()
        if (dias.length === 0) return ""
        return dias[0] === dias[dias.length - 1] ? largo(dias[0]) : qsTr("%1 a %2").arg(largo(dias[0])).arg(largo(dias[dias.length - 1]))
    }
    function armar(cual, quienes) {
        resultado = ""
        pedido = Date.now()
        const salio = hacedor.pedir(cual, {
            pedido: pedido, quienes: quienes, medida: dice.medida, hoja: dice.hoja, detalle: dice.detalle,
            evento: dice.evento || deFabrica, firma: dice.firma, cargo: dice.cargo, logo: dice.logo, fecha: fecha(),
            apoyo: dice.apoyo === true, dias: diasLargos(),
            color: ApplicationWindow.window.tema ? ApplicationWindow.window.tema.color.principal : "",
            textos: {
                titulo: qsTr("Certificado de asistencia"), texto: qsTr("asistió a"), textoDistancia: qsTr("asistió a distancia a"), textoOrador: qsTr("participó con una charla en"), y: qsTr("y"),
                todos: qsTr("Todos los certificados"), carpeta: qsTr("Certificados"), archivo: qsTr("Credenciales"),
                papeles: { orador: qsTr("Ponente"), panelista: qsTr("Panelista"), prensa: qsTr("Prensa"), staff: qsTr("Organización"), publico: "" }
            }
        })
        if (!salio) pedido = 0
    }

    PluginPropio {
        id: hacedor
        plugin: "credenciales"; nombre: qsTr("El armado de credenciales")
        // El pedido contesta enseguida; cómo va y cómo terminó llega en `trabajo`.
        onContesto: (control, texto, ok) => { if (!ok) { raiz.pedido = 0; raiz.resultado = qsTr("No salieron: %1").arg(texto) } }
    }
    property double pedido: 0
    readonly property var va: pedido > 0 && hacedor.valores.trabajo && hacedor.valores.trabajo.pedido === pedido ? hacedor.valores.trabajo : null
    readonly property bool armando: pedido > 0
    onVaChanged: {
        if (!va || (va.estado !== "listo" && va.estado !== "error")) return
        // `fuera` trae a quién le faltan letras: la lista no pasa por el asistente, solo sus números.
        const fuera = (va.fuera || []).map(id => (gente.find(p => p.id === id) || { nombre: id }).nombre)
        const chicos = va.chicos || 0
        const por = { nadie: qsTr("no hay nadie en la lista"), nadie_entro: qsTr("no hay nadie en los grupos elegidos"), sin_evento: qsTr("falta el nombre del evento"), letras: qsTr("la letra no tiene los caracteres de esos nombres") }
        if (va.estado === "error") resultado = qsTr("No salieron: %1").arg(por[va.error] || va.error)
        else resultado = (va.cual === "credenciales" ? qsTr("%n credencial(es) en la carpeta del evento.", "", va.hechos) : qsTr("%n certificado(s) en la carpeta del evento.", "", va.hechos))
                         + (fuera.length > 0 ? " " + qsTr("Faltan estos, porque la letra no tiene sus caracteres: %1.").arg(fuera.join(", ")) : "")
                         + (chicos > 0 ? " " + qsTr("%n nombre(s) muy largo(s) salieron con la letra más chica: miralos antes de imprimir.", "", chicos) : "")
                         + (va.sinLogo ? " " + qsTr("Salieron sin el logo: el archivo ya no está donde estaba.") : "")
        // Se anota a quién ya se le hizo, para poder pedir después solo las que faltan.
        if (va.estado === "listo" && va.cual === "credenciales")
            for (const id of va.hechas || []) Studio.evento.padronVm.cambiarAsistente(id, { datos: { credencial: true } })
        const donde = String(va.carpeta || "").split("\\").join("/")
        carpeta = donde === "" ? "" : (donde[0] === "/" ? "file://" : "file:///") + donde.split("/").map(encodeURIComponent).join("/").replace("%3A", ":")
        Qt.callLater(() => { raiz.pedido = 0; hacedor.apagar() })
    }
    FileDialog {
        id: elegir
        title: qsTr("El logo del evento")
        nameFilters: [qsTr("Imágenes (*.png *.jpg *.jpeg)")]
        onAccepted: raiz.anotar({ logo: decodeURIComponent(selectedFile.toString()).replace(Qt.platform.os === "windows" ? /^file:\/\/\// : /^file:\/\//, "") })
    }
    Connections { // no arrancó: el programa ya dijo por qué
        target: hacedor
        function onOcupadoChanged() { if (!hacedor.ocupado && !hacedor.corriendo) raiz.pedido = 0 }
        function onCorriendoChanged() { if (!hacedor.ocupado && !hacedor.corriendo) raiz.pedido = 0 }
    }
    Vacio { visible: hacedor.problema !== ""; texto: hacedor.problema }
    ColumnLayout {
        Layout.fillWidth: true
        visible: hacedor.disponible
        spacing: 8
        // Lo que está pasando y dónde quedó, arriba: con doscientos certificados tarda.
        Rectangle {
            visible: raiz.armando || raiz.resultado !== ""
            Layout.fillWidth: true
            implicitHeight: comoVa.implicitHeight + 20
            radius: Theme.redondeo(12)
            color: Theme.panel
            border.color: Theme.glassBorder
            ColumnLayout {
                id: comoVa
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 6
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                    text: raiz.armando ? (raiz.va && raiz.va.total > 0 ? qsTr("Armando: %1 de %2").arg(raiz.va.hechos).arg(raiz.va.total) : qsTr("Armando…")) : raiz.resultado
                    color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                GlassButton { visible: raiz.carpeta !== "" && !raiz.armando; compact: true; active: true; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally(raiz.carpeta) }
            }
        }
        Text { text: qsTr("Credenciales"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 16; weight: Font.Bold } }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Toda la lista (%1)").arg(raiz.gente.length); enabled: !raiz.armando && raiz.gente.length > 0; onClicked: raiz.armar("credenciales", "todos") }
            GlassButton { visible: raiz.sinHacer.length > 0 && raiz.sinHacer.length < raiz.gente.length
                          text: qsTr("Las que faltan (%1)").arg(raiz.sinHacer.length); active: enabled; enabled: !raiz.armando; onClicked: raiz.armar("credenciales", raiz.sinHacer.map(p => p.id)) }
        }
        RowLayout {
            visible: raiz.gente.length > 0
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: soloA
                Layout.fillWidth: true
                placeholderText: qsTr("El nombre de una persona")
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 14 }
                Accessible.name: placeholderText
            }
            GlassButton { text: raiz.una ? qsTr("Solo la de %1").arg(raiz.una.nombre.split(" ")[0]) : qsTr("Solo la suya"); enabled: !raiz.armando && !!raiz.una; onClicked: raiz.armar("credenciales", [raiz.una.id]) }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [{ v: "chica", t: "86 × 54 mm" }, { v: "mediana", t: "90 × 65 mm" }, { v: "grande", t: "100 × 140 mm" }]
                delegate: GlassButton { required property var modelData; compact: true; text: modelData.t; active: (raiz.dice.medida || "mediana") === modelData.v; activeColor: Theme.destacado
                                        onClicked: raiz.anotar({ medida: modelData.v }) }
            }
            Repeater {
                model: [{ v: "a4", t: qsTr("Hoja A4") }, { v: "carta", t: qsTr("Hoja carta") }]
                delegate: GlassButton { required property var modelData; compact: true; text: modelData.t; active: (raiz.dice.hoja || "a4") === modelData.v; activeColor: Theme.destacado
                                        onClicked: raiz.anotar({ hoja: modelData.v }) }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Certificados"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 16; weight: Font.Bold } }
            GlassButton { text: qsTr("Armar los certificados"); enabled: !raiz.armando && raiz.grupos.some(g => raiz.cuantos[g] > 0); onClicked: raiz.armar("certificados", raiz.grupos) }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [{ v: "entraron", t: qsTr("Los que entraron (%1)") }, { v: "distancia", t: qsTr("A distancia (%1)") }, { v: "oradores", t: qsTr("Los oradores (%1)") }]
                delegate: GlassButton {
                    required property var modelData
                    compact: true; text: modelData.t.arg(raiz.cuantos[modelData.v])
                    active: raiz.grupos.includes(modelData.v); activeColor: Theme.destacado
                    onClicked: raiz.grupos = active ? raiz.grupos.filter(g => g !== modelData.v) : raiz.grupos.concat(modelData.v)
                }
            }
        }
        // Quién miró a distancia: la inscripción por la página no lo sabe (en un webinar, nadie pasa por la
        // puerta), así que lo marca quien organiza.
        ColumnLayout {
            id: aDistancia
            visible: raiz.grupos.includes("distancia")
            readonly property var pueden: raiz.gente.filter(p => p.estado !== "llego" && p.estado !== "se_fue")
            readonly property var porLaPagina: pueden.filter(p => (p.datos || {}).inscripcion === "web" && p.canal !== "online")
            function marcar(p, si) { Studio.evento.padronVm.cambiarAsistente(p.id, { canal: si ? "online" : "sin_definir" }) }
            Layout.fillWidth: true
            spacing: 6
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: aDistancia.pueden.length > 0 ? qsTr("Marcá quién lo miró a distancia: la inscripción por la página no lo sabe.") : qsTr("No hay nadie en la lista que no haya entrado por la puerta.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
            }
            GlassButton {
                visible: aDistancia.porLaPagina.length > 0
                compact: true
                text: qsTr("Los inscriptos por la página que no entraron (%1)").arg(aDistancia.porLaPagina.length)
                onClicked: { for (const p of aDistancia.porLaPagina) aDistancia.marcar(p, true) }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: aDistancia.pueden
                    delegate: GlassButton {
                        required property var modelData
                        compact: true; text: modelData.nombre
                        active: modelData.canal === "online"; activeColor: Theme.destacado
                        Accessible.name: active ? qsTr("%1, lo miró a distancia").arg(modelData.nombre) : modelData.nombre
                        onClicked: aDistancia.marcar(modelData, !active)
                    }
                }
            }
        }
        Repeater {
            model: [{ k: "evento", t: qsTr("Nombre del evento") }, { k: "detalle", t: qsTr("Un renglón más: horas o modalidad") },
                    { k: "firma", t: qsTr("Quién firma los certificados") }, { k: "cargo", t: qsTr("Su cargo") }]
            delegate: ColumnLayout {
                id: dato
                required property var modelData
                Layout.fillWidth: true
                spacing: 2
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: dato.modelData.t; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                TextField {
                    Layout.fillWidth: true
                    text: raiz.dice[dato.modelData.k] || ""
                    placeholderText: dato.modelData.k === "evento" ? raiz.deFabrica : ""
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 14 }
                    Accessible.name: dato.modelData.t
                    onEditingFinished: if (text.trim() !== (raiz.dice[dato.modelData.k] || "")) raiz.anotar({ [dato.modelData.k]: text.trim() })
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { compact: true; text: raiz.dice.logo ? qsTr("Cambiar el logo") : qsTr("Elegir el logo"); onClicked: elegir.open() }
            Text { Layout.fillWidth: true; elide: Text.ElideMiddle; text: String(raiz.dice.logo || "").split(/[\\/]/).pop(); textFormat: Text.PlainText
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            GlassButton { visible: !!raiz.dice.logo; compact: true; icon: "✕"; Accessible.name: qsTr("Quitar el logo"); onClicked: raiz.anotar({ logo: "" }) }
        }
        GlassButton {
            compact: true
            enabled: raiz.conLogo > 0 || active
            text: raiz.conLogo > 0 ? qsTr("Con los logos de los auspiciantes") : qsTr("Con los logos de los auspiciantes (falta cargarlos)")
            active: raiz.dice.apoyo === true; activeColor: Theme.destacado
            onClicked: raiz.anotar({ apoyo: !raiz.dice.apoyo })
        }
    }
    Item { Layout.fillHeight: true }
}
