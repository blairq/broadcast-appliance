// Elegir el vivo de una cuenta como destino de una salida (página Salidas): la
// plataforma, la cuenta (las de Studio.cuentas.vivos.cuentasPor) y un vivo de esa cuenta
// (los que trae cargarVivos: programados o activos) o uno nuevo (título, quién lo ve,
// día y hora). En Twitch el vivo es el canal. Si otra salida ya manda a ese vivo, el modelo no
// lo asigna y lo dice (`asignado` con el error); si sale bien, se cierra.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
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
    /// Lo del oficio (DialogoTransmitir): {privacidad, avisoPublico, titulo, descripcion}.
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
    /// Lo que se advierte antes de ir público. El oficio donde lo normal es transmitir para todos
    /// lo saca con `avisoPublico: ""`.
    readonly property string avisoPublico: datos.avisoPublico ?? qsTr("Este vivo es público: cualquiera lo puede encontrar y mirar, sin el enlace.")
    /// Hace lo pedido; si va público, antes pregunta.
    function conCuidado(privacidad, hacer) {
        if (privacidad !== "public" || dlg.avisoPublico === "") { hacer(); return }
        ApplicationWindow.window.confirm({ title: qsTr("¿Lo va a poder ver cualquiera?"), text: dlg.avisoPublico,
                                           accept: qsTr("Sí, público"), reject: qsTr("Cancelar"), action: hacer })
    }
    function cargar() {
        dlg.vivo = ""; dlg.vivoTitulo = ""; dlg.vivoPrivacidad = ""
        // Lo que la plataforma no tiene (Facebook, «solo con el enlace») va a lo más cerrado, nunca a público.
        const i = dlg.privacidades.findIndex(p => p.value === (dlg.datos.privacidad || "unlisted"))
        privacidad.currentIndex = i >= 0 ? i : dlg.privacidades.findIndex(p => p.value === "private")
        dlg.vivos.cargarVivos(dlg.plataforma, dlg.cuenta)
    }
    onOpened: {
        dlg.nuevo = false; error.text = ""
        platCombo.currentIndex = Math.max(0, dlg.plataformas.indexOf(dlg.plataforma))
        dlg.plataforma = dlg.plataformas[platCombo.currentIndex] || "youtube"
        cuentaCombo.currentIndex = 0; dlg.cuenta = "principal"
        titulo.text = dlg.datos.titulo || ""
        descripcion.text = dlg.datos.descripcion || ""
        imagen.ruta = ""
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

    FileDialog {
        id: elegirImagen
        nameFilters: [qsTr("Imágenes (*.jpg *.jpeg *.png)")]
        onAccepted: imagen.ruta = selectedFile.toString()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        Text { text: qsTr("Vivo de una cuenta"); color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.DemiBold } }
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
                radius: Theme.redondeo(8)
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
            Text { visible: dlg.aparte; Layout.alignment: Qt.AlignTop; text: qsTr("Descripción"); color: Theme.textDim; font.pixelSize: 12 }
            ScrollView {
                visible: dlg.aparte
                Layout.fillWidth: true; Layout.preferredHeight: 72
                TextArea { id: descripcion; wrapMode: TextEdit.Wrap; background: Rectangle { color: Theme.paletaBase }
                           Accessible.name: qsTr("Descripción")
                           placeholderText: qsTr("De qué se trata, quiénes participan, dónde escribir") }
            }
            Text { visible: dlg.plataforma === "youtube"; text: qsTr("Imagen"); color: Theme.textDim; font.pixelSize: 12 }
            RowLayout {
                id: imagen
                property string ruta: ""
                visible: dlg.plataforma === "youtube"
                Layout.fillWidth: true
                Image { visible: imagen.ruta !== ""; source: imagen.ruta; fillMode: Image.PreserveAspectCrop; sourceSize.width: 256
                        Layout.preferredWidth: 96; Layout.preferredHeight: 54 }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                       text: imagen.ruta === "" ? qsTr("La que se ve antes de entrar: apaisada, 1280 × 720.")
                             : decodeURIComponent(imagen.ruta.split("/").pop()) }
                GlassButton { compact: true; visible: imagen.ruta !== ""; text: qsTr("Quitar"); onClicked: imagen.ruta = "" }
                GlassButton { compact: true; text: qsTr("Elegir…"); onClicked: elegirImagen.open() }
            }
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
            text: qsTr("Facebook no tiene vivos «solo con el enlace», ni imagen propia, y desde acá no se programan: se crea para salir ahora.")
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
                            dlg.salida, dlg.plataforma, dlg.cuenta, titulo.text, privacidad.currentValue, dlg.inicioIso(),
                            { descripcion: descripcion.text, imagen: dlg.plataforma === "youtube" ? imagen.ruta : "" }))
                    else
                        dlg.conCuidado(dlg.aparte ? dlg.vivoPrivacidad : "", () => dlg.vivos.asignarVivoUi(
                            dlg.salida, dlg.plataforma, dlg.cuenta, dlg.vivo, dlg.vivoTitulo, dlg.vivoPrivacidad))
                }
            }
        }
    }
}
