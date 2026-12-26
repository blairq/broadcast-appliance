// Los temas, las decisiones, las tareas y lo que quedó abierto de una reunión (el oficio «acuerdos»),
// para Temas.qml, Acuerdos.qml, Invitar.qml y Minuta.qml. Todo sale de Studio.oficio: acá no hay reglas,
// solo los atajos que esas piezas comparten.
import QtQuick
import BA

QtObject {
    id: raiz
    readonly property var d: Studio.oficio ? Studio.oficio.vista : ({})
    readonly property var privado: d.privado || ({})
    readonly property var temas: d.temas || []
    /// Todo lo anotado, también lo «solo para nosotros» (`reservado`): la página recibe solo lo de afuera (d.decisiones…).
    readonly property var decisiones: privado.decisiones || d.decisiones || []
    readonly property var tareas: privado.tareas || d.tareas || []
    readonly property var abiertos: privado.abiertos || d.abiertos || []
    readonly property var notas: privado.notas || d.notas || []
    /// Los ids de las tareas que ya vencieron, y de las que vienen de una reunión anterior.
    readonly property var vencidas: privado.vencidas || []
    readonly property var deAntes: privado.deAntes || []
    readonly property var actual: temas.find(t => t.estado === "actual") || null
    /// Lo que no se puede mandar así: una tarea que nadie sabe quién hace o para cuándo.
    readonly property var incompletas: tareas.filter(t => !t.hecha && (!t.quien || !t.vence))

    /// Pide un cambio. true si se hizo; si no, avisa por qué.
    function hacer(accion, datos) {
        const error = Studio.oficio ? Studio.oficio.hacer(accion, datos || {}) : qsTr("Abrí o creá una reunión para anotar.")
        if (error) Studio.notify(error, "error")
        return !error
    }

    /// Los que pueden quedar en hacer algo: la lista de invitados y los que entraron con el enlace.
    readonly property var gente: {
        const s = []
        const sumar = (n) => { n = String(n || "").trim(); if (n !== "" && !n.startsWith("‹") && !s.includes(n)) s.push(n) }
        for (const a of Array.from(Studio.evento.padronVm.padron)) sumar(a.nombre)
        const adentro = Studio.conference.nombres || {}
        for (const k in adentro) sumar(adentro[k])
        return s.sort((a, b) => a.localeCompare(b))
    }

    /// El correo de alguien de la lista de invitados, o "".
    function correoDe(nombre) {
        const n = String(nombre).trim().toLowerCase()
        const a = Array.from(Studio.evento.padronVm.padron).find(x => String(x.nombre).trim().toLowerCase() === n)
        return a && /^[^@\s]+@[^@\s]+\.[^@\s]+$/.test(a.contacto) ? a.contacto : ""
    }
    /// El enlace de correo: a uno, en «Para»; a varios, en copia oculta, así nadie ve las direcciones de los demás.
    function enlaceDeCorreo(para, asunto, cuerpo) {
        const dirs = para.map(encodeURIComponent).join(",")
        return "mailto:" + (para.length > 1 ? "?bcc=" + dirs + "&" : dirs + "?") + "subject=" + encodeURIComponent(asunto) + (cuerpo !== "" ? "&body=" + cuerpo : "")
    }
    /// Lo más largo que abren sin cortar los programas de correo (el de Windows corta cerca de 2000).
    readonly property int largoDeCorreo: 1800
    /// Abre el programa de correo con el mensaje escrito; la persona lo revisa y lo manda. Lo que cuenta es el enlace
    /// entero, con las direcciones: si el texto no entra, queda copiado para pegarlo; si tampoco entran las
    /// direcciones, se copian ellas y se avisa.
    function escribirCorreo(para, asunto, texto) {
        const cuerpo = encodeURIComponent(texto.replace(/\n/g, "\r\n"))
        let url = enlaceDeCorreo(para, asunto, cuerpo)
        if (url.length <= largoDeCorreo) { Qt.openUrlExternally(url); return "entero" }
        url = enlaceDeCorreo(para, asunto, "")
        if (url.length <= largoDeCorreo) {
            Studio.copiar(texto); Studio.notify(qsTr("El texto está copiado: pegalo en el correo."), "ok")
            Qt.openUrlExternally(url); return "sinTexto"
        }
        Studio.copiar(para.join(", "))
        Studio.notify(qsTr("Son muchas direcciones para abrir el correo de una vez: quedaron copiadas. Pegalas en «CCO» y después copiá el texto."), "warn")
        Qt.openUrlExternally(enlaceDeCorreo([], asunto, "")); return "sinDirecciones"
    }

    /// La página de la reunión (temas y acuerdos), si tiene su clave: sin ella no muestra nada.
    readonly property bool internet: !!Studio.enlaces && Studio.enlaces.hayTunel
    /// El enlace de afuera anda hoy, pero cambia: no sirve para mandarlo con días de anticipación.
    readonly property bool provisorio: internet && Studio.enlaces.provisorio === true
    readonly property string pagina: {
        const w = Studio.enlaces ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") : null
        const u = w ? String(w[internet ? "conClaveRemoto" : "conClaveLocal"] || w[internet ? "remoto" : "local"] || "") : ""
        return u.indexOf("#k=") > 0 ? u : ""
    }
    /// Una reunión nueva todavía no tiene su página: se arma sola, sin pisar la que haya.
    function asegurarPagina() {
        const e = Studio.evento
        if (e.guionVm.abierto !== "" && e.webVm.web.hay === false) e.webVm.generarWeb(false)
    }

    // --- Los días: se guardan AAAA-MM-DD y se leen «vie 26/12» -------------------------------
    /// El idioma del programa, no el del sistema: «Fri 12/26» en uno en inglés.
    readonly property var idioma: Qt.locale(Qt.uiLanguage || Qt.locale().name)
    readonly property bool mesPrimero: idioma.name.startsWith("en")
    readonly property string fechaMal: mesPrimero ? qsTr("Esa fecha no se entiende. Escribila así: 12/26.") : qsTr("Esa fecha no se entiende. Escribila así: 26/12.")
    function iso(fecha) { return Qt.formatDate(fecha, "yyyy-MM-dd") }
    function enDias(n) { const f = new Date(); f.setDate(f.getDate() + n); return iso(f) }
    /// El próximo viernes (hoy no cuenta).
    function viernes() { const h = new Date().getDay(); return enDias(((5 - h + 7) % 7) || 7) }
    function fecha(texto) { const p = texto.split("-"); return new Date(+p[0], +p[1] - 1, +p[2]) }
    function dia(texto) { return texto ? idioma.toString(fecha(texto), mesPrimero ? "ddd M/d" : "ddd d/M") : "" }
    function diaEntero(texto) { return texto ? Qt.formatDate(fecha(texto), mesPrimero ? "M/d/yyyy" : "d/M/yyyy") : "" }
    /// «26/12» o «26/12/2027» a AAAA-MM-DD; sin año, el próximo que viene. En inglés va primero el mes, y si de una
    /// forma no es una fecha se prueba de la otra. "" si no es una fecha.
    function leerDia(texto) {
        const m = /^\s*(\d{1,2})[\/.\-](\d{1,2})(?:[\/.\-](\d{4}))?\s*$/.exec(texto)
        if (!m) return ""
        const a = +m[1], b = +m[2]
        return mesPrimero ? fechaDe(b, a, m[3]) || fechaDe(a, b, m[3]) : fechaDe(a, b, m[3]) || fechaDe(b, a, m[3])
    }
    function fechaDe(dia, mes, anio) {
        const hoy = new Date()
        hoy.setHours(0, 0, 0, 0)
        let f = new Date(anio ? +anio : hoy.getFullYear(), mes - 1, dia)
        if (!anio && f < hoy) f = new Date(hoy.getFullYear() + 1, mes - 1, dia)
        return f.getDate() === dia && f.getMonth() === mes - 1 ? iso(f) : ""
    }

    Component.onCompleted: {
        const vm = Studio.evento.guionVm
        if (vm.husoDelAparato) husoDeAca = vm.husoDelAparato()
    }

    // --- Cuándo es, para alguien que está en otro país ------------------------------------------
    readonly property var guion: Studio.evento.guionVm.guion || ({})
    readonly property string nombre: String(guion.nombre || "").replace(/[‹›]/g, "")
/// La reunión es en el huso de esta computadora. Se pregunta una vez, no en cada cambio.
    property string husoDeAca: ""
    readonly property bool husoPropio: !guion.huso || !husoDeAca || guion.huso === husoDeAca
    /// Cuándo empieza (Date), o null si falta el día o la hora.
    readonly property var empieza: {
        const h = /^(\d{1,2}):(\d{2})$/.exec(guion.inicio || "")
        if (!guion.fecha || !h) return null
        const f = fecha(guion.fecha)
        f.setHours(+h[1], +h[2], 0, 0)
        return f
    }
    /// «UTC-3», o la ciudad si la reunión tiene su propio huso.
    readonly property string zona: {
        if (!husoPropio) return String(guion.huso).split("/").pop().replace(/_/g, " ")
        if (!empieza) return ""
        const m = -empieza.getTimezoneOffset(), a = Math.abs(m)
        return "UTC" + (m < 0 ? "-" : "+") + Math.floor(a / 60) + (a % 60 ? ":" + String(a % 60).padStart(2, "0") : "")
    }
    readonly property string cuando: [guion.fecha ? fecha(guion.fecha).toLocaleDateString(idioma, Locale.LongFormat) : "",
                                      guion.inicio ? guion.inicio + (zona !== "" ? " (" + zona + ")" : "") : ""].filter(x => x !== "").join(", ")

    /// La reunión como archivo de calendario, con el enlace para entrar y el de la página. "" si falta algo.
    function cita(enlace) {
        if (!empieza || enlace === "") return ""
        const min = temas.reduce((s, t) => s + (t.minutos || 0), 0) || 60
        const fin = new Date(empieza.getTime() + min * 60000)
        const enUtc = f => f.toISOString().replace(/[-:]|\.\d{3}/g, "")
        const aqui = f => Qt.formatDateTime(f, "yyyyMMdd'T'HHmmss")
        const plano = x => String(x).replace(/\\/g, "\\\\").replace(/;/g, "\\;").replace(/,/g, "\\,").replace(/\r?\n/g, "\\n")
        const hora = (clave, f) => husoPropio ? clave + ":" + enUtc(f) : clave + ";TZID=" + guion.huso + ":" + aqui(f)
        const detalle = [qsTr("Para entrar: %1").arg(enlace)].concat(pagina !== "" ? [qsTr("Los temas y los documentos: %1").arg(pagina)] : []).join("\n")
        return ["BEGIN:VCALENDAR", "VERSION:2.0", "PRODID:-//OurMeet//ES", "BEGIN:VEVENT",
                "UID:" + String(guion.fecha + guion.inicio + nombre).replace(/[^A-Za-z0-9]/g, "") + "@ourmeet",
                "DTSTAMP:" + enUtc(empieza), hora("DTSTART", empieza), hora("DTEND", fin),
                "SUMMARY:" + plano(nombre || qsTr("Reunión")), "DESCRIPTION:" + plano(detalle), "URL:" + enlace,
                "END:VEVENT", "END:VCALENDAR", ""].map(doblar).join("\r\n")
    }
    /// Un renglón de más de 75 bytes sigue en el de abajo, con un espacio adelante (así lo pide el formato).
    function doblar(linea) {
        let s = "", largo = 0
        for (const c of Array.from(linea)) {
            const n = encodeURIComponent(c).replace(/%../g, "x").length
            if (largo + n > 73) { s += "\r\n "; largo = 1 }
            s += c; largo += n
        }
        return s
    }
}
