// Las letras y las lecturas de la celebración, por estrofa: qué se ve, qué sigue y el silencio.
// Tocar una estrofa la muestra, también una que ya pasó; tocar un título solo lo abre. Los datos y las
// reglas son de oficio/Cancionero (Studio.oficio); se cargan en controls/PanelCancionero.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool tira: false
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property var orden: vista.orden || []
    readonly property var actual: vista.actual || null
    readonly property int lugar: actual ? orden.findIndex(x => x.id === actual.item) : -1
    readonly property var viene: vista.viene || ({ que: "fin" })
    readonly property bool quieto: vista.silencio === true
    /// Lo que está abierto en la lista: lo que se ve, o lo que la persona tocó.
    property string abierto: ""
    readonly property string enCurso: lugar >= 0 ? orden[lugar].id : ""
    onEnCursoChanged: { abierto = enCurso; if (lugar >= 0) lista.positionViewAtIndex(lugar, ListView.Beginning) }

    function hacer(accion, datos) { if (oficio) oficio.hacer(accion, datos || {}) }
    /// El nombre de una parte: «Estrofa 2», «Estribillo».
    function nombreDe(p) {
        return p.clase === "estribillo" ? qsTr("Estribillo") : p.clase === "puente" ? qsTr("Puente")
             : p.clase === "estrofa" ? qsTr("Estrofa %1").arg(p.numero || p.estrofa) : ""
    }

    dato: orden.length > 0 && lugar >= 0 ? qsTr("%1 de %2").arg(lugar + 1).arg(orden.length) : ""

    // Un pasador de láminas o un pedal manda estas teclas: con eso se pasan las letras sin mirar la compu.
    Shortcut { sequence: "PgDown"; enabled: raiz.visible && raiz.orden.length > 0; onActivated: raiz.hacer("siguiente") }
    Shortcut { sequence: "PgUp"; enabled: raiz.visible && raiz.orden.length > 0 && !raiz.quieto; onActivated: raiz.hacer("anterior") }

    // --- Los avisos de la computadora no suenan en un silencio ---------------------------------
    // El volumen de antes queda guardado: si el programa se cierra en el medio, vuelve solo.
    readonly property var sonido: Studio.alarmas ? Studio.alarmas.sonido : null
    function acallar() {
        if (!sonido) return
        const antes = Number(Studio.uiValor("equipo.iglesias.volumenAvisos", 0))
        const ahora = Number(sonido.ajustes.volumen)
        if (quieto && ahora > 0) {
            Studio.uiGuardar("equipo.iglesias.volumenAvisos", ahora)
            sonido.ponerAjustesUi({ volumen: 0 })
        } else if (!quieto && antes > 0) {
            sonido.ponerAjustesUi({ volumen: antes })
            Studio.uiGuardar("equipo.iglesias.volumenAvisos", 0)
        }
    }
    onQuietoChanged: acallar()
    Component.onCompleted: { acallar(); abierto = enCurso }

    Vacio {
        visible: raiz.orden.length === 0
        texto: qsTr("Todavía no hay cantos ni lecturas para hoy. Cargalos en «Preparar», en el paso «Música».")
    }

    // --- Lo que hace falta sin buscarlo ---------------------------------------------------------
    GridLayout {
        visible: raiz.orden.length > 0
        enabled: !raiz.quieto
        opacity: enabled ? 1 : 0.4
        Layout.fillWidth: true
        columns: 2; columnSpacing: 8; rowSpacing: 8
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 44; letra: 14; aire: 12
            text: qsTr("Repetir estrofa"); enabled: raiz.lugar >= 0 && !!raiz.actual.parte
            onClicked: raiz.hacer("repetir")
        }
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 44; letra: 14; aire: 12
            text: qsTr("Estribillo"); enabled: raiz.lugar >= 0 && raiz.orden[raiz.lugar].partes.some(p => p.clase === "estribillo")
            onClicked: raiz.hacer("estribillo")
        }
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 44; letra: 14; aire: 12
            text: qsTr("Anterior"); enabled: raiz.lugar >= 0 && !!raiz.actual.parte
            onClicked: raiz.hacer("anterior")
        }
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 44; letra: 14; aire: 12
            text: qsTr("Quitar la letra"); enabled: raiz.vista.visible === true
            onClicked: raiz.hacer("quitarLetra")
        }
    }

    // --- El orden de hoy ------------------------------------------------------------------------
    ListView {
        id: lista
        visible: count > 0
        enabled: !raiz.quieto
        opacity: enabled ? 1 : 0.4
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 80
        clip: true
        spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        // La cantidad y no la lista: al pasar de estrofa no se rearma nada y no salta donde se está leyendo.
        model: raiz.orden.length
        delegate: Column {
            id: fila
            required property int index
            readonly property var item: raiz.orden[index] || ({ partes: [] })
            readonly property bool ahora: index === raiz.lugar
            readonly property bool abierta: raiz.abierto === item.id
            width: lista.width
            spacing: 4
            Rectangle {
                width: parent.width; height: Math.max(48, titulo.implicitHeight + 16); radius: 12
                color: fila.ahora ? Theme.velo(0.12) : ratonTitulo.containsMouse ? Theme.velo(0.08) : "transparent"
                activeFocusOnTab: true
                border { width: activeFocus ? 2 : 0; color: Theme.text }
                Accessible.role: Accessible.Button
                Accessible.name: fila.item.titulo || ""
                Accessible.onPressAction: abrir()
                Keys.onReturnPressed: abrir()
                function abrir() { raiz.abierto = fila.abierta ? "" : fila.item.id }
                Column {
                    id: titulo
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
                    Text {
                        width: parent.width; elide: Text.ElideRight
                        text: (fila.index + 1) + ". " + (fila.item.titulo || "")
                        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                    }
                    Text {
                        width: parent.width; elide: Text.ElideRight
                        visible: text !== ""
                        text: fila.item.tipo === "canto" && fila.item.partes.length === 0 ? qsTr("Sin letra cargada")
                              : [fila.item.cita, fila.item.quien, fila.item.quieto ? qsTr("en silencio") : ""].filter(x => !!x).join(" · ")
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                }
                MouseArea { id: ratonTitulo; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parent.abrir() }
            }
            // Un momento o una lectura sin texto también se empiezan de acá.
            GlassButton {
                visible: fila.abierta && fila.item.partes.length === 0 && !fila.ahora
                x: 12
                text: fila.item.quieto ? qsTr("Empezar el silencio") : fila.item.tipo === "lectura" ? qsTr("Mostrar quién lee") : qsTr("Ir a este momento")
                onClicked: raiz.hacer("mostrar", { item: fila.item.id })
            }
            Repeater {
                model: fila.abierta ? fila.item.partes.length : 0
                delegate: Rectangle {
                    id: parte
                    required property int index
                    readonly property var p: fila.item.partes[index] || ({ texto: "" })
                    readonly property bool seVe: fila.ahora && raiz.actual.parte === p.id
                    readonly property color letra: seVe && raiz.vista.visible ? Theme.sobre(Theme.destacado) : Theme.text
                    // «Estrofa 2» se escribe una vez aunque la estrofa se reparta en varias pantallas.
                    readonly property bool empieza: index === 0 || fila.item.partes[index - 1].estrofa !== p.estrofa || fila.item.partes[index - 1].clase !== p.clase
                    function mostrar() { raiz.hacer("mostrar", { item: fila.item.id, parte: p.id }) }
                    x: 8
                    width: fila.width - 8
                    height: cuerpo.implicitHeight + 16
                    radius: 10
                    color: seVe && raiz.vista.visible ? Theme.destacado : raton.containsMouse ? Theme.velo(0.10) : Theme.velo(0.04)
                    border { width: activeFocus || (seVe && !raiz.vista.visible) ? 2 : 0; color: activeFocus ? Theme.text : Theme.destacado }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: raiz.nombreDe(p) + " " + p.texto
                    Accessible.onPressAction: mostrar()
                    Keys.onReturnPressed: mostrar()
                    Column {
                        id: cuerpo
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8; leftMargin: 12 }
                        Text {
                            visible: parte.empieza && text !== ""
                            text: raiz.nombreDe(parte.p)
                            color: parte.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 12; weight: Font.Bold }
                        }
                        Text {
                            width: parent.width; wrapMode: Text.WordWrap
                            text: parte.p.texto; textFormat: Text.PlainText
                            color: parte.letra; font { family: Theme.font; pixelSize: 14 }
                        }
                    }
                    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parte.mostrar() }
                }
            }
        }
    }

    // --- Qué hace el próximo toque, y el silencio -------------------------------------------------
    Rectangle {
        visible: raiz.orden.length > 0 && !raiz.quieto
        Layout.fillWidth: true
        implicitHeight: 62; radius: 16
        readonly property bool puede: raiz.viene.que !== "fin"
        color: puede ? Theme.destacado : Theme.velo(0.06)
        scale: ratonSigue.pressed ? 0.98 : 1
        activeFocusOnTab: puede
        border { width: activeFocus ? 2 : 0; color: Theme.text }
        readonly property color letra: puede ? Theme.sobre(Theme.destacado) : Theme.textDim
        Accessible.role: Accessible.Button
        Accessible.name: primero.text + " " + segundo.text
        Accessible.onPressAction: raiz.hacer("siguiente")
        Keys.onReturnPressed: raiz.hacer("siguiente")
        Column {
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 16; rightMargin: 16 }
            Text {
                id: primero
                width: parent.width; elide: Text.ElideRight
                text: raiz.viene.que === "limpiar" ? qsTr("Sacar la letra") : raiz.viene.que === "fin" ? qsTr("No queda nada por mostrar")
                      : raiz.viene.otro ? qsTr("Sigue: %1").arg(raiz.viene.titulo) : qsTr("Sigue")
                color: parent.parent.letra; font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
            }
            Text {
                id: segundo
                width: parent.width; elide: Text.ElideRight
                visible: text !== ""
                text: raiz.viene.que === "limpiar" ? qsTr("Terminó el canto o la lectura") : raiz.viene.texto || ""
                color: parent.parent.letra; opacity: 0.9; font { family: Theme.font; pixelSize: 14 }
            }
        }
        MouseArea { id: ratonSigue; anchors.fill: parent; enabled: parent.puede; cursorShape: Qt.PointingHandCursor; onClicked: raiz.hacer("siguiente") }
    }
    Rectangle {
        id: silencio
        visible: !!raiz.oficio
        Layout.fillWidth: true
        implicitHeight: textos.implicitHeight + 24; radius: 16
        color: raiz.quieto ? Theme.text : "transparent"
        border { width: 2; color: Theme.text }
        activeFocusOnTab: true
        readonly property color letra: raiz.quieto ? Theme.bg : Theme.text
        function cambiar() { raiz.hacer("silencio", { si: !raiz.quieto }) }
        Accessible.role: Accessible.Button
        Accessible.name: titSilencio.text
        Accessible.onPressAction: cambiar()
        Keys.onReturnPressed: cambiar()
        Column {
            id: textos
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 16; rightMargin: 16 }
            spacing: 2
            Text {
                id: titSilencio
                width: parent.width; wrapMode: Text.WordWrap
                text: raiz.quieto ? qsTr("En silencio. Tocá para terminarlo") : qsTr("Silencio")
                color: silencio.letra; font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap
                text: raiz.quieto ? qsTr("La pantalla quedó limpia y los avisos de esta computadora no suenan. La cámara y el micrófono siguen saliendo.")
                                  : qsTr("Saca las letras y calla los avisos")
                color: silencio.letra; opacity: 0.85; font { family: Theme.font; pixelSize: 13 }
            }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: silencio.cambiar() }
    }
}
