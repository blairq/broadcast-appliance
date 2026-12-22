// Tarjeta de vidrio del dashboard (solo presentacion).
//
// - Vidrio: desenfoca lo que hay DETRAS (el `backdrop`) con MultiEffect.
// - Se mueve arrastrando el encabezado y cambia de tamaño desde la esquina.
// - Al soltar, pide al modelo el lugar ajustado (grilla + imanes) y anima con
//   un resorte hacia ahi: el efecto "stick".
// - La posicion vive en el modelo (fracciones del area); aca solo se dibuja.
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import BA

// FocusScope y no Item: asi el foco ENTRA a la tarjeta y cae en su contenido,
// que es quien tiene las teclas. Con un Item pelado el foco se quedaba en el
// marco y las flechas no llegaban a ningun lado. Ademas `activeFocus` pasa a
// decir «el teclado esta adentro de esta tarjeta», que es lo que pinta el borde.
FocusScope {
    id: card

    property Item area          // contenedor del dashboard (coordenadas)
    property Item backdrop      // lo que se ve detras (para el vidrio)
    property Item ghost         // guia de encaje compartida
    property point backdropOffset: Qt.point(0, 0) // posicion del area dentro del backdrop
    property int cardId: 0
    property real fx: 0
    property real fy: 0
    property real fw: 0.25
    property real fh: 0.25
    property string title: ""
    property string subtitle: ""
    property bool closable: true
    property alias headerExtra: extraSlot.data
    /// Lo que va pegado al título (p. ej. el «⠿» con las opciones de la tarjeta, para no
    /// gastar ancho en botones): lo da el contenido de la tarjeta (`accionesTitulo`).
    property Component accionesTitulo: null
    default property alias content: body.data

    property bool moving: dragHandler.active || resizeArea.pressed
    // En el tablero web (Theme.web) la tarjeta es compacta: esquinas chicas, márgenes chicos y
    // el título escondido en una barrita que se muestra al pasar el mouse o tocar la tarjeta.
    readonly property bool compacta: Theme.web
    readonly property int radio: compacta ? 6 : Theme.radius
    // En una pantalla táctil no hay «mouse encima»: tocar la tarjeta muestra su barra un rato.
    Timer { id: tituloTocado; interval: 2500 }

    x: area ? fx * area.width : 0
    y: area ? fy * area.height : 0
    width: area ? fw * area.width : 0
    height: area ? fh * area.height : 0

    // "Stick": al soltar, resorte hacia el lugar ajustado.
    Behavior on x { enabled: !card.moving; SpringAnimation { spring: 4.5; damping: 0.32; epsilon: 0.3 } }
    Behavior on y { enabled: !card.moving; SpringAnimation { spring: 4.5; damping: 0.32; epsilon: 0.3 } }
    Behavior on width { enabled: !card.moving; SpringAnimation { spring: 4.5; damping: 0.35; epsilon: 0.3 } }
    Behavior on height { enabled: !card.moving; SpringAnimation { spring: 4.5; damping: 0.35; epsilon: 0.3 } }

    signal closeRequested()

    function proposal() {
        return Studio.dashboard.snap(cardId, x / area.width, y / area.height,
                                     width / area.width, height / area.height,
                                     area.width / Math.max(1, area.height))
    }
    function showGhost() {
        const r = proposal()
        ghost.x = r.x * area.width; ghost.y = r.y * area.height
        ghost.width = r.width * area.width; ghost.height = r.height * area.height
        ghost.visible = true
    }
    function commit() {
        ghost.visible = false
        const r = proposal()
        Studio.dashboard.setCardRect(cardId, r.x, r.y, r.width, r.height)
        // Vuelve a atar la geometria al modelo (el arrastre rompio el binding).
        x = Qt.binding(() => fx * area.width)
        y = Qt.binding(() => fy * area.height)
        width = Qt.binding(() => fw * area.width)
        height = Qt.binding(() => fh * area.height)
    }

    /// Sin el vidrio (Configuración → Apariencia, o «Interfaz liviana»): un rectángulo casi
    /// opaco. Los efectos NO SE CREAN (Loader), no se esconden: con visible: false el
    /// ShaderEffectSource igual volvería a dibujar el fondo entero en cada cuadro, por cada
    /// tarjeta. En el tablero web no hay ajuste (es del equipo): va como siempre.
    readonly property bool vidrio: Theme.web || Studio.modulos.efectos
    /// Cuándo se renueva lo que se ve a través del vidrio: un Timer de la página, el mismo para todas.
    property Timer pulsoVidrio: null

    // --- Sombra suave (MultiEffect: Qt 6.6 no tiene RectangularShadow) ------
    Loader {
        anchors.fill: parent
        active: card.vidrio
        sourceComponent: Item {
            Rectangle { id: shadowSrc; anchors.fill: parent; radius: card.radio; color: "black"; visible: false }
            MultiEffect {
                anchors.fill: shadowSrc
                source: shadowSrc
                autoPaddingEnabled: true
                shadowEnabled: true
                shadowBlur: card.moving ? 1.0 : 0.7
                shadowVerticalOffset: card.moving ? 18 : 8
                shadowColor: Qt.rgba(0, 0, 0, card.moving ? 0.6 : 0.45)
                opacity: 0.9
            }
        }
    }

    // --- Vidrio: desenfoque de lo que hay detras ------------------------------
    Item {
        id: glass
        anchors.fill: parent
        scale: card.moving ? 1.015 : 1.0
        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

        Loader {
            anchors.fill: parent
            active: card.vidrio
            sourceComponent: Item {
                ShaderEffectSource {
                    id: behind
                    anchors.fill: parent
                    sourceItem: card.backdrop
                    sourceRect: Qt.rect(card.x + card.backdropOffset.x, card.y + card.backdropOffset.y, card.width, card.height)
                    visible: false
                    // En vivo, cada cuadro del video de atrás costaba DOS dibujos de la ventana entera: el
                    // del video y, en el siguiente, el del vidrio con la copia nueva. Desenfocado, alcanza
                    // con unas pocas veces por segundo; todas las tarjetas en el mismo dibujo (pulsoVidrio).
                    live: card.moving
                }
                Connections {
                    target: card.pulsoVidrio
                    function onTriggered() { behind.scheduleUpdate() }
                }
                Rectangle { id: mask; anchors.fill: parent; radius: card.radio; visible: false; layer.enabled: true }
                MultiEffect {
                    anchors.fill: parent
                    source: behind
                    blurEnabled: true
                    blur: 1.0
                    blurMax: 56
                    saturation: 0.25
                    brightness: -0.08
                    maskEnabled: true
                    maskSource: mask
                }
            }
        }
        // Sin desenfoque, lo de atrás se leería mezclado con el texto: una base casi opaca.
        Rectangle { anchors.fill: parent; radius: card.radio; visible: !card.vidrio; color: Theme.fondoTarjeta }
        Rectangle {
            anchors.fill: parent
            radius: card.radio
            color: Theme.glassTint
            // EL BORDE DICE QUIEN TIENE EL TECLADO. Una tarjeta que responde a
            // las flechas y no se distingue de las otras es una forma de
            // apretar teclas a ciegas: en vivo eso sale al aire.
            border.color: card.moving ? Qt.rgba(1, 0.55, 0.3, 0.55)
                        : (card.activeFocus ? Theme.accentSoft : Theme.glassBorder)
            border.width: card.activeFocus ? 2 : 1
            gradient: Gradient {
                GradientStop { position: 0.0; color: Theme.glassHighlight }
                GradientStop { position: 0.35; color: Theme.glassTint }
                GradientStop { position: 1.0; color: Qt.rgba(0.02, 0.02, 0.03, 0.55) }
            }
        }
    }

    // --- Encabezado (arrastre): una barra fina que aparece solo con el mouse encima ----
    // El contenido usa toda la tarjeta; el título, sus opciones y la ✕ se ven al pasar el
    // mouse (o mientras se arrastra o se agranda), encima del contenido. Escondida no recibe
    // clics: nada se cierra ni se arrastra sin verlo.
    HoverHandler { id: hoverTarjeta }
    readonly property bool mostrarTitulo: hoverTarjeta.hovered || dragHandler.active || resizeArea.pressed || tituloTocado.running
    Item {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: card.compacta ? 20 : 28
        z: 2
        opacity: card.mostrarTitulo ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        // Esquinas de arriba redondeadas como la tarjeta, las de abajo rectas (Qt 6.6 no tiene
        // topLeftRadius: un rectángulo redondeado y otro recto que tapa su mitad de abajo).
        Item {
            anchors.fill: parent
            opacity: 0.85
            layer.enabled: true // la transparencia, una sola vez sobre los dos (sin franja más oscura)
            Rectangle { anchors.fill: parent; radius: card.radio; color: "#0a0a0d" }
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: Math.min(card.radio, parent.height / 2)
                color: "#0a0a0d"
            }
        }

        Text {
            id: titleText
            anchors { left: parent.left; leftMargin: card.compacta ? 8 : 12; verticalCenter: parent.verticalCenter }
            text: card.title
            color: Theme.textDim
            font { family: Theme.font; pixelSize: 11; weight: Font.DemiBold }
        }
        Loader {
            id: accionesTituloSlot
            active: card.accionesTitulo !== null
            sourceComponent: card.accionesTitulo
            anchors { left: titleText.right; leftMargin: active ? 6 : 0; verticalCenter: titleText.verticalCenter }
            width: active && item ? item.implicitWidth : 0
        }
        Text {
            anchors { left: accionesTituloSlot.right; leftMargin: 8; baseline: titleText.baseline }
            text: card.subtitle
            color: Theme.textFaint
            font { family: Theme.font; pixelSize: 11 }
        }
        Row {
            id: extraSlot
            anchors { right: closeBtn.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
            spacing: 6
        }
        Text {
            id: closeBtn
            visible: card.closable
            anchors { right: parent.right; rightMargin: card.compacta ? 6 : 10; verticalCenter: parent.verticalCenter }
            text: "✕"
            color: closeMa.containsMouse ? Theme.text : Theme.textFaint
            font.pixelSize: 13
            MouseArea { id: closeMa; anchors.fill: parent; anchors.margins: -8; hoverEnabled: true; onClicked: card.closeRequested() }
        }
        DragHandler {
            id: dragHandler
            target: card
            cursorShape: Qt.ClosedHandCursor
            onActiveChanged: {
                if (active) { Studio.dashboard.raise(card.cardId) } else { card.commit() }
            }
            onTranslationChanged: if (active) card.showGhost()
        }
        HoverHandler { cursorShape: Qt.OpenHandCursor }
    }

    // EL FOCO SE TOMA AL TOCAR LA TARJETA, en cualquier lado. Va como handler y
    // no como MouseArea a proposito: un MouseArea encima le robaria el clic a
    // los controles de adentro (los faders del mezclador, los botones), y uno
    // debajo no se enteraria de los clics que caen sobre ellos. El handler ve
    // el toque igual y no se queda con el.
    TapHandler {
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        gesturePolicy: TapHandler.DragThreshold
        onPressedChanged: if (pressed) { card.forceActiveFocus(); if (card.compacta) tituloTocado.restart() }
    }

    // --- Contenido --------------------------------------------------------------
    Item {
        id: body
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: parent.bottom
                  leftMargin: card.compacta ? 6 : 12; rightMargin: card.compacta ? 6 : 12
                  topMargin: card.compacta ? 6 : 10; bottomMargin: card.compacta ? 6 : 12 }
        clip: true
    }

    // --- Esquina de redimensionado ---------------------------------------------
    MouseArea {
        id: resizeArea
        width: 22; height: 22
        anchors { right: parent.right; bottom: parent.bottom }
        cursorShape: Qt.SizeFDiagCursor
        property point start
        property size startSize
        onPressed: (m) => { start = mapToItem(card.area, m.x, m.y); startSize = Qt.size(card.width, card.height) }
        onPositionChanged: (m) => {
            // Con hoverEnabled esto tambien llega SIN el boton apretado: sin este
            // corte la tarjeta se redimensionaba con solo pasar el mouse (con un
            // `start` de un arrastre anterior), y como la esquina va pegada al
            // borde, el cursor quedaba encima otra vez y crecia sola.
            if (!pressed) return
            const p = mapToItem(card.area, m.x, m.y)
            card.width = Math.max(140, startSize.width + p.x - start.x)
            card.height = Math.max(110, startSize.height + p.y - start.y)
            card.showGhost()
        }
        onReleased: card.commit()
        Canvas {
            anchors.fill: parent
            opacity: resizeArea.containsMouse || resizeArea.pressed ? 0.9 : 0.35
            onPaint: {
                const c = getContext("2d"); c.strokeStyle = "#ffffff"; c.lineWidth = 1.5
                c.beginPath(); c.moveTo(width - 6, 8); c.lineTo(8, height - 6); c.moveTo(width - 6, 14); c.lineTo(14, height - 6); c.stroke()
            }
        }
        hoverEnabled: true
    }
}
