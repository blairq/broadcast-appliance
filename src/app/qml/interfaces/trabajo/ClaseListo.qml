// Antes de que entren los alumnos: qué anda y qué falta, en palabras del aula. Cada renglón dice qué
// hacer si algo no está; lo que se mira solo (micrófono, cámara, enlace, disco) no hay que tildarlo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    EnlaceDeInvitacion { id: invitacion }
    readonly property var acceso: Studio.accesoRemoto
    readonly property bool deAfuera: !!acceso && acceso.conexion.estado === "listo"
    readonly property var gente: Array.from(Studio.evento.padronVm.padron).filter(p => !/^[‹<]/.test(p.nombre))
    readonly property real horas: Studio.emision.disco.horas ?? -1
    /// Se habló y se escuchó desde que se abrió esta pantalla: el silencio entre frases no lo apaga.
    property bool seEscucho: false
    readonly property real nivel: Studio.programPeakL
    onNivelChanged: if (nivel > -40) seEscucho = true
    Suscripcion { objetivo: raiz.acceso; activa: raiz.visible }
    Suscripcion { objetivo: Studio.niveles; activa: raiz.visible && !raiz.seEscucho }

    /// «Ocultar rostros» de lo que se transmite: solo se revisa si está prendido.
    readonly property var caras: (Array.from(Studio.salidas.filasLista || []).find(s => s.porOmision) || {}).cuidado || ({})
    /// {bien, que, como, boton, hace}: `como` es lo que se lee cuando todavía no está.
    readonly property var puntos: [
        { bien: seEscucho, que: qsTr("Te escuchamos"),
          como: qsTr("Hablá como si dieras clase. Si no cambia, fijate que el micrófono esté enchufado y sin silenciar en «Sonido».") },
        { bien: Studio.sinSenal.length === 0, que: qsTr("La cámara tiene imagen"),
          como: qsTr("Sin imagen: %1. Desenchufala y volvé a enchufarla.").arg(Studio.sinSenal.join(", ")) },
        { bien: invitacion.enlace !== "" && deAfuera, que: qsTr("Pueden entrar desde su casa"),
          como: invitacion.enlace !== "" ? qsTr("El enlace anda solo adentro de la escuela. Conectalo en «Alumnos a distancia».")
                                     : qsTr("Todavía no hay enlace. Esperá un momento o revisá internet."),
          boton: invitacion.enlace !== "" && deAfuera ? qsTr("Copiar el enlace") : "",
          hace: () => invitacion.copiar(qsTr("Enlace copiado: pegalo en el grupo del curso")) },
        { bien: gente.length > 0, que: gente.length > 0 ? qsTr("La lista tiene %n alumno", "", gente.length) : qsTr("La lista del curso"),
          como: qsTr("Está vacía. Pegala en «Asistencia» y no la escribís nunca más.") },
        { bien: Studio.documentos.lista.length > 0,
          que: Studio.documentos.lista.length > 0 ? qsTr("Hay %n material cargado", "", Studio.documentos.lista.length) : qsTr("Los materiales"),
          como: qsTr("Todavía no hay ninguno. Si tenés un PDF o una presentación, sumalo en «Materiales».") },
        { bien: horas < 0 || horas >= 2, que: qsTr("Hay lugar para grabar"),
          como: qsTr("Queda lugar para %n minuto. Borrá clases viejas en «Preparar».", "", Math.max(0, Math.round(horas * 60))) }
    ].concat(caras.modo === "tapar" ? [{ bien: (caras.ahora || {}).estado === "tapando", que: qsTr("Las caras salen tapadas en la transmisión"),
          como: qsTr("No se puede mirar la imagen, así que afuera sale todo tapado. Fijate en «Si transmitís».") }] : [])
    dato: qsTr("%1 de %2").arg(puntos.filter(p => p.bien).length).arg(puntos.length)

    // En un paso, el título lo pone la ventana y la cuenta va acá.
    Text { visible: raiz.titulo === "" && raiz.dato !== ""; text: raiz.dato; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 200
        clip: true
        contentHeight: lista.height
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: lista
            width: parent.width
            spacing: 6
            Repeater {
                model: raiz.puntos.length
                delegate: Rectangle {
                    id: fila
                    required property int index
                    readonly property var p: raiz.puntos[index]
                    width: lista.width
                    height: cuerpo.implicitHeight + 18
                    radius: Theme.redondeo(12)
                    color: Theme.velo(0.05)
                    Accessible.role: Accessible.StaticText
                    Accessible.name: p.que + ". " + (p.bien ? qsTr("Listo") : p.como)
                    RowLayout {
                        id: cuerpo
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 10 }
                        spacing: 10
                        Text { text: fila.p.bien ? "✓" : "!"; color: fila.p.bien ? Theme.ok : Theme.amber; font { family: Theme.font; pixelSize: 18; weight: Font.Bold }
                               Layout.preferredWidth: 14; horizontalAlignment: Text.AlignHCenter }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: fila.p.que; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                            Text { Layout.fillWidth: true; visible: !fila.p.bien; wrapMode: Text.WordWrap; text: fila.p.como; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                        }
                        GlassButton { compact: true; visible: !!fila.p.boton; text: fila.p.boton || ""; onClicked: fila.p.hace() }
                    }
                }
            }
        }
    }
    // La dirección cambia al reconectar: se dice acá, antes de mandarla al grupo.
    AvisoEnlace { visible: provisorio }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            checked: raiz.Window.window ? raiz.Window.window.grabarAlEmpezar : true
            onToggled: (si) => raiz.Window.window.elegirGrabarAlEmpezar(si)
            Accessible.role: Accessible.CheckBox
            Accessible.name: qsTr("Grabar sola al empezar la clase")
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Grabar sola al empezar la clase. Queda en esta computadora.")
               color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
    }
}
