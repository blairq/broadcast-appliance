// El marco de la ventana principal: lo que necesita CUALQUIER interfaz del programa.
//
// El cierre con su pregunta, los avisos, la confirmación, la franja de alarma, el diálogo para
// salir al aire, los atajos, los monitores, las ventanas sueltas, el aviso de reinicio y los QR
// del asistente. No dibuja ninguna página: eso lo pone la interfaz que se apoya en él.
//
//   Main.qml                 la del operador: riel y todas las páginas («operador»)
//   interfaces/<Id>.qml      las demás (docs/desarrollo/VERSIONES.md)
//
// Cuál se abre lo dice la versión del programa (cmake/BaVersion.cmake, arranque/GuiMode).
//
// LO QUE LAS PIEZAS LE PIDEN A LA VENTANA (`ApplicationWindow.window`, `principal`): showPage,
// toast, confirm, openStreamDialog, confirmStopStream, abrirDescargas, sacar…, afuera…, traer…,
// componenteDePagina, componenteDePanel y pedirAlAsistente. Están todas acá, así que un control
// del programa anda en cualquier interfaz. La que tiene páginas propias redefine showPage.
//
// Solo presentacion: todo el estado y los comandos vienen del singleton Studio.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "controls"
import "cards"

ApplicationWindow {
    id: win
    // Un idioma de derecha a izquierda (su perfil: "direccion": "rtl") espeja la interfaz entera:
    // filas, anclajes y alineaciones (arranque/TraductorQt pone la dirección de la aplicación).
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    // Modo prueba (--test): el MCP no pide aprobaciones. Siempre a la vista.
    Rectangle {
        visible: Studio.modoTest
        z: 100000
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 4 }
        width: avisoTest.implicitWidth + 24; height: 20; radius: 4
        color: Theme.live
        Text { id: avisoTest; anchors.centerIn: parent; color: Theme.sobre(Theme.live); font.pixelSize: 11; font.bold: true
               text: qsTr("MODO PRUEBA (--test): el asistente actúa SIN pedir aprobación, ni siquiera en el aire") }
    }
    // El disco en apuros (controls/AvisoDisco.qml): arriba y a la vista desde cualquier página.
    AvisoDisco {
        z: 99999
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 64 }
        width: Math.min(760, parent.width - 160)
    }
    objectName: "ba:principal" // ver VentanaSuelta.qml
    visible: true
    width: 1600
    height: 920
    minimumWidth: 1100
    minimumHeight: 700
    title: Qt.application.name
    color: Theme.bg
    // El fondo también como elemento: la foto de la ventana que toma el asistente (FotoVentana.hpp)
    // sale del contenido, y el color de la ventana no es parte de él.
    background: Rectangle { color: Theme.bg }
    font.family: Theme.font

    // Los controles de Qt, en oscuro. Los colores salen de Theme porque esta
    // misma paleta la necesitan las tres ventanas (ver Theme.qml).
    palette {
        window: Theme.panel
        windowText: Theme.text
        base: Theme.paletaBase
        alternateBase: Theme.paletaAlterna
        text: Theme.text
        button: Theme.paletaBoton
        buttonText: Theme.text
        highlight: Theme.accent
        highlightedText: Theme.sobre(Theme.accent)
        mid: Theme.paletaMedio
        dark: Theme.paletaOscura
        light: Theme.paletaClara
        midlight: Theme.paletaResaltada
        placeholderText: Theme.textFaint
        toolTipBase: Theme.paletaBoton
        toolTipText: Theme.text
    }

    /// La página a la vista (el `page` del catálogo de RielConfig). La interfaz que no tiene
    /// páginas la deja en -1.
    property int page: -1
    /// El lugar que la interfaz ocupa en cada borde (su barra): lo que flota lo esquiva.
    property real libreIzq: 0
    property real libreDer: 0
    property real libreArr: 0
    property real libreAba: 0
    /// Dónde van los avisos, desde la derecha y desde arriba; sin decirlo, abajo a la derecha.
    property var lugarDeAvisos: null
    /// Con una alarma crítica, la franja roja ocupa su lugar arriba: la interfaz se corre
    /// (si no, tapaba el título y la primera fila de botones de cada página).
    readonly property real libreAlarma: franjaAlarma.visible ? franjaAlarma.height : 0
    // Cerrar la ventana principal cierra la aplicacion aunque haya ventanas de
    // salida abiertas (esas se recuerdan y vuelven al proximo arranque).
    // Antes se pregunta siempre; con algo en curso (emision, grabacion, gente en la sala o
    // en la sesion remota), lo que se corta lo dice Studio (SettingsPage usa lo mismo).
    property bool quitting: false // el cierre ya esta decidido: la guardia no pregunta
    onClosing: (close) => {
        // Siempre se pregunta (un click en la ✕ por error cerraba todo): con algo en curso,
        // diciendo lo que se corta.
        if (quitting) { Qt.quit(); return }
        close.accepted = false
        // Diferido: QGuiApplication::quit() tambien cierra las ventanas, asi que
        // un cierre pedido por la app pasa por aca; su quitRequested llega en
        // la misma vuelta y askClose() ya no pregunta.
        Qt.callLater(askClose)
    }
    function askClose() {
        if (quitting) return
        confirm({
            title: qsTr("¿Cerrar %1?").arg(Qt.application.name),
            text: Studio.app.impactoDeCerrar.hay ? Studio.app.impactoDeCerrar.aviso
                  : qsTr("Se cierran la conferencia, las salidas y los asistentes."),
            accept: qsTr("Cerrar"),
            reject: qsTr("Cancelar"),
            action: function() { win.quitting = true; Qt.quit() }
        })
    }

    // --- API para las tarjetas y paginas ------------------------------------------
    /// Ir a una página (por índice). Sin páginas en la interfaz, se abre en su ventana.
    function showPage(i) { sacarAVentana(i, "") }
    function toast(message, level) { toasts.show(message, level) }

    /// Le manda un pedido al asistente. La interfaz del operador le suma el contexto de la
    /// página que está a la vista.
    function pedirAlAsistente(texto) {
        if (Studio.modulos.prendidos.asistente && Studio.agent) Studio.agent.send(texto)
    }
    /// Cómo transmite el oficio (los datos que pide controls/DialogoTransmitir.qml).
    property var transmision: ({})
    /// Lo que falta confirmar para transmitir: el programa no deja salir nada mientras tanto, se pida
    /// desde esta ventana, desde «Salidas» o por el asistente.
    readonly property string faltaParaSalir: transmision.falta || ""
    onFaltaParaSalirChanged: Studio.emision.exigirParaSalirUi(faltaParaSalir)
    /// Lo mismo para grabar: puede ser la misma condición u otra, y vale para el programa, para cada cámara
    /// aparte y para la señal limpia a disco.
    readonly property string faltaParaGrabar: transmision.faltaGrabar || ""
    onFaltaParaGrabarChanged: Studio.emision.exigirParaGrabarUi(faltaParaGrabar)
    /// Algún destino se cortó y está volviendo a conectar.
    readonly property bool reconectando: Studio.aire.reconnecting || Array.from(Studio.emision.destinos).some(d => d.activo && d.reconectando)
    /// La ventana «Salir en vivo»: para empezar y, ya en vivo, para ver cómo va y terminar.
    function openStreamDialog() { streamDlg.open() }
    function confirm(opts) { confirmDlg.ask(opts) }
    /// Grabar, o dejar de grabar, desde los botones de la interfaz. Para cortar siempre se pregunta: de la
    /// grabación salen los videos de cada charla, de cada partido, de cada egresado.
    function pedirGrabar() { if (Studio.aire.recording) confirmarDejarDeGrabar(); else empezarAGrabar() }
    /// La que tiene que avisar antes a la gente la redefine.
    function empezarAGrabar() { Studio.emision.toggleRecording() }
    function confirmarDejarDeGrabar() {
        confirm({
            title: qsTr("¿Dejar de grabar?"),
            text: Studio.aire.transmitiendo ? qsTr("Lo que siga no queda en el video. La transmisión sigue.") : qsTr("Lo que siga no queda en el video."),
            accept: qsTr("Dejar de grabar"), reject: qsTr("Seguir grabando"),
            // Alterna: si ya se cortó con la pregunta abierta, no se vuelve a grabar.
            action: function() { if (Studio.aire.recording) Studio.emision.toggleRecording() }
        })
    }
    /// La cola de descargas (controls/PanelDescargas.qml).
    function abrirDescargas() { descargasDlg.open() }
    function confirmStopStream() {
        confirm({
            title: qsTr("¿Terminar la transmisión?"),
            text: qsTr("Se corta en todos los destinos y los vivos quedan cerrados: no se pueden retomar.")
                  + (streamDlg.retardo > 0 ? " " + qsTr("Lo de los últimos %1 s todavía no salió: si importa, esperá ese rato.").arg(streamDlg.retardo) : "")
                  + (Studio.aire.recording ? " " + qsTr("La grabación sigue.") : ""),
            accept: qsTr("Terminar"),
            reject: qsTr("Cancelar"),
            action: function() {
                if (Studio.aire.streaming || Studio.aire.reconnecting) Studio.emision.stopStreaming()
                Studio.cuentas.vivos.cortarUi("todos")
                streamDlg.close()
            }
        })
    }

    Connections {
        target: Studio.emision
        function onPedirConfirmarGrabacion(horas) {
            confirm({
                title: qsTr("Queda muy poco disco"),
                text: qsTr("Alcanza para ~%n minutos de grabación a este bitrate. ¿Grabar igual?", "", Math.round(horas * 60)),
                accept: qsTr("Grabar igual"), reject: qsTr("Cancelar"),
                action: function() { Studio.emision.grabarIgual() }
            })
        }
        // Ya al aire y se pidió otro destino: nunca se cambia sin preguntar.
        function onPedirCambioDestino(actual, nuevoServer, nuevoKey) {
            confirm({
                title: qsTr("Ya estás transmitiendo"),
                text: qsTr("Sale a %1. ¿Cambiar a %2? La transmisión se corta un instante.").arg(actual).arg(nuevoServer),
                accept: qsTr("Cambiar de destino"), reject: qsTr("Seguir como está"),
                action: function() { Studio.emision.cambiarDestinoStream(nuevoServer, nuevoKey) }
            })
        }
    }
    // Un proyecto ya usado sin sus datos (Config/oficio.json falta o está roto): se dice, y se
    // ofrece la copia de la última vez que se guardó. Uno nuevo no avisa (OficioViewModel).
    function avisarDatosPerdidos() {
        const o = Studio.oficio
        if (!o || !o.datosPerdidos) return
        confirm(o.hayCopia
            ? { title: qsTr("No encontramos los datos de este proyecto"),
                text: o.datosPerdidos + "\n" + qsTr("Está la copia de la última vez que se guardó. ¿Recuperarla?"),
                accept: qsTr("Recuperar la copia"), reject: qsTr("Empezar de cero"), peligro: false,
                action: () => { if (!o.recuperarDatos()) toasts.show(qsTr("No se pudo leer la copia."), "error") },
                cancelar: () => o.seguirSinDatos() }
            : { title: qsTr("No encontramos los datos de este proyecto"),
                text: o.datosPerdidos + "\n" + qsTr("No hay una copia para recuperar. Si tenés un respaldo de la carpeta del proyecto, cerrá el programa y copiá de ahí Config/oficio.json."),
                accept: qsTr("Entendido"), reject: qsTr("Cerrar"), peligro: false,
                action: () => o.seguirSinDatos(), cancelar: () => o.seguirSinDatos() })
    }
    Timer { interval: 800; running: true; onTriggered: win.avisarDatosPerdidos() }
    Connections {
        target: Studio.oficio
        ignoreUnknownSignals: true
        function onDatosPerdidosCambio() { win.avisarDatosPerdidos() }
    }
    Connections {
        target: Studio
        function onNotify(message, level) { toasts.show(message, level) }
        // Cierre pedido por la app (launcher por el canal de control,
        // actualizacion, MCP): nunca se pregunta. Si la guardia llego a frenar
        // ese quit, se repite ya sin guardia.
        function onQuitRequested() {
            win.quitting = true
            confirmDlg.close()
            Qt.quit()
        }
    }

    // --- Las páginas ----------------------------------------------------------------
    /// El archivo de cada página (pages/<nombre>Page.qml), por índice: el `page` del catálogo
    /// de RielConfig. Una página nueva se agrega solo en esta lista y en el catálogo; el lugar
    /// de una que se sacó queda en "" (los índices están guardados en la configuración).
    ///
    /// Van por nombre y no como tipos: así una versión que no trae un módulo no compila sus
    /// páginas (cmake/BaModulos.cmake) y esta ventana abre igual.
    readonly property var paginas: [
        "Dashboard", "Scenes", "Conference", "YouTube", "Twitch", "Facebook", "Settings",
        "Assistant", "Inputs", "Audio", "Evento", "Graficos", "Rotulos", "Registro", "Agentes",
        "Prompter", "Pantallas", "Qr", "Personas", "Publico", "Medios", "Ptz", "Video", "Plugins",
        "Equipos", "Botonera", "Asamblea", "Historico", "Multiview", "Enlaces", "Tiempos",
        "EntradasAudio", "", "Salidas", "Pruebas"]
    /// Las que ya se pidieron: {índice: Component}. No es una propiedad enlazable a propósito.
    readonly property var paginasPedidas: ({})
    /// El Component de una página (lo pide la interfaz, una ventana suelta o un monitor), o
    /// null si no existe o es de un módulo apagado.
    function componenteDePagina(i) {
        const nombre = win.paginas[i] || ""
        if (nombre === "" || Studio.riel.paginasApagadas.indexOf(i) >= 0) return null
        if (!paginasPedidas[i]) {
            const c = Qt.createComponent(Qt.resolvedUrl("pages/" + nombre + "Page.qml"))
            if (c.status === Component.Error) {
                console.error(c.errorString())
                return null
            }
            paginasPedidas[i] = c
        }
        return paginasPedidas[i]
    }

    // --- Cosas sacadas a su propia ventana ---------------------------------------
    // Una página entera (clic derecho en el riel), un panel (el padrón, la cola de
    // preguntas, el Mezclador, la PTZ de una cámara), una tarjeta del tablero o
    // video (el programa, una escena, una multivista, un invitado, lo de fondo):
    // todo es una cosa del catálogo (Studio.catalogo) y va en una VentanaSuelta,
    // que se recuerda (Studio.ventanas: monitor, tamaño, pantalla completa).

    /// Lo dictado va derecho al asistente si se lo está mirando: su página en la
    /// principal, o su ventana propia activa (agent/Voz: vistaAsistente).
    property bool ventanaAsistenteActiva: false
    readonly property bool vistaAsistente: win.page === (Studio.riel.paginaPorId["asistente"] ?? -1) || ventanaAsistenteActiva
    onVistaAsistenteChanged: if (Studio.voz) Studio.voz.vistaAsistente = vistaAsistente

    /// Saca la cosa `itemId` del catálogo a su ventana. Si ya está afuera, la trae
    /// al frente en vez de abrir otra igual.
    function sacar(itemId) {
        const c = Studio.catalogo.porId[itemId]
        if (!c || !c.local) { toasts.show(qsTr("«%1» no se puede abrir en una ventana").arg(Studio.catalogo.tituloDe(itemId)), "warn"); return }
        if (afuera(itemId) && c.dibujo.modo !== "video" && c.dibujo.modo !== "multiview")
            toasts.show(qsTr("«%1» ya está en su ventana").arg(c.titulo), "info")
        Studio.ventanas.abrir([itemId], "")
    }
    /// ¿La cosa `itemId` está en su propia ventana? (Enlazado: el modelo avisa.)
    function afuera(itemId) { return Studio.ventanas.afuera.indexOf(itemId) >= 0 }
    /// Cierra su ventana propia (vuelve a estar solo en la principal).
    function traer(itemId) { Studio.ventanas.cerrarCosa(itemId) }
    // Los nombres de siempre (los llaman las tarjetas, las páginas y el MCP).
    function sacarAVentana(i, titulo) { sacar("pagina:" + (Studio.riel.idPorPagina[i] ?? "")) }
    function paginaAfuera(id) { return afuera("pagina:" + id) }
    function traerPagina(id) { traer("pagina:" + id) }
    function sacarPanel(id, titulo) { sacar(id) }

    // Los paneles que se pueden sacar (el catálogo dice cuáles y con qué id;
    // acá está solo cómo se dibuja cada uno).
    Component { id: cmpPanelPadron;    PanelPadron {} }
    Component { id: cmpPanelPreguntas; PanelPreguntas {} }
    Component { id: cmpPanelVotacion;  PanelVotacion {} }
    // El control del carrusel afuera: en vivo se maneja con una mano mientras
    // la principal tiene las escenas. Es la misma tarjeta del dashboard.
    Component { id: cmpPanelCarrusel;  CarruselContent {} }
    // El PTZ de una cámara afuera, con su imagen para apuntar con el mouse.
    // Uno por cámara: el id es «ptz:<entrada>».
    Component { id: cmpPanelPtz;       PtzContent {} }
    // El Mezclador: entradas, salidas y la matriz (controls/PanelMezclador.qml).
    Component { id: cmpPanelMezclador; PanelMezclador {} }
    // Cualquier tarjeta del tablero en su ventana (la barra de tarjetas): «tarjeta:<kind>».
    Component { id: cmpPanelTarjeta;   TarjetaEnVentana {} }

    function componenteDePanel(id) {
        return id === "padron" ? cmpPanelPadron
             : id === "preguntas" ? cmpPanelPreguntas
             : id === "votacion" ? cmpPanelVotacion
             : id === "carrusel" ? cmpPanelCarrusel
             : id === "mezclador" ? cmpPanelMezclador
             : id.startsWith("ptz:") ? cmpPanelPtz
             : id.startsWith("tarjeta:") ? cmpPanelTarjeta : null
    }

    Instantiator {
        model: Studio.ventanas
        delegate: VentanaSuelta {
            principal: win
            onActiveChanged: if (idPagina === "asistente") win.ventanaAsistenteActiva = active
        }
    }

    // --- Los monitores de la máquina (Salidas → Pantallas) -------------------------
    // Una ventana por monitor conectado con algo asignado; si el monitor no está,
    // no hay ventana (se lo espera: ver PantallaWindow.qml).
    Instantiator {
        model: Studio.pantallasConectadas.activos
        delegate: PantallaWindow { principal: win }
    }

    // --- La distribución de pantallas aplicada (Pantallas → Distribuciones) ----------
    // Una ventana madre sin marco por monitor, con sus ventanas adentro (VentanaLienzo.qml).
    Instantiator {
        model: Studio.escritorio.distribuciones.lienzos
        delegate: VentanaLienzo { principal: win }
    }

    // El asistente retomó la conversación de antes del reinicio: a su pestaña.
    Connections {
        target: Studio.agent
        function onMostrarseAlReanudar() {
            const p = (Studio.riel.paginaPorId["asistente"] ?? -1)
            if (p >= 0) win.showPage(p)
        }
        function onPideVerse() {
            const p = (Studio.riel.paginaPorId["asistente"] ?? -1)
            if (p >= 0) win.showPage(p)
        }
    }

    // Los carteles que dicen cuál monitor es cuál (Studio.escritorio.identificarPantallas).
    IdentificarPantallas { id: identificar }
    AvisoDeTecla {}
    Connections {
        target: Studio.escritorio
        function onIdentificarPedido(ids) { identificar.mostrar(ids) }
    }

    // --- Barra del asistente al operador (mensajes, preguntas, respuestas a invitados) ----
    OperatorBar {
        id: opBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: win.libreIzq + 12; rightMargin: win.libreDer + 18
                  bottomMargin: win.libreAba + 14 }
        z: 60
    }

    // --- Alarma crítica: franja roja que titila arriba hasta que se reconoce --------
    Rectangle {
        id: franjaAlarma
        // Enlazada a la propiedad del área de las alarmas: se entera por el modelo.
        readonly property var activas: Studio.alarmas.activas
        // Las críticas sin reconocer, suenen o no (silenciar corta el sonido, no la franja):
        // la regla es del vigía, la misma que usan el control web y el MCP.
        visible: Studio.alarmas.hayCritica
        z: 70
        anchors { left: parent.left; right: parent.right; top: parent.top
                  leftMargin: win.libreIzq; rightMargin: win.libreDer; topMargin: win.libreArr }
        height: 34
        color: Theme.live
        opacity: lateAlarma.valor
        Latido { id: lateAlarma; running: franjaAlarma.visible; bajo: 0.55; interval: 450 }
        RowLayout {
            anchors { fill: parent; leftMargin: 16; rightMargin: 10 }
            spacing: 10
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight
                text: {
                    const n = franjaAlarma.activas.length
                    const ultima = n > 0 ? franjaAlarma.activas[n - 1].text : ""
                    return n > 1 ? qsTr("⚠ ALARMA: %1  (+%2)").arg(ultima).arg(n - 1) : qsTr("⚠ ALARMA: %1").arg(ultima)
                }
                color: Theme.sobre(Theme.live); font { pixelSize: 14; weight: Font.Bold }
            }
            // Corta el sonido de estas alarmas (sus disparadores quedan silenciados: la
            // franja sigue hasta Reconocer). Apretado otra vez, les devuelve el sonido.
            // Rellenos: el velo de siempre no se lee sobre el rojo.
            GlassButton {
                compact: true; active: true; activeColor: Theme.sobre(Theme.live)
                text: Studio.alarmas.criticasSilenciadas ? qsTr("🔇 Silenciada") : qsTr("Silenciar")
                onClicked: Studio.alarmas.silenciarCriticas(!Studio.alarmas.criticasSilenciadas)
            }
            GlassButton {
                compact: true; active: true; activeColor: Theme.sobre(Theme.live)
                text: qsTr("Reconocer (R)")
                onClicked: Studio.alarmas.reconocer(0)
            }
        }
    }
    // La crítica se bajó sola (volvió el sonido, la señal, la imagen): se dice unos
    // segundos en el mismo lugar, sin rojo ni sonido, y se va. Queda en el historial.
    Rectangle {
        id: franjaVolvio
        visible: !Studio.alarmas.hayCritica && Studio.alarmas.volvio !== ""
        z: 70
        anchors { left: parent.left; right: parent.right; top: parent.top
                  leftMargin: win.libreIzq; rightMargin: win.libreDer; topMargin: win.libreArr }
        height: 34
        color: Theme.tenida(Theme.ok, 0.22)
        Text {
            anchors { fill: parent; leftMargin: 16; rightMargin: 10 }
            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
            text: qsTr("✓ %1").arg(Studio.alarmas.volvio)
            color: Theme.text; font { pixelSize: 14; weight: Font.Bold }
        }
    }
    Shortcut {
        sequence: "R"
        enabled: Studio.alarmas.hayCritica
        onActivated: Studio.alarmas.reconocer(0)
    }
    // La salida de las distribuciones de pantallas: sus ventanas madre son sin marco y no se
    // cierran con Cmd+W/Alt+F4 (pantallas/Distribuciones.hpp). En una notebook las F piden Fn:
    // Control+Esc en la Mac («Meta» para Qt; «Ctrl» es ⌘), Mayús+Esc en Windows y Linux
    // (Ctrl+Esc ahí abre el menú Inicio y no llega a la app). Ver VentanaLienzo.qml.
    Shortcut {
        sequences: ["Meta+Esc", "Ctrl+Esc", "Shift+Esc", "Ctrl+Shift+F12"]
        context: Qt.ApplicationShortcut
        enabled: Studio.escritorio.distribuciones.lienzos.cantidad > 0
        onActivated: Studio.escritorio.distribuciones.cerrarVentanas()
    }
    // Los atajos que configuró el operador (página Botonera → Atajos). Los
    // globales los atiende el sistema (funcionan sin foco): acá van los locales.
    // Cada tecla es además un pulso para la línea de tiempo («tecla:F5»).
    Instantiator {
        model: Studio.acciones ? Studio.acciones.atajos.filter(a => !a.global) : []
        delegate: Shortcut {
            required property var modelData
            sequence: modelData.tecla
            context: Qt.ApplicationShortcut
            onActivated: {
                Studio.acciones.teclaUi(modelData.tecla)
            }
        }
    }

    // --- Volvimos de una caída: la causa y cuánto tardó el aire en volver -----------
    Rectangle {
        id: cartelCaida
        readonly property var c: Studio.app.caidaReciente
        visible: !!(c && c.causa)
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 70 }
        width: Math.min(parent.width - 80, 720)
        height: cartelCol.implicitHeight + 28
        radius: Theme.redondeo(14)
        z: 70
        color: Theme.tenida(Theme.amber, 0.08)
        border.color: Theme.amber
        border.width: 2
        ColumnLayout {
            id: cartelCol
            anchors { fill: parent; margins: 14 }
            spacing: 4
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: (cartelCaida.c.componente === "gateway" ? qsTr("El servidor (gateway) se reinició: %1")
                                                              : qsTr("El programa se reinició: %1")).arg(cartelCaida.c.causa || "")
                color: Theme.text; font.pixelSize: 17; font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: cartelCaida.c.aire_vuelta_s !== undefined
                      ? qsTr("El aire volvió %1 s después de la caída.").arg(Number(cartelCaida.c.aire_vuelta_s).toFixed(1))
                      : cartelCaida.c.habia_aire ? qsTr("Retomando lo que estaba al aire…") : qsTr("No había nada al aire: no hubo que retomar.")
                color: cartelCaida.c.aire_vuelta_s !== undefined || !cartelCaida.c.habia_aire ? Theme.ok : Theme.amber; font.pixelSize: 14
            }
            RowLayout {
                Text { Layout.fillWidth: true; text: qsTr("El detalle queda en la página Registro."); color: Theme.textFaint; font.pixelSize: 11 }
                GlassButton { compact: true; text: qsTr("Entendido"); onClicked: Studio.app.cerrarCartelCaida() }
            }
        }
    }

    // --- Avisos (toasts) ------------------------------------------------------------
    Column {
        id: toasts
        anchors { right: parent.right
                  top: win.lugarDeAvisos ? parent.top : undefined
                  bottom: win.lugarDeAvisos ? undefined : opBar.visible ? opBar.top : parent.bottom
                  topMargin: win.lugarDeAvisos ? win.lugarDeAvisos.y + win.libreAlarma : 0
                  rightMargin: win.lugarDeAvisos ? win.lugarDeAvisos.x : win.libreDer + 22
                  bottomMargin: (opBar.visible ? 0 : win.libreAba) + 22 }
        z: 61
        spacing: 8
        width: 380
        function show(message, level) {
            // El mismo aviso (o uno del mismo tipo: mismo comienzo, como «La interfaz
            // estuvo trabada N s») no se apila: reemplaza al que está y renueva su tiempo.
            const tipo = message.substring(0, 24)
            for (let i = 0; i < children.length; ++i)
                if (children[i].opacity > 0 && children[i].message.substring(0, 24) === tipo) {
                    children[i].message = message
                    children[i].level = level || "info"
                    return children[i].renew()
                }
            // Como mucho cuatro a la vista: el más viejo se va.
            if (children.length >= 4) children[0].destroy()
            toastComp.createObject(toasts, { message: message, level: level || "info" })
        }
    }
    Component {
        id: toastComp
        Rectangle {
            id: t
            property string message
            property string level
            function renew() { life.restart() }
            width: 380
            height: tt.implicitHeight + 26
            radius: Theme.redondeo(16)
            color: level === "error" ? Theme.tenida(Theme.live, 0.12) : level === "warn" ? Theme.tenida(Theme.amber, 0.12) : level === "ok" ? Theme.tenida(Theme.ok, 0.10) : Theme.panel
            border.color: level === "error" ? Theme.live : level === "warn" ? Theme.warn : level === "ok" ? Theme.ok : Theme.glassBorder
            opacity: 0
            Component.onCompleted: { opacity = 1; life.start() }
            Behavior on opacity { NumberAnimation { duration: 200 } }
            Text {
                id: tt
                anchors { fill: parent; margins: 13 }
                text: t.message; color: Theme.text
                // Texto plano: el aviso puede traer un nombre elegido por quien pide entrar.
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap; font.pixelSize: 12
            }
            Timer { id: life; interval: t.level === "error" ? 7000 : 3500; onTriggered: { t.opacity = 0; die.start() } }
            Timer { id: die; interval: 250; onTriggered: t.destroy() }
            MouseArea { anchors.fill: parent; onClicked: t.destroy() }
        }
    }

    // --- Dialogos globales -----------------------------------------------------------
    DialogoTransmitir { id: streamDlg; datos: win.transmision }
    ConfirmDialog { id: confirmDlg }
    AbrePanel { paneles: ({ vivo: streamDlg, salir: { open: () => win.askClose(), close: () => confirmDlg.close() } }) }
    // La app está por cerrarse para que el launcher la reabra (otro evento, actualización):
    // el aviso con la cuenta regresiva, encima de todo y sin poder cerrarlo (Studio.app.reinicio).
    Popup {
        id: reinicioDlg
        anchors.centerIn: parent
        width: Math.min(460, win.width - 32)
        modal: true
        closePolicy: Popup.NoAutoClose
        visible: !!Studio.app.reinicio.aviso
        padding: 24
        background: Rectangle { color: Theme.panel; radius: Theme.redondeo(12); border.color: Theme.glassBorder }
        contentItem: Column {
            spacing: 12
            Text {
                width: parent.width; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                text: Studio.app.reinicio.aviso || ""
                color: Theme.text; font.pixelSize: 16
            }
            Text {
                width: parent.width; horizontalAlignment: Text.AlignHCenter
                text: Studio.app.reinicio.segundos > 0 ? Studio.app.reinicio.segundos : "…"
                color: Theme.accent; font.pixelSize: 48; font.bold: true
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                text: qsTr("Vuelve a abrir sola en unos segundos.")
                color: Theme.textDim; font.pixelSize: 12
            }
        }
    }
    PanelDescargas { id: descargasDlg }
    // Los QR que manda el asistente (qr_mostrar): una ventana por QR, cada una de
    // su color («escaneá el QR verde»), escalonadas para que se vean todas.
    Component { id: qrMostrarComp; QrMostrar {} }
    property int qrAbiertos: 0
    Connections {
        target: Studio
        function onMostrarQr(texto, descripcion, mensaje, color) {
            const n = win.qrAbiertos
            const d = qrMostrarComp.createObject(win.contentItem, {
                texto: texto, descripcion: descripcion, mensaje: mensaje, colorNombre: color || "verde"
            })
            // Una al lado de la otra mientras entren; después, escalonadas encima.
            const w = d.width
            const cols = Math.max(1, Math.floor((win.width - 32 + 16) / (w + 16)))
            const x0 = Math.max(16, (win.width - cols * w - (cols - 1) * 16) / 2)
            d.x = x0 + (n % cols) * (w + 16)
            d.y = Math.max(16, 60 + Math.floor(n / cols) * 40)
            win.qrAbiertos = n + 1
            d.cerrada.connect(function() { win.qrAbiertos = Math.max(0, win.qrAbiertos - 1); d.destroy() })
            d.open()
        }
    }

    // --- Lo que se está bajando, visible en todas las páginas (abre las Descargas) ----
    StatusPill {
        visible: Studio.descargas.activas > 0
        anchors { top: parent.top; right: parent.right; rightMargin: 14
                  topMargin: win.libreArr + win.libreAlarma + 1 }
        z: 50
        height: 16
        dot: Theme.accent
        pulse: true
        text: {
            const l = Studio.descargas.lista
            const b = l.length > 0 && l[0].estado === "bajando" ? l[0] : null
            return b ? qsTr("BAJANDO %1  %2%").arg(Studio.descargas.activas).arg(Math.round(b.progreso * 100))
                     : qsTr("BAJANDO %1").arg(Studio.descargas.activas)
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: win.abrirDescargas() }
    }
}
