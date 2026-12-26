// Muro de video: N fuentes con una distribucion (solo presentacion).
// Lo usan el fondo del dashboard y las ventanas de salida: el mismo video,
// del mismo servicio de frames, sin reabrir nada (sin cortes).
//
// layout: "grid"  cuadricula pareja
//         "focus" la primera grande a la izquierda, el resto en columna
//         "pip"   la primera a pantalla completa, el resto en miniatura
//         "row"   todas en fila
//         "control" las dos primeras grandes arriba (programa y preview), el resto
//                   en cuadrícula abajo: el multiview de un control de estudio
//
// Estilo (el multiview lo usa): `fondo` es el color de la separación, `borde` y
// `colorBorde` el marco de cada cuadro. `escala` multiplica separación, borde y
// nombres: se dan en píxeles de un multiview de 1920 de ancho y se ven igual en
// la vista previa chica y en un monitor grande.
import QtQuick
import BA

Item {
    id: wall
    property var keys: []
    property string layout: "grid"
    property int fillMode: VideoItem.Cover
    property bool labels: false
    property real gap: 0
    property color fondo: "transparent"
    property real borde: 0
    property color colorBorde: Theme.textoEnVideo
    property real tamEtiqueta: 11
    property real escala: 1
    /// Grosor del tally y del aviso «sin señal» (px a 1920, con `escala`); -1 = automático (el de siempre).
    property real grosorTally: -1
    function grosor(item) {
        return wall.grosorTally >= 0 ? Math.max(1, wall.grosorTally * wall.escala)
                                     : Math.max(3, Math.min(item.width, item.height) / 90)
    }
    readonly property real g: gap * escala
    /// Tally (rojo al aire, verde armada), vúmetro y cuenta regresiva de medios por celda (T38).
    /// Las marcas de operador (sin señal, tally, vúmetro, cuenta regresiva). Apagadas en lo que ve el público.
    property bool operador: true
    property bool tally: operador
    property bool vumetros: operador
    // Los picos de las fuentes (los avisa el modelo del mezclador cuando se mueven).
    readonly property var picos: wall.vumetros && Studio.mixer ? Studio.mixer.picos : ({})
    // Los vúmetros del muro se miden solo mientras se ven (Studio.niveles, por vista).
    Suscripcion { objetivo: Studio.niveles; activa: wall.vumetros && wall.visible }

    /// La fuente del programa que muestra la celda (para el tally y el nivel).
    function fuenteDe(key) {
        if (key.startsWith("entrada:")) return key.slice(8)
        if (key.startsWith("guest:")) return "Invitado " + key.slice(6)
        return ""
    }

    readonly property int n: keys ? keys.length : 0

    // La separación: el color que se ve entre los cuadros (y alrededor).
    Rectangle { anchors.fill: parent; color: wall.fondo; visible: wall.fondo.a > 0; z: -1 }

    function rectFor(i) {
        const W = width, H = height, g = wall.g
        if (n <= 1) return Qt.rect(0, 0, W, H)
        if (layout === "focus") {
            const bigW = W * 0.72
            if (i === 0) return Qt.rect(0, 0, bigW - g / 2, H)
            const h = (H - g * (n - 2)) / (n - 1)
            return Qt.rect(bigW + g / 2, (i - 1) * (h + g), W - bigW - g / 2, h)
        }
        if (layout === "pip") {
            if (i === 0) return Qt.rect(0, 0, W, H)
            const pw = W * 0.24, ph = pw * 9 / 16, m = Math.max(12, W * 0.015)
            return Qt.rect(W - m - pw, H - m - (i) * (ph + m), pw, ph)
        }
        if (layout === "control") {
            const top = Math.min(2, n), Ht = (H - g) * 0.58
            if (i < top) {
                const w = (W - g * (top - 1)) / top
                return Qt.rect(i * (w + g), 0, w, Ht)
            }
            const m = n - top, cols = m <= 4 ? Math.max(1, m) : Math.ceil(Math.sqrt(m * 2))
            const rows = Math.ceil(m / cols)
            const cw = (W - g * (cols - 1)) / cols, ch = (H - Ht - g - g * (rows - 1)) / rows
            const k = i - top
            return Qt.rect((k % cols) * (cw + g), Ht + g + Math.floor(k / cols) * (ch + g), cw, ch)
        }
        if (layout === "row") {
            const w = (W - g * (n - 1)) / n
            const h = Math.min(H, w * 9 / 16)
            return Qt.rect(i * (w + g), (H - h) / 2, w, h)
        }
        // grid
        const cols = Math.ceil(Math.sqrt(n))
        const rows = Math.ceil(n / cols)
        const cw = (W - g * (cols - 1)) / cols, ch = (H - g * (rows - 1)) / rows
        return Qt.rect((i % cols) * (cw + g), Math.floor(i / cols) * (ch + g), cw, ch)
    }

    Repeater {
        model: wall.keys
        delegate: Item {
            required property string modelData
            required property int index
            readonly property rect r: wall.rectFor(index)
            x: r.x; y: r.y; width: r.width; height: r.height
            // Una entrada o una escena que no está al aire manda cuadros solo si alguien la
            // mira (FrameService::usar): este cuadro la pide mientras existe.
            Suscripcion {
                objetivo: Studio.frames; que: modelData
                activa: modelData.startsWith("entrada:") || modelData.startsWith("escena:")
            }
            z: (wall.layout === "pip" && index > 0) ? 1 : 0
            // Transicion suave al cambiar la distribucion.
            Behavior on x { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            Behavior on y { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            Behavior on width { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
            Behavior on height { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }

            Rectangle { anchors.fill: parent; color: Theme.cajaDeVideo }
            VideoItem { anchors.fill: parent; source: modelData; fillMode: wall.fillMode }
            // Sin señal: borde rojo titilante y el cartel (solo acá, nunca al aire).
            Rectangle {
                readonly property bool sin: modelData.startsWith("entrada:") && Studio.sinSenal.indexOf(modelData.slice(8)) >= 0
                visible: sin && wall.operador
                anchors.fill: parent; color: "transparent"
                border { color: Theme.live; width: wall.grosorTally >= 0 ? wall.grosor(parent) : 3 }
                opacity: lateSin.valor
                Latido { id: lateSin; running: parent.visible; interval: 450 }
                // Arriba, no al centro: al centro está el texto de la placa de la entrada.
                Rectangle {
                    anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 8 }
                    radius: Theme.redondeo(6); width: sinTxt.implicitWidth + 16; height: sinTxt.implicitHeight + 6
                    color: Theme.sobreVideo(0.6)
                    Text { id: sinTxt; anchors.centerIn: parent; text: qsTr("SIN SEÑAL"); color: Theme.live; font { pixelSize: 16; weight: Font.Black } }
                }
            }
            // Tally: rojo si está al aire en la salida que se maneja, verde si está armada ahí,
            // y con varias salidas el color de otra salida donde esté al aire (el modelo dice
            // cuál: Studio.salidas.tally.borde), con una marca por cada salida que la tiene.
            Rectangle {
                id: marcoTally
                readonly property string f: wall.fuenteDe(modelData)
                // El programa y la armada no llevan borde: ya se sabe qué son (y un borde rojo
                // permanente en el fondo del tablero se confunde con una alarma).
                readonly property string tono: f !== "" ? ((Studio.salidas.tally.borde || {})[f] || "") : ""
                visible: wall.tally && tono !== ""
                anchors.fill: parent; color: "transparent"; z: 2
                border { color: tono !== "" ? tono : "transparent"; width: wall.grosor(parent) }
                Row {
                    anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                    spacing: 4
                    Repeater {
                        model: marcoTally.f !== "" ? ((Studio.salidas.tally.salidas || {})[marcoTally.f] || []) : []
                        delegate: Rectangle {
                            required property var modelData
                            radius: 4; height: 16; width: marcaTxt.implicitWidth + 10
                            color: modelData.color
                            Text { id: marcaTxt; anchors.centerIn: parent; text: modelData.nombre; color: Theme.textoEnVideo
                                   font { pixelSize: 10; weight: Font.DemiBold } }
                        }
                    }
                }
            }
            // El programa de una salida (con varias): el marco y el nombre con su color.
            Rectangle {
                readonly property string tono: (Studio.frames.colores || {})[modelData] || ""
                visible: wall.operador && tono !== ""
                anchors.fill: parent; color: "transparent"; z: 2
                border { color: tono !== "" ? tono : "transparent"; width: Math.max(2, wall.grosor(parent)) }
                Rectangle {
                    anchors { left: parent.left; top: parent.top; margins: 6 }
                    radius: 4; height: 18; width: progTxt.implicitWidth + 12
                    color: parent.tono !== "" ? parent.tono : "transparent"
                    Text { id: progTxt; anchors.centerIn: parent; text: (Studio.frames.rotulos[modelData] || modelData.replace(/^(entrada|escena):/, "")); color: Theme.textoEnVideo
                           font { pixelSize: 11; weight: Font.DemiBold } }
                }
            }
            // Vúmetro de la fuente (si tiene audio).
            Rectangle {
                id: vum
                readonly property string f: wall.fuenteDe(modelData)
                readonly property real db: f !== "" && wall.picos[f] !== undefined ? wall.picos[f] : -100
                visible: wall.vumetros && f !== "" && db > -90
                anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 6 }
                width: 6; radius: 3; z: 3
                color: Theme.sobreVideo(0.5)
                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: parent.height * Math.max(0, Math.min(1, (vum.db + 60) / 60))
                    radius: 3
                    color: vum.db > -3 ? Theme.alarmaMal : vum.db > -12 ? Theme.amber : Theme.ok
                }
            }
            // Cuenta regresiva del medio que está al aire (roja en los últimos 10 s).
            Rectangle {
                readonly property var m: (Studio.salidas.mediosAlAire || []).find(x => x.fuente === wall.fuenteDe(modelData) ||
                                                                          (modelData === "program" && (Studio.salidas.mediosAlAire || []).length > 0))
                visible: !!m && wall.operador
                anchors { right: parent.right; top: parent.top; margins: 8 }
                radius: Theme.redondeo(8); height: 30; width: cuenta.implicitWidth + 16; z: 3
                color: m ? Theme.colorDeEstado(m.estado, Theme.sobreVideo(0.6)) : Theme.sobreVideo(0.6)
                Text {
                    id: cuenta
                    anchors.centerIn: parent
                    readonly property int r: parent.m ? parent.m.restante_s : 0
                    text: "−" + Theme.mmss(r)
                    color: Theme.textoEnVideo; font.pixelSize: 16; font.weight: Font.DemiBold; font.family: Theme.mono
                }
            }
            // El marco de cada cuadro (multiview).
            Rectangle {
                visible: wall.borde > 0
                anchors.fill: parent; color: "transparent"; z: 1
                border { color: wall.colorBorde; width: Math.max(1, wall.borde * wall.escala) }
            }
            Rectangle {
                visible: wall.layout === "pip" && index > 0
                anchors.fill: parent; color: "transparent"
                border { color: Theme.velo(0.35); width: 1 }
            }
            Rectangle {
                visible: wall.labels
                anchors { left: parent.left; bottom: parent.bottom; margins: 8 }
                radius: Theme.redondeo(8); height: lbl.implicitHeight + 8; width: lbl.implicitWidth + 16; z: 3
                color: Theme.sobreVideo(0.55)
                Text { id: lbl; anchors.centerIn: parent; text: (Studio.frames.rotulos[modelData] || modelData.replace(/^(entrada|escena):/, "")); color: Theme.textoEnVideo
                       font.pixelSize: Math.max(9, wall.tamEtiqueta * wall.escala) }
            }
        }
    }
}
