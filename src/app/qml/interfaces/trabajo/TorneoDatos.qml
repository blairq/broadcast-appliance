// El torneo, para las piezas de OurMatch (Torneo*.qml): lo que hay, dicho como lo leen ellas, y los
// pedidos. Los datos y las cuentas (tabla, llave, quién pasa) son de la base, en Studio.oficio; acá no
// se calcula ningún resultado. Es el único archivo de estas piezas que habla con Studio.oficio.
import QtQuick
import BA

QtObject {
    id: d
    readonly property var motor: Studio.oficio || null
    /// El torneo cargado, o null.
    readonly property var t: motor && motor.vista && Array.from(motor.vista.equipos || []).length > 0 ? motor.vista : null
    /// Lo que es solo de quien opera: el reloj, los nombres, las tarjetas.
    readonly property var mio: t && t.privado ? t.privado : ({})
    readonly property var equipos: t ? Array.from(t.equipos) : []
    readonly property var rondas: t ? Array.from(t.rondas || []) : []
    readonly property var grupos: t ? Array.from(t.grupos || []) : []

    /// Todos los partidos, en el orden en que se juegan: {…partido, donde: «Semifinales» o «Grupo A»}.
    readonly property var partidos: {
        const todos = []
        for (const g of grupos) for (const p of g.partidos || []) todos.push(Object.assign({ donde: grupos.length > 1 ? g.nombre : "", puedeEmpatar: true }, p))
        for (const r of rondas) {
            for (const p of r.idas || []) todos.push(Object.assign({ donde: qsTr("%1, ida").arg(r.nombre), puedeEmpatar: true }, p))
            for (const p of r.partidos || []) todos.push(Object.assign({ donde: p.ida ? qsTr("%1, vuelta").arg(r.nombre) : r.nombre, puedeEmpatar: false }, p))
        }
        if (t && t.tercero) todos.push(Object.assign({ donde: qsTr("Tercer puesto"), puedeEmpatar: false }, t.tercero))
        // Sin día u hora, el lugar es el del fixture: el que falta no salta al principio.
        const clave = p => (p.dia || "9999") + " " + (p.hora || "99:99") + " " + String(p.n || 0).padStart(4, "0")
        return todos.filter(p => !p.libre).sort((a, b) => clave(a) < clave(b) ? -1 : 1)
            .map(p => Object.assign(p, { tantos: (mio.tantos || {})[p.id] || [], tarjetas: (mio.tarjetas || {})[p.id] || [] }))
    }
    readonly property var actual: t && t.enJuego ? partidos.find(p => p.id === t.enJuego) || null : null
    /// El que sigue: el primero sin jugar que ya tiene los dos equipos y no está suspendido.
    readonly property var proximo: mio.proximo ? partidos.find(p => p.id === mio.proximo) || null : null
    /// El del marcador: el que se juega o, entre partidos, el que sigue.
    readonly property var enMarcador: actual || proximo
    readonly property int jugados: mio.jugados || 0
    readonly property bool variosDias: new Set(partidos.map(p => p.dia)).size > 1
    /// Lo que falta jugar hoy: es lo que se puede correr de hora.
    readonly property int faltanHoy: partidos.filter(p => p.estado === "pendiente" && p.hora && p.dia === mio.dia).length

    function partido(id) { return partidos.find(p => p.id === id) || null }
    function equipo(id) { return equipos.find(e => e.id === id) || null }
    function nombre(p, lado) { return p[lado + "Texto"] || "" }
    function corto(p, lado) { const e = equipo(p[lado]); return e ? e.sigla || e.nombre : nombre(p, lado) }
    function color(p, lado) { const e = equipo(p[lado]); return e && e.color ? e.color : lado === "local" ? String(Theme.destacado) : "#17202e" } // color fijo: camiseta sin elegir
    function tantos(p, lado) { return Number(lado === "local" ? p.tantosLocal : p.tantosVisitante) || 0 }
    /// Lo que ese lado trae de la ida: en la vuelta pasa el que gana la suma.
    function deLaIda(p, lado) { return p.global ? p.global[lado] - tantos(p, lado) : 0 }
    /// Con esos tantos, ¿se cargan penales? Solo en los deportes que se definen así (en básquet es otro
    /// suplementario, el vóley no empata), y en uno sin jugar recién cuando se cargó algo.
    function hayQueDesempatar(p, local, visitante, cargado) {
        return (mio.desempate || "penales") === "penales" && !p.puedeEmpatar && (cargado || p.estado !== "pendiente" || p.empezado === true)
            && local + deLaIda(p, "local") === visitante + deLaIda(p, "visitante")
    }
    /// Las tarjetas del deporte. En básquet no hay.
    readonly property var tarjetasDelDeporte: mio.colores || ["amarilla", "roja"]
    function usa(color) { return tarjetasDelDeporte.indexOf(color) >= 0 }
    /// «Global 3 - 2», en una vuelta que ya empezó.
    function global(p) { return p.global && p.estado !== "pendiente" ? qsTr("Global %1 - %2").arg(p.global.local).arg(p.global.visitante) : "" }
    /// «2 - 1», «1 - 1 (4 - 3)» con penales, o la hora si todavía no se jugó. Un suspendido con algo jugado,
    /// cómo quedó: «2 - 0 · Suspendido».
    function cuenta(p) {
        if (p.estado === "pendiente" && p.empezado) return tantos(p, "local") + " - " + tantos(p, "visitante") + " · " + (p.motivo || qsTr("Suspendido"))
        if (p.estado === "pendiente") return p.motivo || p.hora || qsTr("a definir")
        const c = tantos(p, "local") + " - " + tantos(p, "visitante")
        return p.penales ? qsTr("%1 (%2 - %3 p.)", "penales").arg(c).arg(p.penales.local).arg(p.penales.visitante) : c
    }

    // --- El juego ---------------------------------------------------------------------------
    /// Los tiempos del deporte, sin el «Final». «ET» es el descanso.
    readonly property var tramos: mio.tiempos ? Array.from(mio.tiempos).slice(0, -1) : []
    readonly property int tramo: actual ? tramos.indexOf(actual.tiempo) : -1
    function esDescanso(i) { return tramos[i] === "ET" }
    /// «Primer tiempo», «Entretiempo», «Tercer cuarto»: como se dice, no como se abrevia en el marcador.
    function nombreDelTramo(i) { return nombreDelTiempo(tramos[i] || "") }
    function nombreDelTiempo(c) {
        const n = Number(c[0]) - 1
        if (c === "ET") return qsTr("Entretiempo")
        if (c === "PEN") return qsTr("Penales")
        if (c.endsWith("E")) return [qsTr("Primer tiempo extra"), qsTr("Segundo tiempo extra")][n] || qsTr("Tiempo extra %1").arg(n + 1)
        if (c.endsWith("T")) return [qsTr("Primer tiempo"), qsTr("Segundo tiempo")][n] || c
        if (c.endsWith("C")) return [qsTr("Primer cuarto"), qsTr("Segundo cuarto"), qsTr("Tercer cuarto"), qsTr("Último cuarto")][n] || c
        return c.endsWith("S") ? qsTr("Set %1").arg(n + 1) : c
    }
    readonly property bool conReloj: (mio.minutos || 0) > 0
    /// Lo que suma un toque: [1] en fútbol, [1, 2, 3] en básquet.
    readonly property var sumas: mio.vale ? Array.from(mio.vale) : [1]
    /// Lo que solo tiene un partido andando: su reloj, si hay que definirlo y su tanda de penales.
    readonly property var vivo: actual && mio.enVivo && mio.enVivo[actual.id] ? mio.enVivo[actual.id] : ({})
    readonly property bool empatadoEnLlave: vivo.define === true
    readonly property bool enPenales: !!actual && actual.tiempo === "PEN"
    /// Se juega por sets (vóley): lo que se suma son puntos y el resultado son los sets.
    readonly property bool porSets: mio.porSets === true
    function puntos(p, lado) { return p.puntos ? Number(p.puntos[lado]) || 0 : 0 }
    /// Los segundos del partido, con la pausa descontada.
    function segundos(ahora) {
        const r = mio.reloj
        return r ? Math.max(0, Math.floor(((r.acumuladoMs || 0) + (r.corre && r.desdeMs > 0 ? ahora - r.desdeMs : 0)) / 1000)) : 0
    }

    /// Un vivo para toda la jornada (de fábrica) o uno por partido.
    readonly property bool porPartido: mio.vivoPorPartido === true
    /// Lo que sigue en el partido, para el botón grande: {texto, icono, confirmar, hace}.
    readonly property var sigue: {
        if (!t) return null
        if (!actual) return proximo ? { texto: qsTr("Empezar %1 - %2").arg(corto(proximo, "local")).arg(corto(proximo, "visitante")), icono: "▶", confirmar: "",
                                        hace: () => pedir("siguiente", { arranca: true }) } : null
        const final_ = { texto: qsTr("Terminar el partido"), icono: "✓", confirmar: qsTr("¿Terminó %1?").arg(corto(actual, "local") + " " + cuenta(actual) + " " + corto(actual, "visitante")), hace: () => terminar(null) }
        // Falta algo que se carga a la derecha: lo dice el botón, sin un aviso que tape justo eso.
        const espera = que => ({ texto: que, icono: "→", activo: false, confirmar: "", hace: null })
        if (enPenales) return vivo.definida ? final_ : espera(qsTr("Falta terminar la tanda"))
        if (porSets && tramo >= 0) {
            if (vivo.ultimoSet) return Object.assign(final_, { confirmar: qsTr("¿Terminó el partido?") })
            if (puntos(actual, "local") === puntos(actual, "visitante")) return espera(qsTr("Cargá los puntos del set"))
        }
        if (tramo < tramos.length - 1) {
            const corta = esDescanso(tramo + 1), cual = tramos[tramo + 1]
            return { texto: nombreDelTramo(tramo + 1), icono: corta ? "❚❚" : "▶", confirmar: "",
                     hace: () => pedir("tiempo", { tiempo: cual }) }
        }
        return empatadoEnLlave ? espera(qsTr("Elegí cómo se define")) : final_
    }
    function terminar(penales) {
        if (!pedir("terminar", penales || {})) return false
        if (porPartido && Studio.aire.transmitiendo) Studio.notify(qsTr("Este vivo es de un solo partido: terminalo en «En vivo» y salí con uno nuevo para el que sigue."), "aviso")
        return true
    }

    /// «Deshacer el gol de Norte»: que se sepa qué se va a perder.
    readonly property string hecho: (Array.from(mio.pasos || [])[0] || {}).que || ""
    readonly property string queDeshace: hecho ? qsTr("Deshacer %1", "el gol de Norte").arg(hecho) : qsTr("Deshacer lo último")

    // --- Pedidos ------------------------------------------------------------------------------
    /// Pide algo al torneo. Si no se pudo, lo dice y devuelve false.
    function pedir(accion, datos) {
        if (!motor) return false
        const e = motor.hacer(accion, datos || {})
        if (e) Studio.notify(e, "error")
        return !e
    }
    /// Pone una escena, si el proyecto la tiene. Con «La imagen acompaña» apagado, no toca nada.
    readonly property bool acompana: mio.acompana !== false
    function mostrar(cual) { const e = escena(cual); if (acompana && e) Studio.escenas.takeScene(e) }
    /// El nombre de esa escena en este proyecto, o "": la plantilla las nombra en el idioma del evento,
    /// que puede no ser el de quien opera.
    readonly property var escenas: Array.from(Studio.escenas.nombres)
    function escena(cual) {
        const n = { cancha: ["Cancha", "Field"], entretiempo: ["Entretiempo", "Halftime"], carteles: ["Patrocinadores", "Sponsors"], resultado: ["Resultado", "Result"], llave: ["Llave", "Bracket"],
                    posiciones: ["Posiciones", "Standings"], goleadores: ["Goleadores", "Top scorers"], fixture: ["Fixture", "Fixtures"] }[cual]
        return n.find(x => escenas.includes(x)) || ""
    }
    /// Cómo se llama la escena que se agrega cuando la plantilla no la trae: uno de los nombres que busca escena().
    function nombreDeEscena(cual) {
        return { llave: qsTr("Llave"), posiciones: qsTr("Posiciones"), goleadores: qsTr("Goleadores"), fixture: qsTr("Fixture") }[cual] || ""
    }

    // --- Los patrocinadores -----------------------------------------------------------------------
    /// Sus carteles son un carrusel que se llama como su escena.
    readonly property string deCarteles: escena("carteles")
    readonly property int carteles: { const c = Array.from(Studio.carruseles.carruseles || []).find(x => x.nombre === deCarteles); return c && deCarteles !== "" ? Number(c.laminas) || 0 : 0 }

    // --- El árbol de resultados --------------------------------------------------------------------
    /// Cómo se eligió verlo, y lo que lleva el dibujo (ArbolDeResultados.qml): lo mismo que va a la escena.
    readonly property var arbol: mio.arbol || ({})
    readonly property var dibujo: mio.dibujo || null
    /// Dónde está el escudo de ese equipo, o "".
    function escudo(e) {
        if (!e || !e.escudo || !mio.carpetaWeb) return ""
        const c = String(mio.carpetaWeb).replace(/\\/g, "/")
        return "file://" + (c.startsWith("/") ? "" : "/") + encodeURI(c + "/" + e.escudo).replace(/#/g, "%23")
    }

    // --- Para pasar por mensaje -----------------------------------------------------------------
    function goles(p, lado) {
        return Array.from(p.tantos || []).filter(g => g.lado === lado && g.quien)
            .map(g => { const q = (g.nombre || g.quien) + (g.tipo === "en_contra" ? " " + qsTr("en contra") : ""); return g.minuto ? qsTr("%1 (%2')").arg(q).arg(g.minuto) : q }).join(", ")
    }
    readonly property string formaDelDia: qsTr("dd/MM/yyyy", "cómo se escribe el día")
    /// El día como lo escribe la persona y como lo guarda el torneo (2026-10-24). "" si no es un día.
    function diaIso(escrito) { const x = Date.fromLocaleString(Qt.locale(), escrito, formaDelDia); return isNaN(x.getTime()) ? "" : Qt.formatDate(x, "yyyy-MM-dd") }
    function diaEscrito(iso) { const p = String(iso || "").split("-"); return p.length === 3 ? Qt.formatDate(new Date(Number(p[0]), Number(p[1]) - 1, Number(p[2])), formaDelDia) : "" }
    /// «sáb 24/10», o "" si no tiene día.
    function dia(iso) {
        const p = String(iso || "").split("-")
        return p.length === 3 ? new Date(Number(p[0]), Number(p[1]) - 1, Number(p[2])).toLocaleDateString(Qt.locale(), qsTr("ddd d/M", "día de un partido")) : ""
    }
    /// Los resultados y lo que viene, listos para WhatsApp. Con `todo`, la planilla de la liga: quién hizo
    /// cada gol, las tarjetas y los goleadores, con nombre. Eso no es para un grupo.
    function resumen(todo) {
        const r = [t.nombre]
        const listos = partidos.filter(p => p.estado === "final"), faltan = partidos.filter(p => p.estado === "pendiente")
        if (listos.length > 0) {
            r.push("", qsTr("Resultados"))
            for (const p of listos) {
                r.push(nombre(p, "local") + " " + cuenta(p) + " " + nombre(p, "visitante") + (global(p) ? " · " + global(p) : "") + (p.donde ? " · " + p.donde : "") + (p.motivo ? " · " + p.motivo : ""))
                const g = todo ? [goles(p, "local"), goles(p, "visitante")].filter(x => x).join(" / ") : ""
                if (g) r.push("   " + g)
                if (todo) for (const c of p.tarjetas) r.push("   " + (c.color === "roja" ? qsTr("Roja") : c.color === "amarilla" ? qsTr("Amarilla") : c.color) + ": " + (c.nombre || nombre(p, c.lado)) + (c.minuto ? " (" + c.minuto + "')" : ""))
            }
        }
        for (const g of grupos) {
            r.push("", grupos.length > 1 ? qsTr("Posiciones, %1").arg(g.nombre) : qsTr("Posiciones"))
            for (const f of g.tabla || []) { const e = equipo(f.equipo); r.push(qsTr("%1. %2: %3 pts").arg(f.pos).arg(e ? e.nombre : "").arg(f.pts)) }
        }
        if (todo && Array.from(mio.goleadores || []).length > 0) {
            r.push("", qsTr("Goleadores"))
            for (const g of mio.goleadores) { const e = equipo(g.equipo); r.push(g.goles + "  " + g.nombre + (e ? " · " + e.nombre : "")) }
        }
        if (faltan.length > 0) {
            r.push("", qsTr("Lo que viene"))
            for (const p of faltan) r.push((variosDias && p.dia ? dia(p.dia) + " " : "") + (p.motivo ? p.motivo + "  " : p.hora ? p.hora + "  " : "") + nombre(p, "local") + (p.empezado ? " " + tantos(p, "local") + " - " + tantos(p, "visitante") + " " : " - ") + nombre(p, "visitante") + (p.lugar ? " · " + p.lugar : ""))
        }
        return r.join("\n")
    }
}
