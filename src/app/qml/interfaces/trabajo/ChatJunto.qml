// El chat de todas las plataformas en una sola lista, en el orden en que llegó. Cada mensaje dice de
// dónde vino; se puede mostrar en pantalla o pasar a la cola de preguntas. Se contesta en todas juntas.
//
// La lista la junta el programa (Studio.sala.chatRecientesUi) y no avisa cuando cambia: se vuelve a
// pedir cada segundo mientras esto se ve.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    readonly property var yt: Studio.modulos.prendidos.youtube ? Studio.youtube : null
    readonly property var tw: Studio.modulos.prendidos.twitch ? Studio.twitch : null
    readonly property bool deYoutube: !!yt && yt.chatBroadcastId !== ""
    readonly property bool deTwitch: !!tw && tw.chatOn
    readonly property var fb: Studio.modulos.prendidos.facebook ? Studio.facebook : null
    readonly property bool deFacebook: !!fb && fb.chatLiveId !== ""
    /// Con la ventana chica, los botones van debajo del mensaje.
    readonly property bool angosta: width < 200
    readonly property var chats: [deYoutube ? "YouTube" : "", deTwitch ? "Twitch" : "", deFacebook ? "Facebook" : ""].filter(x => x)
    readonly property var nombres: ({ youtube: "YouTube", twitch: "Twitch", facebook: "Facebook", room: qsTr("Sala") })
    readonly property var colores: ({ youtube: "#ff4e45", twitch: "#a970ff", facebook: "#4e8df5" }) // color fijo: el de cada plataforma
    /// Subió la lista para leer algo: no se la mueve hasta que vuelva al final.
    property bool leyendo: false
    property int nuevos: 0
    property string ultima: ""
    property bool primera: true
    dato: angosta ? "" : chats.join(" + ")

    function traer() {
        const l = Array.from(Studio.sala.chatRecientesUi())
        // Solo lo que cambió: rearmar todo cada segundo haría saltar la lista.
        const claves = l.map(m => m.key)
        while (mensajes.count > 0 && !claves.includes(mensajes.get(0).key)) mensajes.remove(0)
        for (let i = 0; i < l.length; ++i) {
            const m = l[i], x = { key: m.key, source: m.source, author: m.author, texto: m.text, destacado: m.destacado }
            if (i < mensajes.count && mensajes.get(i).key === m.key) {
                if (mensajes.get(i).destacado !== m.destacado) mensajes.setProperty(i, "destacado", m.destacado)
            } else if (i < mensajes.count) mensajes.set(i, x)
            else { mensajes.append(x); if (leyendo) nuevos++ }
        }
        while (mensajes.count > l.length) mensajes.remove(mensajes.count - 1)
        const fin = claves.length ? claves[claves.length - 1] : ""
        if (fin !== ultima && !leyendo) Qt.callLater(lista.positionViewAtEnd)
        ultima = fin
    }
    function sacarAlertas(m, minutos) {
        if (Studio.oficio) Studio.oficio.hacer("sacar_de", minutos > 0 ? { fuente: m.source, nombre: m.author, minutos: minutos, sinDeshacer: true }
                                                                 : { fuente: m.source, nombre: m.author, texto: m.texto.trim(), sinDeshacer: true })
    }
    // Mandar es de a una plataforma y la respuesta llega después: el texto se borra enseguida, pero si no
    // salió por ninguna vuelve al campo, y si falló alguna se dice cuál.
    property var envio: null
    function mandar() {
        const t = respuesta.text.trim()
        if (t === "") return
        const van = [], fallaron = []
        if (deTwitch) { if (tw.chatOn) { tw.sendChat(t); van.push("Twitch") } else fallaron.push("Twitch") }
        if (deYoutube) { yt.sendChat(t); van.push("YouTube") }
        if (deFacebook) { fb.sendChat(t); van.push("Facebook") }
        envio = { texto: t, todas: van.length + fallaron.length, fallaron: fallaron }
        respuesta.clear()
        seMando.restart()
    }
    function fallo(nombre) {
        if (envio && !envio.fallaron.includes(nombre)) envio = Object.assign({}, envio, { fallaron: envio.fallaron.concat([nombre]) })
    }
    Connections { target: raiz.yt; ignoreUnknownSignals: true; function onErrorChanged() { if (seMando.running && raiz.yt.lastError !== "") raiz.fallo("YouTube") } }
    Connections { target: raiz.fb; ignoreUnknownSignals: true; function onErrorChanged() { if (seMando.running && raiz.fb.lastError !== "") raiz.fallo("Facebook") } }
    Timer {
        id: seMando
        interval: 6000
        onTriggered: {
            const e = raiz.envio
            raiz.envio = null
            if (!e || e.fallaron.length === 0) return
            if (e.fallaron.length >= e.todas) {
                if (respuesta.text.trim() === "") respuesta.text = e.texto
                raiz.ventana.toast(qsTr("No salió el mensaje por %1. Quedó escrito para mandarlo de nuevo.").arg(e.fallaron.join(", ")), "error")
            } else {
                raiz.ventana.toast(qsTr("Tu mensaje no salió por %1.").arg(e.fallaron.join(", ")), "warn")
            }
        }
    }

    // Uno por vez, y se saca solo: con el juego en la mano nadie vuelve a buscarlo en la lista.
    readonly property int segundosEnPantalla: 15
    property string mostrado: ""
    function mostrar(clave) {
        for (let i = 0; i < mensajes.count; ++i)
            if (mensajes.get(i).destacado && mensajes.get(i).key !== clave) Studio.sala.quitarDestacadoChatUi(mensajes.get(i).key)
        if (mostrado !== "" && mostrado !== clave) Studio.sala.quitarDestacadoChatUi(mostrado)
        mostrado = clave !== "" && Studio.sala.destacarChatUi(clave) ? clave : ""
        if (mostrado !== "") seSaca.restart(); else seSaca.stop()
        traer()
    }
    Timer { id: seSaca; interval: raiz.segundosEnPantalla * 1000; onTriggered: raiz.sacar() }
    function sacar() {
        if (mostrado !== "") Studio.sala.quitarDestacadoChatUi(mostrado)
        mostrado = ""
        seSaca.stop()
        traer()
    }
    /// Quien ganó el sorteo: se marca lo que escribe, para ver si contestó.
    readonly property var gano: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.salio || null : null

    /// Los mensajes que son una suscripción, un regalo, un raid o un Super Chat: {clave: qué es}.
    readonly property var avisos: {
        const a = {}
        for (const x of Array.from(Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado.avisos || [] : []))
            if (!x.prueba) a[[x.fuente, x.nombre, x.texto].join("\n")] = ventana.nombreDeAlerta(x)
        return a
    }

    /// El mensaje con los botones de moderar a la vista: están detrás de un toque, para no borrar sin querer.
    property string moderando: ""

    ListModel { id: mensajes }
    Timer { interval: 1000; repeat: true; triggeredOnStart: true; running: raiz.visible; onTriggered: raiz.traer() }

    Vacio {
        visible: raiz.chats.length === 0 && mensajes.count === 0
        texto: qsTr("Acá se juntan los mensajes de todas tus plataformas. Aparecen cuando salís en vivo.")
        accion: raiz.tw && raiz.tw.loggedIn ? qsTr("Prender el chat de Twitch") : qsTr("Conectar tus canales")
        onPedido: if (raiz.tw && raiz.tw.loggedIn) raiz.tw.setChatOn(true); else ApplicationWindow.window.irAlPaso(1)
    }
    Item {
        Layout.fillWidth: true; Layout.fillHeight: true
        ListView {
            id: lista
            anchors.fill: parent
            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            model: mensajes
            function asomar(cual) { forceLayout(); positionViewAtIndex(cual, ListView.Contain) }
            onMovementEnded: { raiz.leyendo = !atYEnd; if (!raiz.leyendo) raiz.nuevos = 0 }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Rectangle {
                id: msj
                required property int index
                required property string key
                required property string source
                required property string author
                required property string texto
                required property bool destacado
                readonly property bool deQuienGano: !!raiz.gano && raiz.gano.fuente === source && raiz.gano.nombre === author
                readonly property string aviso: raiz.avisos[[source, author, texto.trim()].join("\n")] || ""
                width: ListView.view.width
                readonly property bool modera: raiz.moderando === key
                // En el último mensaje los botones se abren debajo del borde.
                onModeraChanged: if (modera) Qt.callLater(lista.asomar, index)
                readonly property real alto: raiz.angosta ? renglon.implicitHeight + botones.height + 18 : Math.max(40, renglon.implicitHeight + 14)
                height: alto + (modera ? moderar.height + 8 : 0)
                radius: Theme.redondeo(10)
                color: destacado ? Qt.alpha(Theme.accent, 0.2) : aviso !== "" ? Qt.alpha(Theme.accent, 0.12) : sobre.hovered ? Theme.velo(0.07) : "transparent"
                HoverHandler { id: sobre }
                Rectangle {
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 7 }
                    width: 4; radius: 2
                    color: raiz.colores[msj.source] || Theme.textDim
                }
                Text {
                    id: renglon
                    x: 19; y: raiz.angosta ? 6 : (msj.alto - height) / 2
                    width: parent.width - 25 - (raiz.angosta ? 0 : botones.width + 4)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText // lo escribe cualquiera
                    text: (msj.deQuienGano ? "🏆 " : "") + (msj.aviso !== "" ? "♥ " + msj.aviso + " · " : "") + msj.author + ": " + msj.texto
                    color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: msj.deQuienGano || msj.aviso !== "" ? Font.Bold : Font.Normal }
                    Accessible.name: (raiz.nombres[msj.source] || "") + ". " + text
                }
                Flow {
                    id: moderar
                    visible: msj.modera
                    x: 19; y: msj.alto
                    width: parent.width - 25
                    spacing: 4
                    // Si era una suscripción o un Super Chat, su alerta también sale de la pantalla y de la página.
                    GlassButton { compact: true; text: qsTr("Borrar"); onClicked: { raiz.moderando = ""; Studio.sala.borrarChatUi(msj.key); raiz.sacarAlertas(msj, 0); raiz.traer() } }
                    GlassButton { compact: true; text: qsTr("Silenciar 10 minutos"); onClicked: { raiz.moderando = ""; Studio.sala.suspenderChatUi(msj.key, 600); raiz.sacarAlertas(msj, 10); raiz.traer() } }
                }
                Row {
                    id: botones
                    x: raiz.angosta ? 19 : parent.width - width - 4
                    y: raiz.angosta ? renglon.implicitHeight + 11 : 5
                    spacing: 4
                    GlassButton {
                        compact: true; text: "⋯"; active: msj.modera
                        Accessible.name: qsTr("Borrar o silenciar")
                        ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                        onClicked: raiz.moderando = msj.modera ? "" : msj.key
                    }
                    GlassButton {
                        compact: true; text: "?"
                        Accessible.name: qsTr("Pasar a las preguntas")
                        ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                        onClicked: Studio.sala.preguntaDesdeChatUi(msj.key)
                    }
                    GlassButton {
                        compact: true; active: msj.destacado; text: msj.destacado ? "★" : "☆"
                        Accessible.name: msj.destacado ? qsTr("Sacar de la pantalla") : qsTr("Mostrar en pantalla")
                        ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: Accessible.name
                        onClicked: {
                            if (!msj.destacado) { raiz.mostrar(msj.key); return }
                            Studio.sala.quitarDestacadoChatUi(msj.key)
                            raiz.traer()
                        }
                    }
                }
            }
        }
        GlassButton {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 }
            visible: raiz.leyendo && raiz.nuevos > 0
            compact: true; active: true
            text: qsTr("%n mensaje(s) nuevo(s)", "", raiz.nuevos)
            onClicked: { raiz.leyendo = false; raiz.nuevos = 0; lista.positionViewAtEnd() }
        }
    }
    GlassButton { Layout.fillWidth: true; visible: raiz.mostrado !== ""; text: qsTr("Sacar el mensaje de la pantalla"); onClicked: raiz.sacar() }
    RowLayout {
        Layout.fillWidth: true
        visible: raiz.chats.length > 0
        spacing: 8
        TextField {
            id: respuesta
            Layout.fillWidth: true
            implicitHeight: 40
            leftPadding: 12
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: respuesta.activeFocus ? Theme.text : Theme.glassBorder }
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: raiz.angosta ? qsTr("Escribir") : raiz.chats.length === 3 ? qsTr("Escribir en los tres chats") : raiz.chats.length === 2 ? qsTr("Escribir en los dos chats") : qsTr("Escribir en el chat")
            font { family: Theme.font; pixelSize: 14 }
            Accessible.name: placeholderText
            onAccepted: raiz.mandar()
        }
        GlassButton { visible: !raiz.angosta; text: qsTr("Mandar"); enabled: respuesta.text.trim() !== ""; onClicked: raiz.mandar() }
    }
}
