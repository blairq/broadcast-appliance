// El chat juega: una votación o un sorteo por vez. La gente escribe en el chat de donde mira y acá se
// suman todas las plataformas; lo mismo sale en la escena (gráfico «votacion») y en la página web.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var ventana: ApplicationWindow.window
    /// Lo que ya tiene resultado queda guardado. Un sorteo sin ganador, no: habría que pedirle al chat que se anote de nuevo.
    function sacar() {
        const listo = () => ventana.anotar("quitar_juego", { confirmar: true })
        if (!sorteo || salio || !(juego.total > 0)) { listo(); return }
        ventana.confirm({ title: qsTr("¿Sacar el sorteo sin sortear?"), text: qsTr("Se pierde la lista de anotados: %1.").arg(juego.total),
                          accept: qsTr("Sacar igual"), reject: qsTr("Cancelar"), action: listo })
    }
    readonly property var juego: priv.juego || null
    readonly property bool sorteo: !!juego && juego.tipo === "sorteo"
    readonly property bool abierto: !!juego && juego.estado === "abierto"
    readonly property bool armandoSorteo: que.actual === 1
    /// Lo que ve solo quien conduce: los anotados, quién salió y cómo terminó lo de antes.
    readonly property var priv: Studio.oficio && Studio.oficio.vista.privado ? Studio.oficio.vista.privado : ({})
    readonly property var salio: priv.salio || null
    readonly property var resultados: priv.resultados || []
    readonly property var plataformas: ({ youtube: "YouTube", twitch: "Twitch", facebook: "Facebook", room: qsTr("Sala") })
    function resumen(x) {
        if (x.tipo === "sorteo") return x.titulo + ": " + x.ganadores.map(g => g.nombre + " (" + (plataformas[g.fuente] || g.fuente) + ")").join(", ")
        return x.titulo + ": " + x.opciones.filter(o => o.gana).map(o => o.titulo + " " + o.parte + "%").join(", ")
    }
    property int segundos: 0
    /// Con la ventana baja (una notebook, o 1366 × 768 al 125 %) todo más junto, para que entren los botones y algo de la lista.
    readonly property bool bajo: height < 330

    function abrir() {
        const hacer = () => {
            const bien = armandoSorteo ? ventana.anotar("sorteo", { titulo: titulo.text, palabra: palabra.text, segundos: segundos, solo_miembros: soloMiembros.checked, solo_escena: soloEscena.checked, confirmar: true })
                                       : ventana.anotar("votacion", { titulo: titulo.text, opciones: opciones.text, segundos: segundos, solo_escena: soloEscena.checked, cada_entrada: cadaEntrada.checked, confirmar: true })
            if (!bien) return
            titulo.text = ""
            opciones.text = ""
        }
        // Un sorteo sin ganador que se reemplaza pierde a los anotados: se pregunta.
        if (!sorteo || salio || !(juego.total > 0)) { hacer(); return }
        ventana.confirm({ title: qsTr("¿Reemplazar el sorteo sin sortear?"), text: qsTr("Se pierde la lista de anotados: %1.").arg(juego.total),
                          accept: qsTr("Reemplazar"), reject: qsTr("Cancelar"), action: hacer })
    }
    /// Cerrado, pero todavía llega lo que se escribió a tiempo: segundos.
    readonly property int llegan: juego && juego.llegan > 0 ? juego.llegan : 0

    component Campo: TextField {
        Layout.fillWidth: true
        implicitHeight: 42; leftPadding: 12
        background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: parent.activeFocus ? Theme.text : Theme.glassBorder }
        color: Theme.text; placeholderTextColor: Theme.textDim
        font { family: Theme.font; pixelSize: 15 }
        Accessible.name: placeholderText
    }
    // Un texto largo no ensancha la columna: aplastaría lo que está a los costados.
    component Nota: Text {
        Layout.fillWidth: true; Layout.preferredWidth: 10
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
    component Tilde: CheckBox {
        id: tilde
        font { family: Theme.font; pixelSize: 14 }
        indicator: Rectangle {
            y: (parent.height - height) / 2; implicitWidth: 20; implicitHeight: 20
            radius: Theme.redondeo(5); color: tilde.checked ? Theme.accent : Theme.panel
            border { width: tilde.activeFocus ? 2 : 1; color: tilde.activeFocus ? Theme.text : Theme.textDim }
            Text { anchors.centerIn: parent; visible: tilde.checked; text: "✓"; color: Theme.sobre(Theme.accent); font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
        }
        contentItem: Text { leftPadding: tilde.indicator.width + 8; verticalAlignment: Text.AlignVCenter; text: tilde.text; font: tilde.font; color: Theme.text }
    }
    component Elegir: RowLayout {
        id: elegir
        property var nombres: []
        property int actual: 0
        signal elegido(int i)
        spacing: 6
        Repeater {
            model: elegir.nombres
            delegate: GlassButton {
                required property string modelData
                required property int index
                compact: true
                text: modelData
                active: elegir.actual === index
                onClicked: { elegir.actual = index; elegir.elegido(index) }
            }
        }
    }

    // --- Armar ----------------------------------------------------------------------------------
    // Con la ventana baja no entra todo: se corre, en vez de quedar debajo de las escenas.
    ScrollView {
        id: armar
        visible: !raiz.juego
        Layout.fillWidth: true; Layout.fillHeight: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: armar.availableWidth
            height: Math.max(implicitHeight, armar.availableHeight)
            spacing: 10
            Elegir { id: que; nombres: [qsTr("Votación"), qsTr("Sorteo")] }
            Campo { id: titulo; maximumLength: 80; placeholderText: raiz.armandoSorteo ? qsTr("Qué se sortea") : qsTr("Qué se vota: ¿qué jugamos ahora?") }
            Tilde { id: soloMiembros; visible: raiz.armandoSorteo; text: qsTr("Solo suscriptores, miembros y moderadores") }
            Campo { id: palabra; visible: raiz.armandoSorteo; maximumLength: 30; text: qsTr("yo quiero"); placeholderText: qsTr("Qué hay que escribir para participar") }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.maximumHeight: 190; Layout.minimumHeight: 74
                visible: !raiz.armandoSorteo
                TextArea {
                    id: opciones
                    wrapMode: TextEdit.Wrap
                    color: Theme.text; placeholderTextColor: Theme.textDim
                    placeholderText: qsTr("Carreras\nTerror\nLa revancha")
                    font { family: Theme.font; pixelSize: 15 }
                    background: Rectangle { radius: Theme.redondeo(12); color: Theme.panel; border.color: opciones.activeFocus ? Theme.text : Theme.glassBorder }
                    Accessible.name: qsTr("Las opciones, una por línea")
                }
            }
            Elegir {
                readonly property var valores: [0, 60, 120, 300]
                nombres: [qsTr("Sin límite"), qsTr("1 min"), qsTr("2 min"), qsTr("5 min")]
                onElegido: i => raiz.segundos = valores[i]
            }
            Tilde { id: soloEscena; text: qsTr("Que no salga en la página web") }
            Tilde { id: cadaEntrada; visible: !raiz.armandoSorteo
                    text: qsTr("En la sala, contar cada entrada aparte (una tablet que pasa de mano en mano)") }
            GlassButton {
                active: true
                enabled: raiz.armandoSorteo ? palabra.text.trim() !== "" : titulo.text.trim() !== "" && opciones.text.trim().indexOf("\n") > 0
                text: raiz.armandoSorteo ? qsTr("Abrir el sorteo") : qsTr("Abrir la votación")
                onClicked: raiz.abrir()
            }
            Nota {
                text: raiz.armandoSorteo ? qsTr("Se anota quien escriba solo eso en cualquiera de los chats. Vos, la producción y los bots conocidos no entran. Fijate qué pide cada plataforma para hacer sorteos.")
                                         : qsTr("Votan escribiendo solo el número (o «voto 2») o la opción entera, en cualquiera de los chats. Si alguien vota dos veces, vale la última.")
            }
            Nota {
                visible: raiz.ventana.retardo > 0
                text: qsTr("Con %1 segundos de retardo, el cierre espera ese tiempo de más para que todos lleguen a votar.").arg(raiz.ventana.retardo)
            }
            Item { Layout.fillHeight: true }
            // Cómo salió lo de antes: para entregar el premio, o contarlo.
            RowLayout {
                Layout.fillWidth: true
                visible: raiz.resultados.length > 0
                spacing: 8
                Nota { text: raiz.resultados.length > 0 ? qsTr("Lo último: %1").arg(raiz.resumen(raiz.resultados[0])) : ""; maximumLineCount: 2; elide: Text.ElideRight }
                GlassButton { compact: true; text: qsTr("Copiar todo"); onClicked: { Studio.copiar(raiz.resultados.map(raiz.resumen).join("\n")); raiz.ventana.toast(qsTr("Copiado"), "ok") } }
            }
        }
    }

    // --- Lo que está abierto o ya terminó -----------------------------------------------------------
    ColumnLayout {
        visible: !!raiz.juego
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true // si igual no entra, se corta acá y no se dibuja encima de las escenas
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true; Layout.preferredWidth: 10
                wrapMode: Text.WordWrap; maximumLineCount: raiz.bajo ? 1 : 2; elide: Text.ElideRight
                textFormat: Text.PlainText
                text: raiz.juego ? raiz.juego.titulo : ""
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 21; weight: Font.Bold }
            }
            Text {
                id: falta
                property int seg: 0
                property bool esperando: false
                visible: raiz.abierto && raiz.juego.hastaMs > 0
                text: esperando ? qsTr("Llegan los últimos: %1").arg(Theme.mmss(seg)) : Theme.mmss(seg)
                color: Theme.text; font { family: Theme.font; pixelSize: esperando ? 14 : 21; weight: Font.Bold }
                Timer {
                    interval: 250; repeat: true; triggeredOnStart: true
                    running: falta.visible
                    onTriggered: {
                        const enPantalla = raiz.juego.enPantallaMs - Date.now()
                        falta.esperando = enPantalla <= 0
                        falta.seg = Math.max(0, Math.ceil((enPantalla > 0 ? enPantalla : raiz.juego.hastaMs - Date.now()) / 1000))
                    }
                }
            }
        }
        // --- El sorteo: quién salió (antes de mostrarlo) y quiénes están -----------------------
        RowLayout {
            Layout.fillWidth: true
            visible: raiz.sorteo
            spacing: 10
            Text {
                Layout.fillWidth: true; Layout.preferredWidth: 10
                elide: Text.ElideRight; textFormat: Text.PlainText
                text: !raiz.sorteo ? "" : raiz.salio ? raiz.salio.nombre : raiz.juego.palabra
                color: Theme.text; font { family: Theme.letraTitulo; pixelSize: raiz.bajo ? 22 : 30; weight: Font.Bold }
            }
            Text {
                visible: !!raiz.salio
                text: raiz.salio ? raiz.plataformas[raiz.salio.fuente] || raiz.salio.fuente : ""
                color: Theme.textDim; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            }
        }
        // Arriba, porque con la ventana baja lo de abajo queda fuera; en renglones, porque en inglés o con
        // la ventana angosta una fila ensancha la columna y empuja el chat de la derecha fuera de la ventana.
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton {
                compact: raiz.bajo
                visible: !!raiz.salio && !raiz.priv.mostrado
                active: true
                text: qsTr("Mostrar en pantalla")
                onClicked: raiz.ventana.anotar("mostrar_ganador", {})
            }
            // Con la lista abierta, primero se cierra y se espera a los que se anotaron a tiempo.
            GlassButton {
                compact: raiz.bajo
                visible: raiz.sorteo
                active: !raiz.salio
                enabled: raiz.priv.quedan > 0 && raiz.llegan === 0
                text: raiz.abierto ? qsTr("Cerrar para sortear") : raiz.llegan > 0 ? qsTr("Llegan los últimos…") : raiz.salio ? qsTr("Sortear otra vez") : qsTr("Sortear")
                onClicked: raiz.ventana.anotar(raiz.abierto ? "cerrar_juego" : "sortear", {})
            }
            GlassButton {
                compact: raiz.bajo
                visible: raiz.abierto
                active: !raiz.sorteo
                text: raiz.sorteo ? qsTr("Cerrar la lista") : qsTr("Cerrar la votación")
                onClicked: raiz.ventana.anotar("cerrar_juego", {})
            }
            GlassButton { compact: raiz.bajo; text: qsTr("Terminar y sacar"); active: !raiz.abierto && !raiz.sorteo; onClicked: raiz.sacar() }
        }
        Nota {
            text: !raiz.juego ? ""
                : raiz.salio && raiz.priv.mostrado ? qsTr("Está en pantalla. Ganó entre %1. Si no contesta, sorteá otra vez: no vuelve a salir.").arg(raiz.juego.total)
                : raiz.salio ? qsTr("Todavía no lo ve nadie. Leé el nombre y mostralo.")
                : raiz.llegan > 0 ? qsTr("Cerrado. Esperando los últimos que escribieron a tiempo: %1 s.").arg(raiz.llegan)
                : raiz.sorteo ? (raiz.abierto ? qsTr("Anotados: %1. Se anotan escribiendo eso en el chat.").arg(raiz.juego.total) : qsTr("Anotados: %1. Ya no entra nadie más.").arg(raiz.juego.total))
                : raiz.abierto ? qsTr("Votaron %1. Se vota escribiendo solo el número o la opción.").arg(raiz.juego.total)
                : raiz.juego.empate ? qsTr("Empate. Votaron %1.").arg(raiz.juego.total) : qsTr("Cerrada. Votaron %1.").arg(raiz.juego.total)
        }
        Nota { visible: raiz.sorteo && raiz.priv.anotadosFuera > 0; text: qsTr("Se ven los últimos que se anotaron; hay %1 más.").arg(raiz.priv.anotadosFuera || 0) }
        Nota {
            visible: (raiz.priv.relojS || 0) !== 0
            text: qsTr("El reloj de esta computadora está corrido %1 segundos con el de la plataforma. Los votos se cuentan igual; conviene ponerlo en hora.").arg(Math.abs(raiz.priv.relojS || 0))
        }
        Nota { visible: text !== ""; text: raiz.juego && !raiz.sorteo && raiz.juego.aproximado
                   ? qsTr("Conteo aproximado: Facebook no dice quién es cada uno, así que se cuenta por nombre. Dos con el mismo nombre son un voto, y alguien puede votar con dos cuentas.") : "" }
        Nota { visible: text !== ""; text: Studio.oficio && Studio.oficio.aviso ? qsTr("En esta escena no se ve: pasá a una que tenga el gráfico de la votación, como «Juego» o «Charla».") : "" }
        // Las barras se achican hasta un alto que se lee; si igual no entran, se corren. Los botones van
        // arriba: con la ventana baja, lo que no entra se pierde por abajo.
        Flickable {
            id: barras
            readonly property int cuantas: raiz.juego && raiz.juego.opciones ? raiz.juego.opciones.length : 0
            readonly property real paso: Math.max(34, Math.min(50, height / Math.max(1, cuantas)))
            visible: !raiz.sorteo
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 34
            clip: true
            contentWidth: width; contentHeight: cuantas * paso
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { id: corre; policy: ScrollBar.AsNeeded }
            Repeater {
                // La cantidad, no la lista: las barras se mueven en vez de armarse de nuevo.
                model: barras.cuantas
                delegate: Rectangle {
                    id: opcion
                    required property int index
                    readonly property var o: raiz.juego && raiz.juego.opciones ? raiz.juego.opciones[index] || ({}) : ({})
                    readonly property bool gano: !raiz.abierto && o.gana === true
                    y: index * barras.paso
                    width: barras.width - (corre.size < 1 ? 14 : 0)
                    height: barras.paso - Math.min(8, barras.paso * 0.16)
                    radius: Theme.redondeo(10)
                    color: Theme.panel
                    border { width: gano ? 2 : 1; color: gano ? Theme.text : Theme.glassBorder }
                    Accessible.role: Accessible.StaticText
                    Accessible.name: qsTr("%1: %2 votos").arg(o.titulo || "").arg(o.votos || 0)
                    Rectangle {
                        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 2 }
                        width: (parent.width - 4) * (opcion.o.parte || 0) / 100
                        radius: Math.min(width / 2, Theme.redondeo(8))
                        color: Theme.accent
                        opacity: 0.35
                        Behavior on width { NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }
                    }
                    RowLayout {
                        anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                        spacing: 10
                        Text { text: opcion.index + 1; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                            text: opcion.o.titulo || ""
                            color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: opcion.gano ? Font.Bold : Font.DemiBold }
                        }
                        Text { text: opcion.o.votos || 0; color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                        Text { Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight; text: (opcion.o.parte || 0) + "%"; color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                    }
                }
            }
        }
        ListView {
            id: gente
            visible: raiz.sorteo
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 34
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            model: raiz.sorteo ? raiz.priv.anotados || [] : []
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: RowLayout {
                id: anotado
                required property var modelData
                width: ListView.view.width - 12
                height: 32
                spacing: 8
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: anotado.modelData.nombre
                    color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: raiz.salio && raiz.salio.id === anotado.modelData.id ? Font.Bold : Font.Normal }
                }
                Text {
                    text: (anotado.modelData.rol === "member" ? qsTr("banca el canal") + " · " : "") + (raiz.plataformas[anotado.modelData.fuente] || anotado.modelData.fuente)
                    color: Theme.textDim; font { family: Theme.font; pixelSize: 12 }
                }
                GlassButton { compact: true; text: "✕"; Accessible.name: qsTr("Sacar a %1 del sorteo").arg(anotado.modelData.nombre)
                              onClicked: raiz.ventana.anotar("sacar_anotado", { id: anotado.modelData.id }) }
            }
        }
    }
}
