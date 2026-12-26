// Tema visual (solo presentacion). Colores y medidas en un unico lugar.
pragma Singleton
import QtQuick

QtObject {
    /// El tema del oficio ({id, nombre, color: {fondo, tinta…}}; ver interfaces/Inicio.qml), que pone
    /// su ventana. null: el oscuro de siempre, el del operador.
    property var tema: null
    /// La letra del oficio, cuando ya está cargada.
    property string letra: ""
    property string letraGrande: ""
    readonly property string letraTitulo: letraGrande || font
    readonly property var c: tema ? tema.color : null
    readonly property bool oscuro: !c || brillo(c.fondo) < 0.2
    /// Cuánta luz devuelve un color (0 a 1) y cuánto se distinguen dos (de 1 a 21), como en WCAG.
    function brillo(color) {
        const q = Qt.color(color), f = (v) => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * f(q.r) + 0.7152 * f(q.g) + 0.0722 * f(q.b)
    }
    function contraste(a, b) {
        const x = brillo(a), y = brillo(b)
        return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05)
    }
    /// El color de la letra arriba de `fondo` (un botón prendido, una etiqueta).
    function sobre(fondo) {
        return contraste("#ffffff", fondo) >= (c ? 3 : 1.9) ? "#ffffff" : "#17181a"
    }
    /// Un velo apenas marcado arriba del fondo: claro en lo oscuro y oscuro en lo claro.
    function velo(fuerza) { return !c || oscuro ? Qt.rgba(1, 1, 1, fuerza) : Qt.alpha(c.tinta, fuerza) }

    /// Lo hundido (un campo, el canal de una barra): oscuro, o un gris suave en un tema claro.
    function hueco(fuerza) { return !c || oscuro ? Qt.rgba(0, 0, 0, fuerza) : Qt.alpha(c.tinta, fuerza * 0.25) }
    /// La letra arriba de un video o de una caja negra: clara en todos los temas.
    readonly property color textoEnVideo: "#f4f4f6"
    /// Lo que hay detrás de un video, y el velo oscuro para escribir arriba de él: negros en todos los temas.
    readonly property color papel: "#ffffff" ///< detrás de una hoja o de un QR
    readonly property color controlSobreVideo: "#e6121214" ///< una barrita de botones que flota arriba de la imagen
    readonly property color cajaDeVideo: "#000000"
    function sobreVideo(fuerza) { return Qt.rgba(0, 0, 0, fuerza) }
    /// Una tarjeta teñida, opaca: lo que está mal, a mirar, elegido.
    function tenida(color, fuerza) { return Qt.tint(panel, Qt.alpha(color, fuerza)) }
    /// `color` como letra o dibujo fino sobre el fondo: el mismo, o más oscuro si en un tema claro no se lee.
    function legible(color) {
        let q = Qt.color(color)
        for (let i = 0; c && !oscuro && i < 12 && contraste(q, c.tarjeta) < 4.5; ++i) q = Qt.darker(q, 1.15)
        return q
    }
    /// La forma del oficio: 1, las esquinas de siempre; 0, rectas. La pone su ventana (`forma`).
    property real forma: 1
    function redondeo(radio) { return radio * forma }

    /// El fondo de lo que está pasando ahora (el momento, la escena, el tema en curso).
    /// El principal del oficio o, si se confunde con las tarjetas de al lado (los temas oscuros), el acento.
    readonly property color destacado: c && contraste(c.principal, c.tarjeta) >= 1.8 ? c.principal : accent

    readonly property color bg: c ? c.fondo : "#0a0a0c"
    readonly property color panel: c ? c.tarjeta : "#141417"
    // El acento es botón y también letra: en un tema claro con un acento pálido (amarillo), el
    // principal del oficio, que se lee.
    readonly property color accent: !c ? "#ff6a2b" : contraste(c.acento, c.fondo) >= 3 ? c.acento
                                   : contraste(c.principal, c.fondo) >= 3 ? c.principal : c.tinta
    readonly property color accentSoft: c ? accent : "#ff9a5c"
    readonly property color amber: oscuro ? "#f5b83d" : "#9a5f00"
    readonly property color live: oscuro ? "#ff3b30" : "#cf2318"
    readonly property color ok: oscuro ? "#35c46b" : "#187a41"
    readonly property color warn: amber
    readonly property color info: c ? accent : "#3b82f6" ///< un aviso del asistente, ni bien ni mal
    // Las alarmas de las tarjetas (plan de resolución y latencias): se puede mejorar,
    // está mal armado, anda mal. Las mismas en el analizador de latencia y en el de Video.
    readonly property color alarmaMejorable: "#f5d33d"
    readonly property color alarmaMalArmado: "#ff8a2a"
    readonly property color alarmaMal: "#ff3b30"
    function colorAlarma(nivel) {
        return nivel === "mal" ? alarmaMal : nivel === "mal_armado" ? alarmaMalArmado : nivel === "mejorable" ? alarmaMejorable : "transparent"
    }
    function textoAlarma(nivel) {
        return nivel === "mal" ? qsTr("anda mal") : nivel === "mal_armado" ? qsTr("mal armado") : nivel === "mejorable" ? qsTr("se puede mejorar") : ""
    }
    readonly property color text: c ? c.tinta : "#f4f4f6"
    readonly property color textDim: c ? c.tenue : "#a2a2aa"
    readonly property color textFaint: c ? Qt.alpha(c.tenue, 0.85) : "#6c6c74"
    readonly property color glassTint: c ? Qt.alpha(c.tarjeta, 0.9) : Qt.rgba(0.08, 0.08, 0.09, 0.42)
    /// La base de las tarjetas sin vidrio (interfaz.efectos apagado): se tiene que leer sola.
    readonly property color fondoTarjeta: c ? c.tarjeta : Qt.rgba(0.075, 0.075, 0.09, 0.92)
    readonly property color glassBorder: c ? c.linea : Qt.rgba(1, 1, 1, 0.13)
    readonly property color glassHighlight: velo(0.07)
    readonly property color field: velo(0.07)
    // Los botones de un canal de audio, iguales en la tarjeta, la ventana del Mezclador
    // y la matriz (como en una consola: mute rojo, PFL amarillo).
    readonly property color canalMute: "#ff3b30"
    readonly property color canalPfl: "#facc15"
    readonly property color canalAfv: "#3b82f6"
    readonly property color canalSinc: "#8b5cf6"
    /// Qué es cada canal de la matriz y del Mezclador ({tipo, id o indice}).
    readonly property color canalPrograma: "#ef4444"
    readonly property color canalPista: "#f59e0b"
    readonly property color canalSalida: "#a78bfa"
    readonly property color canalEscucha: "#22c55e"
    readonly property color canalEquipo: "#38bdf8"
    readonly property color canalEntrada: "#14b8a6"
    // El metal de los faders (PanelMezclador), igual en todos los temas.
    readonly property color perillaClara: "#d4d4d8"
    readonly property color perillaMedia: "#a1a1aa"
    readonly property color perillaBrillo: "#f4f4f5"
    readonly property color perillaOscura: "#71717a"
    // La paleta de los controles de Qt (TextField, ComboBox, Menu...). Vive
    // ACA y no adentro de una ventana porque hay TRES que la necesitan: la
    // principal, la de una pagina suelta y la de un panel suelto. Estaba
    // escrita a mano solo en la principal, y por eso un buscador sacado a su
    // ventana salia con fondo BLANCO en una aplicacion oscura.
    readonly property color paletaBase: c ? c.fondo : "#1b1b1f"
    readonly property color paletaAlterna: c ? c.tarjeta : "#222226"
    readonly property color paletaBoton: c ? c.tarjeta : "#26262b"
    readonly property color paletaMedio: c ? c.linea : "#3a3a40"
    readonly property color paletaOscura: c ? (oscuro ? Qt.darker(c.fondo, 1.4) : c.tenue) : "#101012"
    readonly property color paletaResaltada: c ? Qt.tint(c.tarjeta, Qt.alpha(accent, 0.18)) : "#34343a"
    readonly property color paletaClara: c ? c.linea : "#44444b"
    readonly property int radius: redondeo(22)
    readonly property int radiusSmall: redondeo(12)
    readonly property int gap: 12
    // UN nombre (viene en data/fonts): font.family no acepta una lista con comas como
    // CSS; con «Inter, Noto Sans, …» caía a la letra del sistema, distinta en cada máquina.
    readonly property string font: letra || "Noto Sans"
    // Para numeros que se leen en columna (tiempos, relojes, contadores): con
    // ancho fijo no bailan cuando cambian.
    readonly property string mono: "JetBrains Mono"
    /// En el tablero web (la misma QML en el navegador, src/tablero-web): lo que es de ESTA
    /// máquina (sacar a una ventana, abrir otra página) no se muestra.
    readonly property bool web: Qt.platform.os === "wasm"

    /// Cuánto hace, legible: «12 s», «5 min», «3 h», «4 días» (antes salía «5826 min»).
    function hace(seg) {
        const s = Math.max(0, Math.round(seg))
        // Frases enteras (no número + unidad pegados): otro idioma puede ordenarlas a su modo.
        if (s < 90) return qsTr("%n s", "segundos, abreviado", s)
        if (s < 90 * 60) return qsTr("%n min", "minutos, abreviado", Math.round(s / 60))
        if (s < 36 * 3600) return qsTr("%n h", "horas, abreviado", Math.round(s / 3600))
        const d = Math.round(s / 86400)
        return qsTr("%n día", "", d)
    }

    /// Una duración en reloj: «4:05», «1:02:05», «-0:12» (para las cuentas y las columnas).
    function mmss(seg) {
        const neg = seg < 0
        const t = Math.abs(Math.round(seg || 0))
        const h = Math.floor(t / 3600), m = Math.floor(t % 3600 / 60), s = String(t % 60).padStart(2, "0")
        return (neg ? "-" : "") + (h > 0 ? h + ":" + String(m).padStart(2, "0") : m) + ":" + s
    }

    /// Lo que lleva algo desde `desdeMs` a `ahora` (ms) en «hh:mm:ss» (grabar, transmitir); «00:00:00»
    /// si no empezó. `ahora` es Reloj.ahora: un solo reloj para toda la interfaz.
    function cronometro(desdeMs, ahora) {
        const s = desdeMs > 0 ? Math.max(0, Math.floor((ahora - desdeMs) / 1000)) : 0
        const dos = (n) => String(n).padStart(2, "0")
        return dos(Math.floor(s / 3600)) + ":" + dos(Math.floor(s / 60) % 60) + ":" + dos(s % 60)
    }

    // (El reloj de los oradores lo da el modelo: sala::OradoresSala, textoTiempo y sus roles.)

    /// Un tamaño de archivo legible (en base 1000, como lo muestra el sistema): «850 B»,
    /// «12 kB», «3.4 MB», «1.2 GB»; vacío si no se sabe.
    function tamano(b) {
        if (b === undefined || b === null || isNaN(b)) return ""
        if (b < 1e3) return Math.round(b) + " B"
        if (b < 1e6) return Math.round(b / 1e3) + " kB"
        if (b < 1e9) return (b / 1e6).toFixed(1) + " MB"
        return (b / 1e9).toFixed(1) + " GB"
    }

    /// Una demora en milisegundos: «0.4 ms», «35 ms», «1.25 s»; «—» si no se midió.
    function ms(v) {
        if (v === null || v === undefined || isNaN(v)) return "—"
        return v >= 1000 ? (v / 1000).toFixed(2) + " s" : Number(v).toFixed(v < 10 ? 1 : 0) + " ms"
    }

    /// Un nivel en dB con un decimal: «-12.3»; «—» si no hay (o es silencio, ≤ -139).
    function db(v) {
        return v === undefined || v === null || isNaN(v) || v <= -139 ? "—" : (Math.round(v * 10) / 10).toFixed(1)
    }

    /// Una medida con `d` decimales; «—» si no se midió (sin valor o negativa).
    function medida(v, d) {
        return v === undefined || v === null || isNaN(v) || v < 0 ? "—" : Number(v).toFixed(d)
    }

    /// Una velocidad de transferencia: en bytes («850 KB/s», «1.2 MB/s», de a 1024) o, con
    /// `bits`, en bits («850 kb/s», «1.2 Mb/s», de a 1000). `k`: kilobytes o kilobits por segundo.
    function velocidad(k, bits) {
        const v = k || 0, base = bits ? 1000 : 1024
        return v >= base ? (v / base).toFixed(1) + (bits ? " Mb/s" : " MB/s") : Math.round(v) + (bits ? " kb/s" : " KB/s")
    }

    /// El color de un estado, el mismo en todas las páginas (plugins, agentes, pantallas,
    /// salud, descargas, la escaleta, los relojes de los oradores, lo que le queda a un
    /// medio, el loudness): bien, en camino, a mirar, mal o apagado. Con `normal`, lo que
    /// está bien (o no tiene estado) va de ese color: un reloj que no avisa nada, en blanco.
    function colorDeEstado(e, normal) {
        if (normal !== undefined && (!e || e === "ok" || e === "normal")) return normal
        switch (e) {
        case "ok": case "corriendo": case "listo": case "libre": case "normal": case "terminado":
            return ok
        case "bajando":
            return accent
        case "arrancando": case "dependencias": case "reiniciando": case "detenida": case "ocupada":
        case "aviso": case "proximo":
            return amber
        case "error": case "caido": case "bloqueado": case "critico": case "mostrando": case "alAire": case "excedido":
        case "en_curso":
            return live
        case "en_cola":
            return textDim
        default:
            return textFaint
        }
    }

    /// El color de cada tipo de cue o pieza (la franja de la fila, el chip, el bloque de la línea).
    function colorDeTipo(tipo) {
        switch (tipo) {
        case "escena": return accent
        case "orador": return "#5aa9e6"
        case "grafico": return "#c792ea"
        case "musica": return "#b98cf0"
        case "video": return "#b98cf0"
        case "teleprompter": return "#4fc3a1"
        case "pantalla": return "#4fc3a1"
        case "audio": return amber
        case "espera": return live
        case "dsk": return "#e6a15a"
        case "ptz": return "#5ad1e6"
        case "asamblea": return "#e6d35a"
        case "asistente": return "#8be65a"
        default: return textFaint
        }
    }
}
