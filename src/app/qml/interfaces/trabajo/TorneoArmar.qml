// Armar el torneo: los equipos se pegan de una lista, se elige cómo se juega y el programa hace los partidos
// con su hora. Después, en cada equipo, el nombre corto, el color y los números. Nada de esto toca la imagen.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

ScrollView {
    id: raiz
    contentWidth: availableWidth
    TorneoDatos { id: d }
    /// El equipo abierto, para cambiarle los números.
    property string abierto: ""
    property string formato: "eliminacion"
    readonly property bool jugado: d.partidos.some(p => p.estado !== "pendiente")
    readonly property int cuantos: d.equipos.length > 0 ? d.equipos.length : lista.text.split("\n").filter(x => x.trim() !== "").length
    /// El del evento abierto: el torneo se llama igual.
    readonly property string nombreDelTorneo: { const c = Array.from(Studio.configuraciones.lista || []).find(x => x.activa); return c ? c.nombre : "" }
    /// Con qué se armó y qué horarios se pidieron: el formulario abre con eso.
    readonly property var armado: d.mio.armado || ({})
    readonly property var calendario: d.mio.calendario || ({})
    /// Lo que falta confirmar porque pisa horarios cambiados a mano: la función que lo hace.
    property var porPisar: null
    function conPermiso(hace) { if (Number(d.mio.tocados) > 0) porPisar = hace; else hace(false) }
    function aplicarFormulario() {
        const c = calendario
        if (d.t) formato = d.t.formato
        if (c.dia) dia.text = d.diaEscrito(c.dia)
        if (c.desde) hora.text = c.desde
        if (c.cadaMin) cada.value = c.cadaMin
        else cada.value = Math.max(cada.from, sugerido)
        if (c.hasta) hasta.text = c.hasta
        if (c.lugares) canchas.value = Array.from(c.lugares).length
        if (armado.grupos) grupos.value = armado.grupos
        if (armado.clasifican) pasan.value = armado.clasifican
        vuelta.checked = Number(armado.vueltas) === 2
        semanal.checked = c.fechaPorDia === true
    }
    readonly property string pedidoAntes: d.t ? JSON.stringify([d.t.formato, armado, calendario]) : ""
    onPedidoAntesChanged: aplicarFormulario()
    Component.onCompleted: aplicarFormulario()
    /// Cuánto dura un partido con el descanso, y cada cuánto conviene ponerlos para que no se pisen.
    readonly property int periodos: [2, 2, 2, 4, 4, 2, 0, 2][Math.max(0, deporte.currentIndex)]
    readonly property int duracion: periodos * tiempo.value + (periodos > 0 && tiempo.value > 0 ? 15 : 0)
    readonly property int sugerido: Math.ceil((duracion + 5) / 5) * 5
    readonly property var colores: ["#137a3e", "#0f62a8", "#c81e2b", "#ffcf33", "#17202e", "#f4f6f8", "#7a1fa2", "#e8671b", "#5ab4e6", "#7b1526"] // color fijo: las camisetas

    // El escudo queda en la carpeta de la página y sale en el árbol: en la escena y en la web.
    readonly property var web: Studio.evento.webVm
    FileDialog {
        id: elegirEscudo
        property string para: ""
        title: qsTr("El escudo del equipo")
        nameFilters: [qsTr("Imágenes (*.png *.jpg *.jpeg *.svg)")] // Qt no trae cómo abrir un WEBP: ese escudo no saldría en la escena
        onAccepted: raiz.web.subirImagenWeb(selectedFile.toString(), "escudo-" + para)
    }
    Connections {
        target: raiz.web
        ignoreUnknownSignals: true
        function onImagenWebLista(i) {
            if (!String(i.nombre).startsWith("escudo-")) return
            if (i.error) Studio.notify(i.error, "error")
            else d.pedir("equipo", { id: String(i.nombre).slice(7), escudo: i.archivo })
        }
    }

    component Campo: Row {
        property alias rotulo: r.text
        height: 40
        spacing: 8
        Rotulo { id: r; anchors.verticalCenter: parent.verticalCenter }
    }
    component Rotulo: Text { color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
    component Titulo: Text { color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 22; weight: Font.Bold } }

    ColumnLayout {
        width: raiz.availableWidth
        spacing: 14

        // --- 1. Los equipos -----------------------------------------------------------------
        Titulo { text: qsTr("1. ¿Qué equipos juegan?") }
        ColumnLayout {
            visible: d.equipos.length === 0
            Layout.fillWidth: true
            spacing: 10
            Rotulo { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Un equipo por renglón. Podés pegar la lista que te mandó la liga.") }
            TextArea {
                id: lista
                Layout.fillWidth: true; Layout.preferredHeight: 170
                placeholderText: qsTr("Unión Sur\nNorte Fútbol\nDeportivo Racing\nVilla Luro")
                color: Theme.text; placeholderTextColor: Theme.textFaint
                font { family: Theme.font; pixelSize: 16 }
                background: Rectangle { radius: Theme.redondeo(14); color: Theme.panel; border { width: lista.activeFocus ? 2 : 1; color: lista.activeFocus ? Theme.text : Theme.glassBorder } }
                Accessible.name: qsTr("Los equipos, uno por renglón")
            }
        }
        // Lo de los nombres va acá, al lado de donde se cargan.
        RowLayout {
            visible: d.equipos.length > 0
            Layout.fillWidth: true
            spacing: 10
            Toggle { checked: d.mio.mostrarNombres === true; Accessible.name: qsTr("Mostrar los nombres de los jugadores"); onToggled: (v) => d.pedir("ajustes", { mostrarNombres: v }) }
            Rotulo { Layout.fillWidth: true; wrapMode: Text.WordWrap
                     text: d.mio.mostrarNombres === true ? qsTr("El público ve los nombres de los jugadores. En divisiones menores, solo si las familias lo autorizaron.")
                                                         : qsTr("El público ve «Nº 9» y no el nombre. En divisiones menores, dejalo así salvo que las familias lo hayan autorizado.") }
        }
        GridLayout {
            visible: d.equipos.length > 0
            Layout.fillWidth: true
            columns: Math.max(1, Math.floor(raiz.availableWidth / 340))
            columnSpacing: 10; rowSpacing: 8
            Repeater {
                model: d.equipos.length
                delegate: Rectangle {
                    id: eq
                    required property int index
                    readonly property var e: d.equipos[index] || ({ id: "", nombre: "", sigla: "", color: "" })
                    readonly property var jugadores: Array.from((d.mio.jugadores || {})[e.id] || [])
                    readonly property bool abierta: raiz.abierto === e.id
                    function cambiar(datos) { d.pedir("equipo", Object.assign({ id: e.id }, datos)) }
                    Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
                    implicitHeight: cosas.implicitHeight + 16; radius: Theme.redondeo(14)
                    color: Theme.panel; border { width: 1; color: Theme.glassBorder }
                    ColumnLayout {
                        id: cosas
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle {
                                implicitWidth: 34; implicitHeight: 34; radius: 17; color: eq.e.color || "transparent"; border { width: 1; color: Theme.textDim }
                                Image { anchors { fill: parent; margins: 5 } source: d.escudo(eq.e); sourceSize: Qt.size(96, 96); fillMode: Image.PreserveAspectFit }
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button; Accessible.name: qsTr("Color y escudo de %1").arg(eq.e.nombre)
                                Accessible.onPressAction: paleta.open(); Keys.onReturnPressed: paleta.open()
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: paleta.open() }
                                Popup {
                                    id: paleta
                                    y: 40; padding: 10
                                    background: Rectangle { radius: Theme.redondeo(14); color: Theme.bg; border.color: Theme.glassBorder }
                                    Flow {
                                        width: 202; spacing: 8
                                        Repeater {
                                            model: raiz.colores
                                            delegate: Rectangle { required property string modelData; width: 34; height: 34; radius: 17; color: modelData; border { width: 1; color: Theme.textDim }
                                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { eq.cambiar({ color: parent.modelData }); paleta.close() } } }
                                        }
                                        GlassButton { width: 118; compact: true; text: eq.e.escudo ? qsTr("Cambiar escudo") : qsTr("Poner escudo"); onClicked: { paleta.close(); elegirEscudo.para = eq.e.id; elegirEscudo.open() } }
                                        GlassButton { visible: !!eq.e.escudo; width: 76; compact: true; text: qsTr("Quitar"); onClicked: { paleta.close(); eq.cambiar({ escudo: "" }) } }
                                    }
                                }
                            }
                            TextField { Layout.fillWidth: true; text: eq.e.nombre; Accessible.name: qsTr("Nombre del equipo"); font { family: Theme.font; pixelSize: 15 }
                                        onEditingFinished: if (text.trim() !== "" && text !== eq.e.nombre) eq.cambiar({ nombre: text.trim() }) }
                            TextField { Layout.preferredWidth: 62; text: eq.e.sigla; maximumLength: 4; Accessible.name: qsTr("Nombre corto, para el marcador"); font { family: Theme.font; pixelSize: 15; capitalization: Font.AllUppercase }
                                        onEditingFinished: if (text.trim() !== "" && text.toUpperCase() !== eq.e.sigla) eq.cambiar({ sigla: text.trim().toUpperCase() }) }
                            GlassButton { compact: true; text: eq.e.retirado ? qsTr("Se retiró") : eq.jugadores.length > 0 ? qsTr("%n jugador", "", eq.jugadores.length) : qsTr("Números")
                                          active: eq.abierta; onClicked: raiz.abierto = eq.abierta ? "" : eq.e.id }
                        }
                        TextArea {
                            id: numeros
                            visible: eq.abierta
                            Layout.fillWidth: true; Layout.preferredHeight: 120
                            placeholderText: qsTr("Un jugador por renglón: 9 Martina")
                            text: eq.jugadores.map(j => ((j.numero || "") + " " + (j.nombre || "")).trim()).join("\n")
                            color: Theme.text; placeholderTextColor: Theme.textFaint; font { family: Theme.font; pixelSize: 15 }
                            background: Rectangle { radius: Theme.redondeo(10); color: Theme.bg; border { width: 1; color: Theme.glassBorder } }
                            Accessible.name: qsTr("Jugadores de %1").arg(eq.e.nombre)
                        }
                        RowLayout {
                            visible: eq.abierta
                            Layout.fillWidth: true
                            // Antes de jugar se saca; después, lo que le faltaba queda para el rival.
                            GlassButton {
                                compact: true
                                enabled: raiz.jugado || d.equipos.length > 2
                                text: !raiz.jugado ? qsTr("Sacar del torneo") : eq.e.retirado ? qsTr("Volvió") : qsTr("Se retiró")
                                ToolTip.visible: hovered; ToolTip.text: !raiz.jugado ? qsTr("Se arman los partidos de nuevo, sin este equipo.") : eq.e.retirado ? qsTr("Vuelve a jugar lo que le faltaba.") : qsTr("Lo que no jugó queda ganado por el rival. Se puede volver atrás.")
                                onClicked: {
                                    const id = eq.e.id
                                    if (raiz.jugado) d.pedir("retirar", { id: id, vuelve: eq.e.retirado === true })
                                    else raiz.conPermiso(si => { if (d.pedir("quitar_equipo", { id: id, reemplazar: si })) raiz.abierto = "" })
                                }
                            }
                            Item { Layout.fillWidth: true }
                            GlassButton { compact: true; active: true; activeColor: Theme.destacado; text: qsTr("Guardar los números")
                                          onClicked: { if (d.pedir("jugadores", { id: eq.e.id, texto: numeros.text })) raiz.abierto = "" } }
                        }
                    }
                }
            }
        }

        RowLayout {
            visible: d.equipos.length > 0 && !raiz.jugado
            Layout.fillWidth: true
            spacing: 8
            TextField { id: otro; Layout.fillWidth: true; Layout.maximumWidth: 330; placeholderText: qsTr("Otro equipo"); Accessible.name: qsTr("Nombre del equipo que se suma"); font { family: Theme.font; pixelSize: 15 }
                        onAccepted: if (sumar.enabled) sumar.clicked() }
            GlassButton { id: sumar; enabled: otro.text.trim() !== ""; text: qsTr("Sumar equipo")
                          onClicked: { const n = otro.text.trim(); raiz.conPermiso(si => { if (d.pedir("sumar_equipos", { equipos: n, reemplazar: si })) otro.text = "" }) } }
        }
        Rectangle {
            visible: raiz.porPisar !== null
            Layout.fillWidth: true
            implicitHeight: pisa.implicitHeight + 28; radius: Theme.redondeo(16); color: Theme.panel; border { width: 2; color: Theme.destacado }
            RowLayout {
                id: pisa
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 14 }
                spacing: 8
                Rotulo { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; text: qsTr("Cambiaste a mano %n horario. Si se arman de nuevo, vuelven a los de la lista.", "", Number(d.mio.tocados) || 0) }
                GlassButton { text: qsTr("Dejarlo como está"); onClicked: raiz.porPisar = null }
                GlassButton { active: true; activeColor: Theme.destacado; text: qsTr("Armar de nuevo"); onClicked: { const hace = raiz.porPisar; raiz.porPisar = null; hace(true) } }
            }
        }

        // --- 2. Cómo se juega ------------------------------------------------------------------
        Titulo { Layout.topMargin: 10; text: qsTr("2. ¿Cómo se juega?") }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [{ id: "eliminacion", t: qsTr("El que pierde queda afuera") }, { id: "liga", t: qsTr("Todos contra todos") }, { id: "grupos", t: qsTr("Grupos y después llave") }]
                delegate: GlassButton { required property var modelData; implicitHeight: 44; letra: 15; text: modelData.t; active: raiz.formato === modelData.id; activeColor: Theme.destacado; onClicked: raiz.formato = modelData.id }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 18
            Campo {
                rotulo: qsTr("Deporte")
                ComboBox {
                    id: deporte
                    readonly property var minutos: [45, 20, 30, 15, 10, 40, 0, 0]
                    width: 150; valueRole: "id"; textRole: "t"; Accessible.name: qsTr("Deporte")
                    model: [{ id: "futbol", t: qsTr("Fútbol") }, { id: "futsal", t: qsTr("Futsal") }, { id: "handbol", t: qsTr("Handbol") }, { id: "hockey", t: qsTr("Hockey") },
                            { id: "basquet", t: qsTr("Básquet") }, { id: "rugby", t: qsTr("Rugby") }, { id: "voley", t: qsTr("Vóley") }, { id: "otro", t: qsTr("Otro") }]
                    onActivated: (i) => { tiempo.value = minutos[i]; cada.value = Math.max(cada.from, raiz.sugerido) }
                    Component.onCompleted: currentIndex = Math.max(0, indexOfValue(d.mio.deporte || "futbol"))
                }
            }
            Campo { rotulo: qsTr("Minutos de cada tiempo"); SpinBox { id: tiempo; from: 0; to: 120; stepSize: 5; value: d.mio.minutos !== undefined ? d.mio.minutos : 45; editable: true; onValueModified: cada.value = Math.max(cada.from, raiz.sugerido); Accessible.name: qsTr("Minutos de cada tiempo; cero si no se lleva reloj") } }
            Campo { rotulo: qsTr("Día"); TextField { id: dia; width: 120; text: Qt.formatDate(new Date(), d.formaDelDia); inputMask: "99/99/9999"; Accessible.name: qsTr("Día") } }
            Campo { rotulo: qsTr("Primer partido"); TextField { id: hora; width: 74; text: "10:00"; inputMask: "99:99"; Accessible.name: qsTr("Hora del primer partido") } }
            Campo { rotulo: qsTr("Un partido cada"); SpinBox { id: cada; from: 10; to: 240; stepSize: 5; value: 70; editable: true; Accessible.name: qsTr("Minutos entre un partido y otro") } Rotulo { text: qsTr("min"); anchors.verticalCenter: parent.verticalCenter } }
            Campo { rotulo: qsTr("El último empieza hasta las"); TextField { id: hasta; width: 74; inputMask: "99:99"; Accessible.name: qsTr("Hora límite para empezar un partido; vacío: hasta las 22, o tres horas después del primero")
                                                                           ToolTip.visible: hovered; ToolTip.text: qsTr("Vacío: hasta las 22, o tres horas después del primero si empieza tarde.") } }
            Campo { rotulo: qsTr("Canchas"); SpinBox { id: canchas; from: 1; to: 12; value: 1; Accessible.name: qsTr("Cuántas canchas") } }
            Campo { visible: raiz.formato === "grupos"; rotulo: qsTr("Grupos"); SpinBox { id: grupos; from: 2; to: 16; value: 2; Accessible.name: qsTr("Cuántos grupos") } }
            Campo { visible: raiz.formato === "grupos"; rotulo: qsTr("Pasan de cada grupo"); SpinBox { id: pasan; from: 1; to: 4; value: 2; Accessible.name: qsTr("Cuántos pasan de cada grupo") } }
            Campo { visible: raiz.formato !== "eliminacion"; rotulo: raiz.formato === "liga" ? qsTr("Ida y vuelta") : qsTr("Grupos a ida y vuelta"); Toggle { id: vuelta; anchors.verticalCenter: parent.verticalCenter; onToggled: (v) => checked = v } }
            Campo { visible: raiz.formato !== "liga"; rotulo: qsTr("Llave a ida y vuelta"); Toggle { id: dosPartidos; checked: d.mio.idaYVuelta === true; anchors.verticalCenter: parent.verticalCenter; onToggled: (v) => checked = v } }
            Campo { visible: raiz.formato !== "liga"; rotulo: qsTr("Partido por el tercer puesto"); Toggle { id: porElTercero; checked: !d.t || d.rondas.length === 0 || !!d.t.tercero; anchors.verticalCenter: parent.verticalCenter; onToggled: (v) => checked = v } }
            Campo { rotulo: qsTr("Una fecha por semana"); Toggle { id: semanal; anchors.verticalCenter: parent.verticalCenter; onToggled: (v) => checked = v } }
            Campo { rotulo: qsTr("Sortear"); Toggle { id: sorteo; anchors.verticalCenter: parent.verticalCenter; onToggled: (v) => checked = v } }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            GlassButton {
                implicitHeight: 50; radius: Theme.redondeo(16); letra: 16; aire: 44
                active: true; activeColor: Theme.destacado
                enabled: raiz.cuantos >= 2 && !raiz.jugado
                text: d.partidos.length > 0 ? qsTr("Armar los partidos de nuevo") : qsTr("Armar los partidos")
                onClicked: {
                    const cuando = d.diaIso(dia.text)
                    if (cuando === "") return Studio.notify(qsTr("Ese día no existe. Revisalo y probá de nuevo."), "aviso")
                    const a = { formato: raiz.formato, deporte: deporte.currentValue, minutos: tiempo.value, grupos: grupos.value, clasifican: pasan.value, vueltas: vuelta.checked ? 2 : 1, idaYVuelta: dosPartidos.checked, tercerPuesto: porElTercero.checked, sortear: sorteo.checked }
                    if (d.equipos.length === 0) Object.assign(a, { equipos: lista.text, nombre: raiz.nombreDelTorneo })
                    const lugares = []
                    for (let i = 1; i <= canchas.value; ++i) lugares.push(canchas.value > 1 ? qsTr("Cancha %1").arg(i) : "")
                    const h = { dia: cuando, desde: hora.text, cadaMin: cada.value, hasta: hasta.text.replace(/^:$/, ""), lugares: lugares, fechaPorDia: semanal.checked, cadaDias: semanal.checked ? 7 : 1 }
                    raiz.conPermiso(si => { a.reemplazar = si; if (d.pedir("armar", a)) d.pedir("horarios", h) })
                }
            }
            Rotulo {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: raiz.jugado ? qsTr("Ya hay partidos jugados: el fixture no se puede armar de nuevo sin perderlos.")
                      : d.partidos.length > 0 ? qsTr("%n partido armado. Los ves en «Resultados».", "", d.partidos.length)
                      : raiz.cuantos >= 2 ? qsTr("%n equipo", "", raiz.cuantos) : qsTr("Hacen falta por lo menos dos equipos.")
            }
        }
        // Lo que no entra: partidos que se pisan, o que pasan a otro día.
        Rotulo {
            visible: raiz.duracion > 0 && cada.value < raiz.duracion
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text
            text: qsTr("Un partido dura unos %1 minutos con el descanso: con uno cada %2, el que sigue empieza antes de que termine el anterior.").arg(raiz.duracion).arg(cada.value)
        }
        Rotulo {
            visible: Number(raiz.calendario.otroDia) > 0 && !semanal.checked
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text
            text: qsTr("%n partido no entra en el día hasta la hora límite y pasa al día siguiente. Cambiá la hora límite, los minutos entre partidos o las canchas.", "", Number(raiz.calendario.otroDia) || 0)
        }
        // El reglamento: lo que cambia de una liga a otra. De fábrica, lo de cada deporte.
        Flow {
            id: reglas
            visible: d.grupos.length > 0
            readonly property var p: d.mio.puntos || ({})
            readonly property bool basquet: d.mio.deporte === "basquet"
            readonly property bool dos: basquet || d.mio.deporte === "handbol"
            function cambiar() { d.pedir("ajustes", { puntos: { gana: gana.value, empata: empata.value, pierde: pierde.value } }) }
            Layout.fillWidth: true
            spacing: 18
            Campo { rotulo: qsTr("Puntos por ganar"); SpinBox { id: gana; from: 0; to: 10; value: reglas.p.gana !== undefined ? reglas.p.gana : d.mio.deporte === "rugby" ? 4 : reglas.dos ? 2 : 3; onValueModified: reglas.cambiar(); Accessible.name: qsTr("Puntos por ganar") } }
            Campo { rotulo: qsTr("Por empatar"); SpinBox { id: empata; from: 0; to: 10; value: reglas.p.empata !== undefined ? reglas.p.empata : d.mio.deporte === "rugby" ? 2 : reglas.basquet || d.mio.deporte === "voley" ? 0 : 1; onValueModified: reglas.cambiar(); Accessible.name: qsTr("Puntos por empatar") } }
            Campo { rotulo: qsTr("Por perder"); SpinBox { id: pierde; from: 0; to: 10; value: reglas.p.pierde !== undefined ? reglas.p.pierde : reglas.basquet ? 1 : 0; onValueModified: reglas.cambiar(); Accessible.name: qsTr("Puntos por perder") } }
            // Vóley: un partido que se definió en el quinto set.
            Campo {
                visible: d.mio.deporte === "voley"
                rotulo: qsTr("Un 3-2 da")
                readonly property bool alFinal: reglas.p.ganaAlFinal === undefined || reglas.p.ganaAlFinal === 2
                GlassButton { text: qsTr("2 y 1 puntos"); active: parent.alFinal; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { puntos: { ganaAlFinal: 2, pierdeAlFinal: 1 } }) }
                GlassButton { text: qsTr("3 y 0"); active: !parent.alFinal; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { puntos: { ganaAlFinal: 3, pierdeAlFinal: 0 } }) }
            }
            // Penales: cinco de cada lado, o tres en algunas categorías.
            Campo {
                visible: d.mio.deporte !== "voley" && d.mio.deporte !== "basquet"
                rotulo: qsTr("Tanda de penales")
                GlassButton { text: qsTr("5 tiros"); active: d.mio.tiros !== 3; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { tiros: 5 }) }
                GlassButton { text: qsTr("3 tiros"); active: d.mio.tiros === 3; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { tiros: 3 }) }
            }
            Campo {
                rotulo: qsTr("Si igualan en puntos, primero")
                GlassButton { text: qsTr("La diferencia"); active: d.mio.desempate !== "entre"; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { desempate: "diferencia" }) }
                GlassButton { text: qsTr("Lo jugado entre ellos"); active: d.mio.desempate === "entre"; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { desempate: "entre" }) }
            }
        }

        // --- 3. El vivo --------------------------------------------------------------------------------
        Titulo { Layout.topMargin: 10; visible: d.partidos.length > 1; text: qsTr("3. ¿Cómo sale en vivo?") }
        Flow {
            visible: d.partidos.length > 1
            Layout.fillWidth: true
            spacing: 8
            GlassButton { implicitHeight: 44; letra: 15; text: qsTr("Un vivo para toda la jornada"); active: !d.porPartido; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { vivoPorPartido: false }) }
            GlassButton { implicitHeight: 44; letra: 15; text: qsTr("Un vivo por partido"); active: d.porPartido; activeColor: Theme.destacado; onClicked: d.pedir("ajustes", { vivoPorPartido: true }) }
        }
        Rotulo { visible: d.partidos.length > 1; Layout.fillWidth: true; wrapMode: Text.WordWrap
                 text: d.porPartido ? qsTr("Cada familia recibe el enlace de su partido. Al terminar uno, cerrás ese vivo y salís con otro.")
                                    : qsTr("Un solo enlace para todo el día. Al final copiás en qué minuto empieza cada partido.") }
        Item { implicitHeight: 10 }
    }
}
