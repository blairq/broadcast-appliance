// El final de la jornada: lo que hay que pasar y a quién. La planilla para la liga (con nombres y tarjetas),
// los resultados y el enlace para las familias (sin nombres), los minutos para YouTube y los premios.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

ScrollView {
    id: raiz
    contentWidth: availableWidth
    TorneoDatos { id: d }
    readonly property var direccion: Studio.direcciones && Studio.direcciones.porId ? Studio.direcciones.porId.evento : null
    readonly property string enlace: direccion ? direccion.remoto || "" : ""
    // Los suspendidos no son «sin resultado»: lo jugado queda y falta ponerles día y hora.
    readonly property int faltan: d.partidos.filter(p => p.estado !== "final" && !p.motivo && p.dia <= d.mio.dia).length
    readonly property int suspendidos: d.partidos.filter(p => p.estado === "pendiente" && !!p.motivo).length
    function copiar(texto, aviso) { Studio.copiar(texto); Studio.notify(aviso, "ok") }

    component Tarea: Rectangle {
        id: tarea
        property string titulo: ""
        property string detalle: ""
        default property alias botones: fila.data
        Layout.fillWidth: true
        implicitHeight: renglon.implicitHeight + 28
        radius: Theme.redondeo(16)
        color: Theme.panel
        border { width: 1; color: Theme.glassBorder }
        RowLayout {
            id: renglon
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 18; rightMargin: 14 }
            spacing: 14
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: tarea.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                Text { Layout.fillWidth: true; visible: text !== ""; wrapMode: Text.WordWrap; text: tarea.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            }
            RowLayout { id: fila; spacing: 8 }
        }
    }
    component Hacer: GlassButton { implicitHeight: 44; letra: 15; aire: 32; active: true; activeColor: Theme.destacado }

    ColumnLayout {
        width: raiz.availableWidth
        spacing: 10
        Vacio { visible: !d.t; Layout.preferredHeight: 200; texto: qsTr("Acá van a estar los resultados para pasar. Todavía no hay partidos.") }
        Tarea {
            visible: !!d.t && raiz.faltan > 0
            titulo: qsTr("Hay %n partido sin resultado", "", raiz.faltan)
            detalle: qsTr("Cargalo antes de avisarle a la liga. Si no se jugó, tocá «Suspender».")
        }
        Tarea {
            visible: !!d.t && raiz.suspendidos > 0
            titulo: qsTr("Hay %n partido suspendido", "", raiz.suspendidos)
            detalle: qsTr("Lo jugado queda guardado. Cuando se sepa, ponele día y hora nuevos en «Resultados» y vuelve a la lista.")
        }
        Tarea {
            visible: !!d.t
            titulo: qsTr("Para la liga")
            detalle: qsTr("Resultados, goles, tarjetas y goleadores, con nombre y apellido si los cargaste. No lo mandes a un grupo.")
            Hacer { enabled: d.jugados > 0; text: qsTr("Copiar la planilla"); onClicked: raiz.copiar(d.resumen(true), qsTr("Planilla copiada: pegala en el correo para la liga.")) }
        }
        Tarea {
            visible: !!d.t
            titulo: qsTr("Para las familias")
            detalle: raiz.enlace !== "" ? qsTr("Los resultados sin nombres, y el enlace de la página con la llave y la tabla.") : qsTr("Los resultados, sin nombres.")
            GlassButton { visible: raiz.enlace !== ""; implicitHeight: 44; aire: 28; text: qsTr("QR"); onClicked: Studio.mostrarQr(raiz.enlace, d.t.nombre, "", "verde") }
            Hacer { enabled: d.jugados > 0; text: qsTr("Copiar resultados"); onClicked: raiz.copiar(d.resumen(false) + (raiz.enlace !== "" ? "\n\n" + raiz.enlace : ""), qsTr("Resultados copiados: pegalos en WhatsApp.")) }
        }
        Tarea {
            visible: !!d.mio.capitulos && !d.porPartido
            titulo: qsTr("Para YouTube")
            detalle: qsTr("Pegalo en la descripción del video y cada familia salta a su partido.")
            Hacer { text: qsTr("Copiar los minutos"); onClicked: raiz.copiar(d.mio.capitulos, qsTr("Minutos copiados: pegalos en la descripción del video.")) }
        }
        Tarea {
            readonly property var g: Array.from(d.mio.goleadores || [])[0]
            readonly property var v: Array.from(d.mio.vallas || []).find(x => x.pj > 0)
            function de(x) { const e = d.equipo(x.equipo); return e ? e.nombre : "" }
            visible: !!g || !!v
            titulo: qsTr("Para los premios")
            detalle: [g ? qsTr("Goleador: %1, de %2 (%3)").arg(g.nombre).arg(de(g)).arg(g.goles) : "",
                      v ? qsTr("Valla menos vencida: %1, %2 en %n partido", "", v.pj).arg(de(v)).arg(v.gc) : ""].filter(x => x).join("\n")
        }
    }
}
