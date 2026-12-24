// La ventana de una reunión de trabajo, con gente en la sala y a distancia: los temas con su tiempo, lo que
// se acuerda con quién y para cuándo, y la minuta. Una reunión no se transmite: salir en vivo está en un paso
// aparte, y no en la pantalla de trabajo. La ventana es Guiada.qml.
import QtQuick
import BA

Guiada {
    id: reunion
    readonly property var temas: Studio.oficio && Studio.oficio.vista ? Studio.oficio.vista.temas || [] : []
    readonly property bool enTema: temas.some(t => t.estado === "actual")
    readonly property bool quedanTemas: temas.some(t => t.estado === "pendiente")
    /// Lo que toca ahora, en un solo botón: empezar, pasar de tema y, al final, terminar.
    function loQueToca() {
        if (!enTema && !enMarcha && (quedanTemas || (conGuion && temas.length === 0)))
            return { texto: qsTr("Empezar la reunión"), icono: "▶", activo: true, confirmar: "",
                     hace: () => { if (conGuion) avanzar(); if (quedanTemas) Studio.oficio.hacer("siguiente", {}) } }
        if (enTema || quedanTemas)
            return { texto: quedanTemas ? qsTr("Siguiente tema") : qsTr("Cerrar el tema"), icono: "→", activo: true, confirmar: "",
                     hace: () => Studio.oficio.hacer("siguiente", {}) }
        return { texto: qsTr("Terminar"), icono: "✓", activo: true,
                 confirmar: Studio.aire.recording ? qsTr("¿Terminar la reunión? Se deja de grabar y se abre la minuta.") : "",
                 hace: () => terminar() }
    }
    /// Se pregunta antes de grabar: los de la sala no tienen otra forma de enterarse.
    function pedirGrabar() {
        if (Studio.aire.recording) { Studio.emision.toggleRecording(); return }
        confirm({
            title: qsTr("¿Ya les avisaste que se graba?"),
            text: qsTr("Preguntá si alguien no quiere. A los que entraron por el enlace les aparece solo; a los de la sala, no."),
            accept: qsTr("Sí, grabar"), reject: qsTr("Todavía no"),
            action: function() { if (!Studio.aire.recording) Studio.emision.toggleRecording() }
        })
    }
    /// El tablero de la imagen acompaña al tema de la ventana, salvo que le hayan elegido uno.
    readonly property string temaDelTablero: Theme.tema ? Theme.tema.id : ""
    onTemaDelTableroChanged: {
        for (const f of Studio.rotulador ? Array.from(Studio.rotulador.fuentes) : []) {
            if (f.grafico !== "tablero-reunion" || f.valores.sigue === "no" || temaDelTablero === "" || f.valores.tema === temaDelTablero) continue
            Studio.rotulador.setValor(f.id, "tema", temaDelTablero)
            Studio.rotulador.disparar(f.id, false)
        }
    }
    function terminar() {
        if (Studio.aire.recording) Studio.emision.toggleRecording()
        if (enMarcha) corridaVm.parar()
        paso = pasos.findIndex(p => p.minuta === true)
        preparando = true
    }
    transmision: ({
        privacidad: "unlisted", avisoPublico: qsTr("Cualquiera va a poder ver y oír la reunión."),
        conEspera: true, grabar: false
    })
    inicio: ({
        arte: "Reuniones", ancha: false, letra: "Figtree-Bold", texto: "Figtree",
        temas: [
            { id: "coral", nombre: qsTr("Coral"),
              color: { fondo: "#ffffff", tinta: "#1c2326", tenue: "#566166", principal: "#ff7657", sobrePrincipal: "#1c1210",
                       acento: "#0f5c63", sobreAcento: "#ffffff", tarjeta: "#f3f5f5", linea: "#dde3e4" } },
            { id: "bosque", nombre: qsTr("Bosque"),
              color: { fondo: "#fbfcfa", tinta: "#17261f", tenue: "#54655c", principal: "#1f6350", sobrePrincipal: "#f3fbf7",
                       acento: "#f2b84b", sobreAcento: "#1f1705", tarjeta: "#eff5f1", linea: "#d5e3db" } },
            { id: "ciruela", nombre: qsTr("Ciruela"),
              color: { fondo: "#fdfafb", tinta: "#2b1522", tenue: "#6d5563", principal: "#6d2e55", sobrePrincipal: "#fff3f8",
                       acento: "#f4a68f", sobreAcento: "#2b1522", tarjeta: "#f7eff3", linea: "#e6d4dd" } },
            { id: "noche", nombre: qsTr("Noche"),
              color: { fondo: "#14191b", tinta: "#f0f4f4", tenue: "#a3b0b2", principal: "#26454a", sobrePrincipal: "#f1f8f8",
                       acento: "#ff7657", sobreAcento: "#1c1210", tarjeta: "#1d2527", linea: "#35474a" } }
        ],
        titulo: qsTr("¿Con quién te reunís?"), bajada: qsTr("Un enlace, una sala, y queda grabada."),
        empezar: qsTr("Empezar una reunión"), guardados: qsTr("Tus reuniones"), enBlanco: qsTr("Reunión en blanco"),
        pedido: qsTr("Armá la reunión del lunes con los temas pendientes"),
        sugeridos: [qsTr("Resumime la de ayer"), qsTr("Mandá el enlace a todos")],
        plantillas: {
            "reunion-chica": [qsTr("Reunión chica"), qsTr("Hasta diez personas")],
            "reunion-hibrida": [qsTr("Sala y remotos"), qsTr("Unos en la mesa, otros en su casa")],
            "directorio": [qsTr("Directorio"), qsTr("Temas, documentos y minuta")],
            "presentacion-cliente": [qsTr("Presentar a un cliente"), qsTr("Tu pantalla y tu cámara")]
        }
    })
    trabajo: ({
        izquierda: ["Temas", "GenteReunion"], centro: ["Programa"], abajo: "Escenas", derecha: ["Acuerdos"],
        titulos: { Temas: qsTr("Temas"), GenteReunion: qsTr("A distancia"), Acuerdos: qsTr("Lo que se acuerda") },
        empezar: qsTr("Empezar la reunión"), seguir: qsTr("Siguiente"), principal: () => reunion.loQueToca(), enVivo: false,
        pedido: qsTr("Anotá que Laura manda el presupuesto el viernes")
    })
    pasos: [
        { titulo: qsTr("Preparar"),
          ayuda: qsTr("Escribí los temas con sus minutos, ordenalos y sumá lo que haya que leer antes."),
          piezas: [
            { que: "trabajo:TemasPreparar", titulo: qsTr("Temas"), ancho: 3 },
            { que: "trabajo:DocumentosReunion", titulo: qsTr("Documentos"), ancho: 2 } ] },
        { titulo: qsTr("Invitar"),
          ayuda: qsTr("Mandá un solo enlace. Los que llegan esperan hasta que los dejes entrar."),
          piezas: [
            { que: "trabajo:Invitar", titulo: qsTr("La invitación"), ancho: 3 },
            { que: "tarjeta:Lobby", titulo: qsTr("Quién espera"), ancho: 2 } ] },
        { titulo: qsTr("Probar"),
          ayuda: qsTr("Fijate que se vea la mesa entera y que el sonido se mueva cuando habla el que está más lejos."),
          piezas: [
            { que: "trabajo:ReunionLista", titulo: qsTr("¿Está todo listo?"), ancho: 2 },
            [ { que: "programa", titulo: qsTr("Lo que ven los de afuera"), ancho: 3, alto: 3 },
              { que: "trabajo:Lectura", titulo: qsTr("Subtítulos"), ancho: 3, alto: 2 } ],
            [ { que: "tarjeta:Sources", titulo: qsTr("Cámaras y fuentes"), ancho: 2 },
              { que: "tarjeta:Mixer", titulo: qsTr("Sonido"), ancho: 2 } ] ] },
        { titulo: qsTr("Mostrar"),
          ayuda: qsTr("Poné a la vista el tema de ahora y tapá lo que no tiene que salir de tu pantalla."),
          piezas: [
            { que: "trabajo:Tapar", titulo: qsTr("Tapar una parte de la imagen"), ancho: 3 },
            { que: "trabajo:Tablero", titulo: qsTr("Tablero de la reunión"), ancho: 2 } ] },
        { titulo: qsTr("Reunión"),
          ayuda: qsTr("Durante la reunión: un documento, otra escena o quién está del otro lado."),
          piezas: [
            [ { que: "programa", titulo: qsTr("Lo que ven los de afuera"), ancho: 3 },
              { que: "escenas", titulo: qsTr("Escenas"), ancho: 3 } ],
            [ { que: "tarjeta:Pdf", titulo: qsTr("Mostrar un documento"), ancho: 2, alto: 2 },
              { que: "trabajo:GenteDetalle", titulo: qsTr("A distancia"), ancho: 2, alto: 3 } ] ] },
        { titulo: qsTr("Terminar"), minuta: true,
          ayuda: qsTr("Completá lo que falte, mandá la minuta y dejá la página para el que no pudo venir."),
          piezas: [
            { que: "trabajo:Minuta", titulo: qsTr("La minuta"), ancho: 3 },
            { que: "trabajo:PaginaReunion", titulo: qsTr("Página de la reunión"), ancho: 2 } ] },
        { titulo: qsTr("Transmitir"),
          ayuda: qsTr("Una reunión no sale a internet. Usá esto solo si alguien decidió que la vea gente de afuera, y avisales a todos antes."),
          piezas: [
            { que: "trabajo:TransmitirReunion", titulo: qsTr("Salir en vivo"), ancho: 1 } ] }
    ]
}
