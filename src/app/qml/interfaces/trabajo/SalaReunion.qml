// Lo que la ventana de la reunión sabe todo el tiempo, aunque se cambie de pantalla: el enlace para entrar (uno
// solo, con el PIN, el mismo en todos los botones), quién pidió la palabra y en qué orden, lo que escriben en el
// chat y quiénes estuvieron. No se ve: las piezas lo leen de ApplicationWindow.window.laSala.
import QtQuick
import QtQuick.Controls
import BA

Item {
    id: raiz
    visible: false
    DatosReunion { id: datos }
    readonly property var conf: Studio.conference
    readonly property var guionVm: Studio.evento.guionVm

    // --- El enlace: el de afuera si hay acceso por internet; si no, el de esta red --------------------------
    readonly property bool internet: datos.internet
    readonly property string donde: internet ? "remote" : "local"
    /// Anda desde afuera, pero mañana es otro: no sirve para una invitación.
    readonly property bool provisorio: datos.provisorio
    readonly property string porQueProvisorio: Studio.enlaces && Studio.enlaces.avisoTunel || ""
    property string enlace: ""
    property string problema: ""
    property bool conectando: false
    onDondeChanged: { conectando = false; enlace = ""; pedir() }
    Component.onCompleted: { pedir(); anotarEntrada.restart(); anotarReunion.restart(); mirarPresentes() }
    function pedir() { problema = ""; conf.requestQr(donde, true) }
    function conectar() { conectando = true; esperaRed.restart(); Studio.enlaces.activar("tunel", true) }
    /// Donde se carga la cuenta que deja la dirección fija.
    function dejarloFijo() { Studio.seccionConfig = "Pinggy"; ApplicationWindow.window.sacar("pagina:configuracion") }
    function copiarEnlace() {
        if (enlace === "") { Studio.notify(problema !== "" ? problema : qsTr("Todavía se está preparando el enlace."), "warn"); pedir(); return }
        Studio.copiar(enlace)
        Studio.notify(provisorio ? qsTr("Enlace copiado. Sirve para hoy: después cambia.") : internet ? qsTr("Enlace copiado") : qsTr("Enlace copiado. Anda solo en tu red."), "ok")
    }
    Connections {
        target: raiz.conf
        function onQrReady(t, url, modules, message) {
            // Otra pantalla puede pedir el mismo enlace sin el PIN: ese no sirve para invitar.
            if (t !== raiz.donde || (url !== "" && url.indexOf("pin=") < 0)) return
            raiz.enlace = url; raiz.problema = url === "" ? message : ""
        }
        function onSalaChanged() { if (!otraSala.running) otraSala.start() }
    }
    // Si cambió la sala o el PIN, el enlace es otro.
    Timer { id: otraSala; interval: 1500; onTriggered: raiz.pedir() }
    Timer { id: esperaRed; interval: 30000; onTriggered: raiz.conectando = false }

    // --- Lo mismo para la página (que quien la abre con su clave entre con un toque) y para el calendario ----
    readonly property string entrada: enlace.indexOf("#") > 0 ? enlace.slice(enlace.indexOf("#")) : ""
    readonly property string cita: datos.cita(enlace)
    property string anotada: ""
    onEntradaChanged: anotarEntrada.restart()
    onCitaChanged: anotarEntrada.restart()
    Timer {
        id: anotarEntrada
        interval: 1200
        onTriggered: {
            const x = raiz.entrada + raiz.cita
            if (raiz.entrada === "" || raiz.guionVm.abierto === "" || x === raiz.anotada || !Studio.oficio) return
            if (!Studio.oficio.hacer("entrada", { entrada: raiz.entrada, cita: raiz.cita, sinDeshacer: true })) raiz.anotada = x
        }
    }

    // --- Quién pidió hablar, en el orden en que lo pidió: [{uid, nombre}] -------------------------------------
    property var manos: []
    function mano(uid, nombre, arriba) {
        const ya = manos.some(m => m.uid === uid)
        if (arriba && !ya) manos = manos.concat([{ uid: uid, nombre: nombre }])
        else if (!arriba && ya) manos = manos.filter(m => m.uid !== uid)
    }
    /// Quien tiene la palabra: [{uid, nombre}]. Está en el lugar 1, que es el que muestra la escena «El que habla».
    // Por texto: `onAir` avisa cada segundo por su reloj, y la lista no puede rearmarse con cada aviso.
    readonly property string enUso: JSON.stringify(Array.from(conf.onAir || []).map(p => ({ uid: String(p.uid || p.id || ""), nombre: String(p.name || "") })))
    readonly property var hablan: JSON.parse(enUso)
    /// Dársela a uno se la saca al anterior, que vuelve a su lugar. No cambia la escena ni abre ningún micrófono.
    function palabra(uid, si) {
        conf.speakerOnAir(uid, si)
        if (!si && manos.some(m => m.uid === uid)) conf.request(uid, "lower-hand")
    }
    Instantiator {
        id: estan
        model: raiz.conf.inside
        delegate: QtObject {
            required property string uid; required property string name; required property bool hand
            property bool entro: false // mientras se arma, todavía no tiene nombre
            onHandChanged: if (entro) raiz.mano(uid, name, hand)
            Component.onCompleted: { entro = true; raiz.mano(uid, name, hand) }
        }
        onObjectRemoved: (i, o) => raiz.mano(o.uid, "", false)
    }
    /// Cuántos están conectados desde afuera.
    readonly property int aDistancia: estan.count
    /// Al terminar: nadie se queda mirando y oyendo lo que se habla después. Si vuelven a tocar el enlace, esperan.
    function despedirATodos() {
        const uids = []
        for (let i = 0; i < estan.count; ++i) { const o = estan.objectAt(i); if (o && o.uid) uids.push(o.uid) }
        for (const u of uids) conf.kick(u)
        return uids.length
    }

    // --- El chat: lo último que escribió alguien de afuera, y cuánto falta leer ---------------------------------
    property var ultimo: null
    property int sinLeer: 0
    Instantiator {
        model: raiz.conf.chat
        delegate: QtObject { required property var fromName; required property var fromId; required property var to; required property var text; required property var mine }
        onObjectAdded: (i, o) => {
            if (o.mine === true || o.fromId === "host") return
            raiz.ultimo = { nombre: String(o.fromName || ""), uid: String(o.fromId || ""), texto: String(o.text || ""), privado: o.to !== "all" }
            raiz.sinLeer++
        }
    }

    // --- Quiénes estuvieron: los que entran con el enlace mientras se trata un tema ------------------------------
    property var yaAnotados: []
    readonly property var adentro: { const n = conf.nombres || {}, l = []; for (const k in n) if (String(n[k]).trim() !== "") l.push(String(n[k]).trim()); return l }
    readonly property bool enCurso: datos.actual !== null
    readonly property int reunion: datos.privado.numero || datos.privado.anteriores || 0
    onReunionChanged: yaAnotados = []
    onAdentroChanged: mirarPresentes()
    onEnCursoChanged: mirarPresentes()
    function mirarPresentes() {
        if (!enCurso || !Studio.oficio) return
        const estan = Array.from(datos.privado.presentes || []).map(n => n.toLowerCase())
        // Al que se sacó de la lista a mano no se lo vuelve a anotar.
        const nuevos = adentro.filter(n => !yaAnotados.includes(n) && !estan.includes(n.toLowerCase()))
        if (nuevos.length === 0) return
        yaAnotados = yaAnotados.concat(nuevos)
        Studio.oficio.hacer("presentes", { nombres: nuevos.join("\n"), sumar: true, sinDeshacer: true })
    }

    /// Se pidió que lo que se dice quede escrito en un archivo (Lectura.qml).
    property bool guardaTexto: false
    /// Lo que se dice deja de quedar escrito, en todos los micrófonos. Al terminar, al preparar la próxima y al abrir
    /// otra reunión: nadie lo puede dejar prendido sin saberlo. true si estaba guardando en alguno.
    function dejarDeGuardarTexto() {
        guardaTexto = false
        const au = Studio.audio
        if (!au || typeof au.selectSource !== "function" || typeof au.setTextoOpciones !== "function") return false
        const antes = au.selected
        let habia = false
        for (const f of Array.from(au.sources || [])) {
            au.selectSource(f.nombre)
            for (const n of Array.from((au.graph || {}).nodos || []))
                if (n.tipo === "texto" && n.salidas && n.salidas.archivo) { au.setTextoOpciones(n.id, { salidas: { archivo: false } }); habia = true }
        }
        if (antes) au.selectSource(antes)
        return habia
    }

    // --- El nombre y el día de la reunión, los que se ven en «Invitar»: los lleva la minuta ----------------------
    readonly property string nombreReunion: datos.nombre
    readonly property string diaReunion: String((guionVm.guion || {}).fecha || "")
    readonly property string enLaMinuta: (datos.privado.titulo || "") + "|" + (datos.privado.dia || "")
    onNombreReunionChanged: anotarReunion.restart()
    onDiaReunionChanged: anotarReunion.restart()
    onEnLaMinutaChanged: anotarReunion.restart()
    Timer {
        id: anotarReunion
        interval: 400
        onTriggered: {
            if (raiz.guionVm.abierto === "" || !Studio.oficio || !Studio.oficio.vista) return
            if (raiz.enLaMinuta === raiz.nombreReunion + "|" + raiz.diaReunion) return
            Studio.oficio.hacer("reunion", { titulo: raiz.nombreReunion, dia: raiz.diaReunion, sinDeshacer: true })
        }
    }

    // --- Lo que quedó tapado de otra reunión y ya se miró ----------------------------------------------------------
    property bool tapadosVistos: false
}
