// Elegir el vivo de una cuenta como destino de una salida (página Salidas): la
// plataforma, la cuenta (las de Studio.cuentas.vivos.cuentasPor) y un vivo de esa cuenta
// (los que trae cargarVivos: programados o activos) o uno nuevo (título, quién lo ve,
// día y hora). En Twitch el vivo es el canal. Si otra salida ya manda a ese vivo, el modelo no
// lo asigna y lo dice (`asignado` con el error); si sale bien, se cierra.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Popup {
    id: dlg
    /// La salida a la que se asigna (id).
    property string salida: ""
    property string plataforma: "youtube"
    property string cuenta: "principal"
    /// El vivo elegido de la lista (id y título).
    property string vivo: ""
    property string vivoTitulo: ""
    property string vivoPrivacidad: ""
    property bool nuevo: false
    /// Lo que se ofrece: las que trae esta versión, o las que deja el oficio.
    property var plataformas: ["youtube", "twitch", "facebook"].filter(p => Studio.modulos.prendidos[p] === true)
    /// Lo del oficio (DialogoTransmitir): {privacidad, avisoPublico, titulo}.
    property var datos: ({})
    readonly property bool esFacebook: plataforma === "facebook"
    readonly property var privacidades: esFacebook
        ? [{ value: "public", label: qsTr("Público: se publica al empezar") }, { value: "private", label: qsTr("En prueba: no lo ve el público") }]
        : [{ value: "unlisted", label: qsTr("No listado: solo con el enlace") }, { value: "public", label: qsTr("Público: lo ve cualquiera") },
           { value: "private", label: qsTr("Privado: con el enlace no se entra") }]
    readonly property var vivos: Studio.cuentas.vivos
    readonly property var de: Studio.cuentas.vivos.vivosDe
    readonly property bool aparte: dlg.de.aparte !== false

    /// El inicio en ISO 8601, o vacío para ahora (Facebook no programa).
    function inicioIso() {
        if (dia.currentIndex < 1 || dlg.esFacebook) return ""
        const f = new Date(), h = hora.text.split(":")
        f.setDate(f.getDate() + dia.currentIndex - 1)
        f.setHours(Number(h[0]), Number(h[1]), 0, 0)
        return f.toISOString()
    }
    /// Hace lo pedido; si el oficio lo pide, antes pregunta si de verdad va público.
    function conCuidado(privacidad, hacer) {
        if (privacidad !== "public" || !dlg.datos.avisoPublico) { hacer(); return }
        ApplicationWindow.window.confirm({ title: qsTr("¿Lo va a poder ver cualquiera?"), text: dlg.datos.avisoPublico,
                                           accept: qsTr("Sí, público"), reject: qsTr("Cancelar"), action: hacer })
    }
    function cargar() {
        dlg.vivo = ""; dlg.vivoTitulo = ""; dlg.vivoPrivacidad = ""
        privacidad.currentIndex = Math.max(0, dlg.privacidades.findIndex(p => p.value === (dlg.datos.privacidad || "unlisted")))
        dlg.vivos.cargarVivos(dlg.plataforma, dlg.cuenta)
    }
    onOpened: {
        dlg.nuevo = false; error.text = ""
        platCombo.currentIndex = Math.max(0, dlg.plataformas.indexOf(dlg.plataforma))
        dlg.plataforma = dlg.plataformas[platCombo.currentIndex] || "youtube"
        cuentaCombo.currentIndex = 0; dlg.cuenta = "principal"
        titulo.text = dlg.datos.titulo || ""
        dia.currentIndex = 0
        cargar()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    padding: 16
    width: 560
    background: Rectangle { color: Theme.panel; radius: Theme.radiusSmall; border.color: Theme.glassBorder }

    Connections {
        target: dlg.vivos
        function onAsignado(e) {
            if (!dlg.opened) return
            error.text = e
            if (e === "") dlg.close()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        Text { text: qsTr("Vivo de una cuenta"); color: Theme.text; font { pixelSize: 15; weight: Font.DemiBold } }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ComboBox {
                id: platCombo
                Layout.preferredWidth: 150
                model: [{ value: "youtube", label: "YouTube" }, { value: "twitch", label: "Twitch" }, { value: "facebook", label: "Facebook" }]
                       .filter(p => dlg.plataformas.includes(p.value))
                textRole: "label"
                valueRole: "value"
                onActivated: { dlg.plataforma = currentValue; dlg.cuenta = "principal"; cuentaCombo.currentIndex = 0; dlg.cargar() }
            }
            ComboBox {
                id: cuentaCombo
                Layout.fillWidth: true
                model: Studio.cuentas.vivos.cuentasPor[dlg.plataforma]
                textRole: "nombre"
                valueRole: "cuenta"
                onActivated: { dlg.cuenta = currentValue; dlg.cargar() }
            }
        }
        // La cuenta elegida, si no está lista: qué le falta y el botón que lo resuelve.
        Repeater {
            model: Studio.cuentas.vivos.cuentasPor[dlg.plataforma]
            delegate: RowLayout {
                id: cta
                required property string cuenta
                required property string estado
                required property string estadoTexto
                visible: cta.cuenta === dlg.cuenta && cta.estado !== "conectada"
                Layout.fillWidth: true
                onEstadoChanged: if (cta.estado === "conectada" && cta.cuenta === dlg.cuenta && dlg.opened) dlg.cargar()
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: cta.estadoTexto; color: Theme.amber; font.pixelSize: 13 }
                GlassButton {
                    compact: true; active: true
                    text: cta.estado === "sin_app" ? qsTr("Prepararla por primera vez…") : cta.estado === "conectando" ? qsTr("Cancelar") : qsTr("Conectar")
                    onClicked: {
                        if (cta.estado === "sin_app") { ApplicationWindow.window.sacar("pagina:" + dlg.plataforma); dlg.close() }
                        else if (cta.estado === "conectando") dlg.vivos.cancelarConexion(dlg.plataforma, cta.cuenta)
                        else dlg.vivos.conectarCuenta(dlg.plataforma, cta.cuenta)
                    }
                }
            }
        }
        Text {
            visible: dlg.de.error !== undefined && dlg.de.error !== ""
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: dlg.de.error || ""
            color: Theme.amber; font.pixelSize: 12
        }
        BusyIndicator { visible: dlg.de.cargando === true; running: visible; Layout.alignment: Qt.AlignHCenter }
        // Los vivos de la cuenta (o el canal, en Twitch).
        ListView {
            id: lista
            visible: !dlg.nuevo
            Layout.fillWidth: true
            Layout.preferredHeight: 200
            clip: true
            spacing: 4
            model: dlg.vivos.vivos
            Text {
                anchors.centerIn: parent
                visible: lista.count === 0 && dlg.de.cargando !== true && (dlg.de.error || "") === ""
                text: qsTr("Esta cuenta no tiene vivos programados: creá uno nuevo.")
                color: Theme.textFaint; font.pixelSize: 12
            }
            delegate: Rectangle {
                id: v
                required property string uid
                required property string titulo
                required property string estado
                required property string privacidad
                required property string inicio
                width: ListView.view.width
                height: 40
                radius: 8
                color: dlg.vivo === v.uid && dlg.vivoTitulo === v.titulo ? Theme.velo(0.12) : Theme.velo(0.04)
                RowLayout {
                    anchors { fill: parent; margins: 8 }
                    spacing: 8
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: v.titulo || qsTr("(sin título)"); color: Theme.text; font.pixelSize: 13 }
                    Text { text: v.estado; color: Theme.textDim; font.pixelSize: 11 }
                    Text { text: v.privacidad === "public" ? qsTr("público") : v.privacidad === "unlisted" ? qsTr("no listado") : v.privacidad === "private" ? qsTr("privado") : ""
                           color: Theme.textFaint; font.pixelSize: 11 }
                    Text { text: v.inicio === "" ? "" : new Date(v.inicio).toLocaleString(Qt.locale(), Locale.ShortFormat); color: Theme.textFaint; font.pixelSize: 11 }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { dlg.vivo = v.uid; dlg.vivoTitulo = v.titulo; dlg.vivoPrivacidad = v.privacidad } }
            }
        }
        // Uno nuevo.
        GridLayout {
            visible: dlg.nuevo
            Layout.fillWidth: true
            columns: 2; columnSpacing: 8; rowSpacing: 6
            Text { text: qsTr("Título"); color: Theme.textDim; font.pixelSize: 12 }
            TextField { id: titulo; Layout.fillWidth: true; placeholderText: qsTr("p. ej. «Sesión ordinaria — audio original»") }
            Text { visible: dlg.aparte; text: qsTr("Quién lo ve"); color: Theme.textDim; font.pixelSize: 12 }
            ComboBox {
                id: privacidad
                visible: dlg.aparte
                Layout.fillWidth: true
                model: dlg.privacidades
                textRole: "label"
                valueRole: "value"
            }
            Text { visible: dlg.aparte && !dlg.esFacebook; text: qsTr("Cuándo"); color: Theme.textDim; font.pixelSize: 12 }
            RowLayout {
                visible: dlg.aparte && !dlg.esFacebook
                Layout.fillWidth: true
                ComboBox {
                    id: dia
                    Layout.fillWidth: true
                    // Ahora, hoy, mañana… hasta dos meses: se elige de la lista, no se escribe la fecha.
                    model: {
                        const l = [qsTr("Ahora")], f = new Date()
                        for (let i = 0; i < 60; ++i) {
                            l.push(i === 0 ? qsTr("Hoy") : i === 1 ? qsTr("Mañana") : f.toLocaleDateString(Qt.locale(), "dddd d MMMM"))
                            f.setDate(f.getDate() + 1)
                        }
                        return l
                    }
                }
                TextField { id: hora; visible: dia.currentIndex > 0; Layout.preferredWidth: 80; text: "10:00"; inputMethodHints: Qt.ImhTime
                            validator: RegularExpressionValidator { regularExpression: /([01]\d|2[0-3]):[0-5]\d/ }
                            Accessible.name: qsTr("Hora de inicio") }
            }
        }
        Text {
            visible: dlg.nuevo && dlg.esFacebook
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Facebook no tiene vivos «solo con el enlace», y desde acá no se programan: se crea para salir ahora.")
            color: Theme.textDim; font.pixelSize: 12
        }
        Text { id: error; visible: text !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.live; font.pixelSize: 12 }
        RowLayout {
            Layout.fillWidth: true
            GlassButton {
                compact: true
                text: dlg.nuevo ? qsTr("Elegir uno existente") : (dlg.aparte ? qsTr("Crear uno nuevo…") : qsTr("Cambiar el título…"))
                onClicked: dlg.nuevo = !dlg.nuevo
            }
            Item { Layout.fillWidth: true }
            GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: dlg.close() }
            GlassButton {
                compact: true; active: true
                text: dlg.nuevo ? qsTr("Crear y asignar") : qsTr("Asignar")
                enabled: dlg.nuevo ? titulo.text.trim() !== "" && (dia.currentIndex < 1 || hora.acceptableInput) : (lista.count > 0 && (dlg.vivo !== "" || !dlg.aparte))
                onClicked: {
                    error.text = ""
                    // En Twitch el canal es siempre público: no hay nada que confirmar al elegirlo.
                    if (dlg.nuevo)
                        dlg.conCuidado(dlg.aparte ? privacidad.currentValue : "", () => dlg.vivos.crearVivoUi(
                            dlg.salida, dlg.plataforma, dlg.cuenta, titulo.text, privacidad.currentValue, dlg.inicioIso()))
                    else
                        dlg.conCuidado(dlg.aparte ? dlg.vivoPrivacidad : "", () => dlg.vivos.asignarVivoUi(
                            dlg.salida, dlg.plataforma, dlg.cuenta, dlg.vivo, dlg.vivoTitulo, dlg.vivoPrivacidad))
                }
            }
        }
    }
}
