// El vivo de esta celebración: calcula la próxima fecha del horario de siempre, busca si ya está
// creado en la cuenta y lo usa o, si no, lo crea (Studio.cuentas.vivos). Sin nada que se vea: lo
// muestra PanelVivoSemanal, y una copia en la ventana (`solo`) lo deja armado cada semana.
//
// El horario de siempre es de la instalación (equipo.vivo.*). Lo de esta fecha es del proyecto
// (vivo.*): así el vivo público del domingo nunca queda puesto en el proyecto de un casamiento.
import QtQuick
import BA

Item {
    id: vs
    visible: false
    /// Que lo arme sin que nadie lo pida, si la persona lo dejó dicho.
    property bool solo: false
    readonly property var vivos: Studio.cuentas ? Studio.cuentas.vivos : null

    property string tipo: "semana"          ///< semana | fecha (un casamiento, una despedida)
    property string nombre: ""
    property string plataforma: "youtube"
    property string cuenta: "principal"
    property string privacidad: "public"
    property int diaSemana: 0               ///< 0 = domingo, como Date.getDay()
    property int hora: 10
    property int minuto: 0
    property string fecha: ""               ///< «2026-10-24», solo con tipo «fecha»
    property bool automatico: false
    property string descripcion: ""         ///< lo que se lee debajo del video
    /// La persona dijo que este proyecto es el de todas las semanas (no solo que nadie dijo nada).
    property bool deSiempre: false

    property string url: ""
    property string cuando: ""              ///< el inicio (ISO) del vivo que quedó armado
    property string idVivo: ""
    property string tituloVivo: ""
    /// "" | buscando | armando | enlace: por dónde va. Con `error`, lo que pasó.
    property string paso: ""
    property string error: ""
    signal listo()
    signal guardado()

    readonly property bool facebookCerrado: plataforma === "facebook" && privacidad !== "public"

    function leer() {
        const de = (k, x) => Studio.uiValor(k, x)
        tipo = String(de("vivo.tipo", "semana"))
        const p = tipo === "semana" ? "equipo.vivo." : "vivo."
        deSiempre = de("vivo.tipo", "") === "semana"
        nombre = String(de(p + "nombre", ""))
        descripcion = String(de(p + "descripcion", ""))
        plataforma = String(de(p + "plataforma", "youtube"))
        cuenta = String(de(p + "cuenta", "principal"))
        privacidad = String(de(p + "privacidad", tipo === "semana" ? "public" : "unlisted"))
        diaSemana = Number(de("equipo.vivo.dia", 0))
        hora = Number(de(p + "hora", 10)); minuto = Number(de(p + "minuto", 0))
        fecha = String(de("vivo.fecha", ""))
        automatico = de("equipo.vivo.automatico", false) === true
        url = String(de("vivo.url", "")); cuando = String(de("vivo.cuando", ""))
        idVivo = String(de("vivo.id", "")); tituloVivo = String(de("vivo.titulo", ""))
    }
    function guardar() {
        const p = tipo === "semana" ? "equipo.vivo." : "vivo."
        Studio.uiGuardar("vivo.tipo", tipo)
        Studio.uiGuardar(p + "nombre", nombre)
        Studio.uiGuardar(p + "descripcion", descripcion)
        Studio.uiGuardar(p + "plataforma", plataforma)
        Studio.uiGuardar(p + "cuenta", cuenta)
        Studio.uiGuardar(p + "privacidad", privacidad)
        Studio.uiGuardar(p + "hora", hora)
        Studio.uiGuardar(p + "minuto", minuto)
        if (tipo === "semana") {
            Studio.uiGuardar("equipo.vivo.dia", diaSemana)
            Studio.uiGuardar("equipo.vivo.automatico", automatico)
        } else {
            Studio.uiGuardar("vivo.fecha", fecha)
        }
        deSiempre = tipo === "semana"
        guardado()
    }

    /// Cuándo es la próxima. Hasta tres horas después de empezada sigue siendo la de hoy.
    function proxima(ahora) {
        const a = ahora || new Date()
        if (tipo !== "semana") {
            const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(fecha)
            return m ? new Date(+m[1], +m[2] - 1, +m[3], hora, minuto) : null
        }
        const d = new Date(a.getFullYear(), a.getMonth(), a.getDate(), hora, minuto)
        let faltan = (diaSemana - d.getDay() + 7) % 7
        if (faltan === 0 && a.getTime() > d.getTime() + 3 * 3600000) faltan = 7
        d.setDate(d.getDate() + faltan)
        return d
    }
    /// Con el huso de esta computadora: el de ese día, que con el horario de verano puede ser otro.
    function iso(d) {
        const dos = (n) => String(Math.floor(Math.abs(n))).padStart(2, "0")
        const min = -d.getTimezoneOffset()
        return d.getFullYear() + "-" + dos(d.getMonth() + 1) + "-" + dos(d.getDate()) + "T" + dos(d.getHours()) + ":" + dos(d.getMinutes()) + ":00"
             + (min < 0 ? "-" : "+") + dos(Math.abs(min) / 60) + ":" + dos(Math.abs(min) % 60)
    }
    function fechaEscrita(d) { return d ? d.toLocaleDateString(Qt.locale(), Locale.LongFormat) : "" }
    function horaEscrita(d) { return d ? d.toLocaleTimeString(Qt.locale(), Locale.ShortFormat) : "" }
    /// El título lleva la fecha: así cada semana se distingue en el canal.
    function titulo() {
        const n = nombre.trim(), d = proxima()
        return tipo === "semana" && d ? qsTr("%1, %2").arg(n).arg(fechaEscrita(d)) : n
    }
    /// Ya está armado para la próxima fecha.
    readonly property bool hecho: idVivo !== "" && cuando !== ""
    function alDia() {
        const d = proxima()
        if (vivos && Array.from(vivos.porSalida["principal"] || []).some(x => x.vivo === idVivo && x.terminado === true)) return false
        return hecho && d !== null && Math.abs(new Date(cuando).getTime() - d.getTime()) < 600000
    }

    // --- Armarlo -----------------------------------------------------------------------------------
    property var pedido: null
    function armar() {
        const d = proxima()
        error = ""
        if (!vivos) { error = qsTr("Esta versión no tiene cuentas para transmitir."); return }
        if (nombre.trim() === "") { error = qsTr("Ponele un nombre a la celebración."); return }
        if (d === null) { error = qsTr("Elegí el día."); return }
        if (tipo !== "semana" && d.getTime() < Date.now() - 3 * 3600000) { error = qsTr("Esa fecha ya pasó."); return }
        if (facebookCerrado) { error = qsTr("Facebook no tiene vivos con enlace privado. Usá YouTube."); return }
        guardar()
        pedido = { cuando: d, titulo: titulo(), viejo: idVivo }
        paso = "buscando"
        vivos.cargarVivos(plataforma, cuenta)
    }
    function fallar(e) { paso = ""; error = e }
    function filaDelVivo() {
        const l = vivos.vivos
        for (let i = 0; i < l.count; ++i) {
            const f = l.fila(i)
            // En YouTube manda la fecha; Facebook no la dice, y ahí se busca por el título.
            const t = new Date(f.inicio || "").getTime()
            if (plataforma === "youtube" ? Math.abs(t - pedido.cuando.getTime()) < 600000 || (paso === "enlace" && f.titulo === pedido.titulo)
                                         : f.titulo === pedido.titulo) return f
        }
        return null
    }
    function terminar(f) {
        url = f ? f.url || "" : ""; idVivo = f ? f.uid : ""; tituloVivo = pedido.titulo; cuando = iso(pedido.cuando)
        Studio.uiGuardar("vivo.url", url); Studio.uiGuardar("vivo.id", idVivo)
        Studio.uiGuardar("vivo.titulo", tituloVivo); Studio.uiGuardar("vivo.cuando", cuando)
        // El de la semana pasada se saca de la salida: si queda, se transmite también ahí.
        const viejos = (vivos.porSalida["principal"] || []).filter(x => pedido.viejo !== "" && x.vivo === pedido.viejo && x.vivo !== idVivo)
        for (const x of viejos) Studio.emision.borrarDestinoUi(x.uid)
        paso = ""
        listo()
    }
    Connections {
        target: vs.vivos
        function onVivosDeCambio() {
            const de = vs.vivos.vivosDe
            if (vs.paso !== "buscando" && vs.paso !== "enlace") return
            if (de.cargando === true || de.plataforma !== vs.plataforma || de.cuenta !== vs.cuenta) return
            if ((de.error || "") !== "") { vs.fallar(de.error); return }
            const f = vs.filaDelVivo()
            if (vs.paso === "enlace") { vs.terminar(f); return }
            vs.paso = "armando"
            const ya = (vs.vivos.porSalida["principal"] || []).some(x => f && x.vivo === f.uid)
            if (ya) vs.terminar(f)
            else if (f) vs.vivos.asignarVivoUi("principal", vs.plataforma, vs.cuenta, f.uid, f.titulo, f.privacidad || "")
            else vs.vivos.crearVivoUi("principal", vs.plataforma, vs.cuenta, vs.pedido.titulo, vs.privacidad,
                                      vs.pedido.cuando.getTime() > Date.now() + 60000 ? vs.iso(vs.pedido.cuando) : "",
                                      vs.descripcion.trim() === "" ? ({}) : ({ descripcion: vs.descripcion.trim() }))
        }
        function onAsignado(e) {
            if (vs.paso !== "armando") return
            if (e !== "") { vs.fallar(e); return }
            vs.paso = "enlace" // el enlace para compartir viene en la lista
            vs.vivos.cargarVivos(vs.plataforma, vs.cuenta)
        }
    }

    Component.onCompleted: leer()
    // Al abrir se espera a que las cuentas estén conectadas; después, por si el programa queda abierto.
    Timer {
        interval: 20000; repeat: true; running: vs.solo
        onTriggered: {
            interval = 1800000
            vs.leer()
            if (vs.automatico && vs.deSiempre && vs.nombre !== ""
                && vs.paso === "" && !vs.alDia() && !Studio.aire.transmitiendo) vs.armar()
        }
    }
}
