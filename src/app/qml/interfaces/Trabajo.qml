// La pantalla de trabajo del oficio: el programa en grande y, alrededor, solo lo que ese oficio usa.
// Arriba, el proyecto y el aire; abajo, el asistente y un botón principal que siempre hace lo que toca.
//
//   trabajo: ({ izquierda: ["Orden"], centro: ["Programa", "Votacion"], abajo: "Momentos",
//               derecha: ["Remotos", "Preguntas"],          // piezas de interfaces/trabajo/
//               titulos: { Orden: qsTr("Temas") },
//               empezar: qsTr("Empezar la clase"), seguir: qsTr("Siguiente"),
//               principal: "avanzar",                       // o "lamina" o "repetir", o una función
//               enVivo: false,                              // sin «Salir en vivo» en la cabecera
//               grabar: false,                              // sin «Grabar», mientras no se esté grabando
//               microfonos: true,                           // arriba de lo que se ve, quién abrió el suyo (FranjaMicrofonos)
//               teclas: ["Space"],                          // las del botón grande (ver abajo)
//               escenas: { orden: [...], solo: [...], nunca: [...] },  // qué escenas ofrece la tira, por nombre
//               renglon: () => qsTr("Punto 3 de 8"),        // lo que dice la cabecera debajo del nombre
//               sinMomentos: qsTr("…"),                     // lo que dice «Momentos» cuando no hay ninguno
//               pedido: qsTr("Mostrá otro ejemplo") })      // el ejemplo del asistente
//
// `principal` puede ser una función que devuelve {texto, icono, activo, confirmar, hace, anterior}: qué dice
// el botón, si se puede tocar, la pregunta antes de hacerlo (sin ella, lo hace), qué hace y, si hay a
// dónde volver, {texto, hace} para el botón chico de al lado. Si devuelve null, se avanza como siempre.
// `teclas`: las que hacen lo mismo que el botón grande. Son las de un pasador de diapositivas, que manda
// quien habla: con «avanzar», «lamina» y «repetir» van la barra espaciadora, la flecha derecha y Av Pág;
// con una función, ninguna, salvo que el oficio las pida (acá, o en lo que devuelve la función si valen
// solo a veces). Si no las usa el botón, las flechas pasan la lámina que se esté viendo.
//
// `titulos` nombra también las vistas del centro. Cada pieza y cada botón tienen su objectName («trabajo:Marcador», «trabajo:principal»).
//
// En el centro, si hay más de una vista, se elige arriba de ella; al abrirse una votación pasa sola a
// «Votacion». Las piezas que un módulo apagado no puede llenar no van en esa versión (test_versiones.py).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../controls"

