// Antes de que entren los alumnos: qué anda y qué falta, en palabras del aula. Cada renglón dice qué
// hacer si algo no está; lo que se mira solo (micrófono, cámara, enlace, disco) no hay que tildarlo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var gente: Array.from(Studio.evento.padronVm.padron).filter(p => !/^[‹<]/.test(p.nombre))
    readonly property real horas: Studio.emision.disco.horas ?? -1
    /// Se habló y se escuchó desde que se abrió esta pantalla: el silencio entre frases no lo apaga.
    property bool seEscucho: false
    readonly property real nivel: Studio.programPeakL
    onNivelChanged: if (nivel > -40) seEscucho = true
    Suscripcion { objetivo: Studio.niveles; activa: raiz.visible && !raiz.seEscucho }

    /// «Ocultar rostros» de lo que se transmite: solo se revisa si está prendido.
    readonly property var caras: (Array.from(Studio.salidas.filasLista || []).find(s => s.porOmision) || {}).cuidado || ({})
    readonly property var ventana: Window.window
    /// «Tema 1» es el lugar que deja la plantilla para escribirlo.
    readonly property bool temasEscritos: {
        const sinEscribir = /[‹›]|^(Tema|Topic) \d+$/
        return ventana.bloques.length > 0 && !ventana.bloques.some(b => sinEscribir.test(b.nombre))
    }
    readonly property var camaras: Array.from(Studio.inputs.videoInputs || []).filter(c => c.kind === "hardware")
    readonly property bool conProyector: proyectores.count > 1
    Instantiator { id: proyectores; model: Studio.pantallasConectadas ? Studio.pantallasConectadas.presentes : null
                   delegate: QtObject { required property string titulo; required property bool principal } }
    readonly property bool proyectorListo: { for (let i = 0; i < proyectores.count; ++i) { const p = proyectores.objectAt(i); if (p && !p.principal && p.titulo !== "") return true } return false }
    /// {bien, opcional, que, como, boton, hace}: `como` es lo que se lee cuando todavía no está. Lo opcional que no
    /// se usa no cuenta como falta.
    readonly property var puntos: [
        { bien: seEscucho, que: qsTr("Te escuchamos"),
          como: qsTr("Hablá como si dieras clase. Si no cambia, fijate que el micrófono esté enchufado y sin silenciar en «Sonido».") },
        { bien: camaras.some(c => c.receiving) && Studio.sinSenal.length === 0, que: qsTr("La cámara tiene imagen"),
          como: camaras.length === 0 ? qsTr("No hay ninguna cámara. Enchufala y elegila en «La cámara y el proyector».")
              : Studio.sinSenal.length > 0 ? qsTr("Sin imagen: %1. Desenchufala y volvé a enchufarla.").arg(Studio.sinSenal.join(", "))
              : qsTr("Todavía no llega imagen. Fijate que otro programa, como Meet, no la esté usando.") },
        { bien: !ventana.grabarAlEmpezar || ventana.seGraba, opcional: !ventana.grabarAlEmpezar, que: qsTr("Las familias saben que la clase se graba"),
          como: qsTr("Sin eso, «Empezar la clase» no graba. Confirmalo si ya lo saben, o apagá «Grabar sola» abajo."),
          boton: ventana.seGraba ? "" : qsTr("Lo saben"), hace: () => ventana.enLaClase("permiso_grabar", { si: true }) },
        { bien: horas < 0 || horas >= 2, que: qsTr("Hay lugar para grabar"),
          como: qsTr("Queda lugar para %n minuto. Borrá clases viejas en «Preparar».", "", Math.max(0, Math.round(horas * 60))) },
        { bien: temasEscritos, opcional: true, que: qsTr("Los temas están escritos"),
          como: qsTr("Escribilos en «Preparar»: salen en la página y separan el video.") }
    ].concat([
        { bien: ventana.enlaceCurso !== "" && ventana.enlaceEntrar !== "", opcional: !ventana.internet, que: qsTr("Pueden entrar desde su casa"),
          como: ventana.internet ? qsTr("El enlace se está armando. Esperá un momento o revisá internet.") : qsTr("Está apagado. Prendelo si alguien sigue la clase desde su casa."),
          nota: Studio.enlaces && Studio.enlaces.provisorio ? Studio.enlaces.avisoTunel || "" : "",
          boton: ventana.enlaceCurso !== "" && ventana.enlaceEntrar !== "" ? qsTr("Copiar el enlace de la clase") : ventana.internet ? "" : qsTr("Prenderlo"),
          hace: () => ventana.internet ? ventana.copiarEnlaceCurso() : Studio.enlaces.activar("tunel", true) },
        { bien: cupo >= cursoEntero, opcional: !ventana.internet, que: qsTr("Entran %n desde su casa", "", cupo),
          como: qsTr("Para un curso de %1 no alcanza: el que sigue queda esperando.").arg(cursoEntero),
          boton: cupo < cursoEntero ? qsTr("Que entren %1").arg(cursoEntero) : "", hace: () => agrandarCupo(cursoEntero) },
        { bien: gente.length > 0, opcional: true, que: gente.length > 0 ? qsTr("La lista tiene %n alumno", "", gente.length) : qsTr("La lista del curso"),
          como: qsTr("Pegala en «Asistencia». Para la próxima clase de este curso queda guardada.") },
        { bien: proyectorListo, opcional: !conProyector, que: qsTr("El proyector muestra la clase"),
          como: conProyector ? qsTr("Está enchufado y no muestra nada. En «La cámara y el proyector», mandale lo que se ve.")
                             : qsTr("No hay ninguno enchufado. Si vas a usarlo, poné la computadora en «Extender».") }
    ]).concat(materiales.length > 0 ? [{ bien: publicos > 0, opcional: true, que: qsTr("El curso ve %1 de %2 materiales").arg(publicos).arg(materiales.length),
                                        como: qsTr("Nacen «Solo para vos». En «Materiales», prendé el interruptor de lo que va a la página.") }] : [])
      .concat(caras.modo === "tapar" && ventana.conPermiso ? [{ bien: (caras.ahora || {}).estado !== "caido" && (caras.ahora || {}).estado !== "entero", que: qsTr("Las caras salen tapadas en la transmisión"),
          como: qsTr("No se puede mirar la imagen, así que afuera sale todo tapado. Fijate en «Si transmitís».") }] : [])
    readonly property var necesarios: puntos.filter(p => p.bien || !p.opcional)
    readonly property var materiales: Array.from(Studio.documentos.lista)
    readonly property int publicos: materiales.filter(d => d.publico !== false).length
    /// El cupo de la sala: cuántos entran desde su casa a la vez. Un curso entero, o la lista si es más larga.
    readonly property int cupo: Studio.conference ? Studio.conference.maxGuests : 0
    readonly property int cursoEntero: Math.max(30, gente.length)
    /// Cambia en caliente, sin cortar a nadie (ajuste guests.count).
    function agrandarCupo(n) { Studio.settings.setValue("guests.count", n); const e = Studio.settings.apply(); if (e) Studio.notify(e, "error") }
    dato: qsTr("%1 de %2").arg(necesarios.filter(p => p.bien).length).arg(necesarios.length)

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
                    Accessible.name: p.que + ". " + (p.bien ? qsTr("Listo") : p.opcional ? qsTr("Si lo usás.") + " " + p.como : p.como)
                    RowLayout {
                        id: cuerpo
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 10 }
                        spacing: 10
                        Text { text: fila.p.bien ? "✓" : fila.p.opcional ? "–" : "!"; color: fila.p.bien ? Theme.ok : fila.p.opcional ? Theme.textDim : Theme.amber; font { family: Theme.font; pixelSize: 18; weight: Font.Bold }
                               Layout.preferredWidth: 14; horizontalAlignment: Text.AlignHCenter }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: fila.p.que; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                            Text { Layout.fillWidth: true; visible: text !== ""; wrapMode: Text.WordWrap; text: fila.p.bien ? fila.p.nota || "" : fila.p.como; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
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
