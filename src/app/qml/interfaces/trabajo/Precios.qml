// Las listas de precios, para editarlas acá mismo: se escribe el precio, Enter, y cambia en todas las
// teles y en la carta. Un aumento a todos se ve primero, precio por precio, y recién después se hace.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    property var filas: []
    property string firma: ""
    property bool escribiendo: false
    readonly property var prueba: v ? v.privado.prueba : null
    /// Las que se ven y, al final, las guardadas (se arman sin que salgan en ningún lado).
    readonly property var listas: v ? Array.from(v.listas).concat(Array.from(v.privado.guardadas || []).map(l => Object.assign({ fuera: !l.guardada }, l))) : []
    dato: v && v.privado.faltan.length > 0 ? qsTr("Falta completar: %1").arg(v.privado.faltan.length) : ""

    readonly property var dudas: v ? Array.from(v.privado.dudas) : []
    readonly property var planilla: v ? v.privado.planilla : null
    readonly property string deshace: v ? v.privado.volver : ""
    /// Cambia un precio y dice cómo estaba y cómo quedó. Si salta demasiado, la cartelera lo deja en `dudas`.
    function cambiarPrecio(i, datos) {
        const antes = i.precio, e = hacer("precio", Object.assign({ id: i.id }, datos))
        if (e !== "") return e
        const x = listas.reduce((n, l) => n || Array.from(l.items).find(k => k.id === i.id), null)
        if (x && x.precio !== antes) Studio.notify(antes ? qsTr("%1: estaba a %2, ahora está a %3.").arg(x.nombre).arg(antes).arg(x.precio) : qsTr("%1: ahora está a %2.").arg(x.nombre).arg(x.precio), "ok")
        return ""
    }

    /// Las listas y sus productos, un renglón cada uno. No se rehace mientras alguien escribe un precio.
    function armar() {
        if (escribiendo) return
        const f = [], q = busca.text.trim().toLowerCase()
        for (const l of listas) {
            const items = Array.from(l.items).filter(i => i.nombre.toLowerCase().includes(q))
            if (q !== "" && items.length === 0) continue
            f.push({ lista: true, id: l.id, titulo: l.titulo, horario: l.horario, guardada: l.guardada === true, fuera: l.fuera === true, desdeMs: l.desdeMs || 0, hastaMs: l.hastaMs || 0, ahora: Array.from(v.privado.ahora).includes(l.id) })
            items.forEach((i, n) => f.push(Object.assign({ lugar: n }, i)))
        }
        const t = JSON.stringify(f)
        if (t === firma) return
        const y = tabla.contentY
        firma = t
        filas = f
        tabla.contentY = Math.min(y, Math.max(0, tabla.contentHeight - tabla.height))
    }
    onListasChanged: armar()
    onEscribiendoChanged: Qt.callLater(armar)
    Component.onCompleted: armar()

    Flow {
        id: herramientas
        Layout.fillWidth: true
        Layout.preferredWidth: 400 // que el ancho de la pieza no salga del buscador
        spacing: 8
        visible: raiz.listas.length > 0
        TextField {
            id: busca
            /// Lo que dejan los botones; en una ventana chica, un renglón para él. Con el ancho de la pieza y no
            /// el del Flow: escondido (sin listas), el Flow mide lo que sus hijos, y los dos se corrían sin parar.
            readonly property real queda: raiz.width - Array.from(herramientas.children).reduce((n, x) => x === busca || !x.visible ? n : n + x.implicitWidth + 8, 0)
            width: queda >= 130 ? queda : raiz.width
            height: 40
            leftPadding: 14
            placeholderText: qsTr("Buscar un producto")
            color: Theme.text; placeholderTextColor: Theme.textDim
            font { family: Theme.font; pixelSize: 15 }
            background: Rectangle { radius: Theme.redondeo(20); color: Theme.panel; border { width: busca.activeFocus ? 2 : 1; color: busca.activeFocus ? Theme.text : Theme.glassBorder } }
            onTextChanged: raiz.armar()
        }
        GlassButton { implicitHeight: 40; letra: 14; text: qsTr("Cambiar todos"); icon: "%"; onClicked: ajuste.open() }
        GlassButton { implicitHeight: 40; letra: 14; text: qsTr("Lista nueva"); icon: "+"; onClicked: hojaLista.abrir(null) }
        GlassButton { implicitHeight: 40; letra: 14; text: qsTr("Pegar una lista"); onClicked: hojaPegar.open() }
        // Dice qué deshace. Los turnos y lo que llega de la planilla no pasan por acá.
        GlassButton { implicitHeight: 40; letra: 14; visible: raiz.deshace !== ""; text: qsTr("Deshacer: %1").arg(raiz.deshace.length > 34 ? raiz.deshace.slice(0, 33) + "…" : raiz.deshace); icon: "↶"; onClicked: raiz.hacer("volver") }
    }

    // --- Un precio que salta demasiado espera un sí ------------------------------------------------
    Repeater {
        model: raiz.dudas
        delegate: Rectangle {
            id: duda
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: filaDuda.implicitHeight + 22
            radius: Theme.redondeo(14)
            color: Theme.destacado
            GridLayout {
                id: filaDuda
                columns: duda.width < 620 ? 1 : 2
                columnSpacing: 12; rowSpacing: 8
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: (duda.modelData.de === "planilla" ? qsTr("En la planilla, «%1» pasó de %2 a %3. ¿Está bien?") : qsTr("«%1» pasa de %2 a %3. ¿Está bien?"))
                          .arg(duda.modelData.nombre).arg(duda.modelData.antes).arg(duda.modelData.ahora)
                    color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
                }
                RowLayout {
                    spacing: 8
                    GlassButton { implicitHeight: 40; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("Sí, cambiarlo"); onClicked: raiz.hacer("duda_si", { id: duda.modelData.id }) }
                    GlassButton { implicitHeight: 40; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("No, dejar %1").arg(duda.modelData.antes); onClicked: raiz.hacer("duda_no", { id: duda.modelData.id }) }
                }
            }
        }
    }
    // --- Lo que no está como en la planilla compartida -------------------------------------------------
    Rectangle {
        id: distinto
        readonly property var p: raiz.planilla || ({})
        readonly property int cambian: p.distintos ? p.distintos.length : 0
        readonly property int sacados: p.sacados ? p.sacados.length : 0
        visible: raiz.planilla !== null && !raiz.prueba && (p.porTomar === true || cambian + sacados > 0 || (p.sinTomar || []).length > 0)
        Layout.fillWidth: true
        implicitHeight: filaPlanilla.implicitHeight + 20
        radius: Theme.redondeo(14)
        color: Theme.panel
        border { width: p.porTomar ? 2 : 1; color: p.porTomar ? Theme.destacado : Theme.glassBorder }
        RowLayout {
            id: filaPlanilla
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
            spacing: 10
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: distinto.p.porTomar ? qsTr("La planilla está conectada, y todavía no cambió nada. Precios que cambian: %1. Productos que agrega: %2.").arg(distinto.cambian).arg(distinto.p.nuevos || 0)
                    : distinto.cambian + distinto.sacados > 0 ? qsTr("Precios de este local distintos de la planilla: %1.").arg(distinto.cambian + distinto.sacados)
                    : qsTr("En la planilla hay renglones sin un precio que se entienda: %1.").arg(distinto.p.sinTomar ? distinto.p.sinTomar.length : 0)
                color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            }
            GlassButton { implicitHeight: 40; letra: 14; active: distinto.p.porTomar === true; text: qsTr("Verlos"); onClicked: hojaDistintos.open() }
        }
    }

    // --- Un aumento por confirmar --------------------------------------------------------------
    Rectangle {
        visible: !!raiz.prueba
        Layout.fillWidth: true; Layout.fillHeight: visible
        radius: Theme.redondeo(16)
        color: Theme.panel
        border { width: 2; color: Theme.destacado }
        ColumnLayout {
            anchors { fill: parent; margins: 18 }
            spacing: 12
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Así quedarían. Todavía no cambió nada.")
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
            }
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                model: raiz.prueba ? raiz.prueba.cambios : []
                delegate: RowLayout {
                    id: cambio
                    required property var modelData
                    width: ListView.view.width - 14; height: 38
                    spacing: 16
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: cambio.modelData.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                    Text { text: cambio.modelData.antes; color: Theme.textDim; font { family: Theme.font; pixelSize: 15; strikeout: true } }
                    Text { Layout.minimumWidth: 90; horizontalAlignment: Text.AlignRight; text: cambio.modelData.ahora; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: !!raiz.prueba && raiz.prueba.sinCambiar.length > 0
                text: raiz.prueba ? qsTr("Quedan igual: %1.").arg(Array.from(raiz.prueba.sinCambiar).map(x => x.nombre).join(", ")) : ""
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
            Text { // los que ya tenían un precio para más adelante: con un cambio para ya lo conservan; uno programado lo reemplaza
                readonly property var prog: raiz.prueba && raiz.prueba.programados ? Array.from(raiz.prueba.programados) : []
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: prog.length > 0
                text: !visible ? "" : (raiz.prueba.pedido.dia ? qsTr("Reemplaza el precio que ya tenían programado: %1.") : qsTr("Conservan el precio que tienen programado: %1."))
                      .arg(prog.map(x => x.nombre + " (" + x.precio + ", " + Qt.formatDateTime(new Date(x.desdeMs), "dd/MM HH:mm") + ")").join(", "))
                color: Theme.text; font { family: Theme.font; pixelSize: 14 }
            }
            RowLayout {
                spacing: 10
                GlassButton { implicitHeight: 44; letra: 15; active: true; text: qsTr("Cambiarlos"); onClicked: raiz.hacer("ajustar_confirmar") }
                GlassButton { implicitHeight: 44; letra: 15; text: qsTr("Dejar los de antes"); onClicked: raiz.hacer("ajustar_cancelar") }
            }
        }
    }

    // --- La tabla ------------------------------------------------------------------------------
    ListView {
        id: tabla
        visible: !raiz.prueba && raiz.filas.length > 0
        Layout.fillWidth: true; Layout.fillHeight: visible
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.filas
        delegate: Item {
            id: fila
            required property var modelData
            readonly property var d: modelData
            width: ListView.view.width - 12
            height: d.lista ? 58 : 54

            RowLayout { // el título de una lista
                visible: fila.d.lista === true
                anchors { fill: parent; topMargin: 12 }
                spacing: 10
                Text { text: fila.d.titulo || ""; color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold } }
                Rectangle {
                    visible: fila.d.guardada === true || fila.d.fuera === true || (fila.d.ahora === true && !!fila.d.horario)
                    implicitWidth: ya.implicitWidth + 16; implicitHeight: 24; radius: Theme.redondeo(7)
                    color: Theme.destacado
                    Text { id: ya; anchors.centerIn: parent; text: fila.d.guardada ? qsTr("Guardada, no se ve") : fila.d.fuera ? qsTr("Fuera de fecha, no se ve") : qsTr("Se ve ahora"); color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 13; weight: Font.Bold } }
                }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: [raiz.horario(fila.d.horario) || qsTr("Todo el día"), fila.d.desdeMs > Date.now() ? qsTr("desde: %1").arg(raiz.cuando(fila.d.desdeMs)) : "", fila.d.hastaMs ? qsTr("hasta: %1").arg(raiz.hasta(fila.d.hastaMs)) : ""].filter(x => x !== "").join(" · "); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                GlassButton { text: qsTr("Agregar"); icon: "+"; onClicked: hojaItem.abrir(null, fila.d.id) }
                GlassButton { text: qsTr("Título y horario"); onClicked: hojaLista.abrir(fila.d) }
            }
            Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: fila.d.lista ? 2 : 1; color: fila.d.lista ? Theme.destacado : Theme.glassBorder }

            RowLayout { // un producto
                visible: !fila.d.lista
                id: producto
                /// En una ventana chica se achican los botones, no el nombre.
                readonly property bool angosta: fila.width < 500
                anchors { fill: parent; leftMargin: 2 }
                spacing: angosta ? 6 : 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight; wrapMode: Text.WordWrap; maximumLineCount: fila.d.detalle || fila.d.proximo ? 1 : 2
                        text: (fila.d.destacado ? "★ " : "") + (fila.d.nombre || "")
                        color: Theme.text; opacity: fila.d.agotado ? 0.6 : 1
                        font { family: Theme.font; pixelSize: 16; strikeout: fila.d.agotado === true }
                    }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight; visible: text !== ""
                        text: fila.d.proximo ? qsTr("Pasa a %1: %2").arg(fila.d.proximo.precio).arg(raiz.cuando(fila.d.proximo.desdeMs)) : fila.d.detalle || ""
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                }
                Text { visible: !!fila.d.precioAntes; text: fila.d.precioAntes || ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14; strikeout: true } }
                TextField {
                    id: precio
                    Layout.preferredWidth: producto.angosta ? 94 : 126
                    implicitHeight: 40
                    horizontalAlignment: Text.AlignRight
                    rightPadding: 12
                    text: fila.d.precio || ""
                    placeholderText: qsTr("Sin precio")
                    color: Theme.text; placeholderTextColor: Theme.live
                    font { family: Theme.font; pixelSize: 17; weight: Font.Bold }
                    Accessible.name: qsTr("Precio de %1").arg(fila.d.nombre || "")
                    background: Rectangle { radius: Theme.redondeo(10); color: precio.activeFocus ? Theme.bg : Theme.panel; border { width: precio.activeFocus ? 2 : 1; color: precio.activeFocus ? Theme.text : Theme.glassBorder } }
                    // Enter o salir del campo lo cambia; Escape lo deja como estaba.
                    onActiveFocusChanged: {
                        raiz.escribiendo = activeFocus
                        if (activeFocus) selectAll()
                    }
                    Keys.onEscapePressed: { text = fila.d.precio; focus = false }
                    onAccepted: focus = false
                    onEditingFinished: if (text.trim() !== "" && text.trim() !== fila.d.precio) { raiz.cambiarPrecio(fila.d, { precio: text.trim() }); text = Qt.binding(() => fila.d.precio || "") }
                }
                GlassButton {
                    Layout.preferredWidth: producto.angosta ? 92 : 118
                    text: fila.d.agotado ? qsTr("Ya hay") : qsTr("Se terminó")
                    active: fila.d.agotado === true
                    onClicked: raiz.hacer("agotado", { id: fila.d.id, agotado: !fila.d.agotado })
                    ToolTip.visible: hovered && !fila.d.agotado; ToolTip.delay: 500
                    ToolTip.text: qsTr("Figura agotado por hoy. Cuando empieza el día siguiente vuelve solo.")
                }
                GlassButton { text: "⋯"; Accessible.name: qsTr("Más cambios"); onClicked: masCambios.popup() }
                Menu {
                    id: masCambios
                    MenuItem { text: qsTr("Cambiar todo…"); onTriggered: hojaItem.abrir(fila.d, "") }
                    MenuItem { text: qsTr("Otro precio desde…"); onTriggered: hojaDespues.abrir(fila.d) }
                    MenuItem { text: qsTr("Quitar el precio programado"); visible: !!fila.d.proximo; height: visible ? implicitHeight : 0; onTriggered: raiz.hacer("precio_cancelar", { id: fila.d.id }) }
                    MenuItem { text: fila.d.destacado ? qsTr("Dejar de destacar") : qsTr("Destacar"); onTriggered: raiz.hacer("item", { id: fila.d.id, destacado: !fila.d.destacado }) }
                    MenuItem { text: qsTr("Subir un lugar"); enabled: fila.d.lugar > 0; onTriggered: raiz.hacer("mover", { id: fila.d.id, lugar: fila.d.lugar - 1 }) }
                    MenuItem { text: qsTr("Bajar un lugar"); onTriggered: raiz.hacer("mover", { id: fila.d.id, lugar: fila.d.lugar + 1 }) }
                    MenuItem { text: qsTr("Quitar"); onTriggered: raiz.hacer("quitar", { id: fila.d.id }) }
                }
            }
        }
    }
    Vacio {
        visible: raiz.filas.length === 0 && !raiz.prueba && busca.text !== ""
        texto: qsTr("Ningún producto se llama así.")
    }
    Vacio {
        visible: raiz.filas.length === 0 && busca.text === ""
        texto: qsTr("Todavía no hay precios. Copiá la lista como la tengas, de una planilla o de un mensaje, y pegala acá: un producto por renglón, con su precio.")
        accion: qsTr("Pegar una lista")
        onPedido: hojaPegar.open()
    }
    Item { Layout.fillHeight: true; visible: raiz.filas.length === 0 && !raiz.prueba }

    // --- Las hojas -------------------------------------------------------------------------------
    HojaCartelera {
        id: hojaPegar
        titulo: qsTr("Pegar una lista")
        aceptar: qsTr("Cargarla")
        hace: () => { const e = raiz.hacer("importar", { texto: pegado.text }); if (e === "") pegado.clear(); return e }
        onOpened: pegado.forceActiveFocus()
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Un producto por renglón, con el precio al final. El título de una lista va en su renglón, con dos puntos al final. Si la pegás otra vez, cambia los precios y no repite nada.") }
        ScrollView {
            Layout.fillWidth: true; Layout.preferredHeight: 260
            TextArea {
                id: pegado
                placeholderText: qsTr("Desayuno:\nCafé con leche $ 3.200\nMedialuna $ 900")
                color: Theme.text; placeholderTextColor: Theme.textDim
                font { family: Theme.font; pixelSize: 15 }
                background: Rectangle { radius: Theme.redondeo(10); color: Theme.panel; border.color: Theme.glassBorder }
            }
        }
    }
    HojaCartelera {
        id: hojaLista
        property var lista: null
        function abrir(l) {
            lista = l
            tituloLista.text = l ? l.titulo : ""
            const h = l ? l.horario : null
            desdeLista.text = h ? h.desde : ""; hastaLista.text = h ? h.hasta : ""
            diasLista.elegidos = h ? Array.from(h.dias) : []
            guardada.checked = l ? l.guardada === true : false
            // Un «hasta» a las 0 es el día anterior entero: así se escribió.
            const f = ms => ms ? raiz.dia(new Date(ms)) : ""
            desdeFecha.text = f(l && l.desdeMs); hastaFecha.text = f(l && l.hastaMs ? l.hastaMs - 1 : 0)
            open(); tituloLista.enfocar()
        }
        titulo: lista ? qsTr("Título y horario") : qsTr("Lista nueva")
        hace: () => raiz.hacer("lista", Object.assign(lista ? { id: lista.id } : {}, { titulo: tituloLista.text, guardada: guardada.checked,
            desdeDia: desdeFecha.text.trim(), desdeHora: "", hastaDia: hastaFecha.text.trim(), hastaHora: "",
            horario: desdeLista.text || hastaLista.text || diasLista.elegidos.length ? { dias: diasLista.elegidos, desde: desdeLista.text.trim(), hasta: hastaLista.text.trim() } : null }))
        CampoCartelera { id: tituloLista; nombre: qsTr("Título"); placeholderText: qsTr("Desayuno"); onAceptado: hojaLista.probar() }
        RowLayout {
            spacing: 12
            CampoCartelera { id: desdeLista; nombre: qsTr("Desde"); placeholderText: "08:00" }
            CampoCartelera { id: hastaLista; nombre: qsTr("Hasta"); placeholderText: "12:00" }
        }
        ElegirDias { id: diasLista }
        RowLayout {
            spacing: 12
            CampoCartelera { id: desdeFecha; nombre: qsTr("Desde el día"); placeholderText: qsTr("Siempre") }
            CampoCartelera { id: hastaFecha; nombre: qsTr("Hasta el día"); placeholderText: qsTr("Siempre") }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Aparece y se va sola a esa hora en cada tele. Sin horas, se ve todo el día. La carta del cliente las muestra todas.") }
        CheckBox { id: guardada; text: qsTr("Guardarla sin mostrarla, para terminar de armarla"); font { family: Theme.font; pixelSize: 15 } }
        // Las teles que muestran solo esta lista quedan sin ninguna (no pasan a mostrar todas): se dice antes de quitarla.
        Text {
            readonly property var solas: hojaLista.lista && raiz.v ? Array.from(raiz.v.pantallas).filter(p => p.muestra === "listas" && p.listas.length === 1 && p.listas[0] === hojaLista.lista.id).map(p => p.nombre) : []
            visible: solas.length > 0
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.live; font { family: Theme.font; pixelSize: 14 }
            text: visible ? qsTr("Si la quitás, estas teles se quedan sin nada que mostrar: %1.").arg(solas.join(", ")) : ""
        }
        GlassButton { visible: hojaLista.lista !== null; text: qsTr("Quitar esta lista y sus productos"); onClicked: { raiz.hacer("quitar", { id: hojaLista.lista.id }); hojaLista.close() } }
    }
    HojaCartelera {
        id: hojaItem
        property var item: null
        property string enLista: ""
        function abrir(i, l) {
            item = i; enLista = l
            nombreItem.text = i ? i.nombre : ""; detalleItem.text = i ? i.detalle : ""
            precioItem.text = i ? i.precio : ""; antesItem.text = i ? i.precioAntes : ""
            open(); nombreItem.enfocar()
        }
        titulo: item ? item.nombre : qsTr("Producto nuevo")
        hace: () => {
            const a = Object.assign(item ? { id: item.id } : { lista: enLista }, { nombre: nombreItem.text, detalle: detalleItem.text, precioAntes: antesItem.text })
            if (!item || precioItem.text !== item.precio) a.precio = precioItem.text // sin tocarlo, un precio programado sigue en pie
            return raiz.hacer("item", a)
        }
        CampoCartelera { id: nombreItem; nombre: qsTr("Nombre"); onAceptado: precioItem.enfocar() }
        CampoCartelera { id: precioItem; nombre: qsTr("Precio"); placeholderText: "$ 3.200"; onAceptado: hojaItem.probar() }
        CampoCartelera { id: detalleItem; nombre: qsTr("Detalle"); placeholderText: qsTr("Con dos medialunas") }
        CampoCartelera { id: antesItem; nombre: qsTr("Precio de antes, tachado"); ayuda: qsTr("Solo para una promoción. Vacío, no se ve.") }
    }
    HojaCartelera {
        id: hojaDespues
        property var item: null
        function abrir(i) {
            item = i
            const m = new Date(); m.setDate(m.getDate() + 1)
            diaDespues.text = Qt.locale().dateFormat(Locale.ShortFormat).startsWith("M") ? (m.getMonth() + 1) + "/" + m.getDate() : m.getDate() + "/" + (m.getMonth() + 1); horaDespues.text = "08:00"; precioDespues.text = ""
            open(); precioDespues.enfocar()
        }
        titulo: item ? qsTr("Otro precio para %1").arg(item.nombre) : ""
        aceptar: qsTr("Programarlo")
        hace: () => raiz.cambiarPrecio(item, { precio: precioDespues.text, dia: diaDespues.text.trim(), hora: horaDespues.text.trim() })
        CampoCartelera { id: precioDespues; nombre: qsTr("Precio nuevo"); placeholderText: hojaDespues.item ? hojaDespues.item.precio : "" }
        RowLayout {
            spacing: 12
            CampoCartelera { id: diaDespues; nombre: qsTr("Desde el día") }
            CampoCartelera { id: horaDespues; nombre: qsTr("A las") }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Cada tele lo cambia sola a esa hora, aunque esta computadora esté apagada. Hasta entonces, el cliente no lo ve.") }
    }
    HojaCartelera {
        id: ajuste
        titulo: qsTr("Cambiar todos los precios")
        aceptar: qsTr("Ver cómo quedan")
        onOpened: porciento.enfocar()
        hace: () => {
            const n = Number(porciento.text.replace(",", ".").replace(/[%$\s]/g, "")) * (rebaja.checked ? -1 : 1)
            const a = Object.assign({ probar: true }, enPlata.checked ? { monto: n } : { porcentaje: n })
            if (desdeAjuste.text.trim() !== "") { a.dia = desdeAjuste.text.trim(); a.hora = horaAjuste.text.trim() }
            if (redondeo.currentValue !== "") a.redondeo = Number(redondeo.currentValue)
            if (cual.currentIndex > 0) a.listas = [raiz.listas[cual.currentIndex - 1].id]
            return raiz.hacer("ajustar", a)
        }
        CampoCartelera { id: porciento; nombre: enPlata.checked ? qsTr("¿Cuánto a cada uno?") : qsTr("¿Cuánto por ciento?"); text: "5"; onAceptado: ajuste.probar() }
        CheckBox { id: enPlata; text: qsTr("La misma suma a todos, no un porcentaje"); font { family: Theme.font; pixelSize: 15 } }
        CheckBox { id: rebaja; text: qsTr("Es una rebaja"); font { family: Theme.font; pixelSize: 15 } }
        RowLayout {
            spacing: 12
            ColumnLayout {
                Text { text: qsTr("Redondear a"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                ComboBox { id: redondeo; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 15; textRole: "t"; valueRole: "v"; currentIndex: 0
                           model: [{ t: qsTr("Como están ahora"), v: "" }, { t: qsTr("Sin redondear"), v: 0 }, { t: Number(0.5).toLocaleString(Qt.locale(), "f", 2), v: 0.5 }, { t: "1", v: 1 }, { t: "10", v: 10 }, { t: "50", v: 50 }, { t: "100", v: 100 }] }
            }
            ColumnLayout {
                Text { text: qsTr("En"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                ComboBox { id: cual; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 15; model: [qsTr("Todas las listas")].concat(raiz.listas.map(l => l.titulo)) }
            }
        }
        RowLayout {
            spacing: 12
            CampoCartelera { id: desdeAjuste; nombre: qsTr("Desde el día"); placeholderText: qsTr("Ahora") }
            CampoCartelera { id: horaAjuste; nombre: qsTr("A las"); placeholderText: "08:00" }
        }
    }
    HojaCartelera {
        id: hojaDistintos
        readonly property var p: raiz.planilla || ({})
        titulo: p.porTomar ? qsTr("Lo que cambia la planilla") : qsTr("Distinto de la planilla")
        aceptar: qsTr("Tomar todo de la planilla")
        hace: () => raiz.hacer("planilla_tomar")
        component Parrafo: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
        Parrafo { text: qsTr("A la izquierda, como está en este local; a la derecha, en la planilla. Si lo cambiaste acá a propósito, dejalo así.") }
        Repeater {
            model: hojaDistintos.p.distintos || []
            delegate: RowLayout {
                id: uno
                required property var modelData
                Layout.fillWidth: true
                spacing: 14
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: uno.modelData.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                Text { text: uno.modelData.aca || qsTr("Sin precio"); color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
                Text { Layout.minimumWidth: 90; horizontalAlignment: Text.AlignRight; text: uno.modelData.planilla; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
            }
        }
        Parrafo { text: hojaDistintos.p.nuevos > 0 ? qsTr("Productos que están en la planilla y acá no: %1.").arg(hojaDistintos.p.nuevos) : "" }
        // Más de tres que se van de la carta de una vez suele ser una fórmula rota o la hoja equivocada: «Tomar todo» no
        // los saca; se sacan aparte, después de leer los nombres.
        readonly property int sacados: p.sacados ? p.sacados.length : 0
        Parrafo { text: hojaDistintos.sacados === 0 ? "" : hojaDistintos.sacados <= 3 ? qsTr("Se sacaron de la planilla y acá siguen: %1. «Tomar todo» los saca de la carta.").arg(Array.from(hojaDistintos.p.sacados).join(", "))
                        : qsTr("Se sacaron de la planilla y acá siguen: %1. Son muchos para sacarlos de una vez: «Tomar todo» cambia los precios y los deja. Si de verdad ya no van, sacalos acá abajo.").arg(Array.from(hojaDistintos.p.sacados).join(", ")) }
        GlassButton { visible: hojaDistintos.sacados > 3; implicitHeight: 40; letra: 14; text: qsTr("Sacar estos %1 de la carta").arg(hojaDistintos.sacados); onClicked: { raiz.hacer("planilla_tomar", { sacar: true }); hojaDistintos.close() } }
        Parrafo { text: hojaDistintos.p.sinTomar && hojaDistintos.p.sinTomar.length ? qsTr("Sin un precio que se entienda (vacío, «Consultar», una cuenta rota, una hora o un cero): quedan acá como están. %1.").arg(Array.from(hojaDistintos.p.sinTomar).join(", ")) : "" }
        Parrafo { text: hojaDistintos.p.dudosos && hojaDistintos.p.dudosos.length ? qsTr("Están más de una vez en la planilla; se tomó el de más abajo: %1.").arg(Array.from(hojaDistintos.p.dudosos).map(x => x.producto).join(", ")) : "" }
    }
}
