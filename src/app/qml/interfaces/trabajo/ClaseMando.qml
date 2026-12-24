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
    readonly property bool cerrada: !!v && v.hubo === true && v.abierta !== true && !vista
    property bool vista: false ///< el resultado ya se miró
    onAbiertaChanged: if (abierta) vista = false
    readonly property string enlace: pub.enlace.ok ? pub.enlace.url : ""
    readonly property int total: (v && v.resultado || []).reduce((s, r) => s + r.votos, 0)
    readonly property bool tapada: !!Studio.salidas.placa.ftb
    property bool escribiendo: false
    readonly property var ventana: Window.window
    readonly property var clase: ventana && ventana.clase || ({})
    readonly property var consigna: clase.consigna || null
    readonly property string leToca: (clase.privado || {}).sorteado || ""
    property bool dando: false ///< escribiendo una consigna
    Suscripcion { objetivo: raiz.pub; activa: raiz.visible }
    Component.onCompleted: pub.pedirEnlace(true)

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

    // Con la ventana chica las respuestas se corren; «Tapar la clase» queda siempre a la vista.
    Flickable {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        contentHeight: pregunto.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ColumnLayout {
            id: pregunto
            width: parent.width
            spacing: 10
            // Lo que está pasando va primero: con la ventana chica, es lo que hay que ver.
            ColumnLayout {
                id: enCurso
                visible: !!raiz.consigna
                Layout.fillWidth: true
                spacing: 6
                readonly property int quedan: raiz.consigna && raiz.consigna.hastaMs > 0 ? Math.ceil((raiz.consigna.hastaMs - Reloj.ahora) / 1000) : 0
                Renglon { text: raiz.consigna ? raiz.consigna.titulo : ""; font.weight: Font.DemiBold }
                Renglon { text: enCurso.quedan > 0 ? qsTr("Quedan %1").arg(Theme.mmss(enCurso.quedan)) : qsTr("Se terminó el tiempo"); color: enCurso.quedan > 0 ? Theme.textDim : Theme.live }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    GlassButton { Layout.fillWidth: true; text: qsTr("2 minutos más"); onClicked: raiz.ventana.enLaClase("mas_tiempo", { minutos: 2 }) }
                    GlassButton { Layout.fillWidth: true; active: true; text: qsTr("Listo"); onClicked: raiz.ventana.enLaClase("cerrar_consigna") }
                }
            }

            // --- Lo que contestaron ------------------------------------------------------------------
            ColumnLayout {
                visible: raiz.abierta
                Layout.fillWidth: true
                spacing: 6
                Renglon { text: raiz.abierta ? raiz.v.pregunta : ""; font.weight: Font.DemiBold }
                Renglon { text: raiz.abierta ? qsTr("Contestaron %1", "alumnos que contestaron").arg(raiz.v.votaron) : ""; color: Theme.textDim }
                GlassButton { Layout.fillWidth: true; active: true; letra: 15; text: qsTr("Cerrar y ver"); onClicked: raiz.pub.cerrarVotacion() }
                GlassButton { Layout.fillWidth: true; visible: raiz.enlace !== ""; text: qsTr("Copiar el enlace para contestar")
                              onClicked: { Studio.copiar(raiz.enlace); Studio.notify(qsTr("Enlace copiado: pegalo en el grupo del curso"), "ok") } }
            }
            ColumnLayout {
                visible: raiz.cerrada && !raiz.escribiendo && !raiz.dando
                Layout.fillWidth: true
                spacing: 5
                Renglon { text: raiz.cerrada ? raiz.v.pregunta : ""; color: Theme.textDim }
                Renglon { visible: raiz.total === 0; text: qsTr("No contestó nadie. Fijate que tengan el enlace.") }
                Repeater {
                    model: raiz.cerrada && raiz.total > 0 ? raiz.v.resultado : []
                    delegate: ColumnLayout {
                        id: opcion
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            Renglon { text: opcion.modelData.opcion; wrapMode: Text.NoWrap; elide: Text.ElideRight }
                            Text { text: opcion.modelData.votos; color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                        }
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 8; radius: Theme.redondeo(4); color: Theme.velo(0.12)
                            Rectangle { width: parent.width * opcion.modelData.votos / raiz.total; height: 8; radius: Theme.redondeo(4); color: Theme.accent }
                        }
                    }
                }
                GlassButton { Layout.fillWidth: true; text: qsTr("Listo"); onClicked: raiz.vista = true }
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
                visible: !!(raiz.ventana && raiz.ventana.oficio) && !raiz.abierta && !raiz.escribiendo && !raiz.dando
                Layout.fillWidth: true
                spacing: 6
                GlassButton { Layout.fillWidth: true; visible: !raiz.consigna; text: qsTr("Consigna…"); onClicked: { raiz.dando = true; tarea.forceActiveFocus() } }
                GlassButton { Layout.fillWidth: true; text: qsTr("¿Quién contesta?"); onClicked: raiz.sortear() }
            }
            Renglon { visible: raiz.leToca !== "" && !raiz.dando && !raiz.escribiendo; text: qsTr("Le toca a %1").arg(raiz.leToca); font.weight: Font.DemiBold }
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

    // --- El pizarrón, para el que faltó -------------------------------------------------------
    Loader { id: pizarron; active: false; sourceComponent: ClasePizarron { onClosed: Qt.callLater(() => { pizarron.active = false }) } }
    GlassButton {
        Layout.fillWidth: true
        visible: Studio.modulos.prendidos.plugins === true
        text: qsTr("Foto del pizarrón")
        onClicked: { pizarron.active = true; pizarron.item.open() }
    }

    // --- Tapar -------------------------------------------------------------------------------
    // Sin preguntar: cuando hace falta, hace falta ya. Y volver es el mismo botón.
    GlassButton {
        Layout.fillWidth: true
        letra: 15
        active: raiz.tapada; activeColor: Theme.live
        text: raiz.tapada ? qsTr("Volver a mostrar") : qsTr("Tapar la clase")
        onClicked: Studio.salidas.ftbUi(!raiz.tapada, 200, "bajar")
    }
    Renglon { visible: raiz.tapada; color: Theme.live; font.weight: Font.DemiBold; text: qsTr("En negro y sin sonido, también en la grabación.") }
}
