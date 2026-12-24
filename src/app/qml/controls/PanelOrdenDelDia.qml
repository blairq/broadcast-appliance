// El orden del día de la sesión: cargar los puntos (pegando el texto o un
// CSV), marcar cuál se trata, el resultado de cada uno y el uso de la palabra.
// El punto en tratamiento queda para los zócalos ({punto.texto}), los
// capítulos de la grabación y el acta. Fuente: Studio.ordenDelDia. Los documentos
// relacionados con cada punto (Studio.documentos) se abren desde su fila.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: od
    spacing: 8
    readonly property var o: Studio.ordenDelDia
    readonly property var docs: Studio.documentos ? Studio.documentos.lista : []
    function docsDe(n) { return od.docs.filter(d => (d.puntos || []).indexOf(n) >= 0) }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            opacity: od.o.puntos.length > 0 ? 1 : 0
            text: od.o.actual && od.o.actual.n ? qsTr("Se trata el punto %1: %2").arg(od.o.actual.n).arg(od.o.actual.titulo)
                                               : (od.o.puntos.length > 0 ? qsTr("Ningún punto en tratamiento") : qsTr("Sin orden del día"))
            color: od.o.actual && od.o.actual.n ? Theme.text : Theme.textDim
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        GlassButton {
            compact: true; text: qsTr("Siguiente punto ▶"); active: true
            visible: od.o.puntos.length > 0
            enabled: od.o.puntos.some(p => p.estado === "pendiente")
            onClicked: { od.o.siguienteUi() }
        }
        Text {
            visible: od.o.puntos.length > 0
            color: Theme.textFaint; font.pixelSize: 12
            text: qsTr("%1 de %2 tratados").arg(od.o.puntos.filter(p => p.estado !== "pendiente" && p.estado !== "en_tratamiento").length).arg(od.o.puntos.length)
        }
        GlassButton { compact: true; text: qsTr("Cargar otro…"); visible: od.o.puntos.length > 0; onClicked: carga.open() }
        GlassButton {
            compact: true; text: qsTr("Capítulos"); visible: od.o.puntos.length > 0
            onClicked: {
                const t = Studio.capitulosPuntosUi()
                Studio.notify(t !== "" ? qsTr("Capítulos por punto: %1").arg(t.replace(/\n/g, " · ")) : qsTr("Hace falta estar grabando y haber tratado puntos."), "info")
            }
        }
    }

    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 4
        model: od.o.puntos
        EstadoVacio {
            anchors.centerIn: parent
            width: parent.width
            visible: parent.count === 0
            icono: "☰"
            titulo: qsTr("Todavía no hay orden del día")
            texto: qsTr("Pegá los puntos de la sesión (uno por línea, o un CSV). El punto en tratamiento sale en los zócalos ({punto.texto}), "
                        + "arma los capítulos de la grabación y queda en el acta junto con su resultado.")
            accion: qsTr("Cargar el orden del día…")
            onActivado: carga.open()
        }
        // Dos renglones: arriba el punto (el título entero, hasta tres líneas), los
        // documentos y «Tratar»; abajo el estado y el resultado, a lo ancho.
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property var estados: [ { t: qsTr("Pendiente"), v: "pendiente" }, { t: qsTr("En tratamiento"), v: "en_tratamiento" },
                                             { t: qsTr("Tratado"), v: "tratado" }, { t: qsTr("Votado"), v: "votado" }, { t: qsTr("A comisión"), v: "comision" },
                                             { t: qsTr("Retirado"), v: "retirado" } ]
            width: ListView.view.width
            height: cuerpoFila.implicitHeight + 20
            radius: Theme.redondeo(8)
            color: modelData.estado === "en_tratamiento" ? Theme.tenida(Theme.destacado, 0.22) : Theme.velo(0.04)
            border.color: modelData.estado === "en_tratamiento" ? Theme.destacado : Theme.glassBorder
            ColumnLayout {
                id: cuerpoFila
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10 }
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text { Layout.alignment: Qt.AlignTop; text: fila.modelData.n + "."; color: Theme.text; font.pixelSize: 14; font.weight: Font.DemiBold }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                               text: fila.modelData.titulo; color: Theme.text; font.pixelSize: 13 }
                        Text { Layout.fillWidth: true; visible: !!fila.modelData.expediente; elide: Text.ElideRight
                               text: qsTr("Expte. %1").arg(fila.modelData.expediente || ""); color: Theme.textFaint; font.pixelSize: 11 }
                    }
                    GlassButton {
                        id: btnDocs
                        readonly property var lista: od.docsDe(fila.modelData.n)
                        Layout.alignment: Qt.AlignTop
                        compact: true
                        visible: lista.length > 0
                        text: "📄 " + lista.length
                        ToolTip.visible: hovered; ToolTip.delay: 400
                        ToolTip.text: qsTr("Documentos de este punto:\n%1").arg(lista.map(d => d.titulo).join("\n"))
                        onClicked: menuDocs.popup(btnDocs, 0, btnDocs.height)
                        Menu {
                            id: menuDocs
                            ItemsDeMenu {
                                menu: menuDocs
                                model: btnDocs.lista
                                delegate: MenuItem {
                                    required property var modelData
                                    text: modelData.titulo
                                    onTriggered: Studio.documentos.abrirUi(modelData.id)
                                }
                            }
                        }
                    }
                    GlassButton {
                        Layout.alignment: Qt.AlignTop
                        compact: true; text: qsTr("Tratar")
                        visible: fila.modelData.estado !== "en_tratamiento"
                        onClicked: od.o.puntoUi(fila.modelData.n, "en_tratamiento", "")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text { text: qsTr("Estado"); color: Theme.textDim; font.pixelSize: 11 }
                    ComboBox {
                        implicitWidth: 180
                        model: fila.estados
                        textRole: "t"
                        currentIndex: Math.max(0, fila.estados.findIndex(o => o.v === fila.modelData.estado))
                        onActivated: (i) => od.o.puntoUi(fila.modelData.n, fila.estados[i].v, resultado.text)
                    }
                    Text { text: qsTr("Resultado"); color: Theme.textDim; font.pixelSize: 11 }
                    TextField {
                        id: resultado
                        Layout.fillWidth: true
                        placeholderText: qsTr("Cómo salió: aprobado por 15 votos, pasa a comisión…")
                        text: fila.modelData.resultado || ""
                        color: Theme.text
                        onEditingFinished: if (text !== (fila.modelData.resultado || "")) od.o.puntoUi(fila.modelData.n, fila.modelData.estado, text)
                    }
                }
            }
        }
    }

    Popup {
        id: carga
        modal: true
        width: 560
        height: 420
        padding: 14
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.bg; border.color: Theme.glassBorder; radius: Theme.redondeo(12) }
        contentItem: ColumnLayout {
            spacing: 8
            Text {
                text: qsTr("Pegá el orden del día")
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Una línea por punto: «1. Expte. 123/24 – Título», «2) Título», o CSV «n;expediente;título». Reemplaza los puntos (el uso de la palabra sigue).")
                color: Theme.textDim; font.pixelSize: 11
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                TextArea { id: textoOd; color: Theme.text; wrapMode: TextEdit.NoWrap; placeholderText: qsTr("1. Expte. 456/26 – Ley de ...")
                           onTextChanged: entendido.r = text.trim() === "" ? null : od.o.entenderUi(text) }
            }
            // Lo que se va a cargar, antes de reemplazar la lista: así se ve un punto que no entró o un número de más.
            Text {
                id: entendido
                property var r: null // lo pone el texto, al cambiar
                visible: !!r
                Layout.fillWidth: true; Layout.maximumHeight: 120; wrapMode: Text.WordWrap; elide: Text.ElideRight; textFormat: Text.PlainText
                text: !r ? "" : r.error !== "" ? r.error
                      : qsTr("Entran %1 puntos: ").arg(r.puntos.length) + r.puntos.map(p => p.n + ". " + (p.expediente ? qsTr("Expte. %1: %2").arg(p.expediente).arg(p.titulo) : p.titulo)).join(" · ")
                color: r && r.error !== "" ? Theme.live : Theme.textDim; font.pixelSize: 11
            }
            RowLayout {
                GlassButton {
                    compact: true; text: qsTr("Cargar"); active: true; enabled: !entendido.r || entendido.r.error === ""
                    function cargar() { if (od.o.cargarUi(textoOd.text)) { carga.close(); textoOd.text = "" } }
                    onClicked: {
                        const s = Studio.asamblea.sesion
                        if (s.estado.estado !== "levantada") return cargar()
                        ApplicationWindow.window.confirm({
                            title: qsTr("¿Es el orden del día de otra sesión?"),
                            text: qsTr("La anterior ya se levantó. Se empieza una nueva, sin sus votaciones ni su asistencia. Generá antes el acta."),
                            accept: qsTr("Empezar la nueva"), reject: qsTr("Cancelar"), action: () => { if (s.nuevaUi()) cargar() }
                        })
                    }
                }
                GlassButton {
                    compact: true; text: qsTr("Sesión nueva")
                    onClicked: ApplicationWindow.window.confirm({
                        title: qsTr("¿Empezar una sesión nueva?"), text: qsTr("Se borran los puntos y los tiempos de uso de la palabra."),
                        accept: qsTr("Borrar"), reject: qsTr("Cancelar"), action: () => { od.o.limpiarUi(); carga.close() }
                    })
                }
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: carga.close() }
            }
        }
    }
}
