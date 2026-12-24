// La entrega: a quién se nombra ahora, quién sigue y cómo se dice. Lo que se toca acá cambia a la vez el
// nombre en pantalla, lo que lee el locutor y la página de las familias (Studio.oficio, tipo «nombres»).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Bloque {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property var actual: v.actual || null
    readonly property var sigue: v.siguiente || null
    readonly property var ausentes: {
        const l = []
        for (const g of v.grupos || []) for (const p of g.personas) if (p.estado === "ausente" && p.seLlama) l.push(p)
        return l
    }
    readonly property var autoridades: {
        const l = []
        for (const g of v.grupos || []) for (const p of g.personas) if (!p.seLlama) l.push(p)
        return l
    }
    readonly property var ventana: ApplicationWindow.window
    readonly property var opciones: v.opciones || ({})
    readonly property MomentoSolemne solemne: MomentoSolemne { }
    readonly property bool grabando: Studio.aire.recording === true
    /// Dónde se ve a quien no tiene permiso, si esa escena existe.
    readonly property string lejos: opciones.escenaSinImagen && Array.from(Studio.escenas.nombres || []).includes(opciones.escenaSinImagen) ? opciones.escenaSinImagen : ""
    readonly property bool seVeDeLejos: lejos !== "" && Studio.currentScene === lejos
    /// Pasa alguien sin permiso (o todavía no bajó, aunque ya se haya sacado su nombre) y lo que se ve no es el plano general.
    readonly property bool peligro: ((!!actual && actual.cuidar === true) || v.esperando === true) && !seVeDeLejos
    readonly property bool transmitiendo: Studio.aire.transmitiendo === true
    /// En el ensayo se nombró a gente con la grabación andando: puede que fuera de verdad.
    readonly property int grabadosEnEnsayo: { let n = 0; if (v.ensayo === true) for (const g of v.grupos || []) for (const p of g.personas) if (p.seLlama && p.estado === "llamado" && p.grabaSeg >= 0) ++n; return n }
    readonly property var avisadosDeLaFila: ausentes.filter(p => p.pie === "no_vino")
    readonly property string escenaMural: { const f = Array.from(Studio.rotulador.fuentes || []).find(x => x.grafico === "mural-egresados"); return f ? f.escena || "" : "" }
    property string escenaAntes: ""
    /// Lo de lejos puesto a mano queda aunque se nombre a otros, hasta «Volver a …».
    function ponerLejos() { escenaAntes = Studio.currentScene; hacer("lejos", { si: true, sinDeshacer: true }); Studio.escenas.takeScene(lejos) }
    function volver() { hacer("lejos", { si: false, sinDeshacer: true }); if (escenaAntes !== "") Studio.escenas.takeScene(escenaAntes) }
    readonly property int telefonos: fila.corriendo ? fila.valores.mirando || 0 : 0
    PluginPropio { id: fila; plugin: "fila-egresados" }
    property string error: ""
    function hacer(accion, datos) { error = Studio.oficio.hacer(accion, datos || {}) }
    dato: v.total > 0 ? qsTr("%1 de %2").arg(v.van || 0).arg(v.total) : ""

    Vacio {
        visible: !(raiz.v.total > 0)
        texto: qsTr("Todavía no hay nombres. Pegá la lista en «Preparar», paso «Nombres».")
    }
    Item { visible: !hoja.visible; Layout.fillHeight: true }

    // Alguien, con su nombre, cómo se dice y lo que hay que saber antes de que suba.
    component Alguien: Rectangle {
        id: alguien
        property var p: null
        property string arriba: ""
        property bool grande: false
        readonly property color letra: grande ? Theme.sobre(color) : Theme.text
        Layout.fillWidth: true
        implicitHeight: dentro.implicitHeight + 28
        radius: Theme.redondeo(18)
        color: grande ? Theme.destacado : Theme.panel
        ColumnLayout {
            id: dentro
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
            spacing: 3
            Text { Layout.fillWidth: true; elide: Text.ElideRight; text: alguien.arriba
                   color: alguien.letra; opacity: alguien.grande ? 1 : 0.85; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: alguien.p ? alguien.p.nombre : ""
                color: alguien.letra; font { family: Theme.letraTitulo; pixelSize: alguien.grande ? 27 : 21; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                visible: text !== ""
                text: alguien.p && alguien.p.pronunciacion ? qsTr("Se dice «%1»").arg(alguien.p.pronunciacion) : ""
                color: alguien.letra; font { family: Theme.font; pixelSize: 17; weight: Font.Bold }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                visible: text !== ""
                text: alguien.p ? [alguien.p.grupo, alguien.p.mencion, alguien.p.nota].filter(x => x).join(" · ") : ""
                color: alguien.letra; opacity: alguien.grande ? 1 : 0.85; font { family: Theme.font; pixelSize: 14 }
            }
            Text { visible: alguien.grande && !!raiz.ventana.caras && raiz.ventana.caras.tapando; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("En la transmisión, las caras van tapadas")
                   color: alguien.letra; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            // Lo marcó con su teléfono quien ordena la fila (FilaTelefono.qml).
            Text { visible: !alguien.grande && !!alguien.p && alguien.p.pie === "esta"; Layout.fillWidth: true; text: qsTr("✓ Está en su lugar")
                   color: alguien.letra; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
            Rectangle {
                visible: !!alguien.p && alguien.p.cuidar === true && !(alguien.grande && raiz.peligro)
                Layout.fillWidth: true; Layout.topMargin: 5
                implicitHeight: permiso.implicitHeight + 14; radius: Theme.redondeo(10)
                color: alguien.letra // al revés de su tarjeta: se ve en todos los temas
                Text {
                    id: permiso
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                    wrapMode: Text.WordWrap
                    text: raiz.lejos === "" ? qsTr("Sin permiso de imagen: no lo muestres de cerca")
                          : alguien.grande ? qsTr("Sin permiso de imagen: se ve «%1»").arg(raiz.lejos) : qsTr("Sin permiso de imagen: va a salir «%1»").arg(raiz.lejos)
                    color: alguien.color; font { family: Theme.font; pixelSize: 14; weight: Font.Bold }
                }
            }
        }
    }

    Flickable {
        id: hoja
        visible: raiz.v.total > 0
        Layout.fillWidth: true; Layout.fillHeight: true
        implicitHeight: 200
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: todo.implicitHeight
        /// En una pantalla chica, quien sigue no queda debajo de los botones: la hoja baja hasta verlo entero.
        /// Si hay un aviso rojo, manda el aviso, que está arriba.
        function verSigue() { Qt.callLater(() => {
            if (!tarjetaSigue.visible || raiz.peligro || (raiz.v.ensayo === true && (raiz.grabando || raiz.transmitiendo))) return
            const fin = tarjetaSigue.y + tarjetaSigue.height
            if (fin > contentY + height) contentY = Math.max(0, Math.min(tarjetaSigue.y, fin - height))
        }) }
        onHeightChanged: verSigue()
        Connections { target: raiz; function onSigueChanged() { hoja.verSigue() } }
        ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: todo
            width: hoja.width
            spacing: 10
            // Lo que no puede esperar: se ve antes que nada.
            Rectangle {
                visible: raiz.peligro
                Layout.fillWidth: true
                implicitHeight: urgente.implicitHeight + 24; radius: Theme.redondeo(16); color: Theme.live
                Accessible.role: Accessible.AlertMessage
                Accessible.name: porQue.text
                ColumnLayout {
                    id: urgente
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    Text {
                        id: porQue
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                        text: raiz.v.esperando && !(raiz.actual && raiz.actual.cuidar) ? qsTr("Quien pasó recién no tiene permiso de imagen y todavía puede estar en la tarima. Se ve «%1».").arg(Studio.currentScene)
                              : qsTr("%1 no tiene permiso de imagen y se ve «%2».").arg(raiz.actual ? raiz.actual.nombre : "").arg(Studio.currentScene)
                        color: Theme.sobre(Theme.live); font { family: Theme.font; pixelSize: 15; weight: Font.Bold }
                    }
                    GlassButton { visible: raiz.lejos !== ""; Layout.fillWidth: true; implicitHeight: 44; letra: 15; active: true; activeColor: Theme.sobre(Theme.live)
                                  text: qsTr("Poner «%1»").arg(raiz.lejos); onClicked: raiz.ponerLejos() }
                    Text { visible: raiz.lejos === ""; Layout.fillWidth: true; wrapMode: Text.WordWrap
                           text: qsTr("Poné vos una escena de lejos. Para que salga sola, elegila en «Nombres», «Opciones».")
                           color: Theme.sobre(Theme.live); font { family: Theme.font; pixelSize: 14 } }
                }
            }
            // Ensayando con la grabación o la transmisión andando: lo que se hace no queda anotado.
            Rectangle {
                visible: raiz.v.ensayo === true && (raiz.grabando || raiz.transmitiendo)
                Layout.fillWidth: true
                implicitHeight: deVerdad.implicitHeight + 24; radius: Theme.redondeo(16); color: Theme.live
                Accessible.role: Accessible.AlertMessage
                Accessible.name: ensayando.text
                ColumnLayout {
                    id: deVerdad
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    Text { id: ensayando; Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                           text: raiz.transmitiendo ? qsTr("Está prendido «Ensayo» y se está transmitiendo: lo que nombres no queda anotado, ni en la página ni para los videos.")
                                                    : qsTr("Está prendido «Ensayo» y se está grabando: lo que nombres no queda anotado, ni en la página ni para los videos.")
                           color: Theme.sobre(Theme.live); font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                    GlassButton { Layout.fillWidth: true; implicitHeight: 44; letra: 15; active: true; activeColor: Theme.sobre(Theme.live)
                                  text: qsTr("Es de verdad: anotar"); Accessible.name: qsTr("Es de verdad: apagar el ensayo y dejar anotado lo que se nombró")
                                  onClicked: raiz.hacer("ensayo", { si: false, anotar: true }) }
                }
            }
            SinDato { }
            RowLayout {
                visible: raiz.v.esperando === true && raiz.seVeDeLejos
                Layout.fillWidth: true
                spacing: 8
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Espera el primer plano: quien pasó recién no tiene permiso.")
                       color: Theme.text; font { family: Theme.font; pixelSize: 14 } }
                GlassButton { text: qsTr("Ya bajó"); active: true; onClicked: raiz.hacer("bajo") }
            }
            Rectangle {
                visible: !raiz.peligro && !raiz.grabando && raiz.v.ensayo !== true && (!!raiz.actual || !!raiz.sigue)
                Layout.fillWidth: true
                implicitHeight: 48; radius: Theme.redondeo(16); color: "transparent"; border { width: 2; color: Theme.live }
                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 6 }
                    spacing: 8
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                           text: qsTr("No se graba: no va a quedar video de nadie.")
                           color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.Bold } }
                    GlassButton { text: qsTr("Grabar"); active: true; activeColor: Theme.live; onClicked: raiz.ventana.pedirGrabar() }
                }
            }
            Text {
                visible: raiz.solemne.ahora
                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: qsTr("Durante «%1» no se ponen nombres.").arg(raiz.solemne.nombre)
                color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
            }
            Alguien { visible: !!raiz.actual; p: raiz.actual; arriba: qsTr("En pantalla"); grande: true }
            // Un nombre mal escrito se arregla acá mismo, sin salir de la pantalla de trabajo.
            Flow {
                visible: !!raiz.actual && !correccion.visible
                Layout.fillWidth: true
                spacing: 6
                GlassButton { text: qsTr("Corregir"); Accessible.name: qsTr("Corregir este nombre")
                              onClicked: { correccion.de = raiz.actual.id; correccion.text = raiz.actual.nombre; correccion.forceActiveFocus(); correccion.selectAll() } }
                GlassButton { visible: !!raiz.actual && raiz.actual.seLlama === true; text: qsTr("No subió"); onClicked: raiz.hacer("ausente") }
                // Angosta, en una sola fila: así queda lugar para quien sigue.
                GlassButton { text: raiz.width < 320 ? qsTr("Sacar") : qsTr("Sacar el nombre"); Accessible.name: qsTr("Sacar el nombre"); onClicked: raiz.hacer("ocultar") }
            }
            TextField {
                id: correccion
                property string de: "" // a quién se corrige: aunque pase el que sigue, no se le cambia a otro
                visible: de !== ""
                Layout.fillWidth: true
                implicitHeight: 46; leftPadding: 12
                color: Theme.text; selectByMouse: true
                font { family: Theme.font; pixelSize: 17 }
                background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: 2; color: Theme.text } }
                Accessible.name: qsTr("El nombre bien escrito. ENTER lo cambia en pantalla")
                onAccepted: { if (text.trim() !== "") raiz.hacer("editar", { id: de, nombre: text }); de = "" }
                Keys.onEscapePressed: de = ""
            }
            Text {
                visible: correccion.visible
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("ENTER lo cambia en pantalla. ESC lo deja como está.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
            Alguien { id: tarjetaSigue; visible: !!raiz.sigue; p: raiz.sigue; arriba: raiz.v.van > 0 || raiz.actual ? qsTr("Sigue") : qsTr("Empieza por")
                      onYChanged: hoja.verSigue(); onHeightChanged: hoja.verSigue() }
            // La fila muestra nombres de chicos: si la miran más de los que tendrían, el enlace se pasó.
            Text {
                visible: raiz.telefonos > 0
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("La fila está abierta en %n teléfono.", "", raiz.telefonos) + (raiz.telefonos > 1 ? " " + qsTr("Si alguno no es de ustedes, cambiá el enlace en «Pantallas».") : "")
                color: raiz.telefonos > 1 ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 14; weight: raiz.telefonos > 1 ? Font.DemiBold : Font.Normal }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: !raiz.sigue
                text: qsTr("No queda nadie por nombrar.")
                color: Theme.text; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold }
            }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 52; letra: 16
                visible: !!raiz.sigue && !(raiz.v.van > 0) && !raiz.actual || raiz.v.pausa === true
                active: true
                enabled: !raiz.solemne.ahora
                text: raiz.v.pausa ? qsTr("Seguir con la entrega") : qsTr("Empezar la entrega")
                onClicked: raiz.hacer("siguiente", raiz.sigue ? { id: raiz.sigue.id } : {})
            }
            GlassButton {
                Layout.fillWidth: true; implicitHeight: 42; letra: 15
                visible: !!raiz.sigue && !(raiz.v.van > 0) && !raiz.actual && raiz.v.atril !== true && raiz.opciones.locutor !== false
                enabled: !raiz.solemne.ahora
                text: qsTr("Pasarle los nombres al locutor")
                onClicked: raiz.hacer("atril")
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: raiz.error !== ""
                text: raiz.error
                color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
            }

            Text { visible: raiz.ausentes.length > 0; Layout.topMargin: 2; text: qsTr("No estaban")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
            // Desde el teléfono de la fila se marcó a varios: si fue un error, vuelven todos de un toque.
            GlassButton { visible: raiz.avisadosDeLaFila.length > 1; Layout.fillWidth: true
                          text: qsTr("Volver a la fila a los %n que marcó el teléfono", "", raiz.avisadosDeLaFila.length)
                          onClicked: raiz.hacer("pie_volver") }
            Repeater {
                model: raiz.ausentes
                delegate: RowLayout {
                    id: tarde
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 6
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: tarde.modelData.nombre
                               color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Text { visible: tarde.modelData.pie === "no_vino"; Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Avisaron de la fila")
                               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    }
                    GlassButton { text: qsTr("Llegó"); Accessible.name: qsTr("Llegó: es quien sigue"); onClicked: raiz.hacer("llego", { id: tarde.modelData.id, cuando: "ahora" }) }
                    GlassButton { text: qsTr("Al final"); onClicked: raiz.hacer("llego", { id: tarde.modelData.id, cuando: "final" }) }
                }
            }

            // Quien habla: su nombre y su cargo, cuando empieza. Durante la entrega no están: ahí manda la fila.
            Text { visible: discursos.count > 0; Layout.topMargin: 6; text: qsTr("Autoridades")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
            Repeater {
                id: discursos
                model: raiz.v.van > 0 && raiz.sigue && !raiz.v.pausa ? [] : raiz.autoridades
                delegate: RowLayout {
                    id: autoridad
                    required property var modelData
                    readonly property bool puesta: !!raiz.actual && raiz.actual.id === modelData.id
                    Layout.fillWidth: true
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: autoridad.modelData.nombre
                               color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; visible: text !== ""; text: autoridad.modelData.mencion || ""
                               color: Theme.textDim; font { family: Theme.font; pixelSize: 13 } }
                    }
                    GlassButton { enabled: !raiz.solemne.ahora || autoridad.puesta; text: autoridad.puesta ? qsTr("Sacar") : qsTr("Mostrar"); active: autoridad.puesta
                                  onClicked: raiz.hacer(autoridad.puesta ? "ocultar" : "llamar", { id: autoridad.modelData.id }) }
                }
            }

            Text { visible: despues.count > 0; Layout.topMargin: 6; text: qsTr("Después")
                   color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 17; weight: Font.Bold } }
            Repeater {
                id: despues
                model: raiz.v.despues || []
                delegate: Text {
                    required property var modelData
                    Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: (modelData.pie === "esta" ? "✓ " : "") + modelData.nombre
                    Accessible.role: Accessible.StaticText
                    Accessible.name: modelData.pie === "esta" ? qsTr("%1, en su lugar").arg(modelData.nombre) : modelData.nombre
                    color: modelData.pie === "esta" ? Theme.text : Theme.textDim; font { family: Theme.font; pixelSize: 15 }
                }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                visible: raiz.v.faltanSeg > 0
                text: qsTr("Falta %n minuto de entrega, más o menos.", "", Math.max(1, Math.round((raiz.v.faltanSeg || 0) / 60)))
                color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
            }
        }
    }
    // Lo de un apuro queda siempre a mano, también en una pantalla chica.
    Flow {
        visible: raiz.v.total > 0
        Layout.fillWidth: true
        spacing: 6
        GlassButton { visible: !!raiz.sigue; text: qsTr("No vino"); Accessible.name: qsTr("No vino: saltear a quien sigue"); onClicked: raiz.hacer("ausente", { id: raiz.sigue.id }) }
        GlassButton { visible: raiz.lejos !== "" && !raiz.seVeDeLejos && !raiz.peligro; text: raiz.lejos; onClicked: raiz.ponerLejos() }
        GlassButton { visible: (raiz.v.lejosFijo === true || (raiz.seVeDeLejos && raiz.escenaAntes !== "")) && !(raiz.actual && raiz.actual.cuidar) && !raiz.v.esperando
                      text: raiz.escenaAntes !== "" ? qsTr("Volver a «%1»").arg(raiz.escenaAntes) : qsTr("Volver al primer plano"); onClicked: raiz.volver() }
        GlassButton { visible: raiz.v.van > 0 && !!raiz.sigue && !raiz.v.pausa; text: qsTr("Pausa"); Accessible.name: qsTr("Pausar la entrega y seguir con el guion"); onClicked: raiz.hacer("pausa") }
        // En una pantalla chica, «No estaban» queda más abajo.
        GlassButton { visible: raiz.ausentes.length > 0 && raiz.height < 480; readonly property var quien: raiz.ausentes.length > 0 ? raiz.ausentes[raiz.ausentes.length - 1] : null
                      width: Math.min(implicitWidth, parent.width)
                      text: quien ? qsTr("Llegó %1").arg(quien.nombre) : ""; onClicked: raiz.hacer("llego", { id: quien.id, cuando: "ahora" }) }
        GlassButton { visible: raiz.escenaMural !== "" && raiz.v.van > 0 && !raiz.sigue && Studio.currentScene !== raiz.escenaMural; active: true; text: qsTr("Mostrar el mural")
                      onClicked: { raiz.hacer("ocultar"); Studio.escenas.takeScene(raiz.escenaMural) } }
        AlSalon { corto: true; escena: raiz.v.van > 0 && !raiz.sigue ? raiz.escenaMural : "" }
    }
    RowLayout {
        // Con la entrega en marcha ya no se ensaya.
        visible: raiz.v.total > 0 && (raiz.v.ensayo === true || !(raiz.v.van > 0))
        Layout.fillWidth: true
        spacing: 10
        Toggle {
            id: ensayo
            checked: raiz.v.ensayo === true
            activeFocusOnTab: true
            Accessible.role: Accessible.CheckBox
            Accessible.name: qsTr("Ensayo")
            Accessible.checked: checked
            Keys.onSpacePressed: toggled(!checked)
            onToggled: (si) => {
                if (si || raiz.grabadosEnEnsayo === 0) { raiz.hacer("ensayo", { si: si }); return }
                // Se nombró a gente con la grabación andando: antes de borrarlo, se pregunta si era de verdad.
                raiz.ventana.confirm({ title: qsTr("¿Era un ensayo?"),
                                       text: qsTr("Se nombró a %n persona con la grabación andando. Si era el acto de verdad, tocá «Es de verdad» y queda anotado; si era un ensayo, se borra.", "", raiz.grabadosEnEnsayo),
                                       accept: qsTr("Era un ensayo: borrar"), reject: qsTr("Es de verdad: anotar"),
                                       action: () => raiz.hacer("ensayo", { si: false, descartar: true }),
                                       cancelar: () => raiz.hacer("ensayo", { si: false, anotar: true }) })
            }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap
               text: raiz.v.ensayo ? qsTr("Ensayando. Al apagarlo, la lista vuelve a como estaba.") : qsTr("Ensayo: no queda anotado")
               color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    }
}
