// El vivo de esta celebración: el de todas las semanas, que se arma con dos toques o solo, y el de
// una fecha única con enlace privado (un casamiento, una despedida). La cuenta la hace VivoSemanal.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQml.Models
import BA

Flickable {
    id: pv
    contentHeight: (vivo.elegido ? hoja.implicitHeight : 240) + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property bool semanal: vivo.tipo === "semana"
    readonly property var proxima: { vivo.horarios; vivo.hora; vivo.minuto; vivo.fecha; vivo.tipo; vivo.idVivo; if (vivo.vivos) vivo.vivos.porSalida; return vivo.proxima() }
    readonly property bool alDia: { proxima; vivo.cuando; vivo.idVivo; if (vivo.vivos) vivo.vivos.porSalida; return vivo.alDia() }
    readonly property var cuentas: vivo.vivos ? vivo.vivos.cuentasPor[vivo.plataforma] : null
    /// {cuenta: conectada}, al día con las filas del modelo.
    property var conectadas: ({})
    readonly property bool conectada: conectadas[vivo.cuenta] === true
    onCuentasChanged: conectadas = ({})
    Instantiator {
        model: pv.cuentas
        delegate: QtObject {
            required property string cuenta
            required property bool conectada
            function anotar() { pv.conectadas = Object.assign({}, pv.conectadas, { [cuenta]: conectada }) }
            onConectadaChanged: anotar()
            Component.onCompleted: anotar()
        }
    }

    /// La de hoy ya se transmitió y se cerró.
    readonly property bool yaFue: { vivo.idVivo; if (vivo.vivos) vivo.vivos.porSalida; return vivo.yaFue() }

    /// Lo que había al abrir el panel. Lo que se escribe creyendo que era de la otra clase pasa a ella y
    /// no queda en esta: el nombre de un casamiento no puede ser el de todas las semanas.
    property var antes: ({ nombre: "", descripcion: "" })
    function recordar() { antes = { nombre: vivo.nombre, descripcion: vivo.descripcion } }
    function cambiarTipo(t) {
        const escrito = { nombre: nombre.text, descripcion: descripcion.text }, eran = antes
        if (vivo.elegido) {
            vivo.nombre = eran.nombre; vivo.descripcion = eran.descripcion
            vivo.guardar()
        }
        Studio.uiGuardar("vivo.tipo", t)
        vivo.leer()
        if (escrito.nombre !== eran.nombre) vivo.nombre = escrito.nombre
        if (escrito.descripcion !== eran.descripcion) vivo.descripcion = escrito.descripcion
        vivo.error = ""
        ponerCampos()
        vivo.guardar()
        recordar()
    }
    onVisibleChanged: if (visible) { vivo.leer(); ponerCampos(); recordar() }
    function ponerCampos() {
        nombre.text = vivo.nombre
        descripcion.text = vivo.descripcion
        const f = pv.semanal ? null : vivo.proxima()
        const d = f || new Date()
        dia.currentIndex = d.getDate() - 1; mes.currentIndex = d.getMonth()
        // La fecha que se ve es la que vale, también si nadie la tocó.
        if (!pv.semanal && vivo.fecha === "") ponerFecha()
    }
    function ponerHorario(i, cambios) {
        vivo.horarios = vivo.horarios.map((h, k) => k === i ? Object.assign({}, h, cambios) : h)
        vivo.guardar()
    }
    /// El día elegido, este año o el que viene.
    function ponerFecha() {
        const hoy = new Date()
        let a = hoy.getFullYear()
        const d = dia.currentIndex + 1, m = mes.currentIndex
        if (new Date(a, m, d, 23, 59) < hoy) ++a
        const f = new Date(a, m, d)
        if (f.getMonth() !== m) { vivo.fecha = ""; return } // un 31 que no existe
        vivo.fecha = a + "-" + String(m + 1).padStart(2, "0") + "-" + String(d).padStart(2, "0")
    }

    VivoSemanal {
        id: vivo
        Component.onCompleted: { pv.ponerCampos(); pv.recordar() }
        // La ventana pregunta antes de salir en público según de qué celebración se trata.
        onGuardado: { const w = ApplicationWindow.window; if (w && w.cambioElVivo) w.cambioElVivo() }
    }

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 13 } }
    component Aviso: Text { Layout.fillWidth: true; color: Theme.warn; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 14 } }

    FileDialog {
        id: elegirImagen
        title: qsTr("La imagen del video")
        nameFilters: [qsTr("Imágenes") + " (*.png *.jpg *.jpeg)"]
        onAccepted: { vivo.imagen = rutas.ruta(selectedFile); vivo.guardar() }
    }
    Rutas { id: rutas }

    // Primero se dice de cuál se trata: hasta entonces no se guarda nada.
    ColumnLayout {
        visible: !vivo.elegido
        x: 14; y: 14
        width: pv.width - 28
        spacing: 12
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("¿Qué celebración es esta?")
            color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
        }
        Repeater {
            model: [["semana", qsTr("La de todas las semanas"), qsTr("El vivo se arma con la fecha que toca, en el canal de siempre.")],
                    ["fecha", qsTr("Una fecha única"), qsTr("Un casamiento, una despedida o un bautismo. Entra solo quien recibe el enlace, también en la página.")]]
            ColumnLayout {
                id: clase
                required property var modelData
                Layout.fillWidth: true; spacing: 4
                GlassButton { implicitHeight: 46; letra: 15; text: clase.modelData[1]; onClicked: pv.cambiarTipo(clase.modelData[0]) }
                Rotulo { text: clase.modelData[2] }
            }
        }
    }

    ColumnLayout {
        id: hoja
        visible: vivo.elegido
        x: 14; y: 14
        width: pv.width - 28
        spacing: 10

        Flow {
            Layout.fillWidth: true; spacing: 8
            GlassButton { text: qsTr("La de todas las semanas"); active: pv.semanal; onClicked: if (!pv.semanal) pv.cambiarTipo("semana") }
            GlassButton { text: qsTr("Una fecha única"); active: !pv.semanal; onClicked: if (pv.semanal) pv.cambiarTipo("fecha") }
        }
        Rotulo {
            text: pv.semanal ? qsTr("El día y la hora se cargan una sola vez. Cada semana el vivo se arma con la fecha que toca.")
                             : qsTr("Para un casamiento, una despedida o un bautismo. Entra solo quien recibe el enlace.")
        }

        Rotulo { text: qsTr("Nombre") }
        TextField {
            id: nombre
            Layout.fillWidth: true
            font { family: Theme.font; pixelSize: 15 }
            Accessible.name: qsTr("Nombre")
            placeholderText: pv.semanal ? qsTr("Celebración de la semana") : qsTr("Casamiento de Ana y Luis")
            onTextEdited: vivo.nombre = text
            onEditingFinished: vivo.guardar()
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 4; columnSpacing: 8; rowSpacing: 4
            visible: !pv.semanal
            Rotulo { Layout.columnSpan: 2; text: qsTr("Día") }
            Rotulo { Layout.columnSpan: 2; text: qsTr("Hora en que empieza") }
            ComboBox {
                id: dia
                Layout.preferredWidth: 70
                Accessible.name: qsTr("Día del mes")
                model: Array.from({ length: 31 }, (_, i) => i + 1)
                onActivated: { pv.ponerFecha(); vivo.guardar() }
            }
            ComboBox {
                id: mes
                Layout.fillWidth: true
                Accessible.name: qsTr("Mes")
                model: Array.from({ length: 12 }, (_, i) => Qt.locale().standaloneMonthName(i, Locale.LongFormat))
                onActivated: { pv.ponerFecha(); vivo.guardar() }
            }
            ComboBox {
                Layout.preferredWidth: 80
                Accessible.name: qsTr("Hora")
                model: Array.from({ length: 24 }, (_, i) => String(i).padStart(2, "0"))
                currentIndex: vivo.hora
                onActivated: { vivo.hora = currentIndex; vivo.guardar() }
            }
            ComboBox {
                Layout.preferredWidth: 80
                Accessible.name: qsTr("Minutos")
                model: Array.from({ length: 12 }, (_, i) => String(i * 5).padStart(2, "0"))
                currentIndex: Math.round(vivo.minuto / 5) % 12
                onActivated: { vivo.minuto = currentIndex * 5; vivo.guardar() }
            }
        }
        Rotulo { visible: pv.semanal; text: qsTr("Los horarios de siempre") }
        Repeater {
            model: pv.semanal ? vivo.horarios.length : 0
            delegate: RowLayout {
                id: horario
                required property int index
                readonly property var h: vivo.horarios[index] || ({ dia: 0, hora: 10, minuto: 0 })
                Layout.fillWidth: true; spacing: 8
                ComboBox {
                    Layout.fillWidth: true
                    Accessible.name: qsTr("Día de la semana")
                    model: [0, 1, 2, 3, 4, 5, 6].map(i => Qt.locale().standaloneDayName(i, Locale.LongFormat))
                    currentIndex: horario.h.dia
                    onActivated: pv.ponerHorario(horario.index, { dia: currentIndex })
                }
                ComboBox {
                    Layout.preferredWidth: 80
                    Accessible.name: qsTr("Hora")
                    model: Array.from({ length: 24 }, (_, i) => String(i).padStart(2, "0"))
                    currentIndex: horario.h.hora
                    onActivated: pv.ponerHorario(horario.index, { hora: currentIndex })
                }
                ComboBox {
                    Layout.preferredWidth: 80
                    Accessible.name: qsTr("Minutos")
                    model: Array.from({ length: 12 }, (_, i) => String(i * 5).padStart(2, "0"))
                    currentIndex: Math.round(horario.h.minuto / 5) % 12
                    onActivated: pv.ponerHorario(horario.index, { minuto: currentIndex * 5 })
                }
                GlassButton { compact: true; visible: vivo.horarios.length > 1; text: "✕"; Accessible.name: qsTr("Sacar este horario")
                              onClicked: { vivo.horarios = vivo.horarios.filter((_, k) => k !== horario.index); vivo.guardar() } }
            }
        }
        GlassButton {
            visible: pv.semanal && vivo.horarios.length < 14
            text: qsTr("Sumar otro horario")
            onClicked: { const u = vivo.horarios[vivo.horarios.length - 1]; vivo.horarios = vivo.horarios.concat([{ dia: (u.dia + 1) % 7, hora: u.hora, minuto: u.minuto }]); vivo.guardar() }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2; columnSpacing: 8; rowSpacing: 4
            Rotulo { text: qsTr("Dónde") }
            Rotulo { text: qsTr("Quién puede verlo") }
            ComboBox {
                Layout.fillWidth: true; Layout.preferredWidth: 1
                Accessible.name: qsTr("Dónde")
                model: ["YouTube", "Facebook"]
                currentIndex: vivo.plataforma === "facebook" ? 1 : 0
                onActivated: { vivo.plataforma = currentIndex === 1 ? "facebook" : "youtube"; vivo.cuenta = "principal"; vivo.guardar() }
            }
            ComboBox {
                Layout.fillWidth: true; Layout.preferredWidth: 1
                Accessible.name: qsTr("Quién puede verlo")
                model: [qsTr("Solo con el enlace"), qsTr("Cualquiera")]
                currentIndex: vivo.privacidad === "public" ? 1 : 0
                onActivated: { vivo.privacidad = currentIndex === 1 ? "public" : "unlisted"; vivo.guardar() }
            }
        }
        ComboBox {
            visible: !!pv.cuentas && pv.cuentas.count > 1
            Layout.fillWidth: true
            Accessible.name: qsTr("Cuenta")
            model: pv.cuentas; textRole: "nombre"; valueRole: "cuenta"
            onActivated: { vivo.cuenta = currentValue; vivo.guardar() }
        }
        Rotulo { text: qsTr("Texto debajo del video (se puede dejar vacío)") }
        TextField {
            id: descripcion
            Layout.fillWidth: true
            font { family: Theme.font; pixelSize: 15 }
            Accessible.name: qsTr("Texto debajo del video")
            placeholderText: qsTr("Horarios, dirección, cómo comunicarse")
            onTextEdited: vivo.descripcion = text
            onEditingFinished: vivo.guardar()
        }
        RowLayout {
            visible: vivo.plataforma === "youtube"
            Layout.fillWidth: true; spacing: 10
            Image {
                visible: vivo.imagen !== "" && status === Image.Ready
                Layout.preferredWidth: 96; Layout.preferredHeight: 54
                source: vivo.imagen !== "" ? rutas.url(vivo.imagen) : ""
                sourceSize.width: 192; fillMode: Image.PreserveAspectCrop
                Accessible.name: qsTr("La imagen del video")
            }
            Rotulo { text: vivo.imagen === "" ? qsTr("Sin una imagen elegida, YouTube pone un cuadro cualquiera del video.") : qsTr("La imagen que se ve antes de abrir el video.") }
            GlassButton { text: vivo.imagen === "" ? qsTr("Elegir una imagen") : qsTr("Cambiarla"); onClicked: elegirImagen.open() }
            GlassButton { visible: vivo.imagen !== ""; text: qsTr("Quitarla"); onClicked: { vivo.imagen = ""; vivo.guardar() } }
        }
        Aviso {
            visible: vivo.facebookCerrado
            text: qsTr("Facebook no tiene vivos con enlace privado: o lo ve cualquiera o no lo ve nadie. Para que entre solo la familia, usá YouTube.")
        }
        Aviso {
            visible: !pv.semanal && vivo.privacidad === "public"
            text: qsTr("Cualquiera va a poder ver esta ceremonia. Preguntale antes a la familia.")
        }
        Rotulo {
            visible: vivo.plataforma === "facebook" && !vivo.facebookCerrado
            text: qsTr("Facebook no deja el vivo programado con la fecha: armalo el mismo día.")
        }

        // Chicos, o alguien que pidió no salir. El renglón prende y dice cómo va; abierto, muestra cómo queda.
        Loader {
            id: caras
            property bool abierto: false
            Layout.fillWidth: true; Layout.topMargin: 6
            Layout.preferredHeight: abierto ? 600 : item ? item.implicitHeight : 0
            Component.onCompleted: setSource("../interfaces/trabajo/Rostros.qml", { compacto: true })
            onAbiertoChanged: if (item) item.compacto = !abierto
        }
        GlassButton { text: caras.abierto ? qsTr("Listo") : qsTr("Ver cómo queda y elegir cámaras"); onClicked: caras.abierto = !caras.abierto }

        RowLayout {
            visible: !pv.conectada
            Layout.fillWidth: true; spacing: 10
            Aviso { text: qsTr("Todavía no conectaste la cuenta donde se va a ver.") }
            GlassButton { text: qsTr("Conectar"); active: true; onClicked: vivo.vivos.conectarCuenta(vivo.plataforma, vivo.cuenta) }
        }

        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 6
            implicitHeight: estado.implicitHeight + 28; radius: Theme.redondeo(14)
            color: Theme.velo(0.06)
            border { width: pv.alDia ? 2 : 0; color: Theme.ok }
            ColumnLayout {
                id: estado
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
                spacing: 6
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: pv.alDia ? qsTr("El vivo está listo") : pv.yaFue ? pv.semanal ? qsTr("El último ya se hizo. Falta armar el próximo") : qsTr("El vivo ya se hizo") : qsTr("Falta armar el vivo")
                    color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: pv.proxima ? vivo.fechaEscrita(pv.proxima) + ", " + vivo.horaEscrita(pv.proxima) : qsTr("Elegí el día.")
                    color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                }
                Text {
                    visible: pv.alDia && vivo.url !== ""
                    Layout.fillWidth: true; elide: Text.ElideMiddle
                    text: vivo.url; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
                }
                Flow {
                    Layout.fillWidth: true; Layout.topMargin: 4; spacing: 8
                    GlassButton {
                        visible: !pv.alDia && (pv.semanal || !pv.yaFue)
                        active: true; enabled: vivo.paso === "" && pv.conectada && !vivo.facebookCerrado
                        text: vivo.paso !== "" ? qsTr("Armando…") : qsTr("Armar el vivo")
                        onClicked: vivo.armar()
                    }
                    GlassButton {
                        id: copiar
                        property bool copiado: false
                        visible: pv.alDia && vivo.url !== ""
                        active: true
                        text: copiado ? qsTr("Copiado") : qsTr("Copiar el enlace")
                        onClicked: { Studio.copiar(vivo.url); copiado = true; vuelve.restart() }
                        Timer { id: vuelve; interval: 2000; onTriggered: copiar.copiado = false }
                    }
                }
                Rotulo {
                    visible: pv.alDia
                    text: pv.semanal ? qsTr("Todavía no se ve nada. Empieza cuando tocás «Salir en vivo».")
                                     : qsTr("Mandale el enlace a la familia. Quien lo tenga puede reenviarlo.")
                }
            }
        }
        Text { visible: vivo.error !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: vivo.error; color: Theme.live; font { family: Theme.font; pixelSize: 14 } }

        RowLayout {
            visible: pv.semanal
            Layout.fillWidth: true; Layout.topMargin: 6; spacing: 12
            Toggle { checked: vivo.automatico; onToggled: (si) => { vivo.automatico = si; vivo.guardar() } }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 0
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Armarlo solo cada semana"); color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                Rotulo { text: vivo.plataforma === "facebook" ? qsTr("Lo crea el mismo día de la celebración, al abrir el programa. Salir en vivo lo sigue decidiendo una persona.")
                                                              : qsTr("Al abrir el programa, si falta el de la próxima fecha, lo crea en tu canal. Salir en vivo lo sigue decidiendo una persona.") }
            }
        }
    }
}
