// La lista de nombres de un acto, antes de que empiece: se pega la planilla, se compara con la nueva de la
// mañana, se mira cada aviso (una tilde que falta, un apellido raro) y se anota cómo se dice cada uno.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA
import "../../controls"

Item {
    id: raiz
    readonly property var v: Studio.oficio.vista.privado || ({})
    readonly property var opciones: v.opciones || ({})
    property string filtro: "todos"   // todos | avisos | leer | imagen | sinDato
    property string elegido: ""
    property string modo: "persona"   // persona | pegar | opciones | agregar | curso
    property string curso: ""         // el que se cambia
    readonly property var ventana: ApplicationWindow.window
    readonly property var grupos: Array.from(v.grupos || [])
    readonly property var cursos: grupos.filter(g => g.clase !== "autoridades")
    readonly property var escenas: Array.from(Studio.escenas.nombres || [])
    /// Lo último fue en la entrega: deshacerlo acá cambiaría lo que está al aire.
    readonly property bool ultimaAlAire: ["siguiente", "llamar", "anterior", "ocultar", "ausente", "llego", "ensayo", "atril", "bajo", "pausa", "separado", "pie", "lejos", "pie_volver"].includes(v.ultimaAccion)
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
                && (filtro === "avisos" ? (p.avisos || []).length > 0 : filtro === "sinDato" ? p.seLlama && !p.imagen : filtro === "leer" ? !p.revisado : filtro === "imagen" ? p.imagen === "no" : true))
            if (ps.length === 0 && (q !== "" || filtro !== "todos")) continue
            l.push({ esGrupo: true, id: g.id, titulo: g.titulo, clase: g.clase, cuantos: g.personas.length })
            for (const p of ps) l.push(p)
        }
        return l
    }
    /// La dirección de la página, con su clave: la misma que se comparte en «Pantallas».
    readonly property string enlacePagina: { const s = Studio.enlaces ? Array.from(Studio.enlaces.servicios || []).find(x => x.id === "web") : null; return s && s.remoto ? s.remoto : opciones.pagina || "" }
    readonly property var persona: filas.find(f => !f.esGrupo && f.id === elegido) || null
    function sinTildes(t) { return String(t).normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function hacer(accion, datos, bien) {
        const e = Studio.oficio.hacer(accion, datos || {})
        mal = e !== ""
        dice = mal ? e : (bien || "")
        return !mal
    }
    function preguntar(titulo, texto, aceptar, hace) {
        ventana.confirm({ title: titulo, text: texto, accept: aceptar, reject: qsTr("Cancelar"), action: hace })
    }
    function nombreDe(g) { return g.titulo || (g.clase === "autoridades" ? qsTr("Autoridades") : qsTr("Egresados")) }
    // --- Las fotos de la lámina ---
    /// De la dirección que da la ventana de archivos a la ruta, y al revés.
    function rutaDe(u) { return decodeURIComponent(u.toString().replace(/^file:\/\/(\/(?=[A-Za-z]:))?/, "")) }
    function direccion(ruta) { return ruta ? (ruta.startsWith("/") ? "file://" : "file:///") + encodeURI(ruta.replace(/\\/g, "/")).replace(/#/g, "%23").replace(/\?/g, "%3F") : "" }
    readonly property var fotos: v.fotos || null
    readonly property var lamina: v.lamina || ({})
    /// Una lista de nombres que no tape la pantalla.
    function algunos(l) { l = Array.from(l || []); return l.slice(0, 8).join(", ") + (l.length > 8 ? "…" : "") }
    FolderDialog { id: carpetaFotos; title: qsTr("La carpeta con las fotos"); onAccepted: raiz.hacer("fotos", { carpeta: raiz.rutaDe(selectedFolder) }) }
    FileDialog { id: unaFoto; property string para: ""; title: qsTr("La foto"); nameFilters: [qsTr("Fotos (*.jpg *.jpeg *.png *.webp)")]
                 onAccepted: raiz.hacer("editar", { id: para, foto: raiz.rutaDe(selectedFile) }) }
    property string guardado: ""
    function guardar(cual) {
        const ruta = Studio.oficio.guardarArchivo(cual)
        mal = ruta === ""
        dice = mal ? qsTr("No se pudo guardar. Fijate que haya nombres y un evento abierto.") : qsTr("Guardado en %1").arg(ruta)
        guardado = mal ? "" : dice
        carpeta = ruta.replace(/[\/\\][^\/\\]*$/, "")
    }
    property string carpeta: ""
    function abrirCarpeta() { Qt.openUrlExternally("file://" + (carpeta[0] === "/" ? "" : "/") + encodeURI(carpeta.replace(/\\/g, "/")).replace(/#/g, "%23")) }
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
                GlassButton { text: qsTr("Agregar a alguien"); active: raiz.modo === "agregar"; onClicked: raiz.modo = "agregar" }
                GlassButton { text: qsTr("Pegar la lista"); active: raiz.modo === "pegar"; onClicked: raiz.modo = "pegar" }
                GlassButton { text: qsTr("Opciones"); active: raiz.modo === "opciones"; onClicked: raiz.modo = "opciones" }
                BotonDeshacer { enabled: Studio.oficio.puedeDeshacer && !raiz.ultimaAlAire }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: [["todos", qsTr("Todos")], ["avisos", qsTr("Para mirar: %1").arg(raiz.v.conAviso || 0)],
                            ["leer", qsTr("Sin revisar: %1").arg(raiz.v.sinRevisar || 0)], ["imagen", qsTr("Sin permiso de imagen: %1").arg(raiz.v.sinImagen || 0)],
                            ["sinDato", qsTr("Sin dato: %1").arg(raiz.v.sinDato || 0)]]
                    delegate: GlassButton { required property var modelData; compact: true; letra: 13; text: modelData[1]; active: raiz.filtro === modelData[0]; onClicked: raiz.filtro = modelData[0] }
                }
            }
            SinDato { }
            // Hay a quién cuidar y nada que lo haga solo: se dice antes del acto, no en el medio.
            Rectangle {
                readonly property string elegida: raiz.opciones.escenaSinImagen || ""
                readonly property bool falta: elegida !== "" && !raiz.escenas.includes(elegida)
                visible: (raiz.v.sinImagen > 0 || raiz.v.sinDatoPorElegir > 0 || (raiz.v.sinDato > 0 && raiz.opciones.sinDato === "no")) && (elegida === "" || falta)
                Layout.fillWidth: true
                implicitHeight: cuidado.implicitHeight + 20; radius: Theme.redondeo(12)
                color: "transparent"; border { width: 2; color: Theme.live }
                RowLayout {
                    id: cuidado
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                    spacing: 10
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                           text: parent.parent.falta ? qsTr("La escena «%1», para quien no tiene permiso de imagen, ya no existe. Elegí otra.").arg(parent.parent.elegida)
                                                     : qsTr("Hay gente sin permiso de imagen y no elegiste qué escena sale cuando pasa.")
                           color: Theme.text; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                    GlassButton { text: qsTr("Elegirla"); active: true; onClicked: raiz.modo = "opciones" }
                }
            }
            Text {
                visible: Studio.oficio.puedeDeshacer && raiz.ultimaAlAire
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: qsTr("Lo último pasó en la entrega: se vuelve con «Anterior», en la pantalla de trabajo.")
                color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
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
                               text: raiz.nombreDe(fila.f) + "  " + (fila.f.cuantos || 0)
                               color: Theme.text; font { family: Theme.letraTitulo; pixelSize: 18; weight: Font.Bold } }
                        GlassButton { compact: true; letra: 13; text: qsTr("Cambiar"); Accessible.name: qsTr("Cambiar el curso %1").arg(raiz.nombreDe(fila.f)); onClicked: { raiz.curso = fila.f.id; raiz.modo = "curso" } }
                        GlassButton { compact: true; letra: 13; text: qsTr("Por apellido")
                                      onClicked: raiz.preguntar(qsTr("¿Ordenar «%1» por apellido?").arg(raiz.nombreDe(fila.f)), qsTr("Cambia el orden en que suben sus %n persona.", "", fila.f.cuantos), qsTr("Ordenar"), () => raiz.hacer("ordenar", { grupo: fila.f.id })) }
                        GlassButton { compact: true; letra: 13; text: qsTr("Todos revisados")
                                      onClicked: raiz.preguntar(qsTr("¿Alguien leyó el %n nombre de «%1»?", "", fila.f.cuantos).arg(raiz.nombreDe(fila.f)), qsTr("Se apagan todos sus avisos: las tildes, los repetidos y los signos raros."), qsTr("Sí, están bien"), () => raiz.hacer("revisar", { grupo: fila.f.id })) }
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
                               text: fila.f.estado === "ausente" ? qsTr("No vino") : (fila.f.avisos || []).length > 0 ? raiz.queAvisa(fila.f.avisos[0])
                                     : fila.f.porElegir ? qsTr("Sin dato del permiso") : fila.f.imagen === "no" || (fila.f.seLlama && fila.f.cuidar) ? qsTr("Sin permiso de imagen") : fila.f.revisado ? "✓" : ""
                               color: fila.puesta ? fila.letra : text === "✓" ? Theme.ok : Theme.amber; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold } }
                    }
                }
                Text { anchors.centerIn: parent; width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                       visible: raiz.filas.length === 0
                       text: raiz.vacia ? qsTr("Acá va a aparecer la lista.") : qsTr("No hay nadie así.")
                       color: Theme.textDim; font { family: Theme.font; pixelSize: 15 } }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: raiz.dice !== ""
                spacing: 8
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; maximumLineCount: 2; elide: Text.ElideRight
                    text: raiz.dice; textFormat: Text.PlainText
                    color: raiz.mal ? Theme.live : Theme.ok; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                }
                GlassButton { visible: raiz.dice !== "" && raiz.dice === raiz.guardado; text: qsTr("Abrir la carpeta"); onClicked: raiz.abrirCarpeta() }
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
                currentIndex: ["persona", "pegar", "opciones", "agregar", "curso"].indexOf(raiz.modo)

                ColumnLayout {
                    spacing: 12
                    Rotulo { visible: !raiz.persona; text: qsTr("Elegí un nombre de la lista para corregirlo.") }
                    Titulo { visible: !!raiz.persona; text: raiz.persona ? raiz.persona.nombre : ""; textFormat: Text.PlainText }
                    Repeater {
                        model: raiz.persona ? raiz.persona.avisos || [] : []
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
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Su frase, para la lámina"); ejemplo: qsTr("Gracias a mi abuela"); valor: raiz.persona ? raiz.persona.frase || "" : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, frase: x }) }
                    Campo { visible: !!raiz.persona; etiqueta: qsTr("Nota para la cabina (no sale al aire)"); ejemplo: qsTr("Sube con su hermana"); valor: raiz.persona ? raiz.persona.nota || "" : ""
                            onListo: (x) => raiz.hacer("editar", { id: raiz.persona.id, nota: x }) }
                    Opcion { visible: !!raiz.persona; etiqueta: qsTr("Permiso de imagen"); valor: raiz.persona ? raiz.persona.imagen || "" : ""
                             cosas: [["si", qsTr("Sí")], ["no", qsTr("No")], ["", qsTr("Sin dato")]]
                             onElegida: (x) => raiz.hacer("editar", { id: raiz.persona.id, imagen: x }) }
                    RowLayout {
                        visible: !!raiz.persona
                        Layout.fillWidth: true
                        spacing: 10
                        Image {
                            id: carita
                            visible: status === Image.Ready
                            Layout.preferredWidth: 66; Layout.preferredHeight: 82
                            source: raiz.persona ? raiz.direccion(raiz.persona.foto) : ""
                            sourceSize: Qt.size(400, 400); autoTransform: true; asynchronous: true
                            fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop
                            Accessible.role: Accessible.Graphic; Accessible.name: qsTr("Su foto")
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Rotulo { text: !raiz.persona || !raiz.persona.foto ? qsTr("Sin foto para la lámina") : carita.status === Image.Error ? qsTr("No encuentro su foto: ¿se movió o se cambió de nombre?")
                                         : raiz.persona.cuidar ? qsTr("Su foto no sale: no tiene permiso de imagen.") : qsTr("Su foto, para la lámina") }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                GlassButton { text: qsTr("Elegir foto…"); onClicked: { unaFoto.para = raiz.persona.id; unaFoto.open() } }
                                GlassButton { visible: !!raiz.persona && !!raiz.persona.foto; text: qsTr("Sacar la foto"); onClicked: raiz.hacer("editar", { id: raiz.persona.id, foto: "" }) }
                            }
                        }
                    }
                    Opcion { visible: !!raiz.persona && raiz.grupos.length > 1; etiqueta: qsTr("Curso"); valor: raiz.persona ? (raiz.grupos.find(g => g.personas.some(p => p.id === raiz.elegido)) || {}).id || "" : ""
                             cosas: raiz.grupos.map(g => [g.id, raiz.nombreDe(g)])
                             onElegida: (x) => { if (x !== valor) raiz.hacer("mover", { id: raiz.persona.id, grupo: x }) } }
                    Flow {
                        visible: !!raiz.persona
                        Layout.fillWidth: true
                        spacing: 6
                        GlassButton { text: qsTr("↑ Antes"); onClicked: raiz.hacer("mover", { id: raiz.persona.id, paso: -1 }) }
                        GlassButton { text: qsTr("↓ Después"); onClicked: raiz.hacer("mover", { id: raiz.persona.id, paso: 1 }) }
                        // Para ver cómo entra: no queda como nombrado, ni en la página, ni en el mural.
                        GlassButton { readonly property bool puesta: !!raiz.v.prueba && !!raiz.persona && raiz.v.prueba.id === raiz.persona.id
                                      active: puesta; text: puesta ? qsTr("Sacar la prueba") : qsTr("Probar en pantalla")
                                      onClicked: raiz.hacer("probar", puesta ? {} : { id: raiz.persona.id }, puesta ? "" : qsTr("Es una prueba: no queda como nombrado.")) }
                        GlassButton { text: qsTr("Quitar de la lista"); onClicked: raiz.hacer("quitar", { id: raiz.persona.id }, qsTr("Quitado. Con «Deshacer» vuelve.")) }
                    }
                }

                ColumnLayout {
                    id: pegar
                    readonly property var cambios: raiz.v.cambios || null
                    property string clase: "egresados"
                    property string columnas: ""      // lo que dijo quien mira, si el programa supuso mal
                    property string columnaImagen: "" // con dos columnas que pueden ser el permiso, la que eligió
                    property string columnaNombre: "" // con títulos y ninguno que sea el nombre, la que eligió
                    property var distintos: []        // otra escritura parecida que, según quien mira, es otra persona
                    property bool comparado: false
                    readonly property var faltan: comparado && cambios ? Array.from(cambios.faltan || []) : []
                    readonly property var salenSinPermiso: comparado && cambios ? Array.from(cambios.salenSinPermiso || []) : []
                    readonly property var permiso: comparado && cambios ? cambios.imagen || null : null
                    /// Lo que hay que resolver antes de usarla, salvo confirmar quién sale (eso lo pregunta «Usar esta lista»).
                    readonly property string falta: comparado && cambios && cambios.bloqueo && !cambios.confirmarSalen ? cambios.bloqueo : ""
                    function datos() { return { texto: texto.text, clase: clase, columnas: columnas, columnaImagen: columnaImagen, columnaNombre: columnaNombre, distintos: distintos } }
                    function mirar() { comparado = raiz.hacer("comparar", Object.assign({ sinDeshacer: true }, datos())) }
                    function usar() {
                        const n = faltan.length, sinPermiso = salenSinPermiso
                        const hace = () => { if (raiz.hacer("pegar", Object.assign(datos(), { aunqueSalgan: sinPermiso.length > 0 }), qsTr("Lista al día."))) { texto.clear(); raiz.modo = "persona"; raiz.filtro = raiz.v.conAviso > 0 ? "avisos" : "todos" } }
                        if (n === 0) { hace(); return }
                        // Quien sale sin permiso de imagen se nombra aparte: si era otra escritura, entraría como alguien nuevo, sin el «No».
                        if (sinPermiso.length > 0)
                            raiz.preguntar(qsTr("¿Sacar a %n persona que no tiene permiso de imagen?", "", sinPermiso.length),
                                           qsTr("%1 no tiene permiso de imagen y no está en lo que pegaste. Si es la misma persona escrita de otra forma, cancelá y corregí el nombre en la planilla: si no, entra como alguien nuevo, sin el «No».").arg(sinPermiso.join(", ")),
                                           qsTr("Sí, ya no va"), hace)
                        else
                            raiz.preguntar(qsTr("¿Sacar a %n persona de la lista?", "", n), qsTr("No están en lo que pegaste: %1. Para sumar a alguien sin tocar al resto, usá «Agregar a alguien».").arg(faltan.slice(0, 8).join(", ") + (n > 8 ? "…" : "")), qsTr("Sí, usar la nueva"), hace)
                    }
                    spacing: 12
                    Titulo { text: qsTr("Pegá la lista") }
                    Rotulo { text: qsTr("Un nombre por renglón, o las columnas copiadas de la planilla: apellido, nombre, curso, mención, cómo se dice, frase y permiso de imagen. Si ya había lista, se pone al día y no se pierde lo que anotaste.") }
                    Opcion { etiqueta: qsTr("¿Quiénes son?"); valor: pegar.clase; cosas: [["egresados", qsTr("Egresados")], ["autoridades", qsTr("Autoridades")]]; onElegida: (x) => { pegar.clase = x; pegar.comparado = false } }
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
                            onTextChanged: { pegar.comparado = false; pegar.columnas = ""; pegar.columnaImagen = ""; pegar.columnaNombre = ""; pegar.distintos = [] }
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { text: qsTr("Ver cómo queda"); active: !pegar.comparado; enabled: texto.text.trim() !== ""; onClicked: pegar.mirar() }
                        GlassButton { visible: pegar.comparado; enabled: pegar.falta === ""; active: true; text: qsTr("Usar esta lista"); onClicked: pegar.usar() }
                    }
                    // Las tres primeras, tal como las entendió: si dio vuelta el nombre y el apellido, se ve acá.
                    Rectangle {
                        visible: pegar.comparado && !!pegar.cambios
                        Layout.fillWidth: true
                        implicitHeight: muestra.implicitHeight + 24; radius: Theme.redondeo(12); color: Theme.panel
                        ColumnLayout {
                            id: muestra
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                            spacing: 6
                            Rotulo { text: qsTr("Es %n nombre. Así sale:", "", pegar.cambios ? pegar.cambios.total || 0 : 0) }
                            Repeater {
                                model: pegar.cambios ? Array.from(pegar.cambios.muestra || []) : []
                                delegate: Text {
                                    required property var modelData
                                    Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                                    text: [modelData.nombre, modelData.grupo, modelData.mencion, modelData.pronunciacion ? qsTr("se dice «%1»").arg(modelData.pronunciacion) : "",
                                           modelData.imagen === "no" ? qsTr("sin permiso de imagen") : ""].filter(x => x).join(" · ")
                                    color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                                }
                            }
                            // El permiso de todos, contado: la muestra son tres y el que importa puede estar más abajo.
                            Text {
                                visible: !!pegar.permiso && !pegar.cambios.sinNombre
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                                text: pegar.permiso ? qsTr("Permiso de imagen: %1 Sí, %2 No, %3 sin dato.").arg(pegar.permiso.si).arg(pegar.permiso.no).arg(pegar.permiso.sinDato)
                                                      + (pegar.permiso.columna ? " " + qsTr("Columna «%1».").arg(pegar.permiso.columna) : " " + qsTr("No encontré la columna del permiso.")) : ""
                                color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                            }
                            Text {
                                visible: !!pegar.permiso && pegar.permiso.cuantasDudas > 0
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                                text: pegar.permiso ? qsTr("%n celda del permiso que no entendí, y quedó sin dato:", "", pegar.permiso.cuantasDudas) + " " + Array.from(pegar.permiso.dudas || []).map(x => "«" + x + "»").join(", ") : ""
                                color: Theme.live; font { family: Theme.font; pixelSize: 14; weight: Font.DemiBold }
                            }
                            Opcion {
                                visible: !!pegar.cambios && Array.from(pegar.cambios.elegirImagen || []).length > 1 || pegar.columnaImagen !== ""
                                etiqueta: qsTr("Más de una columna puede ser el permiso de imagen. ¿Cuál es?")
                                valor: pegar.columnaImagen
                                cosas: pegar.permiso ? Array.from(pegar.permiso.columnas || []).map(t => [t, t]) : []
                                onElegida: (x) => { pegar.columnaImagen = x; pegar.mirar() }
                            }
                            Opcion {
                                visible: !!pegar.cambios && (pegar.cambios.sinNombre === true || pegar.columnaNombre !== "")
                                etiqueta: qsTr("La planilla trae títulos, pero ninguno dice cuál es el nombre. ¿Qué columna lo trae?")
                                valor: pegar.columnaNombre
                                cosas: pegar.cambios ? Array.from(pegar.cambios.titulos || []).filter(t => t).map(t => [t, t]) : []
                                onElegida: (x) => { pegar.columnaNombre = x; pegar.mirar() }
                            }
                            Opcion {
                                visible: !!pegar.cambios && !!pegar.cambios.columnas
                                etiqueta: qsTr("La planilla no trae títulos. ¿Qué hay en la primera columna?")
                                valor: pegar.cambios ? pegar.cambios.columnas || "" : ""
                                cosas: [["apellido", qsTr("El apellido")], ["nombre", qsTr("El nombre")], ["completo", qsTr("Nombre y apellido")]]
                                onElegida: (x) => { pegar.columnas = x; pegar.mirar() }
                            }
                        }
                    }
                    Text {
                        visible: pegar.falta !== ""
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                        text: pegar.falta
                        color: Theme.live; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold }
                    }
                    // Otra escritura parecida se toma como la misma persona, con su permiso y su nota. Si no lo es, se dice acá.
                    Repeater {
                        model: pegar.comparado && pegar.cambios ? Array.from(pegar.cambios.cambian || []).filter(x => x.parecido) : []
                        delegate: RowLayout {
                            id: par
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 8
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                                   text: qsTr("«%1» y «%2»: la tomo como la misma persona%3.").arg(par.modelData.de).arg(par.modelData.a).arg(par.modelData.imagen === "no" ? qsTr(", que no tiene permiso de imagen") : "")
                                   color: Theme.text; font { family: Theme.font; pixelSize: 15 } }
                            GlassButton { compact: true; letra: 13; text: qsTr("Son distintas"); onClicked: { pegar.distintos = pegar.distintos.concat([par.modelData.id]); pegar.mirar() } }
                        }
                    }
                    Repeater {
                        model: pegar.comparado && pegar.cambios ? [[qsTr("Se suman"), pegar.cambios.nuevos], [qsTr("Ya no están"), pegar.cambios.faltan], [qsTr("Se escriben distinto"), Array.from(pegar.cambios.cambian || []).filter(x => !x.parecido)]] : []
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
                        visible: pegar.comparado && !!pegar.cambios && raiz.grupos.length > 0 && !["nuevos", "faltan", "cambian"].some(k => Array.from(pegar.cambios[k] || []).length > 0)
                        text: qsTr("Es igual a la que tenés.")
                    }
                }

                ColumnLayout {
                    spacing: 14
                    Titulo { text: qsTr("En la página de las familias") }
                    Opcion { etiqueta: qsTr("Qué nombres se ven, solo con el enlace que manda la escuela"); valor: raiz.opciones.publicar || "nada"
                             cosas: [["nada", qsTr("Ninguno")], ["inicial", qsTr("Nombre e inicial")], ["completo", qsTr("Nombre y apellido")]]
                             onElegida: (x) => raiz.hacer("opciones", { publicar: x }) }
                    Titulo { text: qsTr("Permiso de imagen") }
                    Opcion { etiqueta: qsTr("De %n persona no hay dato. ¿Cómo se la cuenta?", "", raiz.v.sinDato || 0); valor: raiz.v.sinDatoPorElegir > 0 ? "" : raiz.opciones.sinDato || ""
                             cosas: [["si", qsTr("Como si hubiera autorizado")], ["no", qsTr("Como sin permiso")]]
                             onElegida: (x) => raiz.hacer("opciones", { sinDato: x }) }
                    Repeater {
                        model: Array.from(raiz.opciones.autorizaron || [])
                        delegate: Rotulo { required property var modelData
                                           text: qsTr("%1: alguien eligió que autorizaron, de %n sin dato.", "", modelData.cuantos).arg(new Date(modelData.ms).toLocaleString(Qt.locale(), Locale.ShortFormat)) }
                    }
                    Titulo { text: qsTr("Durante la entrega") }
                    Opcion { etiqueta: qsTr("Escena de quien recibe el diploma"); valor: raiz.opciones.escenaEntrega || ""
                             cosas: [["", qsTr("No cambiar")]].concat(Array.from(Studio.escenas.nombres || []).map(n => [n, n]))
                             onElegida: (x) => raiz.hacer("opciones", { escenaEntrega: x }) }
                    Opcion { etiqueta: qsTr("Escena de quien no tiene permiso de imagen"); valor: raiz.opciones.escenaSinImagen || ""
                             cosas: [["", qsTr("No cambiar")]].concat(Array.from(Studio.escenas.nombres || []).map(n => [n, n]))
                             onElegida: (x) => raiz.hacer("opciones", { escenaSinImagen: x }) }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Toggle { checked: raiz.opciones.taparCaras === true; activeFocusOnTab: true; Accessible.role: Accessible.CheckBox; Accessible.name: qsTr("Mientras pasa, tapar todas las caras en la transmisión")
                                 Keys.onSpacePressed: toggled(!checked); onToggled: (si) => raiz.hacer("opciones", { taparCaras: si }) }
                        Rotulo { text: qsTr("Mientras pasa, tapar todas las caras en la transmisión") }
                    }
                    Rotulo { visible: raiz.opciones.taparCaras === true
                             text: raiz.ventana.caras && raiz.ventana.caras.tarde ? qsTr("Ya se está transmitiendo sin esto: vale desde la próxima vez que salgas en vivo.")
                                 : qsTr("Se tapan solas hasta que baja. En el salón y en la grabación se ven igual. Puede escaparse una cara de costado o lejana: elegí también la escena de lejos.") }
                    Campo { etiqueta: qsTr("Segundos hasta volver al primer plano, para que baje de la tarima"); valor: String(raiz.opciones.esperaSeg === undefined ? 10 : raiz.opciones.esperaSeg)
                            onListo: (x) => raiz.hacer("opciones", { esperaSeg: parseInt(x) || 0 }) }
                    Opcion { visible: cosas.length > 0; etiqueta: qsTr("Momentos sin nombres en pantalla, como el Himno"); valor: ""
                             readonly property var ahora: raiz.opciones.solemnes ? Array.from(raiz.opciones.solemnes) : Array.from(Studio.linea.escaleta || []).map(b => b.nombre).filter(n => solemne.es(n))
                             cosas: Array.from(Studio.linea.escaleta || []).map(b => [b.nombre, (ahora.includes(b.nombre) ? "✓ " : "") + b.nombre])
                             onElegida: (x) => raiz.hacer("opciones", { solemnes: ahora.includes(x) ? ahora.filter(n => n !== x) : ahora.concat([x]) })
                             MomentoSolemne { id: solemne } }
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
                    VistaEscena { grafico: "mural-egresados"; nombre: qsTr("El mural, como se ve ahora")
                                  falta: qsTr("Este acto no tiene la escena «Mural»: el mural se ve solo en la página. Para sumarla, pedísela al asistente.") }
                    Opcion { etiqueta: qsTr("Cómo salen los nombres en la escena. En la página salen como elegiste arriba."); valor: (raiz.v.mural || {}).nombres || "completo"
                             cosas: [["completo", qsTr("Nombre y apellido")], ["pagina", qsTr("Igual que en la página")]]
                             onElegida: (x) => raiz.hacer("mural", { nombres: x }) }
                    Rotulo { visible: (raiz.v.mural || {}).nombres === "pagina" && raiz.opciones.publicar === "nada"; text: qsTr("En la página no sale ningún nombre: así, el mural queda vacío.") }
                    Opcion { etiqueta: qsTr("Quien no tiene permiso de imagen, en la escena y en la página"); valor: (raiz.v.mural || {}).sinImagen || "no"
                             cosas: [["no", qsTr("No está en el mural")], ["si", qsTr("Está, con su nombre")]]
                             onElegida: (x) => raiz.hacer("mural", { sinImagen: x }) }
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
                    Titulo { text: qsTr("Lámina de cada egresado") }
                    Rotulo { text: qsTr("Mientras recibe el diploma: su foto, su nombre y una frase suya. La foto de quien no tiene permiso de imagen no sale nunca, y ninguna va a la página.") }
                    VistaEscena { grafico: "lamina-egresado"; nombre: qsTr("La lámina, como se ve ahora")
                                  falta: qsTr("Este acto no tiene la escena «Lámina». Para sumarla, pedísela al asistente.") }
                    GlassButton { active: !raiz.fotos; text: raiz.fotos ? qsTr("Volver a buscar las fotos…") : qsTr("Buscar las fotos en una carpeta…"); onClicked: carpetaFotos.open() }
                    Rotulo { visible: !raiz.fotos; text: qsTr("Cada foto con el nombre de su dueño: «Acosta Abril.jpg». No se copian: dejalas en esta computadora hasta que termine el acto.") }
                    Rotulo { visible: !!raiz.fotos; text: raiz.fotos ? qsTr("Con foto: %1.").arg(raiz.fotos.con) + (raiz.fotos.sin.length > 0 ? " " + qsTr("Sin foto: %1.").arg(raiz.algunos(raiz.fotos.sin)) : "") : "" }
                    Rotulo { visible: !!raiz.fotos && raiz.fotos.dudosas.length > 0; text: raiz.fotos ? qsTr("No queda claro cuál va, y no se usaron: %1. Elegí la foto en la ficha de cada persona.").arg(raiz.algunos(raiz.fotos.dudosas)) : "" }
                    Rotulo { visible: !!raiz.fotos && raiz.fotos.otras > 0; text: qsTr("Hay fotos de iPhone (HEIC) que no se pueden abrir: guardalas como JPG.") }
                    Opcion { etiqueta: qsTr("Dónde va"); valor: raiz.lamina.forma || "completa"
                             cosas: [["completa", qsTr("En toda la pantalla")], ["costado", qsTr("A un costado, sobre la cámara")]]
                             onElegida: (x) => raiz.hacer("lamina", { forma: x }) }
                    Opcion { etiqueta: qsTr("Con foto"); valor: raiz.lamina.foto === false ? "no" : "si"; cosas: [["si", qsTr("Sí")], ["no", qsTr("No")]]
                             onElegida: (x) => raiz.hacer("lamina", { foto: x === "si" }) }
                    Opcion { etiqueta: qsTr("Con su frase"); valor: raiz.lamina.frase === false ? "no" : "si"; cosas: [["si", qsTr("Sí")], ["no", qsTr("No")]]
                             onElegida: (x) => raiz.hacer("lamina", { frase: x === "si" }) }
                    Opcion { etiqueta: qsTr("Tema de la lámina"); valor: raiz.lamina.tema || "igual"
                             cosas: [["igual", qsTr("El mismo del programa")], ["patio", qsTr("Patio")], ["otono", qsTr("Otoño")], ["primavera", qsTr("Primavera")], ["gala", qsTr("Gala")]]
                             onElegida: (x) => raiz.hacer("lamina", { tema: x }) }
                    Campo { etiqueta: qsTr("Lo que se ve entre uno y otro"); ejemplo: qsTr("Promoción 2026"); valor: raiz.lamina.titulo || ""
                            onListo: (x) => raiz.hacer("lamina", { titulo: x }) }
                    Titulo { text: qsTr("Después del acto") }
                    Campo { etiqueta: qsTr("Enlace del video publicado"); ejemplo: "https://youtu.be/…"; valor: raiz.v.video ? raiz.v.video.url || "" : ""
                            onListo: (x) => raiz.hacer("video", { url: x }, qsTr("Cada familia ya puede ir a su minuto.")) }
                    Campo { etiqueta: qsTr("Segundos de margen, en videos y fotos, al lado de quien no tiene permiso de imagen"); valor: String(raiz.opciones.margenSeg === undefined ? 6 : raiz.opciones.margenSeg)
                            onListo: (x) => raiz.hacer("opciones", { margenSeg: parseInt(x) || 0 }) }
                    Titulo { text: qsTr("Guardar") }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        GlassButton { text: qsTr("La lista, como planilla"); onClicked: raiz.guardar("planilla") }
                        GlassButton { text: qsTr("El minuto de cada uno"); onClicked: raiz.guardar("minutos") }
                        GlassButton { text: qsTr("Sin permiso de imagen"); enabled: raiz.v.sinImagen > 0 || raiz.v.sinDato > 0; onClicked: raiz.guardar("sin_permiso") }
                        GlassButton { text: qsTr("El enlace de cada familia"); enabled: raiz.enlacePagina !== ""
                                      onClicked: if (raiz.hacer("opciones", { pagina: raiz.enlacePagina, sinDeshacer: true })) raiz.guardar("enlaces") }
                    }
                    Rotulo { text: raiz.enlacePagina !== "" ? qsTr("«Sin permiso de imagen» es para quien saca fotos y para la cabina. Los enlaces abren la página en el nombre de cada egresado.")
                                                            : qsTr("El enlace de cada familia se arma solo cuando la página tiene dirección: prendela en «Pantallas», «Página de las familias».") }
                    Rectangle { visible: empezo.cuantos > 0; Layout.fillWidth: true; Layout.topMargin: 24; implicitHeight: 1; color: Theme.glassBorder }
                    Titulo { visible: empezo.cuantos > 0; text: qsTr("Volver a empezar") }
                    GlassButton {
                        id: empezo
                        readonly property int cuantos: raiz.v.van || 0
                        visible: cuantos > 0
                        text: qsTr("Dejar a todos sin nombrar")
                        onClicked: raiz.preguntar(qsTr("¿Dejar a todos sin nombrar?"), qsTr("Se pierde el minuto de %n persona. Sin eso no se le puede separar el video ni las fotos, y la página deja de llevar a su momento.", "", cuantos), qsTr("Sí, borrar los minutos"), () => raiz.hacer("reiniciar", {}, qsTr("Nadie nombrado. Con «Deshacer» vuelve.")))
                    }
                }

                ColumnLayout {
                    id: agregar
                    property string grupo: ""
                    property string sinPermiso: ""
                    readonly property var tras: raiz.persona
                    readonly property string curso: grupo !== "" ? grupo : raiz.cursos.length > 0 ? raiz.cursos[raiz.cursos.length - 1].id : ""
                    function sumar(datos) {
                        if (raiz.hacer("agregar", Object.assign({ nombre: nuevo.text, imagen: sinPermiso }, datos), qsTr("%1 ya está en la lista.").arg(nuevo.text.trim()))) nuevo.clear()
                    }
                    spacing: 12
                    Titulo { text: qsTr("Agregar a alguien") }
                    TextField {
                        id: nuevo
                        Layout.fillWidth: true
                        implicitHeight: 46; leftPadding: 12
                        color: Theme.text; placeholderText: qsTr("Nombre y apellido, como sale en pantalla"); placeholderTextColor: Theme.textDim
                        font { family: Theme.font; pixelSize: 17 }
                        background: Rectangle { radius: Theme.redondeo(12); color: Theme.field; border { width: nuevo.activeFocus ? 2 : 1; color: nuevo.activeFocus ? Theme.text : Theme.glassBorder } }
                        Accessible.name: placeholderText
                        onAccepted: if (text.trim() !== "") agregar.sumar(agregar.curso !== "" ? { grupo: agregar.curso } : {})
                    }
                    Opcion { etiqueta: qsTr("Permiso de imagen"); valor: agregar.sinPermiso; cosas: [["si", qsTr("Sí")], ["no", qsTr("No")], ["", qsTr("Sin dato")]]; onElegida: (x) => agregar.sinPermiso = x }
                    Opcion { visible: raiz.cursos.length > 1; etiqueta: qsTr("Curso"); valor: agregar.curso; cosas: raiz.cursos.map(g => [g.id, raiz.nombreDe(g)]); onElegida: (x) => agregar.grupo = x }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        GlassButton { active: true; enabled: nuevo.text.trim() !== ""; text: qsTr("Agregar al final"); onClicked: agregar.sumar(agregar.curso !== "" ? { grupo: agregar.curso } : {}) }
                        GlassButton { visible: !!agregar.tras; enabled: nuevo.text.trim() !== ""; text: agregar.tras ? qsTr("Agregar después de %1").arg(agregar.tras.nombre) : ""; onClicked: agregar.sumar({ despuesDe: agregar.tras.id }) }
                    }
                    Rotulo { visible: !agregar.tras; text: qsTr("Para ponerlo en un lugar, elegí antes en la lista a quien va adelante.") }
                    Titulo { Layout.topMargin: 14; text: qsTr("Otro curso") }
                    Campo { id: otro; etiqueta: qsTr("Nombre del curso nuevo"); ejemplo: qsTr("6.º C"); onListo: (x) => { if (x.trim() !== "") raiz.hacer("grupo", { titulo: x }, qsTr("El curso ya está, al final de la lista.")) } }
                }

                ColumnLayout {
                    id: elCurso
                    readonly property var g: raiz.grupos.find(x => x.id === raiz.curso) || null
                    readonly property int nombrados: g ? g.personas.filter(p => p.estado === "llamado").length : 0
                    spacing: 12
                    Titulo { text: elCurso.g ? raiz.nombreDe(elCurso.g) : ""; textFormat: Text.PlainText }
                    Campo { visible: !!elCurso.g; etiqueta: qsTr("Nombre del curso, como sale en pantalla"); valor: elCurso.g ? elCurso.g.titulo : ""; onListo: (x) => raiz.hacer("grupo", { id: raiz.curso, titulo: x }) }
                    Flow {
                        visible: !!elCurso.g
                        Layout.fillWidth: true
                        spacing: 6
                        readonly property int lugar: raiz.grupos.findIndex(x => x.id === raiz.curso)
                        GlassButton { text: qsTr("↑ Antes"); enabled: parent.lugar > 0; onClicked: raiz.hacer("grupo", { id: raiz.curso, lugar: parent.lugar - 1 }) }
                        GlassButton { text: qsTr("↓ Después"); enabled: parent.lugar < raiz.grupos.length - 1; onClicked: raiz.hacer("grupo", { id: raiz.curso, lugar: parent.lugar + 1 }) }
                        GlassButton { text: qsTr("Quitar el curso"); enabled: elCurso.nombrados === 0
                                      onClicked: raiz.preguntar(qsTr("¿Quitar «%1»?").arg(raiz.nombreDe(elCurso.g)), qsTr("Sale de la lista su %n persona.", "", elCurso.g.personas.length), qsTr("Quitar"), () => { raiz.hacer("quitar_grupo", { id: raiz.curso }, qsTr("Quitado. Con «Deshacer» vuelve.")); raiz.modo = "persona" }) }
                    }
                    Rotulo { visible: elCurso.nombrados > 0; text: qsTr("No se puede quitar: ya se nombró a alguien de este curso.") }
                }
            }
        }
    }
}
