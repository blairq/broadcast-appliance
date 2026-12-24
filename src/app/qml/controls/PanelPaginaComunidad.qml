// La página que siguen desde su casa, cargada por la secretaría: el enlace y el QR, los avisos, los
// próximos horarios, cómo colaborar y las celebraciones grabadas. Escribe la ficha de la página
// (evento/PaginaPropia, Studio.evento.webVm); lo que se canta y se lee sale solo del cancionero.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

Flickable {
    id: pp
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property var web: Studio.evento.webVm
    readonly property var w: web.web || ({})
    readonly property var ficha: (w.sitio || {}).info || ({})
    readonly property var direccion: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento : ({})
    /// Solo entra quien recibió el enlace completo, que lleva la clave (evento/PaginaPropia).
    readonly property bool privada: (w.sitio || {}).privada === true
    readonly property var conClave: Array.from(Studio.enlaces ? Studio.enlaces.servicios : []).find(s => s.id === "web") || ({})
    readonly property string url: (privada ? conClave.remoto : direccion.remoto) || ""
    /// Esta celebración es de una fecha única: un casamiento, una despedida.
    property bool deFamilia: false
    function leer() { deFamilia = Studio.uiValor("vivo.tipo", "semana") === "fecha" }
    onVisibleChanged: if (visible) leer()

    /// Privada, la dirección tampoco dice de quién es: la de fábrica sale del nombre de la celebración.
    function hacerPrivada(si) {
        web.setWebSitio(si ? { privada: true, subdominio: "celebracion" + Math.floor(100000 + Math.random() * 900000) } : { privada: false })
    }
    function crear() {
        const r = web.generarWeb(false)
        if (r.error) { Studio.notify(r.error, "error"); return }
        leer()
        if (deFamilia) hacerPrivada(true)
    }

    /// Cambia un campo de la ficha y deja los demás como están.
    function poner(clave, valor) {
        if (JSON.stringify(ficha[clave] ?? "") === JSON.stringify(valor)) return
        web.setWebSitio({ info: Object.assign({}, ficha, { [clave]: valor }) })
    }
    function sumar(clave, fila) { poner(clave, Array.from(ficha[clave] || []).concat([fila])) }
    function sacar(clave, i) { poner(clave, Array.from(ficha[clave] || []).filter((_, k) => k !== i)) }
    function hoy() { const d = new Date(); return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0") }
    /// «7/2» o «7/2/2027» → «2027-02-07»; sin año, la próxima vez que llega ese día. "" si no se entiende.
    function dia(texto) {
        const m = /^\s*(\d{1,2})[\/.-](\d{1,2})(?:[\/.-](\d{4}))?\s*$/.exec(texto)
        if (!m) return ""
        const ingles = Qt.locale().dateFormat(Locale.ShortFormat).toLowerCase().startsWith("m")
        const d = +m[ingles ? 2 : 1], mes = +m[ingles ? 1 : 2]
        const arma = (a) => a + "-" + String(mes).padStart(2, "0") + "-" + String(d).padStart(2, "0")
        const a = m[3] ? +m[3] : new Date().getFullYear()
        const f = new Date(a, mes - 1, d)
        if (f.getMonth() !== mes - 1 || f.getDate() !== d) return ""
        return !m[3] && arma(a) < hoy() ? arma(a + 1) : arma(a)
    }
    /// Como lo entiende `dia`: con el año, «24/12/2026».
    function diaCorto(s) {
        const p = String(s).split("-")
        return p.length !== 3 ? "" : (Qt.locale().dateFormat(Locale.ShortFormat).toLowerCase().startsWith("m") ? [+p[1], +p[2], p[0]] : [+p[2], +p[1], p[0]]).join("/")
    }
    function diaEscrito(s) {
        const p = String(s || "").split("-")
        return p.length === 3 ? new Date(+p[0], +p[1] - 1, +p[2]).toLocaleDateString(Qt.locale(), Locale.ShortFormat) : ""
    }

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 13 } }
    component Subtitulo: Text { Layout.fillWidth: true; Layout.topMargin: 10; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
    component Escrito: TextField {
        Layout.fillWidth: true
        font { family: Theme.font; pixelSize: 15 }
        Accessible.name: placeholderText
    }
    /// Un campo suelto de la ficha: se guarda al salir de él.
    component Campo: Escrito {
        property string clave: ""
        text: pp.ficha[clave] || ""
        onEditingFinished: pp.poner(clave, text.trim())
    }
    /// Las filas cargadas de una lista, con su botón para sacarlas.
    component Filas: ColumnLayout {
        id: filas
        property string clave: ""
        property var renglon: (x) => ""
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: Array.from(pp.ficha[filas.clave] || [])
            delegate: Rectangle {
                id: una
                required property var modelData
                required property int index
                Layout.fillWidth: true
                implicitHeight: Math.max(44, t.implicitHeight + 16); radius: Theme.redondeo(10)
                color: Theme.velo(0.05)
                Text { id: t; anchors { left: parent.left; right: x.left; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 8 }
                       wrapMode: Text.WordWrap; textFormat: Text.PlainText; text: filas.renglon(una.modelData); color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                GlassButton { id: x; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                              compact: true; text: "✕"; Accessible.name: qsTr("Sacar"); onClicked: pp.sacar(filas.clave, una.index) }
            }
        }
    }

    // --- Guardada en una carpeta, para que se vea toda la semana ------------------------------------
    property var guardada: ({})
    property bool guardando: false
    readonly property Rutas rutas: Rutas { }
    FolderDialog {
        id: dondeGuardar
        title: qsTr("Dónde guardar la página")
        onAccepted: { pp.guardada = ({}); pp.guardando = true; pp.web.exportarWeb(selectedFolder.toString()) }
    }
    Connections { target: pp.web; function onWebExportada(r) { pp.guardando = false; pp.guardada = r } }

    // La que se acaba de transmitir ya viene escrita: falta tocar «Sumar».
    Component.onCompleted: {
        leer()
        gTitulo.text = String(Studio.uiValor("vivo.titulo", ""))
        gEnlace.text = String(Studio.uiValor("vivo.url", ""))
        // La fecha es la de la celebración, no la del día en que se suma.
        const c = String(Studio.uiValor("vivo.cuando", "")).slice(0, 10)
        gDia.text = pp.diaCorto(c || pp.hoy())
    }

    ColumnLayout {
        id: hoja
        x: 14; y: 14
        width: pp.width - 28
        spacing: 8

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: enlace.implicitHeight + 28; radius: Theme.redondeo(14)
            color: Theme.velo(0.06)
            ColumnLayout {
                id: enlace
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                spacing: 6
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: pp.url !== "" ? qsTr("La página está abierta") : pp.w.hay ? qsTr("La página está lista, sin dirección en internet") : qsTr("Todavía no hay página")
                    color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
                }
                Rotulo {
                    text: pp.url !== "" ? pp.url
                          : pp.w.hay ? qsTr("Para que se pueda abrir desde afuera hay que prender el acceso remoto en «Avanzado…», una sola vez. Mientras tanto, compartí el enlace del vivo.")
                                     : qsTr("Muestra el vivo, lo que se canta y se lee, los avisos y los horarios. Quien la abre no tiene que instalar nada.")
                }
                Flow {
                    Layout.fillWidth: true; spacing: 8
                    GlassButton { visible: !pp.w.hay; active: true; text: qsTr("Crear la página"); onClicked: pp.crear() }
                    GlassButton { visible: pp.url !== ""; active: true; text: qsTr("Copiar el enlace"); onClicked: { Studio.copiar(pp.url); Studio.notify(qsTr("Enlace copiado"), "ok") } }
                    GlassButton { visible: pp.url !== ""; text: qsTr("Mostrar el QR"); onClicked: Studio.mostrarQr(pp.url, qsTr("Seguí la celebración"), "", "verde") }
                    GlassButton { visible: pp.url !== ""; text: qsTr("Verla"); onClicked: Qt.openUrlExternally(pp.url) }
                }
            }
        }

        Rotulo {
            visible: !!pp.w.hay
            text: qsTr("Se ve mientras este programa está abierto. Para que los avisos, los horarios y los videos queden toda la semana, guardala en una carpeta y subila al sitio de la comunidad.")
        }
        Flow {
            visible: pp.w.exportable === true
            Layout.fillWidth: true; spacing: 8
            GlassButton { text: pp.guardando ? qsTr("Guardando…") : qsTr("Guardar la página para subirla"); enabled: !pp.guardando; onClicked: dondeGuardar.open() }
            GlassButton { visible: !!pp.guardada.carpeta; text: qsTr("Abrir la carpeta"); onClicked: Qt.openUrlExternally(pp.rutas.url(pp.guardada.carpeta)) }
        }
        Rotulo {
            visible: text !== ""
            color: pp.guardada.error ? Theme.warn : Theme.textDim
            text: pp.guardada.error || (!pp.guardada.carpeta ? "" : [qsTr("La página quedó lista. Subí todo lo que hay en esa carpeta."),
                  pp.guardada.reservado ? qsTr("Lo que pide la clave no se incluyó.") : ""].filter(s => s !== "").join(" "))
        }

        Subtitulo { visible: !!pp.w.hay; text: qsTr("Quién la puede abrir") }
        Flow {
            visible: !!pp.w.hay
            Layout.fillWidth: true; spacing: 8
            GlassButton { active: !pp.privada; text: qsTr("Cualquiera"); onClicked: if (pp.privada) pp.hacerPrivada(false) }
            GlassButton { active: pp.privada; text: qsTr("Solo quien recibe el enlace"); onClicked: if (!pp.privada) pp.hacerPrivada(true) }
        }
        Rotulo {
            visible: !!pp.w.hay && (pp.privada || pp.deFamilia)
            color: pp.privada ? Theme.textDim : Theme.warn
            text: pp.privada ? qsTr("Sin el enlace completo no se ve ni el nombre. El video tiene su propio permiso: se elige en «El vivo».")
                             : qsTr("El vivo es para la familia, pero esta página la puede abrir cualquiera.")
        }

        Subtitulo { text: qsTr("Un aviso para ahora") }
        RowLayout {
            Layout.fillWidth: true
            Escrito { id: ahora; placeholderText: qsTr("Empezamos diez minutos más tarde") }
            GlassButton { text: qsTr("Publicar"); enabled: ahora.text.trim() !== "" && !!pp.w.hay; onClicked: { pp.web.setAvisoWeb(ahora.text.trim()); ahora.clear() } }
            GlassButton { text: qsTr("Sacar"); visible: !!(pp.w.aviso || {}).texto; onClicked: pp.web.setAvisoWeb("") }
        }
        Rotulo { visible: !!(pp.w.aviso || {}).texto; text: qsTr("Se está viendo: %1").arg((pp.w.aviso || {}).texto || "") }

        Subtitulo { text: qsTr("Avisos de la comunidad") }
        Filas { clave: "avisos"; renglon: (x) => [x.titulo, x.texto].filter(s => !!s).join(": ") }
        RowLayout {
            Layout.fillWidth: true
            Escrito { id: aTitulo; Layout.preferredWidth: 1; placeholderText: qsTr("Título") }
            Escrito { id: aTexto; Layout.preferredWidth: 2; placeholderText: qsTr("Lo que hay que saber") }
            GlassButton { text: qsTr("Sumar"); enabled: aTitulo.text.trim() !== ""
                          onClicked: { pp.sumar("avisos", { titulo: aTitulo.text.trim(), texto: aTexto.text.trim() }); aTitulo.clear(); aTexto.clear() } }
        }

        Subtitulo { text: qsTr("Próximas celebraciones") }
        Filas { clave: "proximos"; renglon: (x) => [pp.diaEscrito(x.dia), x.hora, x.titulo, x.detalle].filter(s => !!s).join(" · ") }
        RowLayout {
            Layout.fillWidth: true
            Escrito { id: pTitulo; Layout.preferredWidth: 3; placeholderText: qsTr("Qué se celebra") }
            Escrito { id: pDia; Layout.fillWidth: false; Layout.preferredWidth: 106; placeholderText: qsTr("Día (24/12)") }
            Escrito { id: pHora; Layout.fillWidth: false; Layout.preferredWidth: 118; placeholderText: qsTr("Hora (20:00)") }
            GlassButton {
                text: qsTr("Sumar")
                enabled: pTitulo.text.trim() !== "" && pp.dia(pDia.text) !== "" && /^([01]?\d|2[0-3]):[0-5]\d$/.test(pHora.text.trim())
                onClicked: {
                    pp.sumar("proximos", { titulo: pTitulo.text.trim(), dia: pp.dia(pDia.text), hora: pHora.text.trim().padStart(5, "0") })
                    pTitulo.clear(); pDia.clear(); pHora.clear()
                }
            }
        }

        Subtitulo { text: qsTr("Dónde es") }
        Campo { clave: "lugar"; placeholderText: qsTr("Nombre del lugar") }
        Campo { clave: "direccion"; placeholderText: qsTr("Dirección") }
        Campo { clave: "contacto"; placeholderText: qsTr("Teléfono o correo de la secretaría") }

        Subtitulo { text: qsTr("Cómo colaborar") }
        Rotulo { text: qsTr("Se ve solo si lo completás.") }
        Campo { clave: "colaborarTexto"; placeholderText: qsTr("Para qué es la colaboración") }
        Campo { clave: "colaborarDato"; placeholderText: qsTr("Alias o cuenta para copiar") }

        Subtitulo { text: qsTr("Celebraciones para volver a ver") }
        Filas { clave: "anteriores"; renglon: (x) => [pp.diaEscrito(x.dia), x.titulo, x.enlace].filter(s => !!s).join(" · ") }
        RowLayout {
            Layout.fillWidth: true
            Escrito { id: gTitulo; Layout.preferredWidth: 1; placeholderText: qsTr("Nombre") }
            Escrito { id: gDia; Layout.fillWidth: false; Layout.preferredWidth: 106; placeholderText: qsTr("Día (24/12)") }
            Escrito { id: gEnlace; Layout.preferredWidth: 1; placeholderText: qsTr("Enlace del video") }
            GlassButton { text: qsTr("Sumar"); enabled: gTitulo.text.trim() !== "" && /^https?:\/\//.test(gEnlace.text.trim()) && pp.dia(gDia.text) !== ""
                          onClicked: { pp.sumar("anteriores", { titulo: gTitulo.text.trim(), dia: pp.dia(gDia.text), enlace: gEnlace.text.trim() }); gTitulo.clear(); gEnlace.clear() } }
        }
        Rotulo { text: qsTr("No sumes acá un casamiento ni una despedida, salvo que la familia lo pida.") }
    }
}
