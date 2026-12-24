// El vivo de esta celebración: el de todas las semanas, que se arma con dos toques o solo, y el de
// una fecha única con enlace privado (un casamiento, una despedida). La cuenta la hace VivoSemanal.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQml.Models
import BA

Flickable {
    id: pv
    contentHeight: hoja.implicitHeight + 28
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    readonly property bool semanal: vivo.tipo === "semana"
    readonly property var proxima: { vivo.diaSemana; vivo.hora; vivo.minuto; vivo.fecha; vivo.tipo; return vivo.proxima() }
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

    function cambiarTipo(t) {
        vivo.guardar()
        Studio.uiGuardar("vivo.tipo", t)
        vivo.leer()
        vivo.guardar()
        vivo.error = ""
        ponerCampos()
    }
    function ponerCampos() {
        nombre.text = vivo.nombre
        descripcion.text = vivo.descripcion
        const f = pv.semanal ? null : vivo.proxima()
        const d = f || new Date()
        dia.currentIndex = d.getDate() - 1; mes.currentIndex = d.getMonth()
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
        Component.onCompleted: pv.ponerCampos()
        // La ventana pregunta antes de salir en público según de qué celebración se trata.
        onGuardado: { const w = ApplicationWindow.window; if (w && w.cambioElVivo) w.cambioElVivo() }
    }

    component Rotulo: Text { Layout.fillWidth: true; color: Theme.textDim; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 13 } }
    component Aviso: Text { Layout.fillWidth: true; color: Theme.warn; wrapMode: Text.WordWrap; font { family: Theme.font; pixelSize: 14 } }

    ColumnLayout {
        id: hoja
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
            placeholderText: pv.semanal ? qsTr("Celebración del domingo") : qsTr("Casamiento de Ana y Luis")
            onTextEdited: vivo.nombre = text
            onEditingFinished: vivo.guardar()
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 4; columnSpacing: 8; rowSpacing: 4
            Rotulo { Layout.columnSpan: 2; text: qsTr("Día") }
            Rotulo { Layout.columnSpan: 2; text: qsTr("Hora en que empieza") }
            ComboBox {
                visible: pv.semanal
                Layout.columnSpan: 2; Layout.fillWidth: true
                Accessible.name: qsTr("Día de la semana")
                model: [0, 1, 2, 3, 4, 5, 6].map(i => Qt.locale().standaloneDayName(i, Locale.LongFormat))
                currentIndex: vivo.diaSemana
                onActivated: { vivo.diaSemana = currentIndex; vivo.guardar() }
            }
            ComboBox {
                id: dia
                visible: !pv.semanal
                Layout.preferredWidth: 70
                Accessible.name: qsTr("Día del mes")
                model: Array.from({ length: 31 }, (_, i) => i + 1)
                onActivated: { pv.ponerFecha(); vivo.guardar() }
            }
            ComboBox {
                id: mes
                visible: !pv.semanal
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
                    text: pv.alDia ? qsTr("El vivo está listo") : qsTr("Falta armar el vivo")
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
                        visible: !pv.alDia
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
                Rotulo { text: qsTr("Al abrir el programa, si falta el de la próxima fecha, lo crea en tu canal. Salir en vivo lo sigue decidiendo una persona.") }
            }
        }
    }
}
