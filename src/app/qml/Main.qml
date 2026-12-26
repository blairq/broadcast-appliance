// La interfaz del operador: el riel de navegación con todas las páginas y la barra del
// asistente. Lo común a cualquier interfaz (avisos, confirmaciones, alarma, ventanas,
// monitores, cierre) está en Marco.qml.
// Solo presentacion: todo el estado y los comandos vienen del singleton Studio.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "controls"

Marco {
    id: win
    page: 0
    function showPage(i) { page = i }
    /// Con el contexto de la página que está a la vista ya puesto: es lo que usan los botones
    /// de las páginas (por ejemplo los de un gráfico) para no tener que armarlo cada uno.
    function pedirAlAsistente(texto) { if (barraIA.item) barraIA.item.mandar(texto) }

    /// Cuántas páginas (en orden) ya se pidieron en segundo plano (ver `paginas`).
    property int precargadas: 0
    Timer {
        id: precarga
        // Arranca cuando la interfaz ya se ve; una página cada 150 ms.
        interval: 150
        repeat: true
        // (Apagable en Configuración → Módulos: cada página se arma recién al abrirla.)
        running: Studio.modulos.precargar && win.visible && win.precargadas < win.paginas.length
        onTriggered: win.precargadas++
    }
    // Al cerrar, lo que se estaba creando en segundo plano se cancela ANTES de que se
    // destruya el motor de QML: si no, el motor se iba con páginas a medio crear
    // («There are still N items in the process of being created at engine destruction»).
    // Pasa sobre todo si se cierra apenas arrancó (la precarga recién empieza).
    // Se TERMINA de crear (pasar a sincrónico completa lo que estaba a medias) en vez de
    // apagar el Loader: apagarlo destruye objetos a medio construir, y un menú con submenú
    // a medio armar tiraba la app al soltar el submenú (QQuickMenuPrivate::setParentMenu).
    Connections {
        target: Qt.application
        function onAboutToQuit() {
            precarga.stop()
            for (let i = 0; i < paginasCreadas.count; ++i) {
                const l = paginasCreadas.itemAt(i)
                if (l && l.status === Loader.Loading) l.asynchronous = false
            }
        }
    }
    // Modo en vivo: las páginas protegidas piden escribir CONFIRMAR (con un motivo) para entrar.
    property int paginaPermitida: 0
    onPageChanged: {
        // La página de un módulo apagado no existe en esta corrida (Configuración → Módulos).
        if (page < 0 || Studio.riel.paginasApagadas.indexOf(page) >= 0) {
            page = paginaPermitida
            win.toast(qsTr("Esa sección está apagada en este equipo (Configuración → Módulos)"), "info")
            return
        }
        const id = (Studio.riel.idPorPagina[page] ?? "")
        if (Studio.app.paginasBloqueadas.indexOf(id) >= 0) {
            desbloqueo.pagina = page
            desbloqueo.idPagina = id
            page = paginaPermitida
            desbloqueo.open()
        } else {
            paginaPermitida = page
        }
    }
    Dialog {
        id: desbloqueo
        property int pagina: 0
        property string idPagina: ""
        // La palabra que hay que escribir sale en el idioma del operador (se compara con ella misma).
        readonly property string palabra: qsTr("CONFIRMAR", "palabra que se escribe para entrar a una página protegida")
        anchors.centerIn: parent
        width: 440
        modal: true
        title: qsTr("Estamos en vivo")
        onOpened: { confirmarF.text = ""; motivoF.text = ""; confirmarF.forceActiveFocus() }
        contentItem: ColumnLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("«%1» tiene cosas que pueden cortar el aire. Para entrar escribí %2 y por qué (queda en el registro).")
                      .arg((Studio.riel.tituloPorPagina[desbloqueo.pagina] ?? "")).arg(desbloqueo.palabra)
                color: Theme.text; font.pixelSize: 13
            }
            TextField { id: confirmarF; Layout.fillWidth: true; placeholderText: desbloqueo.palabra; color: Theme.text }
            TextField { id: motivoF; Layout.fillWidth: true; placeholderText: qsTr("Motivo (p. ej. cambiar la conferencia de los invitados)"); color: Theme.text }
            RowLayout {
                Item { Layout.fillWidth: true }
                GlassButton { compact: true; text: qsTr("Cancelar"); onClicked: desbloqueo.close() }
                GlassButton {
                    compact: true; text: qsTr("Entrar"); active: true
                    enabled: confirmarF.text.trim().toUpperCase() === desbloqueo.palabra.toUpperCase() && motivoF.text.trim().length >= 3
                    onClicked: {
                        Studio.app.desbloquearPagina(desbloqueo.idPagina, motivoF.text.trim())
                        desbloqueo.close()
                        win.page = desbloqueo.pagina
                    }
                }
            }
        }
    }

    // --- Paginas ------------------------------------------------------------------
    // --- El lugar que ocupa la barra de navegacion -----------------------------
    // Todo lo que flota sobre las paginas (el zocalo del asistente, la barra
    // del operador, los avisos, las pildoras de estado) tiene que esquivarla.
    // Antes cada uno lo resolvia por su cuenta —uno anclaba a `rail.right`,
    // otro tenia un 92 escrito a mano— y eso solo funcionaba con la barra a la
    // izquierda y de 64 px: al moverla, el zocalo del asistente se aplastaba
    // hasta desaparecer. Ahora salen todos de estas cuatro cuentas.
    readonly property real rielLugar: Studio.riel.grosor + 28
    libreIzq: Studio.riel.posicion === "izquierda" ? rielLugar : 0
    libreDer: Studio.riel.posicion === "derecha" ? rielLugar : 0
    libreArr: Studio.riel.posicion === "arriba" ? rielLugar : 0
    libreAba: Studio.riel.posicion === "abajo" ? rielLugar : 0

    /// Cuanto margen tiene que dejar cada pagina a la izquierda. Con el riel a
    /// la izquierda, el riel FLOTA sobre ese margen; en los otros lados el
    /// lugar ya lo reserva el StackLayout y la pagina solo deja un aire.
    readonly property real insetPagina: win.libreIzq > 0 ? win.libreIzq : 14

    StackLayout {
        id: paginas
        anchors.fill: parent
        // Le deja lugar al zocalo del asistente: si no, la barra taparia el
        // ultimo control de cada pagina justo cuando hace falta apretarlo.
        anchors.bottomMargin: (barraIA.visible ? barraIA.height + 14 : 0) + win.libreAba
        // A la izquierda el riel FLOTA sobre el margen que cada pagina ya deja
        // (su `leftInset`); en los otros tres lados hay que reservarle lugar de
        // verdad, porque ahi las paginas no dejan nada.
        anchors.topMargin: win.libreArr + win.libreAlarma
        anchors.rightMargin: win.libreDer
        currentIndex: win.page
        // Las páginas, CUANDO HACEN FALTA. Antes se creaban las 27 al arrancar
        // (la mitad de lo que tardaba la interfaz en aparecer) y cada cambio de
        // datos repintaba también las que nadie miraba. Ahora se crea la que se
        // ve; las demás se van creando de a una, en segundo plano y de a pedazos
        // (asynchronous: no traban), y una que se abre antes de tiempo se crea
        // en el momento. Una vez creada queda: conserva lo que se escribió.
        // El orden es el de `paginas` de Marco.qml (= el índice de cada página).
        Repeater {
            id: paginasCreadas
            model: win.paginas.length
            delegate: Loader {
                id: lugar
                required property int index
                // El StackLayout (Qt 6.6) solo le da tamaño a la que se ve: las que se
                // precargan quedaban en 0×0, sus layouts se armaban con ancho 0 o negativo
                // («polish loop») y se rehacían enteras al mostrarlas.
                width: paginas.width
                height: paginas.height
                readonly property bool actual: paginas.currentIndex === index
                property bool pedida: actual
                onActualChanged: if (actual) pedida = true
                active: Studio.riel.paginasApagadas.indexOf(index) < 0 && (pedida || win.precargadas > index)
                // La que se está mirando, ya (si estaba a medio crear, se termina ya).
                asynchronous: !actual
                sourceComponent: active ? win.componenteDePagina(index) : null
                onLoaded: item.leftInset = Qt.binding(() => win.insetPagina)
            }
        }
    }

    // --- Riel de navegacion (vidrio flotante) ---------------------------------------
    // Vive en controls/RielNavegacion.qml: ocupaba un tercio de este archivo, y
    // ahora que ademas se abre en arbol no entraba mas. Aca solo se lo coloca y
    // se lo escucha.
    //
    // Abierto FLOTA sobre la pagina y no la corre: el lugar que se le reserva
    // (`rielLugar`, mas arriba) sale del grosor CERRADO, a proposito.
    RielNavegacion {
        id: rail
        paginaActual: win.page
        onElegida: (pagina) => win.page = pagina
        onSacada: (pagina, titulo) => win.sacarAVentana(pagina, titulo)
    }

    // --- El zocalo para hablarle al asistente, en todas las paginas ------------------
    // El contexto se arma ACA porque es el unico lugar que sabe que pagina
    // esta a la vista y puede leer de los Studio.* que esta mirando el
    // operador. Sin contexto, «achicalo un poco» no quiere decir nada.
    function contextoDePagina(i) {
        // Tras un corte de luz la línea de tiempo vuelve en HOLD y pregunta qué está
        // pasando: lo que se dicte o escriba acá es esa respuesta, esté donde esté.
        const r = Studio.evento.corridaVm.retoma
        const corte = r && r.activa
            ? qsTr("Volvió la luz en medio del evento y la línea de tiempo está en HOLD: lo que te cuento es qué está pasando. Pasalo con linea_retomar, proponé cómo seguir (linea_editar o linea_ajustar con probar) y soltá con linea_soltar cuando lo confirme. ")
            : ""
        return corte + contextoPropio(i)
    }
    function contextoPropio(i) {
        switch (i) {
        case 0: return qsTr("Estoy en el Dashboard, mirando el programa y las salidas.")
        case 1: return qsTr("Estoy en Escenas y fuentes. La escena al aire es «%1».").arg(Studio.currentScene)
        case 2: return qsTr("Estoy en la Conferencia (lobby, invitados y chat).")
        case 3: return qsTr("Estoy en la página de YouTube (cuenta, videos y vivos).")
        case 4: return qsTr("Estoy en la página de Twitch.")
        case 5: return qsTr("Estoy en la página de Facebook.")
        case 6: return qsTr("Estoy en Configuración.")
        case 8: return qsTr("Estoy en Entradas de video (cámaras, capturadoras y red).")
        case 9: return qsTr("Estoy en Audio, en el patchbay de modulos por fuente.")
        case 10: return Studio.evento.guionVm.abierto
                        ? qsTr("Estoy en el Guion del evento «%1».").arg(Studio.evento.guionVm.abierto)
                        : qsTr("Estoy en el Guion del evento, sin ningún evento abierto.")
        case 11: return Studio.grafico.abierto !== ""
                        ? (Studio.grafico.declarativo
                           ? qsTr("Estoy en el editor de Gráficos, editando «%1» (declarativo: se edita su descripción en grafico.json).").arg(Studio.grafico.abierto)
                           : qsTr("Estoy en el editor de Gráficos, editando «%1» (QML escrito a mano).").arg(Studio.grafico.abierto))
                        : qsTr("Estoy en el editor de Gráficos, sin ninguno abierto.")
        case 12: return qsTr("Estoy en Rotulos. La escena al aire es «%1».").arg(Studio.rotulador.escena)
        case 13: return qsTr("Estoy en el visor del Registro.")
        }
        return ""
    }

    // Los pedidos ya escritos de cada pagina: lo que uno va a querer pedir
    // estando ahi. Son los que antes vivian adentro de cada pagina.
    function sugerenciasDePagina(i) {
        switch (i) {
        case 0: return [ { t: qsTr("¿Como venimos?"), p: qsTr("Decí en dos líneas cómo está todo ahora: aire, grabación, conferencia y alertas.") },
                         { t: qsTr("Revisar antes de salir"), p: qsTr("Revisa todo lo que conviene mirar antes de salir al aire y deci que esta mal.") } ]
        case 1: return [ { t: qsTr("Escena nueva"), p: qsTr("Arma una escena nueva parecida a la que esta al aire y deci como te quedo.") },
                         { t: qsTr("¿Que hay en esta escena?"), p: qsTr("Deci que fuentes tiene la escena al aire y para que sirve cada una.") } ]
        case 2: return [ { t: qsTr("¿Quien esta?"), p: qsTr("Deci quien esta conectado en la conferencia, quien espera y quien esta al aire.") },
                         { t: qsTr("Pasar al que sigue"), p: qsTr("Pone al aire al siguiente de la cola de oradores.") } ]
        case 9: return [ { t: qsTr("Se escucha mal"), p: qsTr("Mira los niveles de audio y deci que fuente esta mal y que le harias.") } ]
        case 10: return [ { t: qsTr("Revisar el guion"), p: qsTr("Revisa el guion y deci que le falta a cada cue para poder correrlo.") },
                          { t: qsTr("¿Como vamos de tiempo?"), p: qsTr("Deci como vamos de tiempo contra lo previsto.") } ]
        case 11: return [ { t: qsTr("Que entre más rápido"), p: qsTr("Hace que entre más rápido, alrededor de 300 ms.") },
                          { t: qsTr("Mas chico"), p: qsTr("Achicalo un 20 % sin que el texto quede apretado.") },
                          { t: qsTr("Probar un nombre largo"), p: qsTr("Probalo con un nombre bien largo y fijate si se sale de la caja.") },
                          { t: qsTr("Proponer botones"), p: qsTr("Proponé los botones («acciones») de este gráfico y escribilos en su grafico.json: cada uno con título corto, ícono de un carácter y prompt redactado como se lo pediría el operador en vivo.") } ]
        case 12: return [ { t: qsTr("Poner al que habla"), p: qsTr("Pone en el zocalo de esta escena el nombre y el cargo del que esta al aire, y sacalo al aire.") },
                          { t: qsTr("Que se mantenga solo"), p: qsTr("Ata este rotulo al orador que este al aire, para que se actualice solo cuando cambie.") } ]
        case 13: return [ { t: qsTr("¿Que se rompio?"), p: qsTr("Mira el registro y deci que fallo, cuando y por que. Empeza por los avisos y errores.") },
                          { t: qsTr("Mas detalle"), p: qsTr("Bajá el nivel de registro a depuración así queda más detalle de lo que viene.") } ]
        }
        return []
    }

    Loader {
        id: barraIA
        // Sin el módulo del asistente no hay barra: ni se crea.
        active: Studio.modulos.prendidos.asistente
        // En la pestaña del Asistente no va: ahi esta el chat de verdad, con
        // su configuracion, y dos cajas para lo mismo confunden.
        visible: active && win.page !== 7
        // A la VENTANA, no a la barra: anclarlo a `rail.right` funcionaba solo
        // con la barra a la izquierda; con la barra a la derecha o arriba,
        // `rail.right` es el borde de la ventana y el zocalo se aplastaba
        // hasta desaparecer.
        anchors {
            left: parent.left; right: parent.right; bottom: parent.bottom
            leftMargin: win.libreIzq + 20
            rightMargin: win.libreDer + 20
            bottomMargin: win.libreAba + 14
        }
        sourceComponent: BarraAsistente {
            contexto: win.contextoDePagina(win.page)
            sugerencias: win.sugerenciasDePagina(win.page)
            onMandado: (texto) => win.toast(qsTr("Pedido mandado. La respuesta aparece en el Asistente."), "info")
        }
    }

    // --- Estado de emision, visible en todas las paginas ------------------------------
    // Va en la franja libre de arriba (las paginas arrancan en y = 18 o mas): no
    // tapa ningun control. El Dashboard ya trae sus pildoras en el encabezado.
    Item {
        visible: win.page !== 0
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter
                  topMargin: win.libreArr + win.libreAlarma + 1 }
        z: 50
        width: airState.width
        height: airState.height
        // Un clic en el estado de emisión vuelve al Dashboard (debajo de la fila: la
        // pastilla IA tiene su propio clic).
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: win.page = 0 }
        Row {
            id: airState
            spacing: 8
            // Al aire = sale algo (Studio.aire.alAire): lo mismo que miran la PTZ, las
            // alertas y los candados. Solo grabando también cuenta, y lo dice.
            // Reconectando gana: la salida sigue activa, pero no esta llegando nada
            // y el operador tiene que saberlo.
            StatusPill {
                height: 16
                text: Studio.aire.reconnecting ? qsTr("RECONECTANDO")
                      : Studio.aire.transmitiendo ? (Studio.aire.streaming ? qsTr("AL AIRE  %1").arg(Theme.cronometro(Studio.aire.transmiteDesdeMs, Reloj.ahora)) : qsTr("AL AIRE"))
                      : Studio.aire.alAire ? (Studio.aire.recording ? qsTr("AL AIRE · GRABANDO  %1").arg(Theme.cronometro(Studio.aire.grabaDesdeMs, Reloj.ahora)) : qsTr("AL AIRE · GRABANDO"))
                      : qsTr("FUERA DEL AIRE")
                dot: Studio.aire.reconnecting ? Theme.amber : Theme.live
                on: Studio.aire.alAire || Studio.aire.reconnecting
                pulse: true
                ToolTip.visible: pillMa.containsMouse
                ToolTip.text: Studio.aire.outputProblem !== "" ? Studio.aire.outputProblem
                              : Studio.aire.alAire ? qsTr("Sale el programa: la PTZ de una cámara que se ve pide confirmar y las páginas protegidas, %1.").arg(desbloqueo.palabra)
                              : qsTr("No sale nada (ni transmisión ni grabación): se puede mover y tocar todo sin avisos de aire.")
                MouseArea { id: pillMa; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
            }
            StatusPill { height: 16; visible: Studio.aire.recording && Studio.aire.transmitiendo; text: qsTr("REC  %1").arg(Theme.cronometro(Studio.aire.grabaDesdeMs, Reloj.ahora)); dot: Theme.accent; pulse: true }
            // En las otras páginas, solo si algo de la IA no anda.
            PastillaIA { height: 16; visible: total > 0 }
        }
    }

    // --- Reloj del orador al aire (modo oradores), visible en todas las paginas ------
    // Debajo de la franja del estado de emision, para no taparla.
    OnAirTimer {
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter
                  topMargin: win.libreArr + win.libreAlarma + 20 }
        z: 50
        onClicked: win.page = 2
    }
}
