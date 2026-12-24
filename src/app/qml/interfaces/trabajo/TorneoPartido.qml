// El partido que se juega: los tantos con un toque, el reloj, quién lo hizo y las tarjetas. Lo que sigue
// (empezar, entretiempo, terminar) está en el botón grande de la pantalla (TorneoDatos.sigue). Lo que se carga acá va solo al marcador, a la tabla, a la llave y a la página.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    TorneoDatos { id: d }
    readonly property var p: d.enMarcador
    readonly property bool juega: !!d.actual
    readonly property bool descanso: juega && d.esDescanso(d.tramo)
    /// El último gol, mientras falta decir de quién fue: {lado, id}.
    property var porNombrar: null
    /// Se pregunta acá si terminó: porque lo pidieron antes de tiempo, o porque faltan los penales.
    property bool terminoAntes: false
    readonly property bool porTerminar: juega && !d.enPenales && (terminoAntes || (d.empatadoEnLlave && d.tramo === d.tramos.length - 1))
    /// Se pregunta antes de suspender: corta el partido y lo saca del marcador.
    property bool porSuspender: false
    dato: d.partidos.length > 0 ? qsTr("%1 de %2 jugados").arg(d.jugados).arg(d.partidos.length) : ""
    onPChanged: if (!juega) { porNombrar = null; porTarjeta = null; terminoAntes = false; porSuspender = false }
    /// La última tarjeta, mientras falta decir a quién: {lado, color}.
    property var porTarjeta: null

    function preguntarSiTermino() { porNombrar = null; porTarjeta = null; terminoAntes = true }
    function sumar(lado, cuanto) {
        if (porTarjeta) quien.es({}) // quedó sin decir para quién fue: igual se anota
        if (!d.pedir("tanto", { lado: lado, vale: cuanto })) return
        porTarjeta = null
        // «¿Quién lo hizo?» va a este gol, por su id: si en el medio un celular carga otro, no se cruzan.
        const g = d.porSets || !raiz.p ? null : Array.from((d.partido(raiz.p.id) || {}).tantos || []).filter(x => x.lado === lado).pop()
        porNombrar = g ? { lado: lado, tanto: g.id } : null
    }
    function terminar() { if (d.terminar(null)) terminoAntes = false }
    function definir(tiempo) { if (d.pedir("tiempo", { tiempo: tiempo })) terminoAntes = false }

    Vacio {
        visible: !raiz.p
        texto: d.t ? qsTr("No quedan partidos por jugar. Los resultados, la llave y la tabla están en el centro.")
                   : qsTr("Todavía no hay partidos. Cargá los equipos en «Preparar» y el programa arma el fixture.")
    }

    /// Dice qué deshace, entero: con dos nombres largos baja a un segundo renglón.
    component Deshacer: GlassButton {
        implicitHeight: Math.max(38, dice.implicitHeight + 16)
        radius: Theme.redondeo(19)
        Accessible.name: d.queDeshace
        Text {
            id: dice
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: "↶  " + d.queDeshace
            color: parent.letraColor; font { family: Theme.font; pixelSize: 13; weight: Font.Medium }
        }
    }
    component Lado: Rectangle {
        id: eq
        property string lado: ""
        readonly property color letra: Theme.sobre(color)
        Layout.fillWidth: true
        Layout.preferredWidth: 100
        implicitHeight: raiz.height < 560 ? 158 : 196
        radius: Theme.redondeo(18)
        color: raiz.p ? d.color(raiz.p, lado) : "transparent"
        border { width: 1; color: Theme.glassBorder }
        ColumnLayout {
            anchors { fill: parent; margins: 10 }
            spacing: 2
            Text {
                Layout.fillWidth: true; Layout.preferredHeight: 38
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap; elide: Text.ElideRight; maximumLineCount: 2; fontSizeMode: Text.Fit; minimumPixelSize: 12
                text: raiz.p ? d.nombre(raiz.p, eq.lado) : ""
                color: eq.letra; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
            }
            Text {
                Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter
                text: !raiz.juega ? "–" : d.porSets ? d.puntos(raiz.p, eq.lado) : d.tantos(raiz.p, eq.lado)
                color: eq.letra; font { family: Theme.letraTitulo; pixelSize: raiz.height < 560 ? 46 : 68; weight: Font.Bold }
            }
            RowLayout {
                visible: raiz.juega && !d.enPenales // sin partido no hay qué sumar: apagado no se leía sobre la camiseta
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: d.sumas
                    delegate: GlassButton {
                        required property int modelData
                        Layout.fillWidth: true; implicitHeight: 46; radius: Theme.redondeo(14); letra: 17; aire: 8
                        active: true; activeColor: eq.letra // se lee sobre cualquier camiseta
                        text: d.porSets ? qsTr("Punto") : d.sumas.length > 1 ? "+" + modelData : qsTr("Gol")
                        Accessible.name: qsTr("Sumar %1 a %2").arg(modelData).arg(raiz.p ? d.nombre(raiz.p, eq.lado) : "")
                        onClicked: raiz.sumar(eq.lado, modelData)
                    }
                }
                // El último de este equipo, aunque después se haya cargado otra cosa.
                GlassButton {
                    visible: raiz.juega && !d.enPenales && (d.porSets ? d.puntos(raiz.p, eq.lado) : d.tantos(raiz.p, eq.lado)) > 0
                    implicitWidth: 38; implicitHeight: 46; radius: Theme.redondeo(14); letra: 20; aire: 4
                    active: true; activeColor: eq.letra
                    text: "−"
                    Accessible.name: qsTr("Quitarle el último a %1").arg(raiz.p ? d.nombre(raiz.p, eq.lado) : "")
                    ToolTip.visible: hovered; ToolTip.text: d.porSets || d.sumas.length > 1 ? qsTr("Quitar lo último que sumó") : qsTr("Quitar el último gol")
                    onClicked: { quien.cerrar(); d.pedir("quitar_tanto", { lado: eq.lado }) }
                }
            }
        }
    }

    TorneoPedido { Layout.fillWidth: true }
    // En una pantalla baja se desliza: los goles quedan arriba y nada se corta.
    Flickable {
        id: hoja
        visible: !!raiz.p
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: cosas.implicitHeight
        ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: cosas
            width: hoja.width
            spacing: raiz.spacing
            // Dónde y cuándo.
            Text {
                visible: !!raiz.p
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: raiz.p ? (raiz.juega ? [d.conReloj && !raiz.descanso && !d.enPenales ? d.nombreDelTramo(d.tramo) : "", d.porSets ? qsTr("Sets: %1").arg(d.cuenta(raiz.p)) : "", raiz.p.donde, raiz.p.lugar] : [qsTr("Sigue"), raiz.p.donde, d.variosDias ? d.dia(raiz.p.dia) : "", raiz.p.hora, raiz.p.lugar]).filter(x => x).join(" · ") : ""
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
            RowLayout {
                visible: !!raiz.p
                Layout.fillWidth: true
                spacing: 10
                Lado { lado: "local" }
                Lado { lado: "visitante" }
            }

            // El reloj.
            RowLayout {
                visible: raiz.juega && !raiz.terminoAntes && !d.enPenales
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: raiz.descanso || !d.conReloj ? d.nombreDelTramo(d.tramo) : Theme.mmss(d.segundos(raiz.visible ? Reloj.ahora : 0))
                    color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 30; weight: Font.Bold }
                }
                GlassButton { visible: !raiz.descanso && d.conReloj; compact: true; text: qsTr("−1 min"); onClicked: d.pedir("reloj", { sumaSeg: -60 }) }
                GlassButton { visible: !raiz.descanso && d.conReloj; compact: true; text: qsTr("+1 min"); onClicked: d.pedir("reloj", { sumaSeg: 60 }) }
                GlassButton {
                    readonly property bool corre: !!d.mio.reloj && d.mio.reloj.corre
                    visible: !raiz.descanso && d.conReloj
                    compact: true
                    text: corre ? qsTr("Parar") : qsTr("Seguir")
                    onClicked: d.pedir("reloj", { corre: !corre })
                }
            }

            // Quién lo hizo, o para quién fue la tarjeta: se puede no contestar. El gol ya está puesto.
            ColumnLayout {
                id: quien
                readonly property bool tarjeta: !!raiz.porTarjeta
                readonly property var de: raiz.porTarjeta || raiz.porNombrar
                visible: !!de && raiz.juega && !raiz.terminoAntes
                readonly property var equipo: visible ? d.equipo(raiz.p[de.lado]) : null
                readonly property var jugadores: equipo && d.mio.jugadores ? Array.from(d.mio.jugadores[equipo.id] || []) : []
                function es(datos) {
                    const repite = tarjeta && de.color === "amarilla" && datos.quien && Array.from(raiz.p.tarjetas || []).some(x => x.lado === de.lado && x.color === "amarilla" && x.quien === datos.quien)
                    if (repite) Studio.notify(qsTr("Es la segunda amarilla de %1: si el árbitro lo echó, cargá también la roja.").arg(datos.quien), "aviso")
                    if (tarjeta ? d.pedir("tarjeta", Object.assign({ lado: de.lado, color: de.color }, datos)) : d.pedir("quien", Object.assign({ tanto: de.tanto }, datos))) cerrar()
                }
                function cerrar() { raiz.porNombrar = null; raiz.porTarjeta = null }
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: !quien.equipo ? "" : (!quien.tarjeta ? qsTr("¿Quién lo hizo? %1") : quien.de.color === "roja" ? qsTr("¿Roja para quién? %1") : qsTr("¿Amarilla para quién? %1")).arg(quien.equipo.nombre)
                           color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                    GlassButton { compact: true; text: quien.tarjeta ? qsTr("No sé") : qsTr("Dejar sin nombre"); onClicked: quien.tarjeta ? quien.es({}) : quien.cerrar() }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: quien.jugadores
                        delegate: GlassButton {
                            required property var modelData
                            implicitWidth: 42; implicitHeight: 36; radius: Theme.redondeo(10); letra: 15; aire: 4
                            text: String(modelData.numero || "?")
                            Accessible.name: modelData.nombre || text
                            ToolTip.visible: hovered && !!modelData.nombre; ToolTip.text: modelData.nombre || ""
                            onClicked: quien.es({ quien: String(modelData.numero || modelData.nombre) })
                        }
                    }
                    GlassButton { implicitHeight: 36; radius: Theme.redondeo(10); aire: 18; visible: !quien.tarjeta && d.sumas.length === 1; text: qsTr("En contra"); onClicked: quien.es({ tipo: "en_contra" }) }
                }
                TextField {
                    visible: quien.jugadores.length === 0
                    Layout.fillWidth: true
                    maximumLength: 60
                    placeholderText: qsTr("Número o nombre")
                    onAccepted: { const q = text.trim(); if (q !== "") { quien.es({ quien: q }); clear() } }
                }
                // Las que ya tiene ese equipo de ese color: una mal cargada se quita acá.
                Flow {
                    id: malCargadas
                    readonly property var ya: quien.tarjeta && raiz.p ? Array.from(raiz.p.tarjetas || []).filter(x => x.lado === quien.de.lado && x.color === quien.de.color && x.id) : []
                    visible: ya.length > 0
                    Layout.fillWidth: true
                    spacing: 6
                    Text { text: qsTr("Quitar una mal cargada:"); color: Theme.textDim; height: 36; verticalAlignment: Text.AlignVCenter; font { family: Theme.font; pixelSize: 13 } }
                    Repeater {
                        model: malCargadas.ya
                        delegate: GlassButton {
                            required property var modelData
                            implicitHeight: 36; radius: Theme.redondeo(10); aire: 14
                            text: "✕ " + (modelData.nombre || modelData.quien || qsTr("Sin nombre")) + (modelData.minuto ? " · " + modelData.minuto + "'" : "")
                            Accessible.name: qsTr("Quitar la tarjeta de %1").arg(modelData.nombre || modelData.quien || "")
                            onClicked: { if (d.pedir("quitar_tarjeta", { id: raiz.p.id, tarjeta: modelData.id })) quien.cerrar() }
                        }
                    }
                }
            }

            // Tarjetas y deshacer.
            RowLayout {
                visible: raiz.juega && !quien.visible && !raiz.terminoAntes && !d.enPenales
                Layout.fillWidth: true
                spacing: 8
                component Tarjeta: Rectangle {
                    id: tj
                    property string lado: ""
                    property string tono: ""
                    readonly property int cuantas: raiz.p ? Array.from(raiz.p.tarjetas || []).filter(x => x.lado === lado && x.color === tono).length : 0
                    visible: d.usa(tono)
                    implicitWidth: 34; implicitHeight: 40; radius: 6
                    color: tono === "amarilla" ? "#ffd23f" : "#d4212c" // color fijo: la tarjeta
                    border { width: activeFocus || zona.containsMouse ? 2 : 0; color: Theme.text }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: (tono === "amarilla" ? qsTr("Amarilla para %1") : qsTr("Roja para %1")).arg(raiz.p ? d.nombre(raiz.p, lado) : "")
                    Accessible.onPressAction: poner()
                    Keys.onReturnPressed: poner()
                    function poner() { raiz.porTarjeta = { lado: lado, color: tono } }
                    Text { anchors.centerIn: parent; text: tj.cuantas > 0 ? tj.cuantas : "+"; color: tj.tono === "amarilla" ? "#1d1a05" : "#ffffff"; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } } // color fijo: sobre la tarjeta
                    MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: tj.poner() }
                }
                Tarjeta { lado: "local"; tono: "amarilla" }
                Tarjeta { lado: "local"; tono: "roja" }
                Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: d.usa("amarilla") || d.usa("roja") ? qsTr("Tarjetas") : ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                Tarjeta { lado: "visitante"; tono: "amarilla" }
                Tarjeta { lado: "visitante"; tono: "roja" }
            }
            Deshacer {
                visible: d.mio.puedeDeshacer === true && !raiz.terminoAntes
                Layout.fillWidth: true
                onClicked: { quien.cerrar(); d.pedir("deshacer") }
            }

            // La tanda: un toque por penal, y la imagen y la página lo muestran.
            Rectangle {
                visible: raiz.juega && d.enPenales
                Layout.fillWidth: true
                implicitHeight: tanda.implicitHeight + 28
                radius: Theme.redondeo(16)
                color: Theme.panel
                border.color: Theme.glassBorder
                ColumnLayout {
                    id: tanda
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                    spacing: 10
                    readonly property var tiros: Array.from(d.vivo.tanda || [])
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
                           text: !d.vivo.definida ? qsTr("Penales: %1 a %2").arg(tanda.tiros.filter(x => x.lado === "local" && x.gol).length).arg(tanda.tiros.filter(x => x.lado === "visitante" && x.gol).length)
                                                  : qsTr("Ya está definido. Terminá el partido con el botón grande.")
                           color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                    Repeater {
                        model: ["local", "visitante"]
                        delegate: ColumnLayout {
                            id: suya
                            required property string modelData
                            readonly property var tiros: tanda.tiros.filter(x => x.lado === modelData)
                            Layout.fillWidth: true
                            spacing: 4
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text { Layout.preferredWidth: 46; text: raiz.p ? d.corto(raiz.p, suya.modelData) : ""; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                                Repeater {
                                    model: Math.max(d.mio.tiros || 5, suya.tiros.length)
                                    delegate: Text { required property int index; readonly property var tiro: suya.tiros[index]
                                        text: !tiro ? "○" : tiro.gol ? "●" : "✕"; color: tiro && tiro.gol ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 17 } }
                                }
                                Item { Layout.fillWidth: true }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                GlassButton { Layout.fillWidth: true; implicitHeight: 42; active: true; activeColor: Theme.destacado; enabled: !d.vivo.definida; text: qsTr("Gol"); Accessible.name: qsTr("Penal convertido de %1").arg(raiz.p ? d.nombre(raiz.p, suya.modelData) : ""); onClicked: d.pedir("penal", { lado: suya.modelData, gol: true }) }
                                GlassButton { Layout.fillWidth: true; implicitHeight: 42; enabled: !d.vivo.definida; text: qsTr("Erró"); Accessible.name: qsTr("Penal errado de %1").arg(raiz.p ? d.nombre(raiz.p, suya.modelData) : ""); onClicked: d.pedir("penal", { lado: suya.modelData, gol: false }) }
                            }
                        }
                    }
                }
            }

            // Terminar: se confirma acá mismo, con el resultado a la vista; en la llave, un empate se define.
            Rectangle {
                visible: raiz.porTerminar && raiz.juega
                Layout.fillWidth: true
                implicitHeight: final_.implicitHeight + 28
                radius: Theme.redondeo(16)
                color: Theme.panel
                border.color: Theme.glassBorder
                ColumnLayout {
                    id: final_
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                    spacing: 10
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: !raiz.juega ? "" : d.empatadoEnLlave && d.vivo.penales === false ? qsTr("Van empatados, y en básquet no hay empate: se juega un suplementario.")
                              : d.empatadoEnLlave ? qsTr("Van empatados y uno tiene que pasar. ¿Cómo se define?")
                              : qsTr("¿Terminó %1?").arg(d.corto(raiz.p, "local") + " " + d.cuenta(raiz.p) + " " + d.corto(raiz.p, "visitante"))
                        color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
                    }
                    RowLayout {
                        visible: d.empatadoEnLlave
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { visible: !!d.vivo.extra; Layout.fillWidth: true; implicitHeight: 44; active: true; activeColor: Theme.destacado; text: qsTr("Tiempo extra"); onClicked: raiz.definir(d.vivo.extra) }
                        // En básquet no hay penales: otro suplementario.
                        GlassButton { visible: d.vivo.penales !== false; Layout.fillWidth: true; implicitHeight: 44; active: true; activeColor: Theme.destacado; text: qsTr("Penales"); onClicked: raiz.definir("PEN") }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { visible: raiz.terminoAntes; Layout.fillWidth: true; implicitHeight: 44; text: qsTr("Todavía no"); onClicked: raiz.terminoAntes = false }
                        GlassButton {
                            visible: !d.empatadoEnLlave
                            Layout.fillWidth: true; implicitHeight: 44; active: true; activeColor: Theme.destacado
                            text: qsTr("Sí, terminó")
                            onClicked: raiz.terminar()
                        }
                    }
                }
            }
            Rectangle {
                visible: raiz.porSuspender && raiz.juega
                Layout.fillWidth: true
                implicitHeight: corta.implicitHeight + 28
                radius: Theme.redondeo(16)
                color: Theme.panel
                border.color: Theme.glassBorder
                ColumnLayout {
                    id: corta
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                    spacing: 10
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("¿Se suspende el partido? Lo jugado queda guardado y se sigue otro día."); color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { Layout.fillWidth: true; implicitHeight: 44; text: qsTr("No, sigue"); onClicked: raiz.porSuspender = false }
                        GlassButton { Layout.fillWidth: true; implicitHeight: 44; active: true; activeColor: Theme.destacado; text: qsTr("Sí, se suspende")
                                      onClicked: { if (d.pedir("suspender", {})) Studio.notify(qsTr("Suspendido. Lo jugado queda guardado: en «Resultados» le ponés día y hora."), "ok"); raiz.porSuspender = false } }
                    }
                }
            }
            TorneoRepeticion { visible: raiz.juega && !raiz.terminoAntes }
            // Lo que no es lo de siempre: terminó antes (un set de más, un abandono) o hubo que parar.
            RowLayout {
                visible: raiz.juega && !raiz.terminoAntes && !raiz.porSuspender
                Layout.fillWidth: true
                spacing: 8
                GlassButton { visible: d.tramo < d.tramos.length - 1; Layout.fillWidth: true; compact: true; text: qsTr("Terminó antes"); onClicked: raiz.preguntarSiTermino() }
                GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("Se suspendió"); onClicked: raiz.porSuspender = true }
            }
            RowLayout {
                visible: !!raiz.p
                Layout.fillWidth: true
                spacing: 8
                Toggle { checked: d.acompana; onToggled: (v) => d.pedir("ajustes", { acompana: v }) }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("La imagen acompaña al partido"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
        }
    }
    Deshacer { visible: !raiz.p && d.mio.puedeDeshacer === true; Layout.fillWidth: true; onClicked: d.pedir("deshacer") }
    Item { visible: !raiz.p; Layout.fillHeight: true }
}
