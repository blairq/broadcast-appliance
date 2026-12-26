// La ventana de quien maneja las pantallas y los carteles de un lugar.
// Los pasos y qué piezas van en el trabajo: la ventana es Guiada.qml. Además, mira si las teles contestan
// y avisa cuando una se cae, se esté mirando lo que se esté mirando.
import QtQuick
import QtQuick.Controls
import BA

Guiada {
    id: lugar
    /// Desde dónde se llaman los turnos (trabajo/Turnos.qml), para el botón de abajo.
    property string puesto: ""
    /// Desde cuándo está abierta: recién abierta, a las teles se las espera un rato.
    readonly property double abrio: Date.now()
    /// Las páginas abiertas de las teles que se quitaron: muestran el nombre del lugar y esperan otra cosa.
    property var quitadas: []
    readonly property var cartelera: Studio.oficio && Studio.oficio.vista && Studio.oficio.vista.privado ? Studio.oficio.vista : null
    readonly property var puestoActual: cartelera ? Array.from(cartelera.puestos).find(p => p.id === puesto) || (cartelera.puestos.length === 1 ? cartelera.puestos[0] : null) : null

    /// La hoja del aviso, desde el botón de abajo (la abre trabajo/Avisos.qml).
    signal escribirAviso()

    function hacer(accion, datos) { const e = Studio.oficio.hacer(accion, datos); if (e) Studio.notify(e, "error") }
    /// Quiénes contestan lo lleva la cartelera (`teles` en Cartelera.cpp): queda guardado, así después de un corte
    /// se sabe cuáles no volvieron, y el teléfono ve lo mismo.
    function mirarTeles(superficies) {
        if (!cartelera) return
        const s = Array.from(superficies), conectados = Studio.escritorio ? Array.from(Studio.escritorio.monitores).map(m => m.id) : []
        quitadas = s.filter(x => String(x.que).endsWith(" · quitada"))
        if (cartelera.pantallas.length === 0) return
        // Una enchufada a esta computadora anda si su pantalla está conectada.
        const enchufadas = Array.from(cartelera.pantallas).filter(p => p.monitor && conectados.includes(p.monitor)).map(p => ({ que: p.nombre + " · " + p.id + " · ok", ip: qsTr("esta computadora") }))
        Studio.oficio.hacer("teles", { superficies: s.map(x => ({ que: x.que, ip: x.ip })).concat(enchufadas), abrioMs: abrio, sinDeshacer: true })
    }
    /// De qué lugar son estos datos: en la misma computadora puede haber varios, y una tele no toma los de otro.
    function decirLugar() {
        if (!cartelera || !Studio.configuraciones) return
        const c = Array.from(Studio.configuraciones.lista), a = c.find(x => x.activa)
        if (a && cartelera.privado.lugar !== a.nombre)
            Studio.oficio.hacer("lugar", { nombre: a.nombre, otros: c.concat(Array.from(Studio.configuraciones.plantillas || [])).filter(x => !x.activa).map(x => x.nombre), sinDeshacer: true })
    }
    Connections { target: Studio.configuraciones; ignoreUnknownSignals: true; function onCambio() { lugar.decirLugar() } }
    /// Cómo estaba cada tele y la planilla la última vez que se miró, para avisar solo lo que cambia.
    property var antes: ({})
    readonly property var teles: cartelera ? cartelera.privado.teles : null
    onTelesChanged: {
        const eran = antes, son = {}
        if (teles) for (const p of Array.from(cartelera.pantallas)) {
            son[p.id] = teles[p.id] ? teles[p.id].estado : "falta"
            if (son[p.id] === "caida" && (eran[p.id] === "anda" || eran[p.id] === "espera"))
                Studio.notify(qsTr("La tele «%1» dejó de contestar. Fijate si está prendida y conectada.").arg(p.nombre), "error")
        }
        antes = son
    }
    /// Las que quedaron así desde antes de abrir el programa: a los cuatro minutos ya tendrían que haber vuelto.
    Timer {
        interval: 240000; running: true
        onTriggered: {
            const no = lugar.cartelera ? Array.from(lugar.cartelera.pantallas).filter(p => lugar.antes[p.id] === "caida").map(p => p.nombre) : []
            if (no.length) Studio.notify(qsTr("No volvieron: %1. Fijate si están prendidas.").arg(no.join(", ")), "error")
        }
    }
    readonly property bool sinPlanilla: !!cartelera && !!cartelera.privado.planilla && cartelera.privado.planilla.avisar === true
    onSinPlanillaChanged: if (sinPlanilla) Studio.notify(qsTr("No se puede leer la planilla de precios. Mirá «Puesta en marcha»."), "error")
    // Al cerrar el lugar, o al abrir otro, las teles se quedan con lo último: se dice, porque un cambio ya no les llega.
    property bool habiaTeles: false
    onCarteleraChanged: {
        Qt.callLater(decirLugar)
        if (cartelera) habiaTeles = Object.values(cartelera.privado.teles).some(t => t.estado === "anda")
        else if (habiaTeles) { habiaTeles = false; Studio.notify(qsTr("Cerraste el lugar con teles andando. Siguen con los últimos precios y no reciben cambios hasta que lo abras de nuevo."), "warn") }
    }
    Menu {
        id: desdeDonde
        Instantiator {
            model: lugar.cartelera ? lugar.cartelera.puestos : []
            delegate: MenuItem { required property var modelData; text: modelData.nombre; onTriggered: lugar.puesto = modelData.id }
            onObjectAdded: (i, o) => desdeDonde.insertItem(i, o)
            onObjectRemoved: (i, o) => desdeDonde.removeItem(o)
        }
    }
    Timer { interval: 10000; running: true; repeat: true; triggeredOnStart: true; onTriggered: Studio.pantallas.pedirSuperficies() }
    Connections { target: Studio.pantallas; function onSuperficiesCambio() { lugar.mirarTeles(Studio.pantallas.superficies) } }

    inicio: ({
        arte: "Senaletica", ancha: true, letra: "Overpass-Bold", texto: "Overpass",
        temas: [
            { id: "aeropuerto", nombre: qsTr("Aeropuerto"), forma: 0.4,
              color: { fondo: "#ffffff", tinta: "#17181a", tenue: "#56585d", principal: "#ffcb05", sobrePrincipal: "#17181a",
                       acento: "#17181a", sobreAcento: "#ffcb05", tarjeta: "#f4f4f2", linea: "#dddcd6" } },
            { id: "clinica", nombre: qsTr("Clínica"),
              color: { fondo: "#ffffff", tinta: "#0d2b2a", tenue: "#4d6665", principal: "#0f7a74", sobrePrincipal: "#f1fdfc",
                       acento: "#0d3b39", sobreAcento: "#f1fdfc", tarjeta: "#eff7f6", linea: "#cfe5e3" } },
            { id: "cafe", nombre: qsTr("Café"),
              color: { fondo: "#fdf8f1", tinta: "#2d1b11", tenue: "#6b574a", principal: "#5a3a28", sobrePrincipal: "#fff3e2",
                       acento: "#e09a45", sobreAcento: "#2d1b11", tarjeta: "#f6ecdf", linea: "#e6d5c1" } },
            { id: "pantalla", nombre: qsTr("Pantalla"), forma: 0.4,
              color: { fondo: "#111214", tinta: "#f5f5f3", tenue: "#aeb0b4", principal: "#26282d", sobrePrincipal: "#f5f5f3",
                       acento: "#ffcb05", sobreAcento: "#17181a", tarjeta: "#1b1d20", linea: "#383b41" } }
        ],
        titulo: qsTr("¿Qué muestran tus pantallas?"), bajada: qsTr("Cambiá un cartel en todos los televisores a la vez."),
        empezar: qsTr("Armar carteles"), guardados: qsTr("Tus lugares"), enBlanco: qsTr("Cartel en blanco"),
        pedido: qsTr("Poné el menú de verano desde mañana a las 8"),
        sugeridos: [qsTr("Avisá que cerramos a las 14"), qsTr("No hay más tarta")],
        plantillas: {
            "senaletica": [qsTr("Pantallas del lugar"), qsTr("Carteles, avisos y QR en los televisores")],
            "menu": [qsTr("Menú y precios"), qsTr("Se cambia un precio y listo")],
            "sala-espera": [qsTr("Sala de espera"), qsTr("Turnos, avisos y videos")]
        }
    })
    trabajo: ({
        izquierda: ["Turnos"], centro: ["Precios", "Teles", "Instalacion", "Programa"], derecha: ["Avisos"],
        titulos: { Programa: qsTr("La pantalla enchufada"), Precios: qsTr("Precios"), Teles: qsTr("Teles"), Instalacion: qsTr("Puesta en marcha"), Turnos: qsTr("Turnos"), Avisos: qsTr("Avisos") },
        enVivo: false, grabar: false,
        empezar: qsTr("Mostrar los carteles"), seguir: qsTr("Siguiente"),
        // Con turnos, el botón llama al que sigue; sin turnos, escribe un aviso, que va a todas las teles.
        principal: () => lugar.cartelera && lugar.cartelera.puestos.length > 0
            ? { texto: lugar.puestoActual ? qsTr("Llamar al siguiente: %1").arg(lugar.puestoActual.nombre) : qsTr("Elegí desde dónde llamás"), icono: "→", activo: true,
                confirmar: "", hace: () => lugar.puestoActual ? lugar.hacer("turno_siguiente", { puesto: lugar.puestoActual.id }) : desdeDonde.popup(),
                anterior: lugar.cartelera.turno ? { texto: qsTr("Volver uno atrás"), hace: () => lugar.hacer("turno_anterior", lugar.puestoActual ? { puesto: lugar.puestoActual.id } : {}) } : null }
            : { texto: qsTr("Escribir un aviso"), icono: "+", activo: lugar.cartelera !== null, confirmar: "", hace: () => lugar.escribirAviso(), anterior: null },
        pedido: qsTr("Subí todos los precios un 5 por ciento")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Lo que se hace una sola vez, para que después ande solo."),
          piezas: [
            { que: "trabajo:Instalacion", titulo: qsTr("Puesta en marcha"), ancho: 1 } ] },
        { titulo: qsTr("Pantallas"),
          ayuda: qsTr("Una por cada televisor del lugar. Elegí qué muestra y ponela en su tele."),
          piezas: [
            { que: "trabajo:Teles", ancho: 1 } ] },
        { titulo: qsTr("Códigos QR"),
          ayuda: qsTr("Armá los códigos. Antes de imprimirlos, probalos con un celular."),
          piezas: [
            { que: "pagina:qr", ancho: 1 } ] },
        { titulo: qsTr("Carteles"),
          ayuda: qsTr("Pegá tus precios una vez y decí a qué hora va cada lista. De ahí en más, cada tele cambia sola."),
          piezas: [
            { que: "trabajo:Precios", ancho: 5 },
            { que: "trabajo:Avisos", titulo: qsTr("Avisos"), ancho: 2 } ] },
        { titulo: qsTr("Funcionando"),
          ayuda: qsTr("Con una mirada alcanza. Las teles van solas; acá también se maneja la pantalla enchufada a esta computadora."),
          piezas: [
            { que: "trabajo:Teles", ancho: 3 },
            [ { que: "programa", titulo: qsTr("La pantalla enchufada"), ancho: 2 },
              { que: "escenas", titulo: qsTr("Qué se ve en ella"), ancho: 2 } ] ] }
    ]
}
