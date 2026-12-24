// La página del evento en una versión que trae la suya (evento/PaginaPropia.hpp): una sola, armada
// con lo que se carga en el programa. El enlace, quién puede entrar, el aviso, el título y dónde se
// ve el vivo. El resto (subdominio, archivos, secciones) es de la versión completa: PanelEventoWeb.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import BA

ColumnLayout {
    id: pag
    readonly property var webVm: Studio.evento.webVm
    readonly property var web: webVm.web || ({})
    readonly property var sitio: web.sitio || ({})
    readonly property var servicio: Studio.enlaces ? Array.from(Studio.enlaces.servicios).find(s => s.id === "web") || ({}) : ({})
    /// El de internet, con su clave si la página reserva algo; sin él, el de esta red.
    readonly property string enlace: servicio.remoto || servicio.local || ""
    readonly property string enlaceConTodo: servicio.conClaveRemoto || servicio.conClaveLocal || ""
    readonly property bool soloAca: !servicio.remoto && !!servicio.local
    /// Lo que contestó el último «Guardar en una carpeta» (WebEventoViewModel::webExportada).
    property var guardada: ({})
    property bool guardando: false
    signal pedirAsistente(string texto)
    FolderDialog {
        id: dondeGuardar
        title: qsTr("Dónde guardar la página")
        onAccepted: { pag.guardada = ({}); pag.guardando = true; pag.webVm.exportarWeb(selectedFolder.toString()) }
    }
    Connections {
        target: pag.webVm
        function onWebExportada(r) { pag.guardando = false; pag.guardada = r }
    }
    spacing: 14

    // Los interruptores muestran siempre lo que dice el modelo: lo que no se pudo prender, no se prende.
    component Opcion: RowLayout {
        id: op
        property string texto: ""
        property string ayuda: ""
        property bool puesto: false
        signal pedido(bool si)
        Layout.fillWidth: true
        spacing: 12
        Toggle { checked: op.puesto; onToggled: (si) => op.pedido(si) }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.texto; color: Theme.text; font.pixelSize: 14 }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.ayuda; visible: text !== ""; color: Theme.textDim; font.pixelSize: 12 }
        }
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 13
        text: qsTr("Esta es la página que ve la gente. Se arma sola con lo que cargás en el programa y se actualiza mientras transmitís. "
                   + "Si querés cambiar algo, pedíselo al asistente.")
    }

    Seccion {
        titulo: qsTr("El enlace")
        Text {
            Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 15
            color: pag.enlace !== "" ? Theme.text : Theme.textDim
            text: pag.enlace || pag.servicio.nota || qsTr("Preparando el enlace…")
        }
        AvisoEnlace { visible: pag.enlace !== "" && (pag.soloAca || provisorio) }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
               text: pag.web.exportable === true ? qsTr("La página se ve mientras este programa está abierto. Para que quede después, usá «Guardar en una carpeta».")
                                                  : qsTr("La página se ve mientras este programa está abierto.") }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            GlassButton { text: qsTr("Copiar"); active: true; enabled: pag.enlace !== ""
                          onClicked: { Studio.copiar(pag.enlace); Studio.notify(qsTr("Enlace copiado"), "ok") } }
            GlassButton { text: "QR"; enabled: pag.enlace !== ""
                          onClicked: Studio.mostrarQr(pag.enlace, qsTr("La página del evento"), "", "verde") }
            GlassButton { text: qsTr("Abrir"); enabled: pag.enlace !== ""; onClicked: Qt.openUrlExternally(pag.enlace) }
            GlassButton { visible: pag.enlace === ""; text: qsTr("Que entren desde afuera"); enabled: !!Studio.enlaces
                          onClicked: Studio.enlaces.activar("tunel", true) }
        }
        // La clave le suma una parte a la página: ese enlace no es para repartir.
        ColumnLayout {
            visible: pag.enlaceConTodo !== ""
            Layout.fillWidth: true
            spacing: 4
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 14; text: qsTr("Enlace con todo, solo para tu equipo") }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                   text: qsTr("Muestra también lo reservado. El de arriba es el que se reparte.") }
            RowLayout {
                spacing: 8
                GlassButton { objectName: "pagina:conTodo"; text: qsTr("Copiar el de tu equipo")
                              onClicked: { Studio.copiar(pag.enlaceConTodo); Studio.notify(qsTr("Enlace de tu equipo copiado: no lo publiques"), "ok") } }
                GlassButton { text: "QR"; onClicked: Studio.mostrarQr(pag.enlaceConTodo, qsTr("La página, con todo"), qsTr("Solo para tu equipo"), "") }
            }
        }
    }

    Seccion {
        titulo: qsTr("Quién puede entrar")
        Opcion {
            texto: qsTr("Solo con el enlace")
            ayuda: qsTr("Para algo familiar o privado: quien no tiene el enlace completo ve que es una página privada, y nada más. Prendelo antes de mandar el enlace.")
            puesto: pag.sitio.privada === true
            onPedido: (si) => pag.webVm.setWebSitio({ privada: si })
        }
        Opcion {
            texto: qsTr("Que se anoten desde la página")
            ayuda: qsTr("Quien se anota queda en tu lista de personas.")
            puesto: pag.sitio.inscripcion === true
            onPedido: (si) => pag.webVm.setWebSitio({ inscripcion: si })
        }
        RowLayout {
            visible: pag.sitio.inscripcion === true
            spacing: 8
            Text { text: qsTr("Lugares"); color: Theme.text; font.pixelSize: 14 }
            SpinBox {
                from: 0; to: 100000; editable: true
                value: pag.sitio.cupo || 0
                textFromValue: (v) => v === 0 ? qsTr("sin límite") : String(v)
                valueFromText: (t) => parseInt(t) || 0
                onValueModified: pag.webVm.setWebSitio({ cupo: value })
            }
        }
    }

    Seccion {
        titulo: qsTr("Un aviso arriba de la página")
        TextField {
            id: aviso
            Layout.fillWidth: true
            placeholderText: qsTr("Arrancamos en 5 minutos")
            text: (pag.web.aviso || {}).texto || ""
            onAccepted: publicar.clicked()
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            CheckBox { id: urgente; text: qsTr("Urgente"); checked: (pag.web.aviso || {}).nivel === "urgente" }
            Item { Layout.fillWidth: true }
            GlassButton { text: qsTr("Sacar"); visible: !!(pag.web.aviso || {}).texto; onClicked: { aviso.text = ""; pag.webVm.setAvisoWeb("", "info") } }
            GlassButton { id: publicar; text: qsTr("Publicar"); active: true; enabled: aviso.text.trim() !== ""
                          onClicked: pag.webVm.setAvisoWeb(aviso.text, urgente.checked ? "urgente" : "info") }
        }
    }

    Seccion {
        titulo: qsTr("Lo que dice")
        TextField { Layout.fillWidth: true; text: pag.sitio.titulo || ""; placeholderText: qsTr("Título: si lo dejás vacío, el nombre del evento")
                    onEditingFinished: if (text !== (pag.sitio.titulo || "")) pag.webVm.setWebSitio({ titulo: text }) }
        TextField { Layout.fillWidth: true; text: pag.sitio.bajada || ""; placeholderText: qsTr("Una línea abajo del título")
                    onEditingFinished: if (text !== (pag.sitio.bajada || "")) pag.webVm.setWebSitio({ bajada: text }) }
        TextField {
            Layout.fillWidth: true
            text: (pag.sitio.vivos || {}).youtube || ""
            placeholderText: qsTr("Enlace del vivo: si lo dejás vacío, el de tu cuenta")
            inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
            onEditingFinished: if (text !== ((pag.sitio.vivos || {}).youtube || "")) pag.webVm.setWebSitio({ vivos: { youtube: text } })
        }
    }

    Seccion {
        visible: pag.web.exportable === true
        titulo: qsTr("Guardar la página")
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 13
               text: qsTr("Con el programa cerrado, esta página no se ve. Guardala en una carpeta para subirla a tu sitio web y que quede.") }
        GlassButton { objectName: "pagina:guardar"; text: pag.guardando ? qsTr("Guardando…") : qsTr("Guardar en una carpeta"); enabled: !pag.guardando
                      onClicked: dondeGuardar.open() }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; color: pag.guardada.error ? Theme.live : Theme.text; font.pixelSize: 13
               text: pag.guardada.error || (!pag.guardada.carpeta ? "" : [
                   qsTr("La página quedó lista."),
                   pag.guardada.reservado ? qsTr("Lo que pide la clave no se incluyó.") : "",
                   pag.guardada.sinVideo ? qsTr("Falta el video: poné su enlace de YouTube acá arriba y volvé a guardarla.") : "",
                   (pag.guardada.grandes || []).length > 0 ? qsTr("Estos documentos pesan más de 25 MB y algunos sitios no los aceptan: %1.").arg(Array.from(pag.guardada.grandes).join(", ")) : ""
               ].filter(t => t !== "").join("\n")) }
        // En Windows la ruta empieza con la letra del disco: le falta la barra.
        GlassButton { visible: !!pag.guardada.carpeta; text: qsTr("Abrir la carpeta")
                      onClicked: Qt.openUrlExternally("file://" + (pag.guardada.carpeta.startsWith("/") ? "" : "/") + encodeURI(pag.guardada.carpeta).replace(/#/g, "%23")) }
    }

    Seccion {
        visible: Studio.modulos.prendidos.asistente === true
        GlassButton {
            text: qsTr("Cambiar algo más con el asistente")
            onClicked: pag.pedirAsistente(qsTr("Quiero cambiar algo de la página de este evento. Leé cómo está con `evento_web` y preguntame qué cambio."))
        }
    }
}
