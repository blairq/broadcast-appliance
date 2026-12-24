// Antes de empezar: qué anda y qué falta para que la mesa y los que están lejos se escuchen y se vean. Se
// mira solo, no hay nada que tildar; cada renglón dice qué hacer si algo no está.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    DatosReunion { id: datos }
    readonly property bool internet: datos.internet
    readonly property var sala: ApplicationWindow.window ? ApplicationWindow.window.laSala : null
    readonly property int adentro: Object.keys(Studio.conference.nombres || {}).length
    readonly property int sinTiempo: datos.temas.filter(t => !(t.minutos > 0)).length
    /// Sin ninguna cámara cargada no hay nada que dé imagen: «sin señal» vacío no alcanza.
    readonly property bool hayCamara: !!Studio.camaras && Array.from(Studio.camaras.camaras || []).length > 0
    readonly property real horas: Studio.emision.disco ? Studio.emision.disco.horas ?? -1 : -1
    /// Se habló y se escuchó desde que se abrió esta pantalla: el silencio entre frases no lo apaga.
    property bool seEscucho: false
    // Solo lo que entra en la sala: la voz de uno que está lejos no dice que el micrófono de la mesa ande.
    readonly property var picos: Studio.mixer ? Studio.mixer.picos || {} : {}
    onPicosChanged: if (Object.keys(picos).some(n => picos[n] > -40 && !/^(Invitado|Guest|Remoto|Remote) /.test(n))) seEscucho = true
    /// Las escenas que tienen algo tapado de una reunión anterior.
    property var tapadas: []
    EnCadaEscena { id: escenas; tipo: "color_source_v3"; prefijos: [qsTr("Tapado"), "Tapado", "Covered"] }
    Timer { id: releyendo; interval: 300; onTriggered: raiz.releer() }
    function releer() {
        const l = escenas.recorrer()
        if (l === null) { releyendo.restart(); return }
        tapadas = Array.from(new Set(l.filter(f => escenas.esMia(f)).map(f => f.escena)))
    }
    Component.onCompleted: releer()
    onVisibleChanged: if (visible) releer()
    Suscripcion { objetivo: Studio.niveles; activa: raiz.visible }

    /// {bien, que, como, boton, hace}: `como` se lee mientras no está.
    readonly property var puntos: [
        { bien: !Studio.aire.transmitiendo, que: Studio.aire.transmitiendo ? qsTr("La reunión se ve en internet") : qsTr("No se transmite: la ven solo los que invitaste"),
          como: qsTr("Si nadie lo decidió, cortala ahora en «Transmitir».") },
        { bien: seEscucho, que: qsTr("La sala se escucha"),
          como: qsTr("Hablá desde la silla más lejana. Si no cambia, elegí el micrófono de la mesa en «Cámaras y fuentes».") },
        { bien: hayCamara && Studio.sinSenal.length === 0, que: hayCamara ? qsTr("La cámara tiene imagen") : qsTr("No hay ninguna cámara"),
          como: !hayCamara ? qsTr("Enchufá la cámara y elegila en «Cámaras y fuentes».")
                           : qsTr("Sin imagen: %1. Desenchufala y volvé a enchufarla.").arg(Studio.sinSenal.join(", ")) },
        { bien: internet && !datos.provisorio, que: qsTr("Pueden entrar desde afuera"),
          como: datos.provisorio ? qsTr("El enlace anda ahora, pero cambia en un rato. Si lo mandaste antes de hoy, mandá el nuevo.")
                                 : qsTr("El enlace anda solo en tu red. Si alguien se conecta desde otro lugar, activá la entrada en «Invitar»."),
          boton: qsTr("Ir a Invitar"), hace: () => { ApplicationWindow.window.paso = 1 } },
        { bien: tapadas.length === 0 || (!!sala && sala.tapadosVistos), que: tapadas.length === 0 ? qsTr("No hay nada tapado en la imagen") : qsTr("Hay partes de la imagen tapadas"),
          como: qsTr("Quedaron de antes en: %1. Fijate en «Mostrar» que sigan donde tienen que estar.").arg(tapadas.join(", ")),
          boton: qsTr("Ya lo miré"), hace: () => { sala.tapadosVistos = true } },
        { bien: adentro > 0, que: adentro > 0 ? qsTr("Ya entró alguien con el enlace") : qsTr("Probar con alguien de afuera"),
          como: qsTr("Abrí el enlace en tu teléfono, sin el wifi, y hablá: es la única forma de saber que se escucha.") },
        { bien: datos.temas.length > 0 && sinTiempo === 0, que: qsTr("Los temas tienen su tiempo"),
          como: datos.temas.length === 0 ? qsTr("Todavía no hay temas. Escribilos en «Preparar», uno por línea.")
                                         : qsTr("Hay temas sin minutos: no se va a saber a qué hora se termina."),
          boton: qsTr("Ir a Preparar"), hace: () => { ApplicationWindow.window.paso = 0 } },
        { bien: horas < 0 || horas >= 2, que: qsTr("Hay lugar para grabar"),
          como: qsTr("Queda lugar para menos de dos horas. Borrá grabaciones viejas.") }
    ]
    dato: qsTr("%1 de %2").arg(puntos.filter(p => p.bien).length).arg(puntos.length)

    Repeater {
        // La cantidad y no la lista: que cambie un renglón no rearma los demás.
        model: raiz.puntos.length
        delegate: Rectangle {
            id: fila
            required property int index
            readonly property var p: raiz.puntos[index]
            Layout.fillWidth: true
            implicitHeight: cuerpo.implicitHeight + 18
            radius: Theme.redondeo(12)
            color: Theme.panel; border { width: 1; color: p.bien ? Theme.glassBorder : Theme.warn }
            Accessible.role: Accessible.StaticText
            Accessible.name: p.que + ". " + (p.bien ? qsTr("Listo") : p.como)
            RowLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 10 }
                spacing: 10
                Text { text: fila.p.bien ? "✓" : "!"; color: fila.p.bien ? Theme.ok : Theme.warn; font { family: Theme.font; pixelSize: 18; weight: Font.Bold }
                       Layout.preferredWidth: 14; horizontalAlignment: Text.AlignHCenter }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: fila.p.que; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; visible: !fila.p.bien; wrapMode: Text.WordWrap; text: fila.p.como; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    GlassButton { Layout.topMargin: 4; compact: true; visible: !fila.p.bien && !!fila.p.boton; text: fila.p.boton || ""; onClicked: fila.p.hace() }
                }
            }
        }
    }
    Item { Layout.fillHeight: true }
}
