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
    readonly property var decisiones: d.decisiones || []
    readonly property var tareas: d.tareas || []
    readonly property var abiertos: d.abiertos || []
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
    /// Abre el programa de correo con el mensaje escrito; la persona lo revisa y lo manda. Un texto largo
    /// no entra en el enlace: queda copiado para pegarlo.
    function escribirCorreo(para, asunto, texto) {
        const cuerpo = encodeURIComponent(texto.replace(/\n/g, "\r\n"))
        const corto = cuerpo.length < 1500
        if (!corto) { Studio.copiar(texto); Studio.notify(qsTr("El texto está copiado: pegalo en el correo."), "ok") }
        Qt.openUrlExternally("mailto:" + para.map(encodeURIComponent).join(",") + "?subject=" + encodeURIComponent(asunto) + (corto ? "&body=" + cuerpo : ""))
    }

    /// La página de la reunión (temas y acuerdos), si tiene su clave: sin ella no muestra nada.
    readonly property bool internet: !!Studio.enlaces && Studio.enlaces.hayTunel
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
    function iso(fecha) { return Qt.formatDate(fecha, "yyyy-MM-dd") }
    function enDias(n) { const f = new Date(); f.setDate(f.getDate() + n); return iso(f) }
    /// El próximo viernes (hoy no cuenta).
    function viernes() { const h = new Date().getDay(); return enDias(((5 - h + 7) % 7) || 7) }
    function fecha(texto) { const p = texto.split("-"); return new Date(+p[0], +p[1] - 1, +p[2]) }
    function dia(texto) { return texto ? Qt.locale().toString(fecha(texto), "ddd d/M") : "" }
    /// «26/12» o «26/12/2027» a AAAA-MM-DD; sin año, el próximo que viene. "" si no es una fecha.
    function leerDia(texto) {
        const m = /^\s*(\d{1,2})[\/.\-](\d{1,2})(?:[\/.\-](\d{4}))?\s*$/.exec(texto)
        if (!m) return ""
        const hoy = new Date()
        hoy.setHours(0, 0, 0, 0)
        const dia = +m[1], mes = +m[2] - 1
        let f = new Date(m[3] ? +m[3] : hoy.getFullYear(), mes, dia)
        if (!m[3] && f < hoy) f = new Date(hoy.getFullYear() + 1, mes, dia)
        return f.getDate() === dia && f.getMonth() === mes ? iso(f) : ""
    }
}
