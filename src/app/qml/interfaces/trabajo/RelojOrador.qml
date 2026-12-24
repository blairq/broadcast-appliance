// El reloj del orador: una página que se abre en una tableta o un televisor frente al escenario, o en
// la computadora de quien habla a distancia. Cambia sola con la agenda.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var dir: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento : ({})
    readonly property var salas: [...new Set(((Studio.oficio.vista.privado || {}).charlas || []).map(c => c.sala))]
    /// La dirección del reloj. La del evento puede traer la clave de la página privada (#k=…): va al final,
    /// después de la sala, para que el reloj pueda leer la agenda.
    function url(base, sala) {
        const i = base.indexOf("#")
        const sin = i < 0 ? base : base.slice(0, i), clave = i < 0 ? "" : base.slice(i)
        return sin.replace(/\/(evento\/?)?$/, "") + "/evento/_/propio/reloj.html" + (sala ? "?sala=" + encodeURIComponent(sala) : "") + clave
    }
    readonly property bool conClave: String(dir.local || dir.remoto || "").indexOf("#k=") >= 0

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Ponelo frente al escenario, en una tableta o un televisor, y pasáselo a quien habla a distancia. Avisa a los 5 minutos y cuando empiezan las preguntas.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Text {
        visible: !raiz.dir.local && !raiz.dir.remoto
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Todavía no hay dirección: generá la página del evento.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 14 }
    }
    Text {
        visible: raiz.conClave
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("La página del evento es privada: el enlace del reloj lleva su clave, y con él también se abre la página. Dáselo solo a quien habla.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 13 }
    }
    Repeater {
        model: raiz.salas.length > 0 ? raiz.salas : [""]
        delegate: ColumnLayout {
            id: sala
            required property string modelData
            visible: !!raiz.dir.local || !!raiz.dir.remoto
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 6
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: sala.modelData || qsTr("Reloj"); textFormat: Text.PlainText
                   color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                GlassButton { visible: !!raiz.dir.local; compact: true; text: qsTr("QR para la sala")
                              onClicked: Studio.mostrarQr(raiz.url(raiz.dir.local, sala.modelData), qsTr("Reloj del orador"), "", "verde") }
                GlassButton { visible: !!raiz.dir.remoto; compact: true; text: qsTr("Copiar para quien está lejos")
                              onClicked: { Studio.copiar(raiz.url(raiz.dir.remoto, sala.modelData)); Studio.notify(qsTr("Enlace copiado"), "ok") } }
            }
        }
    }
    // El teléfono de quien cuida el tiempo en la sala: empieza y termina las charlas y le escribe al orador.
    readonly property var piden: Studio.controlWeb ? Array.from(Studio.controlWeb.solicitudes).filter(s => s.perfil === "oficio") : []
    Connections {
        target: Studio.control
        ignoreUnknownSignals: true
        function onPaginaEmparejada(r) {
            if (r.pagina !== "moderador" || !raiz.visible) return
            if (r.url) Studio.mostrarQr(r.url, qsTr("La agenda en el teléfono del moderador"), "", "verde")
            else Studio.notify(r.error || qsTr("No se pudo armar el código"), "error")
        }
    }
    // Con varias salas, un teléfono por sala: maneja solo la suya, aunque en la página toque otra (lo hace
    // cumplir la agenda con `acotado`). Con una sola, uno para todo.
    Flow {
        visible: raiz.salas.length > 0
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.salas.length > 1 ? raiz.salas : [null]
            delegate: GlassButton {
                required property var modelData
                text: modelData === null ? qsTr("Teléfono para el moderador") : qsTr("Moderador de «%1»").arg(modelData || qsTr("Sin sala"))
                onClicked: modelData === null
                           ? Studio.control.emparejarPaginaUi("moderador", qsTr("Teléfono del moderador"), false, "oficio")
                           : Studio.control.emparejarPaginaUi("moderador", qsTr("Moderador de «%1»").arg(modelData || qsTr("Sin sala")), false, "oficio",
                                                              { oficio: { datos: { acotado: { sala: modelData } } } })
            }
        }
    }
    SolicitudesPendientes {
        Layout.fillWidth: true
        solicitudes: raiz.piden
        onResolver: (id, aprobar) => Studio.controlWeb.aprobarUi(id, aprobar, "")
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}
