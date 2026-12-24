// El árbol de resultados: las rondas de una llave, hasta el campeón. Es un solo dibujo para la escena, la
// ventana de OurMatch y la imagen que se manda por mensaje; de acá lo copia tools/generar/arbol.py.
//
// «llave» es un texto JSON, [{n: ronda, p: [{l, v: los equipos, sl, sv: sus siglas, cl, cv: sus colores, el, ev: sus escudos,
// tl, tv: los tantos, pl, pv: los penales, m: por qué no se jugó («Se retiró»), h: la hora, g: quién pasó, libre, juega, r: resaltado}]}]; el
// partido i de una ronda alimenta al i/2 de la que sigue. «tercero» es uno solo de esos partidos. Lo escribe
// el programa con el torneo cargado (src/app/oficio/Torneo.cpp, `rotulos`) o plugin.py con lo que se pegue.
import QtQuick

Item {
    id: raiz
    width: 1920
    height: 1080

    // --- Parámetros -----------------------------------------------------------
    property string titulo: ""
    property string llave: ""
    property string campeon: ""
    property string escudoCampeon: ""
    property string tercero: ""
    property string forma: "derecha"     // o «centro»: una mitad de cada lado y la final en el medio
    property string siglas: ""           // «si»: el nombre corto en lugar del entero
    property string carpeta: ""          // donde están los escudos
    property string textoCampeon: "Campeón"
    property string textoTercero: "Tercer puesto"
    property color fondo: "#0a1a3a" // color fijo: el que trae el tema lo reemplaza
    property color tinta: "#ffffff" // color fijo: el que trae el tema lo reemplaza
    property color tenue: "#c3d3ee" // color fijo: el que trae el tema lo reemplaza
    property color principal: "#2563eb" // color fijo: el que trae el tema lo reemplaza
    property color sobrePrincipal: "#ffffff" // color fijo: el que trae el tema lo reemplaza
    property color acento: "#facc15" // color fijo: el que trae el tema lo reemplaza
    property color sobreAcento: "#1c1600" // color fijo: el que trae el tema lo reemplaza
    property color tarjeta: "#142a57" // color fijo: el que trae el tema lo reemplaza
    property color linea: "#2f4a80" // color fijo: el que trae el tema lo reemplaza
    /// El que se lee sobre las tarjetas: los tantos y las líneas de quien pasó.
    property color fuerte: "#facc15" // color fijo: el que trae el tema lo reemplaza
    property int salidaEn: 0

    readonly property string familia: "Liberation Sans Narrow"
    readonly property string familiaTitulo: "Rubik"
    readonly property color juega: "#e5283a" // color fijo: el rojo de «en juego»
    readonly property var todas: { try { return JSON.parse(llave) } catch (e) { return [] } }
    readonly property var deTercero: { try { return tercero ? JSON.parse(tercero) : null } catch (e) { return null } }
    // Más de ocho cruces por columna no se leen desde el sillón: la llave pasa por partes, y la última va de
    // los cuartos de final al campeón.
    // Con la final en el medio y más de ocho equipos, los nombres enteros solo entran desde los cuartos: esa es la
    // última parte. Con nombres cortos entran hasta treinta y dos en una sola.
    readonly property bool juntos: forma === "centro" && siglas !== ""
    readonly property int largas: todas.length === 0 ? 1 : Math.ceil(todas[0].p.length / (juntos ? 16 : 8))
    readonly property int partes: largas > 1 ? largas + 1 : forma === "centro" && !juntos && todas.length > 3 ? 2 : 1
    property int parte: 0
    /// Apagado, se queda en la parte que le digan (la imagen que se guarda).
    property bool pasa: true
    readonly property bool enFinal: partes === 1 || parte >= partes - 1
    readonly property var rondas: partes === 1 ? todas : enFinal ? todas.slice(-3)
        : todas.filter(r => r.p.length >= largas).map(r => { const c = r.p.length / largas; return { n: r.n, p: r.p.slice(parte * c, (parte + 1) * c) } })
    readonly property int cuantas: rondas.length
    readonly property bool alCentro: forma === "centro" && cuantas > 1 && enFinal
    readonly property bool conResaltados: todas.some(r => r.p.some(p => p.r))
    /// Con la final en el medio y muchos equipos las cajas son angostas: van las siglas, y la hora solo donde
    /// todavía no se sabe quién juega.
    readonly property bool cortos: siglas !== "" || (alCentro && arbol.caja < 230)
    onPartesChanged: parte = 0
    readonly property real anchoHora: alCentro ? 2.3 : 2.8
    function conHora(p) { return !!p.h && !p.libre && (p.tl === "" || p.tl === undefined) && !(arbol.caja < 230 && (p.l || p.v)) }
    function ruta(archivo) {
        if (!archivo || !carpeta) return ""
        const c = carpeta.replace(/\\/g, "/")
        return "file://" + (c.startsWith("/") ? "" : "/") + encodeURI(c + "/" + archivo).replace(/#/g, "%23").replace(/\?/g, "%3F")
    }

    component Letra: Text {
        color: raiz.tinta
        elide: Text.ElideRight
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        font.family: raiz.familia
        renderType: Text.QtRendering
    }

    /// Un equipo adentro de su cruce: escudo o color, nombre y tantos.
    component Lado: Item {
        id: l
        property var p
        property bool local: true
        property real letra: 28
        readonly property string quien: (local ? p.l : p.v) || ""
        readonly property var goles: local ? p.tl : p.tv
        readonly property var penales: local ? p.pl : p.pv
        readonly property bool gana: p.g === (local ? "local" : "visitante")
        Rectangle {
            visible: l.quien !== "" && !insignia.visible && !(l.p.libre && !l.gana)
            x: 10; anchors.verticalCenter: parent.verticalCenter
            width: 12; height: parent.height * 0.62; radius: 3
            color: (l.local ? l.p.cl : l.p.cv) || raiz.tenue
            border { width: 1; color: raiz.linea }
        }
        Image {
            id: insignia
            visible: status === Image.Ready
            x: 8; anchors.verticalCenter: parent.verticalCenter
            width: parent.height * 0.8; height: width
            sourceSize: Qt.size(128, 128)
            fillMode: Image.PreserveAspectFit
            source: raiz.ruta(l.local ? l.p.el : l.p.ev)
        }
        Letra {
            anchors { left: parent.left; right: cuenta.left; top: parent.top; bottom: parent.bottom
                      leftMargin: insignia.visible ? insignia.width + 18 : 34; rightMargin: raiz.conHora(l.p) ? l.letra * raiz.anchoHora + 3 : 8 }
            objectName: "nombre"
            text: raiz.cortos && (l.local ? l.p.sl : l.p.sv) ? (l.local ? l.p.sl : l.p.sv) : l.quien
            color: l.p.g && !l.gana ? raiz.tenue : raiz.tinta
            // El que no entra en un renglón va en dos o tres, más chico: entero, siempre.
            wrapMode: Text.WordWrap; maximumLineCount: 4; lineHeight: 0.86
            fontSizeMode: Text.Fit; minimumPixelSize: 12
            font { pixelSize: l.letra; weight: l.gana ? Font.Bold : Font.Normal }
        }
        Letra {
            id: cuenta
            anchors { right: parent.right; rightMargin: 14; top: parent.top; bottom: parent.bottom }
            readonly property bool noJugo: !!l.p.m && !!l.p.g && !l.gana
            width: noJugo ? Math.min(implicitWidth, l.width * 0.3) : implicitWidth
            wrapMode: noJugo ? Text.WordWrap : Text.NoWrap; maximumLineCount: noJugo ? 3 : 1; fontSizeMode: noJugo ? Text.Fit : Text.FixedSize; minimumPixelSize: 9; lineHeight: noJugo ? 0.86 : 1
            horizontalAlignment: Text.AlignRight
            text: noJugo ? l.p.m : l.goles === "" || l.goles === undefined || l.p.libre ? "" : l.goles + (l.penales === undefined || l.penales === null ? "" : " (" + l.penales + ")")
            color: l.gana || !l.p.g ? raiz.fuerte : raiz.tenue
            font { family: noJugo ? raiz.familia : raiz.familiaTitulo; pixelSize: l.letra * (noJugo ? 0.74 : 1.08); weight: noJugo ? Font.Bold : Font.Black }
        }
    }
    component Cruce: Rectangle {
        id: cruce
        property var p: ({})
        readonly property real letra: Math.max(16, Math.min(34, height * 0.28))
        radius: 10
        color: raiz.tarjeta
        opacity: raiz.conResaltados && !p.r && !p.juega ? 0.5 : 1
        border { width: p.r ? 5 : p.juega ? 4 : 1; color: p.r ? raiz.fuerte : p.juega ? raiz.juega : raiz.linea }
        Lado { width: parent.width; height: parent.height / 2; p: cruce.p; letra: cruce.letra }
        Rectangle { x: 10; y: parent.height / 2; width: parent.width - 20; height: 1; color: raiz.linea }
        Lado { y: parent.height / 2; width: parent.width; height: parent.height / 2; p: cruce.p; local: false; letra: cruce.letra }
        Rectangle {
            visible: raiz.conHora(cruce.p)
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            width: cruce.letra * raiz.anchoHora; height: cruce.letra * 1.4; color: raiz.tarjeta
            Letra { anchors.fill: parent; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideNone; text: cruce.p.h || ""; color: raiz.tenue; font.pixelSize: cruce.letra * raiz.anchoHora / 3.04 }
        }
    }

    Item {
        id: contenido
        width: raiz.width; height: raiz.height
        Rectangle { anchors.fill: parent; color: raiz.fondo }
        Rectangle {
            width: parent.width; height: 132; color: raiz.principal
            Letra { id: hoja; visible: raiz.partes > 1; anchors { right: parent.right; rightMargin: 80 } height: parent.height
                    text: (raiz.parte + 1) + " / " + raiz.partes; color: raiz.sobrePrincipal; font { family: raiz.familiaTitulo; pixelSize: 40; weight: Font.Bold } }
            Letra { x: 80; width: parent.width - 160 - (hoja.visible ? hoja.width + 40 : 0); height: parent.height; text: raiz.titulo; color: raiz.sobrePrincipal
                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 36; font { family: raiz.familiaTitulo; pixelSize: 68; weight: Font.Black } }
        }
        Item {
            id: arbol
            x: 80; y: 156; width: raiz.width - 160; height: raiz.height - y - 44
            readonly property int columnas: raiz.alCentro ? raiz.cuantas * 2 - 1 : raiz.cuantas + (raiz.enFinal ? 1 : 0)
            readonly property real paso: Math.min(620, width / columnas)
            readonly property real union: Math.min(56, paso * 0.17)
            readonly property real caja: paso - union
            readonly property real corrido: (width - paso * columnas + union) / 2
            readonly property real cabeza: 54
            readonly property int filas: raiz.cuantas === 0 ? 1 : Math.max(1, Math.ceil(raiz.rondas[0].p.length / (raiz.alCentro ? 2 : 1)))
            readonly property real alto: Math.min(132, (height - cabeza) / filas - 14)
            readonly property real medio: cabeza + (height - cabeza) / 2
            /// Del lado derecho del dibujo, con las uniones al revés.
            function espejo(r, i) { return raiz.alCentro && r < raiz.cuantas - 1 && i >= (raiz.rondas[r] || { p: [] }).p.length / 2 }
            function izquierda(r, i) { return corrido + paso * (espejo(r, i) ? columnas - 1 - r : r) }
            function centro(r, i) {
                const n = (raiz.rondas[r] || { p: [0] }).p.length / (raiz.alCentro && r < raiz.cuantas - 1 ? 2 : 1)
                return cabeza + (height - cabeza) * ((espejo(r, i) ? i - n : i) + 0.5) / n
            }

            Repeater {
                model: raiz.cuantas
                delegate: Item {
                    id: col
                    required property int index
                    readonly property var ronda: raiz.rondas[index] || ({ n: "", p: [] })
                    readonly property bool ultima: index === raiz.cuantas - 1
                    Repeater {
                        model: raiz.alCentro && !col.ultima ? [0, col.ronda.p.length - 1] : [0]
                        delegate: Letra {
                            required property int modelData
                            // La final, en el medio, lleva al campeón arriba: su título va pegado al cruce.
                            x: arbol.izquierda(col.index, modelData); y: raiz.alCentro && col.ultima ? arbol.medio - arbol.alto / 2 - 50 : 0
                            width: arbol.caja + (raiz.alCentro && !col.ultima ? arbol.union * 0.8 : 0); height: 44
                            horizontalAlignment: raiz.alCentro && col.ultima ? Text.AlignHCenter : Text.AlignLeft
                            text: col.ronda.n; color: raiz.tenue
                            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 14; font { pixelSize: 32; weight: Font.Bold }
                        }
                    }
                    Repeater {
                        model: col.ronda.p.length
                        delegate: Item {
                            id: uno
                            required property int index
                            readonly property var p: col.ronda.p[index] || ({})
                            readonly property bool alReves: arbol.espejo(col.index, index)
                            readonly property real yo: arbol.centro(col.index, index)
                            readonly property bool paso: !!p.g
                            /// A dónde llega la línea: el lado que le toca en el partido que sigue, o el campeón.
                            readonly property bool sigue: !col.ultima || (raiz.enFinal && !raiz.alCentro)
                            readonly property bool alMedio: raiz.alCentro && col.index === raiz.cuantas - 2
                            readonly property real llega: col.ultima || alMedio ? yo
                                : arbol.centro(col.index + 1, Math.floor(index / 2)) + (index % 2 === 0 ? -1 : 1) * arbol.alto * 0.22
                            readonly property real x1: alReves ? arbol.izquierda(col.index, index) - arbol.union : arbol.izquierda(col.index, index) + arbol.caja
                            component Union: Rectangle { z: uno.paso ? 1 : 0; color: uno.paso ? raiz.fuerte : raiz.linea }
                            readonly property real grosor: paso ? 5 : 3
                            Union { visible: uno.sigue; x: uno.x1 + (uno.alReves ? arbol.union / 2 : 0); y: uno.yo - uno.grosor / 2; width: arbol.union / 2; height: uno.grosor }
                            Union { visible: uno.sigue; x: uno.x1 + arbol.union / 2 - uno.grosor / 2; y: Math.min(uno.yo, uno.llega) - uno.grosor / 2; width: uno.grosor; height: Math.abs(uno.llega - uno.yo) + uno.grosor }
                            Union { visible: uno.sigue; x: uno.x1 + (uno.alReves ? 0 : arbol.union / 2); y: uno.llega - uno.grosor / 2; width: arbol.union / 2; height: uno.grosor }
                            Cruce { x: arbol.izquierda(col.index, uno.index); y: uno.yo - height / 2; width: arbol.caja; height: arbol.alto; p: uno.p }
                        }
                    }
                }
            }

            Rectangle {
                id: copa
                visible: raiz.cuantas > 0 && raiz.enFinal
                readonly property bool hay: raiz.campeon !== ""
                x: raiz.alCentro ? arbol.izquierda(raiz.cuantas - 1, 0) : arbol.corrido + arbol.paso * raiz.cuantas
                y: raiz.alCentro ? Math.max(0, arbol.medio - arbol.alto / 2 - 72 - height) : arbol.medio - height / 2
                width: arbol.caja; height: raiz.escudoCampeon && emblema.status === Image.Ready ? 260 : 170; radius: 14
                color: hay ? raiz.acento : "transparent"
                border { width: hay ? 0 : 3; color: raiz.linea }
                Letra { y: 14; width: parent.width; height: 40; horizontalAlignment: Text.AlignHCenter; text: raiz.textoCampeon
                        color: copa.hay ? raiz.sobreAcento : raiz.tenue; font.pixelSize: 30 }
                Image { id: emblema; visible: status === Image.Ready; anchors.horizontalCenter: parent.horizontalCenter; y: 58; width: 96; height: 96
                        sourceSize: Qt.size(192, 192); fillMode: Image.PreserveAspectFit; source: raiz.ruta(raiz.escudoCampeon) }
                Letra { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 } height: emblema.visible ? 88 : 100
                        horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; fontSizeMode: Text.Fit; minimumPixelSize: 18
                        text: raiz.campeon || "?"; color: copa.hay ? raiz.sobreAcento : raiz.tenue; font { family: raiz.familiaTitulo; pixelSize: 46; weight: Font.Black } }
            }
            Item {
                visible: raiz.deTercero !== null && raiz.enFinal
                x: copa.x; width: arbol.caja; height: 44 + deTres.height
                y: raiz.alCentro ? arbol.height - height - 6 : arbol.height - height
                Letra { width: parent.width; height: 40; text: raiz.textoTercero; color: raiz.tenue; horizontalAlignment: raiz.alCentro ? Text.AlignHCenter : Text.AlignLeft
                        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 18; font { pixelSize: 28; weight: Font.Bold } }
                Cruce { id: deTres; y: 44; width: parent.width; height: Math.min(116, Math.max(84, arbol.alto)); p: raiz.deTercero || ({}) }
            }
        }
    }
    Timer { running: raiz.partes > 1 && raiz.pasa; repeat: true; interval: 12000; onTriggered: cambio.restart() }
    SequentialAnimation {
        id: cambio
        NumberAnimation { target: arbol; property: "opacity"; to: 0; duration: 250 }
        ScriptAction { script: raiz.parte = (raiz.parte + 1) % raiz.partes }
        NumberAnimation { target: arbol; property: "opacity"; to: 1; duration: 350 }
    }
    NumberAnimation { target: contenido; property: "opacity"; running: true; from: 0; to: 1; duration: 450 }
    SequentialAnimation {
        running: raiz.salidaEn > 0
        PauseAnimation { duration: Math.max(0, raiz.salidaEn) }
        NumberAnimation { target: contenido; property: "opacity"; to: 0; duration: 400 }
    }
}
