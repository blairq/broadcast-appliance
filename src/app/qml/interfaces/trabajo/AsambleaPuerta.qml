// La puerta: se busca por nombre, unidad o código y se marca quién llegó. A la derecha de cada uno,
// lo que hace falta si algo no es simple: dio un poder, debe, es de otro departamento.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista || ({})
    readonly property var p: v.privado || ({})
    readonly property var todos: p.miembros || []
    property string filtro: "todos"
    property string abierto: ""  ///< el id del que se está viendo
    property string llegado: ""  ///< el último que se marcó: su código se dicta
    property string error: ""
    readonly property string busco: aplanar(buscador.text)
    readonly property var vistos: todos.filter(m => (filtro === "faltan" ? !m.presente && !m.cuenta : filtro === "estan" ? m.presente : filtro === "poder" ? m.apoderado !== "" || m.representa > 0 : true)
                                                    && busco.split(" ").every(t => m.buscar.includes(t)))
    readonly property var ultimo: todos.find(m => m.id === llegado) || null
    /// La página donde se vota: al que está lejos se le copia con su código puesto.
    readonly property string urlVotar: (Studio.publico.enlace || {}).ok === true && Studio.publico.enlace.remoto !== false ? Studio.publico.enlace.url || "" : ""
    Component.onCompleted: Studio.publico.pedirEnlace(true)
    function aplanar(t) { return t.trim().toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "") }
    function hacer(que, datos) { error = Studio.oficio.hacer(que, datos); return error === "" }
    function nombre(m) { return (m.unidad ? m.unidad + " " : "") + m.nombre }
    function persona(m) { return m.titular !== "" ? m.titular : m.id }
    function llego(m, como) { if (hacer("llego", { id: m.id, como: como || "sala" })) { llegado = persona(m); abierto = ""; buscador.clear(); buscador.forceActiveFocus() } }
    /// Los que entraron por video, para decir quién es cada uno y saber si se le corta.
    readonly property var conf: Studio.conference
    /// «Se fue» cambia el quórum: se pide dos veces, en el mismo botón.
    property string seguro: ""
    Timer { id: dudar; interval: 4000; onTriggered: raiz.seguro = "" }
    function seFue(m) { if (seguro !== m.id) { seguro = m.id; dudar.restart() } else { seguro = ""; hacer("se_fue", { id: m.id }) } }
    readonly property var dicen: todos.filter(m => m.dice === true && m.titular === "")
    readonly property var cortados: todos.filter(m => m.corteMin >= 0 && m.titular === "")
    /// Las boletas que tiene quien llegó: la suya y las que trae.
    function porQuienVota(id) { return todos.filter(m => m.cuenta && m.puedeVotar && (persona(m) === id || (!m.presente && m.apoderado === id) || (m.titular !== "" && !m.presente && (todos.find(t => t.id === m.titular) || {}).apoderado === id))) }
    titulo: qsTr("La puerta")
    dato: todos.length > 0 ? qsTr("%1 en la lista").arg(todos.length) : ""

    RowLayout {
        Layout.fillWidth: true
        visible: raiz.todos.length > 0
        spacing: 8
        TextField {
            id: buscador
            Layout.fillWidth: true
            implicitHeight: 50; leftPadding: 16
            color: Theme.text; placeholderTextColor: Theme.textDim
            placeholderText: qsTr("Nombre, unidad o código")
            font { family: Theme.font; pixelSize: 18 }
            Accessible.name: placeholderText
            background: Rectangle { radius: Theme.redondeo(14); color: Theme.field; border { width: buscador.activeFocus ? 2 : 1; color: buscador.activeFocus ? Theme.text : Theme.glassBorder } }
            // Con uno solo a la vista, Enter lo marca: en la puerta hay cola.
            onAccepted: if (raiz.busco !== "" && raiz.vistos.length === 1 && !raiz.vistos[0].presente) raiz.llego(raiz.vistos[0])
            Keys.onEscapePressed: clear()
        }
        GlassButton { implicitHeight: 50; radius: Theme.redondeo(14); letra: 15; icon: "+"; text: qsTr("No está en la lista"); onClicked: { alta.abierta = !alta.abierta; raiz.error = "" } }
    }
    Flow {
        Layout.fillWidth: true
        visible: raiz.todos.length > 0
        spacing: 6
        Repeater {
            model: [ { v: "todos", t: qsTr("Todos") }, { v: "faltan", t: qsTr("Faltan") }, { v: "estan", t: qsTr("Están") }, { v: "poder", t: qsTr("Con poder") } ]
            delegate: GlassButton { required property var modelData; implicitHeight: 34; text: modelData.t; active: raiz.filtro === modelData.v; onClicked: raiz.filtro = modelData.v }
        }
    }
    AsambleaPedido { visible: !!pedido && !raiz.p.constituida } // empezada, sale en «La asamblea»
    AsambleaCelular { conBoton: false }
    AsambleaAvisos { error: raiz.error }
    component Renglon: Rectangle { // alguien por quien hay que decidir algo
        id: ren
        property string texto: ""
        property string si: ""
        property string no: ""
        property color tono: Theme.amber
        signal dijoSi()
        signal dijoNo()
        Layout.fillWidth: true
        implicitHeight: adentro.implicitHeight + 20; radius: Theme.redondeo(12)
        color: Qt.alpha(tono, 0.12); border.color: Qt.alpha(tono, 0.6)
        RowLayout {
            id: adentro
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            spacing: 8
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: ren.texto; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
            GlassButton { implicitHeight: 40; active: true; text: ren.si; onClicked: ren.dijoSi() }
            GlassButton { implicitHeight: 40; text: ren.no; onClicked: ren.dijoNo() }
        }
    }
    Repeater { // abrieron el enlace de su invitación: dicen que llegaron, y lo confirma la mesa
        model: raiz.dicen.slice(0, 3)
        delegate: Renglon { required property var modelData; texto: qsTr("%1 dice que llegó.").arg(raiz.nombre(modelData)); si: qsTr("Está acá"); no: qsTr("No está")
                            onDijoSi: raiz.llego(modelData); onDijoNo: raiz.hacer("se_fue", { id: modelData.id, error: true }) }
    }
    Repeater { // a distancia, y la sala de video no los ve
        model: raiz.cortados.slice(0, 3)
        delegate: Renglon { required property var modelData; tono: Theme.live
                            texto: modelData.corteMin < 1 ? qsTr("A %1 se le cortó recién. ¿Se fue?").arg(raiz.nombre(modelData)) : qsTr("A %1 se le cortó hace %2 min. ¿Se fue?").arg(raiz.nombre(modelData)).arg(modelData.corteMin)
                            si: qsTr("Se fue"); no: qsTr("Sigue por teléfono"); onDijoSi: raiz.hacer("se_fue", { id: modelData.id }); onDijoNo: raiz.hacer("en_la_sala", { id: modelData.id, nombre: "" }) }
    }

    Rectangle { // recién llegado: lo que hay que decirle
        visible: !!raiz.ultimo && raiz.ultimo.presente
        Layout.fillWidth: true
        implicitHeight: recien.implicitHeight + 24; radius: Theme.redondeo(14)
        color: Theme.destacado
        readonly property color letra: Theme.sobre(Theme.destacado)
        RowLayout {
            id: recien
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 18; rightMargin: 14 }
            spacing: 14
            ColumnLayout {
                Layout.fillWidth: true; spacing: 2
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                       text: raiz.ultimo ? raiz.ultimo.nombre : ""; color: parent.parent.parent.letra; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                    readonly property var suyas: raiz.ultimo ? raiz.porQuienVota(raiz.ultimo.id) : []
                    text: suyas.length === 0 ? qsTr("No vota.") : suyas.length === 1 && suyas[0].id === raiz.ultimo.id ? qsTr("Vota con este código en su teléfono.")
                          : qsTr("Tiene %1 votos: %2.").arg(suyas.length).arg(suyas.map(m => m.unidad || m.nombre).join(", "))
                    color: parent.parent.parent.letra; font { family: Theme.font; pixelSize: 14 }
                }
            }
            Text { text: raiz.ultimo ? raiz.ultimo.codigo : ""; color: parent.parent.letra
                   font { family: Theme.mono; pixelSize: 32; weight: Font.Bold; letterSpacing: 4 } }
            GlassButton { implicitHeight: 42; letra: 15; active: true; activeColor: parent.parent.letra; text: qsTr("No era esta persona")
                          onClicked: if (raiz.hacer("se_fue", { id: raiz.llegado, error: true })) raiz.llegado = "" }
            GlassButton { implicitHeight: 42; letra: 15; active: true; activeColor: parent.parent.letra; text: qsTr("Listo"); onClicked: raiz.llegado = "" }
        }
    }
    RowLayout { // el que no figura
        id: alta
        property bool abierta: false
        visible: abierta
        Layout.fillWidth: true
        spacing: 8
        TextField { id: nuevo; Layout.fillWidth: true; implicitHeight: 42; color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("Nombre y apellido"); font { family: Theme.font; pixelSize: 15 } }
        TextField { id: unidad; Layout.preferredWidth: 110; implicitHeight: 42; color: Theme.text; placeholderTextColor: Theme.textDim; placeholderText: qsTr("Unidad"); font { family: Theme.font; pixelSize: 15 } }
        GlassButton { implicitHeight: 42; text: qsTr("Es miembro"); onClicked: if (raiz.hacer("agregar", { nombre: nuevo.text, unidad: unidad.text })) { buscador.text = nuevo.text; nuevo.clear(); unidad.clear(); alta.abierta = false } }
        GlassButton { implicitHeight: 42; text: qsTr("Solo trae poderes"); onClicked: if (raiz.hacer("agregar", { nombre: nuevo.text, invitado: true })) { buscador.text = nuevo.text; nuevo.clear(); alta.abierta = false } }
    }

    Vacio { visible: raiz.todos.length === 0; texto: qsTr("Todavía no hay nadie en la lista. Se carga en el paso «Miembros», pegando la planilla.") }
    Item { visible: raiz.todos.length === 0; Layout.fillHeight: true }
    ListView {
        id: lista
        Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 160
        visible: raiz.todos.length > 0
        clip: true; spacing: 6; reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        model: raiz.vistos
        delegate: Rectangle {
            id: fila
            required property var modelData
            readonly property var m: modelData
            readonly property bool detalle: raiz.abierto === m.id
            width: ListView.view.width - 10
            height: cuerpo.implicitHeight + 16
            radius: Theme.redondeo(12)
            color: Theme.panel
            border { width: detalle ? 2 : 1; color: detalle ? Theme.text : m.presente ? Theme.ok : Theme.glassBorder }
            ColumnLayout {
                id: cuerpo
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8; leftMargin: 14 }
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { visible: fila.m.unidad !== ""; Layout.preferredWidth: 58; elide: Text.ElideRight; text: fila.m.unidad; textFormat: Text.PlainText
                           color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold } }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: fila.m.nombre; textFormat: Text.PlainText
                               color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                            text: [ fila.m.presente ? (fila.m.como === "remoto" ? qsTr("a distancia desde las %1") : qsTr("llegó a las %1")).arg(fila.m.llego)
                                    : fila.m.apoderado !== "" ? (fila.m.apoderadoEsta ? qsTr("lo representa %1") : qsTr("dio poder a %1, que no llegó")).arg(fila.m.apoderadoNombre) : "",
                                    fila.m.representa > 0 ? qsTr("representa a %1").arg(fila.m.representa) : "",
                                    fila.m.titular !== "" ? qsTr("es la misma persona de %1").arg((raiz.todos.find(t => t.id === fila.m.titular) || {}).unidad || "") : "",
                                    fila.m.invitado ? qsTr("solo trae poderes") : "",
                                    fila.m.debe ? (fila.m.puedeVotar ? qsTr("debe") : qsTr("debe, no vota")) : "" ].filter(t => t !== "").join(" · ")
                            visible: text !== ""
                            color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                        }
                    }
                    GlassButton { implicitWidth: 44; implicitHeight: 42; text: fila.detalle ? "▴" : "⋯"; onClicked: { raiz.abierto = fila.detalle ? "" : fila.m.id; raiz.error = "" }
                                  Accessible.name: qsTr("Más de %1").arg(fila.m.nombre) }
                    GlassButton {
                        implicitWidth: 104; implicitHeight: 42; radius: Theme.redondeo(12); letra: 15
                        active: !fila.m.presente || raiz.seguro === fila.m.id
                        activeColor: raiz.seguro === fila.m.id ? Theme.live : Theme.destacado
                        text: !fila.m.presente ? qsTr("Llegó") : raiz.seguro === fila.m.id ? qsTr("¿Seguro?") : qsTr("Se fue")
                        onClicked: fila.m.presente ? raiz.seFue(fila.m) : raiz.llego(fila.m)
                    }
                }
                Loader { Layout.fillWidth: true; active: fila.detalle; visible: active; sourceComponent: masDeUno; onLoaded: item.m = Qt.binding(() => fila.m) }
            }
        }
    }
    Text { visible: raiz.todos.length > 0 && raiz.vistos.length === 0; Layout.fillWidth: true; Layout.bottomMargin: 20; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
           text: qsTr("Nadie con eso. Probá con el apellido o la unidad."); color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }

    Component {
        id: masDeUno
        ColumnLayout {
            id: mas
            property var m: ({})
            property bool dando: false
            spacing: 8
            Flow {
                Layout.fillWidth: true
                spacing: 6
                GlassButton { implicitHeight: 38; visible: !mas.m.presente; text: qsTr("Está a distancia"); onClicked: raiz.llego(mas.m, "remoto") }
                GlassButton { implicitHeight: 38; visible: !mas.m.presente && mas.m.apoderado === ""; active: mas.dando; text: qsTr("Dar su poder a…"); onClicked: mas.dando = !mas.dando }
                GlassButton { implicitHeight: 38; visible: mas.m.apoderado !== undefined && mas.m.apoderado !== ""; text: qsTr("Quitar el poder"); onClicked: raiz.hacer("poder", { id: mas.m.id, a: "" }) }
                GlassButton { implicitHeight: 38; visible: mas.m.presente === true; text: qsTr("No llegó: lo marqué por error"); onClicked: raiz.hacer("se_fue", { id: mas.m.id, error: true }) }
                GlassButton { implicitHeight: 38; text: mas.m.debe ? qsTr("Marcar que pagó") : qsTr("Marcar que debe"); onClicked: raiz.hacer("corregir", { id: mas.m.id, debe: !mas.m.debe }) }
                GlassButton { implicitHeight: 38; visible: !!mas.m.titular; text: qsTr("Es otra persona con el mismo nombre"); onClicked: raiz.hacer("misma_persona", { id: mas.m.id, de: "" }) }
                GlassButton { implicitHeight: 38; visible: mas.m.codigo !== undefined && mas.m.codigo !== "" && raiz.urlVotar !== ""; text: qsTr("Copiar su enlace para votar")
                              onClicked: { Studio.copiar(raiz.urlVotar + "&v=" + mas.m.codigo); Studio.notify(qsTr("Copiado. Mandáselo solo a %1: con ese enlace se vota en su nombre.").arg(mas.m.nombre), "ok") } }
                Text { height: 38; verticalAlignment: Text.AlignVCenter; text: qsTr("Código: %1").arg(mas.m.codigo || "—"); color: Theme.text; font { family: Theme.mono; pixelSize: 15 } }
            }
            Flow { // con qué nombre entró a la sala de video: así se sabe si se le corta
                visible: mas.m.presente === true && mas.m.como === "remoto"
                Layout.fillWidth: true
                spacing: 6
                Text { height: 38; verticalAlignment: Text.AlignVCenter; text: mas.m.enSala ? qsTr("En la sala de video es «%1».").arg(mas.m.enSala) : qsTr("¿Quién es en la sala de video?"); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                Repeater {
                    model: raiz.conf.lugares
                    delegate: GlassButton { required property string nombre; required property string pid; visible: pid !== "" && nombre !== mas.m.enSala; implicitHeight: 38; text: nombre
                                            onClicked: raiz.hacer("en_la_sala", { id: mas.m.id, nombre: nombre }) }
                }
            }
            ColumnLayout {
                visible: mas.dando
                Layout.fillWidth: true
                spacing: 6
                TextField { id: aQuien; Layout.fillWidth: true; implicitHeight: 42; color: Theme.text; placeholderTextColor: Theme.textDim
                            placeholderText: qsTr("¿Quién lo representa? Nombre o unidad"); font { family: Theme.font; pixelSize: 15 } }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: mas.dando ? raiz.todos.filter(x => x.id !== mas.m.id && x.titular === "" && x.apoderado === "" && raiz.aplanar(aQuien.text).split(" ").every(t => x.buscar.includes(t))).slice(0, 6) : []
                        delegate: GlassButton { required property var modelData; implicitHeight: 38; text: (modelData.unidad ? modelData.unidad + " " : "") + modelData.nombre
                                                onClicked: { const caja = mas; if (raiz.hacer("poder", { id: caja.m.id, a: modelData.id })) caja.dando = false } }
                    }
                }
            }
        }
    }
}
