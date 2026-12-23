// La puesta en marcha: lo que se hace una vez, para que después ande solo. Cada punto dice si está
// hecho mirando el programa, no una tilde que se olvida; lo que el programa no puede mirar, lo dice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var sis: Studio.system
    readonly property var arranque: sis.inicio || ({})
    readonly property var aparatos: Studio.controlWeb ? Studio.controlWeb.aparatos : []
    readonly property var vivas: ventana && ventana.vivas !== undefined ? ventana.vivas : null
    readonly property var teles: v ? Array.from(v.pantallas) : []
    readonly property string carta: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento.remoto || "" : ""
    readonly property bool hayPrecios: !!v && Array.from(v.listas).some(l => l.items.length > 0)
    readonly property bool todasAndan: teles.length > 0 && !!vivas && teles.every(t => vivas[t.nombre])
    readonly property var puntos: [
        { id: "datos", hecho: hayPrecios || (!!v && v.puestos.length > 0), titulo: qsTr("Los precios o los turnos, cargados"),
          detalle: v && v.privado.faltan.length > 0 ? Array.from(v.privado.faltan).slice(0, 3).map(f => f.texto).join(" ") : "" },
        { id: "teles", hecho: todasAndan, titulo: qsTr("Todas las teles andando"),
          detalle: teles.length === 0 ? qsTr("Agregalas en «Teles», una por pantalla.") : todasAndan ? "" : qsTr("Sin contestar: %1.").arg(teles.filter(t => !vivas || !vivas[t.nombre]).map(t => t.nombre).join(", ")) },
        { id: "arranque", hecho: arranque.activo === true, titulo: qsTr("Que el programa se abra solo al prender la computadora"),
          detalle: "", accion: arranque.activo === true ? "" : qsTr("Prenderlo"), hace: () => { const e = sis.inicioPoner(true); if (e) Studio.notify(e, "error") } },
        { id: "corte", hecho: null, titulo: qsTr("Que todo vuelva después de un corte de luz"),
          detalle: Array.from(arranque.notas || []).join(" ") || qsTr("La computadora tiene que prenderse sola cuando vuelve la luz y entrar sin pedir la clave.") },
        { id: "celular", hecho: aparatos.length > 0, titulo: qsTr("El teléfono de quien atiende, emparejado"),
          detalle: aparatos.length > 0 ? aparatos.map(a => a.nombre).join(", ") : qsTr("Se escanea una vez y queda. Cambia precios, avisos, turnos y teles, nada más.") ,
          accion: qsTr("Emparejar un teléfono"), hace: () => Studio.control.emparejarPaginaUi("mostrador", qsTr("El mostrador")),
          otra: aparatos.length > 0 ? qsTr("Ver los emparejados") : "", haceOtra: () => ventana.sacar("pagina:enlaces") },
        { id: "carta", hecho: carta !== "" ? true : null, titulo: qsTr("El código QR de la carta, si lo vas a usar"),
          detalle: carta !== "" ? qsTr("Imprimilo solo si la dirección es fija: con una que cambia, el papel deja de andar.") : qsTr("Hace falta el acceso desde internet, así el cliente la abre con sus datos."),
          accion: carta !== "" ? qsTr("Ver el código") : "", hace: () => Studio.mostrarQr(carta, qsTr("La carta"), "", "verde") }
    ]
    dato: qsTr("%1 de %2").arg(puntos.filter(p => p.hecho === true).length).arg(puntos.length)

    Connections {
        target: Studio.control
        function onPaginaEmparejada(m) {
            if (m.pagina !== "mostrador") return
            if (m.error) Studio.notify(m.error, "error")
            else Studio.mostrarQr(m.url, qsTr("El mostrador"), qsTr("Escanealo con el teléfono y aprobalo acá."), "verde")
        }
    }
    // Un teléfono que escaneó y espera: se aprueba solo para el oficio, aunque haya pedido más.
    Repeater {
        model: Studio.controlWeb ? Studio.controlWeb.solicitudes : []
        delegate: Rectangle {
            id: pide
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: 62
            radius: Theme.redondeo(14)
            color: Theme.destacado
            RowLayout {
                anchors { fill: parent; leftMargin: 16; rightMargin: 12 }
                spacing: 8
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                    text: qsTr("«%1» quiere entrar (%2).").arg(pide.modelData.nombre || "?").arg(pide.modelData.ip || "?")
                    color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
                }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("No es de acá"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, false, "") }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("Aprobar"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, true, "oficio") }
            }
        }
    }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 10
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.puntos
        delegate: Rectangle {
            id: punto
            required property var modelData
            width: ListView.view.width
            height: fila.implicitHeight + 28
            radius: Theme.redondeo(14)
            color: Theme.panel
            GridLayout {
                id: fila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                // En una columna angosta los botones van abajo, no aplastan el texto.
                readonly property bool angosta: punto.width < 620
                columnSpacing: 14; rowSpacing: 10
                Rectangle {
                    Layout.row: 0; Layout.column: 0
                    implicitWidth: 32; implicitHeight: 32; radius: Theme.redondeo(16)
                    color: punto.modelData.hecho === true ? Theme.ok : "transparent"
                    border { width: punto.modelData.hecho === true ? 0 : 2; color: Theme.textDim }
                    Text { anchors.centerIn: parent; text: punto.modelData.hecho === true ? "✓" : punto.modelData.hecho === null ? "?" : ""; color: punto.modelData.hecho === true ? Theme.sobre(Theme.ok) : Theme.textDim; font { pixelSize: 17; weight: Font.Bold } }
                }
                ColumnLayout {
                    Layout.row: 0; Layout.column: 1
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: punto.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: punto.modelData.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                }
                RowLayout {
                    Layout.row: fila.angosta ? 1 : 0; Layout.column: fila.angosta ? 1 : 2
                    visible: !!punto.modelData.accion || !!punto.modelData.otra
                    spacing: 8
                    GlassButton { visible: !!punto.modelData.otra; implicitHeight: 42; letra: 14; text: punto.modelData.otra || ""; onClicked: punto.modelData.haceOtra() }
                    GlassButton { visible: !!punto.modelData.accion; implicitHeight: 42; letra: 14; text: punto.modelData.accion || ""; onClicked: punto.modelData.hace() }
                }
            }
        }
    }
}
