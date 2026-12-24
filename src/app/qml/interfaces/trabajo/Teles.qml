// Las teles del lugar: qué muestra cada una, si contesta, y cómo se pone una nueva.
//
// Cada tele abre su página (versiones/senaletica/web/pantalla.html) y dice cada pocos segundos que está
// viva; quién contesta, desde cuándo no y si suena lo lleva la cartelera (`privado.teles`). Para no escribir una dirección larga con el control remoto, la tele abre la corta (/pantalla) y
// desde acá se le dice cuál es: la página corta queda esperando y el programa la manda a la suya.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var p: Studio.pantallas
    readonly property var teles: v ? Array.from(v.pantallas) : []
    /// {id: {estado: anda | espera | caida | falta, vistaMs, copias, desde, sonido}}
    readonly property var estados: v ? v.privado.teles : ({})
    function estado(id) { return estados[id] ? estados[id].estado : "falta" }
    readonly property int andan: teles.filter(t => estado(t.id) === "anda").length
    dato: teles.length > 0 ? qsTr("%1 de %2 andando").arg(andan).arg(teles.length) : ""

    readonly property var direcciones: Studio.direcciones ? Studio.direcciones.porId : ({})
    /// http://192.168.0.10:8787, sin nada más: por la red del local va sin certificado, que es lo que un televisor acepta.
    readonly property string casa: direcciones.pantalla && direcciones.pantalla.local ? direcciones.pantalla.local.replace(/\/pantalla\/$/, "") : ""
    readonly property string afuera: direcciones.evento && direcciones.evento.remoto ? direcciones.evento.remoto.replace(/\/$/, "") : ""
    readonly property string sinPagina: direcciones.evento && !direcciones.evento.local ? direcciones.evento.motivo_local || "" : ""
    function pagina(id) { return "/evento/_/propio/pantalla.html?p=" + encodeURIComponent(id) + (v && v.lugar ? "&l=" + encodeURIComponent(v.lugar) : "") + (claveDeTele ? "#k=" + claveDeTele : "") }
    /// Les da la dirección completa a las que están abiertas con la de antes.
    function esDeAca(id) { for (const s of Array.from(p.superficies)) if (String(s.que).includes(" · " + id + " · ") && String(s.que).endsWith(", suelta")) p.empujar(s.id, "pantalla", pagina(id)) }
    /// Los televisores que abrieron la dirección corta y todavía no saben cuál son, y los de una tele que se quitó.
    readonly property var esperan: Array.from(p.superficies).filter(s => s.tipo === "pantalla" && s.que === "mensaje").concat(ventana && ventana.quitadas ? ventana.quitadas : [])
    /// Las otras pantallas de esta computadora (la principal no: la tapa el programa).
    readonly property var monitores: Studio.escritorio ? Array.from(Studio.escritorio.monitores).filter(m => !m.principal) : []
    readonly property var muestras: [{ id: "listas", t: qsTr("Las listas de precios") }, { id: "turnos", t: qsTr("Los turnos") },
                                     { id: "avisos", t: qsTr("Solo los avisos") }, { id: "vivo", t: qsTr("Un video o un partido de YouTube") }]
    readonly property var letras: [{ id: "grande", t: qsTr("Grande"), n: 7 }, { id: "mediana", t: qsTr("Mediana"), n: 10 }, { id: "columnas", t: qsTr("Dos columnas"), n: 14 }]
    /// Lo que se está viendo en esa tele, en pocas palabras.
    function seVe(t) {
        if (!v || !t.muestra) return ""
        const avisos = Array.from(v.avisos).filter(a => !a.desdeMs || a.desdeMs <= Date.now())
        if (t.muestra === "turnos") return v.turno ? v.turno.numero : qsTr("Turnos")
        if (t.muestra === "vivo" && (!t.vivoHastaMs || t.vivoHastaMs > Date.now()) && (!t.vivoDesdeMs || t.vivoDesdeMs <= Date.now())) return qsTr("Video")
        if (t.muestra === "avisos") return avisos.length ? avisos[0].texto : qsTr("Sin avisos")
        const ids = Array.from(t.listas), van = Array.from(v.listas).filter(l => (!ids.length || ids.includes(l.id)) && Array.from(v.privado.ahora).includes(l.id))
        return van.length ? van.map(l => l.titulo).join("\n") : qsTr("Cerrado")
    }

    // --- La hora de la computadora ----------------------------------------------------------------------
    /// Todas las teles ven la hora de la computadora corrida lo mismo: suele ser la pila después de un corte de luz, y con
    /// esa hora cambian las listas y los precios programados.
    readonly property int relojMin: v && v.privado.relojMin ? v.privado.relojMin : 0
    Rectangle {
        visible: raiz.relojMin !== 0
        Layout.fillWidth: true
        implicitHeight: textoReloj.implicitHeight + 24
        radius: Theme.redondeo(14)
        color: Theme.live
        Text {
            id: textoReloj
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
            wrapMode: Text.WordWrap; color: Theme.sobre(Theme.live); font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
            text: !parent.visible ? ""
                : (Math.abs(raiz.relojMin) >= 120 ? (raiz.relojMin > 0 ? qsTr("La hora de esta computadora va %1 horas adelantada a la de las teles.") : qsTr("La hora de esta computadora va %1 horas atrasada respecto de las teles.")).arg(Math.round(Math.abs(raiz.relojMin) / 60))
                   : (raiz.relojMin > 0 ? qsTr("La hora de esta computadora va %1 minutos adelantada a la de las teles.") : qsTr("La hora de esta computadora va %1 minutos atrasada respecto de las teles.")).arg(Math.abs(raiz.relojMin)))
                + " " + qsTr("Las listas y los precios programados cambian con esa hora. Corregila en la configuración de la computadora (suele pasar después de un corte de luz).")
        }
    }

    // --- Una tele que espera -----------------------------------------------------------------------
    Repeater {
        model: raiz.esperan
        delegate: Rectangle {
            id: espera
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: filaEspera.implicitHeight + 24
            radius: Theme.redondeo(14)
            color: Theme.destacado
            RowLayout {
                id: filaEspera
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                spacing: 10
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: espera.modelData.numero ? qsTr("Hay una tele esperando: muestra el número %1. ¿Cuál es?").arg(espera.modelData.numero) : qsTr("Hay una tele esperando (%1). ¿Cuál es?").arg(espera.modelData.ip); color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                Repeater {
                    model: raiz.teles.filter(t => raiz.estado(t.id) !== "anda" && !t.monitor)
                    delegate: GlassButton {
                        required property var modelData
                        implicitHeight: 40; letra: 14; active: true; activeColor: Theme.bg
                        text: modelData.nombre
                        onClicked: raiz.p.empujar(espera.modelData.id, "pantalla", raiz.pagina(modelData.id))
                    }
                }
                GlassButton { implicitHeight: 40; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("Una nueva"); icon: "+"; onClicked: que.abrir(null) }
            }
        }
    }
    Vacio {
        visible: raiz.sinPagina !== "" && raiz.v !== null
        texto: raiz.sinPagina
        accion: qsTr("Preparar la página de las teles")
        onPedido: { const r = Studio.evento.webVm.generarWeb(false); if (r.error) Studio.notify(r.error, "error") }
    }

    GridView {
        id: grilla
        readonly property int columnas: Math.max(1, Math.floor(width / 210))
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / columnas); cellHeight: Math.round((cellWidth - 16) * 0.5625) + 130
        model: raiz.teles.concat([{ nueva: true }])
        delegate: Item {
            id: tele
            required property var modelData
            readonly property bool nueva: modelData.nueva === true
            readonly property var e: !nueva && raiz.estados[modelData.id] ? raiz.estados[modelData.id] : ({ estado: "falta", desde: [] })
            readonly property bool anda: e.estado === "anda" || e.estado === "espera"
            readonly property bool caida: !nueva && !anda
            /// Cuándo contestó por última vez, aunque haya sido otro día (0 = nunca: falta ponerla).
            readonly property double ultima: e.vistaMs || 0
            /// Se abrió con una dirección que no dice de qué lugar es: con otro lugar abierto, mostraría lo de ese otro.
            readonly property bool suelta: tele.e.estado === "anda" && tele.e.suelta === true
            readonly property bool muda: anda && (e.sonido === "sin sonido" || e.sonido === "sin voz" || e.sonido === "sin video")
            readonly property color fondo: !caida ? Theme.destacado : ultima ? Theme.live : Theme.panel
            width: GridView.view.cellWidth; height: GridView.view.cellHeight
            ColumnLayout {
                visible: !tele.nueva
                anchors { fill: parent; rightMargin: 16; bottomMargin: 16 }
                spacing: 8
                Rectangle { // la pantalla, con los colores con que se ve
                    Layout.fillWidth: true; Layout.fillHeight: true
                    radius: Theme.redondeo(10)
                    color: tele.fondo
                    opacity: tele.e.estado === "espera" ? 0.6 : 1
                    border { width: tele.caida ? 2 : 1; color: tele.caida && tele.ultima ? Theme.live : Theme.glassBorder }
                    Text {
                        anchors { fill: parent; margins: 14 }
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap; elide: Text.ElideRight; maximumLineCount: 4
                        fontSizeMode: Text.Fit; minimumPixelSize: 14
                        text: tele.caida ? tele.ultima ? qsTr("No contesta") : qsTr("Falta ponerla") : raiz.seVe(tele.modelData)
                        color: tele.caida && !tele.ultima ? Theme.text : Theme.sobre(tele.fondo)
                        font { family: Theme.letraTitulo; pixelSize: 30; weight: Font.Bold }
                    }
                }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: tele.modelData.nombre || ""; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                Text {
                    Layout.fillWidth: true; Layout.preferredHeight: 40; elide: Text.ElideRight; wrapMode: Text.WordWrap; maximumLineCount: 2; lineHeight: 0.95
                    text: tele.nueva ? ""
                        : tele.caida ? tele.ultima ? qsTr("No contesta desde %1").arg(raiz.cuandoFue(tele.ultima)) : qsTr("Todavía no abrió su página")
                        : tele.suelta ? qsTr("No sabe de qué lugar es. ¿Es de acá?")
                        : tele.e.sonido === "sin sonido" ? qsTr("No suena: tocá OK en el control de la tele")
                        : tele.e.sonido === "sin voz" ? qsTr("Suena el timbre, pero esta tele no sabe hablar")
                        : tele.e.sonido === "sin video" ? qsTr("El video no se ve: muestra los precios")
                        : tele.e.copias > 1 ? qsTr("Abierta en %1 aparatos: %2").arg(tele.e.copias).arg(Array.from(tele.e.desde).join(", "))
                        : raiz.muestras.find(m => m.id === tele.modelData.muestra).t
                    color: tele.caida && tele.ultima || tele.muda || tele.suelta ? Theme.live : Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                }
                RowLayout {
                    spacing: 6
                    GlassButton { Layout.fillWidth: true; text: qsTr("Qué muestra"); onClicked: que.abrir(tele.modelData) }
                    GlassButton { visible: !tele.suelta; Layout.fillWidth: true; active: tele.caida; text: qsTr("Ponerla"); onClicked: poner.abrir(tele.modelData) }
                    GlassButton { visible: tele.suelta; Layout.fillWidth: true; active: true; text: qsTr("Es de acá"); onClicked: raiz.esDeAca(tele.modelData.id) }
                    GlassButton { text: "⋯"; Accessible.name: qsTr("Más de esta tele"); onClicked: masTele.popup() }
                    Menu {
                        id: masTele
                        MenuItem { text: qsTr("Ver cómo se ve"); enabled: raiz.casa !== ""; onTriggered: Qt.openUrlExternally(raiz.casa + "/evento/_/propio/pantalla.html?prueba=1&p=" + encodeURIComponent(tele.modelData.id)) }
                        MenuItem { text: qsTr("Probar el sonido"); visible: tele.modelData.muestra === "turnos" || tele.modelData.turno === true; height: visible ? implicitHeight : 0; enabled: tele.anda; onTriggered: raiz.hacer("sonido_probar", { id: tele.modelData.id }) }
                        MenuItem { text: qsTr("Quitar esta tele"); onTriggered: raiz.hacer("quitar", { id: tele.modelData.id }) }
                    }
                }
            }
            Rectangle {
                visible: tele.nueva
                anchors { left: parent.left; right: parent.right; top: parent.top; rightMargin: 16 }
                height: Math.round(width * 0.5625)
                radius: Theme.redondeo(10)
                color: zona.containsMouse ? Theme.panel : "transparent"
                border { width: 2; color: Theme.glassBorder }
                Text { anchors.centerIn: parent; text: qsTr("+ Agregar una tele"); color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
                MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: que.abrir(null) }
                activeFocusOnTab: tele.nueva
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Agregar una tele")
                Accessible.onPressAction: que.abrir(null)
                Keys.onReturnPressed: que.abrir(null)
            }
        }
    }

    // --- Qué muestra --------------------------------------------------------------------------------
    HojaCartelera {
        id: que
        property var t: null
        property string muestra: "listas"
        property var listas: []
        property var fotos: []
        property bool voz: false
        property bool cifras: false
        property bool turno: false
        property string letra: "grande"
        property string diaVivo: ""
        /// Las fotos que se están preparando para la tele (se achican en segundo plano).
        property var subiendo: []
        function abrir(x) {
            t = x
            subiendo = []; fotos = x ? Array.from(x.fotos || []) : []; voz = !!x && x.voz === true
            cifras = !!x && x.cifras === true; turno = !!x && x.turno === true; letra = x ? x.letra || "grande" : "grande"
            const h = x && x.vivoHastaMs ? new Date(x.vivoHastaMs) : null
            hastaVivo.text = h && h > new Date() ? Qt.formatTime(h, "HH:mm") : ""; diaVivo = h && h > new Date() ? raiz.dia(h) : ""
            nombreTele.text = x ? x.nombre : ""; muestra = x ? x.muestra : "listas"
            listas = x ? Array.from(x.listas) : []; vivo.text = x ? x.vivo : ""; segundos.text = String(x && x.segundos || 12)
            open(); if (!x) nombreTele.enfocar()
        }
        titulo: t ? t.nombre : qsTr("Una tele nueva")
        hace: () => {
            if (subiendo.length) { Studio.notify(qsTr("Esperá un momento: se están preparando las fotos."), "error"); return "fotos" }
            const era = t, e = raiz.hacer("pantalla", Object.assign(t ? { id: t.id } : {}, { nombre: nombreTele.text, muestra: muestra, segundos: Number(segundos.text) || 12, fotos: fotos, voz: voz, cifras: cifras, turno: turno, letra: letra },
                                     muestra === "listas" ? { listas: listas } : {}, muestra === "vivo" ? { vivo: vivo.text.trim(), vivoDesdeDia: "", vivoDesdeHora: "", vivoHastaDia: hastaVivo.text.trim() ? diaVivo : "", vivoHastaHora: hastaVivo.text.trim() } : {}))
            // Recién agregada, lo que sigue es ponerla.
            if (e === "" && !era) Qt.callLater(() => { const ts = raiz.teles; if (ts.length) poner.abrir(ts[ts.length - 1]) })
            return e
        }
        CampoCartelera { id: nombreTele; nombre: qsTr("¿Dónde está?"); placeholderText: qsTr("Vidriera") }
        Text { text: qsTr("¿Qué muestra?"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: raiz.muestras
                delegate: GlassButton { required property var modelData; height: 42; letra: 14; text: modelData.t; active: que.muestra === modelData.id; onClicked: que.muestra = modelData.id }
            }
        }
        Text { visible: que.muestra === "listas"; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: que.listas.length === 0 ? qsTr("Muestra todas, cada una a su hora. Tocá las que quieras para mostrar solo esas.") : qsTr("Muestra solo las marcadas, cada una a su hora.") }
        Flow {
            visible: que.muestra === "listas"
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: raiz.v ? raiz.v.listas : []
                delegate: GlassButton {
                    required property var modelData
                    height: 38; letra: 14; text: modelData.titulo; active: que.listas.includes(modelData.id)
                    onClicked: que.listas = active ? que.listas.filter(x => x !== modelData.id) : que.listas.concat([modelData.id])
                }
            }
        }
        RowLayout {
            visible: que.muestra === "listas" || que.muestra === "avisos"
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                   text: que.fotos.length === 0 ? qsTr("Tus fotos pueden pasar entre una hoja y otra.") : qsTr("Estas fotos pasan entre una hoja y otra. Tocá una para sacarla.") }
            GlassButton { implicitHeight: 38; letra: 14; icon: "+"; text: que.subiendo.length ? qsTr("Preparando…") : qsTr("Agregar fotos"); enabled: que.fotos.length < 30 && que.subiendo.length === 0; onClicked: elegirFotos.open() }
        }
        Flow {
            visible: que.fotos.length > 0 && (que.muestra === "listas" || que.muestra === "avisos")
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: que.fotos
                delegate: Rectangle {
                    id: foto
                    required property string modelData
                    required property int index
                    width: 124; height: 70; radius: Theme.redondeo(8); clip: true
                    color: Theme.panel
                    border { width: activeFocus || sobre.containsMouse ? 3 : 1; color: activeFocus || sobre.containsMouse ? Theme.live : Theme.glassBorder }
                    Image { anchors { fill: parent; margins: 3 } asynchronous: true; fillMode: Image.PreserveAspectFit; sourceSize.width: 248
                            source: raiz.carpetaWeb ? "file:///" + raiz.carpetaWeb.replace(/^\/+/, "").split("/").map(encodeURIComponent).join("/").replace("%3A", ":") + "/" + encodeURIComponent(foto.modelData) : "" }
                    function sacar() { que.fotos = que.fotos.filter((_, n) => n !== index) }
                    MouseArea { id: sobre; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: foto.sacar() }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Sacar la foto %1").arg(index + 1)
                    Accessible.onPressAction: sacar()
                    Keys.onReturnPressed: sacar()
                }
            }
        }
        Text { visible: que.muestra === "listas"; text: qsTr("¿Qué letra?"); color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
        Flow {
            visible: que.muestra === "listas"
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: raiz.letras
                delegate: GlassButton { required property var modelData; height: 38; letra: 14; text: qsTr("%1: hasta %2 productos").arg(modelData.t).arg(modelData.n); active: que.letra === modelData.id; onClicked: que.letra = modelData.id }
            }
        }
        CheckBox {
            visible: que.muestra !== "turnos" && (raiz.v ? raiz.v.puestos.length > 0 : false)
            text: qsTr("Mostrar arriba el turno que se llama, con su timbre"); font { family: Theme.font; pixelSize: 15 } checked: que.turno; onToggled: que.turno = checked
        }
        CheckBox {
            visible: que.muestra === "turnos" || que.turno
            text: qsTr("Decir el turno en voz alta"); font { family: Theme.font; pixelSize: 15 } checked: que.voz; onToggled: que.voz = checked
        }
        CheckBox {
            visible: (que.muestra === "turnos" || que.turno) && que.voz
            text: qsTr("Cifra por cifra: «cuatro, cinco» en vez de «cuarenta y cinco»"); font { family: Theme.font; pixelSize: 15 } checked: que.cifras; onToggled: que.cifras = checked
        }
        Text { visible: (que.muestra === "turnos" || que.turno) && que.voz; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Después del timbre, la tele dice el número y a dónde ir. Algunos televisores no saben hablar: en esos suena solo el timbre.") }
        CampoCartelera { id: vivo; visible: que.muestra === "vivo"; nombre: qsTr("Enlace"); placeholderText: "https://www.youtube.com/watch?v=…"
                         ayuda: qsTr("De un video o un vivo de YouTube. Arranca sin sonido. Necesita internet: si se corta, o el video no avanza, la tele vuelve sola a los precios. El enlace queda a la vista de quien abra la página: no pongas uno oculto.") }
        CampoCartelera { id: hastaVivo; visible: que.muestra === "vivo"; nombre: qsTr("¿Hasta qué hora?"); placeholderText: "20:00"; ayuda: qsTr("A esa hora vuelven los precios. Vacío, queda hasta que lo cambies."); onTextChanged: if (text === "") que.diaVivo = "" }
        CampoCartelera { id: segundos; visible: que.muestra !== "vivo"; nombre: qsTr("Segundos que queda cada hoja") }
        GlassButton { visible: que.t !== null; text: qsTr("Quitar esta tele"); onClicked: { raiz.hacer("quitar", { id: que.t.id }); que.close() } }
    }

    readonly property var webVm: Studio.evento.webVm
    readonly property string carpetaWeb: (webVm && webVm.web || {}).carpeta || ""
    FileDialog {
        id: elegirFotos
        title: qsTr("Las fotos para esta tele")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Imágenes (*.jpg *.jpeg *.png *.webp)")]
        onAccepted: {
            // Un nombre por foto: con el mismo, la nueva reemplazaría a la anterior.
            const lote = "tele-" + Date.now().toString(36) + "-"
            Array.from(selectedFiles).slice(0, 30 - que.fotos.length).forEach((f, n) => {
                que.subiendo = que.subiendo.concat([lote + n])
                raiz.webVm.subirImagenWeb(f.toString(), lote + n, 1920)
            })
        }
    }
    Connections {
        target: raiz.webVm
        ignoreUnknownSignals: true
        function onImagenWebLista(i) {
            if (!que.subiendo.includes(i.nombre)) return
            que.subiendo = que.subiendo.filter(x => x !== i.nombre)
            if (i.error) Studio.notify(i.error, "error")
            else que.fotos = que.fotos.concat([i.archivo])
        }
    }

    // --- Ponerla en el aparato --------------------------------------------------------------------------
    HojaCartelera {
        id: poner
        property var t: null
        function abrir(x) { t = x; open() }
        titulo: t ? qsTr("Poner «%1» en su tele").arg(t.nombre) : ""
        aceptar: qsTr("Listo")
        soloLee: true
        component Titulo: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.Bold } }
        component Dice: Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }

        Titulo { text: qsTr("Una tele con navegador") }
        Dice { text: raiz.casa ? qsTr("En la misma red, abrí el navegador de la tele y escribí esta dirección. Cuando aparezca acá arriba, tocá «%1».").arg(poner.t ? poner.t.nombre : "")
                               : qsTr("Esta computadora no está en ninguna red. Conectala a la del local.") }
        Rectangle {
            visible: raiz.casa !== ""
            Layout.fillWidth: true
            implicitHeight: 62; radius: Theme.redondeo(12); color: Theme.panel; border.color: Theme.glassBorder
            TextEdit { anchors.centerIn: parent; readOnly: true; selectByMouse: true; text: raiz.casa + "/pantalla"; color: Theme.text; font { family: Theme.font; pixelSize: 23; weight: Font.Bold } }
        }
        Dice { visible: raiz.casa !== ""; text: qsTr("Si la tele se apaga, al prenderla hay que abrir de nuevo el navegador. Si te deja, poné esa página como la de inicio y vuelve sola.") }
        Dice { visible: raiz.casa !== ""; text: qsTr("En el menú de la tele, apagá el apagado automático, el ahorro de energía y el protector de pantalla: si no, a las pocas horas se apaga sola o se oscurece, aunque esté mostrando precios.") }
        Dice { text: qsTr("Sirve un televisor Samsung de 2019 en adelante o un LG de 2020 en adelante, o cualquier aparato con un Chrome de los últimos años (un Chromecast, un Fire TV, una mini PC). En uno más viejo la página abre pero no muestra nada, y acá figura caída.") }
        Titulo { text: qsTr("Una tele enchufada a esta computadora") }
        Dice { text: raiz.monitores.length === 0 ? qsTr("Conectala con un cable HDMI y prendela: aparece acá.")
                                                 : qsTr("Muestra «La pantalla enchufada» a pantalla completa. Queda puesta: vuelve sola cada vez que se abre el programa.") }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            visible: raiz.monitores.length > 0
            Repeater {
                model: raiz.monitores
                delegate: GlassButton {
                    id: enchufe
                    required property var modelData
                    readonly property bool puesta: !!poner.t && poner.t.monitor === modelData.id
                    height: 38; letra: 14; active: puesta; text: puesta ? qsTr("Sacarla de %1").arg(modelData.nombre) : modelData.nombre
                    onClicked: {
                        if (puesta) Studio.pantallasConectadas.quitar(modelData.id)
                        else if (!Studio.pantallasConectadas.asignar(modelData.id, ["programa"], true)) return
                        raiz.hacer("pantalla", { id: poner.t.id, monitor: puesta ? "" : modelData.id })
                        poner.close()
                        Studio.pantallas.pedirSuperficies()
                    }
                }
            }
        }
        Titulo { text: qsTr("Un Chromecast") }
        Dice { text: raiz.afuera ? (Studio.enlaces && Studio.enlaces.provisorio ? qsTr("La dirección de internet que tenés ahora es provisoria: cuando cambie, hay que ponerla de nuevo. Con una dirección propia queda fija.") : qsTr("Vuelve sola cuando el aparato se prende. Depende de internet.")) : qsTr("Hace falta el acceso desde internet prendido (Avanzado, Configuración). Sin eso, usá el navegador de la tele.") }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            visible: raiz.afuera !== ""
            Repeater {
                model: raiz.p.pantallas
                delegate: GlassButton { required property var modelData; height: 38; letra: 14; text: modelData.nombre; onClicked: { raiz.p.fijar(modelData.id, "url", { url: raiz.afuera + raiz.pagina(poner.t.id) }); poner.close() } }
            }
            GlassButton { height: 38; letra: 14; text: raiz.p.buscando ? qsTr("Buscando…") : qsTr("Buscar"); enabled: !raiz.p.buscando; onClicked: raiz.p.buscar() }
        }
    }
}
