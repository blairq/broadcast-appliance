// Los nombres de quienes ya recibieron su diploma se van sumando a un mural.
// Los datos los manda la lista del acto (src/app/oficio/Nombres.cpp, «mural»): no se escriben a mano, y la página
// web muestra lo mismo. Quien acaba de pasar entra resaltado; los demás quedan quietos en su lugar.
import QtQuick

Rectangle {
    id: raiz
    property string titulo: ""
    property string tema: "patio"          // patio, otono, primavera o gala
    property string quienes: "nombrados"   // nombrados: se van sumando; todos: los que faltan, apagados
    property string columnas: "0"          // 0 = las que hagan falta
    property string grupo: ""              // el id de un curso, o vacío para todos
    property string personas: "[]"         // [{id, n: nombre, g: id del curso, t: título del curso, ya}]
    property string termino: ""            // «si»: no queda nadie por nombrar, y nadie queda apagado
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
    readonly property var m: armar({ titulo: titulo, quienes: quienes, columnas: columnas, grupo: grupo, personas: personas, termino: termino, actual: actual, hoja: hoja })
    /// Con más de una hoja: mientras se nombra, la de quien se ve; si no, pasan solas.
    property int hoja: -1
    onActualChanged: hoja = -1
    Timer {
        interval: 9000; repeat: true; running: raiz.actual === "" && raiz.m.conGente.length > 1
        onTriggered: raiz.hoja = raiz.m.conGente[(raiz.m.conGente.indexOf(raiz.m.hoja) + 1) % raiz.m.conGente.length]
    }

    // --- armar: lo prueba tests/test_mural_egresados.py con node ---
    /// Qué va y dónde: { titulo, letra, hoja, hojas, conGente: [hojas con alguien], piezas: [{ texto, x, y, ancho, clase }] }.
    function armar(v) {
        // MIN: lo que se lee desde el fondo de un salón (la pantalla tiene 1080 de alto).
        const ANCHO = 1920, ALTO = 1080, MARGEN = 90, MAX = 54, MIN = 36
        let gente = []
        try { gente = JSON.parse(v.personas) } catch (e) { gente = [] }
        gente = (Array.isArray(gente) ? gente : []).filter(p => p && p.n && (!v.grupo || p.g === v.grupo))
        const todos = v.quienes === "todos", termino = v.termino === "si"
        const titulo = v.titulo || (v.grupo && gente.length ? gente[0].t || "" : "")
        const conCursos = !v.grupo && new Set(gente.map(p => p.g)).size > 1
        const arriba = MARGEN + (titulo ? 120 : 0), ancho = ANCHO - 2 * MARGEN

        // Cada nombre en su hoja, su columna y su renglón, con el título del curso adelante: nunca solo al pie de
        // una columna, y otra vez si el curso sigue en la hoja que viene.
        const repartir = (columnas, renglones) => {
            const l = []
            let hoja = 0, c = 0, r = 0
            const correr = () => { r = 0; if (++c === columnas) { c = 0; ++hoja } }
            const poner = x => { l.push(Object.assign({ hoja: hoja, c: c, r: r }, x)); if (++r === renglones) correr() }
            gente.forEach((p, i) => {
                const empieza = i === 0 || gente[i - 1].g !== p.g
                if (conCursos && p.t && (empieza || (c === 0 && r === 0))) {
                    if (r === renglones - 1 && r > 0) correr()
                    poner({ curso: p.t, g: p.g })
                }
                poner({ p: p })
            })
            return l
        }
        // La letra sale de la lista entera, no de los que ya pasaron: si no, todo saltaría con cada nombre. Y del
        // largo de casi todos: uno larguísimo se achica solo, sin achicar a los demás.
        const largos = gente.map(p => String(p.n).length).sort((a, b) => a - b)
        const largo = largos.length ? Math.max(8, largos[Math.floor((largos.length - 1) * 0.9)]) : 8
        const aLoAncho = c => (ancho / c - 40) / (largo * 0.58)
        const renglones = letra => Math.max(1, Math.floor((ALTO - arriba - MARGEN) / (letra * 1.5)))
        const pedidas = Math.max(0, Math.min(8, parseInt(v.columnas) || 0))
        let letra = 0, columnas = pedidas || 1
        for (let c = pedidas || 1; c <= (pedidas || 8); ++c)
            for (let x = Math.min(MAX, Math.floor(aLoAncho(c))); x >= MIN && x > letra; --x) {
                const l = repartir(c, renglones(x))
                if (!l.length || l[l.length - 1].hoja === 0) { letra = x; columnas = c }
            }
        if (!letra) { // no entran todos: varias hojas, con las columnas que dejan leer
            letra = MIN
            if (!pedidas) for (let c = 2; c <= 8; ++c) if (aLoAncho(c) >= MIN) columnas = c
        }
        const l = repartir(columnas, renglones(letra))

        const seVe = x => x.curso ? todos || gente.some(q => q.g === x.g && q.ya) : x.p.ya || todos
        const hojas = l.length ? l[l.length - 1].hoja + 1 : 1
        const conGente = Array.from(new Set(l.filter(x => x.p && seVe(x)).map(x => x.hoja)))
        // La de quien se ve ahora; si no, la que toca; si no, la del último que pasó.
        let ultimo = l.find(x => v.actual && x.p && x.p.id === v.actual)
        if (!ultimo && conGente.includes(v.hoja)) ultimo = { hoja: v.hoja }
        if (!ultimo && !termino) ultimo = l.filter(x => x.p && x.p.ya).pop()
        const hoja = ultimo ? ultimo.hoja : conGente[0] || 0
        const piezas = l.filter(x => x.hoja === hoja && seVe(x)).map(x => ({
            texto: String(x.curso || x.p.n), x: MARGEN + x.c * (ancho / columnas), y: arriba + x.r * letra * 1.5, ancho: ancho / columnas - 40,
            clase: x.curso ? "curso" : v.actual && x.p.id === v.actual ? "nuevo" : x.p.ya || termino ? "ya" : "falta" }))
        return { titulo: titulo, letra: letra, piezas: piezas, hoja: hoja, hojas: hojas, conGente: conGente }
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
            x: 90; y: 74; width: raiz.m.conGente.length > 1 ? 1540 : 1740; elide: Text.ElideRight; textFormat: Text.PlainText; maximumLineCount: 1
            text: raiz.m.titulo; color: raiz.t.fuerte; renderType: Text.QtRendering
            font { family: titular.name; pixelSize: 76; weight: Font.Bold }
        }
        Text {
            visible: raiz.m.conGente.length > 1
            anchors { right: parent.right; rightMargin: 90 }
            y: 92; textFormat: Text.PlainText; renderType: Text.QtRendering
            text: (raiz.m.conGente.indexOf(raiz.m.hoja) + 1) + " / " + raiz.m.conGente.length
            color: raiz.t.tenue; font { family: normal.name; pixelSize: 40; weight: Font.Bold }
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
                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: Math.round(raiz.m.letra * 0.66)
                    text: pieza.modelData.texto
                    opacity: pieza.modelData.clase === "falta" ? 0.7 : 1
                    color: pieza.nuevo ? raiz.t.sobreAcento : pieza.modelData.clase === "curso" ? raiz.t.fuerte : pieza.modelData.clase === "falta" ? raiz.t.tenue : raiz.t.tinta
                    font { family: pieza.modelData.clase === "curso" ? titular.name : normal.name; pixelSize: raiz.m.letra; weight: Font.Bold }
                }
                Rectangle { visible: pieza.modelData.clase === "curso"; y: parent.height; width: Math.min(parent.width, nombre.paintedWidth); height: 4; color: raiz.t.acento }
                NumberAnimation on scale { running: pieza.nuevo; from: 1.35; to: 1; duration: 650; easing.type: Easing.OutCubic }
                NumberAnimation on opacity { running: pieza.nuevo; from: 0; to: 1; duration: 350 }
            }
        }
    }
}
