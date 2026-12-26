// Todos los partidos, en orden, con su resultado. Tocar uno lo abre para cargarlo o corregirlo: los tantos,
// los penales si hacen falta, y nada más. Al guardar, la base rehace la tabla y la llave. Arriba, lo que se
// pasa por mensaje: los resultados y el enlace de la página.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    TorneoDatos { id: d }
    /// El partido abierto para cargar.
    property string abierto: ""
    /// Quiénes jugaban el partido abierto, por nombre. Si cambia (se armó otro torneo, que repite los ids), se cierra.
    property string abiertoCon: ""
    readonly property bool sigueAbierto: { const p = d.partidos.find(x => x.id === abierto); return !!p && (d.nombre(p, "local") + "|" + d.nombre(p, "visitante")) === abiertoCon }
    // Después, no en el acto: cerrarlo cambia `abierto`, de lo que sale `sigueAbierto`.
    onSigueAbiertoChanged: if (!sigueAbierto) Qt.callLater(cerrarElViejo)
    function cerrarElViejo() { if (!sigueAbierto) abierto = "" }
    readonly property var direccion: Studio.direcciones && Studio.direcciones.porId ? Studio.direcciones.porId.evento : null
    readonly property string enlace: direccion ? direccion.remoto || "" : ""
    function copiar(texto, aviso) { Studio.copiar(texto); Studio.notify(aviso, "ok") }

    Vacio { visible: !d.t; texto: qsTr("Todavía no hay partidos. Cargá los equipos en «Preparar» y el programa arma el fixture.") }

    RowLayout {
        visible: !!d.t
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: d.t ? d.t.nombre : ""; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }
        // El fixture: los partidos del día, con su hora.
        TorneoAlPublico { datos: d; cual: "fixture" }
        GlassButton { text: qsTr("Copiar el enlace"); visible: raiz.enlace !== ""; onClicked: raiz.copiar(raiz.enlace, qsTr("Enlace copiado: pegalo en WhatsApp.")) }
        GlassButton { text: qsTr("QR"); visible: raiz.enlace !== ""; onClicked: Studio.mostrarQr(raiz.enlace, d.t.nombre, "", "verde") }
        GlassButton { active: true; activeColor: Theme.destacado; enabled: d.jugados > 0
                      text: qsTr("Copiar resultados"); onClicked: raiz.copiar(d.resumen(false), qsTr("Resultados copiados: pegalos en WhatsApp.")) }
    }
    // Un sábado siempre se atrasa: se corre todo lo que falta, y la página y la placa lo dicen solas.
    RowLayout {
        visible: d.faltanHoy > 0
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("¿Vienen atrasados? Corré lo que falta jugar hoy."); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        GlassButton { compact: true; text: qsTr("−5 min"); onClicked: d.pedir("correr", { minutos: -5 }) }
        GlassButton { compact: true; text: qsTr("+5 min"); onClicked: d.pedir("correr", { minutos: 5 }) }
        GlassButton { compact: true; text: qsTr("+15 min"); onClicked: d.pedir("correr", { minutos: 15 }) }
    }

    ListView {
        id: lista
        visible: !!d.t
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        // La cantidad y no la lista: un gol no tiene que rearmar las filas ni cerrar la abierta.
        model: d.partidos.length
        // Con varias fechas cargadas, se abre donde va el torneo.
        Component.onCompleted: { const p = d.enMarcador, i = p ? d.partidos.findIndex(x => x.id === p.id) : -1; if (i > 3) positionViewAtIndex(i, ListView.Center) }
        delegate: Column {
          id: renglon
          required property int index
          readonly property var este: d.partidos[index] || ({})
          readonly property bool abreDia: d.variosDias && (index === 0 || (d.partidos[index - 1] || {}).dia !== este.dia)
          width: lista.width - 12
          Text { visible: renglon.abreDia; topPadding: renglon.index > 0 ? 12 : 0; bottomPadding: 6; text: d.dia(renglon.este.dia) || qsTr("Sin día"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
          Rectangle {
            id: fila
            readonly property int index: renglon.index
            readonly property var p: d.partidos[index] || ({ id: "", estado: "", tantos: [] })
            readonly property bool enJuego: p.estado === "en_juego"
            readonly property bool abierta: raiz.abierto === p.id && !!p.id
            readonly property bool cargable: !!p.local && !!p.visitante
            /// El del marcador se lleva en «El partido»: guardarlo acá lo daría por terminado.
            readonly property bool esElDelMarcador: enJuego && !!d.actual && d.actual.id === p.id
            /// Tocó los tantos. Sin eso, lo que se resalta es cambiar el horario.
            property bool toco: false
            /// Ya se le preguntó si salió 0 a 0, o si de verdad terminó.
            property bool seguro: false
            /// Ya se le preguntó si de verdad se borra el resultado.
            property bool borrar: false
            /// Para la tarjeta que se agrega después del partido: de qué lado.
            property string ladoTarjeta: "local"
            readonly property bool pidePenales: abierta && d.hayQueDesempatar(p, gl.value, gv.value, toco || seguro)
            /// El resultado como estaba cuando se cargaron los casilleros.
            property string vio: ""
            readonly property string huella: JSON.stringify([p.estado || "", d.tantos(p, "local"), d.tantos(p, "visitante"), p.penales || null])
            /// Mientras se editaba, el resultado llegó por otro lado (un celular, el asistente).
            readonly property bool cambio: abierta && toco && vio !== "" && huella !== vio
            // Si no tocó nada, los casilleros siguen al resultado; si tocó, se le avisa antes de guardar.
            onHuellaChanged: if (abierta && !toco) cargar()
            function cargar() {
                gl.value = d.tantos(p, "local"); gv.value = d.tantos(p, "visitante")
                pl.value = p.penales ? p.penales.local : 0; pv.value = p.penales ? p.penales.visitante : 0
                vio = huella
            }
            function abrir() {
                if (esElDelMarcador) return Studio.notify(qsTr("Este se está jugando: llevalo a la derecha, en «El partido»."), "aviso")
                toco = false; seguro = false; borrar = false
                if (!cargable) return Studio.notify(qsTr("Falta saber quién juega: depende de otro partido."), "aviso")
                cargar()
                raiz.abiertoCon = d.nombre(p, "local") + "|" + d.nombre(p, "visitante")
                raiz.abierto = abierta ? "" : p.id
            }
            function cambiarHorario() {
                const cuando = d.diaIso(elDia.text)
                if (cuando === "") return Studio.notify(qsTr("Ese día no existe. Revisalo y probá de nuevo."), "aviso")
                if (d.pedir("partido", { id: p.id, dia: cuando, hora: laHora.text.replace(/^:$/, "") })) raiz.abierto = ""
            }
            // Al abrirse, entra entera: los botones de abajo no quedan tapados.
            onHeightChanged: if (abierta) Qt.callLater(() => lista.positionViewAtIndex(index, ListView.Contain))
            function guardar() {
                const aCero = gl.value === 0 && gv.value === 0 && (p.estado === "pendiente" || d.tantos(p, "local") + d.tantos(p, "visitante") > 0)
                if (!seguro && (enJuego || cambio || aCero)) { seguro = true; return }
                const r = { id: p.id, tantosLocal: gl.value, tantosVisitante: gv.value }
                if (pidePenales) Object.assign(r, { penalesLocal: pl.value, penalesVisitante: pv.value })
                if (d.pedir("resultado", r)) raiz.abierto = ""
            }
            width: parent.width
            height: contenido.implicitHeight + 20
            radius: Theme.redondeo(14)
            color: abierta || raton.containsMouse ? Theme.velo(0.08) : Theme.panel
            border { width: enJuego || activeFocus ? 2 : 1; color: enJuego ? Theme.live : activeFocus ? Theme.text : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: d.nombre(p, "local") + " " + d.cuenta(p) + " " + d.nombre(p, "visitante")
            Accessible.onPressAction: abrir()
            Keys.onReturnPressed: abrir()
            MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: fila.abrir() }

            component Nombre: Row {
                id: nm
                property string lado: ""
                readonly property bool gano: fila.p.ganador === lado
                spacing: 10
                layoutDirection: lado === "local" ? Qt.RightToLeft : Qt.LeftToRight
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 14; height: 14; radius: 7; visible: !!fila.p[nm.lado]
                            color: fila.p.id ? d.color(fila.p, nm.lado) : "transparent"; border { width: 1; color: Theme.glassBorder } }
                Text {
                    width: Math.min(implicitWidth, nm.width - 24); elide: Text.ElideRight
                    text: d.nombre(fila.p, nm.lado)
                    color: fila.p[nm.lado] ? Theme.text : Theme.textDim
                    font { family: Theme.font; pixelSize: 16; weight: nm.gano ? Font.Bold : Font.Medium }
                }
            }
            ColumnLayout {
                id: contenido
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10; leftMargin: 14; rightMargin: 14 }
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { Layout.preferredWidth: 46; text: fila.p.motivo && fila.p.estado === "pendiente" ? "" : fila.p.hora || ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                    Nombre { Layout.fillWidth: true; Layout.preferredWidth: 100; lado: "local" }
                    Text {
                        Layout.preferredWidth: 104; horizontalAlignment: Text.AlignHCenter
                        // Un suspendido con algo jugado muestra cómo quedó: lo jugado vale.
                        text: fila.p.estado === "pendiente" && !fila.p.empezado ? qsTr("vs.") : d.tantos(fila.p, "local") + " - " + d.tantos(fila.p, "visitante")
                        color: fila.enJuego ? Theme.live : fila.p.estado === "pendiente" ? Theme.textDim : Theme.text
                        font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold }
                    }
                    Nombre { Layout.fillWidth: true; Layout.preferredWidth: 100; lado: "visitante" }
                    Text {
                        Layout.preferredWidth: 160; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight
                        text: fila.enJuego ? qsTr("Ahora · %1").arg(fila.p.minuto ? fila.p.minuto + "'" : d.nombreDelTiempo(fila.p.tiempo)) : fila.p.penales ? qsTr("%1 - %2 en penales").arg(fila.p.penales.local).arg(fila.p.penales.visitante) : d.global(fila.p) || fila.p.motivo || fila.p.donde || ""
                        color: fila.enJuego ? Theme.live : Theme.textDim; font { family: Theme.font; pixelSize: 13; weight: fila.enJuego ? Font.Bold : Font.Normal }
                    }
                }
                RowLayout {
                    visible: fila.abierta
                    Layout.fillWidth: true
                    spacing: 10
                    Item { Layout.fillWidth: true }
                    SpinBox { id: gl; from: 0; to: 199; editable: true; onValueModified: { fila.toco = true; fila.seguro = false } Accessible.name: qsTr("Tantos de %1").arg(d.nombre(fila.p, "local")) }
                    Text { text: "-"; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22 } }
                    SpinBox { id: gv; from: 0; to: 199; editable: true; onValueModified: { fila.toco = true; fila.seguro = false } Accessible.name: qsTr("Tantos de %1").arg(d.nombre(fila.p, "visitante")) }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    visible: fila.pidePenales
                    Layout.fillWidth: true
                    spacing: 10
                    Item { Layout.fillWidth: true }
                    Text { text: qsTr("Penales"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                    SpinBox { id: pl; from: 0; to: 30; editable: true; onValueModified: { fila.toco = true; fila.seguro = false } }
                    SpinBox { id: pv; from: 0; to: 30; editable: true; onValueModified: { fila.toco = true; fila.seguro = false } }
                    Item { Layout.fillWidth: true }
                }
                // Las tarjetas: se corrigen también después del partido. La planilla de la liga sale de acá.
                Flow {
                    visible: fila.abierta && (fila.p.estado === "final" || !!fila.p.empezado) && (d.usa("amarilla") || d.usa("roja"))
                    Layout.fillWidth: true
                    spacing: 6
                    Text { height: 34; verticalAlignment: Text.AlignVCenter; text: qsTr("Tarjetas:"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                    Repeater {
                        model: Array.from(fila.p.tarjetas || []).filter(x => x.id)
                        delegate: GlassButton {
                            required property var modelData
                            compact: true
                            text: "✕ " + (modelData.color === "roja" ? qsTr("Roja") : modelData.color === "amarilla" ? qsTr("Amarilla") : modelData.color) + " · " + (modelData.nombre || modelData.quien || d.corto(fila.p, modelData.lado))
                            Accessible.name: qsTr("Quitar la tarjeta de %1").arg(modelData.nombre || modelData.quien || d.nombre(fila.p, modelData.lado))
                            onClicked: d.pedir("quitar_tarjeta", { id: fila.p.id, tarjeta: modelData.id })
                        }
                    }
                    GlassButton { compact: true; text: d.corto(fila.p, fila.ladoTarjeta); Accessible.name: qsTr("De qué equipo es la tarjeta que se agrega")
                                  onClicked: fila.ladoTarjeta = fila.ladoTarjeta === "local" ? "visitante" : "local" }
                    TextField { id: deQuien; width: 120; maximumLength: 60; placeholderText: qsTr("Número o nombre"); Accessible.name: qsTr("Para quién es la tarjeta") }
                    GlassButton { visible: d.usa("amarilla"); compact: true; text: qsTr("+ Amarilla"); onClicked: { if (d.pedir("tarjeta", { id: fila.p.id, lado: fila.ladoTarjeta, color: "amarilla", quien: deQuien.text.trim() })) deQuien.clear() } }
                    GlassButton { visible: d.usa("roja"); compact: true; text: qsTr("+ Roja"); onClicked: { if (d.pedir("tarjeta", { id: fila.p.id, lado: fila.ladoTarjeta, color: "roja", quien: deQuien.text.trim() })) deQuien.clear() } }
                }
                // Cuándo se juega, o dónde quedó el video.
                RowLayout {
                    visible: fila.abierta
                    Layout.fillWidth: true
                    spacing: 8
                    Item { Layout.fillWidth: true }
                    TextField { id: elDia; visible: fila.p.estado === "pendiente"; Layout.preferredWidth: 120; text: d.diaEscrito(fila.p.dia); inputMask: "99/99/9999"; Accessible.name: qsTr("Día") }
                    TextField { id: laHora; visible: fila.p.estado === "pendiente"; Layout.preferredWidth: 66; text: fila.p.hora || ""; inputMask: "99:99"; Accessible.name: qsTr("Hora") }
                    GlassButton { visible: fila.p.estado === "pendiente"; active: !fila.toco; activeColor: Theme.destacado; text: qsTr("Cambiar el horario"); onClicked: fila.cambiarHorario() }
                    TextField { id: elVideo; visible: fila.p.estado === "final"; Layout.preferredWidth: 300; text: fila.p.video || ""; placeholderText: qsTr("Enlace del video, para la página"); Accessible.name: qsTr("Enlace del video") }
                    GlassButton { visible: fila.p.estado === "final"; compact: true; text: qsTr("Guardar el enlace"); onClicked: { if (d.pedir("partido", { id: fila.p.id, video: elVideo.text.trim() })) raiz.abierto = "" } }
                    Item { Layout.fillWidth: true }
                }
                RowLayout {
                    visible: fila.abierta
                    Layout.fillWidth: true
                    spacing: 8
                    GlassButton { visible: fila.p.estado === "pendiente" && !fila.p.motivo; text: qsTr("Suspender"); onClicked: { if (d.pedir("suspender", { id: fila.p.id })) raiz.abierto = "" } }
                    GlassButton { visible: fila.p.estado === "pendiente" && !d.actual; text: qsTr("Jugar este ahora"); onClicked: { if (d.pedir("jugar", { id: fila.p.id, arranca: true })) raiz.abierto = "" } }
                    // Con otro en el marcador: este se lleva desde un celular, y la página muestra los dos.
                    GlassButton { visible: fila.p.estado === "pendiente" && !!d.actual; text: qsTr("Empieza en otra cancha")
                                  onClicked: { if (d.pedir("jugar", { id: fila.p.id, otraCancha: true })) { raiz.abierto = ""; Studio.notify(qsTr("Empezó. Llevalo desde un celular: «Partidos», y tocar ese partido."), "ok") } } }
                    GlassButton { visible: fila.enJuego; text: qsTr("Pasarlo al marcador"); onClicked: { if (d.pedir("jugar", { id: fila.p.id })) raiz.abierto = "" } }
                    GlassButton { visible: fila.p.estado === "final"; active: fila.borrar; activeColor: Theme.live
                                  text: fila.borrar ? qsTr("Sí, borrar el resultado") : qsTr("No se jugó: borrar el resultado")
                                  onClicked: { if (!fila.borrar) { fila.borrar = true; return } if (d.pedir("borrar_resultado", { id: fila.p.id })) raiz.abierto = "" } }
                    Item { Layout.fillWidth: true }
                    Text { visible: fila.cambio; Layout.maximumWidth: 360; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 13 }
                           text: qsTr("Mientras lo cargabas, llegó otro resultado: %1. Si guardás, queda el tuyo.").arg(d.cuenta(fila.p)) }
                    GlassButton { text: qsTr("Cancelar"); onClicked: raiz.abierto = "" }
                    GlassButton { active: fila.toco || fila.seguro || fila.p.estado !== "pendiente"; activeColor: Theme.destacado; enabled: !fila.pidePenales || pl.value !== pv.value
                                  text: fila.seguro ? (fila.cambio ? qsTr("Sí, guardar el mío") : fila.enJuego ? qsTr("Sí, terminó") : qsTr("Sí, salió 0 a 0")) : fila.p.estado === "final" ? qsTr("Corregir el resultado") : qsTr("Guardar el resultado"); onClicked: fila.guardar() }
                }
            }
          }
        }
    }
}
