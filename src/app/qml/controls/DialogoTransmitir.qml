// La ventana «Salir en vivo»: adónde sale, con qué empieza, cómo va y cómo se termina.
//
// La abre Marco (openStreamDialog) en cualquier interfaz. Tres momentos, según lo que pasa:
//   antes         los destinos con su tilde, la placa de espera y «Empezar la señal»
//   con la placa  el estado de cada destino y «Empezar de verdad», que la saca (salvo que sea de
//                 un oficio que tiene tapada la señal: ahí dice por qué y no la toca)
//   en vivo       el estado de cada destino, «Poner la placa» y «Terminar»
//
// Los destinos son los de las cuentas (Studio.cuentas.vivos) y los de servidor y clave. Cada
// oficio dice lo suyo con `transmision` en su ventana (`datos`): qué plataformas ofrece, quién ve
// el vivo de fábrica, el título propuesto y el texto de la placa. Todo es optativo.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

Popup {
    id: dlg
    /// {plataformas, privacidad, avisoPublico, titulo, descripcion, espera, conEspera, escenaEspera, calla, grabar, falta, faltaGrabar, caras, habla}
    /// `habla`: en qué idioma se habla (el código), si no es el del evento: para los subtítulos.
    /// `caras`: ofrece tapar las caras acá mismo (interfaces/trabajo/Rostros.qml), antes de salir y en vivo.
    property var datos: ({})
    readonly property var vivos: Studio.cuentas.vivos
    readonly property bool enVivo: Studio.aire.transmitiendo
    readonly property bool conPlaca: !!Studio.salidas.placa.placa
    /// La placa es de un oficio (una sesión reservada, una clase tapada): por qué no se toca de acá.
    readonly property string placaPorque: conPlaca ? Studio.salidas.placa.placa_porque || "" : ""
    /// Lo que el oficio pide confirmar antes de transmitir. Lo hace valer el programa entero
    /// (Studio.emision.exigirParaSalirUi, desde Marco); acá se muestra antes de intentarlo.
    readonly property string falta: datos.falta || ""
    /// Lo mismo para «Grabar también». Con algo ya grabándose no hace falta.
    readonly property string faltaGrabar: datos.faltaGrabar || ""
    // Sin eso no se graba: tampoco se muestra tildado.
    onFaltaGrabarChanged: grabar.checked = datos.grabar === true && faltaGrabar === ""
    /// La escena de espera del oficio (con su cuenta regresiva, su música), en lugar de la placa.
    readonly property string escenaEspera: Array.from(Studio.escenas.nombres).includes(datos.escenaEspera) ? datos.escenaEspera : ""
    /// Mientras se espera con esa escena: adónde volver y qué micrófonos cerró esta ventana.
    property var esperando: null
    // La escena de espera puede ser una imagen quieta con música: no es que se congeló el programa.
    onEsperandoChanged: Studio.alarmas.quietoAProposito("espera", esperando !== null)
    /// Los segundos que se demora la señal a propósito (OurShow los deja elegir).
    readonly property int retardo: Number(Studio.settings.draft["stream.retardoS"]) || 0
    /// Los que la persona destildó o tildó a mano (por id); los demás, según `sugerido`.
    property var elegidos: ({})
    readonly property var nombres: ({ youtube: "YouTube", twitch: "Twitch", facebook: "Facebook" })
    readonly property var plataformas: ["youtube", "twitch", "facebook"].filter(p => Studio.modulos.prendidos[p] === true
                                                                                     && (!datos.plataformas || datos.plataformas.includes(p)))
    /// Todos los destinos, de todas las salidas.
    readonly property var filas: { const s = vivos.porSalida; return Object.keys(s).reduce((l, k) => l.concat(Array.from(s[k])), []) }
    /// El servidor de siempre (Configuración, o el de la última vez): solo si tiene clave.
    readonly property bool hayPrincipal: Studio.streamServer !== "" && (Studio.streamKeyAvailable || Studio.streamKeySaved)
    readonly property bool vaPrincipal: hayPrincipal && (elegidos["_principal"] ?? filas.length === 0)
    readonly property var van: filas.filter(d => tildado(d))

    function tildado(d) { return !d.terminado && d.choque === "" && (elegidos[d.uid] ?? !d.respaldo) }
    function elegir(id, si) { const e = Object.assign({}, elegidos); e[id] = si; elegidos = e }
    function quienLoVe(p) {
        return p === "public" ? qsTr("público: lo ve cualquiera") : p === "unlisted" ? qsTr("no listado: solo con el enlace")
             : p === "private" ? qsTr("privado: con el enlace no se entra") : ""
    }
    /// La placa la puso esta ventana: al dejar de salir se saca, que no tape lo que se grabe después.
    property bool placaPropia: false
    onEnVivoChanged: {
        if (enVivo) return
        if (placaPropia && placaPorque === "") placa(false)
        placaPropia = false
        abrirMicros()
        esperando = null
    }
    function placa(si, texto, calla) { placaPropia = si; Studio.salidas.placaUi(si, texto || "", "", 600, calla ? "bajar" : "mantener") }
    // --- La espera con una escena del oficio ---------------------------------------------------
    Instantiator {
        id: canales
        model: Studio.mixer
        delegate: QtObject { required property string name; required property bool muted }
    }
    function esperar() {
        // «Lo que suena en…» (el juego, la música de la computadora) también es una entrada, pero no un micrófono.
        const micros = calla.checked ? Array.from(Studio.inputs.audioInputs).filter(e => !String(e.tecnico || "").startsWith("loopback:")).map(e => e.name) : []
        const cerrados = []
        for (let i = 0; i < canales.count; ++i) {
            const c = canales.objectAt(i)
            if (c && !c.muted && micros.includes(c.name)) cerrados.push(c.name)
        }
        for (const n of cerrados) Studio.mixer.setMuted(n, true)
        esperando = { escena: Studio.currentScene === escenaEspera ? "" : Studio.currentScene, cerrados: cerrados,
                      en: escenaEspera, puesta: Studio.currentScene === escenaEspera }
        if (Studio.currentScene !== escenaEspera) Studio.escenas.takeScene(escenaEspera)
    }
    /// Salir de la escena de espera por otro camino (la tecla, el asistente, el teléfono, «Pausa»)
    /// NO abre los micrófonos que cerró la espera: puede ser otra escena que tampoco debe oírse
    /// (la pausa), y abrirlos solos dejaba oír lo de antes de empezar. Siguen cerrados hasta
    /// «Empezar de verdad», y se avisa.
    readonly property string alAire: Studio.currentScene
    onAlAireChanged: Qt.callLater(mirarEspera)
    function mirarEspera() {
        if (!esperando) return
        if (Studio.currentScene === esperando.en) { esperando.puesta = true; return }
        // Todavía no llegó a ponerse, o le cambiaron el nombre: se sigue esperando.
        if (!esperando.puesta || !Array.from(Studio.escenas.nombres).includes(esperando.en)) return
        if (esperando.cerrados.length === 0) { esperando = null; return }
        if (esperando.fuera) return
        esperando = Object.assign({}, esperando, { fuera: true })
        Studio.notify(qsTr("Se cambió de escena durante la espera: los micrófonos que cerró siguen cerrados. Se abren con «Empezar de verdad»."), "warning")
    }
    function abrirMicros() { if (esperando) for (const n of esperando.cerrados) Studio.mixer.setMuted(n, false) }
    /// «Empezar de verdad»: se va la placa, o vuelve la escena de antes con los micrófonos abiertos.
    function deVerdad() {
        if (conPlaca) placa(false)
        if (esperando) {
            abrirMicros()
            // Si ya la cambiaron a mano, queda la que eligieron.
            if (esperando.escena !== "" && Studio.currentScene === escenaEspera) Studio.escenas.takeScene(esperando.escena)
            esperando = null
        }
        close()
    }
    /// Los que se van a ver sin que nadie lo haya decidido acá: públicos, o de los que no se sabe
    /// (los pudieron crear o cambiar en la página de la plataforma, o el asistente).
    function aLaVistaDe(lista) {
        return lista.filter(d => !d.activo && (d.plataforma === "youtube" || d.plataforma === "facebook") && (d.privacidad === "public" || d.privacidad === ""))
    }
    /// Hace salir a los de `lista`; si alguno sale público, antes pregunta (salvo que en este oficio
    /// sea lo normal).
    function conCuidado(lista, hacer) {
        const aLaVista = aLaVistaDe(lista)
        if (nuevoVivo.avisoPublico === "" || aLaVista.length === 0) { hacer(); return }
        const publicos = aLaVista.every(d => d.privacidad === "public")
        ApplicationWindow.window.confirm({
            title: publicos ? qsTr("¿Salir en público?") : qsTr("¿Salir sin saber quién lo ve?"),
            text: aLaVista.map(d => d.nombre).join(", ") + ". " + (publicos ? nuevoVivo.avisoPublico : qsTr("La plataforma no dijo quién puede ver el vivo: podría ser público.")),
            accept: qsTr("Salir igual"), reject: qsTr("Cancelar"), action: hacer })
    }
    /// Los «‹…›» de la plantilla que nadie completó y se están viendo en la imagen, por gráfico.
    function sinCompletar() {
        const l = []
        for (const f of Array.from(Studio.rotulador.fuentes || [])) {
            if (!f.escenaAlAire || !(f.enAire || f.reproduciendo)) continue
            for (const c in f.valores)
                for (const t of String(f.valores[c]).match(/‹[^›]*›/g) || []) if (!l.includes(t)) l.push(t)
        }
        return l
    }
    /// Antes de que se vea la imagen: si quedó algo sin completar, pregunta.
    function conTextos(hacer) {
        const l = sinCompletar()
        if (l.length === 0) { hacer(); return }
        ApplicationWindow.window.confirm({
            title: qsTr("Quedaron textos sin completar"),
            text: qsTr("En la imagen se lee %1. Se va a ver así.").arg(l.slice(0, 4).join(", ")),
            accept: qsTr("Salir igual"), reject: qsTr("Volver y completarlos"), action: hacer })
    }
    function empezar() {
        if (placaPorque === "") {
            if (espera.checked && escenaEspera === "") placa(true, textoEspera.text, calla.checked)
            else if (conPlaca) placa(false)
            if (espera.checked && escenaEspera !== "") esperar()
        }
        if (vaPrincipal) Studio.emision.startStreaming("", "")
        for (const d of van) if (!d.activo) Studio.emision.iniciarDestinoUi(d.uid)
        if (grabar.checked && faltaGrabar === "" && !Studio.aire.recording) Studio.emision.toggleRecording()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    padding: 20
    width: Math.min(640, parent ? parent.width - 40 : 640)
    height: Math.min(implicitHeight, parent ? parent.height - 40 : implicitHeight)
    background: Rectangle { color: Theme.panel; radius: Theme.radiusSmall; border.color: Theme.glassBorder }
    onOpened: {
        elegidos = ({})
        espera.checked = datos.conEspera !== false
        textoEspera.text = datos.espera || qsTr("Ya empezamos")
        calla.checked = callaVivo.checked = datos.calla === true
        grabar.checked = datos.grabar === true && faltaGrabar === ""
        vivos.revisarUi() // quién ve cada vivo y cuál ya terminó
    }

    DialogoVivo { id: nuevoVivo; salida: "principal"; datos: dlg.datos; plataformas: dlg.plataformas }
    DialogoDestino { id: nuevoDestino }

    component Nota: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12 }

    contentItem: ScrollView {
        id: rollo
        contentWidth: availableWidth
        implicitHeight: cuerpo.implicitHeight
        clip: true
        ColumnLayout {
            id: cuerpo
            width: rollo.availableWidth
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight
                    text: !dlg.enVivo ? qsTr("Salir en vivo")
                          : dlg.conPlaca ? qsTr("En vivo, con la placa puesta")
                          : dlg.esperando && dlg.esperando.fuera ? qsTr("En vivo, con los micrófonos de la espera cerrados")
                          : dlg.esperando ? qsTr("En vivo, con la escena de espera")
                          : qsTr("En vivo hace %1").arg(Theme.cronometro(Studio.aire.enVivoDesdeMs, Reloj.ahora))
                    color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.DemiBold }
                }
                GlassButton { compact: true; text: qsTr("Cerrar"); onClicked: dlg.close() }
            }

            // --- Adónde sale ---------------------------------------------------------------
            Repeater {
                model: dlg.filas
                delegate: RowLayout {
                    id: fila
                    required property var modelData
                    readonly property var d: modelData
                    Layout.fillWidth: true
                    spacing: 8
                    CheckBox {
                        visible: !fila.d.activo && !fila.d.terminado
                        enabled: fila.d.choque === ""
                        checked: dlg.tildado(fila.d)
                        onToggled: dlg.elegir(fila.d.uid, checked)
                        Accessible.name: fila.d.nombre
                    }
                    Rectangle {
                        visible: fila.d.activo
                        Layout.leftMargin: 8; Layout.rightMargin: 8
                        width: 12; height: 12; radius: 6
                        color: fila.d.estado === "en_vivo" ? Theme.live : Theme.amber
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: fila.d.nombre
                               color: fila.d.terminado ? Theme.textFaint : Theme.text; font.pixelSize: 14 }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: fila.d.choque !== "" ? fila.d.choque
                                  : fila.d.terminado ? qsTr("Ya terminó: agregá el de hoy.")
                                  : [fila.d.cuentaNombre, fila.d.activo ? fila.d.estadoTexto : "", fila.d.activo ? fila.d.saludTexto : "",
                                     dlg.quienLoVe(fila.d.privacidad)].filter(t => t !== "").join(" · ")
                            visible: text !== ""
                            color: fila.d.choque !== "" || fila.d.reconectando ? Theme.amber : Theme.textDim; font.pixelSize: 12
                        }
                    }
                    GlassButton { compact: true; visible: fila.d.enlace !== "" && !fila.d.terminado; text: qsTr("Copiar enlace")
                                  onClicked: { Studio.copiar(fila.d.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") } }
                    GlassButton { compact: true; visible: dlg.enVivo && !fila.d.activo && !fila.d.terminado; text: qsTr("Sumar")
                                  onClicked: { const id = fila.d.uid; dlg.conCuidado([fila.d], () => Studio.emision.iniciarDestinoUi(id)) } }
                    GlassButton { compact: true; visible: !fila.d.activo; text: qsTr("Quitar"); onClicked: Studio.emision.borrarDestinoUi(fila.d.uid) }
                }
            }
            RowLayout {
                visible: dlg.hayPrincipal && !dlg.enVivo || Studio.aire.streaming
                Layout.fillWidth: true
                CheckBox { visible: !Studio.aire.streaming; checked: dlg.vaPrincipal; onToggled: dlg.elegir("_principal", checked)
                           Accessible.name: qsTr("El servidor de siempre") }
                Rectangle { visible: Studio.aire.streaming; Layout.leftMargin: 8; Layout.rightMargin: 8; width: 12; height: 12; radius: 6
                            color: Studio.aire.reconnecting ? Theme.amber : Theme.live }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("El servidor de siempre · %1").arg(Studio.streamServer); color: Theme.text; font.pixelSize: 14 }
            }
            Nota {
                visible: dlg.filas.length === 0 && !dlg.hayPrincipal
                text: dlg.plataformas.length > 0 ? qsTr("Todavía no hay adónde salir. Agregá el vivo de una cuenta, o un servidor con su clave.")
                                                 : qsTr("Todavía no hay adónde salir. Agregá un servidor con su clave.")
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: dlg.plataformas
                    delegate: GlassButton {
                        required property string modelData
                        compact: true; text: qsTr("+ %1").arg(dlg.nombres[modelData])
                        onClicked: { nuevoVivo.plataforma = modelData; nuevoVivo.cuenta = "principal"; nuevoVivo.open() }
                    }
                }
                GlassButton { compact: true; text: qsTr("+ Otro (servidor y clave)"); onClicked: nuevoDestino.open() }
            }
            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.glassBorder }
            Loader {
                active: dlg.datos.caras === true
                visible: active
                Layout.fillWidth: true
                Component.onCompleted: if (active) setSource("../interfaces/trabajo/Rostros.qml", { compacto: true, elegir: true })
            }

            SubtitulosDelVivo { visible: hayVoz; compacto: true; habla: dlg.datos.habla || ""; Layout.fillWidth: true }

            // --- Antes: con qué empieza ------------------------------------------------------
            ColumnLayout {
                visible: !dlg.enVivo
                Layout.fillWidth: true
                spacing: 6
                Nota { visible: text !== ""; color: Theme.amber; text: dlg.falta }
                Nota { visible: text !== ""; color: Theme.amber; text: dlg.placaPorque }
                RowLayout {
                    visible: dlg.placaPorque === ""
                    Layout.fillWidth: true
                    CheckBox { id: espera; text: dlg.escenaEspera !== "" ? qsTr("Empezar con la escena «%1»").arg(dlg.escenaEspera) : qsTr("Empezar con la placa de espera") }
                    TextField { id: textoEspera; visible: dlg.escenaEspera === ""; Layout.fillWidth: true; enabled: espera.checked; Accessible.name: qsTr("Texto de la placa") }
                }
                CheckBox { id: calla; visible: espera.checked && dlg.placaPorque === ""; Layout.leftMargin: 24
                           text: dlg.escenaEspera !== "" ? qsTr("Con los micrófonos cerrados") : qsTr("Que tampoco se oiga nada") }
                CheckBox { id: grabar; visible: !Studio.aire.recording; enabled: dlg.faltaGrabar === ""; text: qsTr("Grabar también") }
                Nota { visible: !Studio.aire.recording && text !== "" && text !== dlg.falta; Layout.leftMargin: 24; color: Theme.amber; text: dlg.faltaGrabar }
                Nota { Layout.bottomMargin: 8
                       visible: dlg.placaPorque === ""
                       text: !espera.checked ? qsTr("Se va a ver enseguida: %1").arg(Studio.currentScene)
                             : dlg.escenaEspera !== "" ? (calla.checked ? qsTr("Al empezar de verdad se vuelven a abrir.")
                                                                        : qsTr("Los micrófonos quedan abiertos: se va a oír lo que se hable."))
                             : calla.checked ? qsTr("La placa tapa la imagen y el sonido hasta que empieces de verdad.")
                             : qsTr("La placa tapa la imagen, no el sonido: dejá los micrófonos cerrados hasta empezar de verdad.") }
                GlassButton {
                    Layout.fillWidth: true; implicitHeight: 50
                    active: true; activeColor: Theme.live
                    enabled: dlg.falta === "" && (dlg.van.length > 0 || dlg.vaPrincipal)
                    text: espera.checked || dlg.placaPorque !== "" ? qsTr("Empezar la señal") : qsTr("Salir en vivo ahora")
                    // Tapado, los textos sin completar todavía no se ven: se pregunta al empezar de verdad.
                    onClicked: espera.checked || dlg.placaPorque !== "" ? dlg.conCuidado(dlg.van, dlg.empezar) : dlg.conTextos(() => dlg.conCuidado(dlg.van, dlg.empezar))
                }
            }

            // --- En vivo ---------------------------------------------------------------------
            ColumnLayout {
                visible: dlg.enVivo
                Layout.fillWidth: true
                spacing: 8
                Nota {
                    text: dlg.placaPorque !== "" ? dlg.placaPorque
                          : dlg.esperando && dlg.esperando.fuera ? qsTr("Los micrófonos que cerró la espera siguen cerrados. Cuando esté todo listo, empezá de verdad.")
                          : dlg.esperando ? qsTr("El público ve la escena de espera, con unos segundos de atraso. Cuando esté todo listo, empezá de verdad.")
                          : dlg.conPlaca ? qsTr("El público ve la placa, con unos segundos de atraso. Cuando esté todo listo, empezá de verdad.")
                                       : qsTr("Si algo se pone amarillo, no cortes: vuelve a conectar solo.")
                }
                Nota { visible: dlg.retardo > 0; text: qsTr("Lo que pasa sale %1 s después, más lo que tarda la plataforma.").arg(dlg.retardo) }
                GlassButton {
                    visible: (dlg.conPlaca || !!dlg.esperando) && dlg.placaPorque === ""
                    Layout.fillWidth: true; implicitHeight: 50
                    active: true; activeColor: Theme.live
                    text: qsTr("Empezar de verdad")
                    onClicked: dlg.conTextos(dlg.deVerdad)
                }
                RowLayout {
                    Layout.fillWidth: true
                    ComboBox { id: otraPlaca; Layout.fillWidth: true; visible: !dlg.conPlaca; editable: true; model: Studio.salidas.textosPlaca
                               Accessible.name: qsTr("Texto de la placa") }
                    GlassButton { visible: !dlg.conPlaca; text: qsTr("Poner la placa"); onClicked: dlg.placa(true, otraPlaca.editText, callaVivo.checked) }
                    CheckBox { id: callaVivo; visible: !dlg.conPlaca; text: qsTr("Sin sonido") }
                    Item { Layout.fillWidth: true; visible: dlg.conPlaca }
                    GlassButton { text: qsTr("Terminar"); onClicked: ApplicationWindow.window.confirmStopStream() }
                }
            }
        }
    }
}
