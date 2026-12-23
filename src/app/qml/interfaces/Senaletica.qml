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
    /// Las teles que contestan, por nombre (null = todavía no se sabe), y cuándo contestó cada una por última vez.
    property var vivas: null
    property var vistas: ({})
    readonly property var cartelera: Studio.oficio && Studio.oficio.vista && Studio.oficio.vista.privado ? Studio.oficio.vista : null
    readonly property var puestoActual: cartelera ? Array.from(cartelera.puestos).find(p => p.id === puesto) || (cartelera.puestos.length === 1 ? cartelera.puestos[0] : null) : null

    /// La hoja del aviso, desde el botón de abajo (la abre trabajo/Avisos.qml).
    signal escribirAviso()

    function hacer(accion, datos) { const e = Studio.oficio.hacer(accion, datos); if (e) Studio.notify(e, "error") }
    function mirarTeles(superficies) {
        const ahora = {}, nombres = cartelera ? Array.from(cartelera.pantallas).map(p => p.nombre) : []
        for (const s of Array.from(superficies)) if (nombres.includes(s.que)) { ahora[s.que] = true; vistas[s.que] = Date.now() }
        // Dos vueltas sin contestar: una que recién se está recargando no es una tele caída.
        for (const n of nombres) {
            if (ahora[n]) faltas[n] = 0
            else if (vistas[n] && (faltas[n] = (faltas[n] || 0) + 1) === 2) Studio.notify(qsTr("La tele «%1» dejó de contestar. Fijate si está prendida y conectada.").arg(n), "error")
            else if (vistas[n] && faltas[n] < 2) ahora[n] = true
        }
        vivas = ahora
    }
    property var faltas: ({})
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
        titulos: { Programa: qsTr("Imágenes y videos"), Precios: qsTr("Precios"), Teles: qsTr("Teles"), Instalacion: qsTr("Puesta en marcha"), Turnos: qsTr("Turnos"), Avisos: qsTr("Avisos") },
        enVivo: false, grabar: false,
        empezar: qsTr("Mostrar los carteles"), seguir: qsTr("Siguiente"),
        // Con turnos, el botón llama al que sigue; sin turnos, escribe un aviso, que va a todas las teles.
        principal: () => lugar.cartelera && lugar.cartelera.puestos.length > 0
            ? { texto: lugar.puestoActual ? qsTr("Llamar al siguiente: %1").arg(lugar.puestoActual.nombre) : qsTr("Elegí desde dónde llamás"), icono: "→", activo: true,
                confirmar: "", hace: () => lugar.puestoActual ? lugar.hacer("turno_siguiente", { puesto: lugar.puestoActual.id }) : desdeDonde.popup(),
                anterior: lugar.cartelera.turno ? { texto: qsTr("Uno atrás"), hace: () => lugar.hacer("turno_anterior", {}) } : null }
            : { texto: qsTr("Escribir un aviso"), icono: "+", activo: lugar.cartelera !== null, confirmar: "", hace: () => lugar.escribirAviso(), anterior: null },
        pedido: qsTr("Subí todos los precios un 5 por ciento")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Lo que se hace una sola vez, para que después ande solo."),
          piezas: [
            [ { que: "trabajo:Instalacion", titulo: qsTr("Puesta en marcha"), alto: 5 },
              { que: "control:PanelPlaylist", titulo: qsTr("Videos e imágenes"), alto: 2 } ] ] },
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
