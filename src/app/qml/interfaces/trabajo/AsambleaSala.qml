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
    property string error: ""
    property bool aMano: false
    property bool anulando: false
    /// La escena que tiene el tablero de la votación (assets/graficos/tablero-votacion): se llena solo.
    readonly property var tablero: Array.from(Studio.rotulador ? Studio.rotulador.fuentes : []).find(f => f.grafico === "tablero-votacion") || null
    readonly property bool tableroSeVe: !!tablero && Studio.currentScene === tablero.escena
    property string volverA: ""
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
    AsambleaComoVotar {
        visible: raiz.conQr
        anchors { right: parent.right; top: parent.top; margins: 26 }
        width: 210
    }
    ColumnLayout {
        visible: raiz.empezo
        anchors { fill: parent; margins: 26; rightMargin: raiz.conQr ? 262 : 26 }
        spacing: 14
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
        AsambleaAvisos { error: raiz.error; avisos: (raiz.p.avisos || []).filter(a => a.que === "sin_quorum") }

        // --- Votando: cuántos faltan. Lo demás no se mira hasta cerrar.
        ColumnLayout {
            visible: raiz.votando
            Layout.fillWidth: true
            spacing: 10
            RowLayout {
                spacing: 12
                Text { text: raiz.urna.votaron || 0; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 84; weight: Font.Bold } }
                Text { text: qsTr("votos de %1").arg(raiz.urna.presentes || 0); color: Theme.textDim; font { family: Theme.font; pixelSize: 20 } }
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
                text: pueden === 0 ? qsTr("Nadie de los que están puede votar todavía.") : (raiz.actual && raiz.actual.secreta ? qsTr("Al abrirla votan %1, en secreto, desde su teléfono.") : qsTr("Al abrirla votan %1 desde su teléfono, con su código.")).arg(pueden)
                color: Theme.textDim; font { family: Theme.font; pixelSize: 16 }
            }
            AsambleaCampo { Layout.maximumWidth: 700; nombre: qsTr("Lo que se dijo, para el acta"); valor: raiz.actual ? raiz.actual.notas || "" : ""; onGuardado: (t) => raiz.hacer("asunto", { id: raiz.actual.id, notas: t }) }
            GlassButton { visible: !!raiz.actual && raiz.actual.tipo === "propuesta"; implicitHeight: 40; active: raiz.aMano; text: qsTr("Se votó a mano alzada"); onClicked: raiz.aMano = !raiz.aMano }
            RowLayout {
                visible: raiz.aMano && !!raiz.actual && raiz.actual.tipo === "propuesta"
                spacing: 10
                AsambleaCampo { id: si; nombre: qsTr("A favor"); Layout.preferredWidth: 100; Layout.fillWidth: false; onGuardado: (t) => valor = t }
                AsambleaCampo { id: no; nombre: qsTr("En contra"); Layout.preferredWidth: 100; Layout.fillWidth: false; onGuardado: (t) => valor = t }
                AsambleaCampo { id: abst; nombre: qsTr("Abstenciones"); Layout.preferredWidth: 100; Layout.fillWidth: false; onGuardado: (t) => valor = t }
                GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; text: qsTr("Anotar")
                              onClicked: if (raiz.hacer("asunto", { id: raiz.actual.id, si: parseInt(si.valor) || 0, no: parseInt(no.valor) || 0, abstenciones: parseInt(abst.valor) || 0 })) { raiz.aMano = false; si.valor = no.valor = abst.valor = "" } }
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
                color: !raiz.ultimo ? Theme.text : raiz.ultimo.veredicto === "rechazado" ? Theme.live : raiz.ultimo.veredicto === "empate" ? Theme.amber : Theme.ok
                font { family: Theme.letraTitulo; pixelSize: 52; weight: Font.Bold }
            }
            Repeater {
                model: raiz.ultimo && raiz.ultimo.votacion ? raiz.ultimo.votacion.resultado : raiz.ultimo && raiz.ultimo.votos ? [ { opcion: qsTr("A favor"), votos: raiz.ultimo.votos.si }, { opcion: qsTr("En contra"), votos: raiz.ultimo.votos.no }, { opcion: qsTr("Abstenciones"), votos: raiz.ultimo.votos.abstenciones } ] : []
                delegate: ColumnLayout {
                    id: op
                    required property var modelData
                    required property int index
                    readonly property bool pesa: !!raiz.ultimo.votacion && raiz.ultimo.votacion.ponderada === true && !raiz.ultimo.votacion.pesoReservado
                    readonly property real cuanto: pesa ? modelData.peso || 0 : modelData.votos
                    readonly property real de: pesa ? raiz.ultimo.votacion.presentesPeso : raiz.ultimo.votacion ? raiz.ultimo.votacion.presentes : raiz.ultimo.votos.si + raiz.ultimo.votos.no + raiz.ultimo.votos.abstenciones
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: op.modelData.opcion; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.DemiBold } }
                        Text { text: op.modelData.votos + (op.pesa ? "  ·  " + Number(op.modelData.peso || 0).toLocaleString(Qt.locale(), "f", 2) + " %" : "")
                               color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
                    }
                    Rectangle { Layout.fillWidth: true; implicitHeight: 14; radius: Theme.redondeo(7); color: Theme.velo(0.1)
                        Rectangle { width: parent.width * Math.min(1, op.cuanto / Math.max(1e-6, op.de)); height: 14; radius: Theme.redondeo(7); color: op.index === 0 ? Theme.destacado : Theme.textDim } }
                }
            }
            Text { visible: !!raiz.ultimo && !!raiz.ultimo.votacion && raiz.ultimo.votacion.pesoReservado === true; Layout.fillWidth: true; wrapMode: Text.WordWrap
                   text: qsTr("Se decidió por coeficiente. No se muestra cuánto sumó cada opción porque, con tan pocos votos, se sabría quién votó.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
            Text { visible: !!raiz.ultimo && !!raiz.ultimo.votacion; Layout.fillWidth: true; wrapMode: Text.WordWrap
                   text: raiz.ultimo && raiz.ultimo.votacion ? qsTr("Votaron %1 de %2. Se cerró a las %3 y ya está en el acta.").arg(raiz.ultimo.votacion.votaron).arg(raiz.ultimo.votacion.presentes).arg(raiz.ultimo.votacion.cerro) : ""
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
            RowLayout {
                visible: !!raiz.ultimo && raiz.ultimo.veredicto === "empate" && raiz.ultimo.tipo === "propuesta"
                spacing: 8
                Text { text: qsTr("Si preside alguien con voto de desempate:"); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                GlassButton { implicitHeight: 40; text: qsTr("Se aprueba"); onClicked: raiz.hacer("desempatar", { id: raiz.ultimo.id, aFavor: true }) }
                GlassButton { implicitHeight: 40; text: qsTr("Se rechaza"); onClicked: raiz.hacer("desempatar", { id: raiz.ultimo.id, aFavor: false }) }
            }
            GlassButton { visible: !!raiz.ultimo && !!raiz.ultimo.votacion && !raiz.p.cerrada; implicitHeight: 38; active: raiz.anulando; text: qsTr("Anular esta votación"); onClicked: raiz.anulando = !raiz.anulando }
            RowLayout {
                visible: raiz.anulando && !!raiz.ultimo
                Layout.fillWidth: true
                spacing: 8
                AsambleaCampo { id: motivo; Layout.maximumWidth: 520; nombre: qsTr("¿Por qué se anula? Va al acta."); onGuardado: (t) => valor = t }
                GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; activeColor: Theme.live; text: qsTr("Anular"); onClicked: if (raiz.hacer("anular", { id: raiz.ultimo.id, motivo: motivo.valor })) { raiz.anulando = false; motivo.valor = "" } }
            }
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            visible: !!raiz.tablero && (raiz.votando || !!raiz.ultimo) && (!raiz.tableroSeVe || raiz.volverA !== "")
            Layout.fillWidth: true
            spacing: 12
            GlassButton { implicitHeight: 42; active: raiz.tableroSeVe; text: raiz.tableroSeVe ? qsTr("Volver a la sala") : qsTr("Mostrar el tablero"); onClicked: raiz.mostrarTablero() }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.votando ? qsTr("En lo que se ve sale cuántos votaron, no qué votaron.") : qsTr("En lo que se ve sale el resultado, sin nombres.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        }
    }
}
