// Las letras y las lecturas de la celebración, por estrofa: qué se ve, qué sigue y el silencio.
// Tocar una estrofa la muestra, también una que ya pasó; tocar un título solo lo abre. Los datos y las
// reglas son de oficio/Cancionero (Studio.oficio); se cargan en controls/PanelCancionero.qml.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    property bool tira: false
    readonly property var oficio: Studio.oficio || null
    readonly property var vista: oficio && oficio.vista ? oficio.vista.privado || ({}) : ({})
    readonly property var orden: vista.orden || []
    readonly property var actual: vista.actual || null
    readonly property int lugar: actual ? orden.findIndex(x => x.id === actual.item) : -1
    readonly property var viene: vista.viene || ({ que: "fin" })
    readonly property bool quieto: vista.silencio === true
    /// Lo que está abierto en la lista: lo que se ve, o lo que la persona tocó.
    property string abierto: ""
    readonly property string enCurso: lugar >= 0 ? orden[lugar].id : ""
    onEnCursoChanged: { abierto = enCurso; if (lugar >= 0) lista.positionViewAtIndex(lugar, ListView.Beginning) }
    /// La estrofa que se ve queda arriba de la lista, con la que viene abajo. Si la persona está mirando
    /// otro canto, la lista se queda donde está.
    readonly property string parteEnCurso: actual ? actual.parte || "" : ""
    onParteEnCursoChanged: Qt.callLater(seguir)
    /// La lista cambia de alto al abrir la pantalla: hay que buscarla de nuevo.
    /// También puede llegar cuando la pantalla ya se está cerrando: ahí `seguir` ya no existe.
    function ubicar() { if (lugar >= 0 && abierto === enCurso) { lista.positionViewAtIndex(lugar, ListView.Beginning); if (typeof seguir === "function") Qt.callLater(seguir) } }
    function seguir() {
        if (lugar < 0 || abierto !== enCurso || lista.moving) return
        const fila = lista.itemAtIndex(lugar), y = fila ? fila.altura(parteEnCurso) : -1
        if (y < 0) return
        const tope = lista.originY + lista.contentHeight - lista.height
        lista.contentY = Math.max(lista.originY, Math.min(tope, fila.y + y - 4))
    }

    // --- Si en las casas no se ve la letra, se dice acá -----------------------------------------------
    /// La escena que se ve lleva el gráfico de la letra.
    property bool conLetra: true
    function mirarEscena() { conLetra = Array.from(Studio.rotulador.fuentes || []).some(f => f.grafico === "letra" && f.escenaAlAire) }
    Connections { target: Studio.rotulador; function onCambio() { raiz.mirarEscena() } }
    Connections { target: Studio; function onCurrentSceneChanged() { raiz.mirarEscena() } }
    readonly property string falta: orden.length === 0 || vista.tapado === true ? ""
        : !!vista.sala && vista.sala.transmision === false ? "apagada" : vista.enCasa === "si" && !conLetra ? "escena" : ""

    // --- Un canto que no estaba previsto ---------------------------------------------------------------
    function sinTildes(s) { return String(s || "").toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "") }
    readonly property string buscado: sinTildes(buscar.text).trim()
    readonly property var hallados: buscado.length < 2 ? [] : Array.from(vista.biblioteca || [])
        .map(c => ({ c: c, n: sinTildes(c.titulo).indexOf(buscado), en: sinTildes(c.letra + " " + c.autor).includes(buscado) }))
        .filter(x => x.n >= 0 || x.en).sort((a, b) => (a.n < 0 ? 999 : a.n) - (b.n < 0 ? 999 : b.n)).slice(0, 6).map(x => x.c)
    /// Queda listo para el botón grande: el motor sabe si va antes de lo que sigue (la pantalla limpia entre
    /// dos cantos) o después de lo que se está cantando.
    function sumar(c) {
        hacer("agregar", { canto: c.id, aContinuacion: true })
        if (error === "") buscar.clear()
    }

    /// Por qué no se pudo lo último que se pidió; se borra con lo próximo que salga bien.
    property string error: ""
    function hacer(accion, datos) { if (oficio) error = oficio.hacer(accion, datos || {}) || "" }
    /// El nombre de una parte: «Estrofa 2», «Estribillo».
    function nombreDe(p) {
        return p.clase === "estribillo" ? qsTr("Estribillo") : p.clase === "puente" ? qsTr("Puente") : p.clase === "precoro" ? qsTr("Pre-estribillo")
             : p.clase === "estrofa" ? qsTr("Estrofa %1").arg(p.numero || p.estrofa) : ""
    }

    dato: orden.length > 0 && lugar >= 0 ? qsTr("%1 de %2").arg(lugar + 1).arg(orden.length) : ""

    // --- Los avisos del programa no suenan en un silencio ---------------------------------
    // El volumen de antes queda guardado: si el programa se cierra en el medio, vuelve solo.
    readonly property var sonido: Studio.alarmas ? Studio.alarmas.sonido : null
    function acallar() {
        if (!sonido) return
        const antes = Number(Studio.uiValor("equipo.iglesias.volumenAvisos", 0))
        const ahora = Number(sonido.ajustes.volumen)
        if (quieto && ahora > 0) {
            Studio.uiGuardar("equipo.iglesias.volumenAvisos", ahora)
            sonido.ponerAjustesUi({ volumen: 0 })
        } else if (!quieto && antes > 0) {
            sonido.ponerAjustesUi({ volumen: antes })
            Studio.uiGuardar("equipo.iglesias.volumenAvisos", 0)
        }
    }
    onQuietoChanged: acallar()
    Component.onCompleted: { acallar(); abierto = enCurso; mirarEscena() }

    Vacio {
        visible: raiz.orden.length === 0
        texto: qsTr("Todavía no hay cantos ni lecturas para hoy.")
        accion: qsTr("Cargar los cantos")
        onPedido: ApplicationWindow.window.irA("2") // el paso «Música»
    }

    Rectangle {
        visible: raiz.falta !== ""
        Layout.fillWidth: true
        implicitHeight: aviso.implicitHeight + 20; radius: Theme.redondeo(12)
        color: Theme.tenida(Theme.amber, 0.16)
        border { width: 1; color: Theme.amber }
        RowLayout {
            id: aviso
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
            spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: raiz.falta === "apagada" ? qsTr("La letra está apagada para la transmisión") : qsTr("Esta escena no muestra la letra")
                color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                Accessible.role: Accessible.AlertMessage; Accessible.name: text
            }
            GlassButton {
                text: raiz.falta === "apagada" ? qsTr("Prenderla") : qsTr("Sumarla")
                aire: 20
                onClicked: {
                    if (raiz.falta === "apagada") raiz.hacer("sala", { transmision: true, sinDeshacer: true })
                    else Studio.escenas.crearConGrafico(Studio.currentScene, "letra")
                }
            }
        }
    }

    // --- Lo que hace falta sin buscarlo ---------------------------------------------------------
    GridLayout {
        visible: raiz.orden.length > 0
        enabled: !raiz.quieto
        opacity: enabled ? 1 : 0.4
        Layout.fillWidth: true
        columns: 2; columnSpacing: 8; rowSpacing: 8
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 40; letra: 14; aire: 12
            text: qsTr("Repetir estrofa"); enabled: raiz.lugar >= 0 && !!raiz.actual.parte
            onClicked: raiz.hacer("repetir")
        }
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 40; letra: 14; aire: 12
            text: qsTr("Estribillo"); enabled: raiz.lugar >= 0 && raiz.orden[raiz.lugar].partes.some(p => p.clase === "estribillo")
            onClicked: raiz.hacer("estribillo")
        }
        GlassButton {
            Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 40; letra: 14; aire: 12
            text: qsTr("Quitar la letra"); enabled: raiz.vista.visible === true
            onClicked: raiz.hacer("quitarLetra")
        }
        BotonDeshacer { Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 40; letra: 14; aire: 12; letras: 12 }
    }

    TextField {
        id: buscar
        visible: raiz.orden.length > 0
        enabled: !raiz.quieto
        Layout.fillWidth: true
        font { family: Theme.font; pixelSize: 14 }
        placeholderText: qsTr("Buscar un canto guardado")
        Accessible.name: placeholderText
        Keys.onReturnPressed: if (raiz.hallados.length > 0) raiz.sumar(raiz.hallados[0])
        Keys.onEscapePressed: { clear(); focus = false }
    }
    ColumnLayout {
        visible: raiz.buscado.length > 1
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: raiz.hallados
            delegate: RowLayout {
                id: hallado
                required property var modelData
                Layout.fillWidth: true; Layout.leftMargin: 12
                spacing: 8
                Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: hallado.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                GlassButton { text: qsTr("Que siga este"); aire: 20; onClicked: raiz.sumar(hallado.modelData) }
            }
        }
        Text { visible: raiz.hallados.length === 0; Layout.leftMargin: 12; text: qsTr("Ningún canto guardado dice eso."); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    }

    // --- El orden de hoy ------------------------------------------------------------------------
    ListView {
        id: lista
        visible: count > 0
        enabled: !raiz.quieto
        opacity: enabled ? 1 : 0.4
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: 80
        clip: true
        spacing: 4
        onHeightChanged: Qt.callLater(raiz.ubicar)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        // La cantidad y no la lista: al pasar de estrofa no se rearma nada y no salta donde se está leyendo.
        model: raiz.orden.length
        delegate: Column {
            id: fila
            required property int index
            readonly property var item: raiz.orden[index] || ({ partes: [] })
            readonly property bool ahora: index === raiz.lugar
            readonly property bool abierta: raiz.abierto === item.id
            /// Dónde empieza una parte, adentro de su canto; -1 si no está a la vista.
            function altura(id) {
                const i = Array.from(item.partes).findIndex(p => p.id === id), p = i >= 0 ? partes.itemAt(i) : null
                return p ? p.y : -1
            }
            onAbiertaChanged: if (abierta && ahora) Qt.callLater(raiz.seguir)
            width: lista.width
            spacing: 4
            Rectangle {
                width: parent.width; height: Math.max(48, titulo.implicitHeight + 16); radius: Theme.redondeo(12)
                color: fila.ahora ? Theme.velo(0.12) : ratonTitulo.containsMouse ? Theme.velo(0.08) : "transparent"
                activeFocusOnTab: true
                border { width: activeFocus ? 2 : 0; color: Theme.text }
                Accessible.role: Accessible.Button
                Accessible.name: fila.item.titulo || ""
                Accessible.onPressAction: abrir()
                Keys.onReturnPressed: abrir()
                function abrir() { raiz.abierto = fila.abierta ? "" : fila.item.id }
                Column {
                    id: titulo
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
                    Text {
                        width: parent.width; elide: Text.ElideRight
                        text: (fila.index + 1) + ". " + (fila.item.titulo || "")
                        color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                    }
                    Text {
                        width: parent.width; elide: Text.ElideRight
                        visible: text !== ""
                        text: fila.item.tipo === "canto" && fila.item.partes.length === 0 ? qsTr("Sin letra cargada")
                              : [fila.item.cita, fila.item.quien, fila.item.quieto ? qsTr("en silencio") : "",
                                fila.item.noSale ? qsTr("no se transmite") : "", fila.item.soloSala ? qsTr("letra solo en la sala") : "",
                                fila.item.deAntes ? qsTr("de la vez anterior") : ""].filter(x => !!x).join(" · ")
                        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
                    }
                }
                MouseArea { id: ratonTitulo; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parent.abrir() }
            }
            // Un momento o una lectura sin texto también se empiezan de acá.
            GlassButton {
                visible: fila.abierta && fila.item.partes.length === 0 && !fila.ahora
                x: 12
                text: fila.item.quieto ? qsTr("Empezar el silencio") : fila.item.tipo === "lectura" ? qsTr("Mostrar quién lee") : qsTr("Ir a este momento")
                onClicked: raiz.hacer("mostrar", { item: fila.item.id })
            }
            Repeater {
                id: partes
                model: fila.abierta ? fila.item.partes.length : 0
                delegate: Rectangle {
                    id: parte
                    required property int index
                    readonly property var p: fila.item.partes[index] || ({ texto: "" })
                    readonly property bool seVe: fila.ahora && raiz.actual.parte === p.id
                    readonly property color letra: seVe && raiz.vista.visible ? Theme.sobre(Theme.destacado) : Theme.text
                    // «Estrofa 2» se escribe una vez aunque la estrofa se reparta en varias pantallas.
                    readonly property bool empieza: index === 0 || fila.item.partes[index - 1].estrofa !== p.estrofa || fila.item.partes[index - 1].clase !== p.clase
                    function mostrar() { raiz.hacer("mostrar", { item: fila.item.id, parte: p.id }) }
                    x: 8
                    width: fila.width - 8
                    height: cuerpo.implicitHeight + 16
                    radius: Theme.redondeo(10)
                    color: seVe && raiz.vista.visible ? Theme.destacado : raton.containsMouse ? Theme.velo(0.10) : Theme.velo(0.04)
                    border { width: activeFocus || (seVe && !raiz.vista.visible) ? 2 : 0; color: activeFocus ? Theme.text : Theme.destacado }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: raiz.nombreDe(p) + " " + p.texto
                    Accessible.onPressAction: mostrar()
                    Keys.onReturnPressed: mostrar()
                    Column {
                        id: cuerpo
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8; leftMargin: 12 }
                        Text {
                            visible: parte.empieza && text !== ""
                            text: raiz.nombreDe(parte.p)
                            color: parte.letra; opacity: 0.8; font { family: Theme.font; pixelSize: 12; weight: Font.Bold }
                        }
                        Text {
                            width: parent.width; wrapMode: Text.WordWrap
                            text: parte.p.texto; textFormat: Text.PlainText
                            color: parte.letra; font { family: Theme.font; pixelSize: 14 }
                        }
                    }
                    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: parte.mostrar() }
                }
            }
        }
    }

    Item { visible: raiz.orden.length === 0; Layout.fillHeight: true }
    // --- Lo que hay que saber ahora, y el silencio ------------------------------------------------
    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        visible: text !== ""
        text: raiz.error || (raiz.oficio ? raiz.oficio.aviso || "" : "")
        color: Theme.amber; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
        Accessible.role: Accessible.AlertMessage; Accessible.name: text
    }
    // Un ensayo que quedó prendido no cuenta para el informe: que se vea antes de empezar.
    Text {
        visible: raiz.vista.ensayo === true
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Es un ensayo: lo que se muestra no cuenta para «Lo que se cantó». Se apaga en «Música».")
        color: Theme.amber; font { family: Theme.font; pixelSize: 13 }
    }
    // El primer renglón de lo que viene, para decidir antes de tocar el botón grande.
    Text {
        visible: raiz.orden.length > 0 && !raiz.quieto && !!raiz.viene.texto && raiz.height > 640
        Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
        text: qsTr("Viene: %1").arg(raiz.viene.texto || "")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    Rectangle {
        id: silencio
        visible: !!raiz.oficio
        Layout.fillWidth: true
        implicitHeight: textos.implicitHeight + 24; radius: Theme.redondeo(16)
        color: raiz.quieto ? Theme.text : "transparent"
        border { width: 2; color: Theme.text }
        activeFocusOnTab: true
        readonly property color letra: raiz.quieto ? Theme.bg : Theme.text
        function cambiar() { raiz.hacer("silencio", { si: !raiz.quieto }) }
        Accessible.role: Accessible.Button
        Accessible.name: titSilencio.text
        Accessible.onPressAction: cambiar()
        Keys.onReturnPressed: cambiar()
        Column {
            id: textos
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 16; rightMargin: 16 }
            spacing: 2
            Text {
                id: titSilencio
                width: parent.width; wrapMode: Text.WordWrap
                text: raiz.quieto ? qsTr("En silencio. Tocá para terminarlo") : qsTr("Silencio")
                color: silencio.letra; font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap
                text: raiz.quieto ? (raiz.vista.tapado ? qsTr("La pantalla quedó limpia y los avisos de este programa no suenan.") : qsTr("La pantalla quedó limpia y los avisos de este programa no suenan. La cámara y el micrófono siguen saliendo.")) + " " + qsTr("Cuidá tu celular y poné la computadora en «No molestar».")
                                  : qsTr("Saca las letras y calla los avisos del programa")
                color: silencio.letra; opacity: 0.85; font { family: Theme.font; pixelSize: 13 }
            }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: silencio.cambiar() }
    }
}
