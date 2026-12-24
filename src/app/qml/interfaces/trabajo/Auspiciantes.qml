// Los auspiciantes: cuántas veces y cuánto tiempo se vio cada uno. Se toca cuando su logo entra en
// pantalla y otra vez cuando sale; con la escena donde se ve, se cuenta solo (Conferencias.qml).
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

    // --- Las capturas: un cuadro de la grabación por aparición, para mandar junto con la cuenta ---------
    readonly property var cortador: Studio.cortador
    readonly property var capturas: (Studio.oficio.vista.privado || {}).capturas || []
    function captura(c) { return cortador.trabajos[c.id] || { estado: "", ruta: "", error: "" } }
    readonly property var sacadas: capturas.filter(c => captura(c).estado === "listo")
    readonly property bool sacando: capturas.some(c => ["espera", "cortando"].includes(captura(c).estado))
    readonly property var fallo: capturas.map(c => captura(c)).find(t => t.estado === "error") || null
    function sacarCapturas() {
        for (const c of capturas.filter(c => !["listo", "espera", "cortando"].includes(captura(c).estado))) {
            const e = cortador.foto(c.id, c.archivo, c.seg, c.titulo, qsTr("Auspiciantes"))
            if (e) return Studio.notify(e, "error")
        }
    }
    function abrirCapturas() {
        const d = captura(sacadas[0]).ruta.split("\\").join("/").split("/").slice(0, -1).join("/")
        Qt.openUrlExternally((d[0] === "/" ? "file://" : "file:///") + d.split("/").map(encodeURIComponent).join("/").replace("%3A", ":"))
    }

    Vacio { visible: raiz.lista.length === 0; texto: qsTr("Sumá a cada auspiciante para contar cuánto se ve su logo y mostrarlo en la página.") }
    property bool conDatos: false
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
            Text { visible: !!uno.modelData.escena && uno.modelData.desdeMs > 0; text: qsTr("Se está viendo"); color: Theme.ok
                   font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold } }
            GlassButton { visible: !uno.modelData.escena; compact: true; active: uno.modelData.desdeMs > 0; activeColor: Theme.live
                          text: active ? qsTr("Se está viendo") : qsTr("Entró en pantalla")
                          onClicked: raiz.hacer("auspicio", { id: uno.modelData.id }) }
            GlassButton { compact: true; icon: "✕"; Accessible.name: qsTr("Quitar"); 
                          onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Quitar a %1?").arg(uno.modelData.nombre), text: qsTr("Se pierde su cuenta y deja de verse en la página."),
                                                                        accept: qsTr("Quitar"), reject: qsTr("Dejarlo"), action: () => raiz.hacer("auspiciante_quitar", { id: uno.modelData.id }) }) }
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
            onAccepted: sumar.clicked()
        }
        GlassButton { id: sumar; text: qsTr("Sumar"); enabled: nombre.text.trim() !== ""
                      onClicked: if (enabled && raiz.hacer("auspiciante", { nombre: nombre.text.trim(), escena: raiz.escenas.includes(qsTr("Auspiciantes")) ? qsTr("Auspiciantes") : "" })) nombre.clear() }
    }
    // Los datos de cada uno: la página, el logo y la escena donde se ve.
    readonly property var webVm: Studio.evento.webVm
    readonly property string carpetaWeb: (webVm.web || {}).carpeta || ""
    readonly property var escenas: Array.from(Studio.escenas.nombres)
    property string paraQuien: ""
    FileDialog {
        id: elegirLogo
        title: qsTr("El logo del auspiciante")
        nameFilters: [qsTr("Imágenes (*.svg *.png *.webp *.jpg *.jpeg)")]
        onAccepted: raiz.webVm.subirImagenWeb(selectedFile.toString(), "auspiciante-" + raiz.paraQuien)
    }
    Connections {
        target: raiz.webVm
        ignoreUnknownSignals: true
        function onImagenWebLista(r) {
            const a = raiz.lista.find(x => "auspiciante-" + x.id === r.nombre)
            if (r.error) Studio.notify(r.error, "error")
            else if (a && raiz.visible) raiz.hacer("auspiciante", { id: a.id, logo: r.archivo })
        }
    }
    Repeater {
        model: raiz.conDatos ? raiz.lista : []
        delegate: Rectangle {
            id: datos
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: hoja.implicitHeight + 24
            radius: Theme.redondeo(14)
            color: Theme.velo(0.04)
            border.color: Theme.glassBorder
            ColumnLayout {
                id: hoja
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                spacing: 8
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: datos.modelData.nombre; textFormat: Text.PlainText
                       color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Rectangle {
                        visible: datos.modelData.logo !== "" && raiz.carpetaWeb !== ""
                        Layout.preferredWidth: 72; Layout.preferredHeight: 40
                        radius: Theme.redondeo(8); color: "white" // color fijo: un logo oscuro se pierde sobre un tema oscuro
                        Image { anchors { fill: parent; margins: 4 } fillMode: Image.PreserveAspectFit; asynchronous: true; sourceSize.height: 80
                                source: parent.visible ? "file:///" + (raiz.carpetaWeb + "/" + datos.modelData.logo).replace(/^\/+/, "") : "" }
                    }
                    GlassButton { compact: true; enabled: !!(raiz.webVm.web || {}).hay
                                  text: datos.modelData.logo !== "" ? qsTr("Cambiar el logo") : qsTr("Elegir el logo")
                                  onClicked: { raiz.paraQuien = datos.modelData.id; elegirLogo.open() } }
                    GlassButton { compact: true; visible: datos.modelData.logo !== ""; icon: "✕"; Accessible.name: qsTr("Quitar el logo")
                                  onClicked: raiz.hacer("auspiciante", { id: datos.modelData.id, logo: "" }) }
                    Item { Layout.fillWidth: true }
                }
                TextField {
                    Layout.fillWidth: true
                    text: datos.modelData.enlace
                    placeholderText: qsTr("La página de %1").arg(datos.modelData.nombre)
                    Accessible.name: placeholderText
                    onEditingFinished: if (text.trim() !== datos.modelData.enlace) raiz.hacer("auspiciante", { id: datos.modelData.id, enlace: text.trim() })
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { text: qsTr("Su logo se ve en"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    ComboBox {
                        Layout.fillWidth: true
                        readonly property string puesta: datos.modelData.escena || ""
                        // Una escena que se borró o cambió de nombre se sigue mostrando: si no, se dejaría de contar sin que se note.
                        model: [qsTr("Lo marco a mano")].concat(raiz.escenas, puesta !== "" && !raiz.escenas.includes(puesta) ? [puesta] : [])
                        currentIndex: Math.max(0, model.indexOf(puesta, 1))
                        Accessible.name: qsTr("La escena donde se ve el logo de %1").arg(datos.modelData.nombre)
                        onActivated: (i) => raiz.hacer("auspiciante", { id: datos.modelData.id, escena: i > 0 ? model[i] : "" })
                    }
                }
                Text {
                    visible: !!datos.modelData.escena
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: raiz.escenas.includes(datos.modelData.escena) ? qsTr("Se cuenta solo cuando esa escena sale en vivo.")
                                                                        : qsTr("Esa escena ya no está: elegí otra o no se va a contar.")
                    color: raiz.escenas.includes(datos.modelData.escena) ? Theme.textDim : Theme.warn; font { family: Theme.font; pixelSize: 13 }
                }
            }
        }
    }
    Text { visible: raiz.conDatos && !(raiz.webVm.web || {}).hay; Layout.fillWidth: true; wrapMode: Text.WordWrap
           text: qsTr("Para poner los logos, primero generá la página del evento."); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    GlassButton {
        visible: raiz.lista.some(a => a.veces > 0)
        compact: true; text: qsTr("Poner todo en cero")
        onClicked: ApplicationWindow.window.confirm({ title: qsTr("¿Poner la cuenta en cero?"), text: qsTr("Se borra lo contado hasta ahora, por ejemplo en la prueba. Si te sirve, guardala antes."),
                                                      accept: qsTr("Poner en cero"), reject: qsTr("Cancelar"), action: () => raiz.hacer("auspicio_cero", {}) })
    }
    Text { visible: raiz.lista.length > 0 && !Studio.aire.transmitiendo; Layout.fillWidth: true; wrapMode: Text.WordWrap
           text: qsTr("Solo se cuenta mientras se transmite."); color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
    GlassButton { visible: raiz.lista.length > 0; compact: true; text: raiz.conDatos ? qsTr("Cerrar sus datos") : qsTr("Logo, enlace y escena"); onClicked: raiz.conDatos = !raiz.conDatos }
    GlassButton {
        visible: raiz.lista.length > 0
        text: qsTr("Guardar la cuenta para mandársela")
        onClicked: { const r = Studio.oficio.guardarArchivo("auspiciantes"); Studio.notify(r ? qsTr("Guardada en %1").arg(r) : qsTr("No se pudo guardar"), r ? "ok" : "error") }
    }
    Flow {
        visible: raiz.capturas.length > 0
        Layout.fillWidth: true
        spacing: 8
        GlassButton {
            visible: raiz.sacadas.length < raiz.capturas.length
            enabled: !raiz.sacando && !Studio.aire.recording
            text: raiz.sacando ? qsTr("Sacando: %1 de %2").arg(raiz.sacadas.length).arg(raiz.capturas.length) : qsTr("Sacar las capturas (%1)").arg(raiz.capturas.length)
            onClicked: raiz.sacarCapturas()
        }
        GlassButton { visible: raiz.sacadas.length > 0 && !raiz.sacando; text: qsTr("Abrir las capturas"); onClicked: raiz.abrirCapturas() }
    }
    Text {
        visible: text !== ""
        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
        text: raiz.fallo && !raiz.sacando ? qsTr("Alguna captura no salió: %1").arg(raiz.fallo.error)
              : raiz.capturas.length > 0 && Studio.aire.recording ? qsTr("Las capturas salen de la grabación: dejá de grabar para sacarlas.") : ""
        color: raiz.fallo ? Theme.warn : Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    Item { Layout.fillHeight: true } // lo que sobra, abajo
}
