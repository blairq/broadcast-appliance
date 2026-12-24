// La agenda del día en una sala: quién habla, cuánto le queda y a qué hora va a ser lo que sigue. Lo
// calcula oficio/Agenda.cpp; acá se ve y se toca. Con dos salas se puede mirar y llevar cualquiera: la que
// se transmite se elige aparte. Lo que además cambia la imagen o el sonido lo hace Conferencias.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var p: Studio.oficio.vista.privado || ({})
    readonly property var charlas: p.charlas || []
    readonly property var ventana: ApplicationWindow.window
    readonly property var fila: ventana && ventana.fila !== undefined ? ventana.fila : p.enCurso || null
    readonly property var lista: fila ? charlas.filter(c => c.dia === fila.dia && c.sala === fila.sala) : []
    readonly property var actual: fila && fila.actual ? lista.find(c => c.id === fila.actual) || null : null
    readonly property var salas: Object.keys(p.porSala || {})
    readonly property bool bajo: height < 480 ///< en una pantalla chica, más lugar para lo que sigue
    readonly property bool sale: !!fila && (!p.salaAlAire || fila.sala === p.salaAlAire)
    readonly property bool faltaDecirSala: p.faltaSala === true
    /// La que se terminó recién, por si fue sin querer.
    readonly property var recien: actual ? null : lista.filter(c => c.estado === "hecho" && Reloj.ahora - c.terminoMs < 10 * 60000).sort((a, b) => b.terminoMs - a.terminoMs)[0] || null
    readonly property int quedan: actual ? Math.round((actual.terminaMs - Reloj.ahora) / 1000) : 0
    readonly property string aviso: raiz.fila ? (p.avisos || {})[raiz.fila.sala] || "" : ""
    property bool escribiendo: false
    onEscribiendoChanged: if (!escribiendo && ventana && ventana.volverAlPasador) ventana.volverAlPasador()
    readonly property bool preguntando: !!actual && actual.preguntasMs > 0 && Reloj.ahora >= actual.preguntasMs
    dato: fila && fila.atrasoMin > 0 ? qsTr("%n min tarde", "", fila.atrasoMin) : ""

    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
        else if (Studio.oficio.vista.privado.nota) Studio.notify(Studio.oficio.vista.privado.nota, "ok")
    }

    Vacio {
        visible: !raiz.fila
        texto: raiz.charlas.length === 0 ? qsTr("Todavía no hay programa. Pegalo en «Preparar» o pedíselo al asistente.")
                                         : qsTr("No queda ninguna charla por delante.")
        accion: raiz.charlas.length === 0 ? qsTr("Cargar el programa") : ""
        onPedido: ApplicationWindow.window.irA("1")
    }
    Item { visible: !raiz.fila; Layout.fillHeight: true }

    Flow {
        visible: raiz.salas.length > 1
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: raiz.salas
            delegate: GlassButton {
                required property string modelData
                compact: true
                text: modelData || qsTr("Sin sala")
                icon: modelData === raiz.p.salaAlAire ? "●" : ""
                Accessible.name: modelData === raiz.p.salaAlAire ? qsTr("%1, se transmite").arg(text) : text
                active: !!raiz.fila && raiz.fila.sala === modelData; activeColor: Theme.destacado
                onClicked: raiz.ventana.salaMirada = modelData
            }
        }
        GlassButton {
            visible: raiz.faltaDecirSala || !raiz.sale
            compact: true
            text: qsTr("Transmitir esta sala")
            onClicked: raiz.ventana.confirm({ title: qsTr("¿Transmitir «%1»?").arg(raiz.fila.sala || qsTr("Sin sala")), text: qsTr("El nombre en pantalla, la cartelera y lo que se anota de la grabación pasan a ser de esa sala. La escena la elegís vos."),
                                              accept: qsTr("Transmitir esta sala"), reject: qsTr("Cancelar"), peligro: false, action: () => raiz.hacer("al_aire", { sala: raiz.fila.sala }) })
        }
    }
    Text {
        visible: raiz.faltaDecirSala
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Decí qué sala se transmite. Mientras tanto, con charlas a la vez en dos salas no sale ningún nombre en pantalla, las pausas no tapan ni silencian nada, no se anota la grabación de ninguna charla y no se puede salir en vivo.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
    }
    ADistancia { visible: hace; charla: raiz.actual || raiz.lista.find(c => c.id === (raiz.fila || {}).sigue) || null }

    // Quién habla y cuánto le queda.
    Rectangle {
        id: ahora
        visible: !!raiz.actual
        readonly property color fondo: raiz.quedan < 0 ? Theme.live : raiz.quedan <= 300 || raiz.preguntando ? Theme.amber : Theme.destacado
        readonly property color letra: Theme.sobre(fondo)
        Layout.fillWidth: true
        implicitHeight: cuerpo.implicitHeight + (raiz.bajo ? 14 : 24)
        radius: Theme.redondeo(16)
        color: fondo
        ColumnLayout {
            id: cuerpo
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: raiz.bajo ? 7 : 12 }
            spacing: raiz.bajo ? 0 : 2
            Text { text: raiz.quedan < 0 ? qsTr("Se pasó") : raiz.preguntando ? qsTr("Preguntas, le quedan") : qsTr("Le quedan")
                   color: ahora.letra; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
            Text { text: Theme.mmss(Math.abs(raiz.quedan)); color: ahora.letra
                   font { family: Theme.letraTitulo; pixelSize: raiz.bajo ? 28 : 44; weight: Font.Bold } }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap; maximumLineCount: raiz.bajo ? 1 : 2; elide: Text.ElideRight
                text: raiz.actual ? raiz.actual.titulo : ""; textFormat: Text.PlainText
                color: ahora.letra; font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight
                visible: text !== ""
                text: raiz.actual ? raiz.actual.quien : ""; textFormat: Text.PlainText
                color: ahora.letra; font { family: Theme.font; pixelSize: 13 }
            }
        }
    }
    // Los botones de la charla. Si en una pantalla chica no entran todos, se deslizan: la lista no se pierde.
    Flickable {
        id: mandos
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.preferredHeight: contentHeight
        Layout.maximumHeight: contentHeight
        Layout.minimumHeight: Math.min(contentHeight, 66)
        visible: contentHeight > 0
        contentHeight: botones.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: botones
            width: mandos.width
            spacing: raiz.bajo ? 6 : 10
            RowLayout {
                visible: !!raiz.actual
                Layout.fillWidth: true
                spacing: 6
                GlassButton { compact: true; text: qsTr("−5"); Accessible.name: qsTr("Sacarle 5 minutos"); onClicked: raiz.hacer("sumar", { id: raiz.actual.id, minutos: -5 }) }
                GlassButton { compact: true; text: qsTr("+5 min"); onClicked: raiz.hacer("sumar", { id: raiz.actual.id, minutos: 5 }) }
                GlassButton { Layout.fillWidth: true; compact: true; text: qsTr("Tocada por error"); onClicked: raiz.ventana.volverLa(raiz.actual) }
            }
            GlassButton {
                visible: !!raiz.recien
                Layout.fillWidth: true
                icon: "↩"; text: qsTr("Volver a la anterior")
                Accessible.name: raiz.recien ? qsTr("Volver a «%1»").arg(raiz.recien.titulo) : text
                onClicked: raiz.ventana.volverLa(raiz.recien)
            }
            // En un panel, el nombre en pantalla es el de quien tiene la palabra.
            Flow {
                visible: !!raiz.actual && raiz.sale && raiz.actual.nombres.length > 1
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: raiz.actual && raiz.actual.nombres.length > 1 ? raiz.actual.nombres : []
                    delegate: GlassButton {
                        required property string modelData
                        compact: true; text: modelData
                        Accessible.name: qsTr("Poner en pantalla el nombre de %1").arg(modelData)
                        active: raiz.p.habla === modelData; activeColor: Theme.destacado
                        onClicked: raiz.hacer("habla", { nombre: active ? "" : modelData })
                    }
                }
            }
            // Habla alguien que no dio permiso para su video: la placa tapa la imagen y el sonido sigue.
            GlassButton {
                readonly property bool puesta: Studio.salidas.placa.placa === true
                visible: Studio.aire.transmitiendo && raiz.sale && !!raiz.actual && raiz.actual.quien !== "" && !raiz.actual.publicarVideo
                Layout.fillWidth: true; compact: true
                text: puesta ? qsTr("Sacar la placa") : qsTr("Sin permiso de video: poner la placa")
                active: !puesta; activeColor: Theme.warn
                onClicked: Studio.salidas.placaUi(!puesta, puesta ? "" : raiz.actual.titulo, "", 600)
            }
            // El sonido que sale: se cierra solo en las pausas.
            GlassButton {
                readonly property bool mudo: !!raiz.ventana && raiz.ventana.mudo === true
                visible: raiz.sale && (mudo || (!!raiz.actual && raiz.actual.tipo === "pausa"))
                Layout.fillWidth: true; compact: true
                active: true; activeColor: mudo ? Theme.live : Theme.warn
                text: mudo ? qsTr("Sonido cerrado: abrirlo") : qsTr("El sonido está saliendo: cerrarlo")
                onClicked: raiz.ventana.silenciar(!mudo)
            }
            // El mensaje en el reloj del orador, sin que lo oiga el público.
            GlassButton {
                visible: !!raiz.actual && raiz.actual.tipo !== "pausa"
                Layout.fillWidth: true; compact: true
                text: raiz.aviso !== "" ? qsTr("En su reloj: %1").arg(raiz.aviso) : qsTr("Mensaje en su reloj")
                active: raiz.aviso !== ""; activeColor: Theme.destacado
                onClicked: raiz.escribiendo = !raiz.escribiendo
            }
            ColumnLayout {
                visible: !!raiz.actual && raiz.escribiendo
                Layout.fillWidth: true
                spacing: 6
                function mandar(texto) { raiz.hacer("avisar", { sala: raiz.fila.sala, texto: texto }); propio.text = ""; raiz.escribiendo = false }
                id: mensajes
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [qsTr("Más cerca del micrófono"), qsTr("Más despacio"), qsTr("Pasemos a las preguntas"), qsTr("Hay que cerrar")]
                        delegate: GlassButton { required property string modelData; compact: true; text: modelData; onClicked: mensajes.mandar(modelData) }
                    }
                    GlassButton { visible: raiz.aviso !== ""; compact: true; text: qsTr("Sacarlo"); onClicked: mensajes.mandar("") }
                }
                TextField {
                    id: propio
                    Layout.fillWidth: true
                    maximumLength: 60
                    placeholderText: qsTr("Otro mensaje, y Enter")
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 14 }
                    Accessible.name: qsTr("Mensaje en su reloj")
                    onAccepted: if (text.trim() !== "") mensajes.mandar(text.trim())
                }
            }
            GlassButton {
                // Si la pausa alcanza para absorber el atraso, no hay nada que recuperar.
                visible: raiz.lista.some(c => c.estado === "pendiente" && c.tipo !== "pausa" && c.atrasoMin > 0)
                Layout.fillWidth: true; compact: true
                text: qsTr("Recuperar con las preguntas")
                onClicked: raiz.hacer("recuperar", { sala: raiz.fila.sala, dia: raiz.fila.dia })
            }
            GlassButton {
                visible: raiz.lista.some(c => c.estado === "pendiente" && c.recorteMin > 0)
                Layout.fillWidth: true; compact: true
                text: qsTr("Devolver los minutos de preguntas")
                onClicked: raiz.hacer("soltar", {})
            }
        }
    }

    ListView {
        id: hoja
        visible: !!raiz.fila
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 84
        Layout.preferredHeight: 200
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        // La que está en curso ya se ve arriba.
        model: raiz.lista.filter(c => c.estado !== "actual")
        readonly property int donde: model.findIndex(c => raiz.fila && c.id === raiz.fila.sigue)
        onDondeChanged: Qt.callLater(() => { if (donde >= 0) positionViewAtIndex(donde, ListView.Beginning) })
        delegate: Rectangle {
            id: una
            required property var modelData
            readonly property bool esActual: modelData.estado === "actual"
            readonly property bool falta: modelData.estado === "pendiente"
            width: ListView.view.width
            height: Math.max(textos.implicitHeight, horas.implicitHeight) + 16
            radius: Theme.redondeo(12)
            color: Theme.panel
            opacity: falta || esActual ? 1 : 0.55
            border { width: esActual || activeFocus ? 2 : 1; color: activeFocus ? Theme.text : esActual ? Theme.destacado : Theme.glassBorder }
            // Tocar una que falta la empieza, aunque no sea la que sigue: un orador no llegó y pasa otro.
            readonly property bool seToca: falta && modelData.id !== raiz.fila.sigue
            function empezar() {
                const sigue = raiz.lista.find(c => c.id === raiz.fila.sigue)
                raiz.ventana.confirm({ title: qsTr("¿Empezar «%1» ahora?").arg(modelData.titulo),
                                       text: (raiz.actual ? qsTr("Termina «%1».").arg(raiz.actual.titulo) + " " : "") + (sigue ? qsTr("«%1» queda como la que sigue.").arg(sigue.titulo) : ""),
                                       accept: qsTr("Empezarla"), reject: qsTr("Cancelar"), peligro: false, action: () => raiz.ventana.empezarLa(modelData) })
            }
            activeFocusOnTab: seToca
            Accessible.role: seToca ? Accessible.Button : Accessible.StaticText
            Accessible.name: modelData.horaEstimada + " " + modelData.titulo
            Accessible.onPressAction: if (seToca) empezar()
            Keys.onReturnPressed: if (seToca) empezar()
            MouseArea { anchors.fill: parent; enabled: una.seToca; cursorShape: Qt.PointingHandCursor; onClicked: una.empezar() }
            RowLayout {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                spacing: 10
                ColumnLayout {
                    id: horas
                    Layout.preferredWidth: 46
                    Layout.alignment: Qt.AlignTop
                    spacing: 0
                    Text { text: una.modelData.horaEstimada; color: una.falta && una.modelData.atrasoMin > 0 ? Theme.warn : Theme.text
                           font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                    Text { visible: una.falta && una.modelData.atrasoMin > 0; text: una.modelData.hora
                           color: Theme.textDim; font { family: Theme.font; pixelSize: 12; strikeout: true } }
                }
                ColumnLayout {
                    id: textos
                    Layout.fillWidth: true
                    spacing: 1
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                        text: una.modelData.titulo; textFormat: Text.PlainText
                        color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold; strikeout: una.modelData.estado === "cancelada" }
                    }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        visible: text !== ""
                        text: una.modelData.quien; textFormat: Text.PlainText
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: text !== ""
                        // Lo que hay que resolver antes de que le toque.
                        text: !una.falta ? "" : una.modelData.faltanMin > 0 ? qsTr("No se puede correr y faltan %n min", "", una.modelData.faltanMin)
                              : una.modelData.quien === "" ? "" : una.modelData.prueba === "problema" ? qsTr("Falló la prueba")
                              : una.modelData.laminas === "falta" ? qsTr("Faltan las láminas") : ""
                        color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: text !== ""
                        text: [una.falta && una.modelData.llego ? qsTr("Ya llegó") : "",
                               una.falta && una.modelData.recorteMin > 0 ? qsTr("%n min menos de preguntas", "", una.modelData.recorteMin) : ""].filter(x => x).join(", ")
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: (una.falta || una.esActual) && una.modelData.quien !== "" && !una.modelData.publicarVideo
                        text: qsTr("Sin permiso de video")
                        color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
                    }
                }
            }
        }
    }
}
