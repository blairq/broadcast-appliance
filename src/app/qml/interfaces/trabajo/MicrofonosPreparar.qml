// Preparar los micrófonos de la mesa: conectar el equipo, de quién es cada uno y con qué cámara, qué pasa
// cuando uno se abre, y probarlo sin que cambie lo que se ve. La misma hoja en los cuatro sistemas que la
// usan: donde hay bancas, cada lugar es una banca; donde no, es el micrófono. Studio.microfonos.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Popup {
    id: pop
    readonly property var m: Studio.microfonos
    readonly property var e: m.estado
    readonly property var equipo: e.equipo || ({ estado: "sin_equipo" })
    readonly property bool conectado: equipo.estado === "conectado"
    readonly property var hace: e.hace || ({ modo: "mano", rotulo: true, camara: true })
    readonly property var asientos: Array.from(e.asientos || [])
    readonly property var sueltos: Array.from(e.sueltos || [])
    readonly property var esperando: e.esperando || null
    readonly property var sinMicrofono: Array.from(e.personas || []).filter(p => !p.banca)
    /// Cada cámara, sola o en una de sus posiciones: es una sola lista para elegir.
    readonly property var tomas: [{ t: qsTr("Sin cámara"), c: "", p: "" }].concat(...Array.from(e.camaras || []).map(c =>
        [{ t: c.nombre, c: c.nombre, p: "" }].concat(Array.from(c.posiciones || []).map(p => ({ t: c.nombre + " · " + p, c: c.nombre, p: p })))))
    property string elegido: "" ///< cómo se está por conectar: ip (por la red) o cable
    onConectadoChanged: if (conectado) elegido = ""
    onClosed: { if (esperando) m.esperarUi({}); if (e.prueba) m.probarUi(false) }

    modal: true
    padding: 22
    width: Math.min(1080, Overlay.overlay ? Overlay.overlay.width - 40 : 1080)
    height: Math.min(760, Overlay.overlay ? Overlay.overlay.height - 40 : 760)
    anchors.centerIn: Overlay.overlay
    background: Rectangle { color: Theme.bg; border.color: Theme.glassBorder; radius: Theme.redondeo(18) }

    component Titulo: Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold }
    }
    component Nota: Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    component Opcion: Rectangle {
        id: op
        property string texto: ""
        property string detalle: ""
        property bool puesta: false
        signal pedida()
        Layout.fillWidth: true
        implicitHeight: letra.implicitHeight + 20; radius: Theme.redondeo(12)
        color: puesta ? Theme.tenida(Theme.destacado, 0.16) : zona.containsMouse ? Theme.velo(0.1) : Theme.velo(0.04)
        border { width: puesta || activeFocus ? 2 : 1; color: activeFocus ? Theme.text : puesta ? Theme.destacado : Theme.glassBorder }
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: texto
        Accessible.checked: puesta
        Accessible.onPressAction: pedida()
        Keys.onSpacePressed: pedida()
        Keys.onReturnPressed: pedida()
        ColumnLayout {
            id: letra
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            spacing: 2
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: op.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
        }
        MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: op.pedida() }
    }
    component Interruptor: RowLayout {
        id: it
        property string texto: ""
        property bool puesto: false
        signal pedido(bool si)
        Layout.fillWidth: true
        spacing: 10
        Toggle { checked: it.puesto; onToggled: (si) => it.pedido(si); Accessible.role: Accessible.CheckBox; Accessible.name: it.texto; Accessible.checked: it.puesto }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: it.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
    }
    component Hoja: Flickable {
        id: rollo
        default property alias cosas: columna.data
        Layout.fillHeight: true
        clip: true
        contentHeight: columna.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ColumnLayout { id: columna; width: rollo.width - 12; spacing: 12 }
    }

    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Los micrófonos de la mesa"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 24; weight: Font.Bold } }
            GlassButton { objectName: "microfonos:listo"; text: qsTr("Listo"); onClicked: pop.close() }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 22

            // --- El equipo, qué pasa al abrirse uno, y lo demás ---------------------------------------
            Hoja {
                Layout.preferredWidth: pop.width * 0.37
                RowLayout {
                    Layout.fillWidth: true
                    visible: pop.equipo.estado !== "sin_equipo"
                    spacing: 8
                    Rectangle { width: 12; height: 12; radius: 6; color: pop.conectado ? Theme.ok : Theme.warn }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        text: pop.equipo.estado === "conectando" ? qsTr("Conectando…") : !pop.conectado ? qsTr("Sin conexión")
                            : pop.equipo.ejemplo ? qsTr("Equipo de ejemplo") : pop.equipo.como === "cable" ? qsTr("Conectado por cable") : qsTr("Conectado por la red")
                        color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold }
                    }
                    GlassButton { compact: true; letra: 13; text: pop.conectado ? qsTr("Desconectar") : qsTr("Cancelar"); onClicked: pop.m.desconectarUi() }
                }
                Nota { visible: pop.equipo.estado === "sin_conexion"; text: (pop.equipo.motivo || "") + " " + qsTr("Mientras tanto, todo lo demás anda igual.") }
                Nota { visible: pop.conectado && pop.equipo.ejemplo === true; text: qsTr("Es de mentira, para practicar: tocá «Apretar» en un micrófono y mirá qué pasa. Mientras se transmite o se graba no cambia nada.") }
                Nota { visible: pop.conectado && pop.equipo.decide_la_sala === true; text: qsTr("Quién puede abrir su micrófono lo decide el equipo de la sala, no este programa.") }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: !pop.conectado && pop.equipo.estado !== "conectando"
                    spacing: 8
                    Titulo { text: qsTr("¿Cómo está conectado?") }
                    GlassButton {
                        visible: !!pop.e.siempre
                        implicitHeight: 44; letra: 15; active: true; activeColor: Theme.destacado
                        text: qsTr("Conectar con el de siempre")
                        onClicked: pop.m.conectarUi({ como: "siempre" })
                    }
                    Opcion { texto: qsTr("Por la red"); detalle: qsTr("Un cable de red, o el wifi de la sala."); puesta: pop.elegido === "ip"; onPedida: pop.elegido = "ip" }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: pop.elegido === "ip"
                        spacing: 8
                        AsambleaCampo { id: direccion; nombre: qsTr("La dirección del equipo. La sabe quien lo instaló."); ejemplo: qsTr("Por ejemplo, 192.168.0.100"); valor: pop.equipo.como !== "cable" ? pop.equipo.donde || "" : "" }
                        GlassButton { Layout.alignment: Qt.AlignBottom; implicitHeight: 42; active: true; activeColor: Theme.destacado; text: qsTr("Conectar"); onClicked: pop.m.conectarUi({ donde: direccion.texto.trim() }) }
                    }
                    Opcion { texto: qsTr("Con un cable a esta computadora"); detalle: qsTr("Un cable serie, casi siempre con un adaptador USB."); puesta: pop.elegido === "cable"
                             onPedida: { pop.elegido = "cable"; pop.m.buscarCablesUi() } }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: pop.elegido === "cable"
                        spacing: 6
                        Nota { visible: pop.e.buscando === true; text: qsTr("Buscando…") }
                        Nota { visible: pop.e.buscando !== true && Array.from(pop.e.puertos || []).length === 0; text: qsTr("No se encontró ningún cable. Enchufalo y volvé a buscar.") }
                        Repeater {
                            model: Array.from(pop.e.puertos || [])
                            GlassButton {
                                required property var modelData
                                letra: 14
                                text: qsTr("Conectar con «%1»").arg(modelData.descripcion && modelData.descripcion !== "n/a" ? modelData.descripcion : modelData.puerto)
                                onClicked: pop.m.conectarUi({ como: "cable", donde: modelData.puerto })
                            }
                        }
                        GlassButton { compact: true; letra: 13; enabled: pop.e.buscando !== true; text: qsTr("Volver a buscar"); onClicked: pop.m.buscarCablesUi() }
                    }
                    Opcion { objectName: "microfonos:ejemplo"; texto: qsTr("Practicar sin el equipo"); detalle: qsTr("Unos micrófonos de mentira, para aprender y dejar todo pensado antes de ir a la sala."); onPedida: pop.m.conectarUi({ como: "ejemplo" }) }
                }

                Titulo { Layout.topMargin: 6; text: qsTr("Cuando alguien abre su micrófono") }
                Opcion { texto: qsTr("Lo manejo a mano"); detalle: qsTr("No cambia nada solo."); puesta: pop.hace.modo === "mano"; onPedida: pop.m.ajustarUi({ modo: "mano" }) }
                Opcion { texto: qsTr("Avisarme"); detalle: qsTr("Dice quién lo abrió, y con un toque le doy la palabra."); puesta: pop.hace.modo === "avisa"; onPedida: pop.m.ajustarUi({ modo: "avisa" }) }
                Opcion { texto: qsTr("Darle la palabra solo"); detalle: qsTr("Cambia sin preguntar. Siempre se puede corregir a mano."); puesta: pop.hace.modo === "solo"; onPedida: pop.m.ajustarUi({ modo: "solo" }) }
                Interruptor { enabled: pop.hace.modo !== "mano"; opacity: enabled ? 1 : 0.5; texto: qsTr("Poner su nombre en pantalla"); puesto: pop.hace.rotulo === true; onPedido: (si) => pop.m.ajustarUi({ rotulo: si }) }
                Interruptor { enabled: pop.hace.modo !== "mano"; opacity: enabled ? 1 : 0.5; texto: qsTr("Mostrar su cámara"); puesto: pop.hace.camara === true; onPedido: (si) => pop.m.ajustarUi({ camara: si }) }
                Nota { text: pop.e.bancas === true ? qsTr("En una sesión reservada, en el cuarto intermedio o con una placa puesta, un micrófono abierto no cambia nada de lo que se ve.")
                                                   : qsTr("En una pausa o con una placa puesta, un micrófono abierto no cambia nada de lo que se ve.") }

                GlassButton { id: mas; compact: true; letra: 13; property bool abierto: false; visible: pop.conectado && !pop.equipo.ejemplo; text: abierto ? qsTr("Menos opciones") : qsTr("Más opciones"); onClicked: abierto = !abierto }
                Interruptor { visible: mas.visible && mas.abierto; texto: qsTr("Dejar que el programa también abra y cierre micrófonos"); puesto: pop.equipo.escucha === false; onPedido: (si) => pop.m.manejarUi(si) }
                Nota { visible: mas.visible && mas.abierto; text: qsTr("Apagado, el programa solo escucha: los micrófonos de la sala los manejan las personas, como siempre.") }
            }

            Rectangle { Layout.fillHeight: true; width: 1; color: Theme.glassBorder }

            // --- De quién es cada uno ------------------------------------------------------------------
            Hoja {
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Titulo { text: qsTr("De quién es cada micrófono") }
                    GlassButton {
                        objectName: "microfonos:probar"
                        visible: pop.conectado && pop.asientos.some(a => a.unidad > 0)
                        active: pop.e.prueba === true; activeColor: Theme.destacado
                        text: pop.e.prueba ? qsTr("Terminar la prueba") : qsTr("Probar")
                        onClicked: pop.m.probarUi(!pop.e.prueba)
                    }
                }
                Nota { visible: !pop.conectado; text: pop.e.bancas ? qsTr("Son las bancas de «Integrantes». Conectá el equipo para darle a cada una su micrófono.") : qsTr("Conectá el equipo para decir de quién es cada uno.") }

                // La prueba, o lo que se está esperando de la sala.
                Rectangle {
                    Layout.fillWidth: true
                    visible: pop.e.prueba === true || !!pop.esperando
                    implicitHeight: aviso.implicitHeight + 24; radius: Theme.redondeo(12)
                    color: Theme.tenida(Theme.destacado, 0.16)
                    border.color: Theme.destacado
                    RowLayout {
                        id: aviso
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
                        spacing: 10
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                                text: pop.esperando ? qsTr("Pedile a %1 que apriete el botón de su micrófono.").arg(pop.esperando.nombre || qsTr("la banca %1").arg(pop.esperando.banca))
                                    : pop.e.ultimo ? pop.e.ultimo.que : qsTr("Que cada uno apriete su botón. Lo que se ve no cambia.")
                                color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
                            }
                            Text {
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; textFormat: Text.PlainText
                                text: pop.esperando ? (pop.esperando.ocupado ? qsTr("Ese micrófono ya es de %1. Que apriete el suyo.").arg(pop.esperando.ocupado) : "")
                                    : qsTr("Probados: %1 de %2.").arg(pop.asientos.filter(a => a.probado).length).arg(pop.asientos.filter(a => a.unidad > 0).length)
                                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                            }
                        }
                        GlassButton { visible: !!pop.esperando; compact: true; letra: 13; text: qsTr("Dejar"); onClicked: pop.m.esperarUi({}) }
                    }
                }
                GlassButton {
                    objectName: "microfonos:todas"
                    visible: pop.conectado && !pop.esperando && !pop.e.prueba && pop.e.bancas === true && pop.asientos.filter(a => a.unidad === 0).length > 1
                    text: qsTr("Asignarlos uno por uno, apretando los botones"); onClicked: pop.m.esperarUi({ todas: true })
                }
                Nota { visible: pop.e.bancas === true && pop.asientos.length === 0; text: qsTr("Todavía no hay integrantes. Cargalos primero, cada uno en su banca.") }

                Repeater {
                    model: pop.asientos.length
                    Rectangle {
                        id: lugar
                        required property int index
                        readonly property var a: pop.asientos[index] || ({})
                        readonly property bool tiene: a.unidad > 0
                        Layout.fillWidth: true
                        implicitHeight: datos.implicitHeight + 18; radius: Theme.redondeo(12)
                        color: a.abierto ? Theme.tenida(Theme.ok, 0.18) : Theme.panel
                        border { width: a.abierto ? 2 : 1; color: a.abierto ? Theme.ok : Theme.glassBorder }
                        GridLayout {
                            id: datos
                            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
                            columns: width < 520 ? 1 : 2
                            columnSpacing: 10; rowSpacing: 6
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: lugar.a.nombre || qsTr("Vacía"); color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                                Text {
                                    Layout.fillWidth: true; elide: Text.ElideRight
                                    text: [pop.e.bancas ? qsTr("Banca %1").arg(lugar.a.banca) : "",
                                           !lugar.tiene ? qsTr("sin micrófono") : qsTr("Micrófono %1").arg(lugar.a.unidad),
                                           !lugar.tiene || !pop.conectado ? "" : !lugar.a.conectada ? qsTr("no está enchufado") : lugar.a.abierto ? qsTr("abierto") : lugar.a.pide > 0 ? qsTr("pide la palabra") : "",
                                           pop.e.prueba && lugar.a.probado ? qsTr("probado ✓") : ""].filter(t => t !== "").join(" · ")
                                    color: lugar.tiene && pop.conectado && !lugar.a.conectada ? Theme.warn : Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                                }
                            }
                            RowLayout {
                                Layout.alignment: datos.columns === 2 ? Qt.AlignRight : Qt.AlignLeft
                                spacing: 6
                                ComboBox {
                                    visible: lugar.tiene
                                    Layout.preferredWidth: 210
                                    model: pop.tomas.map(t => t.t)
                                    readonly property int cual: pop.tomas.findIndex(t => t.c === (lugar.a.camara || "") && t.p === (lugar.a.posicion || ""))
                                    currentIndex: cual
                                    displayText: cual < 0 ? qsTr("%1 (no está)").arg(lugar.a.camara) : cual === 0 ? qsTr("Su cámara…") : pop.tomas[cual].t
                                    Accessible.name: qsTr("La cámara de %1").arg(lugar.a.nombre)
                                    onActivated: (i) => pop.m.camaraUi(lugar.a.banca, pop.tomas[i].c, pop.tomas[i].p)
                                }
                                GlassButton { compact: true; letra: 13; visible: lugar.tiene && pop.conectado && pop.equipo.ejemplo === true; text: qsTr("Apretar"); Accessible.name: qsTr("Apretar el botón de %1").arg(lugar.a.nombre); onClicked: pop.m.apretarUi(lugar.a.unidad) }
                                GlassButton { compact: true; letra: 13; visible: !lugar.tiene && pop.conectado && !pop.esperando; text: qsTr("Darle un micrófono"); onClicked: pop.m.esperarUi({ banca: lugar.a.banca }) }
                                GlassButton { compact: true; letra: 13; visible: lugar.tiene; text: "✕"; Accessible.name: qsTr("Sacarle el micrófono a %1").arg(lugar.a.nombre)
                                              ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: Accessible.name; onClicked: pop.m.asignarUi({ unidad: lugar.a.unidad }) }
                            }
                        }
                    }
                }

                // Donde no hay bancas, quién falta: los que ya están cargados en el oficio, o un nombre a mano.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: pop.conectado && pop.e.bancas === false && !pop.esperando && !pop.e.prueba
                    spacing: 8
                    Titulo { text: qsTr("¿A quién le falta?") }
                    Nota { text: pop.sinMicrofono.length > 0 ? qsTr("Tocá un nombre y que esa persona apriete el botón de su micrófono.") : qsTr("Escribí el nombre de quien se sienta a la mesa.") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: pop.sinMicrofono.slice(0, 40)
                            GlassButton { required property var modelData; letra: 14; text: modelData.nombre; onClicked: pop.m.esperarUi({ nombre: modelData.nombre, cargo: modelData.cargo || "" }) }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        AsambleaCampo { id: otro; ejemplo: qsTr("Otra persona") }
                        GlassButton { implicitHeight: 42; enabled: otro.texto.trim() !== ""; text: qsTr("Darle un micrófono"); onClicked: pop.m.esperarUi({ nombre: otro.texto.trim() }) }
                    }
                }

                // Los que no son de nadie: con alguien esperando, se puede elegir de acá en vez de apretar.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: pop.sueltos.length > 0 && !pop.e.prueba
                    spacing: 8
                    Titulo { text: qsTr("Los que no son de nadie") }
                    Nota { text: pop.esperando ? qsTr("Si ya sabés cuál es, elegilo de acá.") : "" }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: pop.sueltos
                            GlassButton {
                                required property var modelData
                                letra: 14
                                enabled: !!pop.esperando || pop.equipo.ejemplo === true
                                active: modelData.abierto === true; activeColor: Theme.ok
                                text: qsTr("Micrófono %1").arg(modelData.unidad)
                                onClicked: { if (pop.esperando) pop.m.elegirUi(modelData.unidad); else pop.m.apretarUi(modelData.unidad) }
                            }
                        }
                    }
                }
            }
        }
    }
}
