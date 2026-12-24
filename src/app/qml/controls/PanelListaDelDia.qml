// La lista de antes de empezar, para quien viene por primera vez: qué mirar, qué ya comprobó el
// programa y qué hacer si algo falla. Lo que mira una persona se tilda y vale por ese día.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Flickable {
    id: pl
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property string hoy: { const d = new Date(Reloj.ahora); return d.getFullYear() + "-" + (d.getMonth() + 1) + "-" + d.getDate() }
    property var tildes: ({})
    function leer() {
        const t = {}
        for (const id of ["sala", "silencio", "caras", "computadora", "celular"]) t[id] = Studio.uiValor("lista." + id, "") === hoy
        tildes = t
    }
    function tildar(id, si) {
        Studio.uiGuardar("lista." + id, si ? hoy : "")
        tildes = Object.assign({}, tildes, { [id]: si })
    }
    onHoyChanged: leer()
    Component.onCompleted: leer()

    // --- Lo que el programa comprueba solo ------------------------------------------------------
    Suscripcion { objetivo: Studio.niveles; activa: pl.visible }
    /// El día en que se oyó algo por última vez: un canto y después un silencio no es una falla.
    property string seOyo: ""
    readonly property double nivel: Math.max(Studio.programPeakL, Studio.programPeakR)
    onNivelChanged: if (nivel > -45) seOyo = hoy
    readonly property var cancion: Studio.oficio && Studio.oficio.vista ? Studio.oficio.vista.privado || ({}) : ({})
    readonly property var destinos: Studio.cuentas && Studio.cuentas.vivos ? Studio.cuentas.vivos.porSalida["principal"] || [] : []
    readonly property var disco: Studio.emision.disco || ({})

    /// Solo si hay un monitor o un proyector con la letra (PanelPantallaSala).
    readonly property bool conSala: pantallas.deLaGente.length > 0
    PantallasDeSala { id: pantallas }
    /// El vivo que quedó puesto es el de otra fecha.
    readonly property bool vivoViejo: { destinos; vivo.cuando; Reloj.ahora; return vivo.hecho && !vivo.alDia() && destinos.some(d => d.vivo === vivo.idVivo) }
    VivoSemanal { id: vivo }
    onVisibleChanged: if (visible) vivo.leer()
    readonly property var deAntes: Array.from((cancion.avisos || {}).deAntes || [])

    /// {id, titulo, que, falla, mano: se tilda | bien: lo dice el programa, dato, enVivo: recién cuando se
    /// transmite, boton y hace: lo que se puede resolver acá mismo}
    readonly property var puntos: [
        { id: "camaras", titulo: qsTr("Las cámaras se ven"), bien: Studio.sinSenal.length === 0 && cancion.tapado !== true,
          dato: cancion.tapado === true ? qsTr("La imagen quedó tapada de antes") : Studio.sinSenal.length > 0 ? qsTr("Sin imagen: %1").arg(Studio.sinSenal.join(", ")) : "",
          que: qsTr("Tocá cada escena de «Escenas» y mirá que la imagen sea la que dice."),
          falla: qsTr("Fijate que la cámara esté prendida y con el cable puesto en las dos puntas. Si no vuelve, seguí con la otra."),
          boton: cancion.tapado === true ? qsTr("Volver a mostrar") : "", hace: () => Studio.oficio.hacer("tapar", { si: false, sinDeshacer: true }) },
        { id: "sonido", titulo: qsTr("Entra sonido"), bien: seOyo === hoy,
          dato: seOyo === hoy ? "" : qsTr("Todavía no se oyó nada"),
          que: qsTr("Pedile a quien preside que diga una frase en el micrófono, y al coro que cante un pedazo."),
          falla: qsTr("Mirá que el micrófono esté prendido y con pila, y que en «Sonido» su barra se mueva y no esté callado.") },
        { id: "letras", titulo: qsTr("Los cantos y las lecturas están cargados"),
          bien: (cancion.orden || []).length > 0 && ((cancion.avisos || {}).sinLetra || []).length === 0 && deAntes.length === 0,
          dato: (cancion.orden || []).length === 0 ? qsTr("No hay nada cargado para hoy")
                : deAntes.length > 0 ? qsTr("De la vez anterior: %1").arg(deAntes.join(", "))
                : ((cancion.avisos || {}).sinLetra || []).length > 0 ? qsTr("Sin letra: %1").arg(cancion.avisos.sinLetra.join(", ")) : "",
          que: qsTr("Leé los títulos en voz alta con quien dirige la música: que sean esos y en ese orden."),
          falla: qsTr("Se cargan en el paso «Música». Si falta una letra, se puede celebrar igual: el canto pasa sin texto."),
          boton: deAntes.length > 0 ? qsTr("Son las de hoy") : "", hace: () => Studio.oficio.hacer("confirmar", {}) },
        { id: "vivo", titulo: qsTr("El vivo está armado"), bien: destinos.length > 0 && !vivoViejo,
          dato: destinos.length === 0 ? qsTr("No hay dónde transmitir") : vivoViejo ? qsTr("Es el de otra fecha: %1").arg(vivo.tituloVivo)
                : destinos.map(d => d.vivoTitulo || d.nombre).join(", "),
          que: qsTr("Mirá que el título diga la fecha de hoy."),
          falla: qsTr("Se arma en el paso «El vivo». Si no se puede, grabá: después se sube el video.") },
        { id: "disco", titulo: qsTr("Hay lugar para grabar"), bien: disco.horas === undefined || disco.horas < 0 || disco.horas >= 3,
          dato: disco.horas >= 0 ? qsTr("Alcanza para %1 h").arg(Math.floor(disco.horas)) : "",
          que: qsTr("La grabación queda en esta computadora aunque se corte internet."),
          falla: qsTr("Borrá grabaciones viejas que ya estén subidas, o conectá un disco.") },
        { id: "silencio", titulo: qsTr("Sabés cuándo hay silencio"), mano: true,
          que: qsTr("Preguntale a quien preside en qué momentos no tiene que pasar nada, y qué parte no se transmite."),
          falla: qsTr("Si dudás en el medio de la celebración, tocá «Silencio» y no cambies de cámara.") },
        { id: "caras", titulo: qsTr("Sabés a quién no mostrar"), mano: true,
          que: qsTr("Preguntá si hay chicos u otras personas que no quieren salir, y dónde se sientan."),
          falla: qsTr("Ante la duda, dejá la cámara del frente. En «El vivo» también podés tapar las caras de lo que se transmite.") },
        { id: "computadora", titulo: qsTr("La computadora y tu celular no van a sonar"), mano: true,
          que: qsTr("Cerrá el correo y los mensajes. Dejá el celular en silencio y la notebook enchufada."),
          falla: qsTr("Bajá el volumen de los parlantes de la computadora: a la transmisión no le cambia nada.") },
        { id: "celular", titulo: qsTr("Lo viste en un celular"), mano: true, enVivo: true,
          que: qsTr("Cuando ya estés en vivo, abrí el enlace en un celular con auriculares y sin el wifi. Tiene que verse y oírse con unos segundos de atraso."),
          falla: qsTr("Si no se ve, mirá que diga «En vivo» arriba. Si se ve y no se oye, revisá «Sonido».") }
    ].concat(conSala ? [
        { id: "sala", titulo: qsTr("La letra se lee desde el fondo de la sala"), mano: true,
          que: qsTr("Prendé el proyector, pasá una estrofa y andá a leerla al fondo. Después tocá «Volver al principio» en «Música»."),
          falla: qsTr("En «La sala» se elige el proyector, el tamaño y los colores. Si no aparece, revisá el cable y que la computadora esté en «Extender» y no en «Duplicar».") }] : [])
    function estaBien(p) { return p.mano ? tildes[p.id] === true : p.bien === true }
    readonly property int faltan: puntos.filter(p => !estaBien(p) && !(p.enVivo && !Studio.aire.transmitiendo)).length

    ColumnLayout {
        id: hoja
        x: 14; y: 14
        width: pl.width - 28
        spacing: 8
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: pl.faltan === 0 ? Studio.aire.transmitiendo ? qsTr("Está todo.") : qsTr("Está todo. Podés empezar.") : pl.faltan === 1 ? qsTr("Falta una cosa") : qsTr("Faltan %1 cosas").arg(pl.faltan)
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Si es tu primera vez, seguí la lista de arriba abajo. Lo que tiene un círculo lo revisa el programa; lo que tiene un cuadrado lo tildás vos.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        Repeater {
            // La cantidad: los niveles cambian todo el tiempo y no tiene que rearmarse la lista.
            model: pl.puntos.length
            delegate: Rectangle {
                id: punto
                required property int index
                readonly property var p: pl.puntos[index]
                readonly property bool bien: pl.estaBien(p)
                Layout.fillWidth: true
                implicitHeight: cuerpo.implicitHeight + 24
                radius: Theme.redondeo(12)
                color: Theme.velo(bien ? 0.03 : 0.07)
                activeFocusOnTab: p.mano === true
                border { width: activeFocus ? 2 : 0; color: Theme.text }
                Accessible.role: p.mano ? Accessible.CheckBox : Accessible.StaticText
                Accessible.name: p.titulo
                Accessible.checked: bien
                Accessible.onPressAction: tocar()
                Keys.onSpacePressed: tocar()
                function tocar() { if (p.mano) pl.tildar(p.id, !bien) }
                Rectangle {
                    id: marca
                    x: 12; y: 12
                    width: 26; height: 26; radius: punto.p.mano ? 6 : 13
                    color: punto.bien ? Theme.ok : "transparent"
                    border { width: 2; color: punto.bien ? Theme.ok : punto.p.mano ? Theme.textDim : Theme.warn }
                    Text { anchors.centerIn: parent; text: punto.bien ? "✓" : punto.p.mano ? "" : "!"
                           color: punto.bien ? Theme.sobre(Theme.ok) : Theme.warn; font { pixelSize: 15; weight: Font.Bold } }
                }
                ColumnLayout {
                    id: cuerpo
                    anchors { left: marca.right; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 3
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: punto.p.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: !!punto.p.dato; text: punto.p.dato || ""
                           color: punto.bien ? Theme.textDim : Theme.warn; font { family: Theme.font; pixelSize: 14 } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: punto.p.que; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: !punto.bien; text: qsTr("Si falla: %1").arg(punto.p.falla)
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                    GlassButton { visible: !punto.bien && !!punto.p.boton; text: punto.p.boton || ""; onClicked: punto.p.hace() }
                }
                MouseArea { anchors.fill: parent; enabled: punto.p.mano === true; cursorShape: Qt.PointingHandCursor; onClicked: punto.tocar() }
            }
        }
        Text {
            Layout.fillWidth: true; Layout.topMargin: 8
            text: qsTr("Si algo no sale, llamá a")
            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
        }
        TextField {
            Layout.fillWidth: true
            font { family: Theme.font; pixelSize: 16 }
            Accessible.name: qsTr("A quién llamar")
            placeholderText: qsTr("Nombre y teléfono de quien sabe usarlo")
            Component.onCompleted: text = String(Studio.uiValor("equipo.iglesias.llamar", ""))
            onEditingFinished: Studio.uiGuardar("equipo.iglesias.llamar", text)
        }
    }
}