Rectangle {
    id: tr
    required property var dato
    required property var ventana
    readonly property var c: Theme.c
    readonly property var aire: Studio.aire
    readonly property var agente: Studio.modulos.prendidos.asistente ? Studio.agent : null
    readonly property var linea: Studio.linea
    readonly property var centros: dato.centro || ["Programa"]
    // Mientras no haya televisores se abre en lo que se ve, no en una lista vacía (hasta que se elija a mano).
    readonly property bool sinTelevisores: centros[0] === "Televisores" && centros.length > 1 && Studio.pantallas.pantallas.length === 0
    property string centro: centros[sinTelevisores ? 1 : 0]
    signal irInicio()
    signal irPreparar()

    readonly property bool votando: centros.includes("Votacion") && !!Studio.publico.votacion && Studio.publico.votacion.abierta === true
    onVotandoChanged: if (votando) centro = "Votacion"
    readonly property var laminas: Studio.modulos.prendidos.carruseles ? Studio.carruseles : null
    /// El PDF que se está viendo: con dos en las escenas, el botón pasa las hojas del que ve la gente.
    readonly property var pdf: Array.from(Studio.pdfEscena ? Studio.pdfEscena.fuentes : []).find(f => f.alAire !== false) || null
    /// Queda una lámina por pasar (o hay una atrás). Sin nada cargado, o en la última, el botón sigue
    /// con el guion: una fuente de PDF vacía no lo traba.
    readonly property bool conCarrusel: !!laminas && laminas.enEscena !== "" && laminas.laminas.length > 0
    readonly property bool conPdf: !conCarrusel && !!pdf && pdf.paginas > 0 && pdf.alAire !== false
    readonly property bool faltaLamina: conCarrusel ? laminas.posicion < laminas.laminas.length - 1 : conPdf && pdf.pagina < pdf.paginas
    readonly property bool hayAnterior: conCarrusel ? laminas.posicion > 0 : conPdf && pdf.pagina > 1

    readonly property var propio: typeof dato.principal === "function" ? dato.principal() : null
    readonly property var volverLamina: dato.principal === "lamina" && hayAnterior ? { texto: qsTr("Lámina anterior"), hace: () => pasarLamina(-1) } : null
    /// La jugada de nuevo, y después el botón para volver a lo que se veía.
    readonly property bool repitiendo: Studio.currentScene === Studio.escenas.escenaRepeticion
    property string antesDeRepetir: ""
    readonly property var repeticion: repitiendo && antesDeRepetir !== ""
            ? { texto: qsTr("Volver a %1").arg(antesDeRepetir), icono: "↩", hace: () => Studio.escenas.takeScene(antesDeRepetir) }
            : { texto: dato.seguir, icono: "↺", hace: repetir }
    function repetir() {
        const r = Studio.emision.grabacion.replay
        if (r && r.activa) { antesDeRepetir = Studio.currentScene; Studio.escenas.repetirAlAireUi(); return }
        ventana.confirm({ title: qsTr("¿Prender la repetición?"),
                          text: qsTr("Está apagada. Prendida, el programa guarda siempre los últimos 15 segundos para volver a mostrarlos. Sirve desde la próxima jugada."),
                          accept: qsTr("Prender"), reject: qsTr("Cancelar"), action: () => Studio.settings.setValue("record.replay", 15) })
    }
    /// Lo que hace el botón principal ahora: {texto, icono, activo, confirmar, hace, anterior}.
    readonly property var principal: votando && centro === "Votacion"
            ? { texto: qsTr("Cerrar la votación"), icono: "✓", hace: () => Studio.publico.cerrarVotacion() }
        : propio ? propio
        : ventana.conGuion && !ventana.enMarcha
            ? { texto: dato.empezar, icono: "▶", hace: () => ventana.avanzar() }
        : dato.principal === "repetir"
            ? repeticion
        : dato.principal === "lamina" && faltaLamina
            ? { texto: dato.seguir, icono: "→", hace: () => pasarLamina(1), anterior: volverLamina }
            : { texto: qsTr("Siguiente"), icono: "→", hace: () => ventana.avanzar(), anterior: volverLamina,
                activo: ventana.conGuion || ventana.escenas.length > 1 }
    function pasarLamina(d) {
        if (conCarrusel) laminas.ir(Math.max(0, Math.min(laminas.laminas.length - 1, laminas.posicion + d)))
        else if (conPdf) Studio.pdfEscena.paso(pdf.nombre, d)
    }
    /// Después de un toque, un instante sin aceptar otro: dos seguidos hacen una sola cosa.
    function tomarToque() {
        if (freno.running) return false
        freno.start()
        return true
    }
    Timer { id: freno; interval: 600 }
    function hacerAnterior() { if (principal.anterior && tomarToque()) principal.anterior.hace() }
    function hacerPrincipal() {
        const p = principal
        if (p.activo === false || !p.hace || !tomarToque()) return
        if (!p.confirmar) { p.hace(); return }
        // Si mientras se pregunta el botón pasa a otra cosa (la charla se terminó desde el teléfono de la
        // sala, por ejemplo), la pregunta se cierra sola: aceptarla haría lo que ya no corresponde.
        const clave = (q) => q ? q.texto + "|" + String(q.confirmar || "").split("?")[0] : ""
        const era = clave(p)
        ventana.confirm({ title: p.texto, text: p.confirmar, accept: p.texto, reject: qsTr("Cancelar"), action: p.hace, peligro: p.peligro !== false,
                          vigente: () => clave(tr.principal) === era })
    }
    /// Con el foco en un campo o en un botón, las teclas son de ellos.
    readonly property bool teclasLibres: {
        const f = ventana.activeFocusItem
        return visible && (!f || (f.cursorPosition === undefined && !f.activeFocusOnTab && f.checkable === undefined && f.currentIndex === undefined))
    }
    readonly property var teclas: propio && propio.teclas ? propio.teclas : dato.teclas ? dato.teclas
                                  : typeof dato.principal === "function" ? [] : ["Space", "Right", "PgDown"]
    readonly property bool teclasDeLaminas: teclasLibres && teclas.length === 0
    Shortcut { sequences: tr.teclas; autoRepeat: false; enabled: tr.teclasLibres && !tr.votando && tr.teclas.length > 0; onActivated: tr.hacerPrincipal() }
    Shortcut { sequences: ["Left", "PgUp"]; autoRepeat: false; enabled: tr.teclasLibres && tr.teclas.length > 0 && !!tr.principal.anterior; onActivated: tr.hacerAnterior() }
    Shortcut { sequences: ["Right", "PgDown", "Space"]; autoRepeat: false; enabled: tr.teclasDeLaminas && tr.faltaLamina; onActivated: if (tr.tomarToque()) tr.pasarLamina(1) }
    Shortcut { sequences: ["Left", "PgUp"]; autoRepeat: false; enabled: tr.teclasDeLaminas && tr.hayAnterior; onActivated: if (tr.tomarToque()) tr.pasarLamina(-1) }
    function pedir() {
        if (agente.porElegir) { irInicio(); return } // ahí se elige con qué anda
        const t = pedido.text.trim()
        // Sin nada escrito, el ejemplo pasa al campo para completarlo: no se manda solo.
        if (t === "") { pedido.text = dato.pedido; pedido.forceActiveFocus(); return }
        agente.encargar(t)
        pedido.clear()
    }

    color: Theme.bg
    Suscripcion { objetivo: Studio.linea; activa: tr.visible }
    Suscripcion { objetivo: Studio.modulos.prendidos.publico && tr.centros.includes("Votacion") ? Studio.publico : null; activa: tr.visible }

    // Un botón arriba del color del oficio.
    component EnCabecera: Rectangle {
        id: ec
        property string texto: ""
        property color fondo: Qt.alpha(tr.c.sobrePrincipal, zona.containsMouse ? 0.24 : 0.14)
        property color letra: tr.c.sobrePrincipal
        property bool punto: false
        property bool late: false
        signal tocado()
        implicitWidth: fila.implicitWidth + 30; implicitHeight: 42; radius: Theme.redondeo(21)
        color: fondo
        border { width: activeFocus ? 2 : 0; color: letra }
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: texto
        Accessible.onPressAction: tocado()
        Keys.onReturnPressed: tocado()
        Keys.onSpacePressed: tocado()
        Row {
            id: fila
            anchors.centerIn: parent
            spacing: 8
            Rectangle {
                visible: ec.punto
                anchors.verticalCenter: parent.verticalCenter
                width: 10; height: 10; radius: 5; color: ec.letra
                SequentialAnimation on opacity { running: ec.late; loops: Animation.Infinite; alwaysRunToEnd: true
                    NumberAnimation { to: 0.35; duration: 700 } NumberAnimation { to: 1; duration: 700 } }
            }
            Text { text: ec.texto; color: ec.letra; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
        }
        MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: ec.tocado() }
    }
    // Una pieza de interfaces/trabajo/, por nombre.
    component Hueco: Loader {
        id: hueco
        property string pieza: ""
        objectName: "trabajo:" + pieza
        Layout.fillWidth: true
        // De una vez: la pieza no cambia, y con las propiedades de arranque no se arma dos veces.
        Component.onCompleted: {
            const p = {}
            if (tr.titulos[pieza] !== undefined) p.titulo = tr.titulos[pieza]
            setSource(Qt.resolvedUrl("trabajo/" + pieza + ".qml"), p)
        }
    }
    // Las piezas se reparten el alto. Si lo que tienen no entra, no se enciman: la columna se desliza.
    component Costado: Flickable {
        id: costado
        property var piezas: []
        visible: piezas.length > 0
        clip: contentHeight > height
        contentHeight: columna.height
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: costado.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: columna
            width: costado.width - (costado.interactive ? 12 : 0)
            height: Math.max(costado.height, implicitHeight)
            spacing: 18
            Repeater {
                model: costado.piezas
                delegate: Hueco {
                    required property string modelData
                    readonly property bool justa: modelData === "Quorum"
                    pieza: modelData
                    Layout.fillHeight: !justa
                    Layout.minimumHeight: implicitHeight
                    Layout.preferredHeight: justa ? -1 : Math.max(implicitHeight, 100 * (item && item.peso || 1))
                }
            }
        }
    }
    /// Si el público no está viendo la escena: qué ve.
    readonly property string tapado: Studio.salidas.placa.placa ? qsTr("El público ve la placa, no la escena")
                                   : Studio.salidas.placa.ftb ? qsTr("El público ve la pantalla en negro") : ""
    /// Lo que sigue, con el nombre del momento y no con el del paso («Placa: Tema 1»).
    readonly property string sigue: {
        const s = ventana.enMarcha ? ventana.corridaVm.siguiente : null
        if (!s || !s.texto) return ""
        const b = Array.from(linea.escaleta).find(x => Array.from(x.pasos).some(p => p.id === s.paso))
        const enCurso = !!b && Array.from(b.pasos).some(p => p.estado === "alAire")
        return b && b.nombre && !enCurso ? b.nombre : s.texto.replace(/^[^:‹]{1,20}: /, "")
    }
    readonly property var titulos: Object.assign({
        Momentos: qsTr("Momentos"), Escenas: qsTr("Escenas"), Remotos: qsTr("A distancia"), Preguntas: qsTr("Preguntas"),
        Orden: qsTr("Orden del día"), Palabra: qsTr("Piden la palabra"), Marcador: qsTr("Marcador"), Laminas: qsTr("Láminas"),
        Chat: qsTr("Chat"), Televisores: qsTr("Televisores") }, dato.titulos || {})
    readonly property var nombresDeCentro: Object.assign({ Programa: qsTr("Lo que se ve"), Votacion: qsTr("Votación"), Recinto: qsTr("Recinto"), Televisores: qsTr("Televisores") },
                                                         dato.titulos || {})

    readonly property real anchoDerecha: Math.max(260, Math.min(360, width * 0.235))
    /// Los avisos salen sobre la imagen, que no se toca: abajo a la derecha tapaban los botones que nombran.
    readonly property point lugarDeAvisos: Qt.point(24 + ((dato.derecha || []).length > 0 ? anchoDerecha + 20 : 0) + 14,
                                                    cabecera.height + 20 + (centros.length > 1 ? 54 : 0) + (franja.active ? franja.height + 12 : 0) + 14)

    // --- Arriba ----------------------------------------------------------------------------
    Rectangle {
        id: cabecera
        width: parent.width; height: 72
        color: tr.c.principal
        RowLayout {
            anchors { fill: parent; leftMargin: 24; rightMargin: 24 }
            spacing: 12
            EnCabecera { objectName: "trabajo:inicio"; texto: qsTr("‹ Inicio"); onTocado: tr.irInicio() }
            ColumnLayout {
                Layout.fillWidth: true; Layout.leftMargin: 6
                spacing: 0
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: { const a = Array.from(Studio.configuraciones.lista).find(p => p.activa); return a ? a.titulo || a.nombre : Qt.application.name }
                    color: tr.c.sobrePrincipal; font { family: Theme.letraTitulo; pixelSize: 23; weight: Font.Bold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    visible: text !== ""
                    text: tr.tapado !== "" ? tr.tapado
                          : tr.dato.renglon ? tr.dato.renglon() || ""
                          : tr.sigue !== "" ? qsTr("Sigue: %1").arg(tr.sigue)
                          : Studio.currentScene !== "" ? qsTr("Se ve: %1").arg(Studio.currentScene) : ""
                    color: tr.c.sobrePrincipal; opacity: 0.85; font { family: Theme.font; pixelSize: 14 }
                }
            }
            EnCabecera { objectName: "trabajo:preparar"; texto: qsTr("Preparar"); onTocado: tr.irPreparar() }
            // Grabando, el tiempo es un cartel; lo que corta es el botón de al lado, y pregunta.
            Row {
                visible: tr.aire.recording
                spacing: 8
                Accessible.role: Accessible.StaticText
                Accessible.name: cuantoGraba.text
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10; height: 10; radius: 5; color: tr.c.sobrePrincipal
                    SequentialAnimation on opacity { running: tr.aire.recording; loops: Animation.Infinite; alwaysRunToEnd: true
                        NumberAnimation { to: 0.35; duration: 700 } NumberAnimation { to: 1; duration: 700 } }
                }
                Text { id: cuantoGraba; objectName: "trabajo:graba"; text: qsTr("Graba %1").arg(Theme.cronometro(tr.aire.grabaDesdeMs, Reloj.ahora))
                       color: tr.c.sobrePrincipal; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            }
            EnCabecera {
                objectName: "trabajo:grabar"
                visible: tr.dato.grabar !== false || tr.aire.recording
                texto: tr.aire.recording ? qsTr("Dejar de grabar") : qsTr("Grabar")
                punto: !tr.aire.recording
                onTocado: tr.ventana.pedirGrabar()
            }
            EnCabecera {
                objectName: "trabajo:enVivo"
                visible: tr.dato.enVivo !== false || tr.aire.transmitiendo
                texto: !tr.aire.transmitiendo ? qsTr("Salir en vivo") : tr.ventana.reconectando ? qsTr("Reconectando")
                       : qsTr("En vivo %1").arg(Theme.cronometro(tr.aire.enVivoDesdeMs, Reloj.ahora))
                punto: tr.aire.transmitiendo; late: tr.aire.transmitiendo
                fondo: !tr.aire.transmitiendo ? tr.c.sobrePrincipal : tr.ventana.reconectando ? Theme.amber : Theme.live
                letra: !tr.aire.transmitiendo ? tr.c.principal : Theme.sobre(fondo)
                onTocado: tr.ventana.openStreamDialog()
            }
        }
    }

    // --- Lo del oficio -----------------------------------------------------------------------
    RowLayout {
        anchors { left: parent.left; right: parent.right; top: cabecera.bottom; bottom: pie.top; margins: 20; leftMargin: 24; rightMargin: 24 }
        spacing: 20
        Costado {
            piezas: tr.dato.izquierda || []
            Layout.preferredWidth: Math.max(230, Math.min(300, tr.width * 0.2)); Layout.maximumWidth: Layout.preferredWidth
            Layout.fillHeight: true
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 12
            // En renglones: en una fila, con la ventana angosta (o 1366 al 125 %) ensancha la columna y la
            // de la derecha queda fuera de la ventana.
            Flow {
                visible: tr.centros.length > 1
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: tr.centros
                    delegate: GlassButton {
                        required property string modelData
                        objectName: "trabajo:ver:" + modelData
                        text: tr.nombresDeCentro[modelData] || modelData
                        active: tr.centro === modelData
                        onClicked: tr.centro = modelData
                    }
                }
            }
            Loader {
                id: franja
                objectName: "trabajo:microfonos"
                Layout.fillWidth: true
                active: tr.dato.microfonos === true && Studio.modulos.prendidos.microfonos === true && Studio.microfonos.enUso
                visible: active
                source: "trabajo/FranjaMicrofonos.qml"
            }
            StackLayout {
                id: elCentro
                Layout.fillWidth: true; Layout.fillHeight: true
                currentIndex: tr.centros.indexOf(tr.centro)
                /// Con poco alto, la vista puede pedir también el lugar de lo de abajo (`pideLugar`).
                readonly property var puesta: vistas.count > 0 ? vistas.itemAt(currentIndex) : null
                readonly property bool pideLugar: tr.height < 720 && !!puesta && !!puesta.item && puesta.item.pideLugar === true
                Repeater {
                    id: vistas
                    model: tr.centros
                    delegate: Loader {
                        required property string modelData
                        objectName: "trabajo:" + modelData
                        Component.onCompleted: {
                            if (modelData === "Programa") sourceComponent = programa
                            else if (modelData === "Recinto") sourceComponent = recinto
                            else source = Qt.resolvedUrl("trabajo/" + modelData + ".qml")
                        }
                    }
                }
            }
            Hueco {
                visible: !!tr.dato.abajo && !elCentro.pideLugar
                pieza: tr.dato.abajo || "Momentos"
                onLoaded: { item.tira = true; item.titulo = "" }
            }
        }
        Costado {
            piezas: tr.dato.derecha || []
            Layout.preferredWidth: tr.anchoDerecha; Layout.maximumWidth: Layout.preferredWidth
            Layout.fillHeight: true
        }
    }
    Component {
        id: programa
        Rectangle {
            radius: Theme.redondeo(18)
            color: Theme.cajaDeVideo
            VideoItem { anchors { fill: parent; margins: 6 } source: Studio.salidas.claveProgramaActiva || "program" }
        }
    }
    Component {
        id: recinto
        Rectangle {
            radius: Theme.redondeo(18)
            color: Theme.panel
            border.color: Theme.glassBorder
            Flickable {
                id: hojaRecinto
                anchors { fill: parent; margins: 14 }
                clip: true
                contentHeight: grillaRecinto.height
                boundsBehavior: Flickable.StopAtBounds
                Loader {
                    id: grillaRecinto
                    width: parent.width
                    y: Math.max(0, (hojaRecinto.height - height) / 2)
                    source: Qt.resolvedUrl("../controls/RecintoGrilla.qml")
                    onLoaded: { item.simple = true; item.altoMaximo = Qt.binding(() => hojaRecinto.height) }
                }
            }
        }
    }

    // --- Abajo -------------------------------------------------------------------------------
    Rectangle {
        id: pie
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 84
        color: Theme.bg
        Rectangle { width: parent.width; height: 1; color: Theme.glassBorder }
        RowLayout {
            anchors { fill: parent; leftMargin: 24; rightMargin: 24 }
            spacing: 14
            Rectangle {
                visible: !!tr.agente
                Layout.fillWidth: true
                implicitHeight: 54; radius: Theme.redondeo(16)
                color: Theme.panel
                border { width: pedido.activeFocus ? 2 : 1; color: pedido.activeFocus ? Theme.text : Theme.glassBorder }
                RowLayout {
                    anchors { fill: parent; leftMargin: 16; rightMargin: 7 }
                    spacing: 10
                    Text { text: "✦"; color: Theme.text; font.pixelSize: 18 }
                    TextField {
                        id: pedido
                        Layout.fillWidth: true
                        background: null
                        color: Theme.text; placeholderTextColor: Theme.textDim
                        placeholderText: tr.agente && tr.agente.porElegir ? qsTr("Elegí en el inicio con qué anda el asistente") : tr.dato.pedido
                        font { family: Theme.font; pixelSize: 16 }
                        Accessible.name: qsTr("Pedile al asistente")
                        onAccepted: tr.pedir()
                    }
                    GlassButton { text: qsTr("Pedir"); onClicked: tr.pedir() }
                }
            }
            Item { visible: !tr.agente; Layout.fillWidth: true }
            GlassButton {
                objectName: "trabajo:anterior"
                visible: !!tr.principal.anterior
                implicitHeight: 54; radius: Theme.redondeo(16); letra: 15
                icon: "←"; text: tr.principal.anterior ? tr.principal.anterior.texto : ""
                onClicked: tr.hacerAnterior()
            }
            GlassButton {
                objectName: "trabajo:principal"
                enabled: tr.principal.activo !== false
                implicitHeight: 54; radius: Theme.redondeo(16); letra: 17; aire: 56
                Layout.minimumWidth: 200
                active: true
                activeColor: tr.c.acento
                text: tr.principal.texto; icon: tr.principal.icono || ""
                onClicked: tr.hacerPrincipal()
            }
        }
    }
}
