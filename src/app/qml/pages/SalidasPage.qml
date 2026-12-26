// Página «Salidas» (id «salidas»; docs/planes/PLAN-SALIDAS.md, etapa 5): las salidas
// del aparato. Cada una es un operador completo —su programa y su preview, su TAKE,
// su mezcla, sus destinos y su grabación—; lo que comparten son las entradas y las
// escenas.
//
// Acá se crean (hasta el tope, mirando el margen de la máquina: lo mismo que dice
// sistema_recursos), se les pone nombre y color (el del tally, el multiview y las
// superficies), se elige cuál maneja esta interfaz, se ven sus destinos y su
// grabación, se elige su codificador y se borran (con sus destinos guardados: pasan
// a otra salida o se borran, lo que se decida). Todo sale de Studio.salidas.lista (el
// modelo avisa); esta vista solo muestra y pide.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../controls"

Rectangle {
    id: page
    color: Theme.bg
    property real leftInset: 92
    AbrePanel { pagina: "salidas"; pieza: page; paneles: ({ destino: nuevoDestino }) }
    /// Los colores para elegir (el de fábrica de cada salida es uno de estos).
    readonly property var paleta: ["#e53935", "#1e88e5", "#43a047", "#fdd835", "#8e24aa", "#fb8c00", "#00acc1", "#d81b60"]
    readonly property var nueva: Studio.salidas.nueva
    readonly property var rec: Studio.recursos

    // Elegir un color: una fila de puntos; el elegido, con borde.
    component Paleta: Row {
        id: pal
        property string elegido: ""
        signal elegir(string color)
        spacing: 6
        Repeater {
            model: page.paleta
            delegate: Rectangle {
                required property string modelData
                width: 22; height: 22; radius: 11
                color: modelData
                border { color: Theme.text; width: pal.elegido.toLowerCase() === modelData ? 2 : 0 }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: pal.elegir(parent.modelData) }
            }
        }
    }

    DialogoDestino { id: nuevoDestino }
    DialogoVivo { id: nuevoVivo }

    // Borrar una salida: lo que sale de ella se corta; sus destinos guardados, a otra
    // salida o borrados (una decisión: nunca quedan colgados).
    Popup {
        id: borrarDlg
        property string salida: ""
        property string nombre: ""
        property int destinos: 0
        /// Las otras salidas (a donde pueden pasar sus destinos) y, al final, borrarlos:
        /// se arman al abrir (mientras está abierto es modal: no cambian).
        property var opciones: []
        function abrir(id, n, cuantos) {
            const out = []
            for (let i = 0; i < Studio.salidas.lista.count; ++i) {
                const f = Studio.salidas.lista.fila(i)
                if (f.uid !== id) out.push({ value: f.uid, label: qsTr("Pasarlos a «%1»").arg(f.nombre) }) // fila(): «id» es «uid»
            }
            out.push({ value: "borrar", label: qsTr("Borrarlos (con su clave)") })
            salida = id; nombre = n; destinos = cuantos; opciones = out
            aDonde.currentIndex = 0
            open()
        }
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        padding: 16
        width: 440
        background: Rectangle { color: Theme.panel; radius: Theme.radiusSmall; border.color: Theme.glassBorder }
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Text { text: qsTr("¿Borrar «%1»?").arg(borrarDlg.nombre); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Se corta todo lo que sale por ella (transmisión, destinos, grabación) y desaparece.")
                color: Theme.textDim; font.pixelSize: 12
            }
            Text {
                visible: borrarDlg.destinos > 0
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Tiene %n destino guardado: ¿qué pasa con él?", "", borrarDlg.destinos)
                color: Theme.text; font.pixelSize: 12
            }
            ComboBox {
                id: aDonde
                visible: borrarDlg.destinos > 0
                Layout.fillWidth: true
                model: borrarDlg.opciones
                textRole: "label"
                valueRole: "value"
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: borrarDlg.close() }
                GlassButton {
                    compact: true; active: true; activeColor: Theme.live; text: qsTr("Borrar")
                    onClicked: {
                        if (Studio.salidas.borrar(borrarDlg.salida, borrarDlg.destinos > 0 ? aDonde.currentValue : "")) borrarDlg.close()
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors { fill: parent; leftMargin: page.leftInset; margins: 20 }
        spacing: 16

        // --- Una salida nueva ------------------------------------------------------
        Panel {
            Layout.fillWidth: true
            Layout.preferredHeight: 168
            title: qsTr("Salidas")
            ColumnLayout {
                anchors.fill: parent
                spacing: 8
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: qsTr("Cada salida es un operador completo: su programa y su preview, su TAKE, su mezcla, sus destinos y su grabación. Las entradas y las escenas son de todas.")
                    color: Theme.textDim; font.pixelSize: 12
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    TextField {
                        id: nombreNueva
                        Layout.preferredWidth: 240
                        placeholderText: qsTr("Nombre (p. ej. «Señal para la TV»)")
                        onAccepted: crearBtn.crear()
                    }
                    Paleta { id: colorNueva; elegido: ""; onElegir: (c) => colorNueva.elegido = c }
                    GlassButton {
                        id: crearBtn
                        active: true; text: qsTr("Crear salida")
                        enabled: page.nueva.puede === true && nombreNueva.text.trim() !== ""
                        function crear() {
                            if (!enabled) return
                            if (!Studio.salidas.crear(nombreNueva.text, colorNueva.elegido)) return
                            nombreNueva.text = ""; colorNueva.elegido = ""
                        }
                        onClicked: crear()
                    }
                    Item { Layout.fillWidth: true }
                    Text { text: qsTr("Tope"); color: Theme.textDim; font.pixelSize: 12 }
                    SpinBox {
                        from: 1; to: 16; value: Studio.salidas.tope
                        onValueModified: if (!Studio.salidas.setTope(value)) value = Studio.salidas.tope
                        ToolTip.visible: hovered; ToolTip.delay: 400
                        ToolTip.text: qsTr("Cuántas salidas se pueden tener a la vez (cada una es un programa, un preview y una mezcla más)")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    // El margen de la máquina (la tarjeta Sistema, sistema_recursos).
                    Rectangle {
                        width: 9; height: 9; radius: 5
                        color: !page.rec ? Theme.textFaint : page.rec.estado === "critico" ? Theme.live
                             : page.rec.estado === "aviso" ? Theme.amber : page.rec.estado === "normal" ? Theme.ok : Theme.textFaint
                    }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        text: page.nueva.aviso
                              ? page.nueva.aviso
                              : (page.rec && page.rec.margen >= 0 ? qsTr("La máquina tiene margen: le queda %1 % a lo más cargado (%2).").arg(Math.round(page.rec.margen)).arg(page.rec.limita)
                                                                  : qsTr("Todavía no se sabe cuánto margen tiene la máquina."))
                        color: page.nueva.puede === false ? Theme.live : page.nueva.aviso ? Theme.amber : Theme.textFaint
                        font.pixelSize: 11
                    }
                    Text { text: qsTr("Codificador en uso: %1").arg(Studio.aire.encoder || "—"); color: Theme.textFaint; font.pixelSize: 11 }
                }
            }
        }

        // --- Las salidas -----------------------------------------------------------
        ScrollView {
            id: lista
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            Flow {
                width: lista.availableWidth
                spacing: 16
                Repeater {
                    model: Studio.salidas.lista
                    delegate: Rectangle {
                        id: tarjeta
                        // Por `model`: los roles «id» y «color» chocan con los del Rectangle.
                        required property var model
                        readonly property string salida: model.id
                        readonly property bool porOmision: !!model.porOmision
                        readonly property bool elegida: salida === Studio.salidas.activa
                        width: Math.max(360, Math.min(520, (lista.availableWidth - 16) / 2))
                        height: cuerpo.implicitHeight + 32
                        radius: Theme.radius
                        color: Theme.velo(0.04)
                        border { color: tarjeta.elegida ? tarjeta.model.color : Theme.glassBorder; width: tarjeta.elegida ? 2 : 1 }

                        ColumnLayout {
                            id: cuerpo
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
                            spacing: 8
                            // Nombre (se edita en el lugar) y si es la que maneja esta interfaz.
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { width: 14; height: 14; radius: 7; color: tarjeta.model.color }
                                TextField {
                                    Layout.fillWidth: true
                                    text: tarjeta.model.nombre
                                    font { pixelSize: 15; weight: Font.DemiBold }
                                    onEditingFinished: if (text.trim() !== "" && text !== tarjeta.model.nombre) {
                                        Studio.salidas.editar(tarjeta.salida, text.trim(), "")
                                    }
                                }
                                Text { visible: tarjeta.porOmision; text: qsTr("por omisión"); color: Theme.textFaint; font.pixelSize: 11 }
                                GlassButton {
                                    compact: true
                                    text: tarjeta.elegida ? qsTr("La manejás vos") : qsTr("Manejar esta")
                                    active: tarjeta.elegida; activeColor: tarjeta.model.color
                                    onClicked: Studio.salidas.activa = tarjeta.salida
                                    ToolTip.visible: hovered; ToolTip.delay: 400
                                    ToolTip.text: qsTr("Dirección, Escenas y el Mezclador pasan a mostrar y manejar esta salida")
                                }
                            }
                            Paleta {
                                elegido: tarjeta.model.color
                                onElegir: (c) => { Studio.salidas.editar(tarjeta.salida, "", c) }
                            }
                            // Su programa, en vivo (mientras se la mira).
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: width * 9 / 16
                                color: "black"; radius: 6; clip: true
                                VideoItem { anchors.fill: parent; source: tarjeta.model.programa; fillMode: VideoItem.Fit }
                            }
                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2; columnSpacing: 10; rowSpacing: 2
                                Text { text: qsTr("AL AIRE"); color: Theme.textFaint; font { pixelSize: 10; weight: Font.DemiBold; letterSpacing: 1 } }
                                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: tarjeta.model.alAire || "—"; color: Theme.text; font.pixelSize: 13 }
                                Text { text: qsTr("ARMADA"); color: Theme.textFaint; font { pixelSize: 10; weight: Font.DemiBold; letterSpacing: 1 } }
                                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: tarjeta.model.armada || qsTr("nada"); color: Theme.textDim; font.pixelSize: 13 }
                            }
                            // Grabación de su programa.
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { width: 9; height: 9; radius: 5; color: tarjeta.model.grabando ? Theme.live : Theme.velo(0.2) }
                                Text {
                                    Layout.fillWidth: true; elide: Text.ElideLeft
                                    text: tarjeta.model.grabando ? qsTr("Grabando · %1").arg(tarjeta.model.archivo || "")
                                                                 : qsTr("Sin grabar")
                                    color: tarjeta.model.grabando ? Theme.text : Theme.textFaint; font.pixelSize: 12
                                }
                                GlassButton {
                                    compact: true
                                    text: tarjeta.model.grabando ? qsTr("Detener") : qsTr("Grabar")
                                    active: !!tarjeta.model.grabando; activeColor: Theme.live
                                    onClicked: {
                                        if (!tarjeta.model.grabando) { Studio.salidas.grabar(tarjeta.salida, true);  return }
                                        const id = tarjeta.salida, n = tarjeta.model.nombre
                                        ApplicationWindow.window.confirm({ title: qsTr("¿Detener la grabación de «%1»?").arg(n),
                                                                           text: qsTr("El archivo se cierra y lo que siga no queda grabado."),
                                                                           accept: qsTr("Detener"), reject: qsTr("Seguir grabando"),
                                                                           action: function() { Studio.salidas.grabar(id, false) } })
                                    }
                                }
                            }
                            // Su codificador de video: la por omisión, el de la configuración; las
                            // demás pueden pedir otro (rige desde lo próximo que arranque en ella).
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text { text: qsTr("Codificador"); color: Theme.textDim; font.pixelSize: 12 }
                                Text {
                                    visible: tarjeta.porOmision
                                    Layout.fillWidth: true; elide: Text.ElideRight
                                    text: qsTr("el de la configuración")
                                    color: Theme.textFaint; font.pixelSize: 12
                                }
                                ComboBox {
                                    visible: !tarjeta.porOmision
                                    Layout.fillWidth: true
                                    model: [{ value: "", label: qsTr("El de la configuración") }].concat(Studio.settings.codificadores)
                                    textRole: "label"
                                    valueRole: "value"
                                    currentIndex: Math.max(0, model.findIndex(o => o.value === (tarjeta.model.codificador || "")))
                                    onActivated: (i) => {
                                        Studio.salidas.setCodificador(tarjeta.salida, model[i].value)
                                    }
                                    ToolTip.visible: hovered; ToolTip.delay: 400
                                    ToolTip.text: qsTr("El de video de esta salida: rige desde lo próximo que arranque en ella (transmisión, destino o grabación)")
                                }
                            }
                            // Sus destinos (salen con su programa): cada uno con su plataforma, cuenta y
                            // vivo, su estado (conectando, en vivo, reintentando), lo que sale y la salud
                            // que informa la plataforma (Studio.cuentas.vivos, el modelo avisa por fila).
                            Text { text: qsTr("Destinos"); color: Theme.textDim; font { pixelSize: 12; weight: Font.DemiBold } }
                            ListaConClave {
                                id: susDestinos
                                clave: "uid"
                                roles: ["nombre", "plataformaNombre", "cuentaNombre", "vivoTitulo", "estado", "estadoTexto", "kbps",
                                        "activo", "respaldo", "saludTexto", "choque"]
                                lista: Studio.cuentas.vivos.porSalida[tarjeta.salida] || []
                            }
                            Text {
                                visible: susDestinos.count === 0
                                Layout.fillWidth: true; wrapMode: Text.WordWrap
                                text: tarjeta.porOmision ? qsTr("Ninguno además de la transmisión principal.") : qsTr("Ninguno todavía: agregá uno para que esta salida transmita.")
                                color: Theme.textFaint; font.pixelSize: 11
                            }
                            Repeater {
                                model: susDestinos
                                delegate: ColumnLayout {
                                    id: dest
                                    required property string uid
                                    required property string nombre
                                    required property string plataformaNombre
                                    required property string cuentaNombre
                                    required property string vivoTitulo
                                    required property string estado
                                    required property string estadoTexto
                                    required property int kbps
                                    required property bool activo
                                    required property bool respaldo
                                    required property string saludTexto
                                    required property string choque
                                    Layout.fillWidth: true
                                    spacing: 1
                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Rectangle { width: 8; height: 8; radius: 4
                                                    color: dest.estado === "en_vivo" ? Theme.live : dest.estado === "reintentando" || dest.estado === "conectando" ? Theme.amber : Theme.textFaint }
                                        Text { Layout.fillWidth: true; elide: Text.ElideRight
                                               text: dest.respaldo ? qsTr("%1 · respaldo").arg(dest.nombre) : dest.nombre
                                               color: Theme.text; font.pixelSize: 12 }
                                        Text { visible: dest.activo; text: qsTr("%1 kbps").arg(dest.kbps); color: Theme.textDim; font.pixelSize: 11 }
                                        GlassButton {
                                            compact: true; text: dest.activo ? qsTr("Cortar") : qsTr("Iniciar")
                                            active: dest.activo; activeColor: Theme.live
                                            onClicked: {
                                                if (!dest.activo) { Studio.emision.iniciarDestinoUi(dest.uid); return }
                                                const id = dest.uid, n = dest.nombre
                                                ApplicationWindow.window.confirm({ title: qsTr("¿Cortar «%1»?").arg(n), text: qsTr("Los demás destinos siguen."),
                                                                                   accept: qsTr("Cortar"), reject: qsTr("Cancelar"), action: function() { Studio.emision.detenerDestinoUi(id) } })
                                            }
                                        }
                                        GlassButton { compact: true; text: "✕"; visible: !dest.activo
                                                      onClicked: Studio.emision.borrarDestinoUi(dest.uid) }
                                    }
                                    // Plataforma · cuenta · estado · salud.
                                    Text {
                                        Layout.fillWidth: true; Layout.leftMargin: 14; elide: Text.ElideRight
                                        text: (dest.cuentaNombre !== "" ? qsTr("%1 · %2").arg(dest.plataformaNombre).arg(dest.cuentaNombre) : dest.plataformaNombre)
                                              + " · " + dest.estadoTexto + (dest.saludTexto !== "" ? " · " + dest.saludTexto : "")
                                        color: Theme.textFaint; font.pixelSize: 11
                                    }
                                    Text {
                                        visible: dest.choque !== ""
                                        Layout.fillWidth: true; Layout.leftMargin: 14; wrapMode: Text.WordWrap
                                        text: dest.choque
                                        color: Theme.amber; font.pixelSize: 11
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                GlassButton { compact: true; text: qsTr("+ Vivo de una cuenta…"); onClicked: { nuevoVivo.salida = tarjeta.salida; nuevoVivo.open() }
                                              ToolTip.visible: hovered; ToolTip.delay: 400
                                              ToolTip.text: qsTr("YouTube, Twitch o Facebook: elegí la cuenta y el vivo (o creá uno)") }
                                GlassButton { compact: true; text: qsTr("+ RTMP/SRT…"); onClicked: { nuevoDestino.salida = tarjeta.salida; nuevoDestino.open() } }
                                Item { Layout.fillWidth: true }
                                GlassButton {
                                    compact: true; visible: !tarjeta.porOmision
                                    text: qsTr("Borrar salida")
                                    onClicked: borrarDlg.abrir(tarjeta.salida, tarjeta.model.nombre, susDestinos.count)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
