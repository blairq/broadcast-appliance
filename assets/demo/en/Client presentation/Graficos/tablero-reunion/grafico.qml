// El tablero de la reunión: el tema de ahora, los temas, quién hace qué o lo que se decidió. Los datos los
// manda la herramienta de la ventana (oficio «acuerdos»), los mismos de la página; acá solo se dibujan.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    property string muestra: "ahora"
    property string lugar: "derecha"
    property string tema: "coral"
    property string sigue: "si" // lo mira la ventana (Reuniones.qml)
    property string letra: "normal"
    property var renglones: 6
    property var tanda: 0 // cuando no entran todas: 0 las primeras, 1 las que siguen…
    property var ahora: ""
    property var temas: ""
    property var tareas: ""
    property var decisiones: ""
    /// La pone el sistema cuando cambia algo que ya está en pantalla: no vuelve a entrar.
    property bool sinEntrada: false

    readonly property var paletas: ({
        coral: { fondo: "#ffffff", tinta: "#1c2326", tenue: "#566166", acento: "#0f5c63", linea: "#dde3e4", alerta: "#b3261e" },
        bosque: { fondo: "#fbfcfa", tinta: "#17261f", tenue: "#54655c", acento: "#1f6350", linea: "#d5e3db", alerta: "#b3261e" },
        ciruela: { fondo: "#fdfafb", tinta: "#2b1522", tenue: "#6d5563", acento: "#6d2e55", linea: "#e6d4dd", alerta: "#a8200d" },
        noche: { fondo: "#14191b", tinta: "#f0f4f4", tenue: "#a3b0b2", acento: "#ff7657", linea: "#35474a", alerta: "#ffb4a8" }
    })
    readonly property var c: paletas[tema.toLowerCase()] || paletas.coral
    /// La de la ventana de OurMeet; donde no esté, la del sistema.
    readonly property string familia: "Figtree"
    /// Un valor que no existe no puede dejar la imagen vacía sin que nadie sepa por qué.
    readonly property string que: ["ahora", "temas", "tareas", "decisiones", "nada"].includes(muestra.toLowerCase()) ? muestra.toLowerCase() : "ahora"
    function leer(v) {
        if (v && typeof v === "object") return v
        try { return JSON.parse(v) || {} } catch (e) { return {} }
    }
    readonly property var dato: leer(que === "temas" ? temas : que === "tareas" ? tareas : que === "decisiones" ? decisiones : que === "ahora" ? ahora : "")
    readonly property bool esAhora: que === "ahora"
    FontMetrics { id: medida; font { family: raiz.familia; pixelSize: 30 * raiz.k; weight: Font.Bold } }
    /// Lo que ocupa un renglón: el título en una o dos líneas y, si tiene, el detalle.
    function altoDe(f) {
        const lineas = medida.advanceWidth(f.titulo || "") > caja.width - 76 ? 2 : 1
        return (37 * lineas + (f.detalle ? 34 : 0) + 22) * k + 6
    }
    /// Cuántos entran desde `desde`, contando el «y 3 más»: antes que cortar uno al medio, se dice que falta.
    function entran(l, desde, n) {
        let alto = 90 * k, i = desde
        while (i < l.length && i - desde < n && (alto += altoDe(l[i])) <= 740) ++i
        return Math.max(1, i - desde)
    }
    readonly property var todas: dato.filas || []
    readonly property int tope: telefono ? 3 : Math.max(1, Math.min(12, parseInt(renglones) || 6))
    /// Dónde empieza cada tanda: [0, 5, 10].
    readonly property var tandas: {
        const c = []
        for (let i = 0; i < todas.length; i += entran(todas, i, tope)) c.push(i)
        return c
    }
    readonly property int desde: {
        const n = parseInt(tanda) || 0
        if (n > 0 && tandas.length > 0) return tandas[n % tandas.length]
        // Los temas arrancan en el de ahora: con muchos, los ya tratados son los que sobran.
        let d = 0
        if (tandas.length > 1) {
            const i = Math.max(0, todas.findIndex(x => x.estado === "actual"))
            while (d < i && d + entran(todas, d, tope) < todas.length) ++d
        }
        return d
    }
    readonly property var filas: todas.slice(desde, desde + entran(todas, desde, tope))
    /// Lo que no se ve y todavía importa: los temas ya tratados no se cuentan.
    readonly property int quedan: todas.filter((x, i) => x.estado !== "hecho" && (i < desde || i >= desde + filas.length)).length
    readonly property bool hay: esAhora ? !!dato.titulo : filas.length > 0
    readonly property real k: telefono ? 2 : letra === "grande" ? 1.3 : letra === "chica" ? 0.82 : 1
    /// Para el que mira desde un teléfono de pie: todo el ancho y pocos renglones, bien grandes.
    readonly property bool telefono: letra === "telefono"
    readonly property bool ancho: telefono || lugar === "completo"
    readonly property bool izquierda: lugar === "izquierda"

    Rectangle {
        id: caja
        visible: raiz.hay
        width: raiz.ancho ? raiz.width - 120 : Math.round(600 * Math.max(1, raiz.k))
        height: Math.min(cuerpo.implicitHeight + 64, 800)
        clip: true
        y: 56
        readonly property real quieta: raiz.ancho || raiz.izquierda ? 60 : raiz.width - width - 60
        x: quieta
        radius: 18
        color: raiz.c.fondo
        opacity: raiz.sinEntrada ? 1 : 0
        transform: Translate { id: corre; x: raiz.sinEntrada ? 0 : raiz.izquierda || raiz.ancho ? -40 : 40 }
        NumberAnimation on opacity { running: !raiz.sinEntrada; to: 1; duration: 350 }
        NumberAnimation { target: corre; property: "x"; running: !raiz.sinEntrada; to: 0; duration: 450; easing.type: Easing.OutCubic }

        Column {
            id: cuerpo
            x: 34; y: 30
            width: parent.width - 68
            spacing: 14 * raiz.k

            Text {
                width: parent.width; wrapMode: Text.WordWrap; textFormat: Text.PlainText; renderType: Text.QtRendering
                text: raiz.dato.rotulo || ""
                color: raiz.c.acento; font { family: raiz.familia; pixelSize: 26 * raiz.k; weight: Font.Bold }
            }
            Text {
                visible: raiz.esAhora
                width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight
                textFormat: Text.PlainText; renderType: Text.QtRendering
                text: raiz.dato.titulo || ""
                color: raiz.c.tinta; font { family: raiz.familia; pixelSize: 46 * raiz.k; weight: Font.Bold }
            }
            Repeater {
                model: raiz.esAhora ? [raiz.dato.quien, raiz.dato.hasta, raiz.dato.sigue].filter(x => !!x) : []
                Text {
                    required property string modelData
                    width: cuerpo.width; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                    textFormat: Text.PlainText; renderType: Text.QtRendering
                    text: modelData
                    color: raiz.c.tenue; font { family: raiz.familia; pixelSize: 28 * raiz.k }
                }
            }
            Repeater {
                model: raiz.esAhora ? [] : raiz.filas
                Column {
                    id: fila
                    required property var modelData
                    required property int index
                    readonly property bool pasado: modelData.estado === "hecho"
                    readonly property bool actual: modelData.estado === "actual"
                    width: cuerpo.width
                    spacing: 4 * raiz.k
                    opacity: pasado ? 0.6 : 1
                    Rectangle { visible: fila.index > 0; width: parent.width; height: 2; color: raiz.c.linea }
                    Item { width: 1; height: 4 }
                    Text {
                        width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                        textFormat: Text.PlainText; renderType: Text.QtRendering
                        text: fila.modelData.titulo || ""
                        color: fila.actual ? raiz.c.acento : raiz.c.tinta
                        font { family: raiz.familia; pixelSize: 30 * raiz.k; weight: fila.actual ? Font.Bold : Font.DemiBold; strikeout: fila.pasado }
                    }
                    Text {
                        visible: text !== ""
                        width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; renderType: Text.QtRendering
                        text: fila.modelData.detalle || ""
                        color: fila.modelData.estado === "vencida" ? raiz.c.alerta : raiz.c.tenue
                        font { family: raiz.familia; pixelSize: 24 * raiz.k; weight: fila.modelData.estado === "vencida" ? Font.Bold : Font.Normal }
                    }
                }
            }
            Text {
                visible: !raiz.esAhora && raiz.quedan > 0
                renderType: Text.QtRendering; textFormat: Text.PlainText
                text: String(raiz.dato.mas || "+%1").replace("%1", raiz.quedan)
                color: raiz.c.tenue; font { family: raiz.familia; pixelSize: 24 * raiz.k }
            }
        }
    }
}
