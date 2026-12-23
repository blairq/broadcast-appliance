// El partido que se juega: los tantos con un toque, el reloj, quién lo hizo y las tarjetas; y un botón que
// siempre dice lo que sigue (empezar, entretiempo, segundo tiempo, terminar, el próximo partido) y pone la
// imagen que corresponde. Lo que se carga acá va solo al marcador, a la tabla, a la llave y a la página.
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
    property bool porTerminar: false
    dato: d.partidos.length > 0 ? qsTr("%1 de %2 jugados").arg(d.jugados).arg(d.partidos.length) : ""
    onPChanged: if (!juega) { porNombrar = null; porTarjeta = null; porTerminar = false }
    /// La última tarjeta, mientras falta decir a quién: {lado, color}.
    property var porTarjeta: null

    /// Lo que sigue: {texto, hace}.
    readonly property var sigue: !juega
            ? (d.proximo ? { texto: qsTr("Empezar el partido"), hace: () => { if (d.pedir("siguiente", { arranca: true })) d.mostrar(qsTr("Cancha", "escena")) } } : null)
        : d.tramo < d.tramos.length - 1
            ? { texto: d.nombreDelTramo(d.tramo + 1), hace: () => {
                    const corta = d.esDescanso(d.tramo + 1)
                    if (d.pedir("tiempo", { tiempo: d.tramos[d.tramo + 1] })) d.mostrar(corta ? qsTr("Entretiempo", "escena") : qsTr("Cancha", "escena"))
                } }
            : { texto: qsTr("Terminar el partido"), hace: () => raiz.preguntarSiTermino() }

    function preguntarSiTermino() { porNombrar = null; porTarjeta = null; porTerminar = true }
    function sumar(lado, cuanto) {
        if (porTarjeta) quien.es({}) // quedó sin decir para quién fue: igual se anota
        if (d.pedir("tanto", { lado: lado, vale: cuanto })) { porTarjeta = null; porNombrar = { lado: lado } }
    }
    function terminar(penales) {
        if (!d.pedir("terminar", penales || {})) return
        porTerminar = false
        d.mostrar(qsTr("Resultado", "escena"))
    }

    Vacio {
        visible: !raiz.p
        texto: d.t ? qsTr("No quedan partidos por jugar. Los resultados, la llave y la tabla están en el centro.")
                   : qsTr("Todavía no hay partidos. Cargá los equipos en «Preparar» y el programa arma el fixture.")
    }

    component Lado: Rectangle {
        id: eq
        property string lado: ""
        readonly property color letra: Theme.sobre(color)
        Layout.fillWidth: true
        Layout.preferredWidth: 100
        implicitHeight: 196
        radius: 18
        color: raiz.p ? d.color(raiz.p, lado) : "transparent"
        border { width: 1; color: Theme.glassBorder }
        ColumnLayout {
            anchors { fill: parent; margins: 10 }
            spacing: 2
            Text {
                Layout.fillWidth: true; Layout.preferredHeight: 38
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap; elide: Text.ElideRight; maximumLineCount: 2
                text: raiz.p ? d.nombre(raiz.p, eq.lado) : ""
                color: eq.letra; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
            }
            Text {
                Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true; verticalAlignment: Text.AlignVCenter
                text: raiz.juega ? d.tantos(raiz.p, eq.lado) : "–"
                color: eq.letra; font { family: Theme.letraTitulo; pixelSize: 68; weight: Font.Bold }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: d.sumas
                    delegate: GlassButton {
                        required property int modelData
                        Layout.fillWidth: true; implicitHeight: 46; radius: 14; letra: 17; aire: 8
                        active: true; activeColor: eq.letra // se lee sobre cualquier camiseta
                        enabled: raiz.juega
                        text: d.sumas.length > 1 ? "+" + modelData : qsTr("Gol")
                        Accessible.name: qsTr("Sumar %1 a %2").arg(modelData).arg(raiz.p ? d.nombre(raiz.p, eq.lado) : "")
                        onClicked: raiz.sumar(eq.lado, modelData)
                    }
                }
            }
        }
    }

    // Dónde y cuándo.
    Text {
        visible: !!raiz.p
        Layout.fillWidth: true; Layout.topMargin: -6
        elide: Text.ElideRight
        text: raiz.p ? [raiz.juega ? "" : qsTr("Sigue"), raiz.p.donde, raiz.p.hora, raiz.p.lugar].filter(x => x).join(" · ") : ""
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
        visible: raiz.juega && !raiz.porTerminar
        Layout.fillWidth: true
        spacing: 8
        Text { visible: d.conReloj && !raiz.descanso; text: d.tramos[d.tramo] || ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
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
        visible: !!de && raiz.juega && !raiz.porTerminar
        readonly property var equipo: visible ? d.equipo(raiz.p[de.lado]) : null
        readonly property var jugadores: equipo && d.mio.jugadores ? Array.from(d.mio.jugadores[equipo.id] || []) : []
        function es(datos) {
            if (tarjeta ? d.pedir("tarjeta", Object.assign({ lado: de.lado, color: de.color }, datos)) : d.pedir("quien", datos)) cerrar()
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
                    implicitWidth: 42; implicitHeight: 36; radius: 10; letra: 15; aire: 4
                    text: String(modelData.numero || "?")
                    Accessible.name: modelData.nombre || text
                    ToolTip.visible: hovered && !!modelData.nombre; ToolTip.text: modelData.nombre || ""
                    onClicked: quien.es({ quien: String(modelData.numero || modelData.nombre) })
                }
            }
            GlassButton { implicitHeight: 36; radius: 10; aire: 18; visible: !quien.tarjeta && d.sumas.length === 1; text: qsTr("En contra"); onClicked: quien.es({ tipo: "en_contra" }) }
        }
        TextField {
            visible: quien.jugadores.length === 0
            Layout.fillWidth: true
            placeholderText: qsTr("Número o nombre")
            onAccepted: { const q = text.trim(); if (q !== "") { quien.es({ quien: q }); clear() } }
        }
    }

    // Tarjetas y deshacer.
    RowLayout {
        visible: raiz.juega && !quien.visible && !raiz.porTerminar
        Layout.fillWidth: true
        spacing: 8
        component Tarjeta: Rectangle {
            id: tj
            property string lado: ""
            property string tono: ""
            readonly property int cuantas: raiz.p ? Array.from(raiz.p.tarjetas || []).filter(x => x.lado === lado && x.color === tono).length : 0
            implicitWidth: 34; implicitHeight: 40; radius: 6
            color: tono === "amarilla" ? "#ffd23f" : "#d4212c"
            border { width: activeFocus || zona.containsMouse ? 2 : 0; color: Theme.text }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: (tono === "amarilla" ? qsTr("Amarilla para %1") : qsTr("Roja para %1")).arg(raiz.p ? d.nombre(raiz.p, lado) : "")
            Accessible.onPressAction: poner()
            Keys.onReturnPressed: poner()
            function poner() { raiz.porTarjeta = { lado: lado, color: tono } }
            Text { anchors.centerIn: parent; text: tj.cuantas > 0 ? tj.cuantas : "+"; color: tj.tono === "amarilla" ? "#1d1a05" : "#ffffff"; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
            MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: tj.poner() }
        }
        Tarjeta { lado: "local"; tono: "amarilla" }
        Tarjeta { lado: "local"; tono: "roja" }
        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; text: qsTr("Tarjetas"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Tarjeta { lado: "visitante"; tono: "amarilla" }
        Tarjeta { lado: "visitante"; tono: "roja" }
    }
    GlassButton {
        visible: d.mio.puedeDeshacer === true && !raiz.porTerminar
        Layout.fillWidth: true
        icon: "↶"
        text: qsTr("Deshacer lo último")
        onClicked: { quien.cerrar(); d.pedir("deshacer") }
    }

    // Terminar: se confirma acá mismo, con el resultado a la vista; en la llave, un empate pide los penales.
    Rectangle {
        visible: raiz.porTerminar && raiz.juega
        Layout.fillWidth: true
        implicitHeight: final_.implicitHeight + 28
        radius: 16
        color: Theme.panel
        border.color: Theme.glassBorder
        ColumnLayout {
            id: final_
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            spacing: 10
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: !raiz.juega ? "" : d.empatadoEnLlave ? qsTr("Empataron y uno tiene que pasar. ¿Cómo salieron los penales?")
                      : qsTr("¿Terminó %1?").arg(d.corto(raiz.p, "local") + " " + d.cuenta(raiz.p) + " " + d.corto(raiz.p, "visitante"))
                color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
            RowLayout {
                visible: d.empatadoEnLlave
                Layout.fillWidth: true
                spacing: 8
                Text { text: raiz.p ? d.corto(raiz.p, "local") : ""; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                SpinBox { id: pl; Layout.fillWidth: true; from: 0; to: 30; editable: true }
                SpinBox { id: pv; Layout.fillWidth: true; from: 0; to: 30; editable: true }
                Text { text: raiz.p ? d.corto(raiz.p, "visitante") : ""; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { Layout.fillWidth: true; implicitHeight: 44; text: qsTr("Todavía no"); onClicked: raiz.porTerminar = false }
                GlassButton {
                    Layout.fillWidth: true; implicitHeight: 44; active: true; activeColor: Theme.destacado
                    enabled: !d.empatadoEnLlave || pl.value !== pv.value
                    text: qsTr("Sí, terminó")
                    onClicked: raiz.terminar(d.empatadoEnLlave ? { penalesLocal: pl.value, penalesVisitante: pv.value } : null)
                }
            }
        }
    }
    TorneoRepeticion { visible: raiz.juega && !raiz.porTerminar }
    GlassButton {
        visible: !!raiz.sigue && !raiz.porTerminar
        Layout.fillWidth: true
        implicitHeight: 52; radius: 16; letra: 16
        active: true; activeColor: Theme.destacado
        text: raiz.sigue ? raiz.sigue.texto : ""
        onClicked: raiz.sigue.hace()
    }
    // Lo que no es lo de siempre: terminó antes (un set de más, un abandono) o hubo que parar.
    RowLayout {
        visible: raiz.juega && !raiz.porTerminar
        Layout.fillWidth: true
        spacing: 8
        GlassButton { visible: d.tramo < d.tramos.length - 1; Layout.fillWidth: true; compact: true; text: qsTr("Terminó antes"); onClicked: raiz.preguntarSiTermino() }
        GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("Se suspendió"); onClicked: { if (d.pedir("suspender", {})) Studio.notify(qsTr("Suspendido. Lo jugado queda guardado: en «Resultados» le ponés día y hora."), "ok") } }
    }
    RowLayout {
        visible: !!raiz.p
        Layout.fillWidth: true
        spacing: 8
        Toggle { checked: d.acompana; onToggled: (v) => d.elegirAcompana(v) }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("La imagen acompaña al partido"); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    }
    Item { Layout.fillHeight: true }
}
