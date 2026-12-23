// La lista de nombres de un acto, antes de que empiece: se pega la planilla, se compara con la nueva de la
// mañana, se mira cada aviso (una tilde que falta, un apellido raro) y se anota cómo se dice cada uno.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

Item {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property var opciones: v.opciones || ({})
    property string filtro: "todos"   // todos | avisos | leer | imagen
    property string elegido: ""
    property string modo: "persona"   // persona | pegar | opciones
    property string dice: ""
    property bool mal: false
    readonly property bool vacia: !(filas.length > 0) && filtro === "todos" && busca.text === ""
    onVaciaChanged: if (vacia) modo = "pegar"
    Component.onCompleted: if (vacia) modo = "pegar"

    /// Los grupos y su gente en una sola lista: el título de cada grupo es una fila más.
    readonly property var filas: {
        const l = [], q = sinTildes(busca.text.trim())
        for (const g of v.grupos || []) {
            const ps = g.personas.filter(p => (q === "" || sinTildes(p.nombre).includes(q))
                && (filtro === "avisos" ? (p.avisos || []).length > 0 && !p.revisado : filtro === "leer" ? !p.revisado : filtro === "imagen" ? p.imagen === "no" : true))
            if (ps.length === 0 && (q !== "" || filtro !== "todos")) continue
            l.push({ esGrupo: true, id: g.id, titulo: g.titulo, clase: g.clase, cuantos: g.personas.length })
            for (const p of ps) l.push(p)
        }
        return l
    }
    readonly property var persona: filas.find(f => !f.esGrupo && f.id === elegido) || null
    function sinTildes(t) { return String(t).normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function hacer(accion, datos, bien) {
        const e = Studio.oficio.hacer(accion, datos || {})
        mal = e !== ""
        dice = mal ? e : (bien || "")
        return !mal
    }
    function guardar(cual) {
        const ruta = Studio.oficio.guardarArchivo(cual)
        mal = ruta === ""
        dice = mal ? qsTr("No se pudo guardar. Fijate que haya nombres y un evento abierto.") : qsTr("Guardado en %1").arg(ruta)
    }
    function queAvisa(a) {
        switch (a.tipo) {
        case "tilde": return qsTr("Quizá lleva tilde")
        case "mayusculas": return qsTr("Revisá las mayúsculas")
        case "raro": return qsTr("Tiene un signo que no va en un nombre")
        case "incompleto": return qsTr("Falta el nombre o el apellido")
        case "largo": return qsTr("Es largo: miralo en pantalla")
        case "repetido": return qsTr("Está dos veces")
        }
        return ""
    }

    component Rotulo: Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    component Titulo: Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 19; weight: Font.Bold }
    }
    component Campo: ColumnLayout {
        id: campo
        property string etiqueta: ""
        property string valor: ""
        property string ejemplo: ""
        signal listo(string texto)
        Layout.fillWidth: true
        spacing: 4
        Rotulo { text: campo.etiqueta }
        TextField {
            id: caja
            Layout.fillWidth: true
            implicitHeight: 42
            text: campo.valor
            leftPadding: 12; rightPadding: 12
            color: Theme.text; placeholderText: campo.ejemplo; placeholderTextColor: Theme.textFaint
            selectByMouse: true
            font { family: Theme.font; pixelSize: 16 }
            background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: caja.activeFocus ? 2 : 1; color: caja.activeFocus ? Theme.text : Theme.glassBorder } }
            Accessible.name: campo.etiqueta
            onEditingFinished: if (text !== campo.valor) { campo.listo(text); text = Qt.binding(() => campo.valor) }
        }
    }
    // Una entre pocas, en botones.
    component Opcion: ColumnLayout {
        id: opcion
        property string etiqueta: ""
        property string valor: ""
        property var cosas: []        // [[valor, texto]]
        signal elegida(string cual)
        Layout.fillWidth: true
        spacing: 5
        Rotulo { text: opcion.etiqueta }
        Flow {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: opcion.cosas
                delegate: GlassButton { required property var modelData; text: modelData[1]; active: opcion.valor === modelData[0]; onClicked: opcion.elegida(modelData[0]) }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 22

        // --- La lista ----------------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredWidth: 3
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    id: busca
                    Layout.fillWidth: true
                    implicitHeight: 42; leftPadding: 12
                    color: Theme.text; placeholderText: qsTr("Buscar un nombre"); placeholderTextColor: Theme.textDim
                    font { family: Theme.font; pixelSize: 15 }
                    background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: busca.activeFocus ? 2 : 1; color: busca.activeFocus ? Theme.text : Theme.glassBorder } }
                    Accessible.name: placeholderText
                }
                GlassButton { text: qsTr("Pegar la lista"); active: raiz.modo === "pegar"; onClicked: raiz.modo = "pegar" }
                GlassButton { text: qsTr("Opciones"); active: raiz.modo === "opciones"; onClicked: raiz.modo = "opciones" }
                GlassButton { text: qsTr("Deshacer"); enabled: Studio.oficio.puedeDeshacer; onClicked: Studio.oficio.deshacer() }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: [["todos", qsTr("Todos")], ["avisos", qsTr("Para mirar: %1").arg(raiz.v.conAviso || 0)],
                            ["leer", qsTr("Sin revisar: %1").arg(raiz.v.sinRevisar || 0)], ["imagen", qsTr("Sin permiso de imagen: %1").arg(raiz.v.sinImagen || 0)]]
                    delegate: GlassButton { required property var modelData; compact: true; letra: 13; text: modelData[1]; active: raiz.filtro === modelData[0]; onClicked: raiz.filtro = modelData[0] }
                }
            }
            ListView {
                id: lista
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                model: raiz.filas.length
                delegate: Rectangle {
                    id: fila
                    required property int index
                    readonly property var f: raiz.filas[index] || ({})
                    readonly property bool puesta: !f.esGrupo && f.id === raiz.elegido
                    readonly property color letra: puesta ? Theme.sobre(Theme.destacado) : Theme.text
                    function elegir() { if (!f.esGrupo) { raiz.elegido = f.id; raiz.modo = "persona" } }
                    width: ListView.view.width - 10
                    height: f.esGrupo ? 50 : 46
                    radius: Theme.redondeo(12)
                    color: puesta ? Theme.destacado : !f.esGrupo && raton.containsMouse ? Theme.velo(0.08) : "transparent"
                    border { width: activeFocus ? 2 : 0; color: Theme.text }
                    activeFocusOnTab: !f.esGrupo
                    Accessible.role: f.esGrupo ? Accessible.Heading : Accessible.Button
                    Accessible.name: f.esGrupo ? f.titulo : (f.nombre || "")
                    Accessible.onPressAction: elegir()
                    Keys.onReturnPressed: elegir()
                    Keys.onSpacePressed: elegir()
                    MouseArea { id: raton; anchors.fill: parent; hoverEnabled: true; enabled: !fila.f.esGrupo; cursorShape: Qt.PointingHandCursor; onClicked: fila.elegir() }
                    RowLayout {
                        visible: !!fila.f.esGrupo
                        anchors { fill: parent; leftMargin: 10; rightMargin: 4 }
                        spacing: 8
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText
                               text: (fila.f.titulo || (fila.f.clase === "autoridades" ? qsTr("Autoridades") : qsTr("Egresados"))) + "  " + (fila.f.cuantos || 0)
                               color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold } }
                        GlassButton { compact: true; letra: 13; text: qsTr("Por apellido"); onClicked: raiz.hacer("ordenar", { grupo: fila.f.id }) }
                        GlassButton { compact: true; letra: 13; text: qsTr("Todos revisados"); onClicked: raiz.hacer("revisar", { grupo: fila.f.id }) }
                    }
                    RowLayout {
                        visible: !fila.f.esGrupo
                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                        spacing: 10
                        Text { Layout.preferredWidth: 30; horizontalAlignment: Text.AlignRight; text: fila.f.n || ""
                               color: fila.letra; opacity: 0.7; font { family: Theme.font; pixelSize: 14 } }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText; text: fila.f.nombre || ""
                               color: fila.letra; font { family: Theme.font; pixelSize: 16; weight: Font.DemiBold } }
                        Text { Layout.maximumWidth: 260; elide: Text.ElideRight; textFormat: Text.PlainText
                               text: fila.f.estado === "ausente" ? qsTr("No vino") : !fila.f.revisado && (fila.f.avisos || []).length > 0 ? raiz.queAvisa(fila.f.avisos[0])
                                     : fila.f.imagen === "no" ? qsTr("Sin permiso de imagen") : fila.f.revisado ? "✓" : ""
                               color: fila.puesta ? fila.letra : text === "✓" ? Theme.ok : Theme.amber; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                    }
                }
                Text { anchors.centerIn: parent; width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                       visible: raiz.filas.length === 0
                       text: raiz.vacia ? qsTr("Acá va a aparecer la lista.") : qsTr("No hay nadie así.")
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; maximumLineCount: 2; elide: Text.ElideRight
                visible: raiz.dice !== ""
                text: raiz.dice; textFormat: Text.PlainText
                color: raiz.mal ? Theme.live : Theme.ok; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
            }
        }
        Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: Theme.glassBorder }

        // --- Lo elegido ----------------------------------------------------------------------
        Flickable {
            id: hoja
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredWidth: 2
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentHeight: lado.implicitHeight
            ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
            StackLayout {
                id: lado
                width: hoja.width - 10
                implicitHeight: children[currentIndex].implicitHeight
                currentIndex: ["persona", "pegar", "opciones"].indexOf(raiz.modo)

                ColumnLayout {
                    spacing: 12
                    Rotulo { visible: !raiz.persona; text: qsTr("Elegí un nombre de la lista para corregirlo.") }
                    Titulo { visible: !!raiz.persona; text: raiz.persona ? raiz.persona.nombre : ""; textFormat: Text.PlainText }
                    Repeater {
                        model: raiz.persona && !raiz.persona.revisado ? raiz.persona.avisos || [] : []
                        delegate: Rectangle {
                            id: aviso
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: textoAviso.implicitHeight + 24; radius: Theme.redondeo(12)
                            color: "transparent"; border { width: 2; color: Theme.amber }
                            ColumnLayout {
                                id: textoAviso
                                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                                spacing: 6
                                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: raiz.queAvisa(aviso.modelData)
                                       color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.Bold } }
                                GlassButton { visible: !!aviso.modelData.propone; letra: 15; text: qsTr("Escribirlo «%1»").arg(aviso.modelData.propone || "")
                                              onClicked: raiz.hacer("aceptar", { id: raiz.persona.id }) }
                            }
                        }
                    }
                    GlassButton {
                        visible: !!raiz.persona
                        Layout.fillWidth: true; implicitHeight: 46; letra: 15
                        active: !!raiz.persona && !raiz.persona.revisado
                        text: raiz.persona && raiz.persona.revisado ? qsTr("Revisado ✓") : qsTr("Está bien escrito")
                        onClicked: raiz.hacer("revisar", { id: raiz.persona.id, si: !raiz.persona.revisado })
                    }
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Nombre, como sale en pantalla"); valor: raiz.persona ? raiz.persona.nombre : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, nombre: x }) }
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Cómo se dice"); ejemplo: qsTr("voi-che-JOV-ski"); valor: raiz.persona ? raiz.persona.pronunciacion || "" : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, pronunciacion: x }) }
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Mención o cargo"); ejemplo: qsTr("Abanderada"); valor: raiz.persona ? raiz.persona.mencion || "" : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, mencion: x }) }
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Nota para la cabina (no sale al aire)"); ejemplo: qsTr("Sube con su hermana"); valor: raiz.persona ? raiz.persona.nota || "" : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, nota: x }) }
                    Opcion { visible: !!raiz.persona; etiqueta: qsTr("Permiso de imagen"); valor: raiz.persona ? raiz.persona.imagen || "" : ""
                             cosas: [["si", qsTr("Sí")], ["no", qsTr("No")]]
                             onElegida: (x) => raiz.hacer("editar", { id: raiz.persona.id, imagen: x }) }
                    Flow {
                        visible: !!raiz.persona
                        Layout.fillWidth: true
                        spacing: 6
                        GlassButton { text: qsTr("↑ Antes"); onClicked: raiz.hacer("mover", { id: raiz.persona.id, paso: -1 }) }
                        GlassButton { text: qsTr("↓ Después"); onClicked: raiz.hacer("mover", { id: raiz.persona.id, paso: 1 }) }
                        GlassButton { text: qsTr("Mostrar en pantalla"); onClicked: raiz.hacer("llamar", { id: raiz.persona.id }) }
                        GlassButton { text: qsTr("Quitar de la lista"); onClicked: raiz.hacer("quitar", { id: raiz.persona.id }, qsTr("Quitado. Con «Deshacer» vuelve.")) }
                    }
                }

                ColumnLayout {
                    id: pegar
                    readonly property var cambios: raiz.v.cambios || null
                    property string clase: "egresados"
                    property bool comparado: false
                    spacing: 12
                    Titulo { text: qsTr("Pegá la lista") }
                    Rotulo { text: qsTr("Un nombre por renglón, o las columnas copiadas de la planilla: apellido, nombre, curso, mención, cómo se dice. Si ya había lista, se pone al día y no se pierde lo que anotaste.") }
                    Opcion { etiqueta: qsTr("¿Quiénes son?"); valor: pegar.clase; cosas: [["egresados", qsTr("Egresados")], ["autoridades", qsTr("Autoridades")]]; onElegida: (x) => pegar.clase = x }
                    ScrollView {
                        Layout.fillWidth: true; Layout.preferredHeight: 220
                        TextArea {
                            id: texto
                            color: Theme.text; placeholderTextColor: Theme.textDim
                            placeholderText: qsTr("6.º A:\nAbril Acosta\nBautista Arce")
                            wrapMode: TextEdit.NoWrap; selectByMouse: true; padding: 12
                            font { family: Theme.font; pixelSize: 15 }
                            background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: texto.activeFocus ? 2 : 1; color: texto.activeFocus ? Theme.text : Theme.glassBorder } }
                            Accessible.name: qsTr("La lista de nombres")
                            onTextChanged: pegar.comparado = false
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { visible: !!raiz.v.grupos && raiz.v.grupos.length > 0; text: qsTr("Ver qué cambia"); enabled: texto.text.trim() !== ""
                                      onClicked: pegar.comparado = raiz.hacer("comparar", { texto: texto.text, clase: pegar.clase }) }
                        GlassButton { active: true; text: qsTr("Usar esta lista"); enabled: texto.text.trim() !== ""
                                      onClicked: if (raiz.hacer("pegar", { texto: texto.text, clase: pegar.clase }, qsTr("Lista al día."))) { texto.clear(); raiz.modo = "persona"; raiz.filtro = raiz.v.conAviso > 0 ? "avisos" : "todos" } }
                    }
                    Repeater {
                        model: pegar.comparado && pegar.cambios ? [[qsTr("Se suman"), pegar.cambios.nuevos], [qsTr("Ya no están"), pegar.cambios.faltan], [qsTr("Se escriben distinto"), pegar.cambios.cambian]] : []
                        delegate: Text {
                            required property var modelData
                            readonly property var l: Array.from(modelData[1] || [])
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                            visible: l.length > 0
                            text: modelData[0] + ": " + l.map(x => typeof x === "string" ? x : x.de + " → " + x.a).join(", ")
                            color: Theme.text; font { family: Theme.font; pixelSize: 15 }
                        }
                    }
                    Rotulo {
                        visible: pegar.comparado && !!pegar.cambios && !["nuevos", "faltan", "cambian"].some(k => Array.from(pegar.cambios[k] || []).length > 0)
                        text: qsTr("Es igual a la que tenés.")
                    }
                }

                ColumnLayout {
                    spacing: 14
                    Titulo { text: qsTr("En la página de las familias") }
                    Opcion { etiqueta: qsTr("Qué nombres se ven, solo con el enlace que manda la escuela"); valor: raiz.opciones.publicar || "nada"
                             cosas: [["nada", qsTr("Ninguno")], ["inicial", qsTr("Nombre e inicial")], ["completo", qsTr("Nombre y apellido")]]
                             onElegida: (x) => raiz.hacer("opciones", { publicar: x }) }
                    Titulo { text: qsTr("Durante la entrega") }
                    Opcion { etiqueta: qsTr("Escena de quien recibe el diploma"); valor: raiz.opciones.escenaEntrega || ""
                             cosas: [["", qsTr("No cambiar")]].concat(Array.from(Studio.escenas.nombres || []).map(n => [n, n]))
                             onElegida: (x) => raiz.hacer("opciones", { escenaEntrega: x }) }
                    Opcion { etiqueta: qsTr("Escena de quien no tiene permiso de imagen"); valor: raiz.opciones.escenaSinImagen || ""
                             cosas: [["", qsTr("No cambiar")]].concat(Array.from(Studio.escenas.nombres || []).map(n => [n, n]))
                             onElegida: (x) => raiz.hacer("opciones", { escenaSinImagen: x }) }
                    Campo { etiqueta: qsTr("Segundos por persona, para calcular cuánto falta"); valor: String(raiz.opciones.segundosPorNombre || 40)
                            onListo: (x) => raiz.hacer("opciones", { segundosPorNombre: parseInt(x) || 40 }) }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Toggle { checked: raiz.opciones.locutor !== false; activeFocusOnTab: true; Accessible.role: Accessible.CheckBox; Accessible.name: qsTr("El locutor lee los nombres en el teleprompter")
                                 Keys.onSpacePressed: toggled(!checked); onToggled: (si) => raiz.hacer("opciones", { locutor: si }) }
                        Rotulo { text: qsTr("El locutor lee los nombres en el teleprompter") }
                    }
                    Titulo { text: qsTr("Mural de egresados") }
                    Rotulo { text: qsTr("Los nombres se van sumando a medida que cada uno recibe su diploma. Se ve en la escena «Mural» y en la página de las familias.") }
                    Campo { etiqueta: qsTr("Título del mural"); ejemplo: qsTr("Promoción 2026"); valor: (raiz.v.mural || {}).titulo || ""
                            onListo: (x) => raiz.hacer("mural", { titulo: x }) }
                    Opcion { etiqueta: qsTr("Tema del mural"); valor: (raiz.v.mural || {}).tema || "igual"
                             cosas: [["igual", qsTr("El mismo del programa")], ["patio", qsTr("Patio")], ["otono", qsTr("Otoño")], ["primavera", qsTr("Primavera")], ["gala", qsTr("Gala")]]
                             onElegida: (x) => raiz.hacer("mural", { tema: x }) }
                    Opcion { etiqueta: qsTr("Quiénes se ven en el mural"); valor: (raiz.v.mural || {}).quienes || "nombrados"
                             cosas: [["nombrados", qsTr("Quienes ya pasaron")], ["todos", qsTr("Todos, y se van encendiendo")]]
                             onElegida: (x) => raiz.hacer("mural", { quienes: x }) }
                    Opcion { etiqueta: qsTr("Curso"); visible: cosas.length > 2; valor: (raiz.v.mural || {}).grupo || ""
                             cosas: [["", qsTr("Todos")]].concat((raiz.v.grupos || []).filter(g => g.clase !== "autoridades").map(g => [g.id, g.titulo]))
                             onElegida: (x) => raiz.hacer("mural", { grupo: x }) }
                    Opcion { etiqueta: qsTr("Columnas"); valor: String((raiz.v.mural || {}).columnas || 0)
                             cosas: [["0", qsTr("Las que hagan falta")], ["1", "1"], ["2", "2"], ["3", "3"], ["4", "4"], ["5", "5"], ["6", "6"]]
                             onElegida: (x) => raiz.hacer("mural", { columnas: parseInt(x) }) }
                    Titulo { text: qsTr("Después del acto") }
                    Campo { etiqueta: qsTr("Enlace del video publicado"); ejemplo: "https://youtu.be/…"; valor: raiz.v.video ? raiz.v.video.url || "" : ""
                            onListo: (x) => raiz.hacer("video", { url: x }, qsTr("Cada familia ya puede ir a su minuto.")) }
                    Campo { etiqueta: qsTr("Dirección de la página, para armar el enlace de cada familia"); ejemplo: "https://…#k=…"; valor: raiz.opciones.pagina || ""
                            onListo: (x) => raiz.hacer("opciones", { pagina: x }) }
                    Titulo { text: qsTr("Guardar") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        GlassButton { text: qsTr("La lista, como planilla"); onClicked: raiz.guardar("planilla") }
                        GlassButton { text: qsTr("El minuto de cada uno"); onClicked: raiz.guardar("minutos") }
                        GlassButton { text: qsTr("El enlace de cada familia"); enabled: (raiz.opciones.pagina || "") !== ""; onClicked: raiz.guardar("enlaces") }
                    }
                    GlassButton { text: qsTr("Volver a empezar: nadie nombrado"); onClicked: raiz.hacer("reiniciar", {}, qsTr("Nadie nombrado. Con «Deshacer» vuelve.")) }
                }
            }
        }
    }
}
