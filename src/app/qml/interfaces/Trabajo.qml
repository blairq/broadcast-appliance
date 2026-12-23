// La pantalla de trabajo del oficio: el programa en grande y, alrededor, solo lo que ese oficio usa.
// Arriba, el proyecto y el aire; abajo, el asistente y un botón principal que siempre hace lo que toca.
//
//   trabajo: ({ izquierda: ["Orden"], centro: ["Programa", "Votacion"], abajo: "Momentos",
//               derecha: ["Remotos", "Preguntas"],          // piezas de interfaces/trabajo/
//               titulos: { Orden: qsTr("Temas") },
//               empezar: qsTr("Empezar la clase"), seguir: qsTr("Siguiente"),
//               principal: "avanzar",                       // o "lamina" o "repetir"
//               pedido: qsTr("Mostrá otro ejemplo") })      // el ejemplo del asistente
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
    readonly property var pdf: Studio.pdfEscena && Studio.pdfEscena.fuentes.length > 0 ? Studio.pdfEscena.fuentes[0] : null
    readonly property bool hayLaminas: (!!laminas && laminas.laminas.length > 0) || !!pdf

    /// Lo que hace el botón principal ahora: {texto, icono, hace}.
    readonly property var principal: votando && centro === "Votacion"
            ? { texto: qsTr("Cerrar la votación"), icono: "✓", hace: () => Studio.publico.cerrarVotacion() }
        : ventana.conGuion && !ventana.enMarcha
            ? { texto: dato.empezar, icono: "▶", hace: () => ventana.avanzar() }
        : dato.principal === "repetir"
            ? { texto: dato.seguir, icono: "↺", hace: () => Studio.escenas.repetirUi() }
        : dato.principal === "lamina" && hayLaminas
            ? { texto: dato.seguir, icono: "→", hace: () => pasarLamina() }
            : { texto: qsTr("Siguiente"), icono: "→", hace: () => ventana.avanzar() }
    function pasarLamina() {
        if (laminas && laminas.laminas.length > 0) laminas.ir(Math.min(laminas.laminas.length - 1, laminas.posicion + 1))
        else if (pdf) Studio.pdfEscena.paso(pdf.nombre, 1)
    }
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
        implicitWidth: fila.implicitWidth + 30; implicitHeight: 42; radius: 21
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
        Layout.fillWidth: true
        // De una vez: la pieza no cambia, y con las propiedades de arranque no se arma dos veces.
        Component.onCompleted: {
            const p = {}
            if (tr.titulos[pieza] !== undefined) p.titulo = tr.titulos[pieza]
            setSource(Qt.resolvedUrl("trabajo/" + pieza + ".qml"), p)
        }
    }
    component Costado: ColumnLayout {
        id: costado
        property var piezas: []
        visible: piezas.length > 0
        spacing: 18
        Repeater {
            model: costado.piezas
            delegate: Hueco { required property string modelData; pieza: modelData; Layout.fillHeight: modelData !== "Quorum"; Layout.preferredHeight: modelData === "Quorum" ? -1 : 100 }
        }
    }
    readonly property var titulos: Object.assign({
        Momentos: qsTr("Momentos"), Escenas: qsTr("Escenas"), Remotos: qsTr("A distancia"), Preguntas: qsTr("Preguntas"),
        Orden: qsTr("Orden del día"), Palabra: qsTr("Piden la palabra"), Marcador: qsTr("Marcador"), Laminas: qsTr("Láminas"),
        Chat: qsTr("Chat"), Televisores: qsTr("Televisores") }, dato.titulos || {})
    readonly property var nombresDeCentro: ({ Programa: qsTr("Lo que se ve"), Votacion: qsTr("Votación"), Recinto: qsTr("Recinto"), Televisores: qsTr("Televisores") })

    // --- Arriba ----------------------------------------------------------------------------
    Rectangle {
        id: cabecera
        width: parent.width; height: 72
        color: tr.c.principal
        RowLayout {
            anchors { fill: parent; leftMargin: 24; rightMargin: 24 }
            spacing: 12
            EnCabecera { texto: qsTr("‹ Inicio"); onTocado: tr.irInicio() }
            ColumnLayout {
                Layout.fillWidth: true; Layout.leftMargin: 6
                spacing: 0
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: { const a = Array.from(Studio.configuraciones.lista).find(p => p.activa); return a ? a.nombre : Qt.application.name }
                    color: tr.c.sobrePrincipal; font { family: Theme.letraTitulo; pixelSize: 23; weight: Font.Bold }
                }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    visible: text !== ""
                    text: tr.ventana.enMarcha && tr.ventana.corridaVm.siguiente.texto ? qsTr("Sigue: %1").arg(tr.ventana.corridaVm.siguiente.texto)
                          : Studio.currentScene !== "" ? qsTr("Se ve: %1").arg(Studio.currentScene) : ""
                    color: tr.c.sobrePrincipal; opacity: 0.85; font { family: Theme.font; pixelSize: 14 }
                }
            }
            EnCabecera { texto: qsTr("Preparar"); onTocado: tr.irPreparar() }
            EnCabecera {
                texto: tr.aire.recording ? qsTr("Graba %1").arg(Theme.cronometro(tr.aire.grabaDesdeMs, Reloj.ahora)) : qsTr("Grabar")
                punto: true; late: tr.aire.recording
                onTocado: Studio.emision.toggleRecording()
            }
            EnCabecera {
                texto: !tr.aire.transmitiendo ? qsTr("Salir en vivo") : tr.ventana.reconectando ? qsTr("Reconectando")
                       : qsTr("En vivo %1").arg(Theme.cronometro(tr.aire.enVivoDesdeMs, Reloj.ahora))
                punto: tr.aire.transmitiendo; late: tr.aire.transmitiendo
                fondo: !tr.aire.transmitiendo ? tr.c.sobrePrincipal : tr.ventana.reconectando ? "#ffc107" : "#c81e2b"
                letra: !tr.aire.transmitiendo ? tr.c.principal : tr.ventana.reconectando ? "#2b2100" : "#ffffff"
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
            Row {
                visible: tr.centros.length > 1
                spacing: 6
                Repeater {
                    model: tr.centros
                    delegate: GlassButton {
                        required property string modelData
                        text: tr.nombresDeCentro[modelData]
                        active: tr.centro === modelData
                        onClicked: tr.centro = modelData
                    }
                }
            }
            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true
                currentIndex: tr.centros.indexOf(tr.centro)
                Repeater {
                    model: tr.centros
                    delegate: Loader {
                        required property string modelData
                        Component.onCompleted: {
                            if (modelData === "Programa") sourceComponent = programa
                            else if (modelData === "Recinto") sourceComponent = recinto
                            else source = Qt.resolvedUrl("trabajo/" + modelData + ".qml")
                        }
                    }
                }
            }
            Hueco {
                visible: !!tr.dato.abajo
                pieza: tr.dato.abajo || "Momentos"
                onLoaded: { item.tira = true; item.titulo = "" }
            }
        }
        Costado {
            piezas: tr.dato.derecha || []
            Layout.preferredWidth: Math.max(260, Math.min(360, tr.width * 0.235)); Layout.maximumWidth: Layout.preferredWidth
            Layout.fillHeight: true
        }
    }
    Component {
        id: programa
        Rectangle {
            radius: 18
            color: "#000000"
            VideoItem { anchors { fill: parent; margins: 6 } source: Studio.salidas.claveProgramaActiva || "program" }
        }
    }
    Component {
        id: recinto
        Rectangle {
            radius: 18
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
                implicitHeight: 54; radius: 16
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
                implicitHeight: 54; radius: 16; letra: 17; aire: 56
                Layout.minimumWidth: 200
                active: true
                activeColor: tr.c.acento
                text: tr.principal.texto; icon: tr.principal.icono
                onClicked: tr.principal.hace()
            }
        }
    }
}
