// La sala vista desde arriba: cada banca donde está, con la presidencia abajo y al centro. Sin votación,
// un toque dice quién está; votando, muestra cómo votó cada uno. Con `moviendo`, las bancas se arrastran
// y quedan así para siempre (asamblea/Cuerpo::setRecinto). Quién toca y qué hace lo decide SalaDeSesiones.
import QtQuick
import QtQuick.Controls
import BA
import "../../controls"

Item {
    id: plano
    /// Los integrantes de la sesión: [{id, nombre, banca, bloque, presente, por, voto}].
    property var gente: []
    property bool votando: false
    property int cual: -1
    property int saliendo: -1
    property bool moviendo: false
    property var opcion: v => null
    signal tocada(int i)
    signal fallo(string error)
    readonly property var r: Studio.cuerpo.recinto
    readonly property var lugares: (r.bancas || []).filter(b => b.px !== undefined)
    readonly property string presidencia: r.presidencia ? r.presidencia.banca : ""
    /// ¿Se puede dibujar? Todas las bancas con su lugar.
    readonly property bool completo: lugares.length > 0 && gente.every(g => g.banca === presidencia || lugares.some(l => l.banca === g.banca))
    readonly property real ancho: 2 * Math.max(1.2, ...lugares.map(l => Math.abs(l.px))) + 1.1
    readonly property real alto: Math.max(1, ...lugares.map(l => -l.py)) + 1.5
    // Mientras se arrastra no cambia la escala: la banca se queda bajo el dedo.
    // A lo ancho se estira hasta donde haya lugar, para que entren los apellidos.
    property real u: 60
    property real ux: 60
    readonly property real cabeAncho: Math.max(20, Math.min(150, width / ancho, cabe * 1.7))
    readonly property real cabe: Math.max(20, Math.min(118, width / ancho, height / alto))
    property bool arrastrando: false
    function medir() { if (!arrastrando) { u = cabe; ux = cabeAncho } }
    onCabeChanged: medir()
    onCabeAnchoChanged: medir()
    onArrastrandoChanged: medir()
    Component.onCompleted: medir()
    readonly property real cx: width / 2
    readonly property real cy: (height + alto * u) / 2 - u * 0.75

    component Banca: Rectangle {
        id: banca
        property string numero: ""
        readonly property int indice: plano.gente.findIndex(g => g.banca === numero)
        readonly property var g: plano.gente[indice] || null
        readonly property var elegida: g && plano.votando ? plano.opcion(g.voto) : null
        readonly property bool toca: plano.votando && plano.cual === indice && !!g && g.presente
        readonly property bool seVa: !!g && plano.saliendo === indice
        width: plano.ux * 0.93; height: plano.u * 0.82
        radius: Theme.redondeo(10)
        opacity: g && (g.presente || plano.moviendo) ? 1 : 0.55
        color: seVa ? Theme.amber : elegida ? elegida.c : g && g.presente ? Theme.panel : "transparent"
        border { width: toca || activeFocus ? 3 : g && g.presente && !plano.votando ? 2 : 1
                 color: toca || activeFocus ? Theme.destacado : elegida ? elegida.c : g && g.presente && !plano.votando ? Theme.ok : Theme.glassBorder }
        readonly property color tinta: seVa ? Theme.sobre(Theme.amber) : elegida ? Theme.sobre(elegida.c) : Theme.text
        activeFocusOnTab: !plano.votando && !!g
        Accessible.role: Accessible.Button
        Accessible.name: !g ? qsTr("Banca %1, vacía").arg(numero) : g.nombre + ", " + (elegida ? elegida.t : g.presente ? qsTr("presente") : qsTr("ausente"))
        Accessible.onPressAction: if (g) plano.tocada(indice)
        Keys.onSpacePressed: if (g) plano.tocada(indice)
        Keys.onReturnPressed: if (g) plano.tocada(indice)
        Column {
            anchors { left: parent.left; right: parent.right; margins: 4; verticalCenter: parent.verticalCenter }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; textFormat: Text.PlainText
                   text: banca.seVa ? qsTr("¿Se va?") : banca.numero + (banca.elegida ? "  " + banca.elegida.corto : "")
                   color: banca.tinta; font { family: Theme.letraTitulo; pixelSize: Math.max(12, Math.min(20, plano.u * 0.25)); weight: Font.Bold } }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; textFormat: Text.PlainText
                   visible: plano.u >= 40 && plano.ux >= 48
                   text: banca.g ? banca.g.nombre.trim().split(" ").pop() : ""
                   color: banca.tinta; font { family: Theme.font; pixelSize: Math.max(12, Math.min(15, plano.u * 0.17)); weight: Font.DemiBold } }
        }
        MouseArea { id: zona; anchors.fill: parent; enabled: !plano.moviendo && !!banca.g; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: plano.tocada(banca.indice) }
        ToolTip.visible: zona.containsMouse && !!banca.g; ToolTip.delay: 400
        ToolTip.text: banca.g ? banca.g.nombre + (banca.g.bloque ? " · " + banca.g.bloque : "") : ""
    }
    Rectangle {
        visible: plano.presidencia === ""
        width: plano.ux * 2; height: Math.max(20, plano.u * 0.34); radius: Theme.redondeo(8)
        x: plano.cx - width / 2; y: plano.cy - height / 2
        color: Theme.velo(0.07)
        Text { anchors.centerIn: parent; text: qsTr("Presidencia"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
    }
    Banca { visible: plano.presidencia !== ""; numero: plano.presidencia; x: plano.cx - width / 2; y: plano.cy - height / 2 }
    Repeater {
        model: plano.lugares.length
        delegate: Banca {
            id: enSala
            required property int index
            readonly property var l: plano.lugares[index] || ({ banca: "", px: 0, py: 0 })
            numero: l.banca
            readonly property point corrido: arrastre.active ? arrastre.activeTranslation : Qt.point(0, 0)
            x: plano.cx + l.px * plano.ux - width / 2 + corrido.x
            y: plano.cy + l.py * plano.u - height / 2 + corrido.y
            z: arrastre.active ? 2 : 1
            HoverHandler { enabled: plano.moviendo; cursorShape: arrastre.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
            DragHandler {
                id: arrastre
                target: null
                enabled: plano.moviendo
                property point fue: Qt.point(0, 0)
                onActiveTranslationChanged: if (active) fue = activeTranslation
                onActiveChanged: {
                    plano.arrastrando = active
                    if (active) return
                    // Al soltarla se acomoda a un cuarto de banca, sin pasar detrás de la presidencia.
                    const q = v => Math.round(v * 4) / 4
                    plano.fallo(Studio.cuerpo.editarRecinto({ posicion: { banca: enSala.l.banca, x: q(enSala.l.px + fue.x / plano.ux), y: Math.min(0, q(enSala.l.py + fue.y / plano.u)) } }))
                }
            }
        }
    }
}
