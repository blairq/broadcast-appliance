// El árbol del torneo: una columna por ronda, cada partido unido con el que sigue y el campeón al final. Se
// acomoda al lugar que haya. El partido que se juega late en rojo; tocar uno no hace nada: se cargan en
// «Resultados». «Mostrar al público» lo pone en la imagen. Si la plantilla no trae la escena (la de un partido
// suelto), se ofrece agregarla: sale con el aspecto elegido en «Cómo se ve», que el oficio le escribe.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    TorneoDatos { id: d }
    readonly property var rondas: d.rondas
    readonly property int filas: rondas.length > 0 ? Math.max(1, Array.from(rondas[0].partidos).length) : 1
    readonly property string escena: d.escena("llave")
    /// Eligiendo cómo se ve para el público (TorneoArbol.qml).
    property bool eligiendo: false

    Vacio {
        visible: raiz.rondas.length === 0
        texto: d.t ? qsTr("Este torneo no tiene llave: se define por la tabla. Si después de los grupos hay eliminatorias, elegilo en «Preparar».")
                   : qsTr("Todavía no hay partidos. Cargá los equipos en «Preparar» y el programa arma el fixture.")
    }
    RowLayout {
        visible: raiz.rondas.length > 0
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: d.t ? d.t.nombre : ""; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
        GlassButton { active: raiz.eligiendo; activeColor: Theme.destacado; text: raiz.eligiendo ? qsTr("Volver a la llave") : qsTr("Cómo se ve"); onClicked: raiz.eligiendo = !raiz.eligiendo }
        GlassButton {
            visible: raiz.escena !== ""
            active: Studio.currentScene === raiz.escena; activeColor: Theme.live
            text: active ? qsTr("La ve el público") : qsTr("Mostrar al público")
            onClicked: Studio.escenas.takeScene(raiz.escena)
        }
        GlassButton {
            visible: raiz.escena === "" && raiz.rondas.length > 0
            text: qsTr("Agregar la escena de la llave")
            ToolTip.visible: hovered; ToolTip.text: qsTr("Esta plantilla no la trae. Se agrega una escena «Llave» con el aspecto de «Cómo se ve», y después se muestra desde acá.")
            onClicked: { Studio.escenas.crearConGrafico(qsTr("Llave"), "llave"); Studio.notify(qsTr("Se agregó la escena «Llave». Ya se puede mostrar al público."), "ok") }
        }
    }

    Loader {
        active: raiz.eligiendo && raiz.rondas.length > 0; visible: active
        Layout.fillWidth: true; Layout.fillHeight: true
        source: active ? "TorneoArbol.qml" : ""
    }
    Flickable {
        id: hoja
        visible: raiz.rondas.length > 0 && !raiz.eligiendo
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: arbol.width; contentHeight: arbol.height
        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar {}
        Item {
            id: arbol
            readonly property int columnas: raiz.rondas.length + 1 // y el campeón
            readonly property real paso: Math.max(190, hoja.width / columnas)
            readonly property real caja: paso - 34
            readonly property real cabeza: 30
            readonly property real altoCaja: 74
            /// El alto de una fila de la primera ronda. Las demás van al medio de las dos de las que vienen.
            readonly property real fila: Math.max(altoCaja + 12, (hoja.height - cabeza) / raiz.filas)
            readonly property var tercero: d.t && d.t.tercero ? d.partidos.find(x => x.id === d.t.tercero.id) || null : null
            readonly property real abajo: cabeza + fila * raiz.filas
            /// El del tercer puesto va abajo de la final. Con pocos partidos no entra ahí, y se suma un renglón.
            readonly property real yTercero: Math.max(abajo - altoCaja - 6, (cabeza + abajo) / 2 + altoCaja / 2 + 34)
            width: paso * columnas; height: tercero ? Math.max(abajo, yTercero + altoCaja + 6) : abajo
            function centro(ronda, i) {
                const cuantos = Array.from(raiz.rondas[ronda].partidos).length
                return cabeza + (abajo - cabeza) * (i + 0.5) / cuantos
            }

            /// Un cruce: los dos equipos, con lo que hicieron.
            component Caja: Rectangle {
                id: caja
                property var p: ({})
                readonly property bool enJuego: p.estado === "en_juego"
                /// A dos partidos, se ve la suma desde que se juega la ida.
                readonly property bool empezada: !!p.ida && (d.partido(p.ida) || {}).estado !== "pendiente"
                width: arbol.caja; height: arbol.altoCaja
                radius: Theme.redondeo(12)
                color: Theme.panel
                border { width: enJuego ? 2 : 1; color: enJuego ? Theme.live : Theme.glassBorder }
                Column {
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                    Repeater {
                        model: ["local", "visitante"]
                        delegate: Item {
                            id: rg
                            required property string modelData
                            readonly property string lado: modelData
                            readonly property bool gano: caja.p.ganador === lado
                            width: parent.width; height: 28
                            Rectangle { x: 10; anchors.verticalCenter: parent.verticalCenter; width: 12; height: 12; radius: 6; visible: !!caja.p[rg.lado]
                                        color: caja.p.id ? d.color(caja.p, rg.lado) : "transparent"; border { width: 1; color: Theme.glassBorder } }
                            Text {
                                anchors { left: parent.left; right: tantos.left; leftMargin: caja.p[rg.lado] ? 30 : 10; rightMargin: 6; verticalCenter: parent.verticalCenter }
                                elide: Text.ElideRight
                                text: caja.p.libre && !caja.p[rg.lado] ? qsTr("Libre") : d.nombre(caja.p, rg.lado)
                                color: caja.p[rg.lado] && (rg.gano || caja.p.estado !== "final") ? Theme.text : Theme.textDim
                                font { family: Theme.font; pixelSize: 14; weight: rg.gano ? Font.Bold : Font.Normal }
                            }
                            Text {
                                id: tantos
                                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                                text: (caja.p.estado === "pendiente" && !caja.empezada) || caja.p.libre ? "" : (caja.p.global ? caja.p.global[rg.lado] : d.tantos(caja.p, rg.lado)) + (caja.p.penales ? " (" + caja.p.penales[rg.lado] + ")" : "")
                                color: caja.enJuego ? Theme.live : Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
                            }
                        }
                    }
                    Text {
                        visible: caja.p.estado === "pendiente" && !caja.empezada && !!caja.p.hora
                        x: 10; text: caja.p.hora || ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 11 }
                    }
                }
            }

            // Las uniones, dibujadas de una vez.
            Canvas {
                id: lineas
                anchors.fill: parent
                property var datos: [raiz.rondas, width, height, Theme.text]
                onDatosChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    const a = arbol
                    for (let r = 0; r < raiz.rondas.length; ++r) {
                        const ps = Array.from(raiz.rondas[r].partidos)
                        for (let i = 0; i < ps.length; ++i) {
                            let y2 = 0
                            if (r < raiz.rondas.length - 1) {
                                const sig = Array.from(raiz.rondas[r + 1].partidos), j = ps[i].sigue ? sig.findIndex(x => x.id === ps[i].sigue.partido) : -1
                                if (j < 0) continue
                                y2 = a.centro(r + 1, j) + (ps[i].sigue.lado === "local" ? -13 : 13)
                            } else y2 = a.centro(r, i)
                            const jugado = ps[i].estado === "final", x1 = a.paso * r + a.caja, x2 = a.paso * (r + 1), y1 = a.centro(r, i), xm = (x1 + x2) / 2
                            c.beginPath()
                            c.lineWidth = jugado ? 3 : 1.5
                            c.strokeStyle = jugado ? Theme.destacado : Theme.textDim
                            c.globalAlpha = jugado ? 1 : 0.55
                            c.moveTo(x1, y1); c.lineTo(xm, y1); c.lineTo(xm, y2); c.lineTo(x2, y2)
                            c.stroke()
                        }
                    }
                }
            }
            Repeater {
                model: raiz.rondas.length
                delegate: Item {
                    id: columna
                    required property int index
                    readonly property var ronda: raiz.rondas[index] || ({ nombre: "", partidos: [] })
                    Text {
                        x: arbol.paso * columna.index; width: arbol.caja; height: arbol.cabeza
                        text: columna.ronda.nombre; elide: Text.ElideRight
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                    }
                    Repeater {
                        model: Array.from(columna.ronda.partidos).length
                        delegate: Caja {
                            required property int index
                            p: columna.ronda.partidos[index] || ({})
                            x: arbol.paso * columna.index; y: arbol.centro(columna.index, index) - height / 2
                        }
                    }
                }
            }
            Text {
                visible: !!arbol.tercero
                x: elTercero.x; y: elTercero.y - 26; width: arbol.caja
                text: qsTr("Tercer puesto"); elide: Text.ElideRight
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
            }
            Caja { id: elTercero; visible: !!arbol.tercero; p: arbol.tercero || ({}); x: arbol.paso * (raiz.rondas.length - 1); y: arbol.yTercero }
            // El campeón.
            Rectangle {
                readonly property var campeon: d.t && d.t.campeon ? d.equipo(d.t.campeon) : null
                x: arbol.paso * raiz.rondas.length; y: arbol.cabeza + (arbol.abajo - arbol.cabeza - height) / 2
                width: arbol.caja; height: 92; radius: Theme.redondeo(16)
                color: campeon ? (Theme.c ? Theme.c.acento : Theme.accent) : "transparent"
                border { width: campeon ? 0 : 2; color: Theme.glassBorder }
                Column {
                    anchors { left: parent.left; right: parent.right; margins: 12; verticalCenter: parent.verticalCenter }
                    spacing: 4
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: qsTr("Campeón")
                           color: parent.parent.campeon ? Theme.sobre(parent.parent.color) : Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                           text: parent.parent.campeon ? parent.parent.campeon.nombre : "?"
                           color: parent.parent.campeon ? Theme.sobre(parent.parent.color) : Theme.textDim; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
                }
            }
        }
    }
}
