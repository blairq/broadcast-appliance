// Lo que el docente necesita de un toque, de pie y con los alumnos adelante: saber si se entendió y
// tapar la clase si se ve algo que no tiene que verse. Las respuestas van sin nombres.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var pub: Studio.publico
    readonly property var v: pub.votacion
    readonly property bool abierta: !!v && v.hubo === true && v.abierta === true
    readonly property bool cerrada: !!v && v.hubo === true && v.abierta !== true && !ventana.resultadoVisto
    readonly property int total: (v && v.resultado || []).reduce((s, r) => s + r.votos, 0)
    property bool escribiendo: false
    readonly property var ventana: Window.window
    readonly property var clase: ventana && ventana.clase || ({})
    readonly property var consigna: clase.consigna || null
    readonly property string leToca: (clase.privado || {}).sorteado || ""
    property bool dando: false ///< escribiendo una consigna
    /// Con algo en curso (una pregunta, su resultado, una consigna) la columna le da más lugar que a los temas.
    readonly property real peso: abierta || cerrada || consigna || escribiendo || dando ? 3 : Studio.aire.transmitiendo ? 2.4 : 1.2
    Suscripcion { objetivo: raiz.pub; activa: raiz.visible }

    function preguntar(pregunta, opciones) { pub.abrirVotacion(pregunta, opciones, "encuesta", true, false); escribiendo = false }

    /// Entre los presentes, sin repetir hasta que pasen todos.
    function sortear() {
        const nombres = Array.from(Studio.evento.padronVm.padron).filter(p => p.estado === "llego").map(p => p.nombre)
        if (nombres.length === 0) { Studio.notify(qsTr("Tomá asistencia primero: se elige entre los presentes"), "warn"); return }
        if (ventana.enLaClase("alumnos", { nombres: nombres })) ventana.enLaClase("sortear")
    }

    component Renglon: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap; textFormat: Text.PlainText
        color: Theme.text; font { family: Theme.font; pixelSize: 14 }
    }

    // Se pasó la hora y se sigue grabando: queda a la vista hasta que se termine.
    Rectangle {
        visible: raiz.ventana.sePaso
        Layout.fillWidth: true
        implicitHeight: hora.implicitHeight + 16
        radius: Theme.redondeo(12)
        color: Qt.alpha(Theme.amber, 0.18); border { width: 1; color: Theme.amber }
        Renglon { id: hora; anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                  text: qsTr("Te pasaste %n min y se sigue grabando.", "", raiz.ventana.minutosDeMas); font.weight: Font.DemiBold }
    }
    // Lo que pide una decisión ya no se corre: el botón de cerrar está siempre a la vista.
    GlassButton { Layout.fillWidth: true; visible: raiz.abierta; active: true; letra: 15; text: raiz.abierta ? qsTr("Cerrar y ver (contestaron %1)").arg(raiz.v.votaron) : ""; onClicked: raiz.pub.cerrarVotacion() }
    // Con la ventana chica las respuestas se corren; «Tapar la clase» queda siempre a la vista.
    Flickable {
        Layout.minimumHeight: 100
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        contentHeight: pregunto.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: pregunto
            width: parent.width
            spacing: 10
            // Lo que sale en vivo con las caras tapadas, o sin tapar: primero mientras se transmite. Va adentro de lo que se
            // corre para que nunca empuje a «Tapar la clase».
            Loader { active: Studio.aire.transmitiendo; visible: active; Layout.fillWidth: true; sourceComponent: Rostros { compacto: true } }
            // Lo que está pasando va primero: con la ventana chica, es lo que hay que ver.
            // --- Lo que contestaron ------------------------------------------------------------------
            Renglon { visible: raiz.abierta; text: raiz.abierta ? raiz.v.pregunta : ""; font.weight: Font.DemiBold }
            ColumnLayout {
                visible: raiz.cerrada && !raiz.escribiendo && !raiz.dando
                Layout.fillWidth: true
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    Renglon { text: raiz.cerrada ? raiz.v.pregunta : ""; color: Theme.textDim; elide: Text.ElideRight; maximumLineCount: 2 }
                    GlassButton { compact: true; letra: 13; text: qsTr("Listo"); onClicked: raiz.ventana.enLaClase("visto", { clave: raiz.ventana.claveDe(raiz.v), sinDeshacer: true }) }
                }
                Renglon { visible: raiz.total === 0; text: qsTr("No contestó nadie. Se contesta en la página de la clase: mostrales el código con «En la pantalla del aula».") }
                Repeater {
                    model: raiz.cerrada && raiz.total > 0 ? raiz.v.resultado : []
                    // La barra va detrás de la respuesta: así entran todas sin correr la lista.
                    delegate: Rectangle {
                        id: opcion
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 28; radius: Theme.redondeo(8); color: Theme.velo(0.08)
                        Rectangle { width: Math.max(parent.radius * 2, parent.width * opcion.modelData.votos / raiz.total); visible: opcion.modelData.votos > 0
                                    height: parent.height; radius: parent.radius; color: Qt.alpha(Theme.accent, 0.35) }
                        RowLayout {
                            anchors { fill: parent; leftMargin: 9; rightMargin: 9 }
                            Renglon { text: opcion.modelData.opcion; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                            Text { text: opcion.modelData.votos; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                        }
                    }
                }
            }

            // --- La consigna en marcha ----------------------------------------------------------------
            ColumnLayout {
                id: enCurso
                visible: !!raiz.consigna
                Layout.fillWidth: true
                spacing: 6
                readonly property int quedan: raiz.consigna && raiz.consigna.hastaMs > 0 ? Math.ceil((raiz.consigna.hastaMs - Reloj.ahora) / 1000) : 0
                Renglon { text: raiz.consigna ? raiz.consigna.titulo : ""; font.weight: Font.DemiBold; elide: Text.ElideRight; maximumLineCount: raiz.abierta || raiz.cerrada ? 1 : 3 }
                Renglon { text: enCurso.quedan > 0 ? qsTr("Quedan %1").arg(Theme.mmss(enCurso.quedan)) : qsTr("Se terminó el tiempo"); color: enCurso.quedan > 0 ? Theme.textDim : Theme.live }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { Layout.fillWidth: true; text: qsTr("2 minutos más"); onClicked: raiz.ventana.enLaClase("mas_tiempo", { minutos: 2 }) }
                    GlassButton { Layout.fillWidth: true; active: true; text: qsTr("Listo"); onClicked: raiz.ventana.enLaClase("cerrar_consigna") }
                }
            }

            // --- Preguntar ---------------------------------------------------------------------------
            ColumnLayout {
                visible: !raiz.abierta && !raiz.cerrada && !raiz.escribiendo && !raiz.dando
                Layout.fillWidth: true
                spacing: 6
                GlassButton { Layout.fillWidth: true; active: true; letra: 15; text: qsTr("¿Se entendió?")
                              onClicked: raiz.preguntar(qsTr("¿Se entendió?"), [qsTr("Sí"), qsTr("Más o menos"), qsTr("No")]) }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { Layout.fillWidth: true; text: qsTr("A, B, C o D"); onClicked: raiz.preguntar(qsTr("¿Cuál es la correcta?"), ["A", "B", "C", "D"]) }
                    GlassButton { Layout.fillWidth: true; text: qsTr("Otra…"); onClicked: { raiz.escribiendo = true; pregunta.forceActiveFocus() } }
                }
            }
            ColumnLayout {
                visible: raiz.escribiendo && !raiz.abierta
                Layout.fillWidth: true
                spacing: 6
                readonly property var opciones: respuestas.text.split(",").map(o => o.trim()).filter(o => o !== "")
                id: propia
                TextField { id: pregunta; Layout.fillWidth: true; color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("¿Dónde está el ADN?"); font { family: Theme.font; pixelSize: 15 }
                            Accessible.name: qsTr("La pregunta") }
                TextField { id: respuestas; Layout.fillWidth: true; color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("Núcleo, Membrana, Citoplasma"); font { family: Theme.font; pixelSize: 15 }
                            Accessible.name: qsTr("Las respuestas, separadas por comas") }
                RowLayout {
                    GlassButton { active: true; text: qsTr("Preguntar"); enabled: pregunta.text.trim() !== "" && propia.opciones.length >= 2 && propia.opciones.length <= 10
                                  onClicked: { raiz.preguntar(pregunta.text, propia.opciones); pregunta.clear(); respuestas.clear() } }
                    GlassButton { text: qsTr("Cancelar"); onClicked: raiz.escribiendo = false }
                }
            }

            // --- Dar una consigna y elegir quién contesta -------------------------------------------
            RowLayout {
                visible: !!(raiz.ventana && raiz.ventana.oficio) && !raiz.abierta && !raiz.cerrada && !raiz.escribiendo && !raiz.dando
                Layout.fillWidth: true
                spacing: 6
                GlassButton { Layout.fillWidth: true; visible: !raiz.consigna; text: qsTr("Consigna…"); onClicked: { raiz.dando = true; tarea.forceActiveFocus() } }
                GlassButton { Layout.fillWidth: true; text: qsTr("¿Quién contesta?"); onClicked: raiz.sortear() }
            }
            RowLayout {
                visible: raiz.leToca !== "" && !raiz.dando && !raiz.escribiendo
                Layout.fillWidth: true
                Renglon { text: qsTr("Le toca a %1").arg(raiz.leToca); font.weight: Font.DemiBold }
                GlassButton { compact: true; letra: 13; text: qsTr("Listo"); onClicked: raiz.ventana.enLaClase("listo_sorteo") }
            }
            ColumnLayout {
                visible: raiz.dando
                Layout.fillWidth: true
                spacing: 6
                TextField { id: tarea; Layout.fillWidth: true; color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("Dibujen una célula en la carpeta"); font { family: Theme.font; pixelSize: 15 }
                            Accessible.name: qsTr("Qué tienen que hacer") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [5, 10, 15]
                        GlassButton { required property int modelData; active: true; compact: true; letra: 13; enabled: tarea.text.trim() !== ""; text: qsTr("%n min", "", modelData)
                                      onClicked: if (raiz.ventana.enLaClase("consigna", { titulo: tarea.text, minutos: modelData })) { raiz.dando = false; tarea.clear() } }
                    }
                    GlassButton { compact: true; letra: 13; text: qsTr("Cancelar"); onClicked: raiz.dando = false }
                }
            }
        }
    }

    // --- En la pared, para los del aula --------------------------------------------------------
    GlassButton {
        Layout.fillWidth: true
        visible: raiz.ventana.seVeEnElAula || raiz.ventana.hayAlgoParaElAula
        active: raiz.ventana.seVeEnElAula; activeColor: Theme.destacado
        text: raiz.ventana.seVeEnElAula ? qsTr("Volver a lo de antes") : qsTr("En la pantalla del aula")
        onClicked: raiz.ventana.verEnElAula()
    }
    // --- El pizarrón, para el que faltó -------------------------------------------------------
    Loader { id: pizarron; active: false; sourceComponent: ClasePizarron { onClosed: Qt.callLater(() => { pizarron.active = false }) } }
    GlassButton {
        Layout.fillWidth: true
        visible: Studio.modulos.prendidos.plugins === true && !raiz.abierta && !raiz.cerrada
        text: qsTr("Foto del pizarrón")
        onClicked: { pizarron.active = true; pizarron.item.open() }
    }
    BotonTapar { Layout.fillWidth: true }
}
