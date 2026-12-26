// La pantalla con la que arranca cada oficio: qué hacer hoy, en dos clics.
//
// Las plantillas de la versión, los proyectos guardados y el asistente a mano, con los colores,
// la letra y la ilustración del oficio. Tocar una plantilla crea el proyecto y lo abre; tocar uno
// guardado lo abre. Lo que cambia de un oficio a otro lo dice su archivo (ver Maestros.qml):
//
//   inicio: ({ arte: "Maestros", ancha: false,        // inicio/<arte>/<tema>.jpg: al costado o arriba
//              letra: "Baloo2-Bold", texto: "Nunito", // inicio/<letra>.ttf y <texto>-{Regular,Bold}.ttf
//              temas: [{ id, nombre, color: { fondo, tinta, tenue, principal, sobrePrincipal,
//                                             acento, sobreAcento, tarjeta, linea } }],  // el primero, el de fábrica
//              titulo, bajada, empezar, guardados, enBlanco, pedido, sugeridos: [],
//              plantillas: { "<escenario>": [qsTr("Nombre"), qsTr("De qué se trata")] } })
//
// La imagen de cada plantilla es inicio/<arte>/plantilla-<escenario>.jpg (y plantilla-blanco.jpg), la misma
// en todos los temas. Todas las de un oficio van en un solo estilo. Donde va el título, la portada es
// oscura: ahí la letra es siempre clara. Acá no hay reglas del programa: los proyectos son Studio.configuraciones y el asistente, Studio.agent.
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick.Layouts
import BA

