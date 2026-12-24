// La puesta en marcha: lo que se hace una vez, para que después ande solo. Cada punto dice si está
// hecho mirando el programa, no una tilde que se olvida; lo que el programa no puede mirar, lo dice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var sis: Studio.system
    readonly property var arranque: sis.inicio || ({})
    readonly property var aparatos: Studio.controlWeb ? Studio.controlWeb.aparatos : []
    readonly property var teles: v ? Array.from(v.pantallas) : []
    readonly property string direccion: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento.remoto || "" : ""
    /// La carta lleva su lugar (&l=): con otro lugar abierto en esta computadora, el cliente no ve los precios de ese otro.
    readonly property string carta: direccion === "" || !v || !v.lugar ? direccion
        : direccion.replace(/(#.*)?$/, (resto) => (direccion.split("#")[0].indexOf("?") >= 0 ? "&" : "?") + "l=" + encodeURIComponent(v.lugar) + (resto || ""))
    readonly property bool hayPrecios: !!v && Array.from(v.listas).some(l => l.items.length > 0)
    readonly property var estados: v ? v.privado.teles : ({})
    function anda(t) { return !!estados[t.id] && ["anda", "espera"].includes(estados[t.id].estado) }
    readonly property bool todasAndan: teles.length > 0 && teles.every(anda)
    // Los plugins de este sistema (versiones/senaletica/plugins): se copian la primera vez que se usan; apagados, no corren.
    readonly property var plugins: Studio.modulos.prendidos.plugins ? Studio.plugins : null
    readonly property var instalados: plugins ? Array.from(plugins.lista) : []
    /// La configuración de cada uno que ya está: {id: {…}}.
    property var configs: ({})
    onInstaladosChanged: {
        const c = {}
        for (const id of ["precios-planilla", "avisar-afuera", "mis-locales", "cartel-emergencia"])
            if (instalados.some(p => p.id === id)) c[id] = JSON.parse(plugins.configTexto(id))
        configs = c
    }
    function hay(id) { return !!plugins && (instalados.some(p => p.id === id) || Array.from(plugins.ejemplos).some(e => e.ejemplo === id)) }
    function corre(id) { return instalados.some(p => p.id === id && p.estado === "corriendo") }
    function valor(id) { return plugins && plugins.valores[id] ? plugins.valores[id] : ({}) }
    /// Lo configura y lo prende (o lo apaga). "" o el error.
    function usar(id, config, prendido) {
        if (!instalados.some(p => p.id === id) && !plugins.copiarEjemplo(id, id)) return qsTr("No se pudo prender.")
        const c = Object.assign(JSON.parse(plugins.configTexto(id)), config), e = plugins.guardarConfig(id, JSON.stringify(c))
        if (e === "") { configs = Object.assign({}, configs, { [id]: c }); plugins.prender(id, prendido) }
        return e
    }
    readonly property string nombreDelLugar: { const c = Studio.configuraciones ? Array.from(Studio.configuraciones.lista).find(x => x.activa) : null; return c ? c.nombre : "" }

    readonly property bool provisorio: !!Studio.enlaces && Studio.enlaces.provisorio === true
    readonly property string enlacePlanilla: configs["precios-planilla"] ? configs["precios-planilla"].enlace || "" : ""
    readonly property string localPlanilla: configs["precios-planilla"] ? configs["precios-planilla"].local || "" : ""
    readonly property var planilla: v ? v.privado.planilla : null
    readonly property bool leePlanilla: enlacePlanilla !== "" && corre("precios-planilla") && !!planilla && planilla.estado === "bien"
    readonly property string diceLaPlanilla: {
        if (enlacePlanilla === "") return qsTr("Para varios locales: los precios se cambian una vez en una planilla compartida y cada local los toma solo.")
        if (!corre("precios-planilla")) return qsTr("La lectura está parada. Las teles siguen con los últimos precios.")
        if (!planilla) return qsTr("Leyendo la planilla…")
        const que = { bien: qsTr("Leída: %1. Productos: %2.").arg(cuando(planilla.leidaMs)).arg(planilla.productos),
                      enlace: qsTr("Ese enlace no es de una planilla. Copialo de nuevo desde «Compartir»."),
                      permiso: qsTr("La planilla no está compartida. En «Compartir», elegí que la pueda ver cualquiera que tenga el enlace."),
                      red: qsTr("No se pudo leer: falta internet o la planilla no contesta. Las teles siguen con los últimos precios."),
                      grande: qsTr("Esa planilla es demasiado grande para ser una lista de precios."),
                      columnas: qsTr("Falta el encabezado: la planilla necesita una columna «Producto» y una «Precio»."),
                      vacia: qsTr("La planilla no tiene ningún producto con precio."),
                      local: planilla.detalle ? qsTr("Falta decir cuál es este local, o no está escrito como en la columna «Local» de la planilla (figuran: %1). Hasta que se corrija no se toma ningún precio.").arg(planilla.detalle)
                                              : qsTr("Ningún renglón de la planilla es de este local. Fijate cómo está escrito en la columna «Local».") }
        const mas = planilla.estado !== "bien" ? qsTr("Así desde %1.").arg(cuandoFue(planilla.desdeMs)) : planilla.cambioMs ? qsTr("El último cambio llegó %1.").arg(cuandoFue(planilla.cambioMs)) : ""
        return [que[planilla.estado] || planilla.detalle || planilla.estado, mas].filter(x => x !== "").join(" ")
    }
    // --- Avisar afuera, mis locales y el cartel de emergencia
    readonly property var porDonde: Studio.notificador ? Array.from(Studio.notificador.lista).filter(n => n.tiene_secreto) : []
    readonly property var locales: v ? Array.from(v.privado.locales || []) : []
    /// Cómo está otro local, en una línea; "" si está todo bien.
    function malEn(l) {
        if (!l.contesta) return l.vistoMs ? qsTr("no contesta desde %1").arg(cuandoFue(l.vistoMs)) : qsTr("no contesta")
        const x = l.local || {}, no = Array.from(x.teles || []).filter(t => t.estado === "caida").map(t => t.nombre)
        return [no.length ? qsTr("sin contestar: %1").arg(no.join(", ")) : "", x.planilla && x.planilla.estado !== "bien" ? qsTr("no lee la planilla") : "",
                x.planilla && x.planilla.distintos > 0 ? qsTr("precios distintos de la planilla: %1").arg(x.planilla.distintos) : "",
                x.dudas > 0 ? qsTr("precios que esperan un sí: %1").arg(x.dudas) : ""].filter(t => t !== "").join("; ")
    }
    readonly property var carteles: valor("cartel-emergencia")
    function rutaUrl(c) { return "file:///" + String(c).replace(/^\/+/, "").split("/").map(encodeURIComponent).join("/").replace("%3A", ":") }

    readonly property var sueltas: teles.filter(t => estados[t.id] && estados[t.id].estado === "anda" && estados[t.id].suelta).map(t => t.nombre)
    readonly property var enOrden: [
        { id: "datos", hecho: hayPrecios || (!!v && v.puestos.length > 0), titulo: qsTr("Los precios o los turnos, cargados"),
          detalle: v && v.privado.faltan.length > 0 ? Array.from(v.privado.faltan).slice(0, 3).map(f => f.texto).join(" ") : "" },
        { id: "teles", hecho: todasAndan && sueltas.length === 0, titulo: qsTr("Todas las teles andando"),
          detalle: teles.length === 0 ? qsTr("Agregalas en «Teles», una por pantalla.") : todasAndan ? (sueltas.length ? qsTr("No saben de qué lugar son: %1. En «Teles», tocá «Es de acá».").arg(sueltas.join(", ")) : "") : qsTr("Sin contestar: %1.").arg(teles.filter(t => !anda(t)).map(t => t.nombre).join(", ")),
          mal: teles.some(t => estados[t.id] && estados[t.id].estado === "caida") },
        { id: "arranque", hecho: arranque.activo === true, titulo: qsTr("Que el programa se abra solo al prender la computadora"),
          detalle: "", accion: arranque.activo === true ? "" : qsTr("Prenderlo"), hace: () => { const e = sis.inicioPoner(true); if (e) Studio.notify(e, "error") } },
        { id: "corte", hecho: null, titulo: qsTr("Que todo vuelva después de un corte de luz"),
          detalle: Array.from(arranque.notas || []).join(" ") || qsTr("La computadora tiene que prenderse sola cuando vuelve la luz y entrar sin pedir la clave.") },
        { id: "dia", hecho: true, titulo: qsTr("A qué hora empieza el día del local: %1").arg(v ? v.privado.ajustes.diaEmpieza : ""),
          detalle: qsTr("A esa hora vuelve lo agotado y los turnos arrancan de nuevo. Si cerrás de madrugada, tiene que ser después de cerrar."),
          accion: qsTr("Cambiar"), hace: () => hojaDia.abrir() },
        { id: "celular", hecho: aparatos.length > 0, titulo: qsTr("El teléfono de quien atiende, emparejado"),
          detalle: aparatos.length > 0 ? aparatos.map(a => a.nombre).join(", ") : qsTr("Se escanea una vez y queda. Cambia precios, avisos, turnos y teles, nada más.") ,
          accion: qsTr("Emparejar un teléfono"), hace: () => Studio.control.emparejarPaginaUi("mostrador", qsTr("El mostrador")),
          otra: aparatos.length > 0 ? qsTr("Ver los emparejados") : "", haceOtra: () => ventana.sacar("pagina:enlaces") },
        { id: "carta", hecho: carta !== "" && !provisorio ? true : null, titulo: qsTr("El código QR de la carta, si lo vas a usar"),
          detalle: carta !== "" && provisorio ? qsTr("Todavía no lo imprimas: la dirección de ahora es provisoria y cambia en un rato, y el papel deja de andar. Con una dirección propia queda fija.") : carta !== "" ? qsTr("Imprimilo solo si la dirección es fija: con una que cambia, el papel deja de andar.") : qsTr("Hace falta el acceso desde internet, así el cliente la abre con sus datos."),
          accion: carta !== "" ? qsTr("Ver el código") : "", hace: () => Studio.mostrarQr(carta, qsTr("La carta"), "", "verde") }
    ].concat(!hay("precios-planilla") ? [] : [
        { id: "planilla", hecho: enlacePlanilla === "" ? null : leePlanilla, mal: enlacePlanilla !== "" && (!corre("precios-planilla") || (!!planilla && planilla.estado !== "bien")),
          titulo: qsTr("Los precios desde una planilla, si tenés varios locales"),
          detalle: diceLaPlanilla,
          accion: enlacePlanilla === "" ? qsTr("Conectar una planilla") : qsTr("Cambiar"), hace: () => hojaPlanilla.abrir(),
          otra: enlacePlanilla !== "" && corre("precios-planilla") ? qsTr("Leer ahora") : "", haceOtra: () => plugins.controlUi("precios-planilla", "leer_ahora", "{}") }
    ], !hay("avisar-afuera") ? [] : [
        { id: "afuera", hecho: !corre("avisar-afuera") ? null : porDonde.length > 0, mal: corre("avisar-afuera") && porDonde.length === 0,
          titulo: qsTr("Un mensaje a tu teléfono si una tele se cae"),
          detalle: !corre("avisar-afuera") ? qsTr("Por Telegram o por correo, estés donde estés. También si no se puede leer la planilla.")
                 : porDonde.length === 0 ? qsTr("Falta decir por dónde te avisa.") : qsTr("Avisa por: %1.").arg(porDonde.map(n => n.nombre).join(", ")),
          accion: corre("avisar-afuera") ? qsTr("Cambiar") : qsTr("Prenderlo"), hace: () => hojaAfuera.abrir(),
          otra: corre("avisar-afuera") && porDonde.length > 0 ? qsTr("Mandar uno de prueba") : "", haceOtra: () => plugins.controlUi("avisar-afuera", "probar", "{}") }
    ], !hay("mis-locales") ? [] : [
        { id: "locales", hecho: locales.length === 0 ? null : locales.every(l => malEn(l) === ""), mal: locales.some(l => malEn(l) !== ""),
          titulo: qsTr("Cómo están tus otros locales"),
          detalle: locales.length === 0 ? qsTr("Desde acá, o desde el teléfono, ves si contestan las teles de cada uno.")
                 : locales.every(l => malEn(l) === "") ? qsTr("Todo bien en %1.").arg(locales.map(l => l.nombre).join(", ")) : locales.filter(l => malEn(l) !== "").map(l => l.nombre + ": " + malEn(l)).join(". ") + ".",
          accion: locales.length === 0 ? qsTr("Sumar un local") : qsTr("Cambiar"), hace: () => hojaLocales.abrir(),
          otra: enlaceDeAca !== "" ? qsTr("Copiar el enlace de este") : "", haceOtra: () => { copia.text = enlaceDeAca; copia.selectAll(); copia.copy(); Studio.notify(qsTr("Copiado. Pegalo en la computadora desde donde los mirás a todos. No lo publiques: muestra cómo está el local."), "ok") } }
    ], !hay("cartel-emergencia") ? [] : [
        { id: "emergencia", hecho: !corre("cartel-emergencia") ? null : carteles.estado === "bien", mal: corre("cartel-emergencia") && !!carteles.estado && carteles.estado !== "bien",
          titulo: qsTr("Un cartel de emergencia, por si se corta todo"),
          detalle: !corre("cartel-emergencia") ? qsTr("Guarda cada lista como imagen y la rehace cuando cambia un precio. Con un pendrive, la tele la muestra sin red; también sirve para imprimir.")
                 : carteles.estado === "bien" ? qsTr("Imágenes: %1. Hechas: %2.").arg(carteles.imagenes).arg(cuando(carteles.hechas)) : carteles.estado ? qsTr("No se pudieron hacer: %1").arg(carteles.detalle || carteles.estado) : qsTr("Haciendo las imágenes…"),
          accion: corre("cartel-emergencia") ? qsTr("Cambiar") : qsTr("Prenderlo"), hace: () => hojaEmergencia.abrir(),
          otra: carteles.carpeta ? qsTr("Abrir la carpeta") : "", haceOtra: () => Qt.openUrlExternally(rutaUrl(carteles.carpeta)) }
    ])
    /// Lo que anda mal, primero.
    readonly property var puntos: enOrden.filter(p => p.mal === true).concat(enOrden.filter(p => p.mal !== true))
    /// Con este enlace, otra computadora ve cómo está este local (la parte reservada de la página).
    readonly property string enlaceDeAca: { const w = Studio.enlaces ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") : null; return w && w.conClaveRemoto ? w.conClaveRemoto : "" }
    TextEdit { id: copia; visible: false }
    dato: qsTr("%1 de %2").arg(puntos.filter(p => p.hecho === true).length).arg(puntos.length)

    Connections {
        target: Studio.control
        function onPaginaEmparejada(m) {
            if (m.pagina !== "mostrador") return
            if (m.error) Studio.notify(m.error, "error")
            else Studio.mostrarQr(m.url, qsTr("El mostrador"), qsTr("Escanealo con el teléfono y aprobalo acá."), "verde")
        }
    }
    // Un teléfono que escaneó y espera: se aprueba solo para el oficio, aunque haya pedido más.
    Repeater {
        model: Studio.controlWeb ? Studio.controlWeb.solicitudes : []
        delegate: Rectangle {
            id: pide
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: Math.max(62, queEs.implicitHeight + 24)
            radius: Theme.redondeo(14)
            color: Theme.destacado
            RowLayout {
                anchors { fill: parent; leftMargin: 16; rightMargin: 12 }
                spacing: 8
                ColumnLayout {
                    id: queEs
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                        text: qsTr("«%1» quiere entrar (%2).").arg(pide.modelData.nombre || "?").arg(pide.modelData.ip || "?")
                        color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
                    }
                    // Lo que va a poder hacer, dicho por la propia página (control/mostrador/permisos.json).
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                        visible: !!pide.modelData.dice
                        text: pide.modelData.dice || ""
                        color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 14 }
                    }
                }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("No es de acá"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, false, "") }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("Aprobar"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, true, pide.modelData.dice ? "" : "oficio") }
            }
        }
    }
    // Que se note que sigue: en una ventana chica los últimos puntos quedan abajo.
    Text {
        visible: listaPuntos.contentHeight > listaPuntos.height + 24
        Layout.fillWidth: true
        opacity: listaPuntos.contentY - listaPuntos.originY + listaPuntos.height > listaPuntos.contentHeight - 24 ? 0 : 1
        text: qsTr("Hay más puntos: bajá para verlos.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    ListView {
        id: listaPuntos
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 10
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.puntos
        delegate: Rectangle {
            id: punto
            required property var modelData
            width: ListView.view.width
            height: fila.implicitHeight + 28
            radius: Theme.redondeo(14)
            color: Theme.panel
            border { width: modelData.mal === true ? 2 : 0; color: Theme.live }
            GridLayout {
                id: fila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                // En una columna angosta los botones van abajo, no aplastan el texto.
                readonly property bool angosta: punto.width < 620
                columnSpacing: 14; rowSpacing: 10
                Rectangle {
                    Layout.row: 0; Layout.column: 0
                    implicitWidth: 32; implicitHeight: 32; radius: Theme.redondeo(16)
                    color: punto.modelData.hecho === true ? Theme.ok : "transparent"
                    border { width: punto.modelData.hecho === true ? 0 : 2; color: punto.modelData.mal === true ? Theme.live : Theme.textDim }
                    Text { anchors.centerIn: parent; text: punto.modelData.hecho === true ? "✓" : punto.modelData.mal === true ? "!" : punto.modelData.hecho === null ? "?" : ""; color: punto.modelData.hecho === true ? Theme.sobre(Theme.ok) : punto.modelData.mal === true ? Theme.live : Theme.textDim; font { pixelSize: 17; weight: Font.Bold } }
                }
                ColumnLayout {
                    Layout.row: 0; Layout.column: 1
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: punto.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: punto.modelData.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                }
                RowLayout {
                    Layout.row: fila.angosta ? 1 : 0; Layout.column: fila.angosta ? 1 : 2
                    visible: !!punto.modelData.accion || !!punto.modelData.otra
                    spacing: 8
                    GlassButton { visible: !!punto.modelData.otra; implicitHeight: 42; letra: 14; text: punto.modelData.otra || ""; onClicked: punto.modelData.haceOtra() }
                    GlassButton { visible: !!punto.modelData.accion; implicitHeight: 42; letra: 14; text: punto.modelData.accion || ""; onClicked: punto.modelData.hace() }
                }
            }
        }
    }

    HojaCartelera {
        id: hojaPlanilla
        readonly property var suyos: raiz.valor("precios-planilla").locales ? Array.from(raiz.valor("precios-planilla").locales) : []
        function abrir() { enlace.text = raiz.enlacePlanilla; local.text = raiz.localPlanilla; open(); enlace.enfocar() }
        titulo: qsTr("Los precios desde una planilla")
        aceptar: qsTr("Usar esta planilla")
        hace: () => /^https:\/\/\S+$/.test(enlace.text.trim()) ? raiz.usar("precios-planilla", { enlace: enlace.text.trim(), local: local.text.trim() }, true) : (Studio.notify(qsTr("Pegá el enlace completo, que empieza con https://."), "error"), "enlace")
        CampoCartelera { id: enlace; nombre: qsTr("El enlace de la planilla"); placeholderText: "https://docs.google.com/spreadsheets/d/…"
                         ayuda: qsTr("En Google Sheets: «Compartir», cualquiera que tenga el enlace puede ver, y copiar el enlace. Quien lo tenga ve toda la planilla: no pongas ahí costos ni datos de clientes.") }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("La primera fila lleva los nombres de las columnas: Producto y Precio, y si querés Lista, Detalle y Local.") }
        CampoCartelera { id: local; nombre: qsTr("¿Cuál es este local?"); placeholderText: qsTr("Centro")
                         ayuda: hojaPlanilla.suyos.length ? qsTr("En la planilla figuran: %1.").arg(hojaPlanilla.suyos.join(", ")) : qsTr("Solo si la planilla tiene la columna «Local». Un renglón sin local vale para todos.") }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("La primera vez te muestra qué cambia y espera tu sí. Después se lee cada dos minutos y cambia solo lo que se tocó en ella. Un guion en el precio lo deja agotado. Lo que cambies desde el teléfono queda en este local, y en «Precios» ves qué quedó distinto.") }
        GlassButton { visible: raiz.enlacePlanilla !== ""; text: qsTr("Dejar de usarla"); onClicked: { const e = raiz.usar("precios-planilla", { enlace: "" }, false); if (e === "") raiz.hacer("planilla", { estado: "apagado" }); if (e) Studio.notify(e, "error"); else hojaPlanilla.close() } }
    }
    HojaCartelera {
        id: hojaDia
        function abrir() { empieza.text = raiz.v.privado.ajustes.diaEmpieza; open(); empieza.enfocar() }
        titulo: qsTr("¿A qué hora empieza el día del local?")
        hace: () => raiz.hacer("ajustes", { diaEmpieza: empieza.text.trim() })
        CampoCartelera { id: empieza; nombre: qsTr("Hora"); placeholderText: "05:00"; onAceptado: hojaDia.probar() }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Hasta esa hora sigue siendo el día anterior: lo que se terminó a las 23:50 sigue agotado a las 0:10, y la cola de turnos no se corta.") }
    }
    HojaCartelera {
        id: hojaAfuera
        function abrir() {
            const c = raiz.configs["avisar-afuera"] || {}
            comoSeLlama.text = c.local || raiz.nombreDelLugar; minutos.text = String(c.minutos || 5); abre.text = c.desde || ""; cierra.text = c.hasta || ""
            open()
        }
        titulo: qsTr("Avisarme si una tele se cae")
        aceptar: qsTr("Prenderlo")
        hace: () => raiz.usar("avisar-afuera", { local: comoSeLlama.text.trim(), minutos: Number(minutos.text) || 5, desde: abre.text.trim(), hasta: cierra.text.trim(), idioma: Qt.locale().name.slice(0, 2) }, true)
        CampoCartelera { id: comoSeLlama; nombre: qsTr("¿Cómo se llama este local?"); placeholderText: qsTr("Centro"); ayuda: qsTr("Va en el mensaje, así sabés cuál es.") }
        CampoCartelera { id: minutos; nombre: qsTr("¿A los cuántos minutos?"); placeholderText: "5" }
        RowLayout {
            spacing: 12
            CampoCartelera { id: abre; nombre: qsTr("Solo desde las"); placeholderText: "08:00" }
            CampoCartelera { id: cierra; nombre: qsTr("Hasta las"); placeholderText: "20:00" }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Con el horario del local no te llega un mensaje cada noche cuando apagás las teles. Es uno solo por problema, y otro cuando se arregla.") }
        // Por archivo: es del módulo «asistente», y una versión sin él igual carga esta vista.
        Loader { Layout.fillWidth: true; active: hojaAfuera.opened; asynchronous: true; source: "../../controls/PanelNotificadores.qml" }
        GlassButton { visible: raiz.corre("avisar-afuera"); text: qsTr("Dejar de avisarme"); onClicked: { const e = raiz.usar("avisar-afuera", {}, false); if (e) Studio.notify(e, "error"); else hojaAfuera.close() } }
    }
    HojaCartelera {
        id: hojaLocales
        property var lista: []
        function abrir() { lista = raiz.configs["mis-locales"] ? Array.from(raiz.configs["mis-locales"].locales || []) : []; nombreLocal.text = enlaceLocal.text = ""; open(); nombreLocal.enfocar() }
        titulo: qsTr("Tus otros locales")
        hace: () => {
            let l = lista
            if (nombreLocal.text.trim() || enlaceLocal.text.trim()) {
                if (!nombreLocal.text.trim() || !/^https:\/\/\S+#(.*&)?k=[0-9a-f]+$/i.test(enlaceLocal.text.trim())) { Studio.notify(qsTr("Falta el nombre, o ese no es el enlace que se copia en el otro local."), "error"); return "enlace" }
                l = l.concat([{ nombre: nombreLocal.text.trim(), enlace: enlaceLocal.text.trim() }])
            }
            const e = raiz.usar("mis-locales", { locales: l }, l.length > 0)
            if (e === "" && l.length === 0) raiz.hacer("locales", { lista: [], sinDeshacer: true })
            return e
        }
        Repeater {
            model: hojaLocales.lista
            delegate: RowLayout {
                id: suyo
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: suyo.modelData.nombre; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                GlassButton { text: qsTr("Sacar"); onClicked: hojaLocales.lista = hojaLocales.lista.filter((_, n) => n !== suyo.index) }
            }
        }
        CampoCartelera { id: nombreLocal; nombre: qsTr("Nombre del local"); placeholderText: qsTr("Centro") }
        CampoCartelera { id: enlaceLocal; nombre: qsTr("Su enlace"); placeholderText: "https://…#k=…"
                         ayuda: qsTr("En la computadora de ese local, en este mismo punto, tocá «Copiar el enlace de este» y mandátelo. Hace falta que ese local tenga el acceso desde internet con una dirección fija.") }
    }
    HojaCartelera {
        id: hojaEmergencia
        function abrir() { const c = raiz.configs["cartel-emergencia"] || {}; cualTema.currentIndex = Math.max(0, cualTema.model.findIndex(m => m.v === (c.tema || ""))); open() }
        titulo: qsTr("El cartel de emergencia")
        aceptar: qsTr("Hacerlo")
        hace: () => raiz.usar("cartel-emergencia", { base: raiz.casa, tema: cualTema.currentValue }, true)
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 15 }
               text: qsTr("Queda una imagen de cada lista, acostada y parada, siempre con los precios de ahora. Copialas a un pendrive y dejalo al lado de la tele: casi todas muestran las imágenes de un pendrive.") }
        Text { text: qsTr("¿Con qué colores?"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        ComboBox { id: cualTema; Layout.fillWidth: true; implicitHeight: 42; font.pixelSize: 15; textRole: "t"; valueRole: "v"
                   model: [{ t: qsTr("Los del lugar"), v: "" }].concat(raiz.ventana && raiz.ventana.inicio ? raiz.ventana.inicio.temas.map(x => ({ t: x.nombre, v: x.id })) : []) }
        GlassButton { visible: raiz.corre("cartel-emergencia"); text: qsTr("Dejar de hacerlo"); onClicked: { const e = raiz.usar("cartel-emergencia", {}, false); if (e) Studio.notify(e, "error"); else hojaEmergencia.close() } }
    }
    readonly property string casa: Studio.direcciones && Studio.direcciones.porId.pantalla && Studio.direcciones.porId.pantalla.local ? Studio.direcciones.porId.pantalla.local.replace(/\/pantalla\/$/, "") : ""
}
