// La interfaz por pasos: la base de la ventana de cada oficio (Maestros, Iglesias, Gobierno…).
//
// A la izquierda, lo que hay que hacer, en orden; en el medio, solo lo de ese paso; abajo, siempre
// a mano, qué está saliendo, avanzar, grabar y transmitir. Lo demás del programa sigue estando en
// «Avanzado», cada página en su ventana.
//
// Una interfaz nueva es un archivo que dice sus pasos (ver Maestros.qml y VERSIONES.md):
//
//   Guiada {
//       pasos: [ { titulo: qsTr("Preparar"), ayuda: qsTr("…"),
//                  piezas: [ { que: "control:PanelDocumentos", titulo: qsTr("Materiales"), ancho: 2 },
//                            [ { que: "programa" }, { que: "escenas" } ] ] } ]   // una lista: apiladas
//   }
//
// `que` es una pieza que ya existe: «control:<Panel>» (controls/), «tarjeta:<Nombre>» (cards/),
// «trabajo:<Nombre>» (interfaces/trabajo/, la misma que en la pantalla de trabajo),
// «pagina:<id>» (la página entera), «programa» o «escenas». Va por nombre: la que falta en una
// versión se avisa en su lugar y el resto anda. Que cada versión traiga las suyas lo revisa
// tests/test_versiones.py. Acá no hay reglas del programa: todo sale de Studio.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import ".."
import "../controls"