Rectangle {
    id: ini
    required property var dato
    /// El tema puesto, uno de dato.temas.
    required property var tema
    /// Se eligió seguir con el proyecto que ya está abierto.
    signal seguir()
    signal elegirTema(string id)

    readonly property var c: tema.color
    readonly property var cf: Studio.configuraciones
    readonly property var agente: Studio.modulos.prendidos.asistente ? Studio.agent : null
    /// Abriendo un proyecto: la copia de la plantilla y, después, el reinicio.
    readonly property var copia: cf.copia || ({})
    readonly property bool abriendo: !!copia.nombre || !!Studio.app.reinicio.aviso
    readonly property var guardados: Array.from(cf.lista).filter(p => !p.plantilla && !p.sin_usar)
        .sort((a, b) => (b.activa ? 1 : 0) - (a.activa ? 1 : 0) || (b.creada_ms || 0) - (a.creada_ms || 0))
    /// Las plantillas en el orden del oficio (el de `dato.plantillas`): lo más usado, primero.
    readonly property var enOrden: {
        const orden = Object.keys(dato.plantillas), lugar = p => { const i = orden.indexOf(p.escenario); return i < 0 ? orden.length : i }
        return Array.from(cf.plantillas).sort((a, b) => lugar(a) - lugar(b))
    }
    readonly property real margen: width < 1150 ? 26 : 40
    readonly property string letra: Theme.font
    readonly property string letraGrande: Theme.letraTitulo

    color: c.fondo

    function arte(escenario) {
        return "inicio/" + dato.arte + "/plantilla-" + (dato.plantillas[escenario] ? escenario : "blanco") + ".jpg"
    }
    /// «Clase híbrida 23-12», y si ya hay uno, «Clase híbrida 23-12 (2)».
    function nombreLibre(base) {
        const usados = Array.from(cf.lista).map(p => p.nombre)
        const n = base + " " + Qt.formatDate(new Date(), "dd-MM")
        let libre = n
        for (let i = 2; usados.includes(libre); ++i) libre = n + " (" + i + ")"
        return libre
    }
    function crear(nombre, desde) { if (!abriendo) cf.nuevoEventoUi(nombreLibre(nombre), desde, true) }
    function abrir(p) {
        if (abriendo) return
        if (p.activa) seguir()
        else cf.cambiarUi(p.nombre)
    }
    function pedir(texto) {
        if (!agente) return
        // Sin nada escrito, el ejemplo pasa al campo para completarlo: no se manda solo.
        if (texto.trim() === "") { pedido.text = dato.pedido; pedido.forceActiveFocus(); return }
        agente.encargar(texto.trim())
        pedido.clear()
    }

    component Letra: Text {
        color: ini.c.tinta
        font { family: ini.letra; pixelSize: 16 }
        elide: Text.ElideRight
    }
    component Titulo: Text {
        color: ini.c.tinta
        font { family: ini.letraGrande; pixelSize: 26; weight: Font.Bold }
        lineHeightMode: Text.FixedHeight // cada letra trae su alto de renglón: acá, todas iguales
        lineHeight: font.pixelSize * 1.15
        elide: Text.ElideRight
    }
    // Una imagen que llena su lugar, con las puntas redondeadas.
    component Lamina: Item {
        id: lam
        property alias source: imagen.source
        property real radio: 10
        Image { id: imagen; anchors.fill: parent; visible: false; fillMode: Image.PreserveAspectCrop; mipmap: true }
        Rectangle { id: molde; anchors.fill: parent; radius: lam.radio; visible: false; layer.enabled: true }
        MultiEffect { anchors.fill: parent; source: imagen; maskEnabled: true; maskSource: molde; maskThresholdMin: 0.5; maskSpreadAtMin: 1 }
    }
    // Algo que se toca: con el mouse, con el teclado y para quien usa lector de pantalla.
    component Tocable: Rectangle {
        id: toc
        property string nombre: ""
        signal tocado()
        radius: 18
        color: ini.c.tarjeta
        border { width: activeFocus ? 3 : 1; color: activeFocus || zona.containsMouse ? ini.c.tinta : ini.c.linea }
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: nombre
        Accessible.onPressAction: tocado()
        Keys.onReturnPressed: tocado()
        Keys.onSpacePressed: tocado()
        MouseArea { id: zona; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: toc.tocado() }
    }

    // --- El arte y la pregunta ------------------------------------------------------------
    Rectangle {
        id: tapa
        clip: true
        color: ini.c.principal
        width: ini.dato.ancha ? ini.width : Math.round(Math.min(520, ini.width * 0.32))
        height: ini.dato.ancha ? Math.round(Math.max(190, Math.min(330, ini.height * 0.37))) : ini.height
        Image {
            // Llena la tapa. Al costado se apoya abajo: si sobra, se pierde el cielo y no el piso.
            // Arriba es al revés: se pierde el piso y no las cabezas.
            readonly property real escala: Math.max(parent.width / (ini.dato.ancha ? 1280 : 520), parent.height / (ini.dato.ancha ? 330 : 932))
            source: "inicio/" + ini.dato.arte + "/" + ini.tema.id + ".jpg"
            width: (ini.dato.ancha ? 1280 : 520) * escala
            height: (ini.dato.ancha ? 330 : 932) * escala
            x: ini.dato.ancha ? parent.width - width : (parent.width - width) / 2
            y: ini.dato.ancha ? (parent.height - height) * 0.15 : parent.height - height
            smooth: true
            mipmap: true
        }
        Rectangle { // el título se lee siempre, también sobre un cielo claro
            width: ini.dato.ancha ? parent.width * 0.55 : parent.width
            height: ini.dato.ancha ? parent.height : parent.height * 0.5
            gradient: Gradient {
                orientation: ini.dato.ancha ? Gradient.Horizontal : Gradient.Vertical
                GradientStop { position: 0; color: Theme.sobreVideo(0.5) }
                GradientStop { position: 0.6; color: Theme.sobreVideo(0.38) }
                GradientStop { position: 1; color: Theme.sobreVideo(0) }
            }
        }
        ColumnLayout {
            x: ini.margen
            y: ini.dato.ancha ? Math.min(30, parent.height * 0.09) : 34
            width: ini.dato.ancha ? Math.min(480, parent.width * 0.42) : parent.width - 2 * x
            spacing: ini.dato.ancha ? 10 : 14
            Letra { Layout.fillWidth: true; text: Qt.application.name; color: Theme.textoEnVideo; font.weight: Font.Bold }
            Titulo {
                Layout.fillWidth: true
                Layout.topMargin: ini.dato.ancha ? 4 : 10
                text: ini.dato.titulo
                color: Theme.textoEnVideo
                wrapMode: Text.WordWrap
                font.pixelSize: ini.width < 1150 ? 38 : 50
            }
            Letra { Layout.fillWidth: true; text: ini.dato.bajada; color: Theme.textoEnVideo; wrapMode: Text.WordWrap; font.pixelSize: 18 }
        }
    }

    Rectangle { // sobre la ilustración: con su fondo se ve en cualquier tema
        x: ini.dato.ancha ? ini.width - width - ini.margen : ini.margen
        y: ini.dato.ancha ? 18 : ini.height - height - 20
        z: 2
        width: elegirTema.width + 20; height: elegirTema.height + 16; radius: height / 2
        color: Theme.sobreVideo(0.42)
        ElegirTema {
            id: elegirTema
            anchors.centerIn: parent
            lado: 28
            temas: ini.dato.temas
            actual: ini.tema.id
            onElegido: (id) => ini.elegirTema(id)
        }
    }

    // --- Empezar, seguir o pedir ------------------------------------------------------------
    Flickable {
        id: hoja
        anchors { fill: parent; leftMargin: ini.dato.ancha ? 0 : tapa.width; topMargin: ini.dato.ancha ? tapa.height : 0 }
        contentWidth: width
        contentHeight: Math.max(height, cuerpo.implicitHeight + 2 * cuerpo.y)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: hoja.contentHeight > hoja.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

        ColumnLayout {
            id: cuerpo
            x: ini.margen
            y: ini.dato.ancha ? 20 : 30
            width: hoja.width - 2 * x
            height: Math.max(implicitHeight, hoja.height - 2 * y)
            spacing: 14
            enabled: !ini.abriendo

            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                Titulo { Layout.fillWidth: true; text: ini.dato.empezar }
                Tocable {
                    nombre: ini.dato.enBlanco
                    color: "transparent"
                    border.width: activeFocus ? 3 : 0
                    radius: 12
                    implicitWidth: blanco.implicitWidth + 24
                    implicitHeight: 44
                    Letra { id: blanco; anchors.centerIn: parent; text: "+  " + ini.dato.enBlanco; font.weight: Font.Bold }
                    onTocado: ini.crear(ini.dato.enBlanco, "cero")
                }
            }

            GridLayout {
                id: grilla
                Layout.fillHeight: true
                readonly property int cuantas: plantillas.count
                Layout.fillWidth: true
                columns: ini.dato.ancha ? Math.max(1, Math.min(4, cuantas)) : cuantas === 1 ? 1 : 2
                columnSpacing: 14
                rowSpacing: 14
                Repeater {
                    id: plantillas
                    model: ini.enOrden
                    delegate: Tocable {
                        id: carta
                        required property var modelData
                        readonly property var texto: ini.dato.plantillas[modelData.escenario] || [modelData.nombre, modelData.descripcion]
                        // Con tres o cuatro, o de a dos en una columna alta: la imagen arriba del texto.
                        readonly property bool parada: ini.dato.ancha ? grilla.cuantas > 2 : grilla.cuantas === 2
                        nombre: texto[0]
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        // Si son pocas, crecen con la ventana.
                        Layout.fillHeight: true
                        Layout.maximumHeight: grilla.cuantas < 3 ? 300 : implicitHeight * (ini.guardados.length === 0 ? 1.8 : 1.5)
                        implicitHeight: grilla.cuantas < 3 ? 176 : parada ? 200 : 136
                        onTocado: ini.crear(texto[0], "plantilla:" + (modelData.carpeta || modelData.nombre))
                        GridLayout {
                            anchors { fill: parent; margins: 12 }
                            columns: carta.parada ? 1 : 2
                            columnSpacing: 0
                            rowSpacing: 0
                            Lamina {
                                Layout.fillHeight: true
                                Layout.fillWidth: carta.parada
                                Layout.preferredWidth: carta.parada ? 1 : Math.min(carta.width * 0.52, (carta.height - 24) * 2.25)
                                source: ini.arte(carta.modelData.escenario)
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: carta.parada ? 4 : 16
                                Layout.topMargin: carta.parada ? 10 : 0
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 3
                                Letra { Layout.fillWidth: true; text: carta.texto[0]; font { pixelSize: ini.width < 1150 ? 16 : 18; weight: Font.Bold }
                                        wrapMode: Text.WordWrap; maximumLineCount: 2 }
                                Letra { Layout.fillWidth: true; text: carta.texto[1]; color: ini.c.tenue; font.pixelSize: 14
                                        wrapMode: Text.WordWrap; maximumLineCount: carta.parada ? 1 : 3 }
                            }
                        }
                    }
                }
            }

            // El aire que sobra: arriba de los guardados o, si todavía no hay, abajo de todo.
            Item { Layout.fillHeight: true; Layout.maximumHeight: ini.guardados.length === 0 ? 16 : grilla.cuantas < 3 ? 40 : -1 }

            GridLayout {
                Layout.fillWidth: true
                columns: ini.dato.ancha && ini.width >= 1100 && !!ini.agente && ini.guardados.length > 0 ? 2 : 1
                columnSpacing: 28
                rowSpacing: 18

                // Los guardados: primero el que está abierto, después los más nuevos.
                ColumnLayout {
                    visible: ini.guardados.length > 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 5
                    Layout.alignment: Qt.AlignTop
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        Titulo { Layout.fillWidth: true; text: ini.dato.guardados; font.pixelSize: 20 }
                        Letra { visible: tira.contentWidth > tira.width; text: qsTr("%n en total", "proyectos guardados", ini.guardados.length)
                                color: ini.c.tenue; font.pixelSize: 14 }
                    }
                    ListView {
                        id: tira
                        Layout.fillWidth: true
                        implicitHeight: 64
                        orientation: ListView.Horizontal
                        spacing: 10
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: ini.guardados
                        ScrollBar.horizontal: ScrollBar { height: 6; policy: tira.contentWidth > tira.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                        delegate: Tocable {
                            id: ficha
                            required property var modelData
                            // La plantilla de la que salió dice qué imagen le toca.
                            readonly property var origen: Array.from(ini.cf.plantillas).find(p => (modelData.desde || "").endsWith(":" + p.carpeta))
                            nombre: modelData.titulo || modelData.nombre
                            // Con lugar para leer el nombre: si no entran todas, la tira se corre.
                            readonly property int juntas: Math.min(3, tira.count)
                            width: Math.max(264, Math.min(340, (tira.width - tira.spacing * (juntas - 1)) / juntas))
                            height: 56
                            radius: 14
                            color: modelData.activa ? ini.c.tarjeta : "transparent"
                            onTocado: ini.abrir(modelData)
                            RowLayout {
                                anchors { fill: parent; margins: 6 }
                                spacing: 10
                                Lamina { radio: 8; Layout.preferredWidth: 76; Layout.fillHeight: true; source: ini.arte(ficha.origen ? ficha.origen.escenario : "") }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Letra { Layout.fillWidth: true; text: ficha.nombre; font { pixelSize: 15; weight: Font.Bold } }
                                    Letra {
                                        Layout.fillWidth: true; color: ini.c.tenue; font.pixelSize: 13
                                        text: ficha.modelData.activa ? qsTr("Seguir donde quedó")
                                            : ficha.modelData.creada_ms > 0 ? Qt.formatDate(new Date(ficha.modelData.creada_ms), Qt.locale().dateFormat(Locale.ShortFormat)) : ""
                                    }
                                }
                            }
                        }
                    }
                }

                // El asistente: se le escribe y arma lo que haga falta.
                ColumnLayout {
                    id: asistente
                    visible: !!ini.agente
                    Layout.fillWidth: true
                    Layout.preferredWidth: 4
                    Layout.alignment: Qt.AlignTop
                    spacing: 8
                    readonly property bool porElegir: !!ini.agente && (ini.agente.porElegir || cambiando)
                    property bool cambiando: false
                    Loader {
                        Layout.fillWidth: true
                        active: asistente.porElegir; visible: active
                        sourceComponent: ElegirAsistente { agente: ini.agente }
                        Connections { target: ini.agente; function onPideVerse() { asistente.cambiando = false } }
                    }
                    RowLayout {
                        visible: !asistente.porElegir
                        Layout.fillWidth: true
                        spacing: 8
                        Rectangle { implicitWidth: 9; implicitHeight: 9; radius: 5
                                    color: ini.agente && ini.agente.running ? Theme.ok : ini.c.tenue }
                        Letra {
                            Layout.fillWidth: true; color: ini.c.tenue; font.pixelSize: 14
                            text: !ini.agente ? "" : ini.agente.running ? qsTr("Asistente listo")
                                : ini.agente.installing ? ini.agente.installText
                                : Studio.modelos.descargando ? qsTr("Preparando el asistente: %1").arg(Studio.modelos.textoDescarga)
                                : ini.agente.lastError ? ini.agente.lastError
                                : ini.agente.installed ? qsTr("El asistente arranca cuando le pidas algo") : qsTr("Falta instalar el asistente")
                        }
                        Tocable {
                            visible: !!ini.agente && !ini.agente.installed && !ini.agente.installing
                            nombre: qsTr("Instalar")
                            implicitWidth: instalar.implicitWidth + 24; implicitHeight: 32; radius: 16
                            Letra { id: instalar; anchors.centerIn: parent; text: parent.nombre; font { pixelSize: 14; weight: Font.Bold } }
                            onTocado: ini.agente.install()
                        }
                        Tocable {
                            nombre: qsTr("Cambiar")
                            color: "transparent"
                            implicitWidth: cambiar.implicitWidth + 24; implicitHeight: 32; radius: 16
                            Letra { id: cambiar; anchors.centerIn: parent; text: parent.nombre; font.pixelSize: 14 }
                            onTocado: asistente.cambiando = true
                        }
                    }
                    Rectangle {
                        visible: !asistente.porElegir
                        Layout.fillWidth: true
                        implicitHeight: 58
                        radius: 16
                        color: ini.c.tarjeta
                        border { width: pedido.activeFocus ? 2 : 1; color: pedido.activeFocus ? ini.c.tinta : ini.c.linea }
                        RowLayout {
                            anchors { fill: parent; margins: 6; leftMargin: 14 }
                            spacing: 8
                            Letra { text: "✦"; font.pixelSize: 20 }
                            TextField {
                                id: pedido
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                enabled: !!ini.agente && ini.agente.installed
                                background: null
                                placeholderText: ini.dato.pedido
                                placeholderTextColor: ini.c.tenue
                                color: ini.c.tinta
                                font { family: ini.letra; pixelSize: 16 }
                                Accessible.name: qsTr("Pedile al asistente")
                                onAccepted: ini.pedir(text)
                            }
                            Tocable {
                                nombre: qsTr("Pedir")
                                enabled: pedido.enabled
                                opacity: enabled ? 1 : 0.45
                                implicitWidth: pedirTexto.implicitWidth + 32; implicitHeight: 46; radius: 12
                                color: ini.c.acento
                                border.width: activeFocus ? 3 : 0
                                Letra { id: pedirTexto; anchors.centerIn: parent; text: parent.nombre; color: ini.c.sobreAcento; font.weight: Font.Bold }
                                onTocado: ini.pedir(pedido.text)
                            }
                        }
                    }
                    Flow {
                        visible: !asistente.porElegir
                        Layout.fillWidth: true
                        spacing: 8
                        enabled: pedido.enabled
                        opacity: enabled ? 1 : 0.55
                        Repeater {
                            model: ini.dato.sugeridos
                            delegate: Tocable {
                                required property string modelData
                                nombre: modelData
                                color: "transparent"
                                implicitWidth: sugerido.implicitWidth + 28; implicitHeight: 38; radius: 19
                                Letra { id: sugerido; anchors.centerIn: parent; text: parent.modelData; font.pixelSize: 14 }
                                onTocado: { pedido.text = modelData; pedido.forceActiveFocus() }
                            }
                        }
                    }
                }
            }
            Item { visible: ini.guardados.length === 0; Layout.fillHeight: true }
        }
    }

    // --- Mientras se abre -----------------------------------------------------------------
    Rectangle {
        anchors.fill: parent
        visible: ini.abriendo
        color: Qt.alpha(ini.c.principal, 0.94)
        MouseArea { anchors.fill: parent; hoverEnabled: true }
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(460, parent.width - 80)
            spacing: 18
            Titulo {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: ini.c.sobrePrincipal
                font.pixelSize: 34
                text: ini.copia.nombre ? qsTr("Preparando «%1»").arg(ini.copia.nombre) : qsTr("Abriendo…")
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 10; radius: 5
                color: Qt.alpha(ini.c.sobrePrincipal, 0.25)
                Rectangle {
                    height: parent.height; radius: 5
                    color: ini.c.sobrePrincipal
                    width: parent.width * (ini.copia.nombre ? (ini.copia.total > 0 ? Math.min(1, ini.copia.hechos / ini.copia.total) : 0) : 1)
                }
            }
        }
    }
}
