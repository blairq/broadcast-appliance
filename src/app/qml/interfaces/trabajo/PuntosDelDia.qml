// El orden del día en la mesa: qué se trata ahora, cómo salió lo que se votó y qué falta. Desde acá
// se pone un punto a votación, se manda a comisión o se suma uno sobre tablas. Studio.ordenDelDia.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    titulo: qsTr("Orden del día")
    peso: 1.2
    readonly property var o: Studio.ordenDelDia
    readonly property var puntos: o.puntos
    readonly property var actual: puntos.find(p => p.estado === "en_tratamiento") || null
    readonly property var s: Studio.asamblea.sesion.estado
    readonly property bool sesiona: s.estado === "abierta" || s.estado === "reservada"
    dato: puntos.length > 0 ? qsTr("%1 de %2").arg(puntos.filter(p => p.estado !== "pendiente").length).arg(puntos.length) : ""

    function estadoDe(p) {
        if (p.resultado_reservado && p.resultado) return qsTr("Votado en reserva: %1").arg(p.resultado)
        return p.estado === "en_tratamiento" ? (p.resultado || qsTr("En tratamiento")) : p.estado === "comision" ? qsTr("A comisión")
             : p.estado === "retirado" ? qsTr("Retirado") : p.estado === "tratado" ? qsTr("Tratado, sin votación") : p.resultado || ""
    }
    /// Lo que la página todavía no dice de este punto: cómo quedó, que existe, o lo que se le cambió en reserva.
    function callado(p) { return !!p.reservado || !!p.oculto || !!p.publico_antes || !!p.resultado_reservado }
    function revelar(p) {
        ApplicationWindow.window.confirm({ title: p.oculto ? qsTr("¿Mostrar en la página el punto %1?").arg(p.n)
                                                 : p.reservado ? qsTr("¿Decir en la página cómo quedó el punto %1?").arg(p.n)
                                                 : qsTr("¿Mostrar en la página lo que se cambió del punto %1?").arg(p.n),
            text: p.oculto ? qsTr("Se agregó en sesión reservada. La página y el acta van a nombrar «%1».").arg(p.titulo)
                  : p.reservado ? qsTr("Se trató en sesión reservada. Se va a leer: «%1». Lo que se habló sigue sin salir.").arg(p.resultado_reservado && p.resultado ? p.resultado : raiz.estadoDe(p))
                  : qsTr("Se cambió en sesión reservada. La página va a decir «%1», con el resumen y los datos nuevos.").arg(p.titulo),
            accept: qsTr("Decirlo"), reject: qsTr("Dejarlo reservado"), action: () => raiz.o.revelarUi(p.n) })
    }
    /// Sacarlo de la sesión cambia el acta y la página: pregunta.
    function sacar(p, estado) {
        ApplicationWindow.window.confirm({ title: estado === "comision" ? qsTr("¿El punto %1 vuelve a comisión?").arg(p.n) : qsTr("¿El punto %1 se retira?").arg(p.n),
            text: qsTr("«%1». Queda así en el acta y en la página.").arg(p.titulo), accept: estado === "comision" ? qsTr("Vuelve a comisión") : qsTr("Se retira"), reject: qsTr("Cancelar"),
            action: () => raiz.o.puntoUi(p.n, estado, ""), peligro: false })
    }
    function tratar(p) {
        const seguir = () => raiz.o.puntoUi(p.n, "en_tratamiento", "")
        const avisos = []
        // El que se deja sin resultado queda «tratado»: que sea a propósito.
        if (raiz.actual && raiz.actual.n !== p.n && !raiz.actual.resultado) avisos.push(qsTr("El punto %1 no se votó: queda como tratado, sin resultado.").arg(raiz.actual.n))
        if (p.reservado && raiz.s.estado === "abierta") avisos.push(qsTr("El punto %1 se trató en reserva: si se trata ahora, la página lo muestra.").arg(p.n))
        if (avisos.length > 0)
            ApplicationWindow.window.confirm({ title: qsTr("¿Tratar el punto %1?").arg(p.n),
                text: avisos.join(" "), accept: qsTr("Tratarlo"), reject: qsTr("Quedarse"), action: seguir, peligro: false })
        else seguir()
    }

    Vacio { visible: raiz.puntos.length === 0; texto: qsTr("Todavía no hay temas. Pegalos o pedíselos al asistente.")
            accion: qsTr("Cargar el orden del día"); onPedido: ApplicationWindow.window.irA("3") }
    Item { visible: raiz.puntos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true
        visible: count > 0
        clip: true
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.puntos
        // El que se trata, siempre a la vista (también al abrir la pantalla).
        currentIndex: raiz.puntos.findIndex(p => p.estado === "en_tratamiento")
        function mostrar() { if (currentIndex >= 0 && height > 0) { forceLayout(); positionViewAtIndex(currentIndex, ListView.Center) } }
        onCurrentIndexChanged: Qt.callLater(mostrar)
        onCountChanged: Qt.callLater(mostrar)
        onHeightChanged: Qt.callLater(mostrar)
        delegate: Rectangle {
            id: punto
            required property var modelData
            readonly property bool ahora: modelData.estado === "en_tratamiento"
            readonly property color letra: ahora ? Theme.sobre(Theme.destacado) : Theme.text
            width: ListView.view.width
            height: Math.max(56, textos.implicitHeight + 20)
            radius: Theme.redondeo(12)
            color: ahora ? Theme.destacado : zona.containsMouse ? Theme.velo(0.08) : Theme.panel
            border { width: ahora && !activeFocus ? 0 : activeFocus ? 2 : 1; color: activeFocus ? Theme.text : Theme.glassBorder }
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Punto %1: %2").arg(modelData.n).arg(modelData.titulo)
            Accessible.onPressAction: menu.popup()
            Keys.onReturnPressed: menu.popup(punto, 0, punto.height)
            Keys.onSpacePressed: menu.popup(punto, 0, punto.height)
            RowLayout {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
                spacing: 10
                Text { Layout.alignment: Qt.AlignTop; text: punto.modelData.n; color: punto.letra; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
                ColumnLayout {
                    id: textos
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                        text: punto.modelData.titulo; textFormat: Text.PlainText
                        color: punto.letra; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                    }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; visible: !!punto.modelData.expediente
                           text: qsTr("Expte. %1").arg(punto.modelData.expediente || ""); textFormat: Text.PlainText
                           color: punto.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 13 } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: raiz.estadoDe(punto.modelData)
                           color: punto.letra; opacity: 0.9; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: raiz.callado(punto.modelData)
                           text: punto.modelData.oculto ? qsTr("Agregado en reserva: la página no lo muestra")
                                 : punto.modelData.reservado ? qsTr("En reserva: la página no dice cómo quedó")
                                 : qsTr("Cambiado en reserva: la página muestra lo de antes")
                           color: punto.letra; opacity: 0.9; font { family: Theme.font; pixelSize: 13 } }
                }
            }
            MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: menu.popup() }
            Menu {
                id: menu
                MenuItem { text: qsTr("Tratar ahora"); enabled: !punto.ahora || (!!punto.modelData.reservado && raiz.s.estado === "abierta"); onTriggered: raiz.tratar(punto.modelData) }
                MenuItem { text: qsTr("Poner a votación…"); enabled: raiz.sesiona && !raiz.s.votacion; onTriggered: votar.abrirCon(punto.modelData) }
                MenuItem { text: qsTr("Vuelve a comisión"); onTriggered: raiz.sacar(punto.modelData, "comision") }
                MenuItem { text: qsTr("Se retira"); onTriggered: raiz.sacar(punto.modelData, "retirado") }
                MenuItem { visible: raiz.callado(punto.modelData) && raiz.s.estado !== "reservada"; height: visible ? implicitHeight : 0
                           text: punto.modelData.oculto || !punto.modelData.reservado ? qsTr("Mostrarlo en la página…") : qsTr("Decir en la página cómo quedó…")
                           onTriggered: raiz.revelar(punto.modelData) }
                MenuItem { text: qsTr("Queda pendiente"); onTriggered: raiz.o.puntoUi(punto.modelData.n, "pendiente", "") }
            }
        }
    }
    GlassButton {
        Layout.fillWidth: true
        implicitHeight: 44
        visible: raiz.sesiona && !raiz.s.votacion && !!raiz.actual
        active: !!raiz.actual && !raiz.actual.resultado; activeColor: Theme.destacado
        text: raiz.actual ? qsTr("Poner a votación el punto %1").arg(raiz.actual.n) : ""
        onClicked: votar.abrirCon(raiz.actual)
    }
    // Una moción de orden no es el voto del punto que se trata: siempre a mano, y sin punto.
    GlassButton { Layout.fillWidth: true; visible: raiz.sesiona && !raiz.s.votacion; text: qsTr("Votar una moción…"); onClicked: votar.abrirCon(null) }
    GlassButton { Layout.fillWidth: true; visible: !raiz.s.votacion; text: qsTr("Agregar sobre tablas"); onClicked: { nuevo.open(); titulo.forceActiveFocus() } }

    AbrirVotacion { id: votar }
    Popup {
        id: nuevo
        modal: true
        padding: 20
        width: 460
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: Theme.panel; border.color: Theme.glassBorder; radius: Theme.redondeo(16) }
        function agregar() {
            if (titulo.text.trim() === "" || !raiz.o.editarUi(0, { titulo: titulo.text.trim(), expediente: numero.text.trim(), autor: autor.text.trim() })) return
            titulo.clear(); numero.clear(); autor.clear()
            close()
        }
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: qsTr("Un punto sobre tablas"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 20; weight: Font.Bold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Entra al final de la lista. Si el cuerpo tiene que aceptarlo, votá antes la moción.")
                   color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            Text { visible: raiz.s.estado === "reservada"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Estás en reserva: este tema no se publica.")
                   color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
            TextField { id: titulo; Layout.fillWidth: true; placeholderText: qsTr("Qué se trata"); placeholderTextColor: Theme.textDim; color: Theme.text; font { family: Theme.font; pixelSize: 16 } onAccepted: nuevo.agregar() }
            TextField { id: numero; Layout.fillWidth: true; placeholderText: qsTr("Expediente (si tiene)"); placeholderTextColor: Theme.textDim; color: Theme.text; font { family: Theme.font; pixelSize: 16 } onAccepted: nuevo.agregar() }
            TextField { id: autor; Layout.fillWidth: true; placeholderText: qsTr("Quién lo presenta"); placeholderTextColor: Theme.textDim; color: Theme.text; font { family: Theme.font; pixelSize: 16 } onAccepted: nuevo.agregar() }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                GlassButton { text: qsTr("Cancelar"); onClicked: nuevo.close() }
                GlassButton { text: qsTr("Agregar"); active: true; activeColor: Theme.destacado; enabled: titulo.text.trim() !== ""; onClicked: nuevo.agregar() }
            }
        }
    }
}
