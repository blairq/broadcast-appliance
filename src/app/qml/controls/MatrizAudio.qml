// La matriz de mezcla: fuentes (a la salida de sus filtros) × buses.
//
// Como una consola real que se maneja con el mouse: cada cruce es una tecla
// que se enciende con el color de su bus; al pasar por una fuente o por un
// bus se iluminan TODOS sus caminos —la fila, las columnas a las que llega y
// el cable de luz entre medio— y el resto de la consola se apaga un poco.
//
// Pistas de la grabación multipista: el cruce es la asignación nativa (sin retardo). Buses
// virtuales: el cruce pasa por nuestra mezcla (~25 ms) y, si se le activan
// los ajustes (clic derecho), tiene nivel, pan y mute. Ver audio/Matriz.hpp.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Item {
    id: mx
    readonly property var mz: Studio.matriz
    // Las filas: un MODELO (audio/Matriz: una fila por fuente, con sus cruces en el rol
    // `cruces`). Avisa por fila: un cruce que cambia redibuja su fila, no la matriz entera
    // (antes era un arreglo que se rearmaba con cada foto del motor: con muchos invitados,
    // todos los delegados de nuevo y la interfaz trabada).
    readonly property var filas: mz ? mz.filas : null
    readonly property int nFilas: filas ? filas.count : 0
    // Las pistas 2-6 (las de la grabación multipista) van plegadas por
    // defecto: se ve solo la 1 (Programa). Se despliegan con el «+5» de su cabecera.
    // (Se guarda con la Matriz, en la carpeta portable: no en las preferencias del sistema.)
    readonly property bool pistasPlegadas: !mz || mz.pistasPlegadas
    readonly property var cols: mz ? mz.columnas.filter(c => !(pistasPlegadas && c.tipo === "pista" && c.indice > 0)) : []
    readonly property var med: mz ? mz.medidores : ({})
    // {bus: última fila que le manda}: lo arma la Matriz (no se recorren las filas acá).
    readonly property var ultimasFilas: mz ? mz.ultimasFilas : ({})
    property string msg: ""

    // Lo que está bajo el puntero (fuente o bus) y lo que se ilumina por eso.
    property string hFila: ""
    property string hBus: ""
    readonly property bool hayHover: hFila !== "" || hBus !== ""
    // De la fila bajo el puntero: sus cruces y su lugar. Los pone la fila misma (un Binding
    // a su rol), así las columnas se iluminan sin recorrer las demás filas.
    property var hCruces: ({})
    property int hIdx: -1

    // Compacta: en el desplegable del Mezclador (entran más filas a la vista).
    property bool compacta: false
    readonly property int celda: compacta ? 36 : 46
    readonly property int anchoFila: compacta ? 190 : 230
    readonly property int altoCab: compacta ? 96 : 140

    // Mide mientras esta vista se ve (por vista: la de la página Audio y la del
    // Mezclador no se apagan una a la otra).
    Suscripcion { objetivo: mx.mz; activa: mx.visible }

    // ¿Está activo el cruce `b` en estos cruces (los de una fila)?
    function onEn(cr, b) { const c = cr ? cr[b] : undefined; return !!(c && c.activo) }
    function colorBus(c) {
        if (!c) return Theme.accent
        if (c.tipo === "pista") return c.indice === 0 ? Theme.canalPrograma : Theme.canalPista
        if (c.tipo === "salida") return Theme.canalSalida
        if (c.tipo === "escucha") return Theme.canalEscucha
        if (c.tipo === "fisica") return Theme.canalEquipo
        return Theme.canalEntrada
    }
    // Índices de las columnas (una vez por cambio de las columnas): cada cruce los lee en O(1).
    readonly property var idxColDe: { const r = {}; for (let i = 0; i < cols.length; ++i) r[cols[i].id] = i; return r }
    function idxCol(id) { const v = idxColDe[id]; return v === undefined ? -1 : v }
    function colLit(b) { return b === hBus || (hFila !== "" && onEn(hCruces, b)) }
    // Hasta dónde llega el cable de una columna (la última fila que le manda). El de una
    // fila lo sabe la fila (fila.ultimaCol, de su rol).
    function ultimaFila(b) { const v = ultimasFilas[b]; return v === undefined ? -1 : v }
    function db(k) { const v = med[k]; return v === undefined ? -100 : v }

    // --- Medidor LED (segmentos, como los de una consola) -------------------------------
    // Un solo nodo de la GPU (Vumetro por segmentos), no un Rectangle por segmento:
    // con veinte filas y columnas a 20 Hz eran cientos de bindings por cuadro.
    component Led: Vumetro {
        property real db: -100
        property bool vertical: false
        property int segs: 14
        canales: 1
        horizontal: !vertical
        segmentos: segs
        minDb: -60; maxDb: 0; amarilloDb: -18; rojoDb: -6
        picoL: db
        implicitWidth: vertical ? 6 : 90
        implicitHeight: vertical ? 70 : 6
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // --- Barra de arriba --------------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text { text: qsTr("Matriz de mezcla"); color: Theme.text; font { pixelSize: 17; weight: Font.DemiBold } }
            // Lo que no quedaba claro: la matriz elige A DÓNDE VA cada entrada (las salidas son
            // las columnas). Lo que entra y cómo se procesa es de la entrada y de su rack.
            Text {
                Layout.fillWidth: true
                text: qsTr("Filas: lo que entrega cada entrada (ya con su rack) · Columnas: las salidas · Un cruce manda esa entrada a esa salida")
                color: Theme.textFaint; font.pixelSize: 11; elide: Text.ElideRight
            }
            Row {
                spacing: 14
                // En ventanas angostas la leyenda se esconde antes que pisar los botones.
                visible: mx.width > 1150
                Repeater {
                    model: [ { c: Theme.canalPrograma, t: qsTr("programa") }, { c: Theme.canalPista, t: qsTr("pistas (nativo, sin retardo)") },
                             { c: Theme.canalSalida, t: qsTr("salida virtual") }, { c: Theme.canalEntrada, t: qsTr("entrada virtual (~25 ms)") } ]
                    delegate: Row {
                        required property var modelData
                        spacing: 5
                        Rectangle { width: 10; height: 10; radius: 5; color: modelData.c; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: modelData.t; color: Theme.textDim; font.pixelSize: 11 }
                    }
                }
            }
            GlassButton { compact: true; text: qsTr("+ Entrada virtual"); activeColor: Theme.canalEntrada; active: true; onClicked: entradaPop.open() }
            GlassButton { compact: true; text: qsTr("+ Salida virtual"); activeColor: Theme.canalSalida; active: true; onClicked: salidaPop.open() }
            GlassButton {
                compact: true; icon: "🔌"; text: qsTr("Equipo")
                active: !!mx.mz && mx.mz.mostrarEquipo; activeColor: Theme.canalEquipo
                onClicked: equipoPop.open()
                ToolTip.visible: hovered; ToolTip.delay: 400
                ToolTip.text: qsTr("Las entradas y salidas de lo que está enchufado (bocinas, monitores con audio, placas USB): mostrarlas u ocultarlas, todas o una por una.")
            }
        }
        Text {
            visible: mx.msg !== ""
            text: mx.msg; color: Theme.live; font.pixelSize: 12
        }

        // --- La consola ---------------------------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            // Un panel oscuro con una luz de arriba, como el frente de una consola.
            gradient: Gradient {
                GradientStop { position: 0; color: Theme.paletaAlterna }
                GradientStop { position: 1; color: Theme.paletaBase }
            }
            border.color: Theme.glassBorder
            clip: true

            Flickable {
                id: fl
                anchors { fill: parent; margins: 14 }
                contentWidth: mx.anchoFila + mx.cols.length * mx.celda + 20
                contentHeight: mx.altoCab + mx.nFilas * mx.celda + 20
                clip: true
                ScrollBar.horizontal: ScrollBar {}
                ScrollBar.vertical: ScrollBar {}

                // Encabezados de los buses
                Row {
                    x: mx.anchoFila
                    Repeater {
                        model: mx.cols
                        delegate: Item {
                            id: cab
                            required property var modelData
                            required property int index
                            readonly property color col: mx.colorBus(modelData)
                            readonly property bool lit: mx.colLit(modelData.id)
                            width: mx.celda
                            height: mx.altoCab
                            opacity: mx.hayHover && !lit ? 0.35 : 1
                            Behavior on opacity { NumberAnimation { duration: 140 } }
                            Rectangle {
                                anchors { fill: parent; margins: 3; bottomMargin: 6 }
                                radius: Theme.redondeo(10)
                                color: cab.lit ? Qt.alpha(cab.col, 0.22) : Theme.velo(0.04)
                                border.color: cab.lit ? cab.col : Theme.velo(0.08)
                                Behavior on color { ColorAnimation { duration: 140 } }
                                // Franja de color arriba, como la tira de un canal.
                                Rectangle { anchors { left: parent.left; right: parent.right; top: parent.top; margins: 4 } height: 4; radius: 2; color: cab.col }
                                Text {
                                    anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 12 }
                                    text: cab.modelData.tipo === "pista" ? String(cab.modelData.indice + 1)
                                        : cab.modelData.tipo === "escucha" ? "🎧"
                                        : cab.modelData.tipo === "fisica" ? "🔈"
                                        : cab.modelData.tipo === "salida" ? "OUT" : "IN"
                                    color: cab.col; font { pixelSize: 11; weight: Font.Bold; family: Theme.mono }
                                }
                                Led {
                                    anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: mx.compacta ? 26 : 30 }
                                    vertical: true; width: 10; height: mx.compacta ? 34 : 62; segs: mx.compacta ? 10 : 16
                                    db: mx.db("bus:" + cab.modelData.id)
                                }
                            }
                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                onEntered: mx.hBus = cab.modelData.id
                                onExited: if (mx.hBus === cab.modelData.id) mx.hBus = ""
                                onClicked: { busPop.bus = cab.modelData; busPop.open() }
                                ToolTip.visible: containsMouse
                                ToolTip.delay: 250
                                ToolTip.text: cab.modelData.nombre +
                                    (cab.modelData.tipo === "escucha" ? "\n" + qsTr("→ %1\nlos auriculares del operador: nunca al aire").arg(cab.modelData.dispositivoNombre)
                                     : cab.modelData.tipo === "fisica" ? "\n" + qsTr("salida del equipo\nmezcla propia (~25 ms)")
                                     : cab.modelData.tipo === "pista" ? "\n" + (cab.modelData.uso ? cab.modelData.uso : qsTr("libre")) + "\n" + qsTr("nativo: sin retardo")
                                     : cab.modelData.tipo === "salida" ? "\n→ " + (cab.modelData.dispositivoNombre || qsTr("sin dispositivo"))
                                     : "\n" + qsTr("vuelve como entrada: «%1»").arg(cab.modelData.nombre))
                            }
                            // En Programa: desplegar o plegar las pistas 2-6.
                            Rectangle {
                                visible: cab.modelData.tipo === "pista" && cab.modelData.indice === 0
                                anchors { right: parent.right; top: parent.top; rightMargin: 1; topMargin: 1 }
                                width: 22; height: 16; radius: 8
                                color: plegar.containsMouse ? Theme.canalPista : Qt.alpha(Theme.amber, 0.25)
                                border.color: Theme.canalPista
                                Text {
                                    anchors.centerIn: parent
                                    text: mx.pistasPlegadas ? "+5" : "−"
                                    color: plegar.containsMouse ? Theme.cajaDeVideo : Theme.canalPista
                                    font { pixelSize: 9; weight: Font.Bold }
                                }
                                MouseArea {
                                    id: plegar
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: mx.mz.pistasPlegadas = !mx.pistasPlegadas
                                    ToolTip.visible: containsMouse
                                    ToolTip.delay: 250
                                    ToolTip.text: mx.pistasPlegadas
                                        ? qsTr("Mostrar las pistas 2 a 6 (las de la grabación multipista)")
                                        : qsTr("Plegar las pistas 2 a 6")
                                }
                            }
                        }
                    }
                }
                // Nombres de los buses (fila aparte, legibles)
                Row {
                    x: mx.anchoFila
                    y: mx.altoCab - 28
                    Repeater {
                        model: mx.cols
                        delegate: Text {
                            required property var modelData
                            width: mx.celda
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.nombre
                            elide: Text.ElideRight
                            color: mx.colLit(modelData.id) ? mx.colorBus(modelData) : Theme.textDim
                            font.pixelSize: 10
                            opacity: mx.hayHover && !mx.colLit(modelData.id) ? 0.35 : 1
                        }
                    }
                }

                // Filas: fuente + cruces
                Column {
                    y: mx.altoCab
                    Repeater {
                        model: mx.filas
                        delegate: Row {
                            id: fila
                            // Los roles de su fila (audio/Matriz: el modelo avisa por fila).
                            required property string nombre
                            required property bool esVirtual
                            required property var cruces
                            required property int index
                            function on(b) { const c = cruces[b]; return !!(c && c.activo) }
                            readonly property bool lit: nombre === mx.hFila || (mx.hBus !== "" && on(mx.hBus))
                            // Hasta dónde llega su cable (la última columna visible a la que va):
                            // con sus cruces, sin mirar las demás filas.
                            readonly property int ultimaCol: {
                                let u = -1
                                for (let i = 0; i < mx.cols.length; ++i) if (fila.on(mx.cols[i].id)) u = i
                                return u
                            }
                            // Bajo el puntero: le pasa a la matriz sus cruces y su lugar.
                            Binding { when: mx.hFila === fila.nombre; target: mx; property: "hCruces"; value: fila.cruces; restoreMode: Binding.RestoreNone }
                            Binding { when: mx.hFila === fila.nombre; target: mx; property: "hIdx"; value: fila.index; restoreMode: Binding.RestoreNone }
                            height: mx.celda
                            // La fuente
                            Item {
                                width: mx.anchoFila
                                height: mx.celda
                                opacity: mx.hayHover && !fila.lit ? 0.35 : 1
                                Behavior on opacity { NumberAnimation { duration: 140 } }
                                Rectangle {
                                    anchors { fill: parent; margins: 3; rightMargin: 8 }
                                    radius: Theme.redondeo(10)
                                    color: fila.lit ? Qt.alpha(Theme.accent, 0.16) : Theme.velo(0.035)
                                    border.color: fila.lit ? Theme.accent : Theme.velo(0.07)
                                    Behavior on color { ColorAnimation { duration: 140 } }
                                    RowLayout {
                                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                                        spacing: 8
                                        Rectangle {
                                            visible: fila.esVirtual
                                            width: 8; height: 8; radius: 4; color: Theme.canalEntrada
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3
                                            Text {
                                                Layout.fillWidth: true
                                                text: fila.nombre
                                                elide: Text.ElideRight
                                                color: Theme.text; font.pixelSize: 12
                                            }
                                            Led { Layout.fillWidth: true; Layout.preferredHeight: 8; segs: 24; db: mx.db("fila:" + fila.nombre) }
                                        }
                                    }
                                }
                                MouseArea {
                                    id: maFila
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onEntered: mx.hFila = fila.nombre
                                    onExited: if (mx.hFila === fila.nombre) mx.hFila = ""
                                }
                                ToolTip.visible: maFila.containsMouse
                                ToolTip.delay: 600
                                ToolTip.text: qsTr("«%1»\n"
                                                   + "El vúmetro mide lo que ENTREGA esta entrada: lo que sale de su rack (sus filtros, "
                                                   + "voz a texto…), antes de su volumen. Se mueve aunque no vaya a ninguna salida.\n"
                                                   + "La matriz no cambia lo que entra: decide a qué salidas va (las columnas: el "
                                                   + "programa, las pistas, los auriculares, las salidas del equipo). Lo que entra y "
                                                   + "cómo se procesa se arma en el rack de la entrada.").arg(fila.nombre)
                            }
                            // Los cruces
                            Repeater {
                                model: mx.cols
                                delegate: Item {
                                    id: x0
                                    required property var modelData
                                    required property int index
                                    readonly property string f: fila.nombre
                                    readonly property string b: modelData.id
                                    // El cruce, del rol de su fila (cambia solo si cambió esa fila).
                                    readonly property var c: fila.cruces[b] || ({})
                                    readonly property bool activo: !!c.activo
                                    readonly property color col: mx.colorBus(modelData)
                                    // Tramos del cable de luz que pasan por este cruce.
                                    readonly property bool hTramo:
                                        (mx.hFila === f && index <= fila.ultimaCol) ||
                                        (mx.hBus !== "" && fila.on(mx.hBus) && index <= mx.idxCol(mx.hBus))
                                    readonly property bool vTramo:
                                        (mx.hBus === b && fila.index <= mx.ultimaFila(b)) ||
                                        (mx.hFila !== "" && mx.onEn(mx.hCruces, b) && fila.index <= mx.hIdx)
                                    width: mx.celda
                                    height: mx.celda

                                    // Cable horizontal y vertical (con un halo).
                                    Rectangle {
                                        visible: x0.hTramo
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width; height: 8
                                        color: Qt.alpha(Theme.accent, 0.18)
                                        Rectangle { anchors.centerIn: parent; width: parent.width; height: 2; color: Theme.accent }
                                    }
                                    Rectangle {
                                        visible: x0.vTramo
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 8; height: parent.height
                                        color: Qt.alpha(x0.col, 0.2)
                                        Rectangle { anchors.centerIn: parent; width: 2; height: parent.height; color: x0.col }
                                    }
                                    // Cuánto retardo suma este cruce (los buses virtuales pasan por la mezcla propia).
                                    Text {
                                        visible: x0.activo && (x0.c.retardo_ms || 0) > 0
                                        anchors { right: parent.right; top: parent.top; margins: 1 }
                                        text: "+" + (x0.c.retardo_ms || 0)
                                        color: Theme.amber; font.pixelSize: 8; z: 2
                                    }
                                    // La tecla
                                    Rectangle {
                                        id: tecla
                                        anchors.centerIn: parent
                                        width: x0.activo ? (mx.compacta ? 22 : 26) : (mx.compacta ? 16 : 20)
                                        height: width
                                        radius: width / 2
                                        Behavior on width { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }
                                        color: x0.activo ? x0.col : Theme.paletaBase
                                        border.width: x0.activo ? 0 : 1
                                        border.color: ma.containsMouse ? x0.col : Theme.velo(0.16)
                                        opacity: mx.hayHover && !(fila.lit && mx.colLit(x0.b)) && !ma.containsMouse ? 0.4 : 1
                                        Behavior on opacity { NumberAnimation { duration: 140 } }
                                        // Brillo de LED encendido.
                                        Rectangle {
                                            visible: x0.activo
                                            anchors.centerIn: parent
                                            width: parent.width + 12; height: width; radius: width / 2
                                            color: "transparent"
                                            border.width: 4
                                            border.color: Qt.alpha(x0.col, 0.25)
                                        }
                                        Rectangle {
                                            visible: x0.activo
                                            x: parent.width * 0.22; y: parent.height * 0.18
                                            width: parent.width * 0.32; height: width; radius: width / 2
                                            color: Theme.velo(0.35)
                                        }
                                        Text {
                                            visible: x0.activo && !!x0.c.ajustes
                                            anchors.centerIn: parent
                                            text: x0.c.mute ? qsTr("M", "mute") : (x0.c.nivelDb > 0 ? "+" : "") + Math.round(x0.c.nivelDb || 0)
                                            color: Theme.sobre(x0.col); font { pixelSize: 9; weight: Font.Bold; family: Theme.mono }
                                        }
                                    }
                                    // En solo (PFL/AFL: escuchar un canal solo un rato; la escucha fija
                                    // espera): aro amarillo como el botón; la tecla sigue siendo la fija.
                                    Rectangle {
                                        visible: !!x0.c.pfl
                                        anchors.centerIn: parent
                                        width: (mx.compacta ? 22 : 26) + 6; height: width; radius: width / 2
                                        color: "transparent"
                                        border.width: 2
                                        border.color: Theme.canalPfl
                                    }
                                    MouseArea {
                                        id: ma
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                                        cursorShape: Qt.PointingHandCursor
                                        onEntered: { mx.hFila = x0.f; mx.hBus = x0.b }
                                        onExited: { if (mx.hFila === x0.f) mx.hFila = ""; if (mx.hBus === x0.b) mx.hBus = "" }
                                        onClicked: (ev) => {
                                            if (ev.button === Qt.RightButton) {
                                                if (x0.modelData.tipo === "pista") { mx.msg = qsTr("Las pistas son nativas: prender o apagar, sin retardo."); return }
                                                if (x0.modelData.tipo === "escucha") { mx.msg = qsTr("La escucha es prender o apagar: el volumen es el de la fuente."); return }
                                                mx.msg = ""; if (!x0.activo) mx.mz.setCruce(x0.f, x0.b, true)
                                                ajustePop.fila = fila; ajustePop.f = x0.f; ajustePop.b = x0.b; ajustePop.col = x0.col
                                                ajustePop.open()
                                                return
                                            }
                                            mx.msg = ""; mx.mz.alternar(x0.f, x0.b)
                                        }
                                        ToolTip.visible: containsMouse
                                        ToolTip.delay: 450
                                        ToolTip.text: x0.f + " → " + x0.modelData.nombre +
                                            (x0.c.pfl ? "\n" + qsTr("en solo (PFL/AFL: mientras dure suena solo esta; el clic cambia la escucha fija)") : "") +
                                            (x0.modelData.tipo === "pista" ? "" : "\n" + qsTr("clic derecho: nivel, pan y mute"))
                                    }
                                }
                            }
                        }
                    }
                }
                Text {
                    y: mx.altoCab + 10
                    x: 12
                    visible: mx.nFilas === 0
                    text: qsTr("No hay fuentes con audio todavía (se agregan en Entradas).")
                    color: Theme.textDim; font.pixelSize: 13
                }
            }
        }
    }

    // --- Ajustes de un cruce virtual: fader, pan, mute -----------------------------------
    Popup {
        id: ajustePop
        property string f: ""
        property string b: ""
        property color col: Theme.accent
        // La fila del cruce (su delegado): el cruce sale de su rol y se mantiene al día solo.
        property Item fila: null
        readonly property var c: fila && fila.cruces ? (fila.cruces[b] || ({})) : ({})
        anchors.centerIn: parent
        padding: 16
        modal: true
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: ajustePop.col }
        ColumnLayout {
            spacing: 10
            Text { text: ajustePop.f + "  →  " + ajustePop.b; color: Theme.text; font { pixelSize: 14; weight: Font.DemiBold } }
            RowLayout {
                spacing: 18
                // Fader
                ColumnLayout {
                    Slider {
                        id: fader
                        orientation: Qt.Vertical
                        Layout.preferredHeight: 180
                        from: -60; to: 12; stepSize: 0.5
                        value: ajustePop.c.nivelDb !== undefined ? ajustePop.c.nivelDb : 0
                        onMoved: mx.mz.ajustar(ajustePop.f, ajustePop.b, value, pan.value, ajustePop.c.mute || false)
                    }
                    Text { Layout.alignment: Qt.AlignHCenter; text: (fader.value > 0 ? "+" : "") + fader.value.toFixed(1) + " dB"; color: Theme.text; font { pixelSize: 12; family: Theme.mono } }
                }
                ColumnLayout {
                    spacing: 12
                    Text { text: qsTr("Pan"); color: Theme.textDim; font.pixelSize: 11 }
                    Slider {
                        id: pan
                        Layout.preferredWidth: 160
                        from: -1; to: 1; stepSize: 0.05
                        value: ajustePop.c.pan !== undefined ? ajustePop.c.pan : 0
                        onMoved: mx.mz.ajustar(ajustePop.f, ajustePop.b, fader.value, value, ajustePop.c.mute || false)
                    }
                    Text { text: pan.value === 0 ? qsTr("centro") : pan.value < 0 ? qsTr("izq %1%").arg(Math.round(-pan.value * 100)) : qsTr("der %1%").arg(Math.round(pan.value * 100)); color: Theme.textDim; font.pixelSize: 11 }
                    GlassButton {
                        compact: true; text: qsTr("Mute"); active: !!ajustePop.c.mute; activeColor: Theme.live
                        onClicked: mx.mz.ajustar(ajustePop.f, ajustePop.b, fader.value, pan.value, !ajustePop.c.mute)
                    }
                    GlassButton { compact: true; text: qsTr("Sin ajustes (0 dB)"); onClicked: { mx.mz.setAjustes(ajustePop.f, ajustePop.b, false); ajustePop.close() } }
                    GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: ajustePop.close() }
                }
            }
        }
    }

    // --- Un bus: nombre, dispositivo, quitar ---------------------------------------------
    Popup {
        id: busPop
        property var bus: ({})
        anchors.centerIn: parent
        padding: 16
        modal: true
        onOpened: nombreBus.text = bus.nombre || ""
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: mx.colorBus(busPop.bus) }
        ColumnLayout {
            spacing: 10
            width: 340
            Text {
                text: busPop.bus.tipo === "pista" ? qsTr("Pista %1 de la grabación").arg(busPop.bus.indice + 1)
                      : busPop.bus.tipo === "escucha" ? qsTr("Escucha: los auriculares del operador")
                      : busPop.bus.tipo === "fisica" ? qsTr("Salida del equipo")
                      : busPop.bus.tipo === "salida" ? qsTr("Salida virtual") : qsTr("Entrada virtual")
                color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                color: Theme.textFaint; font.pixelSize: 11
                text: busPop.bus.tipo === "fisica"
                      ? qsTr("«%1»: lo que se le manda sale por ese dispositivo (y esos canales). Pasa por la mezcla propia (~25 ms). El dispositivo se abre solo mientras recibe algo.").arg(busPop.bus.nombre || "")
                      : busPop.bus.tipo === "escucha"
                      ? qsTr("Lo que se prende acá suena por «%1» y nunca va al aire por esta columna. Las voces (texto a audio) vienen prendidas. El dispositivo es el mismo que en Configuración → Voz del sistema.").arg(busPop.bus.dispositivoNombre || "")
                      : busPop.bus.tipo === "pista"
                      ? (busPop.bus.indice === 0 ? qsTr("La mezcla del programa: lo que se emite y se graba.") : qsTr("Libre, o la toma una grabación individual (%1).").arg(busPop.bus.uso || qsTr("ahora libre"))) + " " + qsTr("Nativa: sin retardo.")
                      : busPop.bus.tipo === "salida" ? qsTr("Lo que se le manda sale por un dispositivo del equipo. Pasa por la mezcla propia (~25 ms).")
                      : qsTr("Lo que se le manda vuelve como la fuente «%1»: tiene su menú de filtros en Audio y se rutea como cualquier entrada.").arg(busPop.bus.nombre)
            }
            // La escucha: por qué dispositivo suena.
            Flow {
                visible: busPop.bus.tipo === "escucha" && !!Studio.voz
                Layout.fillWidth: true
                spacing: 6
                GlassButton {
                    compact: true; text: qsTr("La del sistema")
                    active: !!Studio.voz && Studio.voz.auriculares === ""
                    onClicked: { mx.msg = ""; Studio.voz.setAuriculares(""); mx.mz.refrescar() }
                }
                Repeater {
                    model: Studio.voz ? Studio.voz.salidasAudio : []
                    delegate: Repeater {
                        required property var modelData
                        model: modelData.salidas
                        delegate: GlassButton {
                            required property var modelData
                            compact: true; text: modelData.nombre
                            active: Studio.voz.auriculares === modelData.id
                            onClicked: { mx.msg = ""; Studio.voz.setAuriculares(modelData.id); mx.mz.refrescar() }
                        }
                    }
                }
            }
            RowLayout {
                visible: busPop.bus.tipo !== "escucha" && busPop.bus.tipo !== "fisica"
                TextField { id: nombreBus; Layout.fillWidth: true; placeholderText: qsTr("nombre") }
                GlassButton { compact: true; text: qsTr("Renombrar"); onClicked: { mx.msg = ""; mx.mz.renombrar(busPop.bus.id, nombreBus.text) } }
            }
            ComboBox {
                id: dispBus
                visible: busPop.bus.tipo === "salida"
                Layout.fillWidth: true
                model: mx.mz ? mx.mz.dispositivos : []
                textRole: "nombre"
                currentIndex: {
                    const d = mx.mz ? mx.mz.dispositivos : []
                    for (let i = 0; i < d.length; ++i) if (d[i].id === busPop.bus.dispositivo) return i
                    return -1
                }
                onActivated: (i) => { mx.msg = ""; mx.mz.setDispositivo(busPop.bus.id, model[i].id) }
            }
            // Con varias salidas: el mute de cada fuente acá es el de la salida que se elige.
            RowLayout {
                visible: busPop.bus.tipo === "salida" && Studio.salidas.varias
                Layout.fillWidth: true
                Text { text: qsTr("Mute de"); color: Theme.textFaint; font.pixelSize: 11 }
                ComboBox {
                    Layout.fillWidth: true
                    model: Studio.salidas.lista
                    textRole: "nombre"
                    // De la propiedad de la lista (avisa al cambiar), no fila por fila.
                    currentIndex: {
                        const l = Studio.salidas.filasLista
                        for (let i = 0; i < l.length; ++i) {
                            const f = l[i]
                            if (busPop.bus.salida ? f.id === busPop.bus.salida : !!f.porOmision) return i
                        }
                        return -1
                    }
                    onActivated: (i) => {
                        const f = Studio.salidas.filasLista[i]
                        if (!f) return
                        mx.msg = ""; mx.mz.setSalida(busPop.bus.id, f.porOmision ? "" : f.id)
                    }
                }
            }
            RowLayout {
                GlassButton {
                    visible: busPop.bus.tipo === "fisica"
                    compact: true; text: qsTr("Ocultar este dispositivo")
                    onClicked: {
                        const id = String(busPop.bus.id || "")
                        mx.mz.setVisibleDispositivo(id.substring(4, id.lastIndexOf(":")), false)
                        busPop.close()
                    }
                }
                GlassButton {
                    visible: busPop.bus.tipo !== "pista" && busPop.bus.tipo !== "escucha" && busPop.bus.tipo !== "fisica"
                    compact: true; text: qsTr("Quitar"); activeColor: Theme.live
                    onClicked: { mx.msg = ""; mx.mz.quitarBus(busPop.bus.id); busPop.close() }
                }
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: busPop.close() }
            }
        }
    }

    // --- Agregar buses ---------------------------------------------------------------------
    // --- El equipo: lo que está enchufado ------------------------------------------------
    Popup {
        id: equipoPop
        anchors.centerIn: parent
        padding: 16
        modal: true
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: Theme.canalEquipo }
        ColumnLayout {
            spacing: 10
            width: 460
            Text { text: qsTr("Entradas y salidas del equipo"); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                color: Theme.textFaint; font.pixelSize: 11
                text: qsTr("Lo que se enchufa aparece solo. Las salidas, un par de canales por columna; las entradas, un "
                           + "canal por fila (de fábrica, sin ir al aire). Un dispositivo se abre solo mientras se usa; "
                           + "lo oculto no se abre nunca.")
            }
            RowLayout {
                spacing: 10
                Toggle { checked: !!mx.mz && mx.mz.mostrarEquipo; onToggled: (w) => mx.mz.mostrarEquipo = w }
                Text { text: qsTr("Mostrar el equipo en la matriz"); color: Theme.text; font.pixelSize: 13 }
            }
            Repeater {
                model: mx.mz ? mx.mz.equipo : []
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 8
                    Toggle {
                        enabled: !!mx.mz && mx.mz.mostrarEquipo && !modelData.enApp
                        checked: modelData.visible
                        onToggled: (w) => mx.mz.setVisibleDispositivo(modelData.id, w)
                    }
                    Text { text: modelData.tipo === "salida" ? "🔈" : "🎙"; font.pixelSize: 13 }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        text: modelData.nombre + "  ·  " + qsTr("%n canal", "", modelData.canales)
                        color: Theme.text; font.pixelSize: 12
                    }
                    Text {
                        text: modelData.enApp ? qsTr("ya está en Audio") : modelData.abierto ? qsTr("en uso") : ""
                        color: modelData.abierto ? Theme.ok : Theme.textFaint; font.pixelSize: 11
                    }
                }
            }
            GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: equipoPop.close() }
        }
    }

    Popup {
        id: entradaPop
        anchors.centerIn: parent
        padding: 16
        modal: true
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: Theme.canalEntrada }
        ColumnLayout {
            width: 340
            spacing: 10
            Text { text: qsTr("Nueva entrada virtual"); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textFaint; font.pixelSize: 11
                text: qsTr("Una submezcla: lo que le mandes en la matriz vuelve como una entrada más, con su menú de filtros en Audio.")
            }
            TextField { id: nombreEntrada; Layout.fillWidth: true; placeholderText: qsTr("nombre (por ejemplo «Micrófonos»)") }
            RowLayout {
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: entradaPop.close() }
                GlassButton {
                    compact: true; text: qsTr("Agregar"); active: true; activeColor: Theme.canalEntrada
                    onClicked: { mx.msg = ""; mx.mz.agregarEntradaVirtual(nombreEntrada.text); nombreEntrada.text = ""; entradaPop.close() }
                }
            }
        }
    }
    Popup {
        id: salidaPop
        anchors.centerIn: parent
        padding: 16
        modal: true
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: Theme.canalSalida }
        ColumnLayout {
            width: 360
            spacing: 10
            Text { text: qsTr("Nueva salida virtual"); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textFaint; font.pixelSize: 11
                text: qsTr("Un bus que sale por un dispositivo del equipo: otra placa, auriculares, o un cable virtual hacia otra aplicación.")
            }
            TextField { id: nombreSalida; Layout.fillWidth: true; placeholderText: qsTr("nombre (por ejemplo «Retorno»)") }
            ComboBox { id: dispSalida; Layout.fillWidth: true; model: mx.mz ? mx.mz.dispositivos : []; textRole: "nombre" }
            RowLayout {
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: salidaPop.close() }
                GlassButton {
                    compact: true; text: qsTr("Agregar"); active: true; activeColor: Theme.canalSalida
                    onClicked: {
                        const d = dispSalida.currentIndex >= 0 ? dispSalida.model[dispSalida.currentIndex].id : ""
                        mx.msg = ""; mx.mz.agregarSalidaVirtual(nombreSalida.text, d)
                        nombreSalida.text = ""
                        salidaPop.close()
                    }
                }
            }
        }
    }
}
