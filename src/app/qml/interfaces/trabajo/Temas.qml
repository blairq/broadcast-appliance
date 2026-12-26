// Los temas de la reunión, cada uno con su tiempo y quién lo lleva: cuál se trata, cuánto le queda y a
// qué hora se termina. Se cargan acá mismo, escritos o pegados, y se corrigen tocándolos. Con `editar` (en «Preparar») se
// ordenan y se cambian; en la reunión se pasa al que sigue con el botón principal de la ventana.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool editar: false
    peso: 2
    /// El que se está corrigiendo ("" = ninguno).
    property string corrigiendo: ""
    readonly property var quitado: datos.privado.quitado || null
    property string recienQuitado: ""
    Timer { id: olvidar; interval: 15000; onTriggered: raiz.recienQuitado = "" }
    function quitar(t) { if (datos.hacer("quitar", { id: t.id })) { recienQuitado = t.id; olvidar.restart() } }
    DatosReunion { id: datos }
    readonly property var temas: datos.temas
    readonly property var actual: datos.actual
    readonly property real ahora: visible && actual ? Reloj.ahora : 0
    /// Lo que le queda al tema que se trata, en segundos (negativo: se pasó).
    readonly property real queda: actual && actual.minutos > 0 ? actual.minutos * 60 - (ahora - actual.empezoMs) / 1000 : 0
    readonly property int hechos: temas.filter(t => t.estado === "hecho").length
    readonly property int minutosPendientes: temas.filter(t => t.estado === "pendiente" || t.estado === "a_medias").reduce((s, t) => s + (t.minutos || 0), 0)
    dato: {
        if (temas.length === 0) return ""
        if (!actual && hechos === 0) return minutosPendientes > 0 ? qsTr("%1 min en total").arg(minutosPendientes) : ""
        if (!actual) return qsTr("%1 de %2").arg(hechos).arg(temas.length)
        const fin = new Date(ahora + (Math.max(0, queda) + minutosPendientes * 60) * 1000)
        return qsTr("Termina a las %1").arg(Qt.formatTime(fin, "HH:mm"))
    }

    component Campo: TextField {
        Layout.fillWidth: true
        Accessible.name: placeholderText
        color: Theme.text; placeholderTextColor: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        background: Rectangle { color: Theme.bg; radius: Theme.redondeo(10); border { width: parent.activeFocus ? 2 : 1; color: parent.activeFocus ? Theme.text : Theme.glassBorder } }
    }
    function cargar() {
        if (datos.hacer("temas", { texto: pegado.text })) pegado.clear()
    }
    function agregar() {
        const t = nuevo.text.trim()
        if (t !== "" && datos.hacer("temas", { texto: t, sumar: true })) nuevo.clear()
    }

    // --- Sin temas: se pegan acá -----------------------------------------------------------
    ColumnLayout {
        visible: raiz.temas.length === 0
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: 10
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Escribí o pegá los temas, uno por línea. Si querés, con los minutos y quién lo lleva.")
            color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 90; Layout.maximumHeight: 260
            TextArea {
                id: pegado
                wrapMode: TextEdit.Wrap
                color: Theme.text; placeholderTextColor: Theme.textDim
                placeholderText: qsTr("Presupuesto - 10 min - Laura\nFecha de entrega - 15 min\nVacaciones - 5 min - Diego")
                font { family: Theme.font; pixelSize: 14 }
                background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: pegado.activeFocus ? 2 : 0; color: Theme.text } }
                Accessible.name: qsTr("Los temas, uno por línea")
            }
        }
        GlassButton { active: true; text: qsTr("Usar estos temas"); enabled: pegado.text.trim() !== ""; onClicked: raiz.cargar() }
        Item { Layout.fillHeight: true }
    }

    // --- La lista ----------------------------------------------------------------------------
    ListView {
        id: lista
        visible: raiz.temas.length > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        // En la reunión, los primeros cuatro o cinco se ven enteros: el lugar sale de «A distancia», que lo deja libre.
        Layout.preferredHeight: raiz.editar ? -1 : Math.min(270, contentHeight)
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: lista.contentHeight > lista.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        // La cantidad y no la lista: cambiar un tema no rearma las filas ni pierde lo que se escribe.
        model: raiz.temas.length
        readonly property int enCurso: raiz.temas.findIndex(t => t.estado === "actual")
        onEnCursoChanged: if (enCurso >= 0) positionViewAtIndex(enCurso, ListView.Contain)
        delegate: Rectangle {
            id: tema
            required property int index
            readonly property var t: raiz.temas[index] || ({})
            readonly property bool ahora: t.estado === "actual"
            readonly property bool hecho: t.estado === "hecho"
            readonly property bool aMedias: t.estado === "a_medias"
            readonly property bool corrige: !!t.id && raiz.corrigiendo === t.id
            readonly property bool pasado: ahora && t.minutos > 0 && raiz.queda < 0
            /// En «Preparar» es un renglón más: ahí se ordena, no se lleva el tiempo.
            readonly property bool resalta: ahora && !raiz.editar
            readonly property color letra: resalta ? Theme.sobre(color) : Theme.text
            width: ListView.view.width
            // Lo ya tratado ocupa un renglón: en la reunión importa lo que falta.
            readonly property bool chico: hecho && !raiz.editar && !corrige
            /// Lo que falta, en un renglón: así entran todos en una notebook.
            readonly property bool enRenglon: !raiz.editar && !ahora && !corrige
            height: Math.max(enRenglon ? 38 : 54, cuerpo.implicitHeight + (enRenglon ? 8 : 20))
            radius: Theme.redondeo(12)
            color: resalta && pasado ? Theme.amber : resalta ? Theme.destacado : Theme.panel
            border { width: resalta ? 0 : 1; color: Theme.glassBorder }
            // Se toca para corregirlo, antes o durante la reunión.
            activeFocusOnTab: true
            Accessible.role: Accessible.Button; Accessible.name: qsTr("Corregir «%1»").arg(t.titulo || ""); Accessible.onPressAction: abrir()
            function abrir() { raiz.corrigiendo = t.id; titulo.text = t.titulo; minutosDe.text = t.minutos > 0 ? t.minutos : ""; quienDe.text = t.quien || ""; titulo.forceActiveFocus() }
            function guardar() {
                if (titulo.text.trim() === "") return
                if (datos.hacer("tema", { id: t.id, titulo: titulo.text.trim(), minutos: parseInt(minutosDe.text) || 0, quien: quienDe.text.trim() })) raiz.corrigiendo = ""
            }
            Keys.onReturnPressed: if (activeFocus && !corrige) abrir()
            MouseArea { anchors.fill: parent; enabled: !tema.corrige; cursorShape: Qt.PointingHandCursor; onClicked: tema.abrir() }
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 10 }
                spacing: 6
                ColumnLayout {
                    visible: tema.corrige
                    Layout.fillWidth: true
                    spacing: 6
                    Campo { id: titulo; objectName: "tema:titulo"; placeholderText: qsTr("El tema"); onAccepted: tema.guardar() }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Campo { id: minutosDe; Layout.fillWidth: false; Layout.preferredWidth: 64; placeholderText: qsTr("min"); Accessible.name: qsTr("Minutos"); validator: IntValidator { bottom: 0; top: 600 } onAccepted: tema.guardar() }
                        Campo { id: quienDe; placeholderText: qsTr("Quién lo lleva"); onAccepted: tema.guardar() }
                    }
                    RowLayout {
                        spacing: 6
                        GlassButton { compact: true; active: true; text: qsTr("Guardar"); enabled: titulo.text.trim() !== ""; onClicked: tema.guardar() }
                        GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: raiz.corrigiendo = "" }
                        GlassButton { visible: !raiz.editar; compact: true; text: qsTr("Quitarlo"); onClicked: { raiz.corrigiendo = ""; raiz.quitar(tema.t) } }
                    }
                }
                RowLayout {
                    visible: !tema.corrige
                    Layout.fillWidth: true
                    spacing: 10
                    Text { text: tema.hecho ? "✓" : tema.index + 1; color: tema.letra
                           font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap; maximumLineCount: tema.enRenglon ? 1 : 2; elide: Text.ElideRight
                            text: (tema.t.titulo || "") + (tema.enRenglon && tema.aMedias ? " · " + qsTr("quedó a medias") : ""); textFormat: Text.PlainText
                            color: tema.chico ? Theme.textDim : tema.letra; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                        }
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight
                            visible: text !== "" && !tema.enRenglon
                            text: [tema.t.quien || "", tema.aMedias ? qsTr("quedó a medias") : "",
                                   tema.hecho ? qsTr("llevó %1 min").arg(Math.max(1, Math.round((tema.t.usadoSeg || 0) / 60)))
                                   : tema.t.minutos > 0 ? qsTr("%1 min").arg(tema.t.minutos) : ""].filter(x => x !== "").join(" · ")
                            textFormat: Text.PlainText
                            color: tema.resalta ? tema.letra : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                        }
                    }
                    GlassButton { visible: raiz.editar && tema.index > 0; compact: true; text: "↑"; Accessible.name: qsTr("Subir «%1»").arg(tema.t.titulo)
                                  onClicked: datos.hacer("mover", { id: tema.t.id, lugares: -1 }) }
                    GlassButton { visible: raiz.editar && tema.index < raiz.temas.length - 1; compact: true; text: "↓"; Accessible.name: qsTr("Bajar «%1»").arg(tema.t.titulo)
                                  onClicked: datos.hacer("mover", { id: tema.t.id, lugares: 1 }) }
                    GlassButton { visible: raiz.editar; compact: true; text: "✕"; Accessible.name: qsTr("Quitar «%1»").arg(tema.t.titulo)
                                  onClicked: raiz.quitar(tema.t) }
                    Text { visible: tema.enRenglon && !tema.chico && tema.t.minutos > 0; text: tema.t.minutos + "'"; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    // Fuera de orden: el tema de la que se tiene que ir temprano.
                    GlassButton { visible: !raiz.editar && !tema.ahora; compact: true; text: tema.hecho ? qsTr("Volver") : qsTr("Tratar")
                                  onClicked: datos.hacer("tratar", { id: tema.t.id }) }
                }
                RowLayout {
                    visible: tema.resalta && !tema.corrige
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        text: !(tema.t.minutos > 0) ? Theme.mmss((raiz.ahora - tema.t.empezoMs) / 1000)
                              : raiz.queda >= 0 ? qsTr("Quedan %1").arg(Theme.mmss(raiz.queda))
                                                : qsTr("Se pasó %1").arg(Theme.mmss(-raiz.queda))
                        color: tema.letra; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold }
                    }
                    BotonSobre { visible: tema.t.minutos > 0; texto: qsTr("+5 min"); tinta: tema.letra
                                 onTocado: datos.hacer("sumar_minutos", { id: tema.t.id, minutos: 5 }) }
                }
            }
        }
    }
    RowLayout {
        visible: raiz.recienQuitado !== "" && !!raiz.quitado && raiz.quitado.id === raiz.recienQuitado
        Layout.fillWidth: true
        spacing: 8
        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: qsTr("Se quitó «%1»").arg(raiz.quitado ? raiz.quitado.texto : ""); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        GlassButton { compact: true; text: qsTr("Deshacer"); onClicked: { raiz.recienQuitado = ""; datos.hacer("devolver") } }
    }
    Text {
        visible: raiz.editar && raiz.dato !== ""
        text: raiz.dato
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    RowLayout {
        visible: raiz.temas.length > 0
        Layout.fillWidth: true
        spacing: 8
        TextField {
            id: nuevo
            Layout.fillWidth: true
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("Otro tema - 10 min - quién")
            font { family: Theme.font; pixelSize: 14 }
            background: Rectangle { color: Theme.field; radius: Theme.redondeo(10); border { width: nuevo.activeFocus ? 2 : 0; color: Theme.text } }
            onAccepted: raiz.agregar()
        }
        GlassButton { visible: nuevo.text.trim() !== ""; text: qsTr("Sumar"); onClicked: raiz.agregar() }
    }
}
