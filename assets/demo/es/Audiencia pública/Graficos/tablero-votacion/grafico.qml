// Tablero de la votación: qué se vota, cómo votó cada uno y cómo salió.
//
// Los datos son los de la sesión o la urna, y nadie los escribe dos veces: los
// pone el programa (AsambleaViewModel::rotulos) cada vez que cambian. Mientras
// se vota muestra quiénes ya votaron, no qué: un dedo mal puesto no sale al
// aire. Al proclamar, cada banca toma el color y la señal de su voto.
//
// «forma»: hemiciclo (una banca por voto), lista (con los nombres), totales
// (barras) o franja (abajo, con la sala a la vista). «auto» elige sola: si cada
// banca trae su lugar (x, y), las dibuja como están en la sala.
// «tema»: el de la versión, o uno propio; «colores» pisa cualquiera de sus tonos.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string asunto: "Asunto que se vota"
    property string mayoria: ""
    property string resultado: ""
    /// «si», «no» o vacío (una elección, un empate).
    property string aprobado: ""
    property string afirmativos: "0"
    property string negativos: "0"
    property string abstenciones: "0"
    property string noParticipan: "0"
    /// [{nombre, grupo, banca, voto, x, y}]: afirmativo, negativo, abstencion, no_participa o vacío.
    /// `x`, `y`: dónde está, en anchos de banca desde la presidencia (y hacia arriba, negativo).
    property string votos: ""
    /// [{opcion, votos, peso}]: si viene, manda sobre los totales.
    property string opciones: ""
    /// Sobre cuánto se mide (los votos o el coeficiente de los que podían): llena la barra. Vacío: la que más sacó.
    property string sobre: ""
    /// Una secreta con muy pocos votos: no se dice el reparto. Si viene, no hay barras y se dice esto.
    property string reservado: ""
    property string votaron: ""
    property string habilitados: ""
    property string forma: "auto"
    property string parcial: "no"
    property string tema: "version"
    /// El tema elegido en la ventana: lo pone el programa.
    property string temaVersion: "recinto"
    /// Los colores de ese tema: {fondo, tinta, tenue, principal, acento, linea}. Lo pone el programa.
    property string coloresVersion: ""
    property string colores: ""
    property string textos: ""
    property int salidaEn: 0

    property var anteriores
    property bool sinEntrada: false

    // --- El tema ----------------------------------------------------------------
    readonly property var temas: ({
        recinto: { fondo: "#f7f9fb", tinta: "#0d2238", tenue: "#4c6075", linea: "#d2dde7", acento: "#134a7c", si: "#1b7f45", no: "#c4281c", abstencion: "#a06300" },
        bandera: { fondo: "#fafdff", tinta: "#0e2c44", tenue: "#4b6679", linea: "#cbe2f1", acento: "#7fc0ea", si: "#1b7f45", no: "#c4281c", abstencion: "#a06300" },
        marmol: { fondo: "#f7f6f3", tinta: "#25292d", tenue: "#5f6468", linea: "#dcd9d1", acento: "#b88c4a", si: "#1b7f45", no: "#b3261e", abstencion: "#8f5c00" },
        nocturna: { fondo: "#0b1622", tinta: "#ecf3f9", tenue: "#9db2c4", linea: "#274055", acento: "#75c3ef", si: "#3ecf7a", no: "#ff6b5e", abstencion: "#f0b13c" },
        contraste: { fondo: "#000000", tinta: "#ffffff", tenue: "#d8d8d8", linea: "#6b6b6b", acento: "#ffd400", si: "#5cff9d", no: "#ff8a80", abstencion: "#ffd400" }
    })
    function luz(color) { const q = Qt.color(color); return q.r * 0.299 + q.g * 0.587 + q.b * 0.114 }
    readonly property var c: {
        let base = temas[tema === "version" ? temaVersion : tema] || temas.recinto
        const v = tema === "version" ? leer(coloresVersion, {}) : {}
        if (v.fondo && v.tinta) {
            const oscuro = luz(v.fondo) < 0.5
            base = Object.assign({}, oscuro ? temas.nocturna : temas.recinto, { fondo: v.fondo, tinta: v.tinta })
            if (v.tenue) base.tenue = v.tenue
            if (v.linea) base.linea = v.linea
            // El principal, si se distingue del fondo; si no, el acento.
            base.acento = v.principal && Math.abs(luz(v.principal) - luz(v.fondo)) > 0.25 ? v.principal : v.acento || base.acento
        }
        return Object.assign({}, base, leer(colores, {}))
    }
    readonly property var t: Object.assign({ votacion: "Votación", si: "A favor", no: "En contra", abstencion: "Abstenciones", noVotan: "No votan",
                                             votaron: "Votaron %1 de %2", votos: "%1 votos", voto: "%1 voto", decimal: "," }, leer(textos, {}))
    function leer(texto, otro) { try { return texto ? JSON.parse(texto) : otro } catch (e) { return otro } }
    function letraSobre(color) { return color.r * 0.299 + color.g * 0.587 + color.b * 0.114 > 0.58 ? "#10161c" : "#ffffff" }

    // --- Los datos -----------------------------------------------------------------
    readonly property var lista: leer(votos, [])
    readonly property var propias: leer(opciones, [])
    readonly property bool cerrada: resultado !== ""
    readonly property bool seVe: cerrada || parcial === "si"
    readonly property int yaVotaron: votaron !== "" ? Number(votaron) : lista.filter(x => x.voto).length
    readonly property int cuantos: habilitados !== "" ? Number(habilitados) : lista.length
    readonly property string cual: forma !== "auto" && (forma === "totales" || forma === "franja" || lista.length > 0) ? forma
                                   : propias.length > 0 || lista.length === 0 || lista.length > 120 ? "totales" : "hemiciclo"
    readonly property var barras: {
        if (reservado !== "") return []
        if (propias.length > 0) {
            // Sin verde ni rojo: ninguna opción es «la buena». La que va primera, con el color del tema.
            const cuanto = o => o.peso !== undefined && o.peso !== null && o.peso !== "" ? Number(o.peso) : Number(o.votos) || 0
            const tope = Math.max(...propias.map(cuanto))
            return propias.slice(0, 8).map(o => ({ texto: String(o.opcion || ""), votos: Number(o.votos) || 0, peso: o.peso !== undefined && o.peso !== null && o.peso !== "" ? Number(o.peso) : null, color: cuanto(o) === tope && tope > 0 ? c.acento : c.tenue }))
        }
        const l = [ { texto: t.si, votos: Number(afirmativos), color: c.si }, { texto: t.no, votos: Number(negativos), color: c.no }, { texto: t.abstencion, votos: Number(abstenciones), color: c.abstencion } ]
        if (Number(noParticipan) > 0) l.push({ texto: t.noVotan, votos: Number(noParticipan), color: c.tenue })
        return l
    }
    readonly property real mayor: Math.max(1, ...barras.map(b => b.peso !== undefined && b.peso !== null ? b.peso : b.votos))
    readonly property real entera: Math.max(1, barras.reduce((s, b) => s + (b.peso !== undefined && b.peso !== null ? b.peso : b.votos), 0))
    readonly property real todo: Number(sobre) > 0 ? Number(sobre) : propias.length > 0 ? mayor : entera
    function conVotos(n) { return (Number(n) === 1 ? t.voto : t.votos).replace("%1", cifra(n)) }
    /// El coeficiente, como parte del total si se sabe cuánto es.
    function peso(n) { return Number(sobre) > 0 ? cifra(n * 100 / Number(sobre)) + " %" : cifra(n) }
    function cifra(n) { return String(Math.round(Number(n) * 100) / 100).replace(".", t.decimal) }
    function tono(voto) { return voto === "afirmativo" ? c.si : voto === "negativo" ? c.no : voto === "abstencion" ? c.abstencion : c.tenue }
    readonly property color tonoResultado: aprobado === "si" ? c.si : aprobado === "no" ? c.no : c.acento

    // --- Entrar y salir ----------------------------------------------------------------
    property real avance: sinEntrada ? 1 : 0
    NumberAnimation on avance { running: !raiz.sinEntrada; from: 0; to: 1; duration: 520; easing.type: Easing.OutCubic }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: raiz.salidaEn }
        NumberAnimation { target: raiz; property: "avance"; to: 0; duration: 380; easing.type: Easing.InCubic }
    }

    component Letra: Text {
        color: raiz.c.tinta
        font.family: "Libre Franklin Thin" // va en data/fonts con las demás
        textFormat: Text.PlainText
        renderType: Text.QtRendering
    }
    // La señal de cada voto, además del color: tilde, cruz o raya.
    component Senal: Item {
        id: senal
        property string voto: ""
        property color tinta: "white"
        readonly property real g: Math.max(2, width * 0.13)
        Repeater {
            model: senal.voto === "afirmativo" ? [ [0.345, 0.575, 0.27, 45], [0.585, 0.49, 0.49, -52] ] : senal.voto === "negativo" ? [ [0.5, 0.5, 0.62, 45], [0.5, 0.5, 0.62, -45] ]
                   : senal.voto === "abstencion" ? [ [0.5, 0.5, 0.54, 0] ] : []
            delegate: Rectangle {
                required property var modelData
                width: senal.width * modelData[2]; height: senal.g; radius: height / 2; color: senal.tinta
                x: senal.width * modelData[0] - width / 2; y: senal.height * modelData[1] - height / 2
                rotation: modelData[3]; antialiasing: true
            }
        }
    }
    // Una banca: vacía si falta, llena si ya votó, y con su voto al proclamar.
    component Banca: Rectangle {
        id: banca
        property var dato: ({})
        readonly property bool voto: !!dato.voto
        readonly property color lleno: raiz.seVe ? raiz.tono(dato.voto) : raiz.c.acento
        radius: width / 2
        // Mientras no se ve qué votó, el que no vota se dibuja como los demás.
        readonly property bool hueca: !voto || (raiz.seVe && dato.voto === "no_participa")
        color: hueca ? "transparent" : lleno
        border { width: Math.max(2, width * 0.05); color: voto ? lleno : raiz.c.linea }
        Senal { anchors.fill: parent; visible: raiz.seVe && banca.voto; voto: banca.dato.voto || ""; tinta: raiz.letraSobre(banca.color) }
        Letra { anchors.centerIn: parent; visible: !(raiz.seVe && banca.voto) && banca.width > 40; text: banca.dato.banca || ""
                color: !banca.hueca ? raiz.letraSobre(banca.color) : raiz.c.tenue
                font { pixelSize: Math.round(banca.width * 0.36); weight: Font.Bold } }
    }
    component Resultado: Rectangle {
        color: raiz.cerrada ? raiz.tonoResultado : "transparent"
        border { width: raiz.cerrada ? 0 : 2; color: raiz.c.linea }
        radius: 14
        readonly property color letra: raiz.cerrada ? raiz.letraSobre(color) : raiz.c.tinta
        Letra {
            anchors { fill: parent; leftMargin: 24; rightMargin: 24 }
            verticalAlignment: Text.AlignVCenter; horizontalAlignment: Text.AlignHCenter
            text: raiz.cerrada ? raiz.resultado : raiz.cuantos > 0 ? raiz.t.votaron.replace("%1", raiz.yaVotaron).replace("%2", raiz.cuantos) : raiz.t.votacion
            color: parent.letra; fontSizeMode: Text.Fit; minimumPixelSize: 20; wrapMode: Text.WordWrap
            font { pixelSize: Math.min(56, parent.height * 0.5, parent.width * 0.11); weight: Font.Bold }
        }
    }
    component Barras: Column {
        id: barrasDe
        property int letra: 30
        spacing: Math.min(34, Math.max(10, (height - raiz.barras.length * letra * 2.2) / Math.max(1, raiz.barras.length)))
        Repeater {
            model: raiz.barras
            delegate: Column {
                id: renglon
                required property var modelData
                required property int index
                readonly property real n: modelData.peso !== undefined && modelData.peso !== null ? modelData.peso : modelData.votos
                width: barrasDe.width
                spacing: 8
                Item {
                    width: parent.width; height: barrasDe.letra * 1.25
                    Letra { anchors { left: parent.left; right: numero.left; rightMargin: 20; verticalCenter: parent.verticalCenter } text: renglon.modelData.texto; elide: Text.ElideRight
                            font { pixelSize: barrasDe.letra; weight: Font.DemiBold } }
                    Letra { id: numero; anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            text: renglon.modelData.peso !== undefined && renglon.modelData.peso !== null ? raiz.peso(renglon.n) + " · " + raiz.conVotos(renglon.modelData.votos) : raiz.cifra(renglon.n)
                            font { pixelSize: barrasDe.letra * 1.1; weight: Font.Bold } }
                }
                Rectangle {
                    width: parent.width; height: Math.max(10, barrasDe.letra * 0.55); radius: height / 2; color: raiz.c.linea
                    Rectangle { height: parent.height; radius: height / 2; color: renglon.modelData.color; visible: renglon.n > 0
                                width: Math.max(height, parent.width * Math.min(1, renglon.n / raiz.todo)) * raiz.avance }
                }
            }
        }
    }

    // --- Pantalla completa -----------------------------------------------------------------
    Rectangle {
        id: hoja
        visible: raiz.cual !== "franja"
        width: parent.width; height: parent.height
        color: raiz.c.fondo
        opacity: raiz.avance
        Rectangle { width: parent.width * raiz.avance; height: 12; color: raiz.c.acento }

        Letra { id: arriba; x: 110; y: 74; text: raiz.t.votacion + (raiz.mayoria !== "" ? "  ·  " + raiz.mayoria : ""); color: raiz.c.tenue
                width: parent.width - 400; elide: Text.ElideRight; font { pixelSize: 32; weight: Font.DemiBold } }
        Letra { id: titulo; x: 110; y: 122; width: parent.width - 400; height: 150; text: raiz.asunto; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                fontSizeMode: Text.Fit; minimumPixelSize: 34; font { pixelSize: 60; weight: Font.Bold } }

        // Las bancas en arcos: cuantas más, más filas.
        Item {
            id: arcos
            visible: raiz.cual === "hemiciclo"
            x: 110; y: 310; width: 1020; height: 660
            readonly property int n: raiz.lista.length
            /// Como es la sala de verdad (asamblea/Cuerpo::lugares).
            readonly property bool deVerdad: raiz.forma === "auto" && n > 0 && raiz.lista.every(b => typeof b.x === "number" && typeof b.y === "number")
            readonly property real medio: deVerdad ? Math.max(1, ...raiz.lista.map(b => Math.abs(b.x))) : 1
            readonly property real techo: deVerdad ? Math.min(...raiz.lista.map(b => b.y)) : 0
            readonly property real piso: deVerdad ? Math.max(0, ...raiz.lista.map(b => b.y)) : 0
            readonly property real unidad: Math.min(135, width / (2 * medio + 1), (height - 60) / (piso - techo + 1))
            // Con pocas filas, al medio de la hoja.
            readonly property real origen: (height - 40 + (piso - techo + 1) * unidad) / 2 - (piso + 0.5) * unidad
            readonly property int filas: n <= 13 ? 1 : n <= 30 ? 2 : n <= 60 ? 3 : n <= 90 ? 4 : 5
            readonly property real afuera: Math.min(width / 2, height * 0.88)
            readonly property real paso: filas === 1 ? 0 : afuera * 0.56 / (filas - 1 + 0.5)
            // Cada arco lleva bancas en proporción a su largo.
            readonly property var lugares: {
                if (deVerdad) return raiz.lista.map(b => ({ x: b.x * unidad, y: height - 60 - origen - b.y * unidad }))
                const radios = [], out = []
                for (let f = 0; f < filas; ++f) radios.push(afuera - lado / 2 - f * paso)
                const suma = radios.reduce((a, b) => a + b, 0)
                const cada = radios.map(r => Math.floor(n * r / suma))
                for (let k = 0; cada.reduce((a, b) => a + b, 0) < n; ++k) ++cada[k % filas]
                for (let f = 0; f < filas; ++f)
                    for (let i = 0; i < cada[f]; ++i) {
                        const a = cada[f] === 1 ? Math.PI / 2 : Math.PI * (1 - i / (cada[f] - 1))
                        out.push({ x: radios[f] * Math.cos(a), y: radios[f] * Math.sin(a), a: a, f: f })
                    }
                // De izquierda a derecha, como se sientan: el orden de las bancas.
                return out.sort((p, q) => q.a - p.a || p.f - q.f)
            }
            readonly property real lado: deVerdad ? unidad * 0.86 : Math.min(filas === 1 ? 118 : paso * 0.84, Math.PI * afuera * 0.8 / Math.max(1, Math.ceil(n / filas)))
            Repeater {
                model: arcos.n
                delegate: Banca {
                    required property int index
                    readonly property var lugar: arcos.lugares[index] || ({ x: 0, y: 0 })
                    dato: raiz.lista[index] || ({})
                    width: arcos.lado; height: width
                    x: arcos.width / 2 + lugar.x - width / 2
                    y: arcos.height - 60 - lugar.y - height / 2
                    scale: Math.max(0, Math.min(1, raiz.avance * 1.6 - 0.6 * index / Math.max(1, arcos.n)))
                }
            }
            Letra { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: arcos.filas === 1 ? 110 : 20 }
                    visible: !arcos.deVerdad // ahí lo dice el cartel del costado
                    text: !raiz.cerrada && raiz.cuantos > 0 ? raiz.yaVotaron + " / " + raiz.cuantos : ""; color: raiz.c.tenue; font { pixelSize: 44; weight: Font.Bold } }
        }
        // Los nombres, por columnas.
        Grid {
            id: nombres
            visible: raiz.cual === "lista"
            x: 110; y: 310
            readonly property int columnas: raiz.lista.length <= 10 ? 1 : raiz.lista.length <= 24 ? 2 : 3
            readonly property int renglones: Math.max(1, Math.ceil(raiz.lista.length / columnas))
            readonly property real alto: Math.min(74, 660 / renglones)
            rows: renglones; columns: columnas; flow: Grid.TopToBottom
            columnSpacing: 36
            Repeater {
                model: nombres.visible ? raiz.lista : []
                delegate: Item {
                    required property var modelData
                    width: (1060 - 36 * (nombres.columnas - 1)) / nombres.columnas; height: nombres.alto
                    Banca { id: marca; dato: parent.modelData; width: nombres.alto * 0.72; height: width; anchors.verticalCenter: parent.verticalCenter }
                    Letra { anchors { left: marca.right; leftMargin: 16; right: parent.right; verticalCenter: parent.verticalCenter }
                            text: parent.modelData.nombre + (nombres.columnas < 3 && parent.modelData.grupo ? "  ·  " + parent.modelData.grupo : ""); elide: Text.ElideRight
                            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 20
                            font { pixelSize: Math.min(34, nombres.alto * 0.5); weight: Font.DemiBold } }
                }
            }
        }
        // A la derecha (o al centro, sin bancas): los totales y el resultado.
        Item {
            readonly property bool solo: raiz.cual === "totales"
            x: solo ? 260 : 1230; y: 330
            width: solo ? 1400 : 580; height: 640
            Barras { visible: raiz.seVe && raiz.reservado === ""; width: parent.width; height: parent.height - 190; letra: parent.solo ? (raiz.barras.length > 5 ? 28 : 40) : 32 }
            Letra { visible: raiz.seVe && raiz.reservado !== ""; width: parent.width; height: parent.height - 190; text: raiz.reservado; color: raiz.c.tenue
                    wrapMode: Text.WordWrap; verticalAlignment: Text.AlignVCenter; horizontalAlignment: parent.solo ? Text.AlignHCenter : Text.AlignLeft
                    fontSizeMode: Text.Fit; minimumPixelSize: 24; font { pixelSize: parent.solo ? 44 : 34; weight: Font.DemiBold } }
            Resultado { width: parent.width; height: parent.solo ? 130 : 150; y: raiz.seVe ? parent.height - height : (parent.height - height) / 2 }
        }
    }

    // --- Franja: abajo, con la sala a la vista ---------------------------------------------------
    Rectangle {
        visible: raiz.cual === "franja"
        x: 80; width: parent.width - 160; height: 210; radius: 20
        y: parent.height - (height + 70) * raiz.avance + 0
        opacity: raiz.avance
        color: raiz.c.fondo
        border { width: 2; color: raiz.c.linea }
        Rectangle { x: 0; y: 24; width: 10; height: parent.height - 48; color: raiz.c.acento }
        Letra { x: 44; y: 28; width: 820; text: raiz.t.votacion + (raiz.mayoria !== "" ? "  ·  " + raiz.mayoria : ""); color: raiz.c.tenue; elide: Text.ElideRight; font { pixelSize: 26; weight: Font.DemiBold } }
        Letra { x: 44; y: 66; width: 820; height: 118; text: raiz.asunto; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; fontSizeMode: Text.Fit; minimumPixelSize: 24
                verticalAlignment: Text.AlignVCenter; font { pixelSize: 42; weight: Font.Bold } }
        Row {
            visible: raiz.seVe
            anchors { right: sale.left; rightMargin: 36; verticalCenter: parent.verticalCenter }
            spacing: 6
            Repeater {
                model: raiz.barras.slice(0, 3)
                delegate: Column {
                    required property var modelData
                    width: 150
                    Letra { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: modelData.color; text: modelData.peso !== undefined && modelData.peso !== null ? raiz.peso(modelData.peso) : raiz.cifra(modelData.votos)
                            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 24; font { pixelSize: 70; weight: Font.Bold } }
                    Letra { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: raiz.c.tenue; text: modelData.texto; elide: Text.ElideRight; font { pixelSize: 20; weight: Font.DemiBold } }
                }
            }
        }
        Resultado { id: sale; anchors { right: parent.right; rightMargin: 36; verticalCenter: parent.verticalCenter } width: 340; height: 120 }
    }
}
