// Terminar sin que salga una conversación: qué tocar y en qué orden. Cada punto se tilda solo cuando
// de verdad pasó. Tapa y destapa CelebracionEnCurso, también solo cuando ya no sale nada.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Flickable {
    id: pt
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property Rutas rutas: Rutas { }
    readonly property var aire: Studio.aire
    readonly property bool sale: aire.transmitiendo || aire.reconnecting
    readonly property bool graba: aire.recording
    readonly property bool tapada: !!Studio.oficio && !!Studio.oficio.vista && !!Studio.oficio.vista.privado && Studio.oficio.vista.privado.tapado === true
    /// Tapado desde acá: vuelve solo cuando ya no sale nada. Tapado antes (una parte que no se transmite, o
    /// «Tapar un rato» en la celebración) se queda así hasta que alguien lo destape.
    readonly property bool hastaElFinal: tapada && Studio.oficio.vista.privado.alTerminar === true
    /// Hubo algo que terminar desde que se abrió el programa: antes de empezar no hay nada tildado.
    property bool hubo: false
    readonly property bool saleAlgo: sale || graba
    /// El último archivo que se grabó de esta celebración.
    readonly property string ultima: {
        const t = Studio.oficio && Studio.oficio.vista && Studio.oficio.vista.privado ? Array.from(Studio.oficio.vista.privado.tramos || []) : []
        return t.length > 0 ? t[t.length - 1].archivo : ""
    }
    onSaleAlgoChanged: if (saleAlgo) hubo = true
    property string enlace: ""
    property bool eligiendo: false
    function leer() { enlace = String(Studio.uiValor("vivo.url", "")) }
    onVisibleChanged: if (visible) leer()
    Component.onCompleted: { leer(); if (saleAlgo) hubo = true }

    function tapar(si) {
        if (Studio.oficio) Studio.oficio.hacer("tapar", { si: si, alTerminar: true, sinDeshacer: true })
    }

    component Paso: Rectangle {
        id: paso
        property int numero: 0
        property string titulo: ""
        property string que: ""
        property string boton: ""
        property bool hecho: false
        property bool toca: false
        signal tocado()
        Layout.fillWidth: true
        implicitHeight: cuerpo.implicitHeight + 28; radius: Theme.redondeo(14)
        color: Theme.velo(toca ? 0.10 : 0.04)
        border { width: toca ? 2 : 0; color: Theme.accent }
        Rectangle {
            id: marca
            x: 14; y: 14; width: 28; height: 28; radius: Theme.redondeo(14)
            color: paso.hecho ? Theme.ok : "transparent"
            border { width: 2; color: paso.hecho ? Theme.ok : paso.toca ? Theme.accent : Theme.textDim }
            Text { anchors.centerIn: parent; text: paso.hecho ? "✓" : paso.numero; color: paso.hecho ? Theme.sobre(Theme.ok) : Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
        }
        ColumnLayout {
            id: cuerpo
            anchors { left: marca.right; right: parent.right; top: parent.top; margins: 14 }
            spacing: 6
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: paso.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: paso.que; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            GlassButton { visible: paso.boton !== ""; active: paso.toca; text: paso.boton; onClicked: paso.tocado() }
        }
    }

    ColumnLayout {
        id: hoja
        x: 14; y: 14
        width: pt.width - 28
        spacing: 8
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: pt.saleAlgo ? qsTr("Esperá a que termine el último canto") : pt.hubo || pt.ultima !== "" ? qsTr("Ya no sale nada") : qsTr("Todavía no empezó")
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: pt.saleAlgo ? qsTr("La gente se queda conversando y los micrófonos siguen abiertos. Seguí este orden.")
                  : pt.hubo || pt.ultima !== "" ? qsTr("Podés apagar los micrófonos y las cámaras.") : qsTr("Cuando salgas en vivo o grabes, acá vas a ver cómo terminar.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        Paso {
            numero: 1; titulo: qsTr("Tapar la imagen y el sonido")
            que: pt.hastaElFinal && pt.saleAlgo ? qsTr("En las casas ya no se ve ni se oye. Vuelve solo cuando termines todo.")
                 : pt.tapada && pt.saleAlgo ? qsTr("Ya estaba tapado desde la celebración, y así no vuelve solo: la próxima vez empezaría tapado. Tocá el botón para que vuelva cuando termines todo.")
                 : qsTr("Nadie escucha lo que se habla después. Tampoco queda en la grabación.")
            hecho: pt.hubo && (pt.hastaElFinal || !pt.saleAlgo); toca: pt.saleAlgo && !pt.hastaElFinal
            boton: !pt.saleAlgo ? "" : pt.hastaElFinal ? qsTr("Volver a mostrar") : pt.tapada ? qsTr("Dejarlo tapado hasta el final") : qsTr("Tapar")
            onTocado: pt.tapar(!pt.hastaElFinal)
        }
        Paso {
            numero: 2; titulo: qsTr("Terminar el vivo")
            que: qsTr("El video queda en el canal, en el mismo enlace.")
            hecho: pt.hubo && !pt.sale; toca: pt.sale && pt.tapada
            boton: pt.sale ? qsTr("Terminar el vivo") : ""
            onTocado: ApplicationWindow.window.confirmStopStream()
        }
        Paso {
            numero: 3; titulo: qsTr("Dejar de grabar")
            que: pt.graba ? qsTr("Se está grabando: %1").arg(Theme.cronometro(pt.aire.grabaDesdeMs, Reloj.ahora)) : qsTr("El video queda en esta computadora.")
            hecho: pt.hubo && !pt.graba; toca: pt.graba && !pt.sale
            boton: pt.graba ? qsTr("Dejar de grabar") : ""
            onTocado: ApplicationWindow.window.pedirGrabar()
        }
        Paso {
            numero: 4; titulo: qsTr("Mirar la grabación")
            que: qsTr("Abrila y fijate que se vea y se oiga, al principio y al final.")
            toca: pt.hubo && !pt.saleAlgo
            boton: !pt.graba && pt.ultima !== "" ? qsTr("Abrir la carpeta") : ""
            onTocado: Qt.openUrlExternally(pt.rutas.url(pt.ultima.replace(/[\\/][^\\/]*$/, "")))
        }
        Paso {
            numero: 5; titulo: qsTr("Separar un momento para la familia")
            que: pt.graba ? qsTr("Se puede cuando termina la grabación.")
                 : pt.ultima === "" ? qsTr("Hace falta una grabación de esta celebración: los momentos se anotan mientras se graba.")
                 : qsTr("Una promesa, un bautismo o un canto, en su propio video y con la misma calidad.")
            boton: pt.graba || pt.ultima === "" ? "" : momentos.visible ? qsTr("Cerrar") : qsTr("Elegir el momento")
            onTocado: pt.eligiendo = !pt.eligiendo
        }
        VideosDeMomentos {
            id: momentos
            visible: pt.eligiendo && !pt.graba && pt.ultima !== ""
            Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 14
        }
        Paso {
            numero: 6; titulo: qsTr("Mandar el enlace")
            que: pt.enlace !== "" ? pt.enlace : qsTr("Esta celebración no tiene un vivo armado. Para la familia, mandá el archivo de la grabación.")
            boton: pt.enlace !== "" ? qsTr("Copiar el enlace") : ""
            onTocado: { Studio.copiar(pt.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") }
        }
        Paso {
            visible: pantallas.deLaGente.length > 0
            numero: 7; titulo: qsTr("Apagar el proyector")
            que: qsTr("Antes de cerrar el programa: si no, en la pared se ve el escritorio de esta computadora.")
        }
        PantallasDeSala { id: pantallas }
    }
}
