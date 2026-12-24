// El centro de la asamblea: antes de empezar, la puerta; después, el asunto que se trata, su votación y
// cómo salió. Se maneja con el botón principal; acá, lo que hace falta mirar.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Item {
    id: raiz
    readonly property var v: Studio.oficio.vista || ({})
    readonly property var p: v.privado || ({})
    readonly property var asuntos: p.asuntos || []
    readonly property var urna: Studio.publico.votacion || ({})
    readonly property bool votando: urna.abierta === true && urna.modo === "formal"
    /// El que se trata; si no hay, el último que se votó.
    readonly property var actual: asuntos.find(a => a.estado === "actual") || (votando ? asuntos.find(a => urna.regla && a.id === urna.regla.asunto) : null) || null
    readonly property var ultimo: { const x = asuntos.filter(a => a.estado === "votado"); return x.length > 0 ? x.reduce((m, a) => (a.votadoMs || 0) >= (m.votadoMs || 0) ? a : m) : null }
    readonly property var a: actual || ultimo
    readonly property bool empezo: !!p.constituida
    readonly property bool eleccion: !!raiz.a && raiz.a.tipo === "eleccion"
    property string error: ""
    property bool aMano: false
    property bool anulando: false
    /// La escena que tiene el tablero de la votación (assets/graficos/tablero-votacion): se llena solo.
    readonly property var tablero: Array.from(Studio.rotulador ? Studio.rotulador.fuentes : []).find(f => f.grafico === "tablero-votacion") || null
    readonly property bool tableroSeVe: !!tablero && Studio.currentScene === tablero.escena
    property string volverA: ""
    /// El empate que se está por resolver: {id, aFavor} o {id, elegido}. Se confirma con el porqué.
    property var desempate: null
    readonly property bool pondera: (p.urna || {}).ponderada === true
    readonly property bool puedeAnular: !!ultimo && !!ultimo.votacion && !p.cerrada
    function num(x) { return Number(x || 0).toLocaleString(Qt.locale(), "f", 2) }
    function entero(t) { return parseInt(t) || 0 }
    function conComa(t) { return Number(String(t || "").trim().replace(",", ".")) || 0 }
    /// En un desempate mal anotado, el que sigue de los que empataron.
    readonly property string otro: { const e = Array.from(ultimo ? ultimo.empatados || [] : []); return e.length === 0 ? "" : e[(e.indexOf(ultimo.elegido) + 1) % e.length] }
    onActualChanged: aMano = false
    onUltimoChanged: { anulando = false; desempate = null }
    function mostrarTablero() {
        if (tableroSeVe) { if (volverA !== "") Studio.escenas.takeScene(volverA); return }
        volverA = Studio.currentScene
        Studio.escenas.takeScene(tablero.escena)
    }
    function hacer(que, datos) { error = Studio.oficio.hacer(que, datos); return error === "" }
    Suscripcion { objetivo: Studio.publico; activa: raiz.visible }

    Rectangle { anchors.fill: parent; radius: Theme.redondeo(18); color: raiz.empezo ? Theme.panel : "transparent"; border { width: raiz.empezo ? 1 : 0; color: Theme.glassBorder } }
    AsambleaPuerta { anchors.fill: parent; visible: !raiz.empezo }

    /// Mientras se trata algo que se vota, al lado queda cómo entrar a votar.
    readonly property bool conQr: empezo && !p.cerrada && width > 620 && (votando || (!!actual && actual.tipo !== "informe" && !aMano))
    // Sin internet suman un aviso y un botón: en una ventana baja no entra todo, y se desliza en vez de
    // quedar cortado abajo («Mostrar en un televisor» era el que no se veía).
    Flickable {
        id: comoVotar
        visible: raiz.conQr
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 26 }
        width: 210
        clip: true
        contentWidth: width; contentHeight: votar.implicitHeight
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: comoVotar.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        AsambleaComoVotar { id: votar; width: comoVotar.width - (comoVotar.interactive ? 12 : 0) }
    }
    Flickable { // casi siempre entra; con un pedido del asistente o muchas opciones, se desliza
        id: hoja
        visible: raiz.empezo
        anchors { fill: parent; margins: 26; rightMargin: raiz.conQr ? 262 : 26 }
        clip: true
        contentHeight: todo.height
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: hoja.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: todo
            width: hoja.width - (hoja.interactive ? 14 : 0)
            height: Math.max(hoja.height, implicitHeight)
            spacing: 14
            AsambleaPedido {}
            Text {
                Layout.fillWidth: true
                text: !!raiz.p.cerrada ? qsTr("Terminó a las %1").arg(raiz.p.cerrada.hora) : raiz.votando ? qsTr("Se está votando")
                      : raiz.actual ? qsTr("Se está tratando") : raiz.ultimo ? qsTr("Lo último que se votó") : qsTr("La asamblea está constituida")
                color: raiz.votando ? Theme.live : Theme.textDim; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 4; elide: Text.ElideRight; textFormat: Text.PlainText
                text: raiz.a ? raiz.a.titulo : qsTr("Elegí el primer asunto a la izquierda.")
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 34; weight: Font.Bold }
            }
            AsambleaAvisos { error: raiz.error; avisos: (raiz.p.avisos || []).filter(a => ["sin_quorum", "cortados", "huella", "resultado", "poderes", "no_entro", "ilegible"].includes(a.que)) }
            Flow { // una votación que cerró la urna y no entró al acta: se vuelve a intentar, o se deja afuera y queda dicho
                visible: (raiz.p.avisos || []).some(a => a.que === "no_entro")
                Layout.fillWidth: true
                spacing: 8
                GlassButton { implicitHeight: 38; text: qsTr("Volver a anotarla"); onClicked: raiz.hacer("reintentar", {}) }
                GlassButton { implicitHeight: 38; text: qsTr("Dejarla afuera"); onClicked: raiz.hacer("reintentar", { descartar: true }) }
            }

            // --- Votando: cuántos faltan. Lo demás no se mira hasta cerrar.
            ColumnLayout {
                visible: raiz.votando
                Layout.fillWidth: true
                spacing: 10
                RowLayout {
                    spacing: 12
                    Text { text: raiz.urna.votaron || 0; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 84; weight: Font.Bold } }
                    Text { text: ((raiz.urna.votaron || 0) === 1 ? qsTr("voto de %1") : qsTr("votos de %1")).arg(raiz.urna.presentes || 0); color: Theme.textDim; font { family: Theme.font; pixelSize: 20 } }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 14; radius: Theme.redondeo(7); color: Theme.velo(0.12)
                    Rectangle { width: parent.width * Math.min(1, (raiz.urna.votaron || 0) / Math.max(1, raiz.urna.presentes || 0)); height: 14; radius: Theme.redondeo(7); color: Theme.destacado
                                Behavior on width { NumberAnimation { duration: 250 } } } }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 5; elide: Text.ElideRight; textFormat: Text.PlainText
                    readonly property var f: Array.from(raiz.urna.faltanVotar || [])
                    text: f.length === 0 ? qsTr("Ya votaron todos.") : qsTr("Faltan: %1").arg(f.join("; "))
                    color: Theme.text; font { family: Theme.font; pixelSize: 16 }
                }
                Text { visible: raiz.urna.secreta === true; Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: qsTr("Es secreta: la cuenta no se ve hasta cerrar, ni acá."); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                GlassButton { visible: (raiz.urna.votaron || 0) === 0 && !!raiz.actual; implicitHeight: 40; text: qsTr("La abrí por error")
                              onClicked: if (raiz.hacer("error_votacion", { id: raiz.actual.id })) Studio.publico.cerrarVotacion() }
            }
            // --- Tratando: todavía no se abrió.
            ColumnLayout {
                visible: !!raiz.actual && !raiz.votando
                Layout.fillWidth: true
                spacing: 12
                Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: raiz.actual ? raiz.actual.texto : ""; color: Theme.text; font { family: Theme.font; pixelSize: 17 } }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    visible: !!raiz.actual && raiz.actual.tipo !== "informe"
                    readonly property int pueden: (raiz.p.urna || {}).presentes || 0
                    text: (raiz.actual && raiz.actual.tipo === "eleccion" && (raiz.actual.candidatos || []).length === 0) ? qsTr("Faltan los candidatos. Se escriben en el paso «Asuntos».") : pueden === 0 ? qsTr("Nadie de los que están puede votar todavía.") : (raiz.actual && raiz.actual.secreta ? qsTr("Al abrirla votan %1, en secreto, desde su teléfono.") : qsTr("Al abrirla votan %1 desde su teléfono, con su código.")).arg(pueden)
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 16 }
                }
                AsambleaCampo { Layout.maximumWidth: 700; nombre: qsTr("Lo que se dijo, para el acta"); valor: raiz.actual ? raiz.actual.notas || "" : ""; onGuardado: (t) => raiz.hacer("asunto", { id: raiz.actual.id, notas: t }) }
                GlassButton { visible: !!raiz.actual && raiz.actual.tipo !== "informe" && (raiz.actual.opciones || []).length > 1; implicitHeight: 40; active: raiz.aMano; text: qsTr("Se contó en la sala, a mano o en papel"); onClicked: raiz.aMano = !raiz.aMano }
                ColumnLayout {
                    id: conteo
                    visible: raiz.aMano && !!raiz.actual
                    Layout.fillWidth: true
                    spacing: 10
                    property var escrito: ({}) ///< por opción: {votos, peso}
                    onVisibleChanged: escrito = ({})
                    function anotar(i, k, t) { escrito = Object.assign({}, escrito, { [i]: Object.assign({}, escrito[i], { [k]: t }) }) }
                    GridLayout {
                        columns: raiz.pondera ? 3 : 2; columnSpacing: 12; rowSpacing: 8
                        Item { implicitWidth: 1; implicitHeight: 1 }
                        Text { text: qsTr("Votos"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                        Text { visible: raiz.pondera; text: qsTr("Suman, por coeficiente"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                        Repeater {
                            model: conteo.visible ? Array.from(raiz.actual.opciones || []).reduce((todas, o, i) => todas.concat(["", "votos"].concat(raiz.pondera ? ["peso"] : []).map(k => ({ i: i, t: o, k: k }))), []) : []
                            delegate: Loader {
                                id: celda
                                required property var modelData
                                sourceComponent: modelData.k === "" ? rotulo : numero
                                Component { id: rotulo; Text { width: 200; elide: Text.ElideRight; textFormat: Text.PlainText; text: celda.modelData.t; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } } }
                                Component { id: numero; AsambleaCampo { width: 130; ejemplo: "0"; Accessible.name: celda.modelData.t; inputMethodHints: celda.modelData.k === "votos" ? Qt.ImhDigitsOnly : Qt.ImhFormattedNumbersOnly
                                                                        onEscribiendo: (t) => conteo.anotar(celda.modelData.i, celda.modelData.k, t) } }
                            }
                        }
                    }
                    RowLayout {
                        spacing: 10
                        AsambleaCampo { id: conto; Layout.preferredWidth: 320; Layout.fillWidth: false; nombre: qsTr("¿Quién contó? Va al acta."); onGuardado: (t) => valor = t }
                        GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; text: qsTr("Anotar")
                                      onClicked: if (raiz.hacer("a_mano", { id: raiz.actual.id, conto: conto.texto, conteo: Array.from(raiz.actual.opciones).map((o, i) => { const x = conteo.escrito[i] || {}; return { votos: raiz.entero(x.votos), peso: raiz.conComa(x.peso) } }) })) raiz.aMano = false }
                    }
                }
            }
            // --- El resultado.
            ColumnLayout {
                visible: !raiz.actual && !raiz.votando && !!raiz.ultimo
                Layout.fillWidth: true
                spacing: 12
                readonly property var u: raiz.ultimo || ({})
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                    text: raiz.ultimo ? raiz.ultimo.resultado : ""
                    color: !raiz.ultimo ? Theme.text : raiz.ultimo.veredicto === "rechazado" ? Theme.live : raiz.ultimo.veredicto === "empate" || raiz.ultimo.veredicto === "abstenciones" ? Theme.amber : Theme.ok
                    font { family: Theme.letraTitulo; pixelSize: 52; weight: Font.Bold }
                }
                Repeater {
                    model: raiz.ultimo && raiz.ultimo.votacion && !raiz.ultimo.votacion.repartoReservado ? raiz.ultimo.votacion.resultado : []
                    delegate: ColumnLayout {
                        id: op
                        required property var modelData
                        required property int index
                        readonly property var u: raiz.ultimo ? raiz.ultimo.votacion || ({}) : ({})
                        readonly property bool pesa: u.ponderada === true && !u.pesoReservado
                        readonly property real cuanto: pesa ? modelData.peso || 0 : modelData.votos
                        // Sobre la base con que decide su mayoría: la misma del tablero y el acta (Acreditacion.cpp: basePeso).
                        readonly property real de: pesa ? (raiz.ultimo && raiz.ultimo.basePeso ? raiz.ultimo.basePeso.peso : u.podianPeso) : u.presentes
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: op.modelData.opcion; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.DemiBold } }
                            Text { text: op.modelData.votos + (op.pesa ? "  ·  " + raiz.num(op.cuanto * 100 / Math.max(1e-6, op.de)) + " %" : "")
                                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
                        }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 14; radius: Theme.redondeo(7); color: Theme.velo(0.1)
                            Rectangle { width: parent.width * Math.min(1, op.cuanto / Math.max(1e-6, op.de)); height: 14; radius: Theme.redondeo(7); color: op.index === 0 ? Theme.destacado : Theme.textDim } }
                    }
                }
                Text { // sobre qué son los porcentajes, para que nadie los discuta con otra base
                       readonly property var u: raiz.ultimo ? raiz.ultimo.votacion || ({}) : ({})
                       readonly property string sobre: raiz.ultimo && raiz.ultimo.basePeso && u.ponderada === true && !u.pesoReservado && !u.repartoReservado ? raiz.ultimo.basePeso.sobre : ""
                       visible: sobre !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: sobre === "todos" ? qsTr("Los porcentajes son del coeficiente de todos los miembros, deban o no.")
                             : sobre === "miembros" ? qsTr("Los porcentajes son del coeficiente de los miembros que pueden votar.")
                             : qsTr("Los porcentajes son del coeficiente de los presentes o representados.")
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
                Text { visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap
                       readonly property var u: raiz.ultimo ? raiz.ultimo.votacion || ({}) : ({})
                       text: u.repartoReservado ? qsTr("Fue secreta y votaron muy pocos: no se muestra cuántos votos tuvo cada opción, porque se sabría quién votó qué.")
                             : u.pesoReservado ? qsTr("Se decidió por coeficiente. Como es secreta, no se muestra cuánto sumó cada opción: se sabría quién votó qué.") : ""
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
                Text { visible: !!raiz.ultimo && !!raiz.ultimo.votacion; Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: raiz.ultimo && raiz.ultimo.votacion ? qsTr("Votaron %1 de %2. Se cerró a las %3 y ya está en el acta.").arg(raiz.ultimo.votacion.votaron).arg(raiz.ultimo.votacion.presentes).arg(raiz.ultimo.votacion.cerro) : ""
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
                Flow { // el empate: quién lo resuelve lo dice el estatuto. Se puede corregir hasta pasar a otro asunto.
                    visible: !!raiz.ultimo && !raiz.p.cerrada && !raiz.desempate && raiz.ultimo.veredicto === "empate"
                    Layout.fillWidth: true
                    spacing: 8
                    Text { height: 40; verticalAlignment: Text.AlignVCenter; text: qsTr("Si tu estatuto deja que lo decida quien preside:"); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                    Repeater {
                        model: !raiz.ultimo ? [] : raiz.ultimo.tipo === "eleccion" ? Array.from(raiz.ultimo.empatados || []).map(x => ({ t: x, d: { elegido: x } })) : [ { t: qsTr("Se aprueba"), d: { aFavor: true } }, { t: qsTr("Se rechaza"), d: { aFavor: false } } ]
                        delegate: GlassButton { required property var modelData; implicitHeight: 40; text: modelData.t; onClicked: raiz.desempate = modelData }
                    }
                }
                RowLayout {
                    visible: !!raiz.desempate
                    Layout.fillWidth: true
                    spacing: 8
                    AsambleaCampo { id: porque; Layout.maximumWidth: 520; nombre: raiz.desempate ? qsTr("«%1»: ¿quién lo decidió y por qué puede? Va al acta.").arg(raiz.desempate.t) : ""; ejemplo: qsTr("la presidenta, por el artículo 12 del estatuto"); onGuardado: (t) => valor = t }
                    GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; text: qsTr("Confirmar"); onClicked: if (porque.texto.trim() === "") raiz.error = qsTr("Escribí quién lo decidió y por qué puede: va al acta."); else if (raiz.hacer("desempatar", Object.assign({ id: raiz.ultimo.id, como: porque.texto }, raiz.desempate.d))) raiz.desempate = null }
                    GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; text: qsTr("Todavía no"); onClicked: raiz.desempate = null }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    GlassButton { visible: raiz.puedeAnular; implicitHeight: 38; active: raiz.anulando; text: qsTr("Anular esta votación"); onClicked: raiz.anulando = !raiz.anulando }
                    GlassButton { visible: raiz.puedeAnular && raiz.ultimo.desempate !== undefined && !raiz.desempate; implicitHeight: 38; text: qsTr("Corregir el desempate")
                                  onClicked: raiz.desempate = raiz.ultimo.tipo === "eleccion" ? { t: raiz.otro, d: { elegido: raiz.otro } } : raiz.ultimo.veredicto === "aprobado" ? { t: qsTr("Se rechaza"), d: { aFavor: false } } : { t: qsTr("Se aprueba"), d: { aFavor: true } } }
                    GlassButton { visible: !!raiz.p.cerrada && !raiz.p.ensayo; implicitHeight: 38; text: qsTr("La terminé por error")
                                  onClicked: ApplicationWindow.window.confirm({ title: qsTr("La terminé por error"), accept: qsTr("Seguir la asamblea"), reject: qsTr("Dejarla terminada"),
                                      text: qsTr("La asamblea sigue. En el acta queda que se había dado por terminada y a qué hora."), action: () => raiz.hacer("reabrir") }) }
                }
                RowLayout {
                    visible: raiz.anulando && !!raiz.ultimo
                    Layout.fillWidth: true
                    spacing: 8
                    AsambleaCampo { id: motivo; Layout.maximumWidth: 520; nombre: qsTr("¿Por qué se anula? Va al acta."); onGuardado: (t) => valor = t }
                    GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; activeColor: Theme.live; text: qsTr("Anular"); onClicked: if (raiz.hacer("anular", { id: raiz.ultimo.id, motivo: motivo.texto })) { raiz.anulando = false; motivo.valor = "" } }
                }
            }
            Item { Layout.fillHeight: true }
            RowLayout {
                visible: !!raiz.tablero && (raiz.votando || !!raiz.ultimo) && (!raiz.tableroSeVe || raiz.volverA !== "")
                Layout.fillWidth: true
                spacing: 12
                GlassButton { implicitHeight: 42; active: raiz.tableroSeVe; text: raiz.tableroSeVe ? qsTr("Volver a la sala") : qsTr("Mostrar el tablero"); onClicked: raiz.mostrarTablero() }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                       text: raiz.votando ? qsTr("En lo que se ve sale cuántos votaron, no qué votaron.")
                             : !raiz.eleccion ? qsTr("En lo que se ve sale el resultado, sin decir quién votó qué.")
                             : raiz.p.nombresAlAire ? qsTr("En lo que se ve salen los candidatos y quién salió elegido, sin decir quién votó qué. Se ve en la transmisión.")
                             : qsTr("En lo que se ve sale que la elección se hizo, sin nombres. Los nombres están en el resumen para los miembros.")
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            }
            // En una elección, los nombres al aire los elige quien arma la asamblea: la transmisión la ve cualquiera.
            RowLayout {
                visible: !!raiz.tablero && raiz.eleccion && !raiz.votando
                Layout.fillWidth: true
                spacing: 10
                Toggle { checked: !!raiz.p.nombresAlAire; onToggled: (si) => raiz.hacer("nombres_al_aire", { si: si })
                         Accessible.role: Accessible.CheckBox; Accessible.name: nombresAlAire.text }
                Text { id: nombresAlAire; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Mostrar al aire los candidatos y quién salió elegido")
                       color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            }
        }
    }
}
