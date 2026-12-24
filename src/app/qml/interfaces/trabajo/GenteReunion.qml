// Los que están a distancia: quién espera, quién pidió hablar, lo que escriben y las caras. Con `detalle` (en
// «Invitar» y «Reunión»), uno por renglón, para silenciar al que hace eco o despedir al invitado antes de hablar
// algo reservado. A nadie se le abre el micrófono desde acá: eso lo decide cada uno.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool detalle: false
    DatosReunion { id: datos }
    readonly property var conf: Studio.conference
    readonly property var sala: ApplicationWindow.window ? ApplicationWindow.window.laSala : null
    readonly property var manos: sala ? sala.manos : []
    readonly property int adentro: gente.count
    readonly property int esperan: espera.count
    readonly property string enTablero: (datos.privado.tablero || {}).muestra || "nada"
    property bool chateando: false
    readonly property bool avisa: esperan > 0 && (enTablero === "tareas" || enTablero === "decisiones")
    dato: adentro > 0 ? String(adentro) : ""
    // Sin nadie, le deja el lugar a los temas.
    peso: chateando ? 3 : (adentro > 0 ? 1 : 0.5) + 0.35 * Math.min(3, manos.length + esperan + (avisa ? 1.5 : 0))

    // Mientras lo que se dice queda escrito, se ve: nadie lo deja prendido sin saberlo.
    RowLayout {
        visible: !!raiz.sala && raiz.sala.guardaTexto
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Lo que se dice queda escrito en la carpeta de la reunión.")
               color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
        GlassButton { compact: true; objectName: "gente:dejarDeGuardar"; text: qsTr("Dejar de guardar"); onClicked: raiz.sala.dejarDeGuardarTexto() }
    }

    // El que pidió hablar, arriba de todo y en el orden en que lo pidió: es el que no puede interrumpir.
    Repeater {
        model: raiz.manos
        delegate: Rectangle {
            id: mano
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: manoFila.implicitHeight + 14
            radius: Theme.redondeo(12)
            color: Theme.destacado
            RowLayout {
                id: manoFila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                spacing: 8
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: qsTr("%1 pide la palabra").arg(mano.modelData.nombre)
                       color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                BotonSobre { texto: qsTr("Ya habló"); tinta: Theme.sobre(Theme.destacado); onTocado: raiz.conf.request(mano.modelData.uid, "lower-hand") }
            }
        }
    }
    // Antes de dejar entrar a alguien: qué va a ver apenas entre.
    Rectangle {
        visible: raiz.avisa && !raiz.chateando
        Layout.fillWidth: true
        implicitHeight: ojo.implicitHeight + 16
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: 1; color: Theme.warn }
        RowLayout {
            id: ojo
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
            spacing: 8
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 13 }
                   text: raiz.enTablero === "tareas" ? qsTr("Va a ver en el tablero quién hace qué.") : qsTr("Va a ver en el tablero lo que se decidió.") }
            GlassButton { compact: true; text: qsTr("Cambiar"); Accessible.name: qsTr("Mostrar solo el tema de ahora"); onClicked: datos.hacer("tablero", { muestra: "ahora", sinDeshacer: true }) }
        }
    }
    Repeater {
        id: espera
        model: raiz.conf.waiting
        delegate: RowLayout {
            id: llega
            required property string uid
            required property string name
            Layout.fillWidth: true
            spacing: 6
            Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("%1 espera").arg(llega.name); color: Theme.text; font { family: Theme.font; pixelSize: raiz.detalle ? 15 : 14 } }
            GlassButton { compact: true; active: true; text: qsTr("Admitir"); Accessible.name: qsTr("Admitir a %1").arg(llega.name); onClicked: raiz.conf.admit(llega.uid) }
            GlassButton { visible: raiz.detalle; compact: true; text: qsTr("Rechazar"); Accessible.name: qsTr("Rechazar a %1").arg(llega.name); onClicked: raiz.conf.reject(llega.uid) }
        }
    }

    // --- Lo que escriben -------------------------------------------------------------------------
    Rectangle {
        id: ultimo
        readonly property var u: raiz.sala ? raiz.sala.ultimo : null
        visible: !raiz.chateando && !!u
        Layout.fillWidth: true
        implicitHeight: ultimoFila.implicitHeight + 12
        radius: Theme.redondeo(12)
        color: Theme.panel; border { width: raiz.sala && raiz.sala.sinLeer > 0 ? 2 : 1; color: raiz.sala && raiz.sala.sinLeer > 0 ? Theme.accent : Theme.glassBorder }
        RowLayout {
            id: ultimoFila
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 10; rightMargin: 6 }
            spacing: 6
            Text { Layout.fillWidth: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                   text: ultimo.u ? qsTr("%1: %2").arg(ultimo.u.nombre).arg(ultimo.u.texto) : ""; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { objectName: "gente:contestar"; compact: true; text: qsTr("Contestar"); onClicked: { raiz.chateando = true; chat.contestar() } }
        }
    }
    ChatReunion { id: chat; visible: raiz.chateando; Layout.fillHeight: true }
    RowLayout {
        visible: raiz.chateando || (!ultimo.u && raiz.adentro > 0)
        Layout.fillWidth: true
        GlassButton { compact: true; text: raiz.chateando ? qsTr("Cerrar el chat") : qsTr("Escribirles"); onClicked: raiz.chateando = !raiz.chateando }
    }

    // --- Los que están -----------------------------------------------------------------------------
    Vacio {
        visible: raiz.adentro === 0 && !raiz.chateando
        texto: raiz.detalle ? qsTr("Todavía no entró nadie con el enlace.") : qsTr("Todavía no entró nadie.")
        accion: qsTr("Copiar el enlace")
        onPedido: raiz.sala.copiarEnlace()
    }
    Flickable {
        visible: !raiz.detalle && !raiz.chateando && raiz.adentro > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        opacity: height < 40 ? 0 : 1 // sin lugar, mejor nada que el borde de una cara
        clip: true
        contentHeight: caras.height
        boundsBehavior: Flickable.StopAtBounds
        Flow {
            id: caras
            width: parent.width
            spacing: 8
            Repeater {
                model: raiz.detalle ? null : raiz.conf.lugares
                delegate: Rectangle {
                    id: lugar
                    required property int index
                    required property string nombre
                    required property string pid
                    visible: pid !== ""
                    width: Math.floor((caras.width - 8) / 2)
                    height: Math.round(width * 0.62)
                    radius: Theme.redondeo(12)
                    color: Theme.cajaDeVideo
                    border.color: Theme.glassBorder
                    VideoItem { anchors { fill: parent; margins: 1 } source: "guest:" + (lugar.index + 1); fillMode: VideoItem.Cover; enVista: lugar.visible && raiz.visible }
                    Rectangle {
                        anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                        width: Math.min(quien.implicitWidth + 14, parent.width - 12); height: 22; radius: Theme.redondeo(8)
                        color: Theme.sobreVideo(0.7)
                        Text { id: quien; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12); elide: Text.ElideRight; textFormat: Text.PlainText
                               text: lugar.nombre; color: Theme.textoEnVideo; font { family: Theme.font; pixelSize: 12; weight: Font.DemiBold } }
                    }
                }
            }
        }
    }
    Repeater {
        id: gente
        model: raiz.conf.inside
        delegate: Rectangle {
            id: persona
            required property string uid
            required property string name
            required property bool mic
            required property bool connected
            visible: raiz.detalle && !raiz.chateando
            Layout.fillWidth: true
            implicitHeight: Math.max(48, personaFila.implicitHeight + 14)
            radius: Theme.redondeo(12)
            color: Theme.panel; border { width: 1; color: Theme.glassBorder }
            RowLayout {
                id: personaFila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: persona.name; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: !persona.connected ? qsTr("Se cortó, está volviendo") : persona.mic ? qsTr("Con el micrófono abierto") : qsTr("Con el micrófono cerrado")
                           color: persona.connected ? Theme.textDim : Theme.warn; font { family: Theme.font; pixelSize: 13 } }
                }
                GlassButton { compact: true; visible: persona.mic && persona.connected; text: qsTr("Silenciar"); Accessible.name: qsTr("Silenciar a %1").arg(persona.name)
                              onClicked: raiz.conf.request(persona.uid, "mute-mic") }
                GlassButton { compact: true; text: qsTr("Despedir"); Accessible.name: qsTr("Despedir a %1").arg(persona.name)
                              onClicked: ApplicationWindow.window.confirm({
                                  title: qsTr("¿Despedir a %1?").arg(persona.name), text: qsTr("Sale de la reunión. Si vuelve a tocar el enlace, espera hasta que lo admitas."),
                                  accept: qsTr("Despedir"), reject: qsTr("Cancelar"), action: function() { raiz.conf.kick(persona.uid) } }) }
            }
        }
    }
    Item { visible: !raiz.chateando && (raiz.detalle || raiz.adentro === 0); Layout.fillHeight: true }
}
