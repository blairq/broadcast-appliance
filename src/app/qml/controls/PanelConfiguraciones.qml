// Los eventos (arranque/Configuraciones: cada carpeta es un evento con todo lo suyo)
// (escenas, medios, plugins, Cuerpo, botonera, eventos), sin compartir nada. Cambiar de
// una a otra no copia nada: la app se reinicia con la otra carpeta. Crear sí escribe
// sus archivos una vez (vacía, copia de la actual, una demo o la de un evento).
// Lo mismo por MCP: eventos_listar, evento_nuevo, evento_cambiar, evento_borrar, evento_recuperar.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ColumnLayout {
    id: pc
    spacing: 10
    readonly property var cf: Studio.configuraciones
    /// {nombre guardado: el que se ve}, armado una vez por cambio y no por renglón.
    readonly property var nombres: {
        const n = {}
        for (const e of (cf ? cf.lista : [])) n[e.nombre] = e.titulo || e.nombre
        for (const p of (cf ? cf.plantillas : [])) n[p.carpeta] = p.titulo || p.nombre
        return n
    }
    /// De dónde salió, con el nombre que se ve: lo guardado es «plantilla:Boda», «repetir:Lunes», «actual»…
    function deDonde(desde) {
        const de = (desde || "").replace(/^(plantilla|demo|repetir):/, "")
        if (["", "actual", "cero", "vacia"].includes(de)) return ""
        return nombres[de] || de
    }

    Text { visible: !Theme.tema; text: qsTr("Eventos"); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
    // En la ventana de un oficio alcanza con la ayuda del paso.
    Text {
        visible: !Theme.tema
        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
        text: qsTr("Cada evento tiene todo lo suyo: escenas, mezclador, medios, gráficos, plugins, asamblea, botonera, orden del día, "
                   + "página web, guion y grabaciones. Nada se comparte, así un cambio en uno no rompe otro. Abrir otro evento no copia nada: "
                   + "la app se reinicia con él. (Lo mismo que «Evento nuevo…» y «Abrir otro…» en la página del evento.)")
    }
    Repeater {
        model: pc.cf ? pc.cf.lista : []
        delegate: Rectangle {
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: fila.implicitHeight + 16
            radius: Theme.redondeo(10)
            color: modelData.activa ? Qt.alpha(Theme.accent, 0.12) : Theme.velo(0.04)
            border.color: modelData.activa ? Theme.accent : Theme.glassBorder
            GridLayout {
                id: fila
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
                columns: width < 560 ? 1 : 2 // angosto: los botones, abajo
                rowSpacing: 6; columnSpacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text { text: (modelData.titulo || modelData.nombre) + (modelData.activa ? qsTr("  · abierto") : "") + (modelData.plantilla ? qsTr("  · plantilla") : ""); color: Theme.text
                           font { pixelSize: 14; weight: Font.DemiBold } }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.textFaint; font.pixelSize: 11
                           text: (modelData.descripcion ? modelData.descripcion + " · " : "") +
                                 (modelData.midiendo ? qsTr("midiendo…")
                                  : modelData.bytes_grabaciones > 0 ? qsTr("ocupa %1 (%2 de grabaciones)").arg(Theme.tamano(modelData.bytes)).arg(Theme.tamano(modelData.bytes_grabaciones))
                                  : qsTr("ocupa %1").arg(Theme.tamano(modelData.bytes))) +
                                 (pc.deDonde(modelData.desde) !== "" ? " · " + qsTr("viene de «%1»").arg(pc.deDonde(modelData.desde)) : "") }
                }
                Flow {
                    Layout.fillWidth: fila.columns === 1
                    Layout.preferredWidth: fila.columns === 1 ? -1 : botones
                    // Todos en un renglón si hay lugar.
                    readonly property real botones: { let w = 0; for (const b of children) if (b.visible) w += b.implicitWidth + spacing; return w }
                    spacing: 6
                    GlassButton { compact: true; text: qsTr("Abrir"); visible: !modelData.activa; active: true
                                  onClicked: ApplicationWindow.window.confirm({
                                      title: qsTr("¿Abrir «%1»?").arg(modelData.titulo || modelData.nombre),
                                      text: qsTr("La app se reinicia con ese evento: se corta lo que esté andando (transmisión, grabación, conferencia)."),
                                      accept: qsTr("Abrir"), reject: qsTr("Cancelar"),
                                      action: function() { pc.cf.cambiarUi(modelData.nombre) } }) }
                    GlassButton { compact: true; text: qsTr("Duplicar")
                                  onClicked: { nuevo.desde = modelData.activa ? "actual" : modelData.nombre; nombreNuevo.text = qsTr("%1 (copia)").arg(modelData.nombre) } }
                    GlassButton { compact: true; text: modelData.plantilla ? qsTr("Quitar de plantillas") : qsTr("Plantilla")
                                  onClicked: pc.cf.marcarPlantillaUi(modelData.nombre, !modelData.plantilla)
                                  ToolTip.visible: hovered; ToolTip.delay: 400
                                  ToolTip.text: qsTr("Que aparezca en «Evento nuevo › desde una plantilla»") }
                    GlassButton { compact: true; text: qsTr("Renombrar…"); visible: !modelData.activa
                                  onClicked: { renombrar.de = modelData.nombre; renombrarCampo.text = modelData.nombre; renombrar.open() } }
                    GlassButton { compact: true; text: "✕"; visible: !modelData.activa
                                  onClicked: ApplicationWindow.window.confirm({
                                      title: qsTr("¿Borrar «%1»?").arg(modelData.titulo || modelData.nombre),
                                      text: qsTr("Va a la papelera con todo lo suyo: se puede recuperar desde «Papelera», abajo, durante un mes.") +
                                            (modelData.plantilla ? "\n\n" + qsTr("Es una plantilla: deja de aparecer en «Evento nuevo › desde una plantilla».") : ""),
                                      accept: qsTr("Borrar"), reject: qsTr("Cancelar"),
                                      action: function() { pc.cf.borrarUi(modelData.nombre) } }) }
                }
            }
        }
    }

    // --- Una nueva -----------------------------------------------------------------------
    Flow {
        id: nuevo
        Layout.fillWidth: true
        spacing: 8
        property string desde: "cero"
        readonly property var opciones: {
            const l = [{ t: qsTr("Desde cero (de fábrica)"), v: "cero" }, { t: qsTr("Copia total del abierto"), v: "actual" }]
            for (const d of (pc.cf ? pc.cf.plantillas : [])) l.push({ t: qsTr("Plantilla: %1").arg(d.nombre), v: "plantilla:" + (d.carpeta || d.nombre) })
            for (const c of (pc.cf ? pc.cf.lista : [])) if (!c.activa) l.push({ t: qsTr("Copia total de %1").arg(c.nombre), v: c.nombre })
            return l
        }
        TextField { id: nombreNuevo; width: Math.min(220, nuevo.width); color: Theme.text; placeholderText: qsTr("Nombre del evento nuevo") }
        ComboBox {
            width: Math.min(260, nuevo.width)
            model: nuevo.opciones
            textRole: "t"
            currentIndex: Math.max(0, nuevo.opciones.findIndex(o => o.v === nuevo.desde))
            onActivated: (i) => nuevo.desde = nuevo.opciones[i].v
        }
        GlassButton {
            text: qsTr("Crear"); active: true; enabled: nombreNuevo.text.trim() !== ""
            onClicked: {
                if (pc.cf.nuevoEventoUi(nombreNuevo.text.trim(), nuevo.desde, false)) nombreNuevo.text = ""
            }
        }
    }

    Text {
        visible: nuevo.desde !== "cero" && !nuevo.desde.startsWith("plantilla:")
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        color: Theme.textDim; font.pixelSize: 12
        text: qsTr("La copia lleva todo, con códigos nuevos para entrar y votar: los que ya repartiste no sirven en ella.")
    }

    // La copia en curso (en otro hilo) y su aviso al terminar.
    Text {
        readonly property var c: pc.cf ? pc.cf.copia : ({})
        visible: !!c.nombre
        Layout.fillWidth: true
        color: Theme.accent; font.pixelSize: 12
        text: qsTr("Copiando «%1»… ").arg(c.nombre || "") + (c.total > 0 ? Math.min(100, Math.round(100 * c.hechos / c.total)) + " %" : "")
    }

    // La papelera: lo borrado vuelve con su nombre (si ya está usado, avisa).
    ColumnLayout {
        id: papelera
        Layout.fillWidth: true
        spacing: 4
        visible: pc.cf && pc.cf.papelera.length > 0
        property bool abierta: false
        readonly property real ocupa: pc.cf ? pc.cf.papelera.reduce((t, p) => t + (p.bytes || 0), 0) : 0
        RowLayout {
            spacing: 8
            GlassButton {
                compact: true
                text: (papelera.abierta ? "▾ " : "▸ ") + qsTr("Papelera (%1)").arg(pc.cf ? pc.cf.papelera.length : 0) +
                      (papelera.ocupa > 0 ? " · " + Theme.tamano(papelera.ocupa) : "")
                onClicked: papelera.abierta = !papelera.abierta
            }
            GlassButton {
                compact: true; text: pc.cf && pc.cf.vaciando ? qsTr("Vaciando…") : qsTr("Vaciar")
                visible: papelera.abierta; enabled: pc.cf && !pc.cf.vaciando
                onClicked: ApplicationWindow.window.confirm({
                    title: qsTr("¿Vaciar la papelera?"),
                    text: papelera.ocupa > 0 ? qsTr("Se borra todo de verdad (%1): ya no se puede recuperar.").arg(Theme.tamano(papelera.ocupa))
                                              : qsTr("Se borra todo de verdad: ya no se puede recuperar."),
                    accept: qsTr("Vaciar"), reject: qsTr("Cancelar"),
                    action: function() { pc.cf.vaciarPapeleraUi("") } })
            }
            Text { color: Theme.textFaint; font.pixelSize: 11; text: qsTr("lo que lleva más de un mes se borra solo") }
        }
        Repeater {
            model: papelera.abierta && pc.cf ? pc.cf.papelera : []
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 10
                Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.textDim; font.pixelSize: 12
                       text: modelData.nombre + (modelData.borrado_ms > 1 ? qsTr("  · borrado el %1").arg(
                             new Date(modelData.borrado_ms).toLocaleString(Qt.locale(), "d/M/yyyy HH:mm")) : qsTr("  · a medio borrar")) +
                             (modelData.bytes ? " · " + Theme.tamano(modelData.bytes) : "") }
                GlassButton { compact: true; text: qsTr("Recuperar"); visible: modelData.borrado_ms !== 1; onClicked: pc.cf.recuperarUi(modelData.id) }
            }
        }
    }

    Dialog {
        id: renombrar
        property string de: ""
        title: qsTr("Renombrar «%1»").arg(de)
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel
        TextField { id: renombrarCampo; width: 280; color: Theme.text }
        onAccepted: pc.cf.renombrarUi(de, renombrarCampo.text.trim())
    }
}
