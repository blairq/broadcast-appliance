// Los auspiciantes: cuántas veces y cuánto tiempo se vio cada uno. Se toca cuando su logo entra en
// pantalla y otra vez cuando sale: el programa no reconoce el logo solo.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var lista: (Studio.oficio.vista.privado || {}).auspiciantes || []
    function hacer(accion, datos) {
        const e = Studio.oficio.hacer(accion, datos)
        if (e) Studio.notify(e, "error")
        return !e
    }

    Vacio { visible: raiz.lista.length === 0; texto: qsTr("Sumá a cada auspiciante para contar cuánto se ve su logo y mostrarlo en la página.") }
    property bool conEnlaces: false
    FileDialog {
        id: elegirLogo
        property string para: ""
        title: qsTr("El logo del auspiciante")
        nameFilters: [qsTr("Imágenes (*.svg *.png *.webp)")]
        onAccepted: {
            const r = Studio.oficio.subirImagen(selectedFile.toString())
            if (r.error) Studio.notify(r.error, "error")
            else if (raiz.hacer("auspiciante", { id: para, logo: r.archivo })) Studio.notify(qsTr("Logo puesto en la página"), "ok")
        }
    }
    Repeater {
        model: raiz.lista
        delegate: RowLayout {
            id: uno
            required property var modelData
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 8
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: uno.modelData.nombre; textFormat: Text.PlainText
                       color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                Text { text: qsTr("%n vez", "", uno.modelData.veces) + ", " + Theme.mmss(uno.modelData.total)
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
            }
            GlassButton { compact: true; active: uno.modelData.desdeMs > 0; activeColor: Theme.live
                          text: active ? qsTr("Se está viendo") : qsTr("Entró en pantalla")
                          onClicked: raiz.hacer("auspicio", { id: uno.modelData.id }) }
            GlassButton { compact: true; text: uno.modelData.logo ? qsTr("Cambiar logo") : qsTr("Elegir logo")
                          onClicked: { elegirLogo.para = uno.modelData.id; elegirLogo.open() } }
            GlassButton { compact: true; icon: "✕"; Accessible.name: qsTr("Quitar"); onClicked: raiz.hacer("auspiciante_quitar", { id: uno.modelData.id }) }
        }
    }
    RowLayout {
        Layout.fillHeight: false
        Layout.fillWidth: true
        spacing: 8
        TextField {
            id: nombre
            font { family: Theme.font; pixelSize: 14 }
            Layout.fillWidth: true
            placeholderText: qsTr("Nombre del auspiciante")
            color: Theme.text; placeholderTextColor: Theme.textDim
            background: Rectangle { implicitHeight: 38; radius: 10; color: Theme.field; border.color: nombre.activeFocus ? Theme.text : Theme.glassBorder }
            onAccepted: sumar.clicked()
        }
        GlassButton { id: sumar; text: qsTr("Sumar"); enabled: nombre.text.trim() !== ""
                      onClicked: if (enabled && raiz.hacer("auspiciante", { nombre: nombre.text.trim() })) nombre.clear() }
    }
    Repeater {
        model: raiz.conEnlaces ? raiz.lista : []
        delegate: TextField {
            id: enlace
            font { family: Theme.font; pixelSize: 14 }
            required property var modelData
            Layout.fillWidth: true
            text: modelData.enlace
            placeholderText: qsTr("La página de %1").arg(modelData.nombre)
            color: Theme.text; placeholderTextColor: Theme.textDim
            background: Rectangle { implicitHeight: 34; radius: 10; color: Theme.field; border.color: enlace.activeFocus ? Theme.text : Theme.glassBorder }
            Accessible.name: placeholderText
            onEditingFinished: if (text.trim() !== modelData.enlace) raiz.hacer("auspiciante", { id: modelData.id, enlace: text.trim() })
        }
    }
    GlassButton { visible: raiz.lista.length > 0; compact: true; text: raiz.conEnlaces ? qsTr("Ocultar los enlaces") : qsTr("Poner sus enlaces"); onClicked: raiz.conEnlaces = !raiz.conEnlaces }
    GlassButton {
        visible: raiz.lista.length > 0
        text: qsTr("Guardar la cuenta para mandársela")
        onClicked: { const r = Studio.oficio.guardarArchivo("auspiciantes"); Studio.notify(r ? qsTr("Guardada en %1").arg(r) : qsTr("No se pudo guardar"), r ? "ok" : "error") }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}
