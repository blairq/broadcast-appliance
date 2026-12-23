// La sala: una tarjeta por banca. Sin votación, un toque marca quién está; con una votación nominal,
// cada banca muestra su voto y se carga con un toque o con el teclado (1 a favor, 2 en contra, 3 se
// abstiene, 4 no vota, Retroceso lo borra; las flechas cambian de banca). A mano alzada o secreta, los
// totales. Studio.asamblea.sesion (asamblea/Sesion).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Rectangle {
    id: sala
    readonly property var sesion: Studio.asamblea.sesion
    readonly property var s: sesion.estado
    readonly property var v: s.votacion || null
    readonly property bool nominal: !!v && v.metodo === "nominal"
    readonly property var todos: s.integrantes || []
    readonly property var q: Studio.quorum.estado
    readonly property var oficiales: Studio.quorum.oficiales
    readonly property var ultima: oficiales.length > 0 ? oficiales[oficiales.length - 1] : null
    /// La escena que tiene el tablero de la votación (assets/graficos/tablero-votacion): se llena solo.
    readonly property var tablero: Array.from(Studio.rotulador ? Studio.rotulador.fuentes : []).find(f => f.grafico === "tablero-votacion") || null
    readonly property bool tableroSeVe: !!tablero && Studio.currentScene === tablero.escena
    property string volverA: ""
    function mostrarTablero() {
        if (tableroSeVe) { if (volverA !== "") Studio.escenas.takeScene(volverA); return }
        volverA = Studio.currentScene
        Studio.escenas.takeScene(tablero.escena)
    }
    component VerTablero: GlassButton {
        visible: !!sala.tablero && sala.s.estado !== "reservada" && (!sala.tableroSeVe || sala.volverA !== "")
        active: sala.tableroSeVe
        text: sala.tableroSeVe ? qsTr("Volver a la sala") : qsTr("Mostrar el tablero")
        ToolTip.visible: hovered; ToolTip.delay: 500
        ToolTip.text: qsTr("Pone la votación en lo que se ve. Hasta proclamar muestra cuántos votaron, no qué votaron.")
        onClicked: sala.mostrarTablero()
    }
    /// La banca que recibe la próxima tecla.
    property int cual: 0
    onCualChanged: if (nominal) hoja.mostrar(cual)
    onNominalChanged: if (nominal) { cual = pendiente(0); forceActiveFocus() }

    readonly property var opciones: [
        { v: "afirmativo", t: qsTr("A favor"), c: Theme.ok }, { v: "negativo", t: qsTr("En contra"), c: Theme.live },
        { v: "abstencion", t: qsTr("Se abstiene"), c: Theme.amber }, { v: "no_participa", t: qsTr("No vota"), c: Theme.textDim } ]
    function opcion(voto) { return opciones.find(o => o.v === voto) || null }
    /// La primera banca presente sin voto desde `desde` (dando la vuelta).
    function pendiente(desde) {
        for (let k = 0; k < todos.length; ++k) {
            const i = (desde + k) % todos.length
            if (todos[i].presente && !todos[i].voto) return i
        }
        return Math.min(desde, Math.max(0, todos.length - 1))
    }
    function votar(i, voto) {
        if (!todos[i] || !todos[i].presente) return
        if (sesion.votarUi(todos[i].id, voto) && voto !== "") cual = pendiente(i + 1)
    }
    Keys.onPressed: e => {
        if (!nominal) return
        const n = [Qt.Key_1, Qt.Key_2, Qt.Key_3, Qt.Key_4].indexOf(e.key)
        if (n >= 0) votar(cual, opciones[n].v)
        else if (e.key === Qt.Key_Backspace) votar(cual, "")
        else if (e.key === Qt.Key_Right || e.key === Qt.Key_Down) cual = Math.min(todos.length - 1, cual + 1)
        else if (e.key === Qt.Key_Left || e.key === Qt.Key_Up) cual = Math.max(0, cual - 1)
        else return
        e.accepted = true
        hoja.mostrar(cual)
    }

    radius: Theme.redondeo(18)
    color: Theme.panel
    border.color: Theme.glassBorder
    clip: true

    component Total: ColumnLayout {
        property string que: ""
        property int cuantos: 0
        property color tono: Theme.text
        spacing: 0
        Text { Layout.alignment: Qt.AlignHCenter; text: cuantos; color: tono; font { family: Theme.letraTitulo; pixelSize: 34; weight: Font.Bold } }
        Text { Layout.alignment: Qt.AlignHCenter; text: que; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    }

    ColumnLayout {
        anchors { fill: parent; margins: 20 }
        spacing: 14

        // --- Qué se vota, o quién está ------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight; textFormat: Text.PlainText
                       text: sala.v ? sala.v.asunto : qsTr("Quién está en su banca")
                       color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: !sala.v ? qsTr("Tocá una banca cuando llega o cuando se va: la hora queda en el acta.")
                             : sala.v.motivo !== "" ? sala.v.motivo + (sala.nominal && sala.v.faltan.length > 0 && sala.v.faltan.length <= 4 ? " " + sala.v.faltan.join(", ") : "")
                             : sala.v.empate ? qsTr("Empate: falta el voto de la presidencia.") : qsTr("Están todos. Se puede proclamar.")
                       color: sala.v && sala.v.empate ? Theme.amber : sala.v && sala.v.listo ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 15; weight: sala.v ? Font.DemiBold : Font.Normal } }
            }
            Repeater {
                model: sala.v ? [ [qsTr("A favor"), sala.v.afirmativos, Theme.ok], [qsTr("En contra"), sala.v.negativos, Theme.live],
                                  [qsTr("Abstenciones"), sala.v.abstenciones, Theme.amber] ] : []
                delegate: Total { required property var modelData; que: modelData[0]; cuantos: modelData[1]; tono: modelData[2] }
            }
        }

        // --- Mano alzada o secreta: los totales ----------------------------------------------
        ColumnLayout {
            visible: !!sala.v && !sala.nominal
            Layout.alignment: Qt.AlignHCenter
            Layout.fillHeight: true
            spacing: 12
            Item { Layout.fillHeight: true }
            Repeater {
                model: [ { k: "afirmativos", t: qsTr("A favor") }, { k: "negativos", t: qsTr("En contra") },
                         { k: "abstenciones", t: qsTr("Abstenciones") }, { k: "no_participan", t: qsTr("No votan") } ]
                delegate: RowLayout {
                    id: renglon
                    required property var modelData
                    readonly property int n: sala.v ? sala.v[modelData.k] : 0
                    spacing: 14
                    function poner(x) { sala.sesion.contarUi({ [modelData.k]: Math.max(0, x) }) }
                    Text { Layout.preferredWidth: 170; text: renglon.modelData.t; color: Theme.text; font { family: Theme.font; pixelSize: 18; weight: Font.DemiBold } }
                    GlassButton { implicitWidth: 52; implicitHeight: 52; letra: 22; text: "−"; Accessible.name: qsTr("Uno menos"); onClicked: renglon.poner(renglon.n - 1) }
                    Text { Layout.preferredWidth: 64; horizontalAlignment: Text.AlignHCenter; text: renglon.n; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 34; weight: Font.Bold } }
                    GlassButton { implicitWidth: 52; implicitHeight: 52; letra: 22; text: "+"; Accessible.name: qsTr("Uno más"); onClicked: renglon.poner(renglon.n + 1) }
                    GlassButton { text: qsTr("Todos los que faltan"); visible: !!sala.v && sala.v.presentes > suma; onClicked: renglon.poner(renglon.n + sala.v.presentes - suma)
                                  readonly property int suma: sala.v ? sala.v.afirmativos + sala.v.negativos + sala.v.abstenciones + sala.v.no_participan : 0 }
                }
            }
            Item { Layout.fillHeight: true }
        }

        // --- Las bancas ------------------------------------------------------------------------
        Vacio { visible: sala.todos.length === 0 && !sala.v; texto: qsTr("Todavía no hay integrantes con banca.")
                accion: qsTr("Cargar los integrantes"); onPedido: ApplicationWindow.window.irA("2") }
        Flickable {
            id: hoja
            visible: !sala.v || sala.nominal
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentHeight: bancas.height
            ScrollBar.vertical: ScrollBar {}
            readonly property real aire: 10
            // Que se vean todas las bancas a la vez: si no entran, más columnas, hasta donde se lee el nombre.
            readonly property int columnas: {
                const alto = sala.nominal ? 80 : 66, con = ancho => Math.max(1, Math.floor((width + aire) / (ancho + aire)))
                let n = con(190)
                while (n < con(150) && Math.ceil(sala.todos.length / n) * (alto + aire) - aire > height) ++n
                return n
            }
            function mostrar(i) {
                const c = tarjetas.itemAt(i)
                if (!c) return
                if (c.y < contentY) contentY = c.y
                else if (c.y + c.height > contentY + height) contentY = c.y + c.height - height
            }
            Grid {
                id: bancas
                width: parent.width
                columns: hoja.columnas
                spacing: hoja.aire
                Repeater {
                    id: tarjetas
                    // Por cantidad: con la lista entera, cada voto rearmaba todas las tarjetas.
                    model: sala.todos.length
                    delegate: Rectangle {
                        id: banca
                        required property int index
                        readonly property var modelData: sala.todos[index] || ({ nombre: "", banca: "", bloque: "", presente: false, por: "", voto: "" })
                        readonly property bool toca: sala.nominal && sala.cual === index && modelData.presente
                        readonly property var elegida: sala.opcion(modelData.voto)
                        width: Math.floor((bancas.width - hoja.aire * (hoja.columnas - 1)) / hoja.columnas) - 1
                        height: sala.nominal ? 80 : 66
                        radius: Theme.redondeo(12)
                        color: modelData.presente ? Theme.velo(0.05) : "transparent"
                        border { width: toca ? 3 : elegida ? 2 : 1
                                 color: toca ? Theme.destacado : elegida ? elegida.c : modelData.presente && !sala.nominal ? Theme.ok : Theme.glassBorder }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.nombre + ", " + (modelData.presente ? qsTr("presente") : qsTr("ausente"))
                        activeFocusOnTab: !sala.nominal
                        function alternar() {
                            if (sala.nominal) { sala.cual = index; sala.forceActiveFocus(); return }
                            if (modelData.por === "conexion") return // está conectado: se va cuando se desconecta
                            sala.sesion.presenteUi(modelData.id, !modelData.presente)
                        }
                        Accessible.onPressAction: alternar()
                        Keys.onSpacePressed: alternar()
                        Keys.onReturnPressed: alternar()
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: banca.alternar() }
                        ColumnLayout {
                            anchors { fill: parent; margins: 10 }
                            spacing: 3
                            opacity: banca.modelData.presente ? 1 : 0.62
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text { text: banca.modelData.banca; color: Theme.textDim; font { family: Theme.letraTitulo; pixelSize: 15; weight: Font.Bold } }
                                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: banca.modelData.nombre
                                       color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                                Text { visible: banca.modelData.presente && !sala.nominal; text: "✓"
                                       color: Theme.ok; font { pixelSize: 16; weight: Font.Bold } }
                            }
                            Text {
                                visible: !sala.nominal || !banca.modelData.presente
                                Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                                text: !banca.modelData.presente ? qsTr("Ausente") : banca.modelData.por === "conexion" ? qsTr("Conectado") + (banca.modelData.bloque ? " · " + banca.modelData.bloque : "")
                                      : banca.modelData.bloque || qsTr("Presente")
                                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                            }
                            Row {
                                visible: sala.nominal && banca.modelData.presente
                                spacing: 5
                                Repeater {
                                    model: sala.opciones
                                    delegate: Rectangle {
                                        id: boton
                                        required property var modelData
                                        required property int index
                                        readonly property bool puesta: banca.modelData.voto === modelData.v
                                        width: (banca.width - 20 - 15) / 4; height: 36; radius: Theme.redondeo(9)
                                        color: puesta ? modelData.c : zonaVoto.containsMouse ? Theme.velo(0.14) : Theme.velo(0.07)
                                        Accessible.role: Accessible.Button
                                        Accessible.name: qsTr("%1: %2").arg(banca.modelData.nombre).arg(modelData.t)
                                        Accessible.onPressAction: sala.votar(banca.index, puesta ? "" : modelData.v)
                                        Text { anchors.centerIn: parent; text: [qsTr("Sí", "voto"), qsTr("No", "voto"), qsTr("Abs.", "voto"), "—"][boton.index]
                                               color: boton.puesta ? Theme.sobre(boton.modelData.c) : Theme.text; font { family: Theme.font; pixelSize: boton.width < 34 ? 12 : 14; weight: Font.Bold } }
                                        MouseArea { id: zonaVoto; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                                    onClicked: { sala.forceActiveFocus(); sala.votar(banca.index, boton.puesta ? "" : boton.modelData.v) } }
                                        ToolTip.visible: zonaVoto.containsMouse; ToolTip.delay: 500; ToolTip.text: modelData.t
                                    }
                                }
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
        }

        // --- Lo que se puede hacer -----------------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            visible: !!sala.v
            spacing: 10
            Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: sala.nominal && !sala.v.empate; text: qsTr("Con el teclado: 1 sí, 2 no, 3 se abstiene, 4 no vota.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            Item { visible: !sala.nominal || sala.v.empate; Layout.fillWidth: true }
            Repeater {
                model: sala.v && sala.v.empate ? [ { v: "afirmativo", t: qsTr("Desempata a favor") }, { v: "negativo", t: qsTr("Desempata en contra") } ] : []
                delegate: GlassButton {
                    required property var modelData
                    implicitHeight: 44; text: modelData.t; active: true; activeColor: Theme.destacado
                    onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Así votó la presidencia?"), text: qsTr("Con ese voto se proclama el resultado y va al acta."),
                                                                  accept: modelData.t, reject: qsTr("Volver"), peligro: false, action: () => sala.sesion.proclamarUi(modelData.v) })
                }
            }
            VerTablero {}
            GlassButton { text: qsTr("Dejar sin efecto"); onClicked: motivo.pedir(qsTr("Dejar sin efecto esta votación"), qsTr("Los votos cargados se pierden. El motivo va al acta."), qsTr("Dejar sin efecto"), t => sala.sesion.votacionAnularUi(t)) }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !sala.v && !!sala.ultima
            spacing: 10
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                   text: !sala.ultima ? "" : sala.ultima.anulada ? qsTr("Sin efecto: %1").arg(sala.ultima.asunto)
                         : (sala.ultima.aprobado ? qsTr("Aprobado, %1 a %2: %3") : qsTr("Rechazado, %1 a %2: %3")).arg(sala.ultima.afirmativos).arg(sala.ultima.negativos).arg(sala.ultima.asunto)
                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            VerTablero {}
            GlassButton { visible: !!sala.ultima && !sala.ultima.anulada; text: qsTr("Anular el resultado")
                          onClicked: motivo.pedir(qsTr("Anular el último resultado"), qsTr("En el acta quedan el resultado y el motivo. En la página y en los rótulos deja de salir."), qsTr("Anular"), t => Studio.quorum.anularUi(sala.oficiales.length, t)) }
        }
    }
    PedirMotivo { id: motivo }
}
