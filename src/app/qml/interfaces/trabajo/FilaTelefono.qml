// La fila en el teléfono de quien ordena a los egresados al pie de la tarima (plugin «fila-egresados»): se abre, se
// muestra el QR y lo que esa persona marca aparece en «La entrega». El enlace es la llave: son nombres de chicos.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var dice: plugin.valores
    readonly property string enlace: plugin.corriendo ? dice.enlace || "" : ""
    readonly property int mirando: plugin.corriendo ? dice.mirando || 0 : 0
    property string error: ""
    readonly property string problema: {
        const f = plugin.ficha
        if (f && f.estado === "bloqueado") return qsTr("Está sin abrir porque se está en vivo. Tocá «Abrir la fila en un teléfono» y aceptá prenderla: corre aparte y no corta la transmisión.")
        if (f && f.estado === "caido") return qsTr("No arrancó. %1").arg(f.error || "")
        if (plugin.corriendo && dice.problema === "sin_red") return qsTr("Esta computadora no está en ninguna red. Conectala al wifi del lugar.")
        if (plugin.corriendo && dice.problema === "puerto") return qsTr("Otro programa usa el lugar de la fila. Reiniciá la computadora y probá de nuevo.")
        return error
    }
    PluginPropio {
        id: plugin
        plugin: "fila-egresados"
        nombre: qsTr("La fila, en un teléfono")
        property bool cerrando: false
        onContesto: (control, texto, ok) => {
            if (cerrando) { cerrando = false; apagar() }
            else if (!ok) raiz.error = qsTr("No se pudo abrir. Cerrá el programa, abrilo y probá otra vez.")
        }
    }
    function pedir(control) { error = ""; if (!plugin.pedir(control, { idioma: Qt.uiLanguage })) error = qsTr("Todavía se está preparando. Probá en un momento.") }
    component Dicho: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }

    Flickable {
        id: hoja
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: 160
        clip: true; boundsBehavior: Flickable.StopAtBounds
        contentHeight: todo.implicitHeight
        ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: todo
            width: hoja.width - 10
            spacing: 10
            Dicho { text: qsTr("Quien ordena la fila al pie de la tarima ve a quién se nombra y quiénes siguen, y marca quién no vino. Aparece acá al instante.") }
            Dicho { visible: raiz.problema !== ""; text: raiz.problema; color: Theme.live; font.weight: Font.DemiBold }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                GlassButton { visible: raiz.enlace === ""; active: true; enabled: plugin.disponible && !plugin.ocupado
                              text: plugin.ocupado ? qsTr("Abriendo…") : qsTr("Abrir la fila en un teléfono"); onClicked: raiz.pedir("abrir") }
                GlassButton { visible: raiz.enlace !== ""; active: raiz.mirando === 0; text: qsTr("Mostrar el QR")
                              onClicked: Studio.mostrarQr(raiz.enlace, qsTr("La fila"), qsTr("Escanealo con el teléfono de quien ordena la fila. Tiene que estar en el mismo wifi."), "verde") }
                GlassButton { visible: raiz.enlace !== ""; text: qsTr("Copiar el enlace"); onClicked: { Studio.copiar(raiz.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") } }
                GlassButton { visible: raiz.enlace !== ""; enabled: !plugin.ocupado; text: qsTr("Cambiar el enlace"); Accessible.name: qsTr("Cambiar el enlace: los teléfonos que lo tenían quedan afuera"); onClicked: raiz.pedir("cambiar") }
                GlassButton { visible: raiz.enlace !== ""; enabled: !plugin.ocupado; text: qsTr("Cerrar la fila"); onClicked: { plugin.cerrando = true; raiz.pedir("cerrar") } }
            }
            Dicho { visible: raiz.enlace !== ""; color: Theme.text; font.weight: Font.DemiBold
                    text: raiz.mirando > 0 ? qsTr("%n teléfono mirando", "", raiz.mirando) : qsTr("Todavía no la abrió ningún teléfono.") }
            Dicho { visible: raiz.enlace !== ""; text: qsTr("Quien tiene el enlace ve los nombres: dáselo solo a quien ordena la fila. Si Windows pregunta, permitilo en redes privadas.") }
            Dicho { visible: !plugin.disponible; text: qsTr("Los plugins están apagados: prendelos en «Avanzado», «Módulos».") }
        }
    }
}
