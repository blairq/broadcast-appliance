// Terminar sin que salga una conversación: qué tocar y en qué orden. Cada punto se tilda solo cuando
// de verdad pasó. Lo que se tapa acá lo destapa CelebracionEnCurso cuando ya no sale nada.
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

    readonly property var aire: Studio.aire
    readonly property bool sale: aire.transmitiendo || aire.reconnecting
    readonly property bool graba: aire.recording
    readonly property bool tapada: !!Studio.salidas.placa.ftb
    /// Hubo algo que terminar desde que se abrió el programa: antes de empezar no hay nada tildado.
    property bool hubo: false
    readonly property bool saleAlgo: sale || graba
    onSaleAlgoChanged: if (saleAlgo) hubo = true
    property string enlace: ""
    property bool eligiendo: false
    function leer() { enlace = String(Studio.uiValor("vivo.url", "")) }
    onVisibleChanged: if (visible) leer()
    Component.onCompleted: { leer(); if (saleAlgo) hubo = true }

    function tapar(si) {
        Studio.uiGuardar("celebracion.tapada", si)
        Studio.salidas.ftbUi(si, 1200, "bajar")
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
            text: pt.saleAlgo ? qsTr("Esperá a que termine el último canto") : pt.hubo ? qsTr("Ya no sale nada") : qsTr("Todavía no empezó")
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: pt.saleAlgo ? qsTr("La gente se queda conversando y los micrófonos siguen abiertos. Seguí este orden.")
                  : pt.hubo ? qsTr("Podés apagar los micrófonos y las cámaras.") : qsTr("Cuando salgas en vivo o grabes, acá vas a ver cómo terminar.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        Paso {
            numero: 1; titulo: qsTr("Tapar la imagen y el sonido")
            que: pt.tapada && pt.saleAlgo ? qsTr("En las casas ya no se ve ni se oye. Vuelve solo cuando termines todo.") : qsTr("Se van apagando de a poco. Nadie escucha lo que se habla después.")
            hecho: pt.hubo && (pt.tapada || !pt.saleAlgo); toca: pt.saleAlgo && !pt.tapada
            boton: !pt.saleAlgo ? "" : pt.tapada ? qsTr("Volver a mostrar") : qsTr("Tapar")
            onTocado: pt.tapar(!pt.tapada)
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
            boton: Studio.historico && Studio.historico.enCurso ? qsTr("Abrir la carpeta") : ""
            onTocado: Studio.historico.abrirCarpeta(Studio.historico.enCurso, "Grabaciones")
        }
        Paso {
            visible: momentos.cortes.length > 0
            numero: 5; titulo: qsTr("Separar un momento para la familia")
            que: qsTr("Los votos, el bautismo o un canto, en su propio video y con la misma calidad.")
            boton: pt.graba ? "" : momentos.visible ? qsTr("Cerrar") : qsTr("Elegir el momento")
            onTocado: pt.eligiendo = !pt.eligiendo
        }
        VideosDeMomentos {
            id: momentos
            visible: pt.eligiendo && !pt.graba && cortes.length > 0
            Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 14
        }
        Paso {
            numero: momentos.cortes.length > 0 ? 6 : 5; titulo: qsTr("Mandar el enlace")
            que: pt.enlace !== "" ? pt.enlace : qsTr("Esta celebración no tiene un vivo armado. Para la familia, mandá el archivo de la grabación.")
            boton: pt.enlace !== "" ? qsTr("Copiar el enlace") : ""
            onTocado: { Studio.copiar(pt.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") }
        }
    }
}
