// La sala: el plano, con cada banca donde está de verdad, o una tarjeta por banca (se elige arriba). Sin votación, un toque marca quién está; con una votación nominal,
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
    readonly property bool sinQuorum: !!v && !v.hay_quorum
    /// Votando, en una ventana baja, la pantalla de trabajo le deja el lugar de las escenas.
    readonly property bool pideLugar: !!v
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
    /// Cómo se ve el tablero: su forma y su tema, sin ir a «Avanzado».
    component ComoTablero: GlassButton {
        visible: !!sala.tablero && sala.s.estado !== "reservada"
        text: "⋯"; Accessible.name: qsTr("Cómo se ve el tablero")
        ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Cómo se ve el tablero")
        onClicked: comoEs.popup()
        function poner(clave, v) { Studio.rotulador.setValor(sala.tablero.id, clave, v) }
        readonly property var valores: sala.tablero ? sala.tablero.valores || {} : ({})
        Menu {
            id: comoEs
            Repeater {
                model: [ { v: "auto", t: qsTr("La sala, como está") }, { v: "lista", t: qsTr("Lista con nombres") }, { v: "totales", t: qsTr("Solo los totales") }, { v: "franja", t: qsTr("Franja abajo, con la sala a la vista") } ]
                delegate: MenuItem { required property var modelData; text: modelData.t; checkable: true; checked: (valores.forma || "auto") === modelData.v; onTriggered: poner("forma", modelData.v) }
            }
            MenuSeparator {}
            Repeater {
                model: [ { v: "version", t: qsTr("Con los colores de la ventana") }, { v: "contraste", t: qsTr("Alto contraste") } ]
                delegate: MenuItem { required property var modelData; text: modelData.t; checkable: true; checked: (valores.tema || "version") === modelData.v; onTriggered: poner("tema", modelData.v) }
            }
        }
    }
    component VerTablero: GlassButton {
        visible: !!sala.tablero && sala.s.estado !== "reservada" && (!sala.tableroSeVe || sala.volverA !== "")
        active: sala.tableroSeVe
        text: sala.tableroSeVe ? qsTr("Volver a la sala") : qsTr("Mostrar el tablero")
        ToolTip.visible: hovered; ToolTip.delay: 500
        ToolTip.text: qsTr("Pone la votación en lo que se ve. Hasta proclamar muestra cuántos votaron, no qué votaron.")
        onClicked: sala.mostrarTablero()
    }
    /// La mayoría que hace falta, en palabras.
    function mayoriaDe(v) {
        const n = v.necesarios
        return v.mayoria === "simple" ? qsTr("Mayoría simple: más a favor que en contra")
             : v.mayoria === "absoluta" ? qsTr("Más de la mitad de los presentes: hacen falta %1").arg(n)
             : v.mayoria === "absoluta_miembros" ? qsTr("Más de la mitad del cuerpo: hacen falta %1").arg(n)
             : v.mayoria === "dos_tercios_presentes" ? qsTr("Dos tercios de los presentes: hacen falta %1").arg(n)
             : v.mayoria === "dos_tercios_miembros" ? qsTr("Dos tercios del cuerpo: hacen falta %1").arg(n)
             : v.mayoria === "tres_cuartos_presentes" ? qsTr("Tres cuartos de los presentes: hacen falta %1").arg(n)
             : v.mayoria === "tres_cuartos_miembros" ? qsTr("Tres cuartos del cuerpo: hacen falta %1").arg(n) : ""
    }
    /// El plano o las tarjetas: lo que se eligió, o el plano si las bancas ya tienen su lugar y se leen.
    property string vista: ""
    Component.onCompleted: vista = String(Studio.uiValor("gobierno.sala") || "")
    readonly property bool conPlano: todos.length > 0 && plano.completo
    /// (el alto que queda sin lo de arriba y lo de abajo: medirlo del plano mismo lo haría aparecer y desaparecer)
    readonly property bool seLee: Math.min((width - 32) / plano.ancho, (height - 190) / plano.alto) >= 46
    readonly property bool enPlano: conPlano && (vista === "" ? !!Studio.cuerpo.recinto.forma && seLee : vista === "plano")
    property bool acomodando: false
    function verComo(v) { vista = v; acomodando = false; Studio.uiGuardar("gobierno.sala", v) }

    /// Con la sesión abierta, irse cambia el quórum y queda en el acta: el primer toque pregunta.
    property int saliendo: -1
    readonly property bool enSesion: s.estado === "abierta" || s.estado === "reservada" || s.estado === "intermedio"
    Timer { id: espera; interval: 4000; onTriggered: sala.saliendo = -1 }
    function tocar(i) {
        const g = todos[i]
        if (!g) return
        if (nominal) { cual = i; forceActiveFocus(); return }
        if (g.por === "conexion") return // está conectado: se va cuando se desconecta
        if (g.presente && enSesion && saliendo !== i) { saliendo = i; espera.restart(); return }
        saliendo = -1
        sesion.presenteUi(g.id, !g.presente)
    }
    /// La votación proclamada `o`, de nuevo y con los votos que tenía.
    function repetir(o) {
        const votos = {}
        for (const x of o.nominal || []) votos[x.id] = x.voto
        return sesion.votacionAbrirUi({ asunto: o.asunto, punto: o.punto || 0, mayoria: o.mayoria, metodo: o.metodo || "nominal", votos: votos })
    }
    function resultadoDe(o) {
        return o.anulada ? qsTr("Sin efecto: %1").arg(o.anulada)
             : o.desempate ? (o.aprobado ? qsTr("Aprobado. Empate %1 a %2, desempató la presidencia") : qsTr("Rechazado. Empate %1 a %2, desempató la presidencia")).arg(o.afirmativos).arg(o.negativos)
             : (o.aprobado ? qsTr("Aprobado, %1 a %2") : qsTr("Rechazado, %1 a %2")).arg(o.afirmativos).arg(o.negativos)
    }

    /// La banca que recibe la próxima tecla.
    property int cual: 0
    onCualChanged: if (nominal) hoja.mostrar(cual)
    onNominalChanged: if (nominal) { cual = pendiente(0); forceActiveFocus() }

    readonly property var opciones: [
        { v: "afirmativo", t: qsTr("A favor"), corto: qsTr("Sí", "voto"), c: Theme.ok }, { v: "negativo", t: qsTr("En contra"), corto: qsTr("No", "voto"), c: Theme.live },
        { v: "abstencion", t: qsTr("Se abstiene"), corto: qsTr("Abs.", "voto"), c: Theme.amber }, { v: "no_participa", t: qsTr("No vota"), corto: "—", c: Theme.textDim } ]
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
        anchors { fill: parent; margins: sala.apretada ? 12 : 20 }
        spacing: sala.apretada ? 8 : 14

        // --- Qué se vota, o quién está ------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: sala.apretada ? 1 : 3; elide: Text.ElideRight; textFormat: Text.PlainText
                       text: sala.v ? sala.v.asunto : qsTr("Quién está en su banca")
                       color: Theme.text; font { family: Theme.letraTitulo; pixelSize: sala.apretada ? 18 : 22; weight: Font.Bold } }
                // Quien votó y se desconectó se lee entero: de eso depende lo que elige la mesa.
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                       maximumLineCount: sala.v && sala.v.desconectados && sala.v.desconectados.length > 0 ? 8 : sala.apretada && sala.saliendo < 0 && !sala.acomodando ? 1 : 4
                       elide: Text.ElideRight
                       text: sala.acomodando ? qsTr("Elegí la forma de la sala, o arrastrá cada banca a su lugar. Queda para las próximas sesiones, el tablero y la página.")
                             : sala.saliendo >= 0 && sala.todos[sala.saliendo] ? qsTr("¿%1 se retira? Tocá otra vez para confirmar: queda en el acta.").arg(sala.todos[sala.saliendo].nombre)
                             : !sala.v ? qsTr("Tocá una banca cuando llega o cuando se va: la hora queda en el acta.")
                             : sala.sinQuorum ? qsTr("Se perdió el quórum: hay %1 y hacen falta %2.").arg(sala.q.presentes).arg(sala.q.necesarios) + (sala.v.motivo !== "" ? " " + sala.v.motivo : "")
                             : sala.v.motivo !== "" ? sala.v.motivo + (sala.nominal && sala.v.faltan.length > 0 && sala.v.faltan.length <= 4 ? " " + sala.v.faltan.join(", ") : "")
                             : sala.v.empate ? qsTr("Empate: falta el voto de la presidencia.") : qsTr("Están todos. Se puede proclamar.")
                       color: sala.sinQuorum && sala.saliendo < 0 ? Theme.live : sala.v && sala.v.empate ? Theme.amber : sala.v && sala.v.listo ? Theme.ok : Theme.textDim; font { family: Theme.font; pixelSize: 15; weight: sala.v ? Font.DemiBold : Font.Normal } }
                // Qué mayoría hace falta y, con los votos completos, si alcanza.
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: sala.apretada ? 1 : 3; elide: Text.ElideRight; visible: !!sala.v && text !== "" && (!sala.apretada || sala.v.listo)
                       text: !sala.v ? "" : sala.mayoriaDe(sala.v) + (!sala.v.listo || sala.v.empate || sala.sinQuorum ? "" : ". " + (sala.v.alcanza ? qsTr("Alcanza.") : qsTr("No alcanza.")))
                       color: !sala.v || !sala.v.listo || sala.v.empate || sala.sinQuorum ? Theme.textDim : sala.v.alcanza ? Theme.ok : Theme.live
                       font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            }
            // Cómo se mira la sala.
            Row {
                visible: sala.conPlano && !sala.v
                spacing: 6
                GlassButton { compact: true; text: qsTr("Sala"); active: sala.enPlano; onClicked: sala.verComo("plano") }
                GlassButton { compact: true; text: qsTr("Tarjetas"); active: !sala.enPlano; onClicked: sala.verComo("tarjetas") }
                GlassButton { compact: true; visible: sala.enPlano; text: sala.acomodando ? qsTr("Listo") : qsTr("Mover las bancas"); active: sala.acomodando
                              onClicked: sala.acomodando = !sala.acomodando }
            }
            Repeater {
                model: sala.v && !sala.angosta ? [ [qsTr("A favor"), sala.v.afirmativos, Theme.ok], [qsTr("En contra"), sala.v.negativos, Theme.live],
                                  [qsTr("Abstenciones"), sala.v.abstenciones, Theme.amber] ] : []
                delegate: Total { required property var modelData; que: modelData[0]; cuantos: modelData[1]; tono: modelData[2] }
            }
        }

        // En una ventana angosta los totales van en un renglón: al lado no dejaban lugar para el tema.
        Row {
            visible: !!sala.v && sala.angosta
            spacing: 14
            Repeater {
                model: sala.v ? [ [qsTr("A favor"), sala.v.afirmativos, Theme.ok], [qsTr("En contra"), sala.v.negativos, Theme.live],
                                  [qsTr("Abstenciones"), sala.v.abstenciones, Theme.amber] ] : []
                delegate: Text { required property var modelData; text: modelData[0] + " " + modelData[1]; color: modelData[2]
                                 font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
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
        FormasDeSala { Layout.fillWidth: true; visible: sala.acomodando && sala.enPlano; onFallo: e => sala.fallo = e }
        Text { visible: sala.acomodando && sala.fallo !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: sala.fallo
               color: Theme.live; font { family: Theme.font; pixelSize: 14 } }
        PlanoDeSala {
            id: plano
            visible: sala.enPlano && (!sala.v || sala.nominal)
            // Escondido también se mide: de cómo entra depende qué se muestra la primera vez.
            Layout.fillWidth: true; Layout.fillHeight: visible
            Layout.preferredHeight: visible ? -1 : 0; Layout.maximumHeight: visible ? Number.POSITIVE_INFINITY : 0
            gente: sala.todos
            votando: sala.nominal
            cual: sala.cual
            saliendo: sala.saliendo
            moviendo: sala.acomodando
            opcion: sala.opcion
            onTocada: i => sala.tocar(i)
            onFallo: e => sala.fallo = e
        }
        Flickable {
            id: hoja
            visible: !sala.enPlano && (!sala.v || sala.nominal)
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentHeight: bancas.height
            ScrollBar.vertical: ScrollBar {}
            readonly property real aire: 10
            // Que se vean todas las bancas a la vez: si no entran, más columnas, hasta donde se lee el nombre.
            readonly property int columnas: {
                const alto = sala.altoTarjeta, con = ancho => Math.max(1, Math.floor((width + aire) / (ancho + aire)))
                let n = con(190)
                while (n < con(150) && Math.ceil(sala.todos.length / n) * (alto + aire) - aire > height) ++n
                return n
            }
            onHeightChanged: Qt.callLater(mostrar, sala.cual)
            function mostrar(i) {
                if (!sala.nominal) return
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
                        height: sala.altoTarjeta
                        radius: Theme.redondeo(12)
                        color: modelData.presente ? Theme.velo(0.05) : "transparent"
                        border { width: toca ? 3 : elegida ? 2 : 1
                                 color: toca ? Theme.destacado : elegida ? elegida.c : modelData.presente && !sala.nominal ? Theme.ok : Theme.glassBorder }
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.nombre + ", " + (modelData.presente ? qsTr("presente") : qsTr("ausente"))
                        activeFocusOnTab: !sala.nominal
                        function alternar() {
                            sala.tocar(index)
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
                                text: sala.saliendo === banca.index ? qsTr("¿Se retira? Tocá otra vez") : !banca.modelData.presente ? qsTr("Ausente") : banca.modelData.por === "conexion" ? qsTr("Conectado") + (banca.modelData.bloque ? " · " + banca.modelData.bloque : "")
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
                                        Text { anchors.centerIn: parent; text: boton.modelData.corto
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

        // En el plano, la banca elegida vota acá abajo: los botones de una sola, grandes.
        RowLayout {
            Layout.fillWidth: true
            visible: sala.nominal && sala.enPlano && !!sala.todos[sala.cual]
            spacing: 8
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                   text: sala.todos[sala.cual] ? sala.todos[sala.cual].banca + ". " + sala.todos[sala.cual].nombre : ""
                   color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
            Repeater {
                model: sala.opciones
                delegate: GlassButton {
                    required property var modelData
                    readonly property bool puesta: !!sala.todos[sala.cual] && sala.todos[sala.cual].voto === modelData.v
                    implicitHeight: 44; text: modelData.t; active: puesta; activeColor: modelData.c
                    onClicked: { sala.votar(sala.cual, puesta ? "" : modelData.v); sala.forceActiveFocus() }
                }
            }
        }
        // --- Lo que se puede hacer -----------------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            visible: !!sala.v
            spacing: 10
            Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: sala.nominal && !sala.v.empate && !sala.angosta; text: qsTr("Con el teclado: 1 sí, 2 no, 3 se abstiene, 4 no vota.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            Item { visible: !sala.angosta && (!sala.nominal || (!!sala.v && sala.v.empate)); Layout.fillWidth: true }
            // En una ventana angosta no entran en un renglón: siguen en el de abajo.
            Flow {
                Layout.fillWidth: sala.angosta
                Layout.preferredWidth: sala.angosta ? -1 : Math.min(juntos, parent.width - 10)
                readonly property real juntos: Array.from(children).filter(b => b.visible && b.width > 0).reduce((n, b) => n + b.width + spacing, 1 - spacing)
                spacing: 8
                Repeater {
                    model: sala.v && sala.v.empate ? [ { v: "afirmativo", t: qsTr("Desempata a favor") }, { v: "negativo", t: qsTr("Desempata en contra") } ] : []
                    delegate: GlassButton {
                        required property var modelData
                        implicitHeight: 44; text: modelData.t; active: true; activeColor: Theme.destacado
                        onClicked: if (!sala.v.hay_quorum) sala.sinNumero(modelData.v)
                                   else ApplicationWindow.window.confirm({ title: qsTr("¿Así votó la presidencia?"), text: qsTr("Con ese voto se proclama el resultado y va al acta."),
                                                                      accept: modelData.t, reject: qsTr("Volver"), peligro: false, action: () => sala.sesion.proclamarUi(modelData.v) })
                    }
                }
                // Votó y se le cortó la conexión: la presidencia decide si su voto cuenta. Va al acta.
                GlassButton { readonly property var d: sala.v && sala.v.desconectados ? sala.v.desconectados : []
                              visible: d.length > 0; implicitHeight: 44; active: true; activeColor: Theme.destacado
                              text: d.length === 1 ? qsTr("Cuenta el voto de %1").arg(d[0].nombre) : qsTr("Cuentan los %1 votos").arg(d.length)
                              onClicked: sala.sesion.votoDesconectadoUi(d.length === 1 ? d[0].id : "", true) }
                GlassButton { readonly property var d: sala.v && sala.v.desconectados ? sala.v.desconectados : []
                              visible: d.length > 0; implicitHeight: 44
                              text: d.length === 1 ? qsTr("%1 queda ausente").arg(d[0].nombre) : qsTr("Quedan ausentes")
                              onClicked: sala.sesion.votoDesconectadoUi(d.length === 1 ? d[0].id : "", false) }
                GlassButton { visible: sala.v && sala.v.listo && !sala.v.empate && !sala.v.hay_quorum; text: qsTr("Proclamar sin quórum…"); onClicked: sala.sinNumero("") }
                VerTablero {}
                ComoTablero {}
                GlassButton { text: qsTr("Dejar sin efecto"); onClicked: motivo.pedir(qsTr("Dejar sin efecto esta votación"), qsTr("Los votos cargados se pierden. El motivo va al acta."), qsTr("Dejar sin efecto"), t => sala.sesion.votacionAnularUi(t)) }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !sala.v && !!sala.ultima
            spacing: 10
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; opacity: width > 90 ? 1 : 0
                   text: sala.ultima ? sala.resultadoDe(sala.ultima) + " · " + sala.ultima.asunto : ""
                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            VerTablero {}
            ComoTablero {}
            GlassButton { text: qsTr("Resultados (%1)…").arg(sala.oficiales.length); onClicked: resultados.open() }
        }
    }
    property string fallo: ""
    // Votando a 1366 x 768 tienen que entrar tres filas.
    readonly property int altoTarjeta: nominal ? 74 : 66
    // En una ventana baja o angosta el encabezado cede el lugar a las bancas.
    readonly property bool angosta: width < 520
    readonly property bool apretada: angosta || height < 430
    function sinNumero(desempate) {
        motivo.pedir(qsTr("Proclamar sin quórum"), qsTr("Mientras se votaba se perdió el quórum: hay %1 presentes y hacen falta %2. El motivo va al acta.").arg(q.presentes).arg(q.necesarios),
                     qsTr("Proclamar"), t => sesion.proclamarUi(desempate, t))
    }
    PedirMotivo { id: motivo }
    // Todo lo que se votó hoy: cualquiera se puede anular, y repetir con los votos cargados.
    Popup {
        id: resultados
        modal: true
        padding: 20
        width: Math.min(720, Overlay.overlay ? Overlay.overlay.width - 40 : 720)
        height: Math.min(contentItem.implicitHeight + 40, Overlay.overlay ? Overlay.overlay.height - 40 : 600)
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: qsTr("Lo que se votó"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Para corregir un voto, anulá el resultado y votalo de nuevo con los votos cargados: cambiás solo la banca que estaba mal.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            ListView {
                id: hechas
                Layout.fillWidth: true; Layout.fillHeight: true
                implicitHeight: contentHeight
                clip: true; spacing: 8
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                // La última, arriba.
                model: sala.oficiales.length
                delegate: Rectangle {
                    id: hecha
                    required property int index
                    readonly property int cual: sala.oficiales.length - index
                    readonly property var o: sala.oficiales[cual - 1] || ({})
                    width: ListView.view.width; height: texto.implicitHeight + 24
                    radius: Theme.redondeo(12); color: Theme.velo(0.05)
                    RowLayout {
                        id: texto
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
                        spacing: 8
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: hecha.o.asunto || ""
                                   color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: sala.resultadoDe(hecha.o) + (hecha.o.reservada ? " · " + qsTr("En reserva: no se publica") : "")
                                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                        }
                        GlassButton { visible: !hecha.o.anulada; text: qsTr("Anular…")
                                      onClicked: motivo.pedir(qsTr("Anular este resultado"), qsTr("En el acta quedan el resultado y el motivo. En la página y en los rótulos deja de salir."), qsTr("Anular"),
                                                              t => Studio.quorum.anularUi(hecha.cual, t)) }
                        GlassButton { visible: !!hecha.o.anulada && !sala.v && (sala.s.estado === "abierta" || sala.s.estado === "reservada") && !!hecha.o.reservada === (sala.s.estado === "reservada")
                                      active: true; activeColor: Theme.destacado
                                      text: (hecha.o.nominal || []).length > 0 ? qsTr("Votar de nuevo con los votos cargados") : qsTr("Votar de nuevo")
                                      onClicked: if (sala.repetir(hecha.o)) resultados.close() }
                    }
                }
            }
            GlassButton { Layout.alignment: Qt.AlignRight; text: qsTr("Cerrar"); onClicked: resultados.close() }
        }
    }
}