Marco {
    id: win
    /// Los pasos, en orden: {titulo, ayuda, piezas}.
    property var pasos: []
    property int paso: 0
    /// La pantalla de arranque del oficio (los datos que pide Inicio.qml). Sin ella, a los pasos.
    property var inicio: null
    /// El tema del oficio: el que eligió la persona (queda para todos sus proyectos) o el primero.
    readonly property var temas: inicio ? inicio.temas : []
    /// Cuánto se redondean las esquinas de toda la ventana en este oficio: de 0 (rectas) a 1. Un tema puede
    /// traer la suya ({id, nombre, forma, color}).
    property real forma: 1
    property string temaElegido: ""
    readonly property var tema: temas.find(t => t.id === temaElegido) || temas[0] || null
    /// Lo mismo, por su id, para el asistente (ui_ir): "" o cuáles hay.
    function ponerTema(id) {
        if (!temas.some(t => t.id === id)) return temas.map(t => t.id).join(", ")
        elegirTema(id)
        return ""
    }
    function elegirTema(id) { temaElegido = id; Studio.uiGuardar("equipo.tema", id) }
    Binding { target: Theme; property: "tema"; value: win.tema }
    Binding { target: Theme; property: "forma"; value: win.tema && win.tema.forma !== undefined ? win.tema.forma : win.forma }
    Binding { target: Theme; property: "letra"; value: letraTexto.status === FontLoader.Ready ? letraTexto.name : "" }
    Binding { target: Theme; property: "letraGrande"; value: letraTitulo.status === FontLoader.Ready ? letraTitulo.name : "" }
    FontLoader { id: letraTitulo; source: win.inicio ? "inicio/" + win.inicio.letra + ".ttf" : "" }
    FontLoader { id: letraTexto; source: win.inicio ? "inicio/" + win.inicio.texto + "-Regular.ttf" : "" }
    FontLoader { source: win.inicio ? "inicio/" + win.inicio.texto + "-Bold.ttf" : "" }
    /// Se abre en el inicio, salvo que se venga de elegir un proyecto ahí mismo, o de una caída
    /// o con algo al aire: entonces, derecho a trabajar.
    property bool enInicio: inicio !== null && !Studio.app.eventoElegido && !Studio.aire.transmitiendo
                            && !Studio.aire.recording && !Studio.app.caidaReciente.causa
    /// La pantalla de trabajo (los datos que pide Trabajo.qml). Sin ella, los pasos son el trabajo.
    property var trabajo: null
    property bool preparando: trabajo === null
    /// Con el proyecto elegido, derecho a trabajar.
    function alTrabajo() { enInicio = false; preparando = trabajo === null; if (trabajo === null && paso === 0 && pasos.length > 1) paso = 1 }
    /// «Preparar» vuelve al paso donde se estaba. La primera vez después de empezar (se grabó, se transmitió
    /// o corrió el guion) abre el último, que es donde se termina.
    readonly property bool empezado: enMarcha || Studio.aire.recording || Studio.aire.transmitiendo
    property bool porCerrar: false
    property bool hubo: false ///< ya se hizo algo desde que se abrió la ventana
    onEmpezadoChanged: if (empezado) { porCerrar = true; hubo = true }
    function irAPreparar() {
        if (porCerrar) paso = Math.max(0, pasos.length - 1)
        porCerrar = false
        preparando = true
    }
    Component.onCompleted: {
        temaElegido = String(Studio.uiValor("equipo.tema") || "")
        const entra = enInicio // de acá en más lo cambian los botones, no lo que pase al aire
        enInicio = entra
        if (inicio !== null && !entra) alTrabajo()
    }
    /// Lo que abre «Avanzado» (ids de RielConfig). Lo que esta versión no trae no aparece.
    property var avanzado: ["guion", "escenas", "entradas", "entradas_audio", "audio", "camaras", "medios", "graficos",
                            "rotulos", "salidas", "pantallas", "youtube", "twitch", "facebook", "botonera", "asistente",
                            "enlaces", "registro", "configuracion"]

    minimumWidth: 960
    minimumHeight: 620
    width: 1360
    height: 820
    libreAba: barra.height

    readonly property var corridaVm: Studio.evento.corridaVm
    /// Las que ofrece el oficio (`trabajo.escenas`), en su orden: primero las que nombra. Una que no es
    /// para la imagen (la de un proyector) va en `nunca`.
    readonly property var escenas: {
        const r = trabajo && trabajo.escenas ? trabajo.escenas : ({}), todas = Array.from(Studio.escenas.nombres)
        const orden = r.solo || r.orden || [], nunca = r.nunca || []
        const primero = orden.filter(e => todas.includes(e))
        return primero.concat(r.solo && primero.length > 0 ? [] : todas.filter(e => !primero.includes(e))).filter(e => !nunca.includes(e))
    }
    /// Hay un evento abierto: se avanza por su guion. Si no, de escena en escena.
    readonly property bool conGuion: Studio.evento.guionVm.abierto !== ""
    readonly property bool enMarcha: corridaVm.estado === "corriendo" || corridaVm.estado === "pausado"

    function avanzar() {
        if (conGuion) { corridaVm.go(); return }
        if (escenas.length > 0) Studio.escenas.takeScene(escenas[(escenas.indexOf(Studio.currentScene) + 1) % escenas.length])
    }
    function origen(que) {
        const i = que.indexOf(":")
        const clase = que.slice(0, i), nombre = que.slice(i + 1)
        return clase === "control" ? Qt.resolvedUrl("../controls/" + nombre + ".qml")
             : clase === "tarjeta" ? Qt.resolvedUrl("../cards/" + nombre + "Content.qml")
             : clase === "trabajo" ? Qt.resolvedUrl("trabajo/" + nombre + ".qml") : ""
    }
    /// Ir a una pantalla: «inicio», «trabajo», «preparar» o el número de un paso (desde 1). Lo usa
    /// también el asistente (ui_ir). "" o qué pantallas hay.
    function irA(donde) {
        const n = parseInt(donde)
        if (donde === "inicio" && inicio !== null) { enInicio = true; return "" }
        if (donde === "trabajo" && trabajo !== null) { enInicio = false; preparando = false; return "" }
        if (donde === "preparar" || (n >= 1 && n <= pasos.length)) {
            enInicio = false; preparando = true
            if (n >= 1) paso = n - 1
            return ""
        }
        return ["inicio", "trabajo", "preparar"].concat(pasos.map((p, i) => (i + 1) + ": " + p.titulo)).join(", ")
    }

    Component {
        id: cmpPrograma
        VideoItem { source: Studio.salidas.claveProgramaActiva || "program" }
    }
    Component {
        id: cmpEscenas
        Flickable {
            contentHeight: grilla.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            GridLayout {
                id: grilla
                width: parent.width
                columns: Math.max(1, Math.floor(width / 170))
                columnSpacing: 8
                rowSpacing: 8
                Repeater {
                    model: win.escenas
                    delegate: GlassButton {
                        required property string modelData
                        Layout.fillWidth: true
                        implicitHeight: 48
                        radius: Theme.redondeo(10)
                        clip: true
                        text: modelData
                        active: modelData === Studio.currentScene
                        activeColor: Studio.aire.transmitiendo ? Theme.live : Theme.destacado
                        onClicked: Studio.escenas.takeScene(modelData)
                    }
                }
            }
        }
    }

    // Una pieza, con su título. Las que son una columna de cosas (PanelOrdenDelDia…) se deslizan;
    // las que se acomodan solas a su lugar ocupan todo.
    component Pieza: Panel {
        id: pieza
        required property var dato
        readonly property string que: dato.que || ""
        readonly property bool esPagina: que.startsWith("pagina:")
        objectName: que
        title: dato.titulo || ""
        padding: que === "programa" ? 8 : 14
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: dato.ancho || 1
        Layout.preferredHeight: dato.alto || 1
        Flickable {
            id: hoja
            anchors.fill: parent
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: cosa.height
            interactive: contentHeight > height
            ScrollBar.vertical: ScrollBar { policy: hoja.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
            Loader {
                id: cosa
                width: hoja.width
                // Una columna dice cuánto necesita (y solo se estira si algo suyo sabe estirarse);
                // lo demás se acomoda al lugar que le den.
                readonly property bool columna: item instanceof ColumnLayout
                property bool seEstira: true
                height: !columna ? hoja.height : seEstira ? Math.max(hoja.height, item.implicitHeight) : item.implicitHeight
                // De una vez: la pieza no cambia, y un Loader no lleva las dos propiedades enlazadas.
                Component.onCompleted: {
                    if (pieza.que === "programa") sourceComponent = cmpPrograma
                    else if (pieza.que === "escenas") sourceComponent = cmpEscenas
                    else if (pieza.esPagina) sourceComponent = win.componenteDePagina(Studio.riel.paginaPorId[pieza.que.slice(7)] ?? -1)
                    else source = win.origen(pieza.que)
                }
                onLoaded: {
                    if (columna) seEstira = Array.from(item.children).some(c => c.Layout.fillHeight)
                    if (item.leftInset !== undefined) item.leftInset = 14
                    // Los botones «que lo haga el asistente» de los paneles de la página del evento.
                    if (item.pedirAsistente !== undefined && item.pedirAsistente.connect) item.pedirAsistente.connect((t) => {
                        if (Studio.agent.porElegir) win.toast(qsTr("Primero elegí con qué funciona el asistente, en el inicio."), "warn")
                        else { Studio.agent.encargar(t); win.toast(qsTr("Pedido al asistente"), "ok") }
                    })
                    // El título ya está en el marco de la pieza.
                    if (pieza.que.startsWith("trabajo:") && item.titulo !== undefined) item.titulo = ""
                    // Los documentos se relacionan con las partes del guion abierto.
                    if (item.bloques !== undefined) item.bloques = Qt.binding(() => Studio.evento.guionVm.guion.bloques || [])
                }
            }
        }
        Text {
            anchors.centerIn: parent
            visible: cosa.status === Loader.Error || (pieza.esPagina && cosa.status === Loader.Null)
            text: qsTr("Esta parte no está en esta versión.")
            color: Theme.textDim; font.pixelSize: 13
        }
    }

    Loader {
        anchors { fill: parent; topMargin: win.libreAlarma }
        z: 40 // arriba de los pasos; abajo de los avisos, las confirmaciones y la alarma
        active: win.enInicio
        sourceComponent: Inicio { dato: win.inicio; tema: win.tema; onSeguir: win.alTrabajo(); onElegirTema: (id) => win.elegirTema(id) }
    }

    lugarDeAvisos: pantallaDeTrabajo.item ? pantallaDeTrabajo.item.lugarDeAvisos : null
    Loader {
        id: pantallaDeTrabajo
        anchors { fill: parent; topMargin: win.libreAlarma }
        z: 39
        active: !win.enInicio && !win.preparando
        sourceComponent: Trabajo {
            dato: win.trabajo; ventana: win
            onIrInicio: win.enInicio = true
            onIrPreparar: win.irAPreparar()
        }
    }

    RowLayout {
        visible: !win.enInicio && win.preparando
        anchors { fill: parent; margins: 16; topMargin: 16 + win.libreAlarma; bottomMargin: barra.height + 12 }
        spacing: 16

        // --- Los pasos -------------------------------------------------------------------
        ColumnLayout {
            Layout.preferredWidth: 220
            Layout.maximumWidth: 220
            Layout.fillHeight: true
            spacing: 6
            Text {
                Layout.fillWidth: true; Layout.bottomMargin: 8
                text: Qt.application.name
                wrapMode: Text.WordWrap
                color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.DemiBold }
            }
            Repeater {
                model: win.pasos
                delegate: Rectangle {
                    id: boton
                    required property var modelData
                    required property int index
                    objectName: "paso:" + (index + 1)
                    readonly property bool actual: index === win.paso
                    Layout.fillWidth: true
                    implicitHeight: 52
                    radius: Theme.redondeo(12)
                    color: actual ? Qt.alpha(Theme.accent, 0.22) : raton.containsMouse ? Theme.velo(0.08) : "transparent"
                    border.color: actual ? Theme.accent : "transparent"
                    activeFocusOnTab: true
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.titulo
                    Accessible.onPressAction: win.paso = index
                    Keys.onReturnPressed: win.paso = index
                    RowLayout {
                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                        spacing: 10
                        Rectangle {
                            implicitWidth: 28; implicitHeight: 28; radius: 14
                            color: boton.actual ? Theme.accent : Theme.velo(0.10)
                            Text { anchors.centerIn: parent; text: boton.index + 1; color: boton.actual ? Theme.sobre(Theme.accent) : Theme.text
                                   font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                        }
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight
                            text: boton.modelData.titulo
                            color: boton.actual ? Theme.text : Theme.textDim
                            font { family: Theme.font; pixelSize: 15; weight: boton.actual ? Font.DemiBold : Font.Normal }
                        }
                    }
                    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                onClicked: win.paso = boton.index }
                }
            }
            Item { Layout.fillHeight: true }
            GlassButton {
                Layout.fillWidth: true
                visible: win.trabajo !== null && win.paso < win.pasos.length - 1 // en el último lo hace el botón de abajo
                active: true
                text: qsTr("Volver a trabajar")
                onClicked: win.preparando = false
            }
            ElegirTema {
                Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6; Layout.bottomMargin: 8
                lado: 28
                temas: win.temas; actual: win.tema ? win.tema.id : ""
                onElegido: (id) => win.elegirTema(id)
            }
            GlassButton {
                Layout.fillWidth: true
                compact: true
                visible: win.inicio !== null
                text: qsTr("Volver al inicio")
                onClicked: win.enInicio = true
            }
            GlassButton {
                Layout.fillWidth: true
                compact: true
                text: qsTr("Avanzado…")
                onClicked: menuAvanzado.popup()
                AbrePanel { paneles: ({ avanzado: menuAvanzado }) }
                Menu {
                    id: menuAvanzado
                    ItemsDeMenu {
                        menu: menuAvanzado
                        model: win.avanzado.filter(id => Studio.riel.paginaPorId[id] !== undefined)
                        delegate: MenuItem {
                            required property string modelData
                            text: Studio.riel.tituloPorPagina[Studio.riel.paginaPorId[modelData]] ?? modelData
                            onTriggered: win.sacar("pagina:" + modelData)
                        }
                    }
                }
            }
        }

        // --- Lo del paso -------------------------------------------------------------------
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: win.paso
            Repeater {
                model: win.pasos
                // Se arma al abrirlo y queda: volver a un paso no pierde lo escrito.
                delegate: Loader {
                    id: hojaPaso
                    required property var modelData
                    required property int index
                    property bool pedida: false
                    Component.onCompleted: if (index === win.paso) pedida = true // sin atarla: al salir del primero se desarmaba
                    Connections { target: win; function onPasoChanged() { if (hojaPaso.index === win.paso) hojaPaso.pedida = true } }
                    active: pedida
                    sourceComponent: ColumnLayout {
                        spacing: 12
                        Text {
                            Layout.fillWidth: true
                            text: hojaPaso.modelData.ayuda || ""
                            visible: text !== ""
                            wrapMode: Text.WordWrap
                            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 12
                            Repeater {
                                model: hojaPaso.modelData.piezas
                                delegate: ColumnLayout {
                                    id: columna
                                    required property var modelData
                                    readonly property var apiladas: modelData.que === undefined ? modelData : [modelData]
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Layout.preferredWidth: apiladas[0].ancho || 1
                                    spacing: 12
                                    Repeater {
                                        model: columna.apiladas
                                        delegate: Pieza { required property var modelData; dato: modelData }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // --- Siempre a mano --------------------------------------------------------------------
    Rectangle {
        id: barra
        visible: !win.enInicio && win.preparando
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 72
        color: Theme.panel
        /// Un sistema que no transmite (carteles) no habla del aire, salvo que esté saliendo.
        readonly property bool puedeSalir: !win.trabajo || win.trabajo.enVivo !== false || Studio.aire.transmitiendo
        RowLayout {
            anchors { fill: parent; leftMargin: 16; rightMargin: 16 }
            spacing: 10
            StatusPill {
                visible: barra.puedeSalir
                text: !Studio.aire.transmitiendo ? qsTr("No se transmite") : win.reconectando ? qsTr("Reconectando") : qsTr("En vivo")
                dot: win.reconectando ? Theme.amber : Theme.live; on: Studio.aire.transmitiendo; pulse: true
            }
            StatusPill {
                visible: Studio.aire.recording
                text: qsTr("Graba %1").arg(Theme.cronometro(Studio.aire.grabaDesdeMs, Reloj.ahora))
                dot: Theme.accent; pulse: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 80
                spacing: 0
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    visible: barra.puedeSalir
                    text: qsTr("Escena: %1").arg(Studio.currentScene)
                    color: Theme.text; font { family: Theme.font; pixelSize: 14 }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    visible: text !== ""
                    text: win.enMarcha && win.corridaVm.siguiente.texto ? qsTr("Sigue: %1").arg(win.corridaVm.siguiente.texto) : ""
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 12 }
                }
            }
            GlassButton {
                visible: !win.trabajo || win.trabajo.grabar !== false || Studio.aire.recording
                text: Studio.aire.recording ? qsTr("Dejar de grabar") : qsTr("Grabar")
                onClicked: win.pedirGrabar()
            }
            GlassButton {
                visible: barra.puedeSalir
                text: Studio.aire.transmitiendo ? qsTr("En vivo…") : qsTr("Salir en vivo")
                onClicked: win.openStreamDialog()
            }
            GlassButton {
                implicitHeight: 50
                implicitWidth: 190
                objectName: "preparar:principal"
                // Con pantalla de trabajo, acá se prepara: el botón pasa de paso y no toca lo que se ve.
                // Sin ella los pasos son el trabajo, y avanza el guion o la escena.
                readonly property bool ultimo: win.paso >= win.pasos.length - 1
                readonly property bool terminado: win.hubo && !win.empezado && win.inicio !== null
                text: win.trabajo !== null ? (!ultimo ? qsTr("Paso siguiente") : terminado ? qsTr("Listo") : qsTr("Volver a trabajar"))
                    : win.conGuion && !win.enMarcha ? qsTr("Empezar") : win.conGuion ? qsTr("Siguiente") : qsTr("Siguiente escena")
                icon: "▶"
                active: true
                enabled: win.trabajo !== null || win.conGuion || win.escenas.length > 1
                onClicked: {
                    if (win.trabajo === null) win.avanzar()
                    else if (!ultimo) ++win.paso
                    else if (terminado) win.enInicio = true
                    else win.preparando = false
                }
            }
        }
    }
}
