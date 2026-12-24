// Los nombres de quienes ya recibieron su diploma se van sumando a un mural.
// Los datos los manda la lista del acto (src/app/oficio/Nombres.cpp, «mural»): no se escriben a mano, y la página
// web muestra lo mismo. Quien acaba de pasar entra resaltado; los demás quedan quietos en su lugar.
import QtQuick

Rectangle {
    id: raiz
    property string titulo: "Promoción"
    property string tema: "patio"          // patio, otono, primavera o gala
    property string quienes: "nombrados"   // nombrados: se van sumando; todos: los que faltan, apagados
    property string columnas: "0"          // 0 = las que hagan falta
    property string grupo: ""              // el id de un curso, o vacío para todos
    property string personas: "[]"         // [{id, n: nombre, g: id del curso, t: título del curso, ya}]
    property string actual: ""             // el id de quien se ve ahora
    property bool sinEntrada: false        // al sumar un nombre no vuelve a entrar entero

    // Los de la interfaz (versiones/actos/web/tema.css): los cuida tests/test_mural_egresados.py.
    readonly property var temas: ({
        patio: { fondo: "#ffffff", tinta: "#12304a", tenue: "#4b657b", acento: "#f3b61f", sobreAcento: "#12304a", fuerte: "#12304a" },
        otono: { fondo: "#fffbf6", tinta: "#33200f", tenue: "#6f5a49", acento: "#2f5d50", sobreAcento: "#f7fdfa", fuerte: "#2f5d50" },
        primavera: { fondo: "#fdfefb", tinta: "#1d3320", tenue: "#55694f", acento: "#d9518a", sobreAcento: "#1f0511", fuerte: "#1d3320" },
        gala: { fondo: "#101a2b", tinta: "#f2f5fa", tenue: "#a9b6ca", acento: "#e7c56a", sobreAcento: "#201804", fuerte: "#e7c56a" }
    })
    readonly property var t: temas[tema] || temas.patio
    readonly property var m: armar({ titulo: titulo, quienes: quienes, columnas: columnas, grupo: grupo, personas: personas, actual: actual })

    // --- armar: lo prueba tests/test_mural_egresados.py con node ---
    /// Qué va y dónde: { titulo, letra, hojas, piezas: [{ texto, x, y, ancho, clase }] }.
    function armar(v) {
        const ANCHO = 1920, ALTO = 1080, MARGEN = 90, MAX = 54, MIN = 24
        let gente = []
        try { gente = JSON.parse(v.personas) } catch (e) { gente = [] }
        gente = (Array.isArray(gente) ? gente : []).filter(p => p && p.n && (!v.grupo || p.g === v.grupo))
        const todos = v.quienes === "todos"
        const titulo = v.titulo || (v.grupo && gente.length ? gente[0].t || "" : "")
        const conCursos = !v.grupo && new Set(gente.map(p => p.g)).size > 1
        const arriba = MARGEN + (titulo ? 120 : 0), ancho = ANCHO - 2 * MARGEN, alto = ALTO - arriba - MARGEN

        // Los nombres, con el título de cada curso adelante.
        const l = []
        gente.forEach((p, i) => {
            if (conCursos && p.t && (i === 0 || gente[i - 1].g !== p.g)) l.push({ curso: p.t, g: p.g })
            l.push(p)
        })
        // La letra sale de la lista entera, no de los que ya pasaron: si no, todo saltaría con cada nombre.
        const largo = gente.reduce((n, p) => Math.max(n, String(p.n).length), 1)
        const aLoAncho = c => (ancho / c - 40) / (largo * 0.58)
        const letraCon = c => Math.min(MAX, alto / Math.max(1, Math.ceil(l.length / c)) / 1.5, aLoAncho(c))
        let c = Math.max(0, Math.min(8, parseInt(v.columnas) || 0))
        if (c === 0) {
            c = 1
            for (let k = 2; k <= 8; ++k) if (letraCon(k) > letraCon(c)) c = k
            // No entran todos: tantas columnas como dejen leer cada nombre entero.
            if (letraCon(c) < MIN) { c = 1; for (let k = 2; k <= 8; ++k) if (aLoAncho(k) >= MIN) c = k }
        }
        const letra = Math.max(MIN, Math.floor(letraCon(c))), porColumna = Math.max(1, Math.floor(alto / (letra * 1.5))), entran = c * porColumna

        // Los que no entran van a otra hoja: se ve la de quien pasó último.
        let ultimo = l.findIndex(p => v.actual && p.id === v.actual)
        if (ultimo < 0) l.forEach((p, i) => { if (p.ya) ultimo = i })
        const hoja = Math.floor(Math.max(0, ultimo) / entran), visibles = l.slice(hoja * entran, (hoja + 1) * entran)
        const piezas = []
        visibles.forEach((p, i) => {
            const x = MARGEN + Math.floor(i / porColumna) * (ancho / c), y = arriba + (i % porColumna) * letra * 1.5
            const pieza = (texto, clase) => piezas.push({ texto: String(texto), x: x, y: y, ancho: ancho / c - 40, clase: clase })
            if (p.curso) { if (todos || gente.some(q => q.g === p.g && q.ya)) pieza(p.curso, "curso") }
            else if (p.ya || todos) pieza(p.n, v.actual && p.id === v.actual ? "nuevo" : p.ya ? "ya" : "falta")
        })
        return { titulo: titulo, letra: letra, piezas: piezas, hojas: Math.max(1, Math.ceil(l.length / entran)) }
    }
    // --- fin de armar ---

    width: 1920; height: 1080
    color: t.fondo
    FontLoader { id: titular; source: "letras/Lora-Bold.ttf" }
    FontLoader { id: normal; source: "letras/Mulish-Bold.ttf" }

    Rectangle { width: parent.width; height: 14; color: raiz.t.acento }
    Item {
        anchors.fill: parent
        NumberAnimation on opacity { from: raiz.sinEntrada ? 1 : 0; to: 1; duration: 450 }

        Text {
            x: 90; y: 74; width: 1740; elide: Text.ElideRight; textFormat: Text.PlainText; maximumLineCount: 1
            text: raiz.m.titulo; color: raiz.t.fuerte; renderType: Text.QtRendering
            font { family: titular.name; pixelSize: 76; weight: Font.Bold }
        }
        Repeater {
            model: raiz.m.piezas
            delegate: Item {
                id: pieza
                required property var modelData
                readonly property bool nuevo: modelData.clase === "nuevo"
                x: modelData.x; y: modelData.y; width: modelData.ancho; height: raiz.m.letra * 1.4
                transformOrigin: Item.Left
                Rectangle {
                    visible: pieza.nuevo
                    x: -14; width: nombre.paintedWidth + 28; height: parent.height; radius: height * 0.24; color: raiz.t.acento
                }
                Text {
                    id: nombre
                    anchors.fill: parent; verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight; maximumLineCount: 1; textFormat: Text.PlainText; renderType: Text.QtRendering
                    text: pieza.modelData.texto
                    opacity: pieza.modelData.clase === "falta" ? 0.7 : 1
                    color: pieza.nuevo ? raiz.t.sobreAcento : pieza.modelData.clase === "curso" ? raiz.t.fuerte : pieza.modelData.clase === "falta" ? raiz.t.tenue : raiz.t.tinta
                    font { family: pieza.modelData.clase === "curso" ? titular.name : normal.name; pixelSize: raiz.m.letra; weight: Font.Bold }
                }
                NumberAnimation on scale { running: pieza.nuevo; from: 1.35; to: 1; duration: 650; easing.type: Easing.OutCubic }
                NumberAnimation on opacity { running: pieza.nuevo; from: 0; to: 1; duration: 350 }
            }
        }
    }
}
